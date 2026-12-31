#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace chouan
{
// Display-only high-frequency view of a waveform. The stored samples are never written:
// the caller copies them, filters the copy, and draws that copy.
struct WaveDetail
{
    static constexpr int kNumCutoffs = 4;
    static constexpr double kCutoffsHz[kNumCutoffs] = { 1000.0, 2000.0, 4000.0, 8000.0 };
    static constexpr int kMaxSamples = 1000000;     // longer views stay on the ordinary waveform

    static double cutoffHz (int index)
    {
        const int i = std::max (0, std::min (kNumCutoffs - 1, index));
        return kCutoffsHz[i];
    }

    // Samples kept on each side of the visible window so the filter has settled before the first drawn sample.
    static int marginSamples (double fs, double fc)
    {
        if (! (fs > 0.0) || ! (fc > 0.0)) return 64;
        const double want = std::ceil (12.0 * fs / fc);
        const double cap = std::max (64.0, 0.25 * fs);
        return (int) std::max (64.0, std::min (cap, want));
    }

    // 4th-order Butterworth high-pass, run forward then backward. The two passes cancel the phase,
    // so a peak stays at the sample where it was measured. Each contiguous valid run is filtered on its own.
    static void highpassZeroPhase (std::vector<float>& x, const std::vector<uint8_t>& valid, double fs, double fc)
    {
        const int n = (int) x.size();
        if (n <= 0 || (int) valid.size() < n || ! (fs > 0.0) || ! (fc > 0.0) || fc >= 0.45 * fs) return;

        double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        coeffs (fc, fs, b0, b1, b2, a1, a2);

        int i = 0;
        while (i < n)
        {
            while (i < n && valid[(size_t) i] == 0) ++i;
            const int a = i;
            while (i < n && valid[(size_t) i] != 0) ++i;
            const int b = i;
            if (b - a < 2) continue;

            std::vector<double> run ((size_t) (b - a));
            for (int k = a; k < b; ++k) run[(size_t) (k - a)] = (double) x[(size_t) k];
            runBiquad (run, b0, b1, b2, a1, a2, false);
            runBiquad (run, b0, b1, b2, a1, a2, false);
            runBiquad (run, b0, b1, b2, a1, a2, true);
            runBiquad (run, b0, b1, b2, a1, a2, true);
            for (int k = a; k < b; ++k) x[(size_t) k] = (float) run[(size_t) (k - a)];
        }
    }

private:
    static void coeffs (double fc, double fs, double& b0, double& b1, double& b2, double& a1, double& a2)
    {
        const double w0 = 2.0 * 3.14159265358979323846 * fc / fs;
        const double c = std::cos (w0), s = std::sin (w0);
        const double q = 1.0 / std::sqrt (2.0);          // Butterworth
        const double alpha = s / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (0.5 * (1.0 + c)) / a0;
        b1 = (-(1.0 + c)) / a0;
        b2 = b0;
        a1 = (-2.0 * c) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    static void runBiquad (std::vector<double>& x, double b0, double b1, double b2, double a1, double a2, bool reverse)
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        const int n = (int) x.size();
        for (int k = 0; k < n; ++k)
        {
            const int i = reverse ? n - 1 - k : k;
            const double in = x[(size_t) i];
            const double y = b0 * in + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = in;
            y2 = y1; y1 = y;
            x[(size_t) i] = y;
        }
    }
};
}
