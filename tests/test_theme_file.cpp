#include <doctest.h>
#include "ui/ThemeFile.h"

// Issue #90: themes as files.

TEST_CASE("colour strings: #rrggbb and #aarrggbb, nothing else")
{
    juce::Colour c;
    CHECK(ThemeFile::colourFromString("#2c7fff", c));
    CHECK(c == juce::Colour(0xff2c7fff));
    CHECK(ThemeFile::colourFromString("  #802c7fff ", c));
    CHECK(c.getAlpha() == 0x80);
    CHECK(ThemeFile::colourFromString("2C7FFF", c));        // the # is optional

    CHECK_FALSE(ThemeFile::colourFromString("#2c7ff", c));  // 5 digits
    CHECK_FALSE(ThemeFile::colourFromString("#gg7fff", c));
    CHECK_FALSE(ThemeFile::colourFromString("", c));

    CHECK(ThemeFile::colourToString(juce::Colour(0xff2c7fff)) == "#2c7fff");
    CHECK(ThemeFile::colourToString(juce::Colour(0x802c7fff)) == "#802c7fff");
    CHECK(ThemeFile::colourToString(juce::Colour(0x00000000)) == "#00000000");   // transparent moduleBg
}

TEST_CASE("every built-in theme survives being written and read back")
{
    for (int i = 0; i < ThemeRegistry::builtinCount(); ++i)
    {
        const auto& t = ThemeRegistry::get(i);
        const auto json = ThemeFile::toJson(t);

        EditorTheme back;
        juce::String error;
        REQUIRE_MESSAGE(ThemeFile::fromJson(json, t, back, error), t.name << ": " << error);
        CHECK(back.name == t.name);
        // Same text again means every colour, the morph colours and the texture flag came back.
        CHECK_MESSAGE(ThemeFile::toJson(back) == json, t.name);
    }
}

TEST_CASE("a half-written theme file keeps the base's values for what it leaves out")
{
    const auto* dark = ThemeRegistry::findBuiltin("Dark");
    REQUIRE(dark != nullptr);

    EditorTheme t;
    juce::String error;
    const juce::String text = R"({
        "format": 1, "name": "Mine", "base": "Dark",
        "app":    { "backgroundMain": "#102030" },
        "canvas": { "knobArc": "#ff8800", "knobBase": "not a colour",
                    "morphColor": ["#010203"] }
    })";
    REQUIRE(ThemeFile::fromJson(text, *dark, t, error));
    CHECK(t.name == "Mine");
    CHECK(t.app.backgroundMain == juce::Colour(0xff102030));
    CHECK(t.app.textPrimary == dark->app.textPrimary);

    const auto saved = AppTheme::palette();
    AppTheme::setPalette(dark->app);
    const auto base = dark->makeCanvas();
    AppTheme::setPalette(saved);

    const auto cs = t.makeCanvas();
    CHECK(cs.knobArc == juce::Colour(0xffff8800));
    CHECK(cs.knobBase == base.knobBase);            // bad colour: skipped
    CHECK(cs.morphColor[0] == juce::Colour(0xff010203));
    CHECK(cs.morphColor[1] == base.morphColor[1]);  // short array: the rest kept
    CHECK(cs.gridBackground == base.gridBackground);
}

TEST_CASE("the file's base picks the built-in it falls back to")
{
    const auto* classic = ThemeRegistry::findBuiltin("Nord Classic");
    const auto* dark = ThemeRegistry::findBuiltin("Dark");
    REQUIRE(classic != nullptr);
    REQUIRE(dark != nullptr);

    EditorTheme t;
    juce::String error;
    REQUIRE(ThemeFile::fromJson(R"({"format":1,"name":"X","base":"Nord Classic"})", *dark, t, error));
    CHECK(t.app.textPrimary == classic->app.textPrimary);

    // An unknown base falls back to the one the caller gives.
    REQUIRE(ThemeFile::fromJson(R"({"format":1,"name":"Y","base":"Nope"})", *dark, t, error));
    CHECK(t.app.textPrimary == dark->app.textPrimary);
}

TEST_CASE("files that are not themes are refused")
{
    const auto* dark = ThemeRegistry::findBuiltin("Dark");
    EditorTheme t;
    juce::String error;
    CHECK_FALSE(ThemeFile::fromJson("not json", *dark, t, error));
    CHECK_FALSE(ThemeFile::fromJson("[1,2]", *dark, t, error));
    CHECK_FALSE(ThemeFile::fromJson(R"({"format":99,"name":"X"})", *dark, t, error));
    CHECK_FALSE(ThemeFile::fromJson(R"({"format":1})", *dark, t, error));   // no name
}

TEST_CASE("themes are found by name, the saved choice")
{
    CHECK(ThemeRegistry::indexOfName("Dark") == 1);
    CHECK(ThemeRegistry::indexOfName("Animatek") == ThemeRegistry::builtinCount() - 2);
    CHECK(ThemeRegistry::indexOfName("Mono") == ThemeRegistry::builtinCount() - 1);
    // Its old name, as an old setting or theme file says it, finds it under the new one.
    CHECK(ThemeRegistry::indexOfName("Animatek Rack") == ThemeRegistry::indexOfName("Animatek"));
    CHECK(ThemeRegistry::findBuiltin("Animatek Rack") == ThemeRegistry::findBuiltin("Animatek"));
    CHECK(ThemeRegistry::currentName("Nord") == "Nord");
    CHECK(ThemeRegistry::indexOfName("No such theme") == -1);
}

TEST_CASE("the theme editor's entries edit a doc and the sequencer colours survive a file")
{
    auto doc = ThemeFile::makeDoc(ThemeRegistry::get(0));
    for (const auto& e : ThemeFile::entries())
        CHECK_NOTHROW(ThemeFile::colourRef(doc, e));

    doc.name = "Edited";
    doc.canvas.stepOn = juce::Colour(0xffff8800);
    doc.canvas.seqNote = juce::Colour(0xff00aaff);
    doc.canvas.morphColor[2] = juce::Colour(0xffabcdef);
    const auto theme = ThemeFile::makeTheme(doc);

    EditorTheme back;
    juce::String error;
    REQUIRE(ThemeFile::fromJson(ThemeFile::toJson(theme, ThemeRegistry::get(0).name), ThemeRegistry::get(0), back, error));
    const auto cs = back.makeCanvas();
    CHECK(cs.stepOn == juce::Colour(0xffff8800));
    CHECK(cs.seqNote == juce::Colour(0xff00aaff));
    CHECK(cs.morphColor[2] == juce::Colour(0xffabcdef));
    CHECK(cs.sliderGrip.isTransparent());   // left automatic
}

TEST_CASE("a theme's render style is written and read back, only the keys it sets")
{
    const auto* dark = ThemeRegistry::findBuiltin("Dark");
    REQUIRE(dark != nullptr);

    EditorTheme t;
    juce::String error;
    REQUIRE(ThemeFile::fromJson(R"({ "format": 1, "name": "Flat", "base": "Dark",
                                     "render": { "flatKnobs": true, "knobStyle": 7, "wireframe": "yes" } })",
                                *dark, t, error));
    CHECK(t.render.flatKnobs == std::optional<bool>(true));
    CHECK_FALSE(t.render.knobStyle.has_value());   // out of range
    CHECK_FALSE(t.render.wireframe.has_value());   // not a bool
    CHECK_FALSE(t.render.hardwareLook.has_value());

    EditorTheme back;
    REQUIRE(ThemeFile::fromJson(ThemeFile::toJson(t, "Dark"), *dark, back, error));
    CHECK(back.render.flatKnobs == std::optional<bool>(true));
    CHECK_FALSE(back.render.hardwareLook.has_value());

    // A theme that sets none writes no "render", and a file without one sets none.
    CHECK_FALSE(ThemeFile::toJson(*dark).contains("\"render\""));
    REQUIRE(ThemeFile::fromJson(R"({ "format": 1, "name": "Plain", "base": "Animatek Rack" })", *dark, t, error));
    CHECK_FALSE(t.render.any());   // not inherited from the base
}

TEST_CASE("Animatek turns flat knobs on, and leaving it gives the user's style back")
{
    const auto* rack = ThemeRegistry::findBuiltin("Animatek");
    const auto* nord = ThemeRegistry::findBuiltin("Nord");
    REQUIRE(rack != nullptr);
    REQUIRE(nord != nullptr);
    CHECK(rack->render.flatKnobs == std::optional<bool>(true));
    CHECK_FALSE(nord->render.any());

    RenderStyle mine;
    mine.hardwareLook = true;
    mine.knobStyle = 1;
    std::optional<RenderStyle> saved;

    auto s = ThemeRegistry::switchRender(mine, saved, rack->render);
    CHECK(s.flatKnobs);
    CHECK(s.hardwareLook);          // a key the theme leaves out stays the user's
    CHECK(s.knobStyle == 1);
    REQUIRE(saved.has_value());
    CHECK(*saved == mine);

    // Toggled by hand while on the theme, then another theme that sets none.
    s.wireframe = true;
    s = ThemeRegistry::switchRender(s, saved, nord->render);
    CHECK(s == mine);
    CHECK_FALSE(saved.has_value());

    // From one theme that sets a style to another: the first one's keys do not carry over.
    ThemeRender wire;
    wire.wireframe = true;
    s = ThemeRegistry::switchRender(mine, saved, rack->render);
    s = ThemeRegistry::switchRender(s, saved, wire);
    CHECK(s.wireframe);
    CHECK_FALSE(s.flatKnobs);
    CHECK(*saved == mine);

    // No theme involved: nothing changes.
    std::optional<RenderStyle> none;
    CHECK(ThemeRegistry::switchRender(mine, none, nord->render) == mine);
    CHECK_FALSE(none.has_value());
}

TEST_CASE("an official file under a built-in's old name does not come back as a user theme")
{
    std::vector<EditorTheme> all;
    for (int i = 0; i < ThemeRegistry::builtinCount(); ++i)
        all.push_back(*ThemeRegistry::findBuiltin(ThemeRegistry::get(i).name));
    EditorTheme old = all.back();
    old.name = "Animatek Rack";
    old.official = true;
    EditorTheme mine = all.back();
    mine.name = "Animatek Rack";   // a user's own file of that name stays
    mine.official = false;
    ThemeRegistry::mergeUserThemes(all, { old, mine });
    REQUIRE(static_cast<int>(all.size()) == ThemeRegistry::builtinCount() + 1);
    CHECK(all.back().name == "Animatek Rack");
    CHECK_FALSE(all.back().official);
}
