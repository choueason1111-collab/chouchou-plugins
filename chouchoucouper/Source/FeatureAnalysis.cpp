#include "FeatureAnalysis.h"
#include <algorithm>
#include <cmath>

namespace choucp
{
float sampleAt (const SampleDocument& doc, int ch, int i, int boundary)
{
    const int n = doc.getNumSamples();
    if (n <= 0) return 0.0f;
    const int c = juce::jlimit (0, juce::jmax (0, doc.getNumChannels() - 1), ch);
    if (i < 0 || i >= n)
    {
        if (boundary == 2) return 0.0f;
        if (boundary == 1) { i %= n; if (i < 0) i += n; }
        else i = juce::jlimit (0, n - 1, i);
    }
    return doc.getSample (c, i);
}

static int win0 (int n, int window) { return juce::jmax (0, n - window / 2); }

float featureRms (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (1, window);
    double acc = 0;
    for (int k = 0; k < window; ++k)
    {
        const float s = sampleAt (doc, ch, win0 (n, window) + k, 0);
        acc += (double) s * s;
    }
    return (float) std::sqrt (acc / window);
}

float featurePeak (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (1, window);
    float pk = 0;
    for (int k = 0; k < window; ++k)
        pk = juce::jmax (pk, std::abs (sampleAt (doc, ch, win0 (n, window) + k, 0)));
    return pk;
}

float featureCrest (const SampleDocument& doc, int ch, int n, int window)
{
    const float r = featureRms (doc, ch, n, window);
    return r > 1.0e-12f ? featurePeak (doc, ch, n, window) / r : 0.0f;
}

float featureZcr (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (2, window);
    int zc = 0;
    float prev = sampleAt (doc, ch, win0 (n, window), 0);
    for (int k = 1; k < window; ++k)
    {
        const float s = sampleAt (doc, ch, win0 (n, window) + k, 0);
        if ((prev >= 0.0f) != (s >= 0.0f)) ++zc;
        prev = s;
    }
    return (float) zc / (float) window;
}

float featureSlope (const SampleDocument& doc, int ch, int n)
{
    return sampleAt (doc, ch, n, 0) - sampleAt (doc, ch, n - 1, 0);
}

float featureEntropy (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (1, window);
    int bins[16] {};
    for (int k = 0; k < window; ++k)
    {
        const float s = juce::jlimit (-1.0f, 0.999f, sampleAt (doc, ch, win0 (n, window) + k, 0));
        bins[juce::jlimit (0, 15, (int) ((s + 1.0f) * 8.0f))]++;
    }
    double h = 0;
    for (int b : bins)
        if (b > 0)
        {
            const double p = (double) b / window;
            h -= p * std::log2 (p);
        }
    return (float) h;
}

float featureCorrLR (const SampleDocument& doc, int n, int window)
{
    if (doc.getNumChannels() < 2) return 1.0f;
    window = juce::jmax (1, window);
    double num = 0, dl = 0, dr = 0;
    for (int k = 0; k < window; ++k)
    {
        const double L = sampleAt (doc, 0, win0 (n, window) + k, 0);
        const double R = sampleAt (doc, 1, win0 (n, window) + k, 0);
        num += L * R; dl += L * L; dr += R * R;
    }
    const double den = std::sqrt (dl * dr);
    return den > 1.0e-12 ? (float) (num / den) : 0.0f;
}

float featureDynRange (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (1, window);
    float mn = 1.0e9f, mx = -1.0e9f;
    for (int k = 0; k < window; ++k)
    {
        const float s = sampleAt (doc, ch, win0 (n, window) + k, 0);
        mn = juce::jmin (mn, s); mx = juce::jmax (mx, s);
    }
    return mx - mn;
}

float featureAttack (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (2, window);
    const float a = featureRms (doc, ch, n - window, window);
    const float b = featureRms (doc, ch, n, window);
    return b - a;
}

float featureDecay (const SampleDocument& doc, int ch, int n, int window)
{
    return -featureAttack (doc, ch, n, window);
}

float featurePeriodicity (const SampleDocument& doc, int ch, int n, int window)
{
    window = juce::jmax (8, window);
    double best = 0;
    for (int lag = 2; lag < window / 2; ++lag)
    {
        double num = 0, d1 = 0, d2 = 0;
        for (int k = 0; k < window - lag; ++k)
        {
            const double a0 = sampleAt (doc, ch, win0 (n, window) + k, 0);
            const double b0 = sampleAt (doc, ch, win0 (n, window) + k + lag, 0);
            num += a0 * b0; d1 += a0 * a0; d2 += b0 * b0;
        }
        best = std::max (best, num / juce::jmax (1.0e-12, std::sqrt (d1 * d2)));
    }
    return (float) best;
}

void spectrumAt (const SampleDocument& doc, int ch, int n, int fftSize, std::vector<float>& mag)
{
    int order = 1;
    while ((1 << order) < fftSize) ++order;
    fftSize = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> data ((size_t) fftSize * 2, 0.0f);
    for (int i = 0; i < fftSize; ++i)
    {
        const float w = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) juce::jmax (1, fftSize - 1));
        data[(size_t) i] = sampleAt (doc, ch, n - fftSize / 2 + i, 0) * w;
    }
    fft.performFrequencyOnlyForwardTransform (data.data());
    mag.assign (data.begin(), data.begin() + fftSize / 2);
}

float featureCentroid (const SampleDocument& doc, int ch, int n, int window)
{
    std::vector<float> mag;
    spectrumAt (doc, ch, n, juce::jmax (32, window), mag);
    double num = 0, den = 0;
    for (int i = 0; i < (int) mag.size(); ++i) { num += i * mag[(size_t) i]; den += mag[(size_t) i]; }
    return den > 1.0e-12 ? (float) (num / den) : 0.0f;
}

float featureFlux (const SampleDocument& doc, int ch, int n, int window)
{
    std::vector<float> a, b;
    spectrumAt (doc, ch, n - juce::jmax (1, window / 2), juce::jmax (32, window), a);
    spectrumAt (doc, ch, n, juce::jmax (32, window), b);
    double flux = 0;
    const int m = juce::jmin ((int) a.size(), (int) b.size());
    for (int i = 0; i < m; ++i) { const float d = b[(size_t) i] - a[(size_t) i]; if (d > 0) flux += d; }
    return (float) flux;
}

float featureBandEnergy (const SampleDocument& doc, int ch, int n, int window, double loHz, double hiHz)
{
    std::vector<float> mag;
    const int fftSize = juce::jmax (32, window);
    spectrumAt (doc, ch, n, fftSize, mag);
    const double sr = doc.getSampleRate();
    const int nfft = (int) mag.size() * 2;
    double e = 0;
    for (int i = 0; i < (int) mag.size(); ++i)
    {
        const double hz = (double) i * sr / (double) nfft;
        if (hz >= loHz && hz <= hiHz) e += (double) mag[(size_t) i] * mag[(size_t) i];
    }
    return (float) std::sqrt (e);
}

SelectionStats analyseSelection (const SampleDocument& doc, int channel)
{
    SelectionStats st;
    st.histogram.assign (32, 0);
    if (! doc.isLoaded()) return st;
    const int ch = juce::jlimit (0, juce::jmax (0, doc.getNumChannels() - 1), channel);
    auto idx = doc.selectedIndices();
    if (idx.empty())
        for (int i = 0; i < doc.getNumSamples(); ++i) idx.push_back (i);
    if (idx.empty()) return st;
    st.count = (int) idx.size();
    st.duration = (double) st.count / juce::jmax (1.0, doc.getSampleRate());
    double sum = 0, sum2 = 0;
    st.minV = 1.0e9f; st.maxV = -1.0e9f; st.peak = 0;
    float prev = doc.getSample (ch, idx.front());
    for (int i : idx)
    {
        const float v = doc.getSample (ch, i);
        st.minV = juce::jmin (st.minV, v);
        st.maxV = juce::jmax (st.maxV, v);
        st.peak = juce::jmax (st.peak, std::abs (v));
        sum += v; sum2 += (double) v * v;
        const int bin = juce::jlimit (0, 31, (int) ((juce::jlimit (-1.0f, 0.999f, v) + 1.0f) * 16.0f));
        st.histogram[(size_t) bin]++;
        if ((prev >= 0.0f) != (v >= 0.0f)) ++st.zeroCross;
        prev = v;
    }
    st.mean = (float) (sum / st.count);
    st.rms = (float) std::sqrt (sum2 / st.count);
    st.variance = (float) (sum2 / st.count - (double) st.mean * st.mean);
    st.stddev = std::sqrt (juce::jmax (0.0f, st.variance));
    return st;
}
}
