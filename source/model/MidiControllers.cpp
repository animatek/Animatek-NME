#include "MidiControllers.h"

namespace
{
    struct Known { int cc; const char* name; const char* alsoFoundBy; };

    const Known known[] = {
        { 0,  "Bank Select",          "" },
        { 1,  "Modulation Wheel",     "modwheel" },
        { 2,  "Breath Controller",    "" },
        { 4,  "Foot Pedal",           "controller" },
        { 5,  "Portamento Time",      "glide" },
        { 6,  "Data Entry",           "" },
        { 7,  "Volume",               "level" },
        { 8,  "Balance",              "" },
        { 10, "Pan",                  "" },
        { 11, "Expression",           "pedal" },
        { 12, "Effect Control 1",     "fx" },
        { 13, "Effect Control 2",     "fx" },
        { 16, "General Purpose 1",    "" },
        { 17, "General Purpose 2",    "" },
        { 18, "General Purpose 3",    "" },
        { 19, "General Purpose 4",    "" },
        { 32, "Bank Change",          "select lsb" },
        { 64, "Sustain Pedal",        "hold damper" },
        { 65, "Portamento",           "glide switch" },
        { 66, "Sostenuto",            "pedal" },
        { 67, "Soft Pedal",           "" },
        { 68, "Legato",               "footswitch" },
        { 69, "Hold 2",               "pedal" },
        { 70, "Sound Variation",      "" },
        { 71, "Filter Resonance",     "timbre harmonic q" },
        { 72, "Release Time",         "envelope" },
        { 73, "Attack Time",          "envelope" },
        { 74, "Filter Cutoff",        "brightness frequency" },
        { 75, "Decay Time",           "envelope" },
        { 76, "Vibrato Rate",         "lfo speed" },
        { 77, "Vibrato Depth",        "lfo amount" },
        { 78, "Vibrato Delay",        "lfo" },
        { 80, "General Purpose 5",    "" },
        { 81, "General Purpose 6",    "" },
        { 82, "General Purpose 7",    "" },
        { 83, "General Purpose 8",    "" },
        { 84, "Portamento Control",   "glide" },
        { 91, "Reverb",               "effects depth fx" },
        { 92, "Tremolo",              "effects depth fx" },
        { 93, "Chorus",               "effects depth fx" },
        { 94, "Detune",               "celeste effects depth fx" },
        { 95, "Phaser",               "effects depth fx" },
        { 96, "Data Increment",       "" },
        { 97, "Data Decrement",       "" },
        { 98, "NRPN LSB",             "" },
        { 99, "NRPN MSB",             "" },
        { 100, "RPN LSB",             "" },
        { 101, "RPN MSB",             "" },
    };

    const Known* knownAt(int cc)
    {
        for (const auto& k : known)
            if (k.cc == cc)
                return &k;
        return nullptr;
    }
}

juce::String MidiControllers::name(int cc)
{
    const auto* k = knownAt(cc);
    return k != nullptr ? k->name : "";
}

std::vector<int> MidiControllers::find(const juce::String& text)
{
    auto wanted = text.trim().toLowerCase();
    std::vector<int> found;

    auto number = (wanted.startsWith("cc") ? wanted.substring(2) : wanted).trimStart();
    if (number.startsWith("#"))
        number = number.substring(1).trimStart();
    if (number.isNotEmpty() && number.containsOnly("0123456789"))
    {
        while (number.length() > 1 && number.startsWith("0"))   // "07" is 7
            number = number.substring(1);
        for (int cc = 0; cc < count; ++cc)
            if (juce::String(cc) == number)
                found.insert(found.begin(), cc);
            else if (juce::String(cc).startsWith(number))
                found.push_back(cc);
        return found;
    }

    const auto words = juce::StringArray::fromTokens(wanted, " ", "");
    std::vector<int> byAlias;
    for (int cc = 0; cc < count; ++cc)
    {
        const auto* k = knownAt(cc);
        const auto ownName = name(cc).toLowerCase();
        const auto everything = ownName + " " + (k != nullptr ? k->alsoFoundBy : "");
        bool inName = true, inAll = true;
        for (const auto& word : words)
        {
            inName = inName && ownName.contains(word);
            inAll  = inAll  && everything.contains(word);
        }
        if (inName)
            found.push_back(cc);
        else if (inAll)
            byAlias.push_back(cc);
    }
    found.insert(found.end(), byAlias.begin(), byAlias.end());
    return found;
}
