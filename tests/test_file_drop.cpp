#include <doctest.h>
#include "ui/FileDrop.h"

// What NME opens of the files dropped on its window or handed over by the
// system (the Dock icon, Finder's Open With). The opening is File > Open's own
// path; this is only the sorting.

using FileDrop::Kind;

TEST_CASE("patches and slot sets are known by their extension, case ignored")
{
    CHECK(FileDrop::kindOf("/a/Bass.pch") == Kind::Patch);
    CHECK(FileDrop::kindOf("/a/BASS.PCH") == Kind::Patch);
    CHECK(FileDrop::kindOf("/a/35 - BELLS++.Pch") == Kind::Patch);
    CHECK(FileDrop::kindOf("/a/Live.nmset") == Kind::SlotSet);
    CHECK(FileDrop::kindOf("/a/Live.NMSET") == Kind::SlotSet);
    CHECK(FileDrop::kindOf("/a/Bass.var") == Kind::Other);
    CHECK(FileDrop::kindOf("/a/Bass.pch.txt") == Kind::Other);
    CHECK(FileDrop::kindOf("/a/pch") == Kind::Other);
    CHECK(FileDrop::kindOf("/a/os.bin") == Kind::Other);
}

TEST_CASE("every dropped patch is opened, in drop order, each once; other files are left out")
{
    const auto p = FileDrop::plan({ "/a/B.pch", "/a/notes.txt", "/a/A.PCH", "/a/B.pch", "/a/B.var" });
    CHECK(p.slotSet.isEmpty());
    REQUIRE(p.patches.size() == 2);
    CHECK(p.patches[0] == "/a/B.pch");
    CHECK(p.patches[1] == "/a/A.PCH");
    CHECK(p.ignored == 2);
    CHECK_FALSE(p.isEmpty());
}

TEST_CASE("a slot set is opened alone: the first one, and patches beside it are left out")
{
    const auto p = FileDrop::plan({ "/a/A.pch", "/s/One.nmset", "/s/Two.nmset", "/a/B.pch" });
    CHECK(p.slotSet == "/s/One.nmset");
    CHECK(p.patches.isEmpty());
    CHECK(p.ignored == 3);
}

TEST_CASE("nothing NME opens makes an empty plan, so the window shows no drop hint")
{
    CHECK(FileDrop::plan({}).isEmpty());
    CHECK(FileDrop::plan({ "/a/x.wav", "/a/y.syx" }).isEmpty());
}

TEST_CASE("the paths JUCE hands over from the system, quoted when they hold a space")
{
    const auto paths = FileDrop::pathsFromCommandLine(
        "\"/Users/me/My Patches/Big Bass.pch\" /tmp/A.pch \"/s/Live set.nmset\"");
    REQUIRE(paths.size() == 3);
    CHECK(paths[0] == "/Users/me/My Patches/Big Bass.pch");
    CHECK(paths[1] == "/tmp/A.pch");
    CHECK(paths[2] == "/s/Live set.nmset");
    CHECK(FileDrop::pathsFromCommandLine("").isEmpty());
}
