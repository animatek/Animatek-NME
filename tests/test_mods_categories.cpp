#include <doctest.h>
#include "model/ModuleDescriptions.h"
#include "format/ValueFormatters.h"
#include "protocol/ParameterEncoder.h"
#include "midi/ConnectionManager.h"
#include "model/Patch.h"
#include <algorithm>
#include <set>

// The G1-Mods layer (data/mods-modules.xml): module types only a modified OS has, loaded on top
// of Clavia's modules.xml, in "<family> (mods)" categories. Offered only when asked for; off,
// NME offers exactly what it offers without the layer.

static juce::File dataFile(const char* name)
{
    return juce::File(NME_TEST_DATA_DIR).getChildFile(name);
}

static ModuleDescriptions clavias()
{
    ModuleDescriptions descs;
    REQUIRE(descs.loadFromFile(dataFile("modules.xml")));
    return descs;
}

static ModuleDescriptions withLayer(bool shown)
{
    auto descs = clavias();
    REQUIRE(descs.addFromXmlString(dataFile("mods-modules.xml").loadFileAsString()));
    descs.setModsShown(shown);
    return descs;
}

// The types the G1's OS leaves free, the only ones G1-Mods can use (its table has 128 and a patch
// keeps a type in 7 bits; G1-Mods' tools/g1rom.py, FREE_TYPES).
// (a frame's variant is asked by its frame's type: ModuleDescriptor::wireType)
static bool isFreeType(int index)
{
    static const std::set<int> free { 6, 41, 42, 55, 56, 60, 93, 101, 109, 116,
                                      119, 120, 121, 122, 123, 124, 125, 126 };
    return free.count(index) > 0;
}

TEST_CASE("the layer adds modules of free types only, and replaces none of Clavia's")
{
    const auto before = clavias();
    const auto after = withLayer(true);
    CHECK(after.getModuleCount() > before.getModuleCount());
    for (const auto& d : before.getAllModules())
    {
        const auto* same = after.getModuleByIndex(d.index);
        REQUIRE(same != nullptr);
        CHECK(same->name == d.name);
        CHECK(same->category == d.category);
    }
    for (const auto& d : after.getAllModules())
        if (before.getModuleByIndex(d.index) == nullptr)
        {
            INFO(d.name << " (" << d.index << ")");
            CHECK(isFreeType(d.wireType()));   // (a frame's variant: its frame's type)
            CHECK(ModuleDescriptions::isModsCategory(d.category));
        }
}

TEST_CASE("off, NME offers exactly Clavia's modules")
{
    const auto before = clavias();
    const auto after = withLayer(false);
    CHECK(after.getCategories() == before.getCategories());
    for (const auto& cat : before.getCategories())
        CHECK(after.getModulesInCategory(cat).size() == before.getModulesInCategory(cat).size());
    for (const auto& d : after.getAllModules())
    {
        CHECK(after.getModulesInCategory(ModuleDescriptions::modsCategoryFor(d.category)).empty());
        CHECK(after.isOffered(d) == !ModuleDescriptions::isModsCategory(d.category));
    }
    // a patch with one still opens: the module is known, only not offered
    CHECK(after.getModuleByIndex(120) != nullptr);
}

TEST_CASE("on, each (mods) category comes right after its family")
{
    const auto descs = withLayer(true);
    const auto cats = descs.getCategories();
    int mods = 0;
    for (int i = 0; i < cats.size(); ++i)
    {
        if (!ModuleDescriptions::isModsCategory(cats[i]))
            continue;
        ++mods;
        REQUIRE(i > 0);
        // one whose family the G1 has not (Note Out's MIDI) goes at the end instead
        const auto family = cats[i].dropLastCharacters(juce::String(" (mods)").length());
        if (cats.contains(family))
            CHECK(ModuleDescriptions::modsCategoryFor(cats[i - 1]) == cats[i]);
        else
            CHECK(ModuleDescriptions::isModsCategory(cats[cats.size() - 1]));
    }
    CHECK(mods > 0);
}

TEST_CASE("on, a (mods) category holds only modules that are not Clavia's")
{
    const auto descs = withLayer(true);
    for (const auto& cat : descs.getCategories())
        for (const auto* d : descs.getModulesInCategory(cat))
        {
            INFO(cat << ": " << d->name << " (" << d->index << ")");
            CHECK(ModuleDescriptions::isModsCategory(cat) == isFreeType(d->wireType()));
        }
}

TEST_CASE("each G1-Mods module is shown in one Clavia category, and only while they are shown")
{
    const auto on = withLayer(true), off = withLayer(false);
    std::multiset<juce::String> shown;
    for (const auto& family : clavias().getCategories())
    {
        CHECK(off.getModsInFamily(family).empty());
        for (const auto* d : on.getModsInFamily(family))
        {
            INFO(family << ": " << d->name);
            CHECK(d->layer);
            shown.insert(d->name);
        }
    }
    int offered = 0;
    for (const auto& d : on.getAllModules())
        if (d.layer && d.instantiable)
        {
            INFO(d.name << " (" << d.category << ")");
            CHECK(shown.count(d.name) == 1);
            ++offered;
        }
    CHECK(offered == 54);
    // the G1 has no MIDI family
    const auto inOut = on.getModsInFamily("In/Out");
    CHECK(std::any_of(inOut.begin(), inOut.end(), [](const auto* d) { return d->name == "NoteOut"; }));
    // both spellings of the sequencers' category
    CHECK(on.getModsInFamily("Seqencer").size() == on.getModsInFamily("Sequencer").size());
    CHECK_FALSE(on.getModsInFamily("Sequencer").empty());
    CHECK(ModuleDescriptions::familyOf("Oscillator (mods)") == "Oscillator");
    CHECK(ModuleDescriptions::familyOf("Oscillator") == "Oscillator");
}

TEST_CASE("a refused patch names every module the synth has not got, each once")
{
    const auto descs = withLayer(true);
    Patch patch;
    int row = 0;
    const auto add = [&](int section, const char* name)
    {
        const auto* d = descs.getModuleByName(name);
        REQUIRE(d != nullptr);
        REQUIRE(patch.createModule(section, d->index, 0, row += 12, d->name, descs) != nullptr);
    };
    ConnectionManager clavia, modified;
    modified.setModsOs(true);
    add(1, "OscA");
    CHECK(clavia.modulesRefused(patch).isEmpty());
    add(1, "Swarm");
    add(1, "Swarm");
    add(0, "Reverb");
    CHECK(clavia.modulesRefused(patch).size() == 2);
    CHECK(clavia.modulesRefused(patch).contains("Swarm"));
    CHECK(clavia.modulesRefused(patch).contains("Reverb"));
    CHECK(modified.modulesRefused(patch).isEmpty());
}

TEST_CASE("the encoder's switch knows none of the layer's types: their widths come from data")
{
    const auto descs = withLayer(true);
    for (const auto& d : descs.getAllModules())
        if (ModuleDescriptions::isModsCategory(d.category))
        {
            INFO(d.name << " (" << d.index << ")");
            CHECK(ParameterEncoder::getParameterBitWidths(d.index).empty());
        }
    ParameterEncoder::setWidthsFromData(120, { 1 });
    CHECK(ParameterEncoder::getParameterBitWidths(120) == std::vector<int> { 1 });
    CHECK(ParameterEncoder::getParameterBitWidths(3) == std::vector<int> { 7 });   // the switch's
}

TEST_CASE("a synth whose OS is not a G1-Mods build takes none of their modules")
{
    // Several synths at once: a Clavia OS next to a modified one must never be sent one.
    const auto descs = withLayer(true);
    ConnectionManager clavia, modified;
    modified.setModsOs(true);
    int mods = 0;
    for (const auto& d : descs.getAllModules())
    {
        INFO(d.name << " (" << d.index << ")");
        const bool isMods = ModuleDescriptions::isModsCategory(d.category);
        mods += isMods;
        CHECK(clavia.takesModule(d) == !isMods);
        CHECK(modified.takesModule(d));
    }
    CHECK(mods > 0);
}

TEST_CASE("a G1-Mods OS is told apart by its IAm: version 3.09, not Clavia's 3.03")
{
    CHECK(ConnectionManager::isModsVersion(3, 9));
    CHECK_FALSE(ConnectionManager::isModsVersion(3, 3));   // Clavia's 3.03
    CHECK_FALSE(ConnectionManager::isModsVersion(3, 0));
    CHECK_FALSE(ConnectionManager::isModsVersion(2, 9));
    ConnectionManager fresh;
    CHECK_FALSE(fresh.hasModsOs());   // until a synth says so
}

TEST_CASE("a module's data can carry factory presets: Op4's five sounds, one value a parameter")
{
    const auto descs = withLayer(true);
    const auto* op4 = descs.getModuleByName("Op4");
    REQUIRE(op4 != nullptr);
    REQUIRE(op4->presets.size() == 5);
    CHECK(op4->presets[0].name == "E.Piano");
    std::vector<const ParameterDescriptor*> plain;
    for (const auto& pd : op4->parameters)
        if (pd.paramClass == "parameter" && !pd.name.startsWith("unused"))
            plain.push_back(&pd);
    for (const auto& p : op4->presets)
    {
        INFO(p.name);
        REQUIRE(p.values.size() == plain.size());   // Op4's own 40, not the frame's unused ones
        for (size_t i = 0; i < plain.size(); ++i)
        {
            INFO(plain[i]->name);
            CHECK(p.values[i] >= plain[i]->minValue);
            CHECK(p.values[i] <= plain[i]->maxValue);
        }
    }
    // the drawbars: algorithm 8 (value 7), every operator held at full level
    CHECK(op4->presets[4].name == "Drawbars");
    CHECK(op4->presets[4].values[36] == 7);
    // Clavia's modules carry none
    CHECK(descs.getModuleByName("OscA")->presets.empty());
}

TEST_CASE("Triple's interval knobs name a whole semitone's interval, a bare number otherwise")
{
    CHECK(ValueFormatters::format("fmtTripleInterval", 64) == "0 Uni");
    CHECK(ValueFormatters::format("fmtTripleInterval", 84) == "+7 5th");
    CHECK(ValueFormatters::format("fmtTripleInterval", 96) == "+12 Oct");
    CHECK(ValueFormatters::format("fmtTripleInterval", 76) == "+3 m3");
    CHECK(ValueFormatters::format("fmtTripleInterval", 44) == "-7 5th");
    CHECK(ValueFormatters::format("fmtTripleInterval", 0) == "-24 Oct");
    CHECK(ValueFormatters::format("fmtTripleInterval", 127) == "+24 Oct");
    CHECK(ValueFormatters::format("fmtTripleInterval", 114) == "+19 5th");
    // the detunes around unison, a detuned fifth and a quarter tone: no name
    CHECK(ValueFormatters::format("fmtTripleInterval", 66) == "+0.03");
    CHECK(ValueFormatters::format("fmtTripleInterval", 62) == "-0.03");
    CHECK(ValueFormatters::format("fmtTripleInterval", 86) == "+7.03");
    CHECK(ValueFormatters::format("fmtTripleInterval", 73) == "+1.5");
    const auto descs = withLayer(true);
    const auto* triple = descs.getModuleByName("Triple");
    REQUIRE(triple != nullptr);
    for (const auto& pd : triple->parameters)
        if (pd.name == "int2" || pd.name == "int3")
            CHECK(pd.formatter == "fmtTripleInterval");
}

// Who made a module and what it is based on: the layer carries both for every G1-Mods module
// (module.json's "author" and "based_on", written by make_nme_data.py), and the Inspector shows
// them as By and Based on. Clavia's types have neither and are not from the layer.
TEST_CASE("the layer says who made each module and what it is based on")
{
    const auto descs = withLayer(true);
    const auto before = clavias();
    int fromLayer = 0;
    for (const auto& d : descs.getAllModules())
    {
        INFO(d.name << " (" << d.index << ")");
        if (before.getModuleByIndex(d.index) != nullptr)
        {
            CHECK_FALSE(d.layer);
            CHECK(d.author.isEmpty());
            CHECK(d.basedOn.isEmpty());
            continue;
        }
        ++fromLayer;
        CHECK(d.layer);
        CHECK(d.author.isNotEmpty());
    }
    CHECK(fromLayer > 0);

    const auto* lpg = descs.getModuleByName("LPG");
    REQUIRE(lpg != nullptr);
    CHECK(lpg->author == "zombieFredrik");
    CHECK(lpg->basedOn == "Buchla 292 low pass gate");
    // an attribute's escapes are undone: the G2's "T&H"
    const auto* level = descs.getModuleByName("Level");
    REQUIRE(level != nullptr);
    CHECK(level->author == "Animatek");
    CHECK(level->basedOn.contains("T&H"));
}
