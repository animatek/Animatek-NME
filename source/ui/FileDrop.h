#pragma once

#include <juce_core/juce_core.h>

// Files dropped on the window, or handed over by the system (the Dock icon,
// Finder's "Open With", a double-click on a .pch): which of them NME opens and
// how. The opening itself is File > Open's own path (MainComponent::
// openPatchFileWithChooser) and File > Open Slot Set's (loadSlotSet); this only
// sorts the files, so it can be driven without a window (tests/test_file_drop.cpp).
namespace FileDrop
{
enum class Kind { Patch, SlotSet, Other };

// By the extension alone, case ignored: .pch (patches, and bank backups, which
// are .pch too) and .nmset (slot sets). Anything else is Other.
Kind kindOf(const juce::String& path);

struct Plan
{
    juce::StringArray patches;   // in the order they were dropped, each once
    juce::String slotSet;        // a slot set to open instead, or empty
    int ignored = 0;             // files left out: other types, or patches beside a set

    bool isEmpty() const { return patches.isEmpty() && slotSet.isEmpty(); }
};

// A slot set fills every slot of the synth, so patches dropped with it would
// only be overwritten (or overwrite it): when there is one the set is opened
// alone, the first set if there are several. Otherwise every patch is opened.
Plan plan(const juce::StringArray& paths);

// The paths in the text JUCE hands anotherInstanceStarted: separated by spaces,
// each in double quotes when it holds a space itself.
juce::StringArray pathsFromCommandLine(const juce::String& commandLine);
}
