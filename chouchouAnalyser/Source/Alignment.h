#pragma once

#include "Common.h"
#include <complex>

namespace chouan
{
class DelayLine
{
public:
    void prepare (int maxDelay)
    {
        size = 1;
        while (size < maxDelay + 2) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        pos = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    float process (float x, int delay)
    {
        buf[(size_t) pos] = x;
        const float y = delay <= 0 ? x : buf[(size_t) ((pos - delay) & (size - 1))];
        pos = (pos + 1) & (size - 1);
        return y;
    }
private:
    std::vector<float> buf;
    int size = 1, pos = 0;
};

struct LagEstimate { int lag = 0; float confidence = 0.0f; };

// Lag L (samples) such that b[t] ~ a[t - L]; positive when B is later than A.
inline LagEstimate estimateLag (const float* a, const float* b, int n, int maxLag)
{
    LagEstimate out;
    if (n < 64) return out;
    int size = 1;
    while (size < 2 * n) size <<= 1;
    maxLag = std::min (maxLag, n - 1);
    juce::dsp::FFT fft ((int) std::lround (std::log2 ((double) size)));
    std::vector<std::complex<float>> A ((size_t) size), B ((size_t) size), R ((size_t) size);
    double ea = 0.0, eb = 0.0;
    for (int i = 0; i < n; ++i)
    {
        A[(size_t) i] = a[i];
        B[(size_t) i] = b[i];
        ea += (double) a[i] * a[i];
        eb += (double) b[i] * b[i];
    }
    if (ea < 1.0e-12 || eb < 1.0e-12) return out;
    std::vector<std::complex<float>> FA ((size_t) size), FB ((size_t) size);
    fft.perform (A.data(), FA.data(), false);
    fft.perform (B.data(), FB.data(), false);
    for (int k = 0; k < size; ++k) R[(size_t) k] = FB[(size_t) k] * std::conj (FA[(size_t) k]);
    std::vector<std::complex<float>> r ((size_t) size);
    fft.perform (R.data(), r.data(), true);   // JUCE's inverse already scales by 1/size
    float best = 0.0f, bestSigned = 0.0f; int bestLag = 0;
    for (int L = -maxLag; L <= maxLag; ++L)
    {
        const float v = r[(size_t) ((L + size) % size)].real();
        if (std::abs (v) > best) { best = std::abs (v); bestSigned = v; bestLag = L; }
    }
    out.lag = bestLag;
    out.confidence = (float) juce::jlimit (-1.0, 1.0, (double) bestSigned / std::sqrt (ea * eb));
    return out;
}
} // namespace chouan
