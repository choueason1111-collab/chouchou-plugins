#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// Periodic Hann, peak 1, not DC-normalised. With hop N/4 the squared windows
// sum to 1.5, so overlap-add uses the COLA factor 2/3.
// JUCE's WindowingFunction defaults to a symmetric Hann scaled so the window
// sums to N; applying that window twice raises a steady tone by about 12 dB
// and the overlap-add is no longer constant.
struct PeriodicHann
{
    explicit PeriodicHann (int n) { resize (n); }

    void resize (int n)
    {
        window.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * 3.14159265358979323846f * (float) i / (float) n);
    }

    void multiplyWithWindowingTable (float* samples, size_t n) const noexcept
    {
        const size_t count = std::min (n, window.size());
        for (size_t i = 0; i < count; ++i)
            samples[i] *= window[i];
    }

    std::vector<float> window;
};
