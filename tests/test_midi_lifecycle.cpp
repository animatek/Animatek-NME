#include <doctest.h>
#include "midi/ConnectionManager.h"
#include "model/Patch.h"
#include "model/PatchSerializer.h"
#include "midi/OsUpdate.h"

using Frames = std::vector<std::vector<uint8_t>>;

static void receive(NmProtocol& protocol, int cc, const std::vector<uint8_t>& payload)
{
    const auto frame = SysEx::encode(cc, 0, payload, cc != NmCmd::IAm);
    protocol.processIncoming(frame.data(), frame.size());
}

// The real protocol and connection logic, but no MIDI device is opened.
static void connectRecorder(ConnectionManager& connection, Frames& frames)
{
    auto& protocol = connection.getProtocol();
    protocol.setSendFunction([&frames](const std::vector<uint8_t>& frame) {
        frames.push_back(frame);
    });
    receive(protocol, NmCmd::IAm, {1, 3, 3});
    REQUIRE(connection.isConnected());
}

static void dispatchFor(int milliseconds)
{
    juce::MessageManager::getInstance()->runDispatchLoopUntil(milliseconds);
}

TEST_CASE("Replacing a protocol sender discards the previous queue and reply wait")
{
    Frames previous, next;
    NmProtocol protocol;
    protocol.setSendFunction([&previous](const auto& frame) { previous.push_back(frame); });
    protocol.sendMessage(NmCmd::IAm, 0, {0, 3, 3}, true, false);
    protocol.sendMessage(NmCmd::PatchHandling, 2, {0x41, 0x35}, true);
    REQUIRE(previous.size() == 1);
    REQUIRE(protocol.isWaitingForReply());

    protocol.setSendFunction([&next](const auto& frame) { next.push_back(frame); });
    CHECK_FALSE(protocol.isWaitingForReply());
    protocol.sendMessage(NmCmd::IAm, 0, {0, 3, 3}, true, false);
    REQUIRE(next.size() == 1);
    CHECK(next.front() == previous.front());
    receive(protocol, NmCmd::ACK, {5, 0x7f, 5});
    CHECK(next.size() == 1);

    protocol.setSendFunction({});
    protocol.sendMessage(NmCmd::PatchHandling, 3, {0x41, 0x35}, true);
    protocol.setSendFunction([&next](const auto& frame) { next.push_back(frame); });
    receive(protocol, NmCmd::ACK, {5, 0x7f, 5});
    CHECK(next.size() == 1);
}

TEST_CASE("MIDI device disconnection and destruction detach the pending sender")
{
    NmProtocol protocol;
    auto device = std::make_unique<MidiDeviceManager>(protocol);
    protocol.sendMessage(NmCmd::IAm, 0, {0, 3, 3}, true, false);
    protocol.sendMessage(NmCmd::PatchHandling, 2, {0x41, 0x35}, true);
    REQUIRE(protocol.isWaitingForReply());

    SUBCASE("disconnect while the owner stays alive") { device->disconnect(); }
    SUBCASE("destroy the owner before the protocol timeout")
    {
        device.reset();
        dispatchFor(NmProtocol::timeoutMs + 100);
    }

    REQUIRE_FALSE(protocol.isWaitingForReply());
    // A late reply or a subsequent send must not invoke the freed device.
    receive(protocol, NmCmd::ACK, {5, 0x7f, 5});
    protocol.sendMessage(NmCmd::IAm, 0, {0, 3, 3}, true, false);
    CHECK_FALSE(protocol.isWaitingForReply());
    dispatchFor(NmProtocol::heartbeatIntervalMs + 20);
}

TEST_CASE("Disconnect resets a pending patch fetch and its saved bank location")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    connection.setSlotBankLocation(2, 4, 20);
    connection.requestPatch(2);
    REQUIRE(connection.isFetchingPatch());
    REQUIRE(connection.getProtocol().isWaitingForReply());

    connection.disconnect();
    CHECK_FALSE(connection.isConnected());
    CHECK_FALSE(connection.isFetchingPatch());
    CHECK_FALSE(connection.getProtocol().isWaitingForReply());
    CHECK(connection.getSlotBankSection(2) == -1);
    CHECK(connection.getSlotBankPosition(2) == -1);
    const auto sentBefore = frames.size();
    // Let both the request watchdog and the protocol timeout expire.
    dispatchFor(NmProtocol::timeoutMs + 100);
    CHECK_FALSE(connection.isConnected());
    CHECK(frames.size() == sentBefore);
}

TEST_CASE("Deferred settings and list requests cannot cross a reconnect")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);

    SUBCASE("settings readback") { connection.sendSynthSettings(SynthSettings{}); }
    SUBCASE("interrupted patch list resume")
    {
        connection.requestPatchList();
        connection.cancelPatchListFetch("test interruption");
        connection.resumePatchListIfInterrupted();
    }

    connection.disconnect();
    connectRecorder(connection, frames);
    frames.clear();
    dispatchFor(600);
    CHECK(frames.empty());
    CHECK(connection.isConnected());

    connection.sendParameter(3, 1, 2, 0, 99);
    REQUIRE(frames.size() == 1);
    const auto decoded = SysEx::decode(frames.front().data(), frames.front().size());
    CHECK(decoded.slot == 3);
    CHECK(decoded.cc == NmCmd::ParameterChange);
}

TEST_CASE("Destroying a connection cancels deferred settings readback")
{
    Frames frames;
    auto connection = std::make_unique<ConnectionManager>();
    connectRecorder(*connection, frames);
    connection->sendSynthSettings(SynthSettings{});
    connection.reset();
    const auto sentBefore = frames.size();
    dispatchFor(350);
    CHECK(frames.size() == sentBefore);
}

TEST_CASE("Disconnect clears structural and parameter queues before reconnect")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    const auto first = SysEx::encode(NmCmd::PatchHandling, 1, {0, 0x31, 1, 1, 4, 4});
    const auto second = SysEx::encode(NmCmd::PatchHandling, 2, {0, 0x31, 1, 2, 8, 8});
    connection.sendAckedSysEx(first);
    connection.sendAckedSysEx(second);
    connection.queueParameter(2, 1, 2, 0, 99);
    REQUIRE_FALSE(connection.isAckedQueueIdle());
    REQUIRE(frames.size() == 1);

    connection.disconnect();
    CHECK(connection.isAckedQueueIdle());
    connectRecorder(connection, frames);
    frames.clear();
    connection.sendAckedSysEx(second);
    REQUIRE(frames.size() == 1);
    CHECK(frames.front() == second);
    receive(connection.getProtocol(), NmCmd::ACK, {0, 0x7f, 0});
    dispatchFor(100);
    CHECK(connection.isAckedQueueIdle());
    CHECK(frames.size() == 1);
}

TEST_CASE("Disconnect closes an upload before detaching the transport")
{
    Frames frames;
    int completions = 0;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    connection.setUploadCompleteCallback([&completions]() { ++completions; });
    connection.uploadPatch(2, Patch{});
    REQUIRE(connection.isUploadingPatch());
    REQUIRE(frames.size() == 1);
    connection.queueParameter(2, 1, 1, 0, 42);
    // An ACK schedules the next packet/completion for later, on the old session.
    receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
    connection.disconnect();
    REQUIRE(frames.size() == 2);
    CHECK(frames.back() == UploadPacketizer::closeTransferFrame(2));
    CHECK_FALSE(connection.isUploadingPatch());
    connectRecorder(connection, frames);
    frames.clear();
    dispatchFor(100);
    CHECK(frames.empty());
    CHECK(completions == 0);
}

TEST_CASE("Nothing from the queue goes out between an upload's packets (G1-Emu #81)")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    frames.clear();
    connection.uploadPatch(2, Patch{});
    REQUIRE(connection.isUploadingPatch());
    REQUIRE(frames.size() == 1);

    // A slot selection made while the packet is on the wire: SlotsSelected or
    // the settings request, then SlotActivated, all through the queue.
    connection.selectSlot(1);
    CHECK(frames.size() == 1);
    // The packet's ACK used to release them, right before the next packet.
    receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
    CHECK(frames.size() == 1);

    dispatchFor(300);
    REQUIRE_FALSE(connection.isUploadingPatch());
    CHECK(frames.size() > 1);  // and once the upload is over, they go out
}

TEST_CASE("The synth's settings wait for an upload to end (G1-Emu #81)")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    frames.clear();
    connection.uploadPatch(2, Patch{});
    REQUIRE(connection.isUploadingPatch());
    REQUIRE(frames.size() == 1);

    // An emulator gets its own name a few seconds after it connects, which may be mid-upload.
    connection.sendSynthSettings(SynthSettings{});
    CHECK(frames.size() == 1);
    receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
    CHECK(frames.size() == 1);

    dispatchFor(300);
    REQUIRE_FALSE(connection.isUploadingPatch());
    CHECK(frames.size() > 1);
}

TEST_CASE("An upload over one that got no answer closes it first (G1-Emu #81)")
{
    Frames frames;
    std::vector<int> failed;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    connection.setUploadFailedCallback([&failed](int slot, const juce::String&) { failed.push_back(slot); });
    // Long enough for several packets, so the first one does not end the transfer.
    Patch longPatch;
    for (int cc = 0; cc < 100; ++cc)
        longPatch.ctrlAssignments.push_back({ cc, 1, 1, 0 });
    const auto isFirstPacket = [](const std::vector<uint8_t>& f) { return f[2] >> 2 == 0x1d; };
    frames.clear();
    connection.uploadPatch(2, longPatch);
    REQUIRE(frames.size() == 1);
    REQUIRE(isFirstPacket(frames[0]));

    SUBCASE("its ACK was lost: the new one goes after the close's ACK and a wait")
    {
        connection.uploadPatch(2, longPatch);
        REQUIRE(frames.size() == 2);
        CHECK(frames[1] == UploadPacketizer::closeTransferFrame(2));
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
        CHECK(frames.size() == 2);   // it may be the packet's own, late: not taken for the new upload's
        dispatchFor(1200);
        REQUIRE(frames.size() == 3);
        CHECK(isFirstPacket(frames[2]));
        CHECK(failed.empty());
    }
    SUBCASE("its ACK was only late: the new one goes as soon as both are in")
    {
        connection.uploadPatch(2, longPatch);
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x36, 1});
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
        REQUIRE(frames.size() == 3);
        CHECK(isFirstPacket(frames[2]));
    }
    SUBCASE("between two packets: nothing of the old one goes out into the new")
    {
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x36, 1});
        connection.uploadPatch(2, longPatch);
        REQUIRE(frames.size() == 2);
        CHECK(frames[1] == UploadPacketizer::closeTransferFrame(2));
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
        REQUIRE(frames.size() == 3);
        CHECK(isFirstPacket(frames[2]));
        dispatchFor(200);            // the old upload's timer, 40 ms after its ACK
        CHECK(frames.size() == 3);
    }
    SUBCASE("an error about the old one does not reject the new one")
    {
        connection.uploadPatch(2, longPatch);
        receive(connection.getProtocol(), NmCmd::NMInfo, {1, 0x7e, 6});
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
        CHECK(connection.isUploadingPatch());
        REQUIRE(frames.size() == 3);
        CHECK(isFirstPacket(frames[2]));
    }
    SUBCASE("a third one closes nothing more")
    {
        connection.uploadPatch(2, longPatch);
        connection.uploadPatch(2, longPatch);
        CHECK(frames.size() == 2);
    }
    SUBCASE("to another slot: the first is reported as failed")
    {
        connection.uploadPatch(1, longPatch);
        dispatchFor(50);
        CHECK(failed == std::vector<int>{2});
        CHECK(connection.isUploadingPatch());
    }
}

TEST_CASE("Disconnect reports an unfinished bank upload as failed once")
{
    Frames frames;
    int failures = 0;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    connection.setBankUploadResultCallback([&failures](bool success) {
        CHECK_FALSE(success);
        ++failures;
    });
    connection.uploadPatch(1, Patch{});
    connection.disconnect();
    connection.disconnect();
    CHECK(failures == 1);
}

TEST_CASE("A bank upload still completes once when its connection remains alive")
{
    Frames frames;
    int completions = 0;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    connection.setBankUploadResultCallback([&completions](bool success) {
        CHECK(success);
        ++completions;
    });
    connection.uploadPatch(1, Patch{});
    REQUIRE(frames.size() == 1);
    REQUIRE((frames.front()[2] & 0x08) != 0);  // The init patch fits in one last packet.
    receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
    dispatchFor(150);
    REQUIRE_FALSE(connection.isUploadingPatch());
    REQUIRE(completions == 1);
    connection.disconnect();
    CHECK(completions == 1);
}

TEST_CASE("Disconnect cancels an upload completion already posted to the message thread")
{
    Frames frames;
    int completions = 0, bankFailures = 0;
    bool bankUpload = false;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    SUBCASE("editor completion")
    {
        connection.setUploadCompleteCallback([&completions]() { ++completions; });
    }
    SUBCASE("bank result")
    {
        bankUpload = true;
        connection.setBankUploadResultCallback([&](bool success) {
            if (success) ++completions;
            else ++bankFailures;
        });
    }
    Patch patch;
    PatchSerializer serializer;
    const auto packets = UploadPacketizer::cut(serializer.serializeForUpload(patch));
    connection.uploadPatch(0, patch);
    for (size_t i = 0; i < packets.size(); ++i)
    {
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
        // Pump timers without dispatching the callAsync completion they post.
        // The timer thread may still be waiting for a previous timer delivery.
        for (int attempt = 0; attempt < 200 && connection.isUploadingPatch()
             && frames.size() == i + 1; ++attempt)
        {
            juce::Thread::sleep(5);
            juce::Timer::callPendingTimersSynchronously();
        }
        REQUIRE((!connection.isUploadingPatch() || frames.size() > i + 1));
    }
    REQUIRE_FALSE(connection.isUploadingPatch());
    REQUIRE(completions == 0);
    connection.disconnect();
    dispatchFor(50);
    CHECK(completions == 0);
    CHECK(bankFailures == (bankUpload ? 1 : 0));
}

// The patch-handling frames sent since `from`, as payloads without their
// checksum (every one the editor sends carries it).
static std::vector<std::vector<uint8_t>> patchRequestsSince(const Frames& frames, size_t from)
{
    std::vector<std::vector<uint8_t>> out;
    for (size_t i = from; i < frames.size(); ++i)
    {
        auto decoded = SysEx::decode(frames[i].data(), frames[i].size());
        if (decoded.cc != NmCmd::PatchHandling)
            continue;
        if (!decoded.payload.empty())
            decoded.payload.pop_back();
        out.push_back(decoded.payload);
    }
    return out;
}

TEST_CASE("A front-panel load that announces two pids is fetched with the second")
{
    // The exact exchange captured from G1-Emu (OS 3.03) when a patch is
    // loaded from the panel: NewPatchInSlot pid 0x0b, and the second one
    // (pid 0x0c) lands after the RequestPatch was answered with 0x0b. A
    // GetPatch with 0x0b is then answered by a bare ACK and no section.
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    auto& protocol = connection.getProtocol();
    const std::vector<uint8_t> requestPatch { 0x41, 0x35 };

    size_t mark = frames.size();
    receive(protocol, NmCmd::NMInfo, { 0x0b, 0x38, 0x00, 0x0b });
    auto sent = patchRequestsSince(frames, mark);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0] == requestPatch);

    SUBCASE("second pid arrives after the request was answered")
    {
        mark = frames.size();
        receive(protocol, NmCmd::ACK, { 0x0b, 0x36, 0x0b });
        sent = patchRequestsSince(frames, mark);
        REQUIRE(sent.size() == 1);
        CHECK(sent[0][0] == 0x0b);  // first GetPatch, stale pid, already on the wire

        receive(protocol, NmCmd::NMInfo, { 0x0c, 0x38, 0x00, 0x0c });
    }
    SUBCASE("second pid arrives while the request is still unanswered")
    {
        receive(protocol, NmCmd::NMInfo, { 0x0c, 0x38, 0x00, 0x0c });
        mark = frames.size();
        receive(protocol, NmCmd::ACK, { 0x0b, 0x36, 0x0b });
        sent = patchRequestsSince(frames, mark);
        REQUIRE(sent.size() == 1);
        CHECK(sent[0] == requestPatch);  // asked again, nothing fetched with 0x0b
    }

    // Whatever is still in flight gets its bare ACK, and no GetPatch with
    // the stale pid goes out after it.
    mark = frames.size();
    receive(protocol, NmCmd::ACK, { 0x0c, 0x7f, 0x0c });
    for (const auto& p : patchRequestsSince(frames, mark))
        CHECK(p == requestPatch);
    CHECK(connection.isFetchingPatch());

    mark = frames.size();
    receive(protocol, NmCmd::ACK, { 0x0c, 0x36, 0x0c });
    sent = patchRequestsSince(frames, mark);
    REQUIRE_FALSE(sent.empty());
    CHECK(sent[0][0] == 0x0c);
    CHECK(sent[0][1] == 0x20);  // the first section: the header
}

TEST_CASE("A port that leaves the system disconnects the editor")
{
    // What closing G1-Emu does to the editor: its ports vanish. Needs a MIDI
    // system that can make virtual ports (ALSA, CoreMIDI); skipped elsewhere.
    auto synthOut = juce::MidiOutput::createNewDevice("NME test synth out");
    auto synthIn = juce::MidiInput::createNewDevice("NME test synth in", nullptr);
    if (synthOut == nullptr || synthIn == nullptr)
        return;
    dispatchFor(200);

    const auto find = [](const juce::Array<juce::MidiDeviceInfo>& devices, const juce::String& name) {
        for (const auto& d : devices)
            if (d.name.contains(name))
                return d.identifier;
        return juce::String();
    };
    // Our virtual output is an input to everyone else, and the other way round.
    const auto inputId = find(juce::MidiInput::getAvailableDevices(), "NME test synth out");
    const auto outputId = find(juce::MidiOutput::getAvailableDevices(), "NME test synth in");
    REQUIRE(inputId.isNotEmpty());
    REQUIRE(outputId.isNotEmpty());

    juce::String lastStatus;  // before the connection: its destructor reports too
    ConnectionManager connection;
    connection.setStatusCallback([&lastStatus](const ConnectionManager::Status& status) {
        lastStatus = status.message;
    });
    REQUIRE(connection.connect(inputId, outputId));
    receive(connection.getProtocol(), NmCmd::IAm, {1, 3, 3});
    REQUIRE(connection.isConnected());

    synthOut.reset();
    for (int i = 0; i < 20 && connection.isConnected(); ++i)
        dispatchFor(100);

    CHECK_FALSE(connection.isConnected());
    CHECK(lastStatus.startsWith("MIDI port gone"));
}

TEST_CASE("A synth in its update mode answers but is not connected")
{
    // The boot ROM's update utility (Shift + Store at power-on) answers the
    // greeting with 7F where the OS puts its serial; it takes nothing but an
    // OS, so the opening sequence must not start, and the checksum's answer
    // must reach whoever is sending the update.
    ConnectionManager connection;
    Frames frames;
    auto& protocol = connection.getProtocol();
    protocol.setSendFunction([&frames](const std::vector<uint8_t>& frame) { frames.push_back(frame); });
    bool accepted = false;
    connection.onRawSysEx = [&accepted](const uint8_t* data, size_t length) {
        accepted = accepted || OsUpdate::isChecksumAccepted(data, length);
    };

    receive(protocol, NmCmd::IAm, {1, 3, 3, 0x7F, 1, 8, 1});
    CHECK_FALSE(connection.isConnected());
    CHECK(connection.isInUpdateMode());

    const uint8_t answer[] = {0xF0, 0x33, 0x00, 0x06, 0x7F, 0xF7};
    protocol.processIncoming(answer, sizeof(answer));
    CHECK(accepted);
    CHECK_FALSE(connection.isConnected());

    // Restarted with its new OS: a normal greeting connects as ever
    receive(protocol, NmCmd::IAm, {1, 3, 3});
    CHECK(connection.isConnected());
    CHECK_FALSE(connection.isInUpdateMode());
}

// A patch built through the MCP bridge one step at a time (2026-12-15): add_module returns as soon as
// its NewModule is queued, so the set_parameter calls that followed went out before the modules they
// were for existed on the synth. The synth drops a ParameterChange for a module it does not have, the
// NewModule then made the module with its defaults, and the patch played other values than the editor
// showed (the recorded PC Port stream: eight modules' parameters ahead of their NewModule). An edit
// the synth does not ACK waits behind the acked edits already queued, in order; with nothing queued it
// goes out at once, as before.
TEST_CASE("An edit sent while acked edits wait goes out after them, in order")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    frames.clear();

    const auto newModuleA = SysEx::encode(0x1f, 0, {0x01, 0x18, 0x01});   // stand-ins: what matters is the order
    const auto newModuleB = SysEx::encode(0x1f, 0, {0x01, 0x18, 0x02});
    connection.sendAckedSysEx(newModuleA);
    connection.sendAckedSysEx(newModuleB);
    REQUIRE(frames.size() == 1);

    connection.sendParameter(0, 1, 2, 0, 40);         // module B's: it waits for B
    connection.sendParameter(0, 1, 2, 0, 41);         // the same parameter again: one message, the last value
    connection.sendParameter(0, 1, 2, 1, 7);
    const auto knob = SysEx::encode(0x17, 0, {0x01, 0x25, 0x01, 0x02, 0x00});
    connection.sendEdit(knob);
    CHECK(frames.size() == 1);

    receive(connection.getProtocol(), NmCmd::ACK, {1, 0x7f, 1});
    REQUIRE(frames.size() == 2);
    CHECK(frames[1] == newModuleB);

    receive(connection.getProtocol(), NmCmd::ACK, {1, 0x7f, 1});
    REQUIRE(frames.size() == 5);
    const auto params = [&frames](size_t k) {
        const auto m = SysEx::decode(frames[k].data(), frames[k].size());
        CHECK(m.cc == NmCmd::ParameterChange);
        return std::vector<uint8_t>(m.payload.begin(), m.payload.begin() + std::min<size_t>(6, m.payload.size()));
    };
    CHECK(params(2) == std::vector<uint8_t>{1, 0x40, 1, 2, 0, 41});
    CHECK(params(3) == std::vector<uint8_t>{1, 0x40, 1, 2, 1, 7});
    CHECK(frames[4] == knob);
    CHECK(connection.isAckedQueueIdle());

    // Nothing queued: straight out, as before.
    connection.sendParameter(0, 1, 2, 0, 50);
    REQUIRE(frames.size() == 6);
    CHECK(params(5) == std::vector<uint8_t>{1, 0x40, 1, 2, 0, 50});
}

// LOCAL: a patch open in the editor only. Undo, the inspector and the assignments used to reach
// the synth's slot all the same, which holds another patch (2026-12-25).
TEST_CASE("Nothing edited in a LOCAL slot reaches the synth, and the other slots still do")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    connection.setSlotDetached(1, true);
    frames.clear();

    const auto edit = [&connection](int slot) {
        connection.sendParameter(slot, 1, 2, 0, 40);
        connection.sendParameterFromUser(slot, 1, 2, 0, 41);
        connection.queueParameter(slot, 1, 2, 1, 7);
        connection.sendEdit(SysEx::encode(0x17, slot, {0x01, 0x25, 0x01, 0x02, 0x00}));
        connection.sendPatchTitle(slot, "Other");
        connection.sendModuleTitle(slot, 1, 2, "Osc");
        dispatchFor(120);
    };
    edit(1);
    CHECK(frames.empty());

    edit(2);
    CHECK(frames.size() >= 6);
    for (const auto& f : frames)
        CHECK((f[2] & 0x03) == 2);
    receive(connection.getProtocol(), NmCmd::ACK, {0, 0x7f, 0});

    // A change waiting its turn when the slot turns LOCAL does not go out either.
    connection.setSlotDetached(1, false);
    frames.clear();
    connection.queueParameter(1, 1, 2, 1, 9);
    connection.setSlotDetached(1, true);
    dispatchFor(120);
    CHECK(frames.empty());

    connection.setSlotDetached(1, false);
    connection.sendParameter(1, 1, 2, 0, 42);
    CHECK(frames.size() == 1);
}

// The G1 answers each assignment, and of 18 sent together it kept ten and dropped the Store right
// behind them: one Store in three was lost with a patch full of knobs (2026-12-26).
TEST_CASE("After an upload its knob assignments go out one by one, and a Store waits for them")
{
    Frames frames;
    ConnectionManager connection;
    connectRecorder(connection, frames);
    receive(connection.getProtocol(), NmCmd::ACK, {3, 0x7f, 3});   // the focused slot, A, has pid 3
    Patch patch;
    for (int k = 0; k < 3; ++k)
        patch.knobAssignments[static_cast<size_t>(k)] = { true, 1, k + 1, 0 };
    const auto store = SysEx::encode(0x17, 2, {0x41, 0x0b, 2, 8, 60});
    connection.setUploadCompleteCallback([&] { connection.sendAckedSysEx(store); });
    connection.uploadPatch(2, patch);
    receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
    frames.clear();
    dispatchFor(200);
    REQUIRE_FALSE(connection.isUploadingPatch());

    for (int k = 0; k < 3; ++k)
    {
        REQUIRE(frames.size() == static_cast<size_t>(k + 1));
        CHECK(frames.back()[4] == 5);
        CHECK(frames.back()[5] == 0x25);
        receive(connection.getProtocol(), NmCmd::ACK, {5, 0x7f, 5});
    }
    REQUIRE(frames.size() == 4);
    CHECK(frames.back() == store);
    CHECK(connection.getPatchId(2) == 5);
    CHECK(connection.getPatchId(0) == 3);   // not slot C's

    // What ends the Store is the entry it wrote, not an ACK: then the next edit goes out.
    const auto next = SysEx::encode(0x17, 2, {5, 0x25, 1, 0, 0x20});
    connection.sendAckedSysEx(next);
    CHECK(frames.size() == 4);
    std::vector<uint8_t> entry {1, 0x13, 0x4e, 0x05, 0x16, 0x00, 0x03, 8, 60, 'A', 'l', 'f', 'a', 0, 5};
    receive(connection.getProtocol(), NmCmd::ACK, entry);
    REQUIRE(frames.size() == 5);
    CHECK(frames.back() == next);
}

// How many times the patch of `slot` was asked for (RequestPatch, not its sections).
static int patchAsksFor(const Frames& frames, int slot)
{
    int asks = 0;
    for (const auto& frame : frames)
    {
        const auto decoded = SysEx::decode(frame.data(), frame.size());
        if (decoded.cc == NmCmd::PatchHandling && decoded.slot == slot && decoded.payload.size() >= 2
            && decoded.payload[0] == 0x41 && decoded.payload[1] == 0x35)
            ++asks;
    }
    return asks;
}

TEST_CASE("The slot on screen is read after connecting, though the synth never announces it")
{
    Frames frames;
    ConnectionManager connection;
    connection.setPatchDataCallback([](const auto&, int) {});
    connectRecorder(connection, frames);
    auto& protocol = connection.getProtocol();

    SUBCASE("the synth's settings put it first in the queue")
    {
        // A G1's settings reply (test_synth_settings_clock.cpp), slot A in focus.
        receive(protocol, 0x1f, { 0x01, 0x01, 0x40, 0x1f, 0x77, 0x44, 0x0c, 0x01, 0x40, 0x26, 0x5b, 0x6c, 0x47,
                                  0x2b, 0x31, 0x42, 0x72, 0x00, 0x00, 0x03, 0x30, 0x08, 0x6c, 0x04, 0x1b, 0x01,
                                  0x46, 0x60, 0x70, 0x40, 0x24, 0x00, 0x05, 0x00, 0x40, 0x00, 0x00, 0x00 });
        REQUIRE(connection.getCurrentSlot() == 0);
        CHECK(patchAsksFor(frames, 0) == 1);
        // And the 3-second fallback does not ask again.
        dispatchFor(200);
        CHECK(patchAsksFor(frames, 0) == 1);
    }
    SUBCASE("another slot is on the wire when the fallback comes round")
    {
        dispatchFor(2600);
        connection.requestPatch(1);
        receive(protocol, NmCmd::ACK, { 0x0b, 0x36, 0x0b });
        dispatchFor(700);
        CHECK(patchAsksFor(frames, 1) == 1);
        CHECK(patchAsksFor(frames, 0) == 0);

        for (int i = 0; i < GetPatchMessage::NumSections; ++i)
            receive(protocol, 0x1f, { 0x0b, 0x7f, 0x7f });
        REQUIRE_FALSE(connection.isFetchingPatch());
        dispatchFor(500);
        CHECK(patchAsksFor(frames, 0) == 1);
    }
}
