#include <doctest.h>
#include "midi/VariationsLink.h"
#include "model/PatchVariations.h"

TEST_CASE("the variations cross the direct link as they were")
{
    PatchVariations vars;
    for (int slot : { 0, 7 })
    {
        vars.slots[slot].filled = true;
        vars.slots[slot].morphValues = { 1, 2, 3, 127 };
        for (int i = 0; i < 1200; ++i)
            vars.slots[slot].entries.push_back({ i % 2, i / 10, i % 10, (i * 7 + slot) % 128 });
    }
    vars.activeIndex = 7;
    const auto text = varToText(vars);

    const auto wire = VariationsLink::encode({ VariationsLink::Text, 12345, text });
    REQUIRE(wire.front() == 0xf0);
    REQUIRE(wire.back() == 0xf7);
    for (size_t i = 1; i + 1 < wire.size(); ++i)
        REQUIRE(wire[i] < 0x80);
    CHECK(wire.size() < 64 * 1024);

    const auto back = VariationsLink::decode(wire);
    REQUIRE(back.has_value());
    CHECK(back->sequence == 12345);
    CHECK(back->text == text);

    // Cut short, it is not taken as fewer variations.
    auto cut = wire;
    cut.erase(cut.end() - 40, cut.end() - 1);
    CHECK_FALSE(VariationsLink::decode(cut).has_value());
}

TEST_CASE("no variations is a message too, and a Clavia one is not")
{
    const auto none = VariationsLink::decode(VariationsLink::encode({ VariationsLink::Text, 1, {} }));
    REQUIRE(none.has_value());
    CHECK(none->text.isEmpty());
    CHECK_FALSE(VariationsLink::decode({ 0xf0, 0x33, 0x00, 0x06, 0x01, 0x03, 0x03, 0x40, 0xf7 }).has_value());
    CHECK(VariationsLink::isHost("AG1TEK"));
    CHECK_FALSE(VariationsLink::isHost("G1-Emu 1"));
}
