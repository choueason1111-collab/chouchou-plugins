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
}

void CouperPlaybackRenderer::releaseResources() {}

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
        const auto renderRange = blockRange.getIntersectionWith (playbackSampleRange);
        if (renderRange.isEmpty()) continue;

        auto* modification = playbackRegion->getAudioModification<CouperAudioModification>();
        if (modification == nullptr || ! modification->document.isLoaded()) continue;

        const auto& doc = modification->document;
        const juce::ScopedTryReadLock docLock (doc.getLock());
        if (! docLock.isLocked()) continue;

        const double srcRate = juce::jmax (1.0, doc.getSampleRate());
        const double step = srcRate / sampleRate;
        double pos = playbackRegion->getStartInAudioModificationTime() * srcRate
                   + (double) (renderRange.getStart() - playbackSampleRange.getStart()) * step;
        sync::renderInto (doc.playback(), buffer, (int) (renderRange.getStart() - blockRange.getStart()),
                          (int) renderRange.getLength(), pos, step, {});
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
    if (auto* a = active.load())
    {
        ensureSamplesLoaded (a);
        return a;
    }
    auto* doc = getDocument();
    if (doc == nullptr) return nullptr;
    for (auto* source : doc->getAudioSources<juce::ARAAudioSource>())
    {
        const auto& mods = source->getAudioModifications<CouperAudioModification>();
        if (mods.empty()) continue;
        ensureSamplesLoaded (mods.front());
        active.store (mods.front());
        return mods.front();
    }
    return nullptr;
}

void CouperDocumentController::setActiveModification (CouperAudioModification* mod)
{
    if (mod == nullptr) return;
    ensureSamplesLoaded (mod);
    active.store (mod);
}

void CouperDocumentController::willDestroyAudioModification (juce::ARAAudioModification* mod)
{
    if (active.load() == mod) active.store (nullptr);
    if (selectedRegion != nullptr && selectedRegion->getAudioModification() == mod) selectedRegion = nullptr;
}

void CouperDocumentController::willDestroyPlaybackRegion (juce::ARAPlaybackRegion* region)
{
    if (selectedRegion == region) selectedRegion = nullptr;
}

juce::ARAPlaybackRegion* CouperDocumentController::regionFor (CouperAudioModification* mod, double hostSeconds) const
{
    if (mod == nullptr) return nullptr;
    const auto& regions = mod->getPlaybackRegions<juce::ARAPlaybackRegion>();
    for (auto* r : regions)
        if (hostSeconds >= r->getStartInPlaybackTime() && hostSeconds < r->getEndInPlaybackTime())
            return r;
    if (selectedRegion != nullptr && selectedRegion->getAudioModification() == mod)
        return selectedRegion;
    return regions.empty() ? nullptr : regions.front();
}

sync::TimelineMap CouperDocumentController::timelineFor (CouperAudioModification* mod, double hostSeconds) const
{
    sync::TimelineMap m;
    if (mod == nullptr) return m;
    m.docRate = mod->document.isLoaded() ? mod->document.getSampleRate()
                                         : (mod->getAudioSource() != nullptr ? mod->getAudioSource()->getSampleRate() : 48000.0);
    if (auto* r = regionFor (mod, hostSeconds))
    {
        m.playStart = r->getStartInPlaybackTime();
        m.playEnd = r->getEndInPlaybackTime();
        m.docStart = r->getStartInAudioModificationTime() * m.docRate;
        m.fromRegion = true;
    }
    return m;
}

bool CouperDocumentController::readTempoMap (CouperAudioModification* mod, double hostSeconds, sync::TempoMap& out) const
{
    auto* region = regionFor (mod, hostSeconds);
    if (region == nullptr || region->getRegionSequence() == nullptr) return false;
    auto* context = region->getRegionSequence()->getMusicalContext();
    if (context == nullptr) return false;

    const ARA::PlugIn::HostContentReader<ARA::kARAContentTypeTempoEntries> tempoReader (context);
    if (! tempoReader || tempoReader.getEventCount() < 2) return false;
    std::vector<sync::TempoPoint> points;
    for (ARA::ARAInt32 i = 0; i < tempoReader.getEventCount(); ++i)
    {
        const auto e = tempoReader.getDataForEvent (i);
        points.push_back ({ e.timePosition, e.quarterPosition });
    }
    std::vector<sync::BarSig> sigs;
    const ARA::PlugIn::HostContentReader<ARA::kARAContentTypeBarSignatures> barReader (context);
    if (barReader)
        for (ARA::ARAInt32 i = 0; i < barReader.getEventCount(); ++i)
        {
            const auto e = barReader.getDataForEvent (i);
            sigs.push_back ({ e.position, (int) e.numerator, (int) e.denominator });
        }
    out.setTempo (std::move (points));
    out.setBars (std::move (sigs));
    return true;
}

ARA::PlugIn::HostPlaybackController* CouperDocumentController::hostPlayback()
{
    auto* dc = getDocumentController();
    return dc != nullptr ? dc->getHostPlaybackController() : nullptr;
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
