#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
void setRbj (chouan::Biquad& b, double fs, double f, bool highPass)
{
    const double w0 = juce::MathConstants<double>::twoPi * juce::jlimit (5.0, fs * 0.45, f) / fs;
    const double cw = std::cos (w0), alpha = std::sin (w0) / (2.0 * 0.70710678);
    const double a0 = 1.0 + alpha;
    if (highPass) { b.b0 = (1.0 + cw) * 0.5 / a0; b.b1 = -(1.0 + cw) / a0; b.b2 = b.b0; }
    else          { b.b0 = (1.0 - cw) * 0.5 / a0; b.b1 = (1.0 - cw) / a0;  b.b2 = b.b0; }
    b.a1 = -2.0 * cw / a0;
    b.a2 = (1.0 - alpha) / a0;
}
}

juce::AudioProcessorValueTreeState::ParameterLayout ChouchouAnalyserAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kTrimA, 1 }, "A Trim",
           juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kTrimB, 1 }, "B Trim",
           juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kInvA, 1 }, "A Polarity", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { kInvB, 1 }, "B Polarity", false));
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMonGain, 1 }, "Monitor Gain",
           juce::NormalisableRange<float> (-60.0f, 12.0f, 0.01f), 0.0f, juce::AudioParameterFloatAttributes().withLabel ("dB")));
    return l;
}

ChouchouAnalyserAudioProcessor::ChouchouAnalyserAudioProcessor()
    : AudioProcessor (BusesProperties()
                     .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     // Mono default: Pro Tools / AAX can only attach a mono Key Input.
                     // Stereo sidechain stays available for hosts that negotiate it.
                     .withInput ("Sidechain A", juce::AudioChannelSet::mono(), false)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pTrimA = apvts.getRawParameterValue (kTrimA);
    pTrimB = apvts.getRawParameterValue (kTrimB);
    pInvA = apvts.getRawParameterValue (kInvA);
    pInvB = apvts.getRawParameterValue (kInvB);
    pMonGain = apvts.getRawParameterValue (kMonGain);
    zeros.assign (16384, 0.0f);
    fifo.prepare (1 << 17, 512);
    analysisCore.prepare (48000.0);
    applyUiToCore();
}

ChouchouAnalyserAudioProcessor::~ChouchouAnalyserAudioProcessor() { stopWorker(); }

bool ChouchouAnalyserAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet();
    const auto& out = l.getMainOutputChannelSet();
    if (in != out) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    if (l.inputBuses.size() > 1)
    {
        const auto& sc = l.getChannelSet (true, 1);
        if (! sc.isDisabled() && sc != juce::AudioChannelSet::mono() && sc != juce::AudioChannelSet::stereo()) return false;
    }
    return true;
}

void ChouchouAnalyserAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    blockSize = samplesPerBlock;
    stopWorker();
    fifo.reset();
    analysisCore.prepare (sampleRate);
    applyUiToCore();
    applyMonitor();
    for (auto& ch : monHp) for (auto& b : ch) b.reset();
    for (auto& ch : monLp) for (auto& b : ch) b.reset();
    monAppliedLo = monAppliedHi = -1.0f;
    startWorker();
}

void ChouchouAnalyserAudioProcessor::startWorker()
{
    if (worker != nullptr) return;
    worker = std::make_unique<Worker> (*this);
    worker->startThread (juce::Thread::Priority::normal);
}

void ChouchouAnalyserAudioProcessor::stopWorker()
{
    if (worker == nullptr) return;
    worker->stopThread (2000);
    worker.reset();
}

bool ChouchouAnalyserAudioProcessor::drainOnce()
{
    std::unique_lock<std::mutex> lk (drainMutex, std::try_to_lock);
    if (! lk.owns_lock()) return false;
    chouan::BlockInfo info;
    if (! fifo.pop (info, scratch)) return false;
    analysisCore.process (info, scratch[0].data(), scratch[1].data(), scratch[2].data(), scratch[3].data());
    return true;
}

void ChouchouAnalyserAudioProcessor::drainNow()
{
    for (;;)
    {
        std::lock_guard<std::mutex> lk (drainMutex);
        chouan::BlockInfo info;
        if (! fifo.pop (info, scratch)) break;
        analysisCore.process (info, scratch[0].data(), scratch[1].data(), scratch[2].data(), scratch[3].data());
    }
}

void ChouchouAnalyserAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    if (n <= 0) return;

    auto main = getBusBuffer (buffer, true, 0);
    const int mainCh = main.getNumChannels();
    const int totalIn = getTotalNumInputChannels();
    // Prefer the channels the host actually delivered. AAX Key Input is mono and sits
    // right after the main bus; the bus-enable flag can lag the audio callback.
    const bool haveSc = mainCh > 0 && totalIn > mainCh && buffer.getNumChannels() >= totalIn;
    const bool scEnabled = haveSc;

    chouan::BlockInfo bi;
    bi.sampleRate = sr;
    bi.aBusEnabled = scEnabled;
    bi.aGain = juce::Decibels::decibelsToGain (pTrimA->load());
    bi.bGain = juce::Decibels::decibelsToGain (pTrimB->load());
    bi.aInv = pInvA->load() > 0.5f;
    bi.bInv = pInvB->load() > 0.5f;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto t = pos->getTimeInSamples()) { bi.hostValid = true; bi.hostPos = *t; }
            bi.playing = pos->getIsPlaying();
            if (pos->getIsLooping())
                if (auto lp = pos->getLoopPoints())
                    if (auto bpm = pos->getBpm())
                    {
                        const double secPerQuarter = 60.0 / juce::jmax (1.0, *bpm);
                        bi.loopValid = true;
                        bi.loopStart = (int64_t) std::llround (lp->ppqStart * secPerQuarter * sr);
                        bi.loopEnd = (int64_t) std::llround (lp->ppqEnd * secPerQuarter * sr);
                    }
        }
    }

    const float* bL = main.getNumChannels() > 0 ? main.getReadPointer (0) : zeros.data();
    const float* bR = main.getNumChannels() > 1 ? main.getReadPointer (1) : bL;
    const float* aL = haveSc ? buffer.getReadPointer (mainCh) : zeros.data();
    const float* aR = haveSc ? (totalIn > mainCh + 1 ? buffer.getReadPointer (mainCh + 1) : aL) : zeros.data();

    // capture first (the audio is not modified unless the monitor is on)
    const int seg = (int) zeros.size();
    for (int start = 0; start < n; start += seg)
    {
        const int m = std::min (seg, n - start);
        chouan::BlockInfo b = bi;
        b.n = m;
        b.hostPos = bi.hostPos + start;
        fifo.push (b, haveSc ? aL + start : zeros.data(), haveSc ? aR + start : zeros.data(), bL + start, bR + start);
    }

    const int src = monSrc.load();
    if (src > 0)
    {
        const float lo = monLo.load(), hi = monHi.load();
        if (lo != monAppliedLo || hi != monAppliedHi)
        {
            for (int c = 0; c < 4; ++c)
                for (int s = 0; s < 2; ++s) { setRbj (monHp[c][s], sr, lo, true); setRbj (monLp[c][s], sr, hi, false); }
            monAppliedLo = lo; monAppliedHi = hi;
        }
        const float gain = juce::Decibels::decibelsToGain (pMonGain->load(), -60.0f);
        const int chans = main.getNumChannels();
        for (int c = 0; c < chans; ++c)
        {
            float* out = main.getWritePointer (c);
            const float* a = (c == 0) ? aL : aR;
            for (int i = 0; i < n; ++i)
            {
                const double b = out[i], aa = haveSc ? (c == 0 ? aL[i] : aR[i]) : 0.0;
                juce::ignoreUnused (a);
                double x = src == 1 ? aa : (src == 2 ? b : b - aa);
                for (int s = 0; s < 2; ++s) x = monHp[c][s].process (x);
                for (int s = 0; s < 2; ++s) x = monLp[c][s].process (x);
                out[i] = (float) x * gain;
            }
        }
    }
}

juce::AudioProcessorEditor* ChouchouAnalyserAudioProcessor::createEditor() { return new ChouchouAnalyserEditor (*this); }

// ---------------------------------------------------------------- UI state
float ChouchouAnalyserAudioProcessor::uiFloat (const juce::String& id, float def) const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.hasProperty (id) ? (float) (double) uiTree.getProperty (id) : def;
}
int ChouchouAnalyserAudioProcessor::uiInt (const juce::String& id, int def) const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.hasProperty (id) ? (int) uiTree.getProperty (id) : def;
}
juce::int64 ChouchouAnalyserAudioProcessor::uiInt64 (const juce::String& id, juce::int64 def) const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.hasProperty (id) ? (juce::int64) uiTree.getProperty (id) : def;
}
bool ChouchouAnalyserAudioProcessor::uiBool (const juce::String& id, bool def) const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.hasProperty (id) ? (bool) uiTree.getProperty (id) : def;
}
juce::String ChouchouAnalyserAudioProcessor::uiString (const juce::String& id, const juce::String& def) const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.hasProperty (id) ? uiTree.getProperty (id).toString() : def;
}
bool ChouchouAnalyserAudioProcessor::uiHas (const juce::String& id) const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.hasProperty (id);
}

void ChouchouAnalyserAudioProcessor::setUi (const juce::String& id, const juce::var& v)
{
    {
        const juce::ScopedLock sl (uiLock);
        if (v.isVoid()) uiTree.removeProperty (id, nullptr);
        else uiTree.setProperty (id, v, nullptr);
    }
    applyUiToCore();
}

juce::ValueTree ChouchouAnalyserAudioProcessor::uiSnapshot() const
{
    const juce::ScopedLock sl (uiLock);
    return uiTree.createCopy();
}

void ChouchouAnalyserAudioProcessor::restoreUi (const juce::ValueTree& t)
{
    {
        const juce::ScopedLock sl (uiLock);
        uiTree = t.isValid() ? t.createCopy() : juce::ValueTree ("UI");
    }
    applyUiToCore();
}

void ChouchouAnalyserAudioProcessor::applyUiToCore()
{
    chouan::CoreConfig c;
    c.spectrum.fftOrder = uiInt ("fftOrder", 12);
    c.spectrum.window = uiInt ("window", 0);
    c.spectrum.overlap = uiFloat ("overlap", 50.0f);
    c.spectrum.zeroPad = uiInt ("zeroPad", 1);
    c.spectrum.averaging = uiFloat ("averaging", 0.5f);
    c.spectrum.channelMode = uiInt ("chMode", 2);
    c.spectrum.normMode = uiInt ("normMode", 0);
    c.spectrum.noiseFloorDb = uiFloat ("noiseFloor", -90.0f);
    c.spectrum.peakDecay = uiFloat ("peakDecay", 20.0f);
    c.spectrum.avgSeconds = uiFloat ("avgSeconds", 5.0f);
    c.spectrum.octaveFraction = uiInt ("octave", 3);
    c.useAligned = uiBool ("useAligned", false);
    c.rmsWindowMs = uiFloat ("rmsMs", 300.0f);
    c.detectors.clipThresholdDb = uiFloat ("clipDb", -0.001f);
    c.detectors.clipMinRun = uiInt ("clipRun", 3);
    c.detectors.transientRiseDb = uiFloat ("trRise", 9.0f);
    c.detectors.silenceDb = uiFloat ("silDb", -60.0f);
    c.detectors.silenceMinMs = uiFloat ("silMs", 100.0f);
    analysisCore.setConfig (c);
    if (! uiBool ("alignAuto", false)) analysisCore.setAlignOffset (uiInt ("alignOffset", 0));   // auto mode: the core owns the offset
    analysisCore.setAlignAuto (uiBool ("alignAuto", false));
    analysisCore.setAlignLock (uiBool ("alignLock", false));
    applyMonitor();
}

void ChouchouAnalyserAudioProcessor::applyMonitor()
{
    monLo.store (juce::jlimit (20.0f, 20000.0f, uiFloat ("monLo", 200.0f)));
    monHi.store (juce::jlimit (20.0f, 20000.0f, uiFloat ("monHi", 2000.0f)));
    monSrc.store (juce::jlimit (0, 3, uiInt ("monSrc", 0)));
}

// ---------------------------------------------------------------- state
void ChouchouAnalyserAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto root = std::make_unique<juce::XmlElement> ("chouchouAnalyser");
    root->setAttribute ("version", 1);
    if (auto xml = apvts.copyState().createXml()) root->addChildElement (xml.release());
    if (auto ui = uiSnapshot().createXml()) root->addChildElement (ui.release());
    auto* refsXml = root->createNewChildElement ("References");
    const auto refs = analysisCore.getReferences();
    for (size_t i = 0; i < refs.size(); ++i)
    {
        if (! refs[i].valid) continue;
        auto* e = refsXml->createNewChildElement ("Ref");
        e->setAttribute ("slot", (int) i);
        e->setAttribute ("name", refs[i].name);
        e->setAttribute ("source", refs[i].source);
        e->setAttribute ("fs", refs[i].fs);
        juce::MemoryBlock mb (refs[i].db.data(), refs[i].db.size() * sizeof (float));
        e->setAttribute ("data", mb.toBase64Encoding());
    }
    copyXmlToBinary (*root, dest);
}

void ChouchouAnalyserAudioProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("chouchouAnalyser")) return;
    if (auto* a = xml->getChildByName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*a));
    if (auto* u = xml->getChildByName ("UI")) restoreUi (juce::ValueTree::fromXml (*u));
    if (auto* r = xml->getChildByName ("References"))
    {
        std::vector<chouan::RefSlot> refs (8);
        for (auto* e : r->getChildWithTagNameIterator ("Ref"))
        {
            const int slot = e->getIntAttribute ("slot", -1);
            if (slot < 0 || slot >= 8) continue;
            juce::MemoryBlock mb;
            if (! mb.fromBase64Encoding (e->getStringAttribute ("data"))) continue;
            if (mb.getSize() != chouan::kDispBins * sizeof (float)) continue;
            auto& rs = refs[(size_t) slot];
            rs.valid = true; rs.name = e->getStringAttribute ("name"); rs.source = e->getIntAttribute ("source");
            rs.fs = e->getDoubleAttribute ("fs", 48000.0);
            rs.db.resize ((size_t) chouan::kDispBins);
            std::memcpy (rs.db.data(), mb.getData(), mb.getSize());
        }
        analysisCore.setReferences (refs);
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChouchouAnalyserAudioProcessor(); }
