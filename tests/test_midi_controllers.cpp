#include <doctest.h>
#include "model/MidiControllers.h"
#include "undo/PatchActions.h"

TEST_CASE("a typed number finds that controller first, then the ones it begins")
{
    CHECK(MidiControllers::find("74") == std::vector<int> { 74 });
    CHECK(MidiControllers::find("7") == std::vector<int> { 7, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79 });
    CHECK(MidiControllers::find("11").front() == 11);
    CHECK(MidiControllers::find("11").size() == 11);   // 11 and 110-119
    CHECK(MidiControllers::find("0") == std::vector<int> { 0 });
    CHECK(MidiControllers::find("007") == MidiControllers::find("7"));
    for (const char* text : { "CC 74", "cc74", "#74", " 74 " })
        CHECK(MidiControllers::find(text) == std::vector<int> { 74 });
    CHECK(MidiControllers::find("120").empty());
    CHECK(MidiControllers::find("99999999999999999999").empty());
}

TEST_CASE("typed words find a controller by its name, or by what it is also called")
{
    auto first = [](const char* text) { const auto f = MidiControllers::find(text); return f.empty() ? -1 : f.front(); };
    CHECK(first("cutoff") == 74);
    CHECK(first("brightness") == 74);
    CHECK(first("reso") == 71);
    CHECK(first("mod wheel") == 1);
    CHECK(first("wheel mod") == 1);
    CHECK(first("Reverb") == 91);
    CHECK(first("chorus") == 93);
    CHECK(first("sustain") == 64);
    CHECK(first("zzz") == -1);
    CHECK(MidiControllers::find("filter") == std::vector<int> { 71, 74 });
    // "pedal" is in the name of some and only another word for others: names first
    CHECK(MidiControllers::find("pedal") == std::vector<int> { 4, 64, 67, 11, 66, 69 });
}

TEST_CASE("with nothing typed every controller is there, in order")
{
    const auto all = MidiControllers::find("  ");
    REQUIRE(all.size() == MidiControllers::count);
    for (int cc = 0; cc < MidiControllers::count; ++cc)
        CHECK(all[(size_t)cc] == cc);

    // The two the synth keeps, which the original editor did not offer either
    CHECK(MidiControllers::isReserved(32));
    CHECK(MidiControllers::isReserved(64));
    CHECK_FALSE(MidiControllers::isReserved(74));
}

TEST_CASE("a MIDI controller drives one parameter: whoever had it loses it, in the same undo step")
{
    Patch patch;
    ConnectionManager connection;   // never connected, so the actions send nothing
    std::unique_ptr<PatchSynchronizer> sync;
    ModuleDescriptions descriptions;
    UndoContext ctx { patch, connection, sync, descriptions, [] {}, [] {}, nullptr, nullptr, nullptr, 0 };
    juce::UndoManager undo;

    auto cc = [&](int module, int param)
    {
        std::vector<int> found;
        for (const auto& ca : patch.ctrlAssignments)
            if (ca.section == 1 && ca.module == module && ca.param == param)
                found.push_back(ca.control);
        return found;
    };

    assignMidiController(undo, ctx, 1, 1, 0, 74);
    assignMidiController(undo, ctx, 1, 2, 5, 20);
    CHECK(cc(1, 0) == std::vector<int> { 74 });
    CHECK(cc(2, 5) == std::vector<int> { 20 });

    assignMidiController(undo, ctx, 1, 2, 5, 74);
    CHECK(cc(1, 0).empty());
    CHECK(cc(2, 5) == std::vector<int> { 74 });

    REQUIRE(undo.undo());
    CHECK(cc(1, 0) == std::vector<int> { 74 });
    CHECK(cc(2, 5) == std::vector<int> { 20 });
    REQUIRE(undo.redo());
    CHECK(cc(1, 0).empty());
    CHECK(cc(2, 5) == std::vector<int> { 74 });

    // The one it already has is not a change, and leaves nothing to undo
    assignMidiController(undo, ctx, 1, 2, 5, 74);
    REQUIRE(undo.undo());
    CHECK(cc(2, 5) == std::vector<int> { 20 });

    assignMidiController(undo, ctx, 1, 2, 5, -1);
    CHECK(cc(2, 5).empty());
    REQUIRE(undo.undo());
    CHECK(cc(2, 5) == std::vector<int> { 20 });
    CHECK(patch.ctrlAssignments.size() == 2);
}
