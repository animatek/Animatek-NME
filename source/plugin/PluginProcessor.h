#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>
#include <memory>

class NmePluginProcessor : public juce::AudioProcessor
{
public:
    NmePluginProcessor();
    ~NmePluginProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Animatek NME"; }

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }   // VST3: a listed program must have a name
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::ApplicationProperties& getAppProperties() { return appProperties; }

    // DAW project recall (#94). The editor, while it is open, says how to read the editor's
    // state and how to put one back; when it is closed the last state it left is kept, so
    // closing the window does not lose what the project is to save.
    void setSessionHooks(std::function<juce::MemoryBlock()> capture,
                         std::function<void(const juce::MemoryBlock&)> restore);
    void clearSessionHooks();
    // The block is read by the host from any thread, so these copy it under a lock.
    juce::MemoryBlock getSessionBlock() const;
    // Kept unless a restore the host sent is still on its way to the editor: the editor's
    // state is then the one the project is replacing, not the one to save.
    void keepSessionBlock(const juce::MemoryBlock& block);
    bool isRestorePending() const { return pendingRestores.load() > 0; }

private:
    juce::ApplicationProperties appProperties;
    mutable juce::CriticalSection sessionLock;
    juce::MemoryBlock sessionBlock;
    std::atomic<int> pendingRestores { 0 };
    // Lets a restore queued for the message thread see that the processor is gone.
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);
    std::function<juce::MemoryBlock()> captureHook;
    std::function<void(const juce::MemoryBlock&)> restoreHook;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NmePluginProcessor)
};
