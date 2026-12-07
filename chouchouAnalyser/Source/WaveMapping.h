#pragma once

#include "Common.h"

namespace chouan
{
// Pure mapping between timeline samples and pixels for the waveform view (testable without a GUI).
struct WaveViewport
{
    static constexpr int64_t kMinSpan = 16;
    static constexpr int64_t kMaxSpan = (int64_t) 600 * 192000;

    int64_t t0 = 0, t1 = 48000;
    double f0 = 0.0, f1 = 0.0;          // sub-sample part of the edges (animated zoom): left = t0 + f0, right = t1 + f1
    float width = 1000.0f;

    void setWidth (float w) { width = std::max (1.0f, w); }
    void set (int64_t a, int64_t b) { t0 = a; t1 = std::max (a + kMinSpan, b); f0 = f1 = 0.0; }
    // exact (fractional) edges: keeps the picture steady while the zoom is animated
    void setPrecise (double a, double b)
    {
        b = std::max (b, a + (double) kMinSpan);
        t0 = (int64_t) std::floor (a); f0 = a - (double) t0;
        t1 = (int64_t) std::floor (b); f1 = b - (double) t1;
    }
    int64_t span() const { return t1 - t0; }
    double left() const { return (double) t0 + f0; }
    double spanD() const { return ((double) t1 + f1) - ((double) t0 + f0); }

    float timeToX (int64_t t) const { return (float) (((double) t - left()) / spanD() * width); }
    float timeToXd (double t) const { return (float) ((t - left()) / spanD() * width); }
    int64_t xToTime (float x) const { return (int64_t) std::llround (left() + (double) x / width * spanD()); }
    bool contains (int64_t t) const { return t >= t0 && t <= t1; }

    // factor < 1 zooms in. The time under anchorX stays fixed.
    void zoom (double factor, float anchorX)
    {
        f0 = f1 = 0.0;
        const int64_t anchor = xToTime (anchorX);
        const double frac = (double) anchorX / width;
        double newSpan = (double) span() * factor;
        newSpan = juce::jlimit ((double) kMinSpan, (double) kMaxSpan, newSpan);
        t0 = anchor - (int64_t) std::llround (newSpan * frac);
        t1 = t0 + (int64_t) std::llround (newSpan);
    }

    void scroll (double fractionOfSpan)
    {
        f0 = f1 = 0.0;
        const int64_t d = (int64_t) std::llround ((double) span() * fractionOfSpan);
        t0 += d; t1 += d;
    }

    void follow (int64_t playhead)
    {
        const int64_t s = span();
        f0 = f1 = 0.0;
        t1 = playhead; t0 = playhead - s;
    }

    void fit (int64_t a, int64_t b) { set (a, std::max (b, a + kMinSpan)); }

    void rescale (double oldFs, double newFs)
    {
        const double k = newFs / oldFs;
        t0 = (int64_t) std::llround ((double) t0 * k);
        t1 = (int64_t) std::llround ((double) t1 * k);
    }

    static void orderSegment (int64_t& a, int64_t& b) { if (b < a) std::swap (a, b); }
};
} // namespace chouan
