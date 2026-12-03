#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "../MainComponent.h"

class NmePluginEditor : public juce::AudioProcessorEditor,
                        private juce::Timer
{
public:
    explicit NmePluginEditor(NmePluginProcessor& processor);
    ~NmePluginEditor() override;

    void resized() override;

private:
    // Refreshes the processor's copy of the state, for hosts that ask for it from a thread
    // other than the message thread (they cannot read the editor themselves).
    void timerCallback() override;

    NmePluginProcessor& nmeProcessor;
    bool restorePending = false;   // the project's patches are still to be put back
    std::unique_ptr<MainComponent> mainComponent;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NmePluginEditor)
};
