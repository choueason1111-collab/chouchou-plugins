#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace choucp;

namespace
{
constexpr int kStateMagic = 0x43435032;   // "CCP2": anchor + document
double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
}

ChouchouCouperAudioProcessor::ChouchouCouperAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void ChouchouCouperAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSr = sampleRate;
    prepareToPlayForARA (sampleRate, samplesPerBlock, getMainBusNumOutputChannels(), getProcessingPrecision());
}

void ChouchouCouperAudioProcessor::releaseResources()
{
    releaseResourcesForARA();
}

bool ChouchouCouperAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ChouchouCouperAudioProcessor::captureHost()
{
    HostInfo h;
    h.hostRate = currentSr;
    h.stampMs = nowMs();
    if (wrapperType != wrapperType_Standalone)
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                h.valid = true;
                h.playing = pos->getIsPlaying();
                h.recording = pos->getIsRecording();
                h.looping = pos->getIsLooping();
                h.samples = pos->getTimeInSamples().orFallback (0);
                h.seconds = pos->getTimeInSeconds().orFallback ((double) h.samples / juce::jmax (1.0, currentSr));
                if (auto bpm = pos->getBpm()) { h.bpm = *bpm; h.hasBpm = *bpm > 0.0; }
                if (auto sig = pos->getTimeSignature())
                    if (sig->numerator > 0 && sig->denominator > 0) { h.num = sig->numerator; h.den = sig->denominator; h.hasSig = true; }
                if (auto ppq = pos->getPpqPosition()) { h.ppq = *ppq; h.hasPpq = true; }
                if (auto bar = pos->getPpqPositionOfLastBarStart()) h.barStartPpq = *bar;
                else if (h.hasPpq)
                {
                    const double len = h.num * 4.0 / h.den;
                    h.barStartPpq = std::floor (h.ppq / len) * len;
                }
                if (auto bars = pos->getBarCount()) h.barCount = (int) *bars;
                if (auto loop = pos->getLoopPoints()) { h.loopStartPpq = loop->ppqStart; h.loopEndPpq = loop->ppqEnd; h.hasLoop = true; }
            }
    audioHost = h;
    const juce::SpinLock::ScopedTryLockType tl (hostLock);
    if (tl.isLocked()) host = h;
}

void ChouchouCouperAudioProcessor::renderLocal (juce::AudioBuffer<float>& buffer, SampleDocument& doc, int numSamples)
{
    const juce::ScopedTryReadLock dl (doc.getLock());
    if (! dl.isLocked()) return;
    double pos = localPos.load();
    const double seek = localSeek.exchange (-1.0);
    if (seek >= 0.0) pos = seek;
    const double docRate = juce::jmax (1.0, doc.getSampleRate());
    sync::PlayRange range;
    if (loopOn.load()) { range.loopStart = loopFirst.load(); range.loopEnd = loopEnd.load(); }
    range.stopAt = localStopAt.load();
    const bool more = sync::renderInto (doc.playback(), buffer, 0, numSamples, pos, docRate / juce::jmax (1.0, currentSr), range);
    localRate.store (docRate);
    localStampMs.store (nowMs());
    if (! more)
    {
        localState.store (kStopped);
        localStopAt.store (-1.0);
        pos = localStart.load();
    }
    localPos.store (pos);
}

void ChouchouCouperAudioProcessor::renderHostTimeline (juce::AudioBuffer<float>& buffer, SampleDocument& doc, const HostInfo& h)
{
    const juce::ScopedTryReadLock dl (doc.getLock());
    if (! dl.isLocked()) return;
    const double docRate = juce::jmax (1.0, doc.getSampleRate());
    double pos = (h.seconds - anchorSec.load()) * docRate;
    sync::renderInto (doc.playback(), buffer, 0, buffer.getNumSamples(), pos, docRate / juce::jmax (1.0, currentSr), {});
}

void ChouchouCouperAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused (midi);
    juce::ScopedNoDenormals noDenormals;

    captureHost();
    const auto& h = audioHost;
    const int n = buffer.getNumSamples();
    if (h.playing && localState.load() == kPlaying)
        localState.store (kStopped);

    if (processBlockForARA (buffer, isRealtime(), getPlayHead()))
    {
        if (localState.load() == kPlaying && ! h.playing)
            if (auto* c = araController())
            {
                const auto lock = c->tryLockModel();
                if (lock.isLocked())
                    if (auto* mod = c->activeForAudio())
                        if (mod->document.isLoaded())
                            renderLocal (buffer, mod->document, n);
            }
        return;
    }

    // Insert or standalone: the loaded document replaces the input, otherwise pass through.
    if (! localDoc.isLoaded())
        return;
    buffer.clear();
    if (h.playing)
        renderHostTimeline (buffer, localDoc, h);
    else if (localState.load() == kPlaying)
        renderLocal (buffer, localDoc, n);
}

double ChouchouCouperAudioProcessor::getTailLengthSeconds() const
{
    double tail = 0.0;
    if (getTailLengthSecondsForARA (tail)) return tail;
    return 0.0;
}

CouperDocumentController* ChouchouCouperAudioProcessor::araController()
{
    if (auto* dc = getDocumentController())
        return juce::ARADocumentControllerSpecialisation::getSpecialisedDocumentController<CouperDocumentController> (dc);
    return nullptr;
}

SampleDocument& ChouchouCouperAudioProcessor::document()
{
    if (auto* c = araController())
        if (auto* mod = c->getActiveModification())
            return mod->document;
    return localDoc;
}

EditingEngine& ChouchouCouperAudioProcessor::engine()
{
    if (auto* c = araController())
        if (auto* mod = c->getActiveModification())
            return mod->engine;
    return localEngine;
}

bool ChouchouCouperAudioProcessor::loadAudioFile (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return false;
    juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, true);
    stop();
    document().load (buf, reader->sampleRate, file.getFileName());
    localPos.store (0.0);
    localStart.store (0.0);
    notifyEdited();
    return true;
}

bool ChouchouCouperAudioProcessor::loadZFile (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return false;
    juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, true);
    document().loadZ (buf, file.getFileName());
    return true;
}

bool ChouchouCouperAudioProcessor::exportAudioFile (const juce::File& file)
{
    auto& doc = document();
    if (! doc.isLoaded()) return false;
    juce::WavAudioFormat wav;
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), doc.getSampleRate(),
                                                                         (unsigned int) doc.getNumChannels(), 24, {}, 0));
    if (writer == nullptr) return false;
    stream.release();
    const juce::ScopedReadLock sl (doc.getLock());
    writer->writeFromAudioSampleBuffer (doc.samples(), 0, doc.getNumSamples());
    return true;
}

void ChouchouCouperAudioProcessor::notifyEdited()
{
    if (auto* c = araController())
        if (auto* mod = c->getActiveModification())
            c->notifyModificationEdited (mod);
}

// ---------------------------------------------------------------------------------------------
// Transport and DAW sync

ChouchouCouperAudioProcessor::SyncMode ChouchouCouperAudioProcessor::syncMode()
{
    if (isBoundToARA())
    {
        auto* c = araController();
        return c != nullptr && c->hostPlayback() != nullptr ? SyncMode::AraHost : SyncMode::AraLocal;
    }
    if (wrapperType == wrapperType_Standalone) return SyncMode::Standalone;
    return hostInfo().valid ? SyncMode::HostInsert : SyncMode::Standalone;
}

juce::String ChouchouCouperAudioProcessor::syncModeText()
{
    switch (syncMode())
    {
        case SyncMode::AraHost:    return "ARA: DAW transport";
        case SyncMode::AraLocal:   return "ARA: plugin playback";
        case SyncMode::HostInsert: return "Host sync (insert)";
        case SyncMode::Standalone: return "Standalone";
    }
    return {};
}

ChouchouCouperAudioProcessor::HostInfo ChouchouCouperAudioProcessor::hostInfo() const
{
    const juce::SpinLock::ScopedLockType l (hostLock);
    return host;
}

double ChouchouCouperAudioProcessor::hostSecondsNow() const
{
    const auto h = hostInfo();
    if (! h.valid) return 0.0;
    if (! h.playing) return h.seconds;
    return h.seconds + juce::jlimit (0.0, 0.25, (nowMs() - h.stampMs) / 1000.0);
}

void ChouchouCouperAudioProcessor::updateSync()
{
    const auto h = hostInfo();
    const auto mode = syncMode();
    const double now = hostSecondsNow();
    auto& doc = document();
    const double docRate = doc.isLoaded() ? doc.getSampleRate() : currentSr;
    auto* c = araController();
    auto* mod = c != nullptr ? c->getActiveModification() : nullptr;

    if ((mode == SyncMode::AraHost || mode == SyncMode::AraLocal) && c != nullptr)
        timeline = c->timelineFor (mod, now);
    else
    {
        timeline = {};
        timeline.docRate = docRate;
        if (mode == SyncMode::HostInsert) timeline.playStart = anchorSec.load();
    }

    sync::TempoMap t;
    bool haveTempo = c != nullptr && c->readTempoMap (mod, now, t);
    if (! haveTempo && h.valid && h.hasBpm)
    {
        t = sync::TempoMap::constant (h.bpm, h.num, h.den, h.seconds, h.hasPpq ? h.ppq : h.seconds * h.bpm / 60.0,
                                      h.barStartPpq, h.barCount >= 0 ? h.barCount + 1 : -1);
        haveTempo = true;
    }
    tempo = haveTempo ? t : sync::TempoMap();

    if (h.playing && ! lastHostPlaying && araStopAtSec < 0.0) hostPlayStartSec = h.seconds;
    if (! h.playing) araStopAtSec = -1.0;
    lastHostPlaying = h.playing;

    if (mode != SyncMode::AraHost) return;
    auto* pc = c->hostPlayback();
    if (h.playing && araStopAtSec >= 0.0 && now >= araStopAtSec)
    {
        pc->requestStopPlayback();
        pc->requestSetPlaybackPosition (hostPlayStartSec);
        araStopAtSec = -1.0;
    }
    const auto lr = getLoopRange();
    if (loopOn.load() && lr.getLength() > 0 && (! sentCycleOn || lr != sentCycle))
    {
        pc->requestSetCycleRange (timeline.secondsAt (lr.getStart()), lr.getLength() / juce::jmax (1.0, timeline.docRate));
        pc->requestEnableCycle (true);
        sentCycle = lr;
        sentCycleOn = true;
    }
    else if (! loopOn.load() && sentCycleOn)
    {
        pc->requestEnableCycle (false);
        sentCycleOn = false;
    }
}

ChouchouCouperAudioProcessor::PlayheadView ChouchouCouperAudioProcessor::playheadView() const
{
    PlayheadView v;
    const int ls = localState.load();
    if (ls != kStopped)
    {
        double pos = localPos.load();
        if (ls == kPlaying)
            pos += juce::jlimit (0.0, 0.25, (nowMs() - localStampMs.load()) / 1000.0) * localRate.load();
        if (loopOn.load() && ls == kPlaying)
        {
            const double a = loopFirst.load(), b = loopEnd.load();
            if (b - a >= 1.0 && pos >= b) pos = a + std::fmod (pos - b, b - a);
        }
        v.index = pos;
        v.running = ls == kPlaying;
        return v;
    }
    const auto h = hostInfo();
    if (h.valid)
    {
        const double s = hostSecondsNow();
        if (! timeline.fromRegion || timeline.contains (s))
            v.index = timeline.docIndexAt (s);
        v.running = h.playing;
        v.fromHost = true;
        return v;
    }
    v.index = localPos.load();
    return v;
}

bool ChouchouCouperAudioProcessor::hostLoopRange (double& firstIndex, double& endIndex) const
{
    const auto h = hostInfo();
    if (! h.valid || ! h.looping || ! h.hasLoop || h.loopEndPpq <= h.loopStartPpq) return false;
    firstIndex = timeline.docIndexAt (tempo.secondsAt (h.loopStartPpq));
    endIndex = timeline.docIndexAt (tempo.secondsAt (h.loopEndPpq));
    return endIndex > firstIndex;
}

bool ChouchouCouperAudioProcessor::isRunning() const
{
    return localState.load() == kPlaying || hostInfo().playing;
}

bool ChouchouCouperAudioProcessor::isPaused() const { return localState.load() == kPaused; }

bool ChouchouCouperAudioProcessor::canControlTransport()
{
    return syncMode() != SyncMode::HostInsert || ! hostInfo().playing;
}

bool ChouchouCouperAudioProcessor::play()
{
    auto& doc = document();
    if (! doc.isLoaded()) return false;
    const auto mode = syncMode();
    if (mode == SyncMode::AraHost)
    {
        if (! hostInfo().playing)
        {
            hostPlayStartSec = hostSecondsNow();
            araStopAtSec = -1.0;
            araController()->hostPlayback()->requestStartPlayback();
        }
        return true;
    }
    if (mode == SyncMode::HostInsert && hostInfo().playing) return false;

    const int ls = localState.load();
    if (ls == kPlaying) return true;
    if (ls == kPaused) { localStampMs.store (nowMs()); localState.store (kPlaying); return true; }

    int start = juce::jlimit (0, juce::jmax (0, doc.getNumSamples() - 1), doc.getCursor());
    if (loopOn.load())
    {
        const auto lr = getLoopRange();
        if (lr.getLength() > 0 && (start < lr.getStart() || start >= lr.getEnd())) start = lr.getStart();
    }
    localStart.store ((double) start);
    localSeek.store (-1.0);
    localPos.store ((double) start);
    localStopAt.store (-1.0);
    localRate.store (doc.getSampleRate());
    localStampMs.store (nowMs());
    localState.store (kPlaying);
    return true;
}

void ChouchouCouperAudioProcessor::pause()
{
    if (syncMode() == SyncMode::AraHost)
    {
        if (hostInfo().playing)
        {
            const double here = hostSecondsNow();
            auto* pc = araController()->hostPlayback();
            pc->requestStopPlayback();
            pc->requestSetPlaybackPosition (here);
            araStopAtSec = -1.0;
        }
        else play();
        return;
    }
    const int ls = localState.load();
    if (ls == kPlaying) localState.store (kPaused);
    else if (ls == kPaused) play();
}

void ChouchouCouperAudioProcessor::stop()
{
    if (syncMode() == SyncMode::AraHost)
    {
        if (hostInfo().playing)
        {
            auto* pc = araController()->hostPlayback();
            pc->requestStopPlayback();
            pc->requestSetPlaybackPosition (hostPlayStartSec);
        }
        araStopAtSec = -1.0;
        return;
    }
    localState.store (kStopped);
    localStopAt.store (-1.0);
    localSeek.store (-1.0);
    localPos.store (localStart.load());
}

bool ChouchouCouperAudioProcessor::togglePlayStop()
{
    if (isRunning()) { stop(); return false; }
    return play();
}

bool ChouchouCouperAudioProcessor::playRange (int first, int endExclusive)
{
    auto& doc = document();
    if (! doc.isLoaded() || endExclusive <= first) return false;
    const auto mode = syncMode();
    if (mode == SyncMode::AraHost)
    {
        auto* pc = araController()->hostPlayback();
        hostPlayStartSec = timeline.secondsAt (first);
        pc->requestSetPlaybackPosition (hostPlayStartSec);
        araStopAtSec = loopOn.load() ? -1.0 : timeline.secondsAt (endExclusive);
        if (! hostInfo().playing) pc->requestStartPlayback();
        return true;
    }
    if (mode == SyncMode::HostInsert && hostInfo().playing) return false;
    localState.store (kStopped);
    localStart.store ((double) first);
    localSeek.store (-1.0);
    localPos.store ((double) first);
    localStopAt.store (loopOn.load() ? -1.0 : (double) endExclusive);
    localRate.store (doc.getSampleRate());
    localStampMs.store (nowMs());
    localState.store (kPlaying);
    return true;
}

void ChouchouCouperAudioProcessor::locate (int docIndex)
{
    if (syncMode() == SyncMode::AraHost)
    {
        hostPlayStartSec = timeline.secondsAt (docIndex);
        araController()->hostPlayback()->requestSetPlaybackPosition (hostPlayStartSec);
        return;
    }
    localStart.store ((double) docIndex);
    if (localState.load() == kPlaying) localSeek.store ((double) docIndex);
    else localPos.store ((double) docIndex);
}

void ChouchouCouperAudioProcessor::returnToStart()
{
    if (syncMode() == SyncMode::AraHost)
    {
        hostPlayStartSec = timeline.fromRegion ? timeline.playStart : 0.0;
        araController()->hostPlayback()->requestSetPlaybackPosition (hostPlayStartSec);
        return;
    }
    locate (0);
}

void ChouchouCouperAudioProcessor::setLoop (bool on) { loopOn.store (on); }

void ChouchouCouperAudioProcessor::setLoopRange (int first, int endExclusive)
{
    loopFirst.store (juce::jmax (0, first));
    loopEnd.store (juce::jmax (juce::jmax (0, first), endExclusive));
}

void ChouchouCouperAudioProcessor::setAnchorToHostPosition()
{
    if (hostInfo().valid) anchorSec.store (hostSecondsNow());
}

void ChouchouCouperAudioProcessor::selectFromHost (const juce::ARAViewSelection& selection)
{
    auto* c = araController();
    if (c == nullptr) return;
    for (auto* region : selection.getEffectivePlaybackRegions<juce::ARAPlaybackRegion>())
        if (auto* mod = region->getAudioModification<CouperAudioModification>())
        {
            c->setSelectedRegion (region);
            c->setActiveModification (mod);
            break;
        }

    const auto range = selection.getTimeRange();
    if (range == nullptr) return;
    auto* mod = c->getActiveModification();
    if (mod == nullptr || ! mod->document.isLoaded()) return;
    const auto map = c->timelineFor (mod, range->start);
    auto& doc = mod->document;
    const double n = (double) doc.getNumSamples();
    const double a = juce::jlimit (0.0, n, map.docIndexAt (range->start));
    const double b = juce::jlimit (0.0, n, map.docIndexAt (range->start + range->duration));
    if (b - a < 1.0) return;
    doc.selectRange ((int) std::floor (a), (int) std::ceil (b) - 1, false);
    doc.pushSelectionHistory();
}

// ---------------------------------------------------------------------------------------------

void ChouchouCouperAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream out (destData, false);
    out.writeInt (kStateMagic);
    out.writeDouble (anchorSec.load());
    const auto doc = document().serialize();
    out.writeInt ((int) doc.getSize());
    out.write (doc.getData(), doc.getSize());
}

void ChouchouCouperAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::MemoryInputStream in (data, (size_t) juce::jmax (0, sizeInBytes), false);
    if (sizeInBytes >= 16 && in.readInt() == kStateMagic)
    {
        anchorSec.store (in.readDouble());
        const int len = in.readInt();
        juce::MemoryBlock mb;
        if (len > 0) in.readIntoMemoryBlock (mb, len);
        document().deserialize (mb);
        return;
    }
    juce::MemoryBlock mb (data, (size_t) juce::jmax (0, sizeInBytes));
    document().deserialize (mb);
}

juce::AudioProcessorEditor* ChouchouCouperAudioProcessor::createEditor()
{
    return new ChouchouCouperEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChouchouCouperAudioProcessor(); }
