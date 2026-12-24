#pragma once

#include <juce_core/juce_core.h>
#include <vector>

// The MIDI controllers a parameter can be assigned to: what each number is usually for, and how a
// typed number or word finds it.
namespace MidiControllers
{
    // 120-127 are channel mode messages, not controllers
    constexpr int count = 120;

    // Bank change and the sustain pedal belong to the synth: the original editor did not let either
    // of them be picked, and neither does this one.
    inline bool isReserved(int cc) { return cc == 32 || cc == 64; }

    // "Modulation Wheel", or empty for a number with no use of its own.
    juce::String name(int cc);

    // The controllers a typed text means, best first: a number ("74", "CC 74") finds itself and the
    // ones it begins, words ("cutoff", "mod wheel") the names that have them all. Every one when
    // there is no text.
    std::vector<int> find(const juce::String& text);
}
