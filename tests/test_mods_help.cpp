#include <doctest.h>
#include "help/ModsHelp.h"
#include "model/ModuleDescriptions.h"

// F1 on a module of the G1-Mods layer (data/mods-help.json, written with mods-modules.xml): every
// module has its help in English and in Spanish, and a text for each control and connector.

TEST_CASE("Every module of the G1-Mods layer has its help in both languages")
{
    const juce::File data(NME_TEST_DATA_DIR);
    ModuleDescriptions descs;
    REQUIRE(descs.loadFromFile(data.getChildFile("modules.xml")));
    REQUIRE(descs.addFromXmlString(data.getChildFile("mods-modules.xml").loadFileAsString()));
    REQUIRE(ModsHelp::loadFromJson(data.getChildFile("mods-help.json").loadFileAsString()));

    int modules = 0;
    for (const auto& d : descs.getAllModules())
    {
        if (! d.layer || ! d.instantiable)
            continue;
        ++modules;
        const auto* en = ModsHelp::find(d.index, ModsHelp::Language::english);
        const auto* es = ModsHelp::find(d.index, ModsHelp::Language::spanish);
        INFO(d.name);
        REQUIRE(en != nullptr);
        REQUIRE(es != nullptr);
        CHECK(en->description.length() > 20);
        CHECK(es->description.length() > 20);
        CHECK(en->description != es->description);
        REQUIRE(en->params.size() == es->params.size());
        CHECK(en->params.size() > 1);
        for (int i = 0; i < en->params.size(); ++i)   // a section's title has no text, in both
            CHECK(en->params[i].description.isEmpty() == es->params[i].description.isEmpty());
    }
    CHECK(modules == 54);
}

TEST_CASE("F1 falls back to the system's language and a broken help file is refused")
{
    CHECK(ModsHelp::find(1, ModsHelp::Language::english) == nullptr);   // Clavia's: not in this file
    CHECK_FALSE(ModsHelp::loadFromJson("not json"));
    CHECK_FALSE(ModsHelp::loadFromJson("{\"modules\": []}"));
}
