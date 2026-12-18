#include <doctest.h>
#include "midi/ConnectionManager.h"
#include "model/ModuleDescriptions.h"
#include "model/Patch.h"
#include "sync/PatchSynchronizer.h"
#include "ui/CableLift.h"
#include "undo/PatchActions.h"

// Pulling a cable off a connector (#67, beta feedback 2026-12-16): a drop on the
// bare canvas takes it out, a drop on another connector moves it, anything else
// puts it back. Driven through the production path the canvas uses (CableLift,
// the canvas's own undo actions, the real synchronizer), with the frames recorded
// off the protocol instead of going out of a MIDI port.

static ModuleDescriptions& descriptions()
{
    static ModuleDescriptions descs;
    static bool loaded = descs.loadFromFile(
        juce::File(NME_TEST_DATA_DIR).getChildFile("modules.xml"));
    REQUIRE(loaded);
    return descs;
}

namespace
{
constexpr uint8_t kCableInsert = 0x50;
constexpr uint8_t kCableDelete = 0x51;

void receive(NmProtocol& protocol, int cc, const std::vector<uint8_t>& payload)
{
    const auto frame = SysEx::encode(cc, 0, payload, cc != NmCmd::IAm);
    protocol.processIncoming(frame.data(), frame.size());
}

struct Rig
{
    static constexpr int slot = 0;
    static constexpr int section = 1;

    ConnectionManager connection;
    std::vector<std::vector<uint8_t>> frames;
    Patch patch;
    std::unique_ptr<PatchSynchronizer> sync;
    juce::UndoManager undo;
    std::unique_ptr<UndoContext> ctx;
    Module* source = nullptr;   // Constant
    Module* sink = nullptr;     // 2Output
    Connector* out = nullptr;
    Connector* in0 = nullptr;
    Connector* in1 = nullptr;

    Rig()
    {
        connection.getProtocol().setSendFunction(
            [this](const std::vector<uint8_t>& f) { frames.push_back(f); });
        receive(connection.getProtocol(), NmCmd::IAm, {1, 3, 3});
        REQUIRE(connection.isConnected());

        source = patch.createModule(section, descriptions().getModuleByName("Constant")->index,
                                    0, 0, "Constant", descriptions());
        sink = patch.createModule(section, descriptions().getModuleByName("2Output")->index,
                                  1, 0, "2Output", descriptions());
        REQUIRE(source != nullptr);
        REQUIRE(sink != nullptr);
        for (auto& c : source->getConnectors())
            if (c.getDescriptor()->isOutput) { out = &c; break; }
        for (auto& c : sink->getConnectors())
            if (!c.getDescriptor()->isOutput)
            {
                if (in0 == nullptr) in0 = &c;
                else if (in1 == nullptr) in1 = &c;
            }
        REQUIRE(out != nullptr);
        REQUIRE(in0 != nullptr);
        REQUIRE(in1 != nullptr);
        container().addConnection(out, in0);

        sync = std::make_unique<PatchSynchronizer>(patch, connection, slot);
        sync->enable();
        ctx.reset(new UndoContext { patch, connection, sync, descriptions(),
                                    [] {}, [] {}, nullptr, nullptr, nullptr, slot });
        frames.clear();
    }

    ModuleContainer& container() { return patch.getContainer(section); }

    // What the canvas wires its cableDeletedCallback to (MainComponent).
    CableLift::DeleteReport report()
    {
        return [this](int sec, int om, int oc, bool oo, int im, int ic, bool io)
        {
            undo.perform(new DeleteCableAction(*ctx, sec, om, oc, oo, im, ic, io, true));
        };
    }

    // The structural queue sends one frame and waits for the synth's ACK.
    void ack()
    {
        receive(connection.getProtocol(), NmCmd::ACK, {0, 0x7f, 0});
        juce::MessageManager::getInstance()->runDispatchLoopUntil(50);
    }

    std::vector<uint8_t> kinds() const
    {
        std::vector<uint8_t> k;
        for (auto& f : frames)
            if (f.size() > 5 && (f[2] >> 2) == 0x17) k.push_back(f[5]);
        return k;
    }

    bool has(Connector* a, Connector* b) const
    {
        for (auto& c : patch.getContainer(section).getConnections())
            if (c.output == a && c.input == b) return true;
        return false;
    }
};
}  // namespace

TEST_CASE("what a press on a connector does, in each cable-drag mode")
{
    using CableLift::Mode;
    using CableLift::liftsOnPress;
    // args: mode, hasCable, shift, ctrlCmdOrAlt, doubleClick

    // NME (the default): unchanged. A drag starts a new cable, Ctrl/Cmd/Alt+drag
    // lifts one, a double-click is nothing special.
    CHECK_FALSE(liftsOnPress(Mode::Nme, true,  false, false, false));
    CHECK      (liftsOnPress(Mode::Nme, true,  false, true,  false));
    CHECK_FALSE(liftsOnPress(Mode::Nme, true,  false, false, true));
    CHECK_FALSE(liftsOnPress(Mode::Nme, true,  true,  false, false));

    // Clavia (manual 3.0, p. 26): a drag starts a new cable; Ctrl/Alt (Cmd) or a
    // double-click-hold lifts one.
    CHECK_FALSE(liftsOnPress(Mode::Clavia, true, false, false, false));
    CHECK      (liftsOnPress(Mode::Clavia, true, false, true,  false));
    CHECK      (liftsOnPress(Mode::Clavia, true, false, false, true));
    CHECK_FALSE(liftsOnPress(Mode::Clavia, true, true,  false, false));

    // Drag off: a plain drag lifts, Shift+drag starts a new cable.
    CHECK      (liftsOnPress(Mode::DragOff, true, false, false, false));
    CHECK      (liftsOnPress(Mode::DragOff, true, false, true,  false));
    CHECK_FALSE(liftsOnPress(Mode::DragOff, true, true,  false, false));

    // A free connector always starts a cable.
    for (auto m : { Mode::Nme, Mode::Clavia, Mode::DragOff })
        CHECK_FALSE(liftsOnPress(m, false, false, true, true));
}

TEST_CASE("what letting go of a lifted cable does, in each cable-drag mode")
{
    using CableLift::Drop;
    using CableLift::Mode;
    for (auto m : { Mode::Nme, Mode::Clavia, Mode::DragOff })
    {
        CAPTURE(static_cast<int>(m));
        CHECK(CableLift::decide(m, true,  true,  true,  false) == Drop::Move);     // a connector that takes it
        CHECK(CableLift::decide(m, true,  true,  true,  true)  == Drop::PutBack);  // back where it came from
        CHECK(CableLift::decide(m, true,  true,  false, false) == Drop::PutBack);  // a connector that cannot take it
        CHECK(CableLift::decide(m, false, false, false, false) == Drop::PutBack);  // off the canvas
    }
    // The bare canvas: NME puts it back as it always has; Clavia and Drag off pull it out.
    CHECK(CableLift::decide(Mode::Nme,     true, false, false, false) == Drop::PutBack);
    CHECK(CableLift::decide(Mode::Clavia,  true, false, false, false) == Drop::Remove);
    CHECK(CableLift::decide(Mode::DragOff, true, false, false, false) == Drop::Remove);
    CHECK_FALSE(CableLift::dropRemoves(Mode::Nme));   // and no Esc abort either: NME unchanged
}

TEST_CASE("the saved mode reads back, and an unknown value is NME")
{
    using CableLift::Mode;
    CHECK(CableLift::modeFromInt(0) == Mode::Nme);
    CHECK(CableLift::modeFromInt(1) == Mode::Clavia);
    CHECK(CableLift::modeFromInt(2) == Mode::DragOff);
    CHECK(CableLift::modeFromInt(7) == Mode::Nme);
    CHECK(CableLift::modeFromInt(-1) == Mode::Nme);
}

TEST_CASE("grabbing either end of a cable carries it from the other end")
{
    Rig rig;
    auto fromInput = CableLift::pick(rig.container(), Rig::section, rig.in0);
    CHECK(fromInput.anchor == rig.out);
    CHECK(fromInput.lifted.out == rig.out);
    CHECK(fromInput.lifted.in == rig.in0);

    auto fromOutput = CableLift::pick(rig.container(), Rig::section, rig.out);
    CHECK(fromOutput.anchor == rig.in0);

    CHECK(CableLift::pick(rig.container(), Rig::section, rig.in1).anchor == nullptr);
    CHECK(rig.frames.empty());   // picking changes nothing
    CHECK(rig.has(rig.out, rig.in0));
}

TEST_CASE("a lifted cable dropped on the canvas is removed: one CableDelete, one undo step")
{
    Rig rig;
    auto grab = CableLift::pick(rig.container(), Rig::section, rig.in0);
    REQUIRE(grab.anchor != nullptr);

    rig.undo.beginNewTransaction("Delete Cable");
    CableLift::commitRemove(rig.container(), grab.lifted, rig.report());
    CHECK_FALSE(rig.has(rig.out, rig.in0));
    CHECK(rig.kinds() == std::vector<uint8_t>{ kCableDelete });

    rig.ack();
    rig.frames.clear();
    REQUIRE(rig.undo.undo());
    CHECK(rig.has(rig.out, rig.in0));
    CHECK(rig.kinds() == std::vector<uint8_t>{ kCableInsert });
}

TEST_CASE("a lifted cable dropped on another input moves: CableDelete then CableInsert, one undo step")
{
    Rig rig;
    auto grab = CableLift::pick(rig.container(), Rig::section, rig.in0);
    REQUIRE(grab.anchor == rig.out);

    rig.undo.beginNewTransaction("Move Cable");
    CableLift::commitMove(rig.container(), grab.lifted, rig.out, rig.in1, rig.report());
    // The canvas reports the new cable itself, as for a plain cable drag.
    rig.undo.perform(new AddCableAction(*rig.ctx, Rig::section,
        rig.source->getContainerIndex(), rig.out->getDescriptor()->index, true,
        rig.sink->getContainerIndex(), rig.in1->getDescriptor()->index, false, true));

    CHECK_FALSE(rig.has(rig.out, rig.in0));
    CHECK(rig.has(rig.out, rig.in1));
    rig.ack();   // the insert waits for the delete's ACK
    CHECK(rig.kinds() == std::vector<uint8_t>{ kCableDelete, kCableInsert });

    rig.ack();
    REQUIRE(rig.undo.undo());
    CHECK(rig.has(rig.out, rig.in0));
    CHECK_FALSE(rig.has(rig.out, rig.in1));
    CHECK_FALSE(rig.undo.canUndo());
}
