#include <doctest.h>
#include "model/ModuleDescriptions.h"
#include "model/Patch.h"
#include "model/PchFileIO.h"

// A patch kept outside a file (a plugin keeps it in its host's project): readText()
// and writeText() are readFile() and writeFile() without the file, so what one pair
// writes the other reads.

static ModuleDescriptions& descriptions()
{
    static ModuleDescriptions descs;
    static bool loaded = descs.loadFromFile(
        juce::File(NME_TEST_DATA_DIR).getChildFile("modules.xml"));
    REQUIRE(loaded);
    return descs;
}

static const char* kText =
    "[Header]\r\n"
    "Version=Nord Modular patch 3.0\r\n"
    "0 127 0 127 2 0 0 1 4000 2 1 1 0 0 0 0 1 1 1 1 1 1 1 \r\n"
    "[/Header]\r\n"
    "[ModuleDump]\r\n"
    "1 \r\n"
    "1 7 0 0 \r\n"
    "2 4 1 0 \r\n"
    "[/ModuleDump]\r\n"
    "[CableDump]\r\n"
    "1 \r\n"
    "0 1 0 1 2 0 0 \r\n"
    "[/CableDump]\r\n"
    "[ParameterDump]\r\n"
    "1 \r\n"
    "1 7 10 52 64 0 64 0 0 0 0 0 0 \r\n"
    "2 4 3 127 0 0 \r\n"
    "[/ParameterDump]\r\n"
    "[NameDump]\r\n"
    "1 \r\n"
    "1 Osc\r\n"
    "2 Out\r\n"
    "[/NameDump]\r\n";

TEST_CASE("a patch read from text is the one read from a file")
{
    PchFileIO io(descriptions());
    auto patch = io.readText(kText, "Kept");
    REQUIRE(patch != nullptr);
    CHECK(patch->getName() == "Kept");
    CHECK(patch->getPolyVoiceArea().getModules().size() == 2);
    CHECK(patch->getPolyVoiceArea().getConnections().size() == 1);

    const juce::TemporaryFile temp(".pch");
    REQUIRE(io.writeFile(*patch, temp.getFile()));
    const auto text = io.writeText(*patch);
    CHECK(temp.getFile().loadFileAsString().replace("\r\n", "\n") == text);

    auto fromFile = io.readFile(temp.getFile());
    auto fromText = io.readText(text, "Kept");
    REQUIRE(fromFile != nullptr);
    REQUIRE(fromText != nullptr);
    CHECK(io.writeText(*fromFile) == text);
    CHECK(io.writeText(*fromText) == text);
}

TEST_CASE("no text is no patch")
{
    CHECK(PchFileIO(descriptions()).readText({}, "Nothing") == nullptr);
}

TEST_CASE("a module of a type nobody describes is left out and counted")
{
    PchFileIO io(descriptions());
    auto patch = io.readText(juce::String(kText).replace("1 7 0 0 \r\n", "1 9999 0 0 \r\n"), "Strange");
    REQUIRE(patch != nullptr);
    CHECK(io.unknownModules() == 1);
    CHECK(patch->getPolyVoiceArea().getModules().size() == 1);
    REQUIRE(io.readText(kText, "Known") != nullptr);
    CHECK(io.unknownModules() == 0);
}

TEST_CASE("a file with the patch written twice holds it once")
{
    PchFileIO io(descriptions());
    const auto once = io.readText(kText, "Twice");
    const auto twice = io.readText(juce::String(kText) + kText, "Twice");
    REQUIRE(once != nullptr);
    REQUIRE(twice != nullptr);
    CHECK(io.writeText(*twice) == io.writeText(*once));
}

// The piano roll's zoom and position start at 1 and 6: left at 0 they came back from
// a saved patch as something else, and the roll opened somewhere else.
TEST_CASE("a NoteSeqB nobody has scrolled opens where it was")
{
    PchFileIO io(descriptions());
    auto patch = io.readText(juce::String(kText).replace("2 4 1 0 \r\n", "2 4 1 0 \r\n3 90 2 0 \r\n"), "View");
    REQUIRE(patch != nullptr);
    CHECK(patch->getPolyVoiceArea().getModules().size() == 3);
    const auto text = io.writeText(*patch);
    auto again = io.readText(text, "View");
    REQUIRE(again != nullptr);
    CHECK(io.writeText(*again) == text);
}
