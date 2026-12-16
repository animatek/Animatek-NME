#pragma once

#include <juce_core/juce_core.h>
#include <juce_graphics/juce_graphics.h>
#include "SignalType.h"
#include <vector>

struct ParameterDescriptor
{
    juce::String name;
    juce::String componentId;
    int index = 0;
    int minValue = 0;
    int maxValue = 127;
    int defaultValue = 0;
    juce::String paramClass;   // "parameter", "morph", "custom"
    juce::String formatter;
    // An alternative reading of the same value, offered as an editor-wide
    // setting: the note sequencers' steps can read as note names rather than
    // as the numbers the original editor shows. Empty when there is only one
    // sensible way to read the parameter, which is the usual case.
    juce::String noteFormatter;
    juce::String extension;    // linked morph parameter component-id
    juce::String role;

    // The formatter a display should read this parameter through. `noteNames`
    // is the editor-wide setting; a parameter with no alternative ignores it.
    const juce::String& displayFormatter (bool noteNames) const
    {
        return (noteNames && noteFormatter.isNotEmpty()) ? noteFormatter : formatter;
    }
};

struct ConnectorDescriptor
{
    juce::String name;
    juce::String componentId;
    int index = 0;
    bool isOutput = false;
    SignalType signalType = SignalType::None;
};

struct LightDescriptor
{
    juce::String name;
    juce::String componentId;
    int index = 0;
    enum Type { Led, LedArray, Meter };
    Type type = Meter;
    int minValue = 0;
    int maxValue = 127;
};

struct ModuleDescriptor
{
    juce::String name;
    juce::String fullname;
    juce::String category;
    juce::String componentId;
    juce::String tags;        // lowercase search synonyms (see ModuleTags.cpp)
    int index = 0;
    double cycles = 0;
    double progMem = 0;
    double xMem = 0;
    double yMem = 0;
    double dynMem = 0;
    int height = 2;
    int limit = -1;           // -1 = unlimited
    bool instantiable = true;
    juce::Colour background { 0xff888888 };

    // Who made the module and what it comes from (an instrument, a paper, another module), as
    // the G1-Mods layer carries them (<attribute name="author"/"based_on">, written from each
    // module's module.json). Clavia's own data has neither. `layer` is true for a type that came
    // from an added file (the G1-Mods layer), so the Inspector can say Clavia for the rest.
    juce::String author;
    juce::String basedOn;
    bool layer = false;

    // Escape frames (G1-Mods, NOTES.md "More than 128 types"): a frame is a type number that
    // holds many modules, and which one an instance is, its custom value 0 (the subtype) says.
    // Each of them is a module of its own here, a variant, with an index no patch carries
    // (frame * 1000 + subtype) and `frame` = the type that goes to the synth and into a file.
    // A variant's description has the frame's parameters (its own first, the rest unused) and
    // one custom parameter, the subtype, so its dumps are the frame's as they stand.
    int frame = -1;           // the frame's type; -1 for an ordinary module
    int subtype = 0;
    int wireType() const { return frame >= 0 ? frame : index; }

    std::vector<ParameterDescriptor> parameters;
    std::vector<ConnectorDescriptor> connectors;
    std::vector<LightDescriptor> lights;

    // Factory presets the module's data carries (<preset name="..." values="..."/>, G1-Mods writes
    // them from a module's own patches): one value a plain parameter, in the order of their indices.
    // The editor registers them as the type's built-in presets (ModulePresetLibrary).
    struct Preset { juce::String name; std::vector<int> values; };
    std::vector<Preset> presets;
};

// A module's `cycles` is its share of the G1's DSP budget, in percent. The
// original Clavia editor prints that share with two significant figures next to
// every module name ("Audio In (2.2%)", "Drum Synthesizer (12%)"), so match its
// rounding exactly: a patch optimised against the hardware editor must read the
// same per-module numbers here (issue #31).
inline juce::String formatDspCost(double cycles)
{
    // juce::String(double, numDecimalPlaces) only honours the digit count when
    // it is > 0, so the two-figure integer case has to round by hand.
    if (cycles >= 10.0)
        return juce::String(juce::roundToInt(cycles)) + "%";
    return juce::String(cycles, 1) + "%";
}
