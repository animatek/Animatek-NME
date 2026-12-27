#include <doctest.h>
#include "midi/ComputerKeys.h"
#include <initializer_list>

// Issue #124: with Caps Lock on, the computer keyboard plays the floater.

TEST_CASE("the middle row is the white keys, the row above the black ones")
{
    using ComputerKeys::offsetForKey;
    CHECK(offsetForKey('A') == 0);    // C
    CHECK(offsetForKey('W') == 1);    // C#
    CHECK(offsetForKey('S') == 2);    // D
    CHECK(offsetForKey('D') == 4);    // E
    CHECK(offsetForKey('F') == 5);    // F
    CHECK(offsetForKey('J') == 11);   // B
    CHECK(offsetForKey('K') == 12);   // the next C
    CHECK(offsetForKey(';') == 16);   // E above it
    CHECK(offsetForKey(0xF1) == 16);  // ñ, the same key on a Spanish layout
}

TEST_CASE("letters match in either case")
{
    using ComputerKeys::offsetForKey;
    CHECK(offsetForKey('a') == offsetForKey('A'));
    CHECK(offsetForKey('p') == 15);
}

TEST_CASE("Z and X shift the octave; other keys play nothing")
{
    using ComputerKeys::offsetForKey;
    CHECK(offsetForKey('Z') == ComputerKeys::octaveDown);
    CHECK(offsetForKey('x') == ComputerKeys::octaveUp);
    CHECK(offsetForKey('Q') == -1);
    CHECK(offsetForKey('1') == -1);
    CHECK(offsetForKey(' ') == -1);
}

// Issue #127: while Caps Lock plays, a slip onto a key next to the notes is not a shortcut.
TEST_CASE("the keys that type are not shortcuts while Caps Lock plays")
{
    using ComputerKeys::silencesShortcut;
    for (int c : std::initializer_list<int> { 'I', 'n', 'C', 'S', 'Z', '1', '8', '+', '-', ';', 0xF1 })
    {
        CAPTURE(c);
        CHECK(silencesShortcut(c, false, false));
        CHECK_FALSE(silencesShortcut(c, false, true));   // Ctrl, Cmd or Alt with it
    }
    CHECK(silencesShortcut('I', true, false));           // the Mutator takes its letters with Shift too
    CHECK(silencesShortcut('X', true, false));
    CHECK_FALSE(silencesShortcut('Z', true, false));     // Reset Zoom

    for (int c : { 8, 9, 13, 27, 32, 0x7F, 0x1000FFBE, 0x10025, 0xF700 })   // Backspace, Tab, Enter, Esc, Space, Del, F1, arrows
    {
        CAPTURE(c);
        CHECK_FALSE(silencesShortcut(c, false, false));
    }
}
