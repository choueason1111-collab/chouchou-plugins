#include "AraSupport.h"

namespace choucp
{
CouperAudioModification::CouperAudioModification (juce::ARAAudioSource* audioSource,
                                                 ARA::ARAAudioModificationHostRef hostRef,
                                                 const juce::ARAAudioModification* optionalModificationToClone)
    : ARAAudioModification (audioSource, hostRef, optionalModificationToClone)
{
    if (optionalModificationToClone != nullptr)
    {
        const auto* src = static_cast<const CouperAudioModification*> (optionalModificationToClone);
        if (src->document.isLoaded())
        {
            document.load (src->document.original(), src->document.getSampleRate(), src->document.getName());
            document.samples().makeCopyOf (src->document.samples());
            samplesLoaded = true;
        }
    }
}

void CouperPlaybackRenderer::prepareToPlay (double sampleRateIn, int maximumSamplesPerBlockIn, int numChannelsIn,
                                            juce::AudioProcessor::ProcessingPrecision, AlwaysNonRealtime)
{
    numChannels = numChannelsIn;
    sampleRate = sampleRateIn;
    maximumSamplesPerBlock = maximumSamplesPerBlockIn;
    tempBuffer = std::make_unique<juce::AudioBuffer<float>> (numChannels, maximumSamplesPerBlock);
}

void CouperPlaybackRenderer::releaseResources()
{
    tempBuffer.reset();
}

bool CouperPlaybackRenderer::processBlock (juce::AudioBuffer<float>& buffer,
                                           juce::AudioProcessor::Realtime,
                                           const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept
{
    const auto lock = lockInterface.getProcessingLock();
    if (! lock.isLocked())
        return true;

    buffer.clear();
    if (! positionInfo.getIsPlaying())
        return true;

    const auto timeInSamples = positionInfo.getTimeInSamples().orFallback (0);
    const auto blockRange = juce::Range<juce::int64>::withStartAndLength (timeInSamples, buffer.getNumSamples());

    for (const auto* playbackRegion : getPlaybackRegions<juce::ARAPlaybackRegion>())
    {
        const auto playbackSampleRange = playbackRegion->getSampleRange (sampleRate, juce::ARAPlaybackRegion::IncludeHeadAndTail::no);
        auto renderRange = blockRange.getIntersectionWith (playbackSampleRange);
        if (renderRange.isEmpty()) continue;

        auto* modification = playbackRegion->getAudioModification<CouperAudioModification>();
        if (modification == nullptr || ! modification->document.isLoaded()) continue;

        const auto& doc = modification->document;
        const juce::int64 startInMod = playbackRegion->getStartInAudioModificationSamples();
        const int numSamplesToRead = (int) renderRange.getLength();
        const int startInBuffer = (int) (renderRange.getStart() - blockRange.getStart());
        const juce::int64 startInSource = renderRange.getStart() - playbackSampleRange.getStart() + startInMod;

        const juce::ScopedReadLock sl (doc.getLock());
        const auto& play = doc.playback();
        const int n = play.getNumSamples();
        const int chs = juce::jmin (buffer.getNumChannels(), play.getNumChannels());
        for (int i = 0; i < numSamplesToRead; ++i)
        {
            const juce::int64 src = startInSource + i;
            if (src < 0 || src >= n) continue;
            for (int c = 0; c < chs; ++c)
                buffer.addSample (c, startInBuffer + i, play.getSample (c, (int) src));
        }
    }
    return true;
}

void CouperDocumentController::willBeginEditing (juce::ARADocument*) { processBlockLock.enterWrite(); }
void CouperDocumentController::didEndEditing (juce::ARADocument*) { processBlockLock.exitWrite(); }

juce::ARAAudioModification* CouperDocumentController::doCreateAudioModification (juce::ARAAudioSource* audioSource,
                                                                                ARA::ARAAudioModificationHostRef hostRef,
                                                                                const juce::ARAAudioModification* clone) noexcept
{
    return new CouperAudioModification (audioSource, hostRef, clone);
}

juce::ARAPlaybackRenderer* CouperDocumentController::doCreatePlaybackRenderer() noexcept
{
    return new CouperPlaybackRenderer (getDocumentController(), *this);
}

void CouperDocumentController::didAddAudioModificationToAudioSource (juce::ARAAudioSource*, juce::ARAAudioModification* mod)
{
    ensureSamplesLoaded (static_cast<CouperAudioModification*> (mod));
}

void CouperDocumentController::didEnableAudioSourceSamplesAccess (juce::ARAAudioSource* source, bool enable)
{
    if (! enable) return;
    for (auto* mod : source->getAudioModifications<CouperAudioModification>())
        ensureSamplesLoaded (mod);
}

void CouperDocumentController::ensureSamplesLoaded (CouperAudioModification* mod)
{
    if (mod == nullptr || mod->samplesLoaded) return;
    auto* source = mod->getAudioSource();
    if (source == nullptr) return;
    const int ch = (int) source->getChannelCount();
    const int n = (int) source->getSampleCount();
    if (ch <= 0 || n <= 0) return;

    juce::ARAAudioSourceReader reader (source);
    juce::AudioBuffer<float> buf (ch, n);
    if (! reader.read (&buf, 0, n, 0, true, true))
        return;

    const char* araName = source->getName();
    const juce::String name = araName != nullptr ? juce::String::fromUTF8 (araName) : juce::String ("ARA source");
    mod->document.load (buf, source->getSampleRate(), name);
    mod->samplesLoaded = true;
}

void CouperDocumentController::notifyModificationEdited (CouperAudioModification* mod)
{
    if (mod == nullptr) return;
    juce::MessageManager::callAsync ([mod]
    {
        mod->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), true);
        for (auto* region : mod->getPlaybackRegions())
            region->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), true);
    });
}

CouperAudioModification* CouperDocumentController::getActiveModification()
{
    auto* doc = getDocument();
    if (doc == nullptr) return nullptr;
    for (auto* source : doc->getAudioSources<juce::ARAAudioSource>())
    {
        const auto& mods = source->getAudioModifications<CouperAudioModification>();
        if (mods.empty()) continue;
        ensureSamplesLoaded (mods.front());
        return mods.front();
    }
    return nullptr;
}

bool CouperDocumentController::doRestoreObjectsFromStream (juce::ARAInputStream& input, const juce::ARARestoreObjectsFilter* filter) noexcept
{
    const auto num = input.readInt64();
    for (juce::int64 i = 0; i < num; ++i)
    {
        const juce::String id = input.readString();
        const int bytes = input.readInt();
        juce::MemoryBlock mb ((size_t) juce::jmax (0, bytes));
        if (bytes > 0) input.read (mb.getData(), bytes);
        auto* mod = filter->getAudioModificationToRestoreStateWithID<CouperAudioModification> (id.getCharPointer());
        if (mod == nullptr) continue;
        if (bytes > 0) mod->document.deserialize (mb);
        mod->samplesLoaded = mod->document.isLoaded();
        if (mod->samplesLoaded)
        {
            mod->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), false);
            for (auto* region : mod->getPlaybackRegions())
                region->notifyContentChanged (juce::ARAContentUpdateScopes::samplesAreAffected(), false);
        }
    }
    return ! input.failed();
}

bool CouperDocumentController::doStoreObjectsToStream (juce::ARAOutputStream& output, const juce::ARAStoreObjectsFilter* filter) noexcept
{
    const auto& mods = filter->getAudioModificationsToStore<CouperAudioModification>();
    if (! output.writeInt64 ((juce::int64) mods.size())) return false;
    for (auto* mod : mods)
    {
        if (! output.writeString (juce::String (mod->getPersistentID()))) return false;
        auto mb = mod->document.serialize();
        if (! output.writeInt ((int) mb.getSize())) return false;
        if (mb.getSize() > 0 && ! output.write (mb.getData(), mb.getSize())) return false;
    }
    return true;
}
}

// JUCE looks up this factory when IS_ARA_EFFECT is enabled.
const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<choucp::CouperDocumentController>();
}
