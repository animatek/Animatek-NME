#include "PluginProcessor.h"
#include "PluginEditor.h"

NmePluginProcessor::NmePluginProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))  // Stereo out so DAWs see it as an instrument
{
    juce::PropertiesFile::Options options;
    options.applicationName = "AnimatekNME";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    appProperties.setStorageParameters(options);
}

void NmePluginProcessor::prepareToPlay(double, int) {}
void NmePluginProcessor::releaseResources() {}

void NmePluginProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                         juce::MidiBuffer& midiMessages)
{
    buffer.clear();
    // Pass MIDI through unchanged — the editor handles SysEx via ConnectionManager
    juce::ignoreUnused(midiMessages);
}

juce::AudioProcessorEditor* NmePluginProcessor::createEditor()
{
    return new NmePluginEditor(*this);
}

void NmePluginProcessor::setSessionHooks(std::function<juce::MemoryBlock()> capture,
                                         std::function<void(const juce::MemoryBlock&)> restore)
{
    captureHook = std::move(capture);
    restoreHook = std::move(restore);
}

void NmePluginProcessor::clearSessionHooks()
{
    captureHook = nullptr;
    restoreHook = nullptr;
}

juce::MemoryBlock NmePluginProcessor::getSessionBlock() const
{
    const juce::ScopedLock lock(sessionLock);
    return sessionBlock;
}

void NmePluginProcessor::keepSessionBlock(const juce::MemoryBlock& block)
{
    if (isRestorePending())
        return;
    const juce::ScopedLock lock(sessionLock);
    sessionBlock = block;
}

void NmePluginProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // The editor's patches live in components, which only the message thread may read. From
    // there the state is read fresh; a host asking from another thread gets the block the
    // open editor keeps refreshing (NmePluginEditor's timer), never one older than a moment.
    if (captureHook && !isRestorePending()
        && juce::MessageManager::getInstance()->isThisTheMessageThread())
        if (auto block = captureHook(); block.getSize() > 0)   // empty = the editor cannot say yet
            keepSessionBlock(block);
    destData = getSessionBlock();
}

void NmePluginProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;
    juce::MemoryBlock block(data, static_cast<size_t>(sizeInBytes));
    {
        const juce::ScopedLock lock(sessionLock);
        sessionBlock = block;
    }

    // An editor already open takes it now; one opened later reads it as it starts. The editor
    // is JUCE components, so the restore always runs on the message thread: a host calling
    // from a worker thread has it handed over, with a copy of the block.
    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        if (restoreHook)
            restoreHook(block);
        return;
    }

    ++pendingRestores;
    std::weak_ptr<bool> token = alive;
    juce::MessageManager::callAsync([this, token, block]()
    {
        if (token.expired())
            return;
        if (restoreHook)
            restoreHook(block);
        --pendingRestores;
    });
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NmePluginProcessor();
}
