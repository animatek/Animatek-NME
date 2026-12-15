#include <doctest.h>
#include "model/ModuleDescriptions.h"
#include "model/Patch.h"
#include "model/PatchParser.h"
#include "model/PatchSerializer.h"
#include "model/PchFileIO.h"
#include "midi/UploadPacketizer.h"

// Escape frames (G1-Mods, NOTES.md "More than 128 types"): a frame is a type number that holds
// many modules; which one an instance is, its custom value 0 (the subtype) says. Here each of
// them is a module of its own, a variant: its own index, panel and name, and the frame's type
// wherever a type leaves the editor (the synth, a .pch file). The layer has the frame 109
// (Frame8) with the variants 1 (Fold) and 2 (TZFM).

static ModuleDescriptions& descriptions()
{
    static ModuleDescriptions descs;
    static bool loaded = descs.loadFromFile(juce::File(NME_TEST_DATA_DIR).getChildFile("modules.xml"))
        && descs.addFromXmlString(juce::File(NME_TEST_DATA_DIR).getChildFile("mods-modules.xml").loadFileAsString());
    REQUIRE(loaded);
    return descs;
}

// The module types of a raw (8-bit) ModuleDump section, in order.
static std::vector<int> typesInModuleDump(const std::vector<uint8_t>& raw)
{
    size_t bit = 0;
    auto read = [&](int n)
    {
        int v = 0;
        for (int i = 0; i < n; ++i, ++bit)
            v = (v << 1) | ((raw[bit / 8] >> (7 - bit % 8)) & 1);
        return v;
    };
    REQUIRE(read(8) == 74);
    read(1);
    const int count = read(7);
    std::vector<int> types;
    for (int i = 0; i < count; ++i)
    {
        types.push_back(read(7));
        read(21);   // index, x, y
    }
    return types;
}

static std::unique_ptr<Patch> buildPatch()
{
    auto& descs = descriptions();
    const auto* fold = descs.getVariant(109, 1);
    const auto* tzfm = descs.getVariant(109, 2);
    const auto* oscA = descs.getModuleByName("OscA");
    const auto* out2 = descs.getModuleByName("2Output");
    REQUIRE(fold != nullptr);
    REQUIRE(tzfm != nullptr);
    auto patch = std::make_unique<Patch>();
    patch->setName("FRAMES");
    auto* mOsc  = patch->createModule(1, oscA->index, 0, 1,  "Osc",  descs);
    auto* mFold = patch->createModule(1, fold->index, 0, 8,  "Fold", descs);
    auto* mTzfm = patch->createModule(1, tzfm->index, 0, 14, "TZFM", descs);
    auto* mOut  = patch->createModule(1, out2->index, 0, 20, "Out",  descs);
    REQUIRE(mFold != nullptr);
    REQUIRE(mTzfm != nullptr);
    mFold->getParameter(0)->setValue(80);
    mFold->getParameter(3)->setValue(110);
    mTzfm->getParameter(2)->setValue(24);
    patch->getPolyVoiceArea().addConnection(mOsc->getConnector(0, true), mFold->getConnector(1, false));
    patch->getPolyVoiceArea().addConnection(mFold->getConnector(0, true), mOut->getConnector(0, false));
    patch->getPolyVoiceArea().addConnection(mOsc->getConnector(0, true), mTzfm->getConnector(2, false));
    patch->getPolyVoiceArea().addConnection(mTzfm->getConnector(0, true), mOut->getConnector(1, false));
    return patch;
}

static Module* named(Patch& patch, const char* title)
{
    for (const auto& m : patch.getPolyVoiceArea().getModules())
        if (m->getTitle() == title)
            return m.get();
    return nullptr;
}

TEST_CASE("the layer's frame and its variants")
{
    auto& descs = descriptions();
    const auto* frame = descs.getModuleByIndex(109);
    REQUIRE(frame != nullptr);
    CHECK_FALSE(frame->instantiable);          // what its variants are written as, not a module to place
    CHECK(frame->wireType() == 109);

    const auto* fold = descs.getVariant(109, 1);
    const auto* tzfm = descs.getVariant(109, 2);
    REQUIRE(fold != nullptr);
    REQUIRE(tzfm != nullptr);
    CHECK(fold->name == "Fold");
    CHECK(tzfm->name == "TZFM");
    CHECK(fold->instantiable);
    CHECK(fold->index > 127);                  // an index of its own, which no patch carries
    CHECK(fold->index != tzfm->index);
    CHECK(fold->wireType() == 109);
    CHECK(tzfm->wireType() == 109);
    CHECK(descs.getVariant(109, 0) == nullptr);
    CHECK(descs.getVariant(109, 9) == nullptr);

    // A variant's dumps are the frame's as they stand: the same count of parameters, all the
    // frame's width, and one custom parameter whose default is the subtype.
    auto count = [](const ModuleDescriptor& d, const char* cls)
    {
        int n = 0;
        for (const auto& p : d.parameters) if (p.paramClass == cls) ++n;
        return n;
    };
    for (const auto* v : { fold, tzfm })
    {
        CHECK(count(*v, "parameter") == count(*frame, "parameter"));
        CHECK(count(*v, "custom") == 1);
        for (const auto& p : v->parameters)
        {
            if (p.paramClass == "parameter") CHECK(p.maxValue <= 127);     // a variant may narrow one (Fold's mode)
            if (p.paramClass == "custom") CHECK(p.defaultValue == v->subtype);
        }
    }
}

TEST_CASE("a variant goes to the synth as its frame, and comes back as itself")
{
    auto& descs = descriptions();
    auto patch = buildPatch();
    PatchSerializer serializer;
    const auto raw = serializer.serializeForUpload(*patch);

    bool sawModules = false;
    for (const auto& s : raw)
        if (!s.empty() && s[0] == 74 && (s[1] & 0x80))      // the poly ModuleDump
        {
            sawModules = true;
            const auto types = typesInModuleDump(s);
            REQUIRE(types.size() == 4);
            for (const int t : types) CHECK(t < 128);
            CHECK(std::count(types.begin(), types.end(), 109) == 2);
        }
    CHECK(sawModules);

    std::vector<std::vector<uint8_t>> midi;
    for (const auto& s : raw)
        midi.push_back(UploadPacketizer::pack7Bit(s.data(), s.size()));
    PatchParser parser(descs);
    const auto back = parser.parse(midi);
    REQUIRE(back != nullptr);

    auto* fold = named(*back, "Fold");
    auto* tzfm = named(*back, "TZFM");
    REQUIRE(fold != nullptr);
    REQUIRE(tzfm != nullptr);
    CHECK(fold->getDescriptor() == descs.getVariant(109, 1));
    CHECK(tzfm->getDescriptor() == descs.getVariant(109, 2));
    CHECK(fold->getParameter(0)->getValue() == 80);
    CHECK(fold->getParameter(3)->getValue() == 110);
    CHECK(tzfm->getParameter(2)->getValue() == 24);
    CHECK(back->getPolyVoiceArea().getConnections().size() == 4);

    // and what it would send again is what it got
    const auto again = serializer.serializeForUpload(*back);
    REQUIRE(again.size() == raw.size());
    for (size_t i = 0; i < raw.size(); ++i)
        if (!raw[i].empty() && (raw[i][0] == 74 || raw[i][0] == 77 || raw[i][0] == 91 || raw[i][0] == 82))
            CHECK(again[i] == raw[i]);
}

TEST_CASE("a variant in a .pch file is the frame's type and the subtype in its custom value")
{
    auto& descs = descriptions();
    auto patch = buildPatch();
    const auto file = juce::File::createTempFile(".pch");
    PchFileIO io(descs);
    REQUIRE(io.writeFile(*patch, file));
    const auto text = file.loadFileAsString().replace("\r\n", "\n");
    CHECK(text.contains("\n2 109 0 8 \n"));         // module 2: type 109 in the ModuleDump
    CHECK(text.contains("\n3 109 0 14 \n"));
    CHECK(text.contains("\n2 109 8 80 "));          // the frame's eight parameters
    CHECK(text.contains("\n2 1 1 \n"));             // its one custom value: subtype 1
    CHECK(text.contains("\n3 1 2 \n"));
    CHECK_FALSE(text.contains("109001"));

    const auto back = io.readFile(file);
    REQUIRE(back != nullptr);
    auto* fold = named(*back, "Fold");
    auto* tzfm = named(*back, "TZFM");
    REQUIRE(fold != nullptr);
    REQUIRE(tzfm != nullptr);
    CHECK(fold->getDescriptor() == descs.getVariant(109, 1));
    CHECK(tzfm->getDescriptor() == descs.getVariant(109, 2));
    CHECK(fold->getParameter(0)->getValue() == 80);
    CHECK(back->getPolyVoiceArea().getConnections().size() == 4);

    // A subtype this editor does not know (or none) leaves the frame, and the file's value.
    for (const char* sub : { "0", "9" })
    {
        const auto other = juce::File::createTempFile(".pch");
        other.replaceWithText(text.replace("\n2 1 1 \n", juce::String("\n2 1 ") + sub + " \n"));
        const auto p = io.readFile(other);
        REQUIRE(p != nullptr);
        const auto* m = p->getPolyVoiceArea().getModuleByIndex(2);
        REQUIRE(m != nullptr);
        CHECK(m->getDescriptor() == descs.getModuleByIndex(109));
        other.deleteFile();
    }
    file.deleteFile();
}

// A variant may give a parameter a maximum of its own (a selector 0-7): that is for the panel.
// In a dump its parameters are the frame's, 7 bits each; a narrower field would misalign the
// dump and the synth answers "stream execute error". The layer's Chip (109 / 22) has Mode 0-7.
TEST_CASE("a variant's parameters travel at its frame's width, whatever their own maximum")
{
    auto& descs = descriptions();
    const auto* chip = descs.getVariant(109, 22);
    const auto* fold = descs.getVariant(109, 1);
    REQUIRE(chip != nullptr);
    REQUIRE(fold != nullptr);
    bool narrow = false;
    for (const auto& pd : chip->parameters)
        if (pd.paramClass == "parameter" && pd.maxValue < 127)
            narrow = true;
    REQUIRE(narrow);                                // else this tests nothing

    auto dumpOf = [&](const ModuleDescriptor* variant)
    {
        Patch patch;
        patch.setName("WIDTH");
        auto* m = patch.createModule(1, variant->index, 0, 1, "V", descs);
        REQUIRE(m != nullptr);
        const int values[8] = { 64, 64, 5, 100, 1, 0, 0, 0 };      // all eight, in range for both (Fold's 4 is 0-1)
        for (int i = 0; i < 8; ++i)
            m->getParameter(i)->setValue(values[i]);
        PatchSerializer serializer;
        std::vector<uint8_t> parameters;
        for (const auto& s : serializer.serializeForUpload(patch))
            if (!s.empty() && s[0] == 77 && (s[1] & 0x80))      // the poly ParameterDump
                parameters = s;
        return parameters;
    };
    const auto asChip = dumpOf(chip), asFold = dumpOf(fold);
    REQUIRE(!asChip.empty());
    CHECK(asChip == asFold);                        // the same frame, the same values: the same dump

    Patch patch;
    patch.setName("WIDTH");
    auto* m = patch.createModule(1, chip->index, 0, 1, "Chip", descs);
    m->getParameter(2)->setValue(5);
    m->getParameter(4)->setValue(99);
    PatchSerializer serializer;
    std::vector<std::vector<uint8_t>> midi;
    for (const auto& s : serializer.serializeForUpload(patch))
        midi.push_back(UploadPacketizer::pack7Bit(s.data(), s.size()));
    PatchParser parser(descs);
    const auto back = parser.parse(midi);
    REQUIRE(back != nullptr);
    auto* again = named(*back, "Chip");
    REQUIRE(again != nullptr);
    CHECK(again->getDescriptor() == chip);
    CHECK(again->getParameter(2)->getValue() == 5);
    CHECK(again->getParameter(4)->getValue() == 99);
}

// The custom values of an upload are the modules' own, not the ones the patch was read with.
// Those are kept by module index, and an index is used again: delete a module, add another, and
// the new one sits where the old one was. Seen 2026-12-09: a Monk (109 / 32) deleted, an Organ
// (116 / 2) added in its place, and the next full upload sent the Organ as subtype 32 of its
// frame, which is no module: the patch went silent.
TEST_CASE("an upload carries each module's own custom values, not those of a module that had its index")
{
    auto& descs = descriptions();
    auto first = buildPatch();
    PatchSerializer serializer;
    std::vector<std::vector<uint8_t>> midi;
    for (const auto& s : serializer.serializeForUpload(*first))
        midi.push_back(UploadPacketizer::pack7Bit(s.data(), s.size()));
    PatchParser parser(descs);
    const auto patch = parser.parse(midi);          // read from a synth: the custom entries are kept
    REQUIRE(patch != nullptr);

    auto customOf = [&](const int index)
    {
        for (const auto& raw : serializer.serializeForUpload(*patch))
        {
            if (raw.empty() || raw[0] != 91 || !(raw[1] & 0x80))    // the poly CustomDump
                continue;
            size_t bit = 9;
            auto read = [&](int n)
            {
                int v = 0;
                for (int i = 0; i < n; ++i, ++bit)
                    v = (v << 1) | ((raw[bit / 8] >> (7 - bit % 8)) & 1);
                return v;
            };
            const int modules = read(7);
            for (int m = 0; m < modules; ++m)
            {
                const int idx = read(7), count = read(8);
                std::vector<int> values;
                for (int k = 0; k < count; ++k) values.push_back(read(8));
                if (idx == index) return values;
            }
        }
        return std::vector<int>{};
    };

    auto* fold = named(*patch, "Fold");
    REQUIRE(fold != nullptr);
    const int index = fold->getContainerIndex();
    CHECK(customOf(index) == std::vector<int>{ 1 });

    // Fold out, TZFM in: the lowest free index is the one Fold had.
    patch->getPolyVoiceArea().removeModule(fold);
    auto* added = patch->createModule(1, descs.getVariant(109, 2)->index, 0, 8, "Second", descs);
    REQUIRE(added != nullptr);
    REQUIRE(added->getContainerIndex() == index);
    CHECK(customOf(index) == std::vector<int>{ 2 });

    // And a custom value changed in the editor goes out as it stands (OscA's frequency unit).
    auto* osc = named(*patch, "Osc");
    REQUIRE(osc != nullptr);
    for (auto& p : osc->getParameters())
        if (p.getDescriptor()->paramClass == "custom")
            p.setValue(1);
    CHECK(customOf(osc->getContainerIndex()) == std::vector<int>{ 1 });
}
