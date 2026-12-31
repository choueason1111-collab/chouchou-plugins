/*
  ==============================================================================

    ChouChou EQ Gate — spectral gate

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <array>
#include <complex>
#include <limits>

namespace
{
    constexpr float kGainFloor = 1.0e-4f;
    constexpr float kColaNorm  = 2.0f / 3.0f; // Hann + hop N/4
   #ifdef CHOUCHOU_EQGATE_LEGACY
    constexpr float kEps       = 1.0e-8f;
    constexpr float kGainCeil  = 32.0f;
    // Same spectral full-scale as chouchouCompressor — maps dBFS threshold
    // onto JUCE real-only FFT bin magnitudes (≈ N/4 for a 0 dBFS sine).
    constexpr float kSpectralFullScale = 512.0f;
   #endif

   #ifndef CHOUCHOU_EQGATE_LEGACY
    // Normalised Hann window transform magnitude at an offset of d bins.
    float hannResponse (float d) noexcept
    {
        d = std::abs (d);
        if (d < 1.0e-4f)
            return 1.0f;
        if (std::abs (d - 1.0f) < 1.0e-4f)
            return 0.5f;
        const float x = juce::MathConstants<float>::pi * d;
        return std::abs (std::sin (x) / (x * (1.0f - d * d)));
    }

    // Scalloping-corrected amplitude and offset of a Hann main lobe.
    float hannPeakAmplitude (float left, float centre, float right, float& offset) noexcept
    {
        offset = 0.0f;
        if (centre <= 0.0f)
            return 0.0f;
        const float inv = 1.0f / centre;
        const float hi = juce::jmax (left, right) * inv;
        const float lo = juce::jmin (left, right) * inv;
        const float d = juce::jlimit (0.0f, 0.5f, (2.0f * hi - 1.0f) / (hi + 1.0f));
        if (d <= 0.0f)
            return centre;
        // Hann ratios: W(1 + d) / W(d) = (1 - d) / (2 + d).
        const float expectedLo = (1.0f - d) / (2.0f + d);
        const float mismatch = std::abs (lo - expectedLo) / expectedLo;
        const float trust = juce::jlimit (0.0f, 1.0f, 2.0f - 2.0f * mismatch);
        if (trust <= 0.0f)
            return centre;
        // Polynomial fit of 1 / W(d) for d in [0, 0.5].
        const float d2 = d * d;
        const float correction = 1.0f + d2 * (0.64305f + d2 * 0.27559f);
        offset = (right > left ? d : -d) * trust;
        return centre * (1.0f + trust * (correction - 1.0f));
    }

    // Complex Hann window transform, normalised to 1 at d = 0.
    std::complex<float> hannTransform (float d, int n) noexcept
    {
        const float pi = juce::MathConstants<float>::pi;
        const float invN = 1.0f / (float) n;
        const float s = std::sin (pi * d);
        const float ph = -pi * d * (float) (n - 1) * invN;
        const std::complex<float> rot (std::cos (ph), std::sin (ph));
        auto rect = [&] (float u, float su)
        {
            return std::abs (u) < 1.0e-5f ? 1.0f : su * invN / std::sin (pi * u * invN);
        };
        // Shifting by one bin flips the sign of sin(pi u) and rotates by -pi/N.
        const std::complex<float> tilt (std::cos (pi * invN), std::sin (pi * invN));
        const auto left = rect (d - 1.0f, -s) * std::conj (tilt);
        const auto right = rect (d + 1.0f, -s) * tilt;
        return rot * (rect (d, s) + 0.5f * (left + right));
    }

    // Least-squares sinusoid amplitude near DC or Nyquist, where the mirror
    // image overlaps the main lobe and makes the plain estimate ripple.
    bool fitEdgeSinusoid (const float* data, int n, int p, float& amplitude, float& position) noexcept
    {
        using C = std::complex<float>;
        const int last = n / 2;
        const bool high = p > last / 2;
        const int lo = juce::jmax (0, p - 2), hi = juce::jmin (last, p + 2);
        const int count = hi - lo + 1;
        const float scale = 4.0f / (float) n;

        std::array<C, 5> y {};
        float energy = 0.0f;
        for (int i = 0; i < count; ++i)
        {
            y[(size_t) i] = C (data[2 * (lo + i)] * scale, data[2 * (lo + i) + 1] * scale);
            energy += std::norm (y[(size_t) i]);
        }
        if (energy <= 0.0f)
            return false;

        struct Fit { float amp = 0.0f, err = 0.0f; std::array<float, 10> r {}; };
        auto solve = [&] (float f)
        {
            std::array<C, 5> a {}, b {};
            float m00 = 0, m01 = 0, m11 = 0, v0 = 0, v1 = 0;
            for (int i = 0; i < count; ++i)
            {
                const float k = (float) (lo + i);
                const C wp = hannTransform (k - f, n);
                const C wn = hannTransform (high ? k + f - (float) n : k + f, n);
                const C ai = wp + wn;
                const C diff = wp - wn;
                const C bi (-diff.imag(), diff.real());
                const C yi = y[(size_t) i];
                a[(size_t) i] = ai;
                b[(size_t) i] = bi;
                m00 += std::norm (ai);
                m11 += std::norm (bi);
                m01 += ai.real() * bi.real() + ai.imag() * bi.imag();
                v0 += ai.real() * yi.real() + ai.imag() * yi.imag();
                v1 += bi.real() * yi.real() + bi.imag() * yi.imag();
            }
            Fit out;
            const float det = m00 * m11 - m01 * m01;
            if (det <= 1.0e-8f)
            {
                out.err = 1.0e30f;
                return out;
            }
            const float c0 = (v0 * m11 - v1 * m01) / det;
            const float c1 = (v1 * m00 - v0 * m01) / det;
            out.amp = std::sqrt (c0 * c0 + c1 * c1);
            for (int i = 0; i < count; ++i)
            {
                const C e = c0 * a[(size_t) i] + c1 * b[(size_t) i] - y[(size_t) i];
                out.r[(size_t) (2 * i)] = e.real();
                out.r[(size_t) (2 * i + 1)] = e.imag();
                out.err += std::norm (e);
            }
            return out;
        };

        float f = position;
        Fit cur = solve (f);
        // Noise never fits a single sinusoid; give up early.
        if (cur.err > 0.5f * energy)
            return false;
        for (int it = 0; it < 4; ++it)
        {
            const Fit nxt = solve (f + 0.01f);
            float jj = 0.0f, jr = 0.0f;
            for (int i = 0; i < 2 * count; ++i)
            {
                const float j = (nxt.r[(size_t) i] - cur.r[(size_t) i]) * 100.0f;
                jj += j * j;
                jr += j * cur.r[(size_t) i];
            }
            if (jj <= 0.0f)
                break;
            const float step = juce::jlimit (-0.3f, 0.3f, -jr / jj);
            f = juce::jlimit (juce::jmax (0.25f, (float) p - 1.0f), juce::jmin ((float) last - 0.25f, (float) p + 1.0f), f + step);
            cur = solve (f);
            if (std::abs (step) < 1.0e-3f)
                break;
        }

        if (cur.err > 0.01f * energy)
            return false;
        amplitude = cur.amp / scale;
        position = f;
        return true;
    }

    // Expected share of a peak at distance d, using the side-lobe envelope.
    float hannShare (float d) noexcept
    {
        d = std::abs (d);
        if (d <= 1.5f)
            return hannResponse (d);
        return 1.0f / (juce::MathConstants<float>::pi * d * (d * d - 1.0f));
    }
   #endif
}

//==============================================================================
int NewProjectAudioProcessor::fftSizeChoiceToOrder (int choiceIndex) noexcept
{
    // UI: 0=512, 1=1024, 2=2048, 3=4096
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

    // version 5: ParameterID "amt" (was "amount") so hosts drop cached 0–32 range
    // amt 0 = no effect (x^0 = 1); high = extreme sculpting (up to 100)
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "amt", 5 }, "Amount",
        juce::NormalisableRange<float> { 0.0f, 100.0f, 0.01f, 0.25f }, 0.8f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "threshold", 5 }, "Threshold",
        juce::NormalisableRange<float> { -120.0f, 12.0f, 0.1f }, -40.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dBFS")));

    // 0 ms = instant (coeff = 1). Skew keeps fine control near zero.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "attack", 5 }, "Attack",
        juce::NormalisableRange<float> { 0.0f, 500.0f, 0.01f, 0.35f }, 5.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "release", 5 }, "Release",
        juce::NormalisableRange<float> { 0.0f, 2000.0f, 0.01f, 0.3f }, 80.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mix", 5 }, "Mix",
        juce::NormalisableRange<float> { 0.0f, 1.0f, 0.01f }, 1.0f));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "makeup", 5 }, "Makeup",
        juce::NormalisableRange<float> { -24.0f, 24.0f, 0.1f }, 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "autoGain", 6 }, "Auto Gain", false));

    // Smaller FFT = faster hop = shorter usable attack/release
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "fftsize", 5 }, "FFT Size",
        juce::StringArray { "512", "1024", "2048", "4096" },
        2)); // default 2048

    return { params.begin(), params.end() };
}

float NewProjectAudioProcessor::timeMsToCoeff (float timeMs, float hopSeconds) noexcept
{
    // 0 ms → instant follow (coeff = 1)
    if (timeMs <= 0.0f)
        return 1.0f;

    const float t = timeMs * 0.001f;
    return 1.0f - std::exp (-hopSeconds / t);
}

float NewProjectAudioProcessor::getHopMilliseconds() const noexcept
{
    return (float) (1000.0 * (double) hopSize / juce::jmax (1.0, currentSampleRate));
}

//==============================================================================
NewProjectAudioProcessor::NewProjectAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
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
}

NewProjectAudioProcessor::~NewProjectAudioProcessor() = default;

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
    return (double) fftSize / juce::jmax (1.0, currentSampleRate);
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
    setLatencySamples (fftSize);

   #ifndef CHOUCHOU_EQGATE_LEGACY
    // Upper bound of the Hann leakage a peak can leave d bins away.
    leakage.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    for (size_t i = 0; i < leakage.size(); ++i)
    {
        const float d = juce::jmax (0.0f, (float) i - 0.5f);
        leakage[i] = d < 1.5f ? 1.0f
                              : juce::jmin (1.0f, 2.0f / (juce::MathConstants<float>::pi * d * (d * d - 1.0f)));
    }
   #endif
}

void NewProjectAudioProcessor::resetChannel (ChannelState& ch)
{
    ch.inputFifo.assign ((size_t) fftSize, 0.0f);
    ch.ola.assign ((size_t) fftSize, 0.0f);
    ch.outFifo.assign ((size_t) hopSize, 0.0f);
    ch.fftData.assign ((size_t) fftSize * 2, 0.0f);
    ch.smoothedMag.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    ch.dryDelay.assign ((size_t) fftSize, 0.0f);
   #ifndef CHOUCHOU_EQGATE_LEGACY
    ch.mag.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    ch.level.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    ch.owner.assign ((size_t) (fftSize / 2 + 1), 0);
    ch.peaks.clear();
    ch.peaks.reserve ((size_t) (fftSize / 2 + 1));
    ch.peakAmp.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    ch.peakPos.assign ((size_t) (fftSize / 2 + 1), 0.0f);
    ch.tonality.assign ((size_t) (fftSize / 2 + 1), 1.0f);
   #endif
    ch.window.resize ((size_t) fftSize);

    for (int i = 0; i < fftSize; ++i)
        ch.window[(size_t) i] = 0.5f * (1.0f - std::cos (juce::MathConstants<float>::twoPi
                                                          * (float) i / (float) fftSize));

    ch.writePos = 0;
    ch.outRead = 0;
    ch.outAvailable = 0;
    ch.dryWrite = 0;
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
   #ifndef CHOUCHOU_EQGATE_LEGACY
    agGain = 1.0f;
   #endif
}

void NewProjectAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    preparedBlockSize = samplesPerBlock;
    agCoeff = 1.0f - std::exp (-1.0f / (0.03f * (float) juce::jmax (1.0, currentSampleRate)));
   #ifndef CHOUCHOU_EQGATE_LEGACY
    // Longer integration and a smoothed gain keep bass ripple out of Auto Gain.
    agCoeff = 1.0f - std::exp (-1.0f / (0.1f * (float) juce::jmax (1.0, currentSampleRate)));
    agGainCoeff = 1.0f - std::exp (-1.0f / (0.05f * (float) juce::jmax (1.0, currentSampleRate)));
   #endif
    inPower = wetPower = 1.0e-8f;

    const int numChannels = juce::jmax (1, juce::jmax (getTotalNumInputChannels(),
                                                       getTotalNumOutputChannels()));
    channels.resize ((size_t) numChannels);

    applyFftSizeFromParameter (true);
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
   #endif

    return true;
  #endif
}
#endif

#ifndef CHOUCHOU_EQGATE_LEGACY
// Each spectral peak and the bins around it share one detector level, so a
// tone's main lobe and side lobes receive a single gain.
void NewProjectAudioProcessor::gateSpectrum (ChannelState& ch,
                                             float amount,
                                             float thresholdLin,
                                             float mix,
                                             float makeupLin,
                                             float attackCoeff,
                                             float releaseCoeff)
{
    const int last = fftSize / 2;
    float* data = ch.fftData.data();
    float* mag = ch.mag.data();
    float* level = ch.level.data();
    float* env = ch.smoothedMag.data();
    int* owner = ch.owner.data();

    for (int k = 0; k <= last; ++k)
        mag[k] = std::sqrt (data[2 * k] * data[2 * k] + data[2 * k + 1] * data[2 * k + 1]);

    // A pure DC or Nyquist component has no mirror image: its bin reads twice
    // as high and its neighbour is half of that.
    const bool dcPeak = mag[0] > 0.0f && mag[0] >= 1.9f * mag[1];
    const bool nyquistPeak = mag[last] > 0.0f && mag[last] >= 1.9f * mag[last - 1];
    mag[0] *= 0.5f;
    mag[last] *= 0.5f;

    auto& peaks = ch.peaks;
    peaks.clear();
    if (dcPeak || mag[0] > mag[1])
        peaks.push_back (0);
    for (int k = dcPeak ? 2 : 1; k < (nyquistPeak ? last - 1 : last); ++k)
        if (mag[k] > mag[k - 1] && mag[k] >= mag[k + 1])
            peaks.push_back (k);
    if (nyquistPeak || mag[last] > mag[last - 1])
        peaks.push_back (last);

    float* peakAmp = ch.peakAmp.data();
    float* peakPos = ch.peakPos.data();
    float frameMax = 0.0f;
    for (int p : peaks)
    {
        float offset = 0.0f;
        peakAmp[p] = (p == 0 || p == last) ? mag[p] : hannPeakAmplitude (mag[p - 1], mag[p], mag[p + 1], offset);
        peakPos[p] = (float) p + offset;
        owner[p] = p;
        frameMax = juce::jmax (frameMax, mag[p]);
    }

    // Drop peaks that are only window leakage of a stronger neighbour.
    const float noiseFloor = frameMax * 1.0e-6f;
    const float* leak = leakage.data();
    for (int dir = 0; dir < 2; ++dir)
    {
        std::array<int, 4> active {};
        int numActive = 0;
        const int total = (int) peaks.size();
        for (int i = 0; i < total; ++i)
        {
            const int p = peaks[(size_t) (dir == 0 ? i : total - 1 - i)];
            if (owner[p] != p)
                continue;
            if (mag[p] < noiseFloor)
            {
                owner[p] = -1;
                continue;
            }
            float strongest = 0.0f;
            int weakestSlot = 0;
            float weakest = std::numeric_limits<float>::max();
            for (int j = 0; j < numActive; ++j)
            {
                const int q = active[(size_t) j];
                const float l = peakAmp[q] * leak[std::abs (p - q)];
                strongest = juce::jmax (strongest, l);
                if (l < weakest)
                {
                    weakest = l;
                    weakestSlot = j;
                }
            }
            if (mag[p] <= strongest)
            {
                owner[p] = -1;
                continue;
            }
            if (numActive < (int) active.size())
                active[(size_t) numActive++] = p;
            else
                active[(size_t) weakestSlot] = p;
        }
    }

    int kept = 0;
    for (int p : peaks)
        if (owner[p] == p)
            peaks[(size_t) kept++] = p;
    peaks.resize ((size_t) kept);

    for (int p : peaks)
    {
        if (p > 12 && p < last - 12)
            continue;
        if (p == 0 || p == last)
            continue;
        // Only a prominent lobe can be a single sinusoid worth fitting.
        const int outer = p <= 12 ? p + 3 : p - 3;
        if (mag[outer] < 0.1f * mag[p])
            fitEdgeSinusoid (data, fftSize, p, peakAmp[p], peakPos[p]);
    }

    // Remove the leakage of close tonal neighbours before estimating amplitude.
    using C = std::complex<float>;
    auto bin = [data] (int k) { return C (data[2 * k], data[2 * k + 1]); };
    auto isTonal = [&] (int k)
    {
        if (k < 4 || k > last - 4)
            return false;
        const float side = juce::jmin (juce::jmin (mag[k - 2], mag[k - 3]), juce::jmin (mag[k + 2], mag[k + 3]));
        return side * 8.0f < mag[k];
    };
    for (int i = 0; i < kept; ++i)
    {
        const int p = peaks[(size_t) i];
        level[p] = peakAmp[p];
        if (p <= 12 || p >= last - 12 || ! isTonal (p))
            continue;
        const int ql = i > 0 ? peaks[(size_t) i - 1] : -100;
        const int qr = i + 1 < kept ? peaks[(size_t) i + 1] : last + 100;
        const bool hasL = p - ql <= 16 && isTonal (ql);
        const bool hasR = qr - p <= 16 && isTonal (qr);
        if (! hasL && ! hasR)
            continue;
        std::array<C, 3> y { bin (p - 1), bin (p), bin (p + 1) };
        for (int q : { hasL ? ql : -1, hasR ? qr : -1 })
        {
            if (q < 0)
                continue;
            const C cq = bin (q) / hannTransform ((float) q - peakPos[q], fftSize);
            for (int o = 0; o < 3; ++o)
                y[(size_t) o] -= cq * hannTransform ((float) (p - 1 + o) - peakPos[q], fftSize);
        }
        const float l = std::abs (y[0]), c = std::abs (y[1]), r = std::abs (y[2]);
        if (c >= l && c >= r && c > 0.5f * mag[p] && c < 2.0f * mag[p])
        {
            float offset = 0.0f;
            level[p] = hannPeakAmplitude (l, c, r, offset);
        }
    }
    for (int p : peaks)
        peakAmp[p] = level[p];

    const float tonalityCoeff = timeMsToCoeff (30.0f, (float) hopSize / (float) juce::jmax (1.0, currentSampleRate));

    if (kept == 0)
    {
        for (int k = 0; k <= last; ++k)
        {
            owner[k] = k;
            level[k] = mag[k];
        }
    }
    else
    {
        int start = 0;
        for (int i = 0; i < kept; ++i)
        {
            const int p = peaks[(size_t) i];
            int end = last;
            if (i + 1 < kept)
            {
                // Split where the neighbouring peak's expected share takes over.
                const int q = peaks[(size_t) i + 1];
                int lo = p, hi = q;
                while (hi - lo > 1)
                {
                    const int mid = (lo + hi) / 2;
                    if (peakAmp[p] * hannShare ((float) mid - peakPos[p]) >= peakAmp[q] * hannShare (peakPos[q] - (float) mid))
                        lo = mid;
                    else
                        hi = mid;
                }
                end = lo;
            }

            // Tonal peaks use their amplitude. Noise-like peaks use a
            // power-weighted region level, close to the original attenuation.
            float regionLevel = peakAmp[p];
            if (p >= 4 && p <= last - 4)
            {
                const float leftMin = juce::jmin (mag[p - 1], mag[p - 2], mag[p - 3]);
                const float rightMin = juce::jmin (mag[p + 1], mag[p + 2], mag[p + 3]);
                const float leftMax = juce::jmax (mag[p - 2], mag[p - 3], mag[p - 4]);
                const float rightMax = juce::jmax (mag[p + 2], mag[p + 3], mag[p + 4]);
                float floorLevel = juce::jmax (leftMin, rightMin);
                if (leftMax > 1.5f * mag[p] && rightMax < mag[p])
                    floorLevel = rightMin;
                else if (rightMax > 1.5f * mag[p] && leftMax < mag[p])
                    floorLevel = leftMin;
                const float prominence = mag[p] / juce::jmax (floorLevel, 1.0e-20f);
                const float raw = juce::jlimit (0.0f, 1.0f, (prominence - 4.0f) / 6.0f);
                float& state = ch.tonality[(size_t) p];
                state += tonalityCoeff * (raw - state);
                ch.tonality[(size_t) p - 1] = ch.tonality[(size_t) p + 1] = state;
                const float tonality = state;
                if (tonality < 1.0f)
                {
                    float num = 0.0f, den = 0.0f;
                    for (int k = start; k <= end; ++k)
                    {
                        const float pw = mag[k] * mag[k];
                        num += pw * mag[k];
                        den += pw;
                    }
                    const float weighted = den > 0.0f ? num / den : mag[p];
                    regionLevel = weighted + tonality * (peakAmp[p] - weighted);
                }
            }

            for (int k = start; k <= end; ++k)
            {
                owner[k] = p;
                level[k] = regionLevel;
            }
            start = end + 1;
        }
    }

    for (int k = 0; k <= last; ++k)
    {
        const float coeff = level[k] > env[k] ? attackCoeff : releaseCoeff;
        env[k] += coeff * (level[k] - env[k]);
    }

    const float invThreshold = 1.0f / thresholdLin;
    int current = -1;
    float gain = 1.0f;
    for (int k = 0; k <= last; ++k)
    {
        if (owner[k] != current)
        {
            current = owner[k];
            const float relative = env[current] * invThreshold;
            float g = 1.0f;
            if (relative < 1.0f && amount > 0.0f)
                g = relative <= 0.0f ? kGainFloor
                                     : juce::jmax (kGainFloor, std::pow (relative, amount));
            gain = ((1.0f - mix) + mix * g) * makeupLin;
        }
        data[2 * k] *= gain;
        data[2 * k + 1] *= gain;
    }
}
#endif

void NewProjectAudioProcessor::processHop (ChannelState& ch,
                                           float amount,
                                           float thresholdLin,
                                           float mix,
                                           float makeupLin,
                                           float attackCoeff,
                                           float releaseCoeff)
{
    if (fft == nullptr)
        return;

    for (int i = 0; i < fftSize; ++i)
        ch.fftData[(size_t) i] = ch.inputFifo[(size_t) i] * ch.window[(size_t) i];

    std::fill (ch.fftData.begin() + fftSize, ch.fftData.end(), 0.0f);
    fft->performRealOnlyForwardTransform (ch.fftData.data(), true);

   #ifndef CHOUCHOU_EQGATE_LEGACY
    gateSpectrum (ch, amount, thresholdLin, mix, makeupLin, attackCoeff, releaseCoeff);
   #else
    const int numBins = fftSize / 2;

    auto gateBin = [&] (int magIndex, float& re, float& im)
    {
        const float mag = std::sqrt (re * re + im * im);
        float& env = ch.smoothedMag[(size_t) magIndex];
        const float coeff = mag > env ? attackCoeff : releaseCoeff;
        env += coeff * (mag - env);

        const float relative = env / (thresholdLin + kEps);
        // Gate only: never boost above unity — only cut weak bins
        float gain = juce::jmin (std::pow (juce::jmax (relative, kEps), amount), 1.0f);
        gain = juce::jlimit (kGainFloor, kGainCeil, gain);
        gain = (1.0f - mix) + mix * gain;
        gain *= makeupLin;

        re *= gain;
        im *= gain;
    };

    {
        float re = ch.fftData[0], im = 0.0f;
        gateBin (0, re, im);
        ch.fftData[0] = re;
    }
    {
        float re = ch.fftData[1], im = 0.0f;
        gateBin (numBins, re, im);
        ch.fftData[1] = re;
    }

    for (int bin = 1; bin < numBins; ++bin)
    {
        const int reIndex = 2 * bin;
        float re = ch.fftData[(size_t) reIndex];
        float im = ch.fftData[(size_t) (reIndex + 1)];
        gateBin (bin, re, im);
        ch.fftData[(size_t) reIndex]       = re;
        ch.fftData[(size_t) (reIndex + 1)] = im;
    }
   #endif

    fft->performRealOnlyInverseTransform (ch.fftData.data());

    for (int i = 0; i < fftSize; ++i)
        ch.ola[(size_t) i] += ch.fftData[(size_t) i] * ch.window[(size_t) i] * kColaNorm;

    for (int i = 0; i < hopSize; ++i)
        ch.outFifo[(size_t) i] = ch.ola[(size_t) i];

    std::copy (ch.ola.begin() + hopSize, ch.ola.end(), ch.ola.begin());
    std::fill (ch.ola.end() - hopSize, ch.ola.end(), 0.0f);

    std::copy (ch.inputFifo.begin() + hopSize, ch.inputFifo.end(), ch.inputFifo.begin());

    ch.writePos = fftSize - hopSize;
    ch.outRead = 0;
    ch.outAvailable = hopSize;
}

void NewProjectAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto totalNumInputChannels  = getTotalNumInputChannels();
    const auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    if (channels.empty())
        return;

    // Hot-swap FFT size if the user changed it (safe rebuild between blocks)
    applyFftSizeFromParameter (false);

    const float amount       = apvts.getRawParameterValue ("amt")->load();
    const float thresholdDb  = apvts.getRawParameterValue ("threshold")->load();
    const float attackMs     = apvts.getRawParameterValue ("attack")->load();
    const float releaseMs    = apvts.getRawParameterValue ("release")->load();
    const float mix          = apvts.getRawParameterValue ("mix")->load();
    const float makeupDb     = apvts.getRawParameterValue ("makeup")->load();
    const bool  autoGain     = apvts.getRawParameterValue ("autoGain")->load() > 0.5f;
   #ifdef CHOUCHOU_EQGATE_LEGACY
    const float thresholdLin = juce::Decibels::decibelsToGain (thresholdDb) * kSpectralFullScale;
   #else
    // A 0 dBFS sine peaks at fftSize / 4 through the Hann window.
    const float thresholdLin = std::pow (10.0f, thresholdDb * 0.05f) * (0.25f * (float) fftSize);
   #endif
    const float makeupLin    = juce::Decibels::decibelsToGain (makeupDb);

    const float hopSeconds   = (float) hopSize / (float) juce::jmax (1.0, currentSampleRate);
    const float attackCoeff  = timeMsToCoeff (attackMs, hopSeconds);
    const float releaseCoeff = timeMsToCoeff (releaseMs, hopSeconds);

    const int numSamples = buffer.getNumSamples();
    const int numCh = juce::jmin (totalNumInputChannels, (int) channels.size());

    constexpr int kMaxCh = 8;
    float dryS[kMaxCh] {}, wetS[kMaxCh] {};
    const int linkedCh = juce::jmin (numCh, kMaxCh);

    for (int i = 0; i < numSamples; ++i)
    {
        for (int channel = 0; channel < linkedCh; ++channel)
        {
            auto& ch = channels[(size_t) channel];
            auto* data = buffer.getWritePointer (channel);
            const float dryIn = data[i];

            const float delayedDry = ch.dryDelay[(size_t) ch.dryWrite];
            ch.dryDelay[(size_t) ch.dryWrite] = dryIn;
            ch.dryWrite = (ch.dryWrite + 1) % fftSize;

            ch.inputFifo[(size_t) ch.writePos] = dryIn;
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
                processHop (ch, amount, thresholdLin, mix, makeupLin,
                            attackCoeff, releaseCoeff);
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
           #ifndef CHOUCHOU_EQGATE_LEGACY
            agGain += agGainCoeff * (g - agGain);
            g = agGain;
           #endif
            for (int ch = 0; ch < linkedCh; ++ch)
                wetS[ch] *= g;
        }
        else
        {
            inPower = wetPower = 1.0e-8f;
           #ifndef CHOUCHOU_EQGATE_LEGACY
            agGain = 1.0f;
           #endif
        }

        for (int channel = 0; channel < linkedCh; ++channel)
            buffer.getWritePointer (channel)[i] = wetS[channel];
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
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NewProjectAudioProcessor();
}
