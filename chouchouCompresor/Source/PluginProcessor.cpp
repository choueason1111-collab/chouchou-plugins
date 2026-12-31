/*
  ==============================================================================

    ChouChou Compressor — serial signal flow

      Stage 1  BOOST  → Stage 2  COMP (+ Makeup)  → Stage 3  MIX (dry/wet)

    Each stage has its own parameters. Stages do not rewrite each other's knobs.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float kEps       = 1.0e-8f;
    constexpr float kGainFloor = 1.0e-4f;   // -80 dB
    constexpr float kGainCeil  = 32.0f;     // +30.1 dB
    constexpr float kColaNorm  = 2.0f / 3.0f; // Hann + hop N/4

    constexpr float kSilencePeak = 1.0e-5f; // ~-100 dBFS

    // MaxMSP pfft~ feel across FFT sizes (raw cartopol-like amp at N=2048).
    constexpr float kMagRefFftSize = 2048.0f;

    // Hann + bin-centered full-scale sine → |X|≈N/4; after *(2048/N) → 512.
    constexpr float kSpectralFullScale = 512.0f;

    // Boost ignores empty FFT bins so the noise floor is not expanded to +30 dB.
    constexpr float kBoostNoiseFloorDb = -90.0f;

    // Ten bands spanning 1 Hz … 96 kHz (Nyquist caps what FFT bins exist).
    int tessituraIndex (float hz) noexcept
    {
        static constexpr float hi[] = {
            60.0f, 120.0f, 250.0f, 500.0f, 1000.0f, 2000.0f, 4000.0f, 8000.0f, 20000.0f
        };
        for (int i = 0; i < 9; ++i)
            if (hz < hi[i])
                return i;
        return 9;
    }

    static const char* tessituraName (int index) noexcept
    {
        static constexpr const char* names[NewProjectAudioProcessor::kTessituras] = {
            "1-60 Hz", "60-120 Hz", "120-250 Hz", "250-500 Hz", "0.5-1 kHz",
            "1-2 kHz", "2-4 kHz", "4-8 kHz", "8-20 kHz", "20-96 kHz"
        };
        return names[(size_t) juce::jlimit (0, NewProjectAudioProcessor::kTessituras - 1, index)];
    }
}

//==============================================================================
int NewProjectAudioProcessor::fftSizeChoiceToOrder (int choiceIndex) noexcept
{
    switch (juce::jlimit (0, 3, choiceIndex))
    {
        case 0:  return 9;
        case 1:  return 10;
        case 3:  return 12;
        default: return 11;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout NewProjectAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    // --- Stage 1: BOOST ---
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowthresh", 6 }, "Expander threshold",
        juce::NormalisableRange<float> { -120.0f, 0.0f, 0.1f }, -50.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dBFS")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "upratio", 5 }, "Ratio expander",
        juce::NormalisableRange<float> { 1.0f, 20.0f, 0.01f, 0.4f }, 2.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "boostatk", 5 }, "Expander attack",
        juce::NormalisableRange<float> { 0.0f, 500.0f, 0.01f, 0.35f }, 20.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "boostrel", 5 }, "Expander release",
        juce::NormalisableRange<float> { 0.0f, 2000.0f, 0.01f, 0.3f }, 200.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "boostspeed", 5 }, "Expander speed",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 50.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "expknee", 1 }, "Expander knee",
        juce::NormalisableRange<float> { 0.0f, 24.0f, 0.1f }, 6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    // --- Stage 2: COMP ---
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "highthresh", 6 }, "Compressor threshold",
        juce::NormalisableRange<float> { -80.0f, 12.0f, 0.1f }, -18.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dBFS")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "downratio", 5 }, "Ratio compression",
        juce::NormalisableRange<float> { 1.0f, 20.0f, 0.01f, 0.4f }, 4.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "gratk", 5 }, "Compressor attack",
        juce::NormalisableRange<float> { 0.0f, 500.0f, 0.01f, 0.35f }, 10.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "grrel", 5 }, "Compressor release",
        juce::NormalisableRange<float> { 0.0f, 2000.0f, 0.01f, 0.3f }, 120.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "compspeed", 5 }, "Compressor speed",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.1f }, 50.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "compknee", 1 }, "Compressor knee",
        juce::NormalisableRange<float> { 0.0f, 24.0f, 0.1f }, 6.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    // --- Stage 3: MIX / output ---
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 5 }, "Mix",
        juce::NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "makeup", 5 }, "Output",
        juce::NormalisableRange<float> { -24.0f, 24.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "autoGain", 6 }, "Auto Gain", false));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "fftsize", 5 }, "Window size",
        juce::StringArray { "512", "1024", "2048", "4096" },
        2));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "bands", 1 }, "Auditory bands", false));

    // --- Sidechain detection (per stage) ---
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "boostsc", 7 }, "Sidechain expander", false));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "compsc", 7 }, "Sidechain compression", false));

    for (int i = 0; i < NewProjectAudioProcessor::kTessituras; ++i)
    {
        const juce::String name = tessituraName (i);
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { "tessExp" + juce::String (i), 2 },
            "Expand " + name, true));
        params.push_back (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { "tessComp" + juce::String (i), 2 },
            "Compress " + name, true));
    }

    return { params.begin(), params.end() };
}

float NewProjectAudioProcessor::timeMsToCoeff (float timeMs, float hopSeconds) noexcept
{
    if (timeMs <= 0.0f || hopSeconds <= 0.0f)
        return 1.0f;

    const float t = juce::jmax (timeMs * 0.001f, hopSeconds * 0.25f);
    return 1.0f - std::exp (-hopSeconds / t);
}

float NewProjectAudioProcessor::speedToEngageCoeff (float speed0to100, float hopSeconds) noexcept
{
    // Speed = how fast to reach target AFTER Attack delay.
    // 0 → ~400 ms, 50 → ~40 ms, 100 → ~2 ms (near-instant).
    const float s = juce::jlimit (0.0f, 100.0f, speed0to100) * 0.01f;
    const float engageMs = 2.0f + 398.0f * std::pow (0.05f, s);
    return timeMsToCoeff (engageMs, hopSeconds);
}

int NewProjectAudioProcessor::attackMsToDelayHops (float attackMs, float hopSeconds) noexcept
{
    // Attack = how long to WAIT before gain starts moving toward target.
    if (attackMs <= 0.0f || hopSeconds <= 0.0f)
        return 0;

    return (int) std::ceil ((double) (attackMs * 0.001f) / (double) hopSeconds);
}

float NewProjectAudioProcessor::getHopMilliseconds() const noexcept
{
    return (float) (1000.0 * (double) hopSize / juce::jmax (1.0, currentSampleRate));
}

float NewProjectAudioProcessor::followEnvelope (float env, float mag, float atkCoeff, float relCoeff) noexcept
{
    const float coeff = mag > env ? atkCoeff : relCoeff;
    return env + coeff * (mag - env);
}

float NewProjectAudioProcessor::boostTargetGain (float magLin, float lowLin, float upRatio, float kneeDb) noexcept
{
    const float noiseFloorLin = juce::Decibels::decibelsToGain (kBoostNoiseFloorDb)
                                * kSpectralFullScale;

    // Ratio 1 = Stage 1 bypass.
    if (upRatio <= 1.0f + 1.0e-4f)
        return 1.0f;

    if (magLin < noiseFloorLin)
        return 1.0f;

    const float envDb = juce::Decibels::gainToDecibels (magLin / kSpectralFullScale, -160.0f);
    const float lowDb = juce::Decibels::gainToDecibels (lowLin / kSpectralFullScale, -160.0f);
    const float slope = 1.0f - 1.0f / upRatio;
    const float under = lowDb - envDb; // positive when quieter than the threshold
    const float knee = juce::jmax (0.0f, kneeDb);

    if (knee <= 0.01f)
    {
        if (magLin >= lowLin)
            return 1.0f;
        return juce::Decibels::decibelsToGain (under * slope);
    }

    if (under <= -knee * 0.5f)
        return 1.0f;
    if (under >= knee * 0.5f)
        return juce::Decibels::decibelsToGain (under * slope);

    const float x = under + knee * 0.5f;
    return juce::Decibels::decibelsToGain (slope * x * x / (2.0f * knee));
}

float NewProjectAudioProcessor::grTargetGain (float magLin, float highLin, float downRatio, float kneeDb) noexcept
{
    // Ratio 1 = Stage 2 bypass.
    if (downRatio <= 1.0f + 1.0e-4f)
        return 1.0f;

    const float envDb  = juce::Decibels::gainToDecibels (magLin / kSpectralFullScale, -160.0f);
    const float highDb = juce::Decibels::gainToDecibels (highLin / kSpectralFullScale, -160.0f);
    const float slope  = 1.0f - 1.0f / downRatio;
    const float over = envDb - highDb;
    const float knee = juce::jmax (0.0f, kneeDb);

    if (knee <= 0.01f)
    {
        if (magLin <= highLin)
            return 1.0f;
        return juce::Decibels::decibelsToGain ((highDb - envDb) * slope);
    }

    if (over <= -knee * 0.5f)
        return 1.0f;
    if (over >= knee * 0.5f)
        return juce::Decibels::decibelsToGain (-over * slope);

    const float x = over + knee * 0.5f;
    return juce::Decibels::decibelsToGain (-slope * x * x / (2.0f * knee));
}

void NewProjectAudioProcessor::rebuildErbBands()
{
    erbBands.clear();
    const float nyquist = (float) (0.5 * juce::jmax (1.0, currentSampleRate));
    const float binHz = (float) currentSampleRate / (float) juce::jmax (1, fftSize);
    float hz = 20.0f;
    const int numBins = fftSize / 2;

    while (hz < nyquist && (int) erbBands.size() < 64)
    {
        const float erb = 24.7f * (4.37f * hz / 1000.0f + 1.0f);
        const float next = juce::jmin (nyquist, hz + erb);
        ErbBand band;
        band.centreHz = 0.5f * (hz + next);
        band.firstBin = juce::jlimit (0, numBins, (int) std::floor (hz / binHz));
        band.lastBin = juce::jlimit (band.firstBin, numBins, (int) std::ceil (next / binHz));
        if (band.lastBin >= band.firstBin)
            erbBands.push_back (band);
        hz = next;
        if (erb < binHz)
            hz += binHz; // never stall when the ERB is narrower than one bin
    }

    binBand.assign ((size_t) numBins + 1, 0);
    int band = 0;
    for (int bin = 0; bin <= numBins && ! erbBands.empty(); ++bin)
    {
        const float f = (float) bin * binHz;
        while (band + 1 < (int) erbBands.size()
               && std::abs (erbBands[(size_t) band + 1].centreHz - f) < std::abs (erbBands[(size_t) band].centreHz - f))
            ++band;
        binBand[(size_t) bin] = band;
    }
}

void NewProjectAudioProcessor::resetDynamicsToUnity() noexcept
{
    for (auto& ch : channels)
    {
        std::fill (ch.boostGain.begin(), ch.boostGain.end(), 1.0f);
        std::fill (ch.grGain.begin(), ch.grGain.end(), 1.0f);
        std::fill (ch.boostEnv.begin(), ch.boostEnv.end(), 0.0f);
        std::fill (ch.grEnv.begin(), ch.grEnv.end(), 0.0f);
        std::fill (ch.boostDelayHops.begin(), ch.boostDelayHops.end(), -1);
        std::fill (ch.grDelayHops.begin(), ch.grDelayHops.end(), -1);
        std::fill (ch.bandBoost.begin(), ch.bandBoost.end(), 1.0f);
        std::fill (ch.bandGr.begin(), ch.bandGr.end(), 1.0f);
        std::fill (ch.bandBoostEnv.begin(), ch.bandBoostEnv.end(), 0.0f);
        std::fill (ch.bandGrEnv.begin(), ch.bandGrEnv.end(), 0.0f);
        std::fill (ch.bandBoostDelay.begin(), ch.bandBoostDelay.end(), -1);
        std::fill (ch.bandGrDelay.begin(), ch.bandGrDelay.end(), -1);
    }

    meterBoostDb.store (0.0f, std::memory_order_relaxed);
    meterGrDb.store (0.0f, std::memory_order_relaxed);
}

//==============================================================================
NewProjectAudioProcessor::NewProjectAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                       .withInput  ("Sidechain", juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#else
     :
#endif
       apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
    configureTransform (kDefaultFftOrder);
    apvts.addParameterListener ("fftsize", this);

    auto meter = [] (const char* id, const char* name, juce::AudioProcessorParameter::Category category)
    {
        return new juce::AudioParameterFloat (juce::ParameterID { id, 7 }, name, juce::NormalisableRange<float> (0.0f, 40.0f), 0.0f,
                                              juce::AudioParameterFloatAttributes().withLabel ("dB").withAutomatable (false).withCategory (category));
    };
    addParameter (grMeter = meter ("grmeter", "Gain Reduction", juce::AudioProcessorParameter::compressorLimiterGainReductionMeter));
    addParameter (boostMeter = meter ("boostmeter", "Expander", juce::AudioProcessorParameter::otherMeter));

    // Read-only: the latency reported to the host, in samples (control surfaces read it here).
    addParameter (latencyParam = new juce::AudioParameterFloat (juce::ParameterID { "latency", 8 }, "Latency",
        juce::NormalisableRange<float> (0.0f, (float) (1 << kMaxFftOrder), 1.0f), (float) fftSize,
        juce::AudioParameterFloatAttributes().withLabel ("samples").withAutomatable (false)
            .withCategory (juce::AudioProcessorParameter::otherMeter)
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); })));
}

void NewProjectAudioProcessor::publishMeters (float grDb, float boostDb) noexcept
{
    auto send = [] (juce::AudioParameterFloat* p, float db)
    {
        db = juce::jlimit (0.0f, 40.0f, db);
        if (p != nullptr && std::abs (p->get() - db) >= 0.1f)
            p->setValueNotifyingHost (p->convertTo0to1 (db));
    };
    send (grMeter, grDb);
    send (boostMeter, boostDb);
}

NewProjectAudioProcessor::~NewProjectAudioProcessor()
{
    apvts.removeParameterListener ("fftsize", this);
    cancelPendingUpdate();
}

//==============================================================================
const juce::String NewProjectAudioProcessor::getName() const { return JucePlugin_Name; }

bool NewProjectAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool NewProjectAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool NewProjectAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double NewProjectAudioProcessor::getTailLengthSeconds() const
{
    const float boostRelMs = apvts.getRawParameterValue ("boostrel")->load();
    const float grRelMs = apvts.getRawParameterValue ("grrel")->load();
    const double releaseSec = (double) juce::jmax (boostRelMs, grRelMs) * 0.001;
    return (double) fftSize / juce::jmax (1.0, currentSampleRate) + releaseSec;
}

int NewProjectAudioProcessor::getNumPrograms()                     { return 1; }
int NewProjectAudioProcessor::getCurrentProgram()                 { return 0; }
void NewProjectAudioProcessor::setCurrentProgram (int)            {}
const juce::String NewProjectAudioProcessor::getProgramName (int) { return {}; }
void NewProjectAudioProcessor::changeProgramName (int, const juce::String&) {}

//==============================================================================
void NewProjectAudioProcessor::configureTransform (int order)
{
    order = juce::jlimit (kMinFftOrder, kMaxFftOrder, order);
    fftOrder = order;
    fftSize  = 1 << fftOrder;
    hopSize  = fftSize / 4;
    fft = std::make_unique<juce::dsp::FFT> (fftOrder);
    specMag.assign ((size_t) (fftSize / 2 + 1), -120.0f);
    specGr.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    specBoost.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    setLatencySamples (fftSize);
    if (latencyParam != nullptr && juce::roundToInt (latencyParam->get()) != fftSize)
        latencyParam->setValueNotifyingHost (latencyParam->convertTo0to1 ((float) fftSize));
    rebuildErbBands();
}

void NewProjectAudioProcessor::resetChannel (ChannelState& ch)
{
    const int numBins = fftSize / 2 + 1;

    ch.inputFifo.assign ((size_t) fftSize, 0.0f);
    ch.ola.assign ((size_t) fftSize, 0.0f);
    ch.outFifo.assign ((size_t) hopSize, 0.0f);
    ch.fftData.assign ((size_t) fftSize * 2, 0.0f);
    ch.scInputFifo.assign ((size_t) fftSize, 0.0f);
    ch.scFftData.assign ((size_t) fftSize * 2, 0.0f);
    ch.boostGain.assign ((size_t) numBins, 1.0f);
    ch.grGain.assign ((size_t) numBins, 1.0f);
    ch.boostEnv.assign ((size_t) numBins, 0.0f);
    ch.grEnv.assign ((size_t) numBins, 0.0f);
    ch.boostDelayHops.assign ((size_t) numBins, -1);
    ch.grDelayHops.assign ((size_t) numBins, -1);
    ch.binMag.assign ((size_t) numBins, 0.0f);
    ch.detectMag.assign ((size_t) numBins, 0.0f);
    ch.scDetectMag.assign ((size_t) numBins, 0.0f);
    ch.regions.prepare (fftSize);
    ch.scRegions.prepare (fftSize);
    const size_t nBands = erbBands.size();
    ch.bandBoost.assign (nBands, 1.0f);
    ch.bandGr.assign (nBands, 1.0f);
    ch.bandBoostEnv.assign (nBands, 0.0f);
    ch.bandGrEnv.assign (nBands, 0.0f);
    ch.bandBoostDelay.assign (nBands, -1);
    ch.bandGrDelay.assign (nBands, -1);
    ch.dryDelay.assign ((size_t) fftSize, 0.0f);
    ch.window.resize ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        ch.window[(size_t) i] = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi
                                                          * (float) i / (float) fftSize));

    ch.writePos = 0;
    ch.outRead = 0;
    ch.outAvailable = 0;
    ch.dryWrite = 0;
}

void NewProjectAudioProcessor::reset()
{
    const juce::ScopedLock sl (getCallbackLock());
    for (auto& ch : channels)
        resetChannel (ch);
    resetDynamicsToUnity();
    std::fill (tessAccum.begin(), tessAccum.end(), 0.0f);
    std::fill (tessBoostAccum.begin(), tessBoostAccum.end(), 0.0f);
    for (auto& m : tessMeter)
        m.store (0.0f, std::memory_order_relaxed);
    for (auto& m : tessBoostMeter)
        m.store (0.0f, std::memory_order_relaxed);
    {
        const std::lock_guard<std::mutex> lock (waveMutex);
        waveIn.fill (0.0f);
        waveOut.fill (0.0f);
        waveGr.fill (0.0f);
        wavePos = 0;
        waveCount = 0;
        waveHold = 0;
        liveGrDb = 0.0f;
    }
}

void NewProjectAudioProcessor::applyFftSizeFromParameter (bool forceRebuild)
{
    const int choice = (int) apvts.getRawParameterValue ("fftsize")->load();
    const int order  = fftSizeChoiceToOrder (choice);

    if (! forceRebuild && order == fftOrder)
        return;

    configureTransform (order);

    for (auto& ch : channels)
        resetChannel (ch);

    inPower = wetPower = 1.0e-8f;
    agGain = 1.0f;
}

void NewProjectAudioProcessor::applyFftSizeFromParameterLocked (bool forceRebuild)
{
    const int choice = (int) apvts.getRawParameterValue ("fftsize")->load();
    const int order  = fftSizeChoiceToOrder (choice);

    if (! forceRebuild && order == fftOrder)
        return;

    const juce::ScopedLock sl (getCallbackLock());
    applyFftSizeFromParameter (forceRebuild);
}

void NewProjectAudioProcessor::parameterChanged (const juce::String& parameterID, float)
{
    if (parameterID == "fftsize")
        triggerAsyncUpdate();
}

void NewProjectAudioProcessor::handleAsyncUpdate()
{
    applyFftSizeFromParameterLocked (false);
}

void NewProjectAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    preparedBlockSize = samplesPerBlock;
    // Longer integration and a smoothed gain keep bass ripple out of Auto Gain.
    agCoeff = 1.0f - std::exp (-1.0f / (0.1f * (float) juce::jmax (1.0, currentSampleRate)));
    agGainCoeff = 1.0f - std::exp (-1.0f / (0.05f * (float) juce::jmax (1.0, currentSampleRate)));
    inPower = wetPower = 1.0e-8f;

    // Always keep stereo channel state available — nested hosts (Plugplugin / Insert)
    // can report 0 inputs briefly while still delivering a stereo in-place buffer.
    const int reported = juce::jmax (getMainBusNumInputChannels(),
                                     getMainBusNumOutputChannels(),
                                     getTotalNumOutputChannels());
    const int numChannels = juce::jmax (2, reported);
    channels.resize ((size_t) numChannels);

    applyFftSizeFromParameter (true);
}

void NewProjectAudioProcessor::numChannelsChanged()
{
    if (currentSampleRate > 0.0)
        prepareToPlay (currentSampleRate, preparedBlockSize);
}

void NewProjectAudioProcessor::processorLayoutsChanged()
{
    if (currentSampleRate > 0.0)
        prepareToPlay (currentSampleRate, preparedBlockSize);
}

void NewProjectAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool NewProjectAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    if (layouts.inputBuses.size() > 1)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        if (! sc.isDisabled()
         && sc != juce::AudioChannelSet::mono()
         && sc != juce::AudioChannelSet::stereo())
            return false;
    }
   #endif

    return true;
  #endif
}
#endif

//==============================================================================
void NewProjectAudioProcessor::processHop (ChannelState& ch,
                                           const HopParams& hp,
                                           float& hopBoostDb,
                                           float& hopGrDb)
{
    if (fft == nullptr)
        return;

    float framePeak = 0.0f;
    for (int i = 0; i < fftSize; ++i)
        framePeak = juce::jmax (framePeak, std::abs (ch.inputFifo[(size_t) i]));

    const bool forceUnity = framePeak < kSilencePeak;

    for (int i = 0; i < fftSize; ++i)
        ch.fftData[(size_t) i] = ch.inputFifo[(size_t) i] * ch.window[(size_t) i];

    std::fill (ch.fftData.begin() + fftSize, ch.fftData.end(), 0.0f);
    fft->performRealOnlyForwardTransform (ch.fftData.data(), true);

    const bool needSc = hp.useBoostSc || hp.useCompSc;
    bool scSilent = true;

    if (needSc)
    {
        float scFramePeak = 0.0f;
        for (int i = 0; i < fftSize; ++i)
        {
            const float s = ch.scInputFifo[(size_t) i];
            scFramePeak = juce::jmax (scFramePeak, std::abs (s));
            ch.scFftData[(size_t) i] = s * ch.window[(size_t) i];
        }

        scSilent = scFramePeak < kSilencePeak;
        std::fill (ch.scFftData.begin() + fftSize, ch.scFftData.end(), 0.0f);
        fft->performRealOnlyForwardTransform (ch.scFftData.data(), true);
    }

    const bool boostForceUnity = hp.useBoostSc ? scSilent : forceUnity;
    const bool compForceUnity  = hp.useCompSc  ? scSilent : forceUnity;

    const int numBins = fftSize / 2;
    const float noiseFloorLin = juce::Decibels::decibelsToGain (kBoostNoiseFloorDb)
                                * kSpectralFullScale;

    const float magScale = kMagRefFftSize / (float) fftSize;
    const float tonalityCoeff = timeMsToCoeff (30.0f, (float) hopSize / (float) juce::jmax (1.0, currentSampleRate));
    ch.regions.analyse (ch.fftData.data(), tonalityCoeff);
    if (needSc)
        ch.scRegions.analyse (ch.scFftData.data(), tonalityCoeff);

    const int* owner = ch.regions.owner.data();
    float frameMagPeak = kEps;
    for (int bin = 0; bin <= numBins; ++bin)
    {
        const size_t k = (size_t) bin;
        ch.binMag[k] = ch.regions.mag[k] * magScale + kEps;
        ch.detectMag[k] = ch.regions.level[k] * magScale + kEps;
        ch.scDetectMag[k] = needSc ? ch.scRegions.level[k] * magScale + kEps : 0.0f;
        frameMagPeak = juce::jmax (frameMagPeak, ch.binMag[k]);
    }

    const float binHz = (float) currentSampleRate / (float) juce::jmax (1, fftSize);
    // A tone sitting on a band edge belongs to the band that starts there.
    auto ownerTess = [&] (int p) { return tessituraIndex ((ch.regions.peakPos[(size_t) p] + 0.05f) * binHz); };

    // Ignore FFT leakage when reporting BOOST — only meter bins near the hop peak
    // (≈ main lobe). Otherwise side-bins below Boost Thresh peg the meter forever.
    const float meterFloorLin = juce::jmax (noiseFloorLin, frameMagPeak * 0.25f); // ~-12 dB re peak

    auto updateStage = [&] (float& gain, int& delay, float target, bool wants,
                            int attackDelay, float speedCoeff, float relCoeff, float idle)
    {
        if (! wants)
        {
            delay = -1;
            gain += relCoeff * (idle - gain);
        }
        else
        {
            if (delay < 0)
                delay = attackDelay;
            if (delay > 0)
                --delay;
            else
                gain += speedCoeff * (target - gain);
        }
        if (std::abs (gain - idle) < 1.0e-4f)
            gain = idle;
    };

    auto processBin = [&] (int magIndex)
    {
        const float mag = ch.detectMag[(size_t) magIndex];
        const float scMag = ch.scDetectMag[(size_t) magIndex];
        const int tess = ownerTess (magIndex);
        const bool allowExp  = hp.tessExpOn[tess];
        const bool allowComp = hp.tessCompOn[tess];

        float& b = ch.boostGain[(size_t) magIndex];
        float& g = ch.grGain[(size_t) magIndex];
        float& bEnv = ch.boostEnv[(size_t) magIndex];
        float& gEnv = ch.grEnv[(size_t) magIndex];
        int& bDelay = ch.boostDelayHops[(size_t) magIndex];
        int& gDelay = ch.grDelayHops[(size_t) magIndex];

        // Band off for a stage snaps that stage to unity immediately (no sticky release).
        if (! allowExp && ! allowComp)
        {
            b = 1.0f;
            g = 1.0f;
            bEnv = 0.0f;
            gEnv = 0.0f;
            bDelay = -1;
            gDelay = -1;
            return;
        }

        // Detector: fast rise, release follows the stage Release. Gain ballistics stay separate.
        const float boostRaw = hp.useBoostSc ? scMag : mag;
        if (boostForceUnity)
            bEnv = 0.0f;
        else
            bEnv = followEnvelope (bEnv, boostRaw, hp.boostDetAtk, hp.boostDetRel);

        if (! allowExp)
        {
            b = 1.0f;
            bDelay = -1;
        }
        else
        {
            float boostTarget = 1.0f;
            if (! boostForceUnity)
                boostTarget = juce::jlimit (1.0f, kGainCeil,
                                            boostTargetGain (bEnv, hp.boostThreshLin, hp.boostRatio, hp.boostKneeDb));
            updateStage (b, bDelay, boostTarget, boostTarget > 1.001f,
                         hp.boostAttackDelayHops, hp.boostSpeedCoeff, hp.boostRelCoeff, 1.0f);
        }

        const float compRaw = hp.useCompSc ? scMag : mag * b;
        if (compForceUnity)
            gEnv = 0.0f;
        else
            gEnv = followEnvelope (gEnv, compRaw, hp.compDetAtk, hp.compDetRel);

        if (! allowComp)
        {
            g = 1.0f;
            gDelay = -1;
        }
        else
        {
            float grTarget = 1.0f;
            if (! compForceUnity)
                grTarget = juce::jlimit (kGainFloor, 1.0f,
                                         grTargetGain (gEnv, hp.compThreshLin, hp.compRatio, hp.compKneeDb));
            updateStage (g, gDelay, grTarget, grTarget < 0.999f,
                         hp.compAttackDelayHops, hp.compSpeedCoeff, hp.compRelCoeff, 1.0f);
        }
    };

    // One detector and one gain per spectral region. The whole region keeps
    // the same state, so a peak that drifts by a bin continues smoothly.
    for (int start = 0; start <= numBins;)
    {
        const int p = owner[start];
        processBin (p);
        int end = start;
        while (end < numBins && owner[end + 1] == p)
            ++end;
        const size_t o = (size_t) p;
        for (int bin = start; bin <= end; ++bin)
        {
            const size_t k = (size_t) bin;
            ch.boostGain[k] = ch.boostGain[o];
            ch.grGain[k] = ch.grGain[o];
            ch.boostEnv[k] = ch.boostEnv[o];
            ch.grEnv[k] = ch.grEnv[o];
            ch.boostDelayHops[k] = ch.boostDelayHops[o];
            ch.grDelayHops[k] = ch.grDelayHops[o];
        }
        start = end + 1;
    }

    if (hp.auditory && ! erbBands.empty()
        && ch.bandBoost.size() == erbBands.size())
    {
        size_t nextPeak = 0;
        for (size_t bandIndex = 0; bandIndex < erbBands.size(); ++bandIndex)
        {
            const auto& band = erbBands[bandIndex];
            // Peak bin in the auditory band, so a sine keeps the same
            // threshold relationship as the bin-by-bin mode.
            float level = kEps;
            float scLevel = kEps;
            for (int bin = band.firstBin; bin <= band.lastBin; ++bin)
            {
                level = juce::jmax (level, ch.detectMag[(size_t) bin]);
                scLevel = juce::jmax (scLevel, ch.scDetectMag[(size_t) bin]);
            }
            for (; nextPeak < ch.regions.peaks.size(); ++nextPeak)
            {
                const size_t p = (size_t) ch.regions.peaks[nextPeak];
                if (binBand[p] > (int) bandIndex)
                    break;
                level = juce::jmax (level, ch.detectMag[p]);
                scLevel = juce::jmax (scLevel, ch.scDetectMag[p]);
            }
            const int tess = tessituraIndex (band.centreHz);
            const bool allowExp = hp.tessExpOn[tess];
            const bool allowComp = hp.tessCompOn[tess];

            float& b = ch.bandBoost[bandIndex];
            float& g = ch.bandGr[bandIndex];
            float& bEnv = ch.bandBoostEnv[bandIndex];
            float& gEnv = ch.bandGrEnv[bandIndex];
            int& bDelay = ch.bandBoostDelay[bandIndex];
            int& gDelay = ch.bandGrDelay[bandIndex];

            if (! allowExp && ! allowComp)
            {
                b = 1.0f;
                g = 1.0f;
                bEnv = 0.0f;
                gEnv = 0.0f;
                bDelay = -1;
                gDelay = -1;
                continue;
            }

            const float boostRaw = hp.useBoostSc ? scLevel : level;
            if (boostForceUnity)
                bEnv = 0.0f;
            else
                bEnv = followEnvelope (bEnv, boostRaw, hp.boostDetAtk, hp.boostDetRel);

            if (! allowExp)
            {
                b = 1.0f;
                bDelay = -1;
            }
            else
            {
                float boostTarget = 1.0f;
                if (! boostForceUnity)
                    boostTarget = juce::jlimit (1.0f, kGainCeil,
                                                boostTargetGain (bEnv, hp.boostThreshLin, hp.boostRatio, hp.boostKneeDb));
                updateStage (b, bDelay, boostTarget, boostTarget > 1.001f,
                             hp.boostAttackDelayHops, hp.boostSpeedCoeff, hp.boostRelCoeff, 1.0f);
            }

            const float compRaw = hp.useCompSc ? scLevel : level * b;
            if (compForceUnity)
                gEnv = 0.0f;
            else
                gEnv = followEnvelope (gEnv, compRaw, hp.compDetAtk, hp.compDetRel);

            if (! allowComp)
            {
                g = 1.0f;
                gDelay = -1;
            }
            else
            {
                float grTarget = 1.0f;
                if (! compForceUnity)
                    grTarget = juce::jlimit (kGainFloor, 1.0f,
                                             grTargetGain (gEnv, hp.compThreshLin, hp.compRatio, hp.compKneeDb));
                updateStage (g, gDelay, grTarget, grTarget < 0.999f,
                             hp.compAttackDelayHops, hp.compSpeedCoeff, hp.compRelCoeff, 1.0f);
            }
        }

        for (int bin = 0; bin <= numBins; ++bin)
        {
            const int p = owner[bin];
            const size_t bandIndex = (size_t) binBand[(size_t) p];
            const int tess = ownerTess (p);
            ch.boostGain[(size_t) bin] = hp.tessExpOn[tess] ? ch.bandBoost[bandIndex] : 1.0f;
            ch.grGain[(size_t) bin] = hp.tessCompOn[tess] ? ch.bandGr[bandIndex] : 1.0f;
        }
    }

    for (int bin = 0; bin <= numBins; ++bin)
    {
        const size_t k = (size_t) bin;
        const float mag = ch.binMag[k];
        const float b = ch.boostGain[k];
        const float g = ch.grGain[k];
        const int tess = ownerTess (owner[bin]);

        if (b > 1.001f && mag >= meterFloorLin)
        {
            const float boostDb = juce::Decibels::gainToDecibels (b, 0.0f);
            hopBoostDb = juce::jmax (hopBoostDb, boostDb);
            tessBoostAccum[(size_t) tess] = juce::jmax (tessBoostAccum[(size_t) tess], boostDb);
        }
        if (g < 0.999f)
        {
            const float grDb = -juce::Decibels::gainToDecibels (g, -80.0f);
            hopGrDb = juce::jmax (hopGrDb, grDb);
            tessAccum[(size_t) tess] = juce::jmax (tessAccum[(size_t) tess], grDb);
        }

        if (captureSpectrum && k < specMag.size())
        {
            specMag[k] = juce::Decibels::gainToDecibels (mag / kSpectralFullScale, -120.0f);
            // Show the reduction on the partial itself, not across its leakage.
            const bool onPartial = mag >= 0.1f * ch.binMag[(size_t) owner[bin]];
            specGr[k] = (g < 0.999f && onPartial) ? -juce::Decibels::gainToDecibels (g, -80.0f) : 0.0f;
            specBoost[k] = (b > 1.001f && mag >= meterFloorLin)
                             ? juce::Decibels::gainToDecibels (b, 0.0f) : 0.0f;
        }

        const float gain = b * g * hp.makeupLin;
        ch.fftData[2 * k] *= gain;
        ch.fftData[2 * k + 1] *= gain;
    }

    fft->performRealOnlyInverseTransform (ch.fftData.data());

    for (int i = 0; i < fftSize; ++i)
        ch.ola[(size_t) i] += ch.fftData[(size_t) i] * ch.window[(size_t) i] * kColaNorm;

    for (int i = 0; i < hopSize; ++i)
        ch.outFifo[(size_t) i] = ch.ola[(size_t) i];

    std::copy (ch.ola.begin() + hopSize, ch.ola.end(), ch.ola.begin());
    std::fill (ch.ola.end() - hopSize, ch.ola.end(), 0.0f);

    std::copy (ch.inputFifo.begin() + hopSize, ch.inputFifo.end(), ch.inputFifo.begin());
    std::copy (ch.scInputFifo.begin() + hopSize, ch.scInputFifo.end(), ch.scInputFifo.begin());

    ch.writePos = fftSize - hopSize;
    ch.outRead = 0;
    ch.outAvailable = hopSize;

    if (captureSpectrum && waveMutex.try_lock())
    {
        pubMag = specMag;
        pubGr = specGr;
        pubBoost = specBoost;
        specSr = currentSampleRate;
        specFft = fftSize;
        waveMutex.unlock();
    }
}

void NewProjectAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    processCounter.fetch_add (1, std::memory_order_relaxed);

    if (channels.empty())
        return;

    const int numSamples = buffer.getNumSamples();
    const int bufCh = buffer.getNumChannels();

    // Prefer main-bus counts. Nested AU hosts sometimes report totalIn == 0 while
    // still passing an in-place stereo buffer — never wipe that audio.
    // Total input count would include the sidechain bus, so only use the main bus.
    int numIn  = getMainBusNumInputChannels();
    int numOut = getMainBusNumOutputChannels();

    if (numOut <= 0)
        numOut = getTotalNumOutputChannels();

    if (numIn <= 0 && bufCh > 0)
        numIn = juce::jmin (bufCh, juce::jmax (1, numOut));
    if (numOut <= 0)
        numOut = juce::jmax (numIn, bufCh);

    for (int i = numIn; i < numOut && i < bufCh; ++i)
        buffer.clear (i, 0, numSamples);

    // Stage params — fully independent (no cross-clamping).
    const float boostThreshDb = apvts.getRawParameterValue ("lowthresh")->load();
    const float boostRatio    = apvts.getRawParameterValue ("upratio")->load();
    const float boostAtkMs    = apvts.getRawParameterValue ("boostatk")->load();
    const float boostRelMs    = apvts.getRawParameterValue ("boostrel")->load();
    const float boostSpeed    = apvts.getRawParameterValue ("boostspeed")->load();

    const float compThreshDb  = apvts.getRawParameterValue ("highthresh")->load();
    const float compRatio     = apvts.getRawParameterValue ("downratio")->load();
    const float compAtkMs     = apvts.getRawParameterValue ("gratk")->load();
    const float compRelMs     = apvts.getRawParameterValue ("grrel")->load();
    const float compSpeed     = apvts.getRawParameterValue ("compspeed")->load();

    const float mix  = apvts.getRawParameterValue ("mix")->load();
    const float mkDb = apvts.getRawParameterValue ("makeup")->load();
    const bool  autoGain = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;

    const float hopSeconds = (float) hopSize / (float) juce::jmax (1.0, currentSampleRate);
    constexpr float kDetectorAttackMs = 3.0f;
    const float boostKneeDb = apvts.getRawParameterValue ("expknee")->load();
    const float compKneeDb  = apvts.getRawParameterValue ("compknee")->load();

    HopParams hp;
    hp.boostThreshLin       = std::pow (10.0f, boostThreshDb * 0.05f) * kSpectralFullScale;
    hp.boostRatio           = boostRatio;
    hp.boostAttackDelayHops = attackMsToDelayHops (boostAtkMs, hopSeconds);
    hp.boostSpeedCoeff      = speedToEngageCoeff (boostSpeed, hopSeconds);
    hp.boostRelCoeff        = timeMsToCoeff (boostRelMs, hopSeconds);
    hp.boostKneeDb          = boostKneeDb;
    hp.boostDetAtk          = timeMsToCoeff (kDetectorAttackMs, hopSeconds);
    hp.boostDetRel          = timeMsToCoeff (boostRelMs, hopSeconds);

    hp.compThreshLin        = juce::Decibels::decibelsToGain (compThreshDb) * kSpectralFullScale;
    hp.compRatio            = compRatio;
    hp.compAttackDelayHops  = attackMsToDelayHops (compAtkMs, hopSeconds);
    hp.compSpeedCoeff       = speedToEngageCoeff (compSpeed, hopSeconds);
    hp.compRelCoeff         = timeMsToCoeff (compRelMs, hopSeconds);
    hp.compKneeDb           = compKneeDb;
    hp.compDetAtk           = timeMsToCoeff (kDetectorAttackMs, hopSeconds);
    hp.compDetRel           = timeMsToCoeff (compRelMs, hopSeconds);

    hp.makeupLin            = juce::Decibels::decibelsToGain (mkDb);
    hp.auditory             = apvts.getRawParameterValue ("bands")->load() > 0.5f;

    const int numCh = juce::jmin (bufCh,
                                  juce::jmax (numIn, 1),
                                  (int) channels.size());

    // Sidechain bus lives after the main input channels in the buffer.
    int scCh = 0;
    juce::AudioBuffer<float> scBuffer;
    if (auto* scBus = getBus (true, 1); scBus != nullptr && scBus->isEnabled())
    {
        const int scOffset = scBus->getChannelIndexInProcessBlockBuffer (0);
        scCh = juce::jmin (scBus->getNumberOfChannels(), bufCh - scOffset);
        if (scCh > 0)
            scBuffer = getBusBuffer (buffer, true, 1);
        else
            scCh = 0;
    }

    const bool hasSidechain = scCh > 0;
    sidechainConnected.store (hasSidechain, std::memory_order_relaxed);

    hp.useBoostSc = hasSidechain && apvts.getRawParameterValue ("boostsc")->load() > 0.5f;
    hp.useCompSc  = hasSidechain && apvts.getRawParameterValue ("compsc")->load()  > 0.5f;
    for (int i = 0; i < kTessituras; ++i)
    {
        hp.tessExpOn[i]  = apvts.getRawParameterValue ("tessExp"  + juce::String (i))->load() > 0.5f;
        hp.tessCompOn[i] = apvts.getRawParameterValue ("tessComp" + juce::String (i))->load() > 0.5f;
    }
    std::fill (tessAccum.begin(), tessAccum.end(), 0.0f);
    std::fill (tessBoostAccum.begin(), tessBoostAccum.end(), 0.0f);

    float inputPeak = 0.0f;
    for (int channel = 0; channel < numCh; ++channel)
        inputPeak = juce::jmax (inputPeak, buffer.getMagnitude (channel, 0, numSamples));

    meterInputDb.store (juce::Decibels::gainToDecibels (inputPeak, -120.0f),
                        std::memory_order_relaxed);

    float scPeak = 0.0f;
    for (int channel = 0; channel < scCh; ++channel)
        scPeak = juce::jmax (scPeak, scBuffer.getMagnitude (channel, 0, numSamples));

    meterScDb.store (juce::Decibels::gainToDecibels (scPeak, -120.0f),
                     std::memory_order_relaxed);

    const bool silentBlock = inputPeak < kSilencePeak;

    float blockBoostDb = 0.0f;
    float blockGrDb = 0.0f;
    bool didHop = false;
    const int waveStride = juce::jmax (1, (int) (currentSampleRate / 120.0));

    constexpr int kMaxCh = 8;
    float dryS[kMaxCh] {}, wetS[kMaxCh] {}, dryInS[kMaxCh] {};
    const int linkedCh = juce::jmin (numCh, kMaxCh);

    for (int i = 0; i < numSamples; ++i)
    {
        for (int channel = 0; channel < linkedCh; ++channel)
        {
            auto& ch = channels[(size_t) channel];
            auto* data = buffer.getWritePointer (channel);
            const float* scData = hasSidechain
                                    ? scBuffer.getReadPointer (juce::jmin (channel, scCh - 1))
                                    : nullptr;

            const float dryIn = data[i];
            dryInS[channel] = dryIn;

            //------------------------------------------------------------------
            // STAGE 3 — MIX (latency-aligned dry vs wet from Stages 1+2)
            //------------------------------------------------------------------
            const float delayedDry = ch.dryDelay[(size_t) ch.dryWrite];
            ch.dryDelay[(size_t) ch.dryWrite] = dryIn;
            ch.dryWrite = (ch.dryWrite + 1) % fftSize;

            ch.inputFifo[(size_t) ch.writePos] = dryIn;
            ch.scInputFifo[(size_t) ch.writePos] = scData != nullptr ? scData[i] : 0.0f;
            ++ch.writePos;

            float wet = 0.0f;
            if (ch.outAvailable > 0)
            {
                wet = ch.outFifo[(size_t) ch.outRead];
                ++ch.outRead;
                --ch.outAvailable;
            }

            dryS[channel] = delayedDry;
            wetS[channel] = wet;

            if (ch.writePos == fftSize)
            {
                float hopBoost = 0.0f, hopGr = 0.0f;
                captureSpectrum = (channel == 0);
                processHop (ch, hp, hopBoost, hopGr);
                blockBoostDb = juce::jmax (blockBoostDb, hopBoost);
                blockGrDb = juce::jmax (blockGrDb, hopGr);
                liveGrDb = hopGr;
                didHop = true;
            }
        }

        if (autoGain)
        {
            float ip = 0.0f, wp = 0.0f;
            for (int ch = 0; ch < linkedCh; ++ch)
            {
                ip += dryS[ch] * dryS[ch];
                wp += wetS[ch] * wetS[ch];
            }
            const float inv = 1.0f / (float) juce::jmax (1, linkedCh);
            inPower += agCoeff * (ip * inv - inPower);
            wetPower += agCoeff * (wp * inv - wetPower);
            float g = 1.0f;
            if (inPower > 1.0e-8f || wetPower > 1.0e-8f)
                g = std::sqrt (inPower / juce::jmax (wetPower, 1.0e-12f));
            g = juce::jlimit (0.03f, 30.0f, g);
            agGain += agGainCoeff * (g - agGain);
            for (int ch = 0; ch < linkedCh; ++ch)
                wetS[ch] *= agGain;
        }
        else
        {
            inPower = wetPower = 1.0e-8f;
            agGain = 1.0f;
        }

        for (int channel = 0; channel < linkedCh; ++channel)
        {
            const float out = (1.0f - mix) * dryS[channel] + mix * wetS[channel];
            buffer.getWritePointer (channel)[i] = out;

            if (channel == 0)
            {
                if (++waveHold >= waveStride)
                {
                    waveHold = 0;
                    if (waveMutex.try_lock())
                    {
                        waveIn[(size_t) wavePos] = dryInS[0];
                        waveOut[(size_t) wavePos] = out;
                        waveGr[(size_t) wavePos] = liveGrDb;
                        wavePos = (wavePos + 1) % kWavePoints;
                        waveCount = juce::jmin (kWavePoints, waveCount + 1);
                        waveMutex.unlock();
                    }
                }
            }
        }
    }

    if (silentBlock)
    {
        meterBoostDb.store (0.0f, std::memory_order_relaxed);
        meterGrDb.store (0.0f, std::memory_order_relaxed);
        liveGrDb = 0.0f;
        for (auto& m : tessMeter)
            m.store (0.0f, std::memory_order_relaxed);
        for (auto& m : tessBoostMeter)
            m.store (0.0f, std::memory_order_relaxed);

        bool nearUnity = true;
        for (auto& ch : channels)
        {
            for (auto b : ch.boostGain)
                if (std::abs (b - 1.0f) > 1.0e-3f) { nearUnity = false; break; }
            if (! nearUnity) break;
            for (auto g : ch.grGain)
                if (std::abs (g - 1.0f) > 1.0e-3f) { nearUnity = false; break; }
            if (! nearUnity) break;
        }

        if (nearUnity)
            resetDynamicsToUnity();
    }
    else if (didHop)
    {
        if (blockBoostDb < 0.05f) blockBoostDb = 0.0f;
        if (blockGrDb < 0.05f) blockGrDb = 0.0f;

        meterBoostDb.store (blockBoostDb, std::memory_order_relaxed);
        meterGrDb.store (blockGrDb, std::memory_order_relaxed);
        for (int i = 0; i < kTessituras; ++i)
        {
            tessMeter[(size_t) i].store (tessAccum[(size_t) i], std::memory_order_relaxed);
            tessBoostMeter[(size_t) i].store (tessBoostAccum[(size_t) i], std::memory_order_relaxed);
        }
    }

    publishMeters (meterGrDb.load (std::memory_order_relaxed), meterBoostDb.load (std::memory_order_relaxed));
}

void NewProjectAudioProcessor::copySpectrum (std::vector<float>& magnitudeDb,
                                            std::vector<float>& reductionDb,
                                            double& sampleRate,
                                            int& fftSizeOut) const
{
    std::vector<float> unused;
    copySpectrum (magnitudeDb, reductionDb, unused, sampleRate, fftSizeOut);
}

void NewProjectAudioProcessor::copySpectrum (std::vector<float>& magnitudeDb,
                                            std::vector<float>& reductionDb,
                                            std::vector<float>& expansionDb,
                                            double& sampleRate,
                                            int& fftSizeOut) const
{
    const std::lock_guard<std::mutex> lock (waveMutex);
    magnitudeDb = pubMag;
    reductionDb = pubGr;
    expansionDb = pubBoost;
    sampleRate = specSr;
    fftSizeOut = specFft;
}

void NewProjectAudioProcessor::copyWaveform (std::vector<float>& input,
                                            std::vector<float>& output,
                                            std::vector<float>& compressionDb) const
{
    const std::lock_guard<std::mutex> lock (waveMutex);
    const int n = waveCount;
    input.assign ((size_t) n, 0.0f);
    output.assign ((size_t) n, 0.0f);
    compressionDb.assign ((size_t) n, 0.0f);
    const int start = (wavePos - n + kWavePoints) % kWavePoints;
    for (int i = 0; i < n; ++i)
    {
        const int k = (start + i) % kWavePoints;
        input[(size_t) i] = waveIn[(size_t) k];
        output[(size_t) i] = waveOut[(size_t) k];
        compressionDb[(size_t) i] = waveGr[(size_t) k];
    }
}

//==============================================================================
bool NewProjectAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* NewProjectAudioProcessor::createEditor()
{
    return new NewProjectAudioProcessorEditor (*this);
}

//==============================================================================
void NewProjectAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void NewProjectAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            applyFftSizeFromParameterLocked (false);
        }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NewProjectAudioProcessor();
}
