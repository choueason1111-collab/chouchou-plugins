#pragma once

#include <JuceHeader.h>
#include "SampleDocument.h"
#include "EditingEngine.h"

namespace choucp
{
class CouperAudioModification final : public juce::ARAAudioModification
{
public:
    CouperAudioModification (juce::ARAAudioSource* audioSource,
                             ARA::ARAAudioModificationHostRef hostRef,
                             const juce::ARAAudioModification* optionalModificationToClone);

    SampleDocument document;
    EditingEngine engine { document };
    bool samplesLoaded = false;
};

class ProcessingLockInterface
{
public:
    virtual ~ProcessingLockInterface() = default;
    virtual juce::ScopedTryReadLock getProcessingLock() = 0;
};

class CouperPlaybackRenderer final : public juce::ARAPlaybackRenderer
{
public:
    CouperPlaybackRenderer (ARA::PlugIn::DocumentController* dc, ProcessingLockInterface& lockInterfaceIn)
        : ARAPlaybackRenderer (dc), lockInterface (lockInterfaceIn) {}

    void prepareToPlay (double sampleRateIn, int maximumSamplesPerBlockIn, int numChannelsIn,
                        juce::AudioProcessor::ProcessingPrecision,
                        AlwaysNonRealtime alwaysNonRealtime) override;
    void releaseResources() override;
    bool processBlock (juce::AudioBuffer<float>& buffer,
                       juce::AudioProcessor::Realtime realtime,
                       const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept override;

private:
    ProcessingLockInterface& lockInterface;
    int numChannels = 2;
    double sampleRate = 48000.0;
    int maximumSamplesPerBlock = 512;
    std::unique_ptr<juce::AudioBuffer<float>> tempBuffer;
};

class CouperDocumentController final : public juce::ARADocumentControllerSpecialisation,
                                       public ProcessingLockInterface
{
public:
    using ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

    CouperAudioModification* getActiveModification();
    void ensureSamplesLoaded (CouperAudioModification* mod);
    void notifyModificationEdited (CouperAudioModification* mod);

protected:
    void willBeginEditing (juce::ARADocument*) override;
    void didEndEditing (juce::ARADocument*) override;
    void didAddAudioModificationToAudioSource (juce::ARAAudioSource*, juce::ARAAudioModification*) override;
    void didEnableAudioSourceSamplesAccess (juce::ARAAudioSource*, bool enable) override;

    juce::ARAAudioModification* doCreateAudioModification (juce::ARAAudioSource* audioSource,
                                                           ARA::ARAAudioModificationHostRef hostRef,
                                                           const juce::ARAAudioModification* optionalModificationToClone) noexcept override;
    juce::ARAPlaybackRenderer* doCreatePlaybackRenderer() noexcept override;
    bool doRestoreObjectsFromStream (juce::ARAInputStream& input, const juce::ARARestoreObjectsFilter* filter) noexcept override;
    bool doStoreObjectsToStream (juce::ARAOutputStream& output, const juce::ARAStoreObjectsFilter* filter) noexcept override;

private:
    juce::ScopedTryReadLock getProcessingLock() override { return juce::ScopedTryReadLock { processBlockLock }; }
    juce::ReadWriteLock processBlockLock;
};
}
