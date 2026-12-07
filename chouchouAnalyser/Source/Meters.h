#pragma once

#include "Common.h"

namespace chouan
{
// 4x oversampled true peak (48-tap windowed-sinc polyphase, in the spirit of BS.1770 Annex 2).
class TruePeak
{
public:
    TruePeak() { buildTaps(); reset(); }
    void reset() { hist.fill (0.0f); pos = 0; }

    // Returns the largest absolute value among the 4 interpolated phases for this input sample.
    float process (float x)
    {
        pos = (pos + kPer - 1) % kPer;
        hist[(size_t) pos] = x;
        hist[(size_t) (pos + kPer)] = x;
        float m = std::abs (x);
        for (int p = 1; p < 4; ++p)
        {
            float y = 0.0f;
            const float* h = &hist[(size_t) pos];
            for (int j = 0; j < kPer; ++j)
                y += taps[(size_t) p][(size_t) j] * h[j];
            m = std::max (m, std::abs (y));
        }
        // phase 0 of the filter is delayed, so also evaluate it for completeness
        float y0 = 0.0f;
        const float* h = &hist[(size_t) pos];
        for (int j = 0; j < kPer; ++j) y0 += taps[0][(size_t) j] * h[j];
        return std::max (m, std::abs (y0));
    }

private:
    static constexpr int kPer = 12;
    void buildTaps()
    {
        const int total = 4 * kPer;
        std::vector<double> proto ((size_t) total);
        const double centre = (total - 1) * 0.5;
        for (int n = 0; n < total; ++n)
        {
            const double x = ((double) n - centre) / 4.0;
            const double s = std::abs (x) < 1.0e-12 ? 1.0 : std::sin (juce::MathConstants<double>::pi * x) / (juce::MathConstants<double>::pi * x);
            const double w = 0.42 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * n / (total - 1))
                           + 0.08 * std::cos (4.0 * juce::MathConstants<double>::pi * n / (total - 1));
            proto[(size_t) n] = s * w;
        }
        for (int p = 0; p < 4; ++p)
        {
            double sum = 0.0;
            for (int j = 0; j < kPer; ++j) sum += proto[(size_t) (4 * j + p)];
            for (int j = 0; j < kPer; ++j) taps[(size_t) p][(size_t) j] = (float) (proto[(size_t) (4 * j + p)] / sum);
        }
    }

    std::array<std::array<float, kPer>, 4> taps {};
    std::array<float, 2 * kPer> hist {};
    int pos = 0;
};

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0.0; }
};

inline void makeKWeighting (double fs, Biquad& shelf, Biquad& hp)
{
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
        shelf.b1 = 2.0 * (K * K - Vh) / a0;
        shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0;
        shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (juce::MathConstants<double>::pi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0;
        hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

// EBU R128 / BS.1770: momentary (400 ms), short-term (3 s), integrated (gated), LRA.
class LoudnessMeter
{
public:
    struct Result { float momentary = -200.0f, shortTerm = -200.0f, integrated = -200.0f, lra = 0.0f; };

    void prepare (double fs)
    {
        sampleRate = fs;
        subLen = std::max (1, (int) std::lround (fs / 10.0));
        for (int c = 0; c < 2; ++c) makeKWeighting (fs, shelf[c], hp[c]);
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { shelf[c].reset(); hp[c].reset(); }
        subSum = 0.0; subCnt = 0; ringCount = 0; ringPos = 0;
        ring.fill (0.0);
        gate.clear(); st.clear();
    }

    void process (const float* l, const float* r, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const double yl = hp[0].process (shelf[0].process (l[i]));
            const double yr = hp[1].process (shelf[1].process (r[i]));
            subSum += yl * yl + yr * yr;
            if (++subCnt >= subLen)
            {
                ring[(size_t) ringPos] = subSum / subCnt;
                ringPos = (ringPos + 1) % kRing;
                ++ringCount;
                subSum = 0.0; subCnt = 0;
                if (ringCount >= 4) gate.push_back ((float) meanLast (4));
                if (ringCount >= 30) st.push_back ((float) meanLast (30));
            }
        }
    }

    static float toLufs (double e) { return e <= 1.0e-12 ? -200.0f : (float) (-0.691 + 10.0 * std::log10 (e)); }

    Result result() const
    {
        Result r;
        if (ringCount > 0)
        {
            r.momentary = toLufs (meanLast (std::min<int64_t> (4, ringCount)));
            r.shortTerm = toLufs (meanLast (std::min<int64_t> (30, ringCount)));
        }
        r.integrated = gatedLoudness (gate, 10.0);
        r.lra = lra();
        return r;
    }

private:
    static constexpr int kRing = 32;

    double meanLast (int64_t k) const
    {
        double s = 0.0;
        for (int64_t i = 0; i < k; ++i) s += ring[(size_t) (((ringPos - 1 - i) % kRing + kRing) % kRing)];
        return s / (double) k;
    }

    static float gatedLoudness (const std::vector<float>& blocks, double relDb)
    {
        double sum = 0.0; int64_t cnt = 0;
        for (float e : blocks) if (toLufs (e) > -70.0f) { sum += e; ++cnt; }
        if (cnt == 0) return -200.0f;
        const float rel = toLufs (sum / (double) cnt) - (float) relDb;
        double s2 = 0.0; int64_t c2 = 0;
        for (float e : blocks) { const float l = toLufs (e); if (l > -70.0f && l > rel) { s2 += e; ++c2; } }
        return c2 == 0 ? -200.0f : toLufs (s2 / (double) c2);
    }

    float lra() const
    {
        std::vector<float> v;
        double sum = 0.0;
        for (float e : st) if (toLufs (e) > -70.0f) { v.push_back (e); sum += e; }
        if (v.size() < 2) return 0.0f;
        const float rel = toLufs (sum / (double) v.size()) - 20.0f;
        std::vector<float> l;
        for (float e : v) { const float x = toLufs (e); if (x > rel) l.push_back (x); }
        if (l.size() < 2) return 0.0f;
        std::sort (l.begin(), l.end());
        const auto pct = [&] (double p) { return l[(size_t) juce::jlimit (0, (int) l.size() - 1, (int) std::lround (p * (double) (l.size() - 1)))]; };
        return pct (0.95) - pct (0.10);
    }

    double sampleRate = 48000.0;
    int subLen = 4800, subCnt = 0;
    double subSum = 0.0;
    Biquad shelf[2], hp[2];
    std::array<double, kRing> ring {};
    int ringPos = 0;
    int64_t ringCount = 0;
    std::vector<float> gate, st;
};

// Running Pearson correlation with exponential memory.
class Correlator
{
public:
    void prepare (double fs, double seconds = 1.0) { alpha = std::exp (-1.0 / (std::max (1.0, seconds * fs))); reset(); }
    void reset() { sxy = sxx = syy = 0.0; }
    void process (const float* x, const float* y, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            sxy = alpha * sxy + (1.0 - alpha) * x[i] * y[i];
            sxx = alpha * sxx + (1.0 - alpha) * x[i] * x[i];
            syy = alpha * syy + (1.0 - alpha) * y[i] * y[i];
        }
    }
    float value() const { const double d = std::sqrt (sxx * syy); return d < 1.0e-20 ? 0.0f : (float) (sxy / d); }
private:
    double alpha = 0.99998, sxy = 0, sxx = 0, syy = 0;
};

// Per-channel running statistics.
class ChannelStats
{
public:
    void prepare (double fs, double rmsWindowSeconds = 0.3)
    {
        winLen = std::max (1, (int) std::lround (rmsWindowSeconds * fs));
        sq.assign ((size_t) winLen, 0.0f);
        reset();
    }
    void setWindow (double fs, double seconds)
    {
        const int w = std::max (1, (int) std::lround (seconds * fs));
        if (w == winLen) return;
        winLen = w; sq.assign ((size_t) winLen, 0.0f); wpos = 0; wsum = 0.0; wfill = 0;
    }
    void reset()
    {
        peak = 0.0f; tpeak = 0.0f; sum = 0.0; sumsq = 0.0; n = 0;
        std::fill (sq.begin(), sq.end(), 0.0f); wpos = 0; wsum = 0.0; wfill = 0; tp.reset();
    }
    void process (const float* x, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const float v = x[i];
            peak = std::max (peak, std::abs (v));
            tpeak = std::max (tpeak, tp.process (v));
            sum += v; sumsq += (double) v * v; ++n;
            const float s2 = v * v;
            wsum += s2 - sq[(size_t) wpos];
            sq[(size_t) wpos] = s2;
            wpos = (wpos + 1) % winLen;
            wfill = std::min (wfill + 1, winLen);
        }
        if (wsum < 0.0) wsum = 0.0;
    }
    float samplePeak() const { return peak; }
    float truePeak() const { return tpeak; }
    float dc() const { return n > 0 ? (float) (sum / (double) n) : 0.0f; }
    float rmsAll() const { return n > 0 ? (float) std::sqrt (sumsq / (double) n) : 0.0f; }
    float rmsWindow() const { return wfill > 0 ? (float) std::sqrt (std::max (0.0, wsum) / (double) wfill) : 0.0f; }
private:
    float peak = 0.0f, tpeak = 0.0f;
    double sum = 0.0, sumsq = 0.0;
    int64_t n = 0;
    std::vector<float> sq;
    int winLen = 1, wpos = 0, wfill = 0;
    double wsum = 0.0;
    TruePeak tp;
};

inline float crestDb (float peak, float rms) { return rms > 1.0e-9f ? ampToDb (peak) - ampToDb (rms) : 0.0f; }
} // namespace chouan
