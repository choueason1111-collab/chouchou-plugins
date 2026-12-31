#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <vector>

// Splits a Hann-windowed spectrum into regions that each belong to one
// spectral peak. Every bin of a region shares the peak's corrected level, so
// a partial and its window leakage receive a single gain.
namespace chouchou_spectral
{
    // Normalised Hann window transform magnitude at an offset of d bins.
    inline float hannResponse (float d) noexcept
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
    inline float hannPeakAmplitude (float left, float centre, float right, float& offset) noexcept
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
    inline std::complex<float> hannTransform (float d, int n) noexcept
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
    inline bool fitEdgeSinusoid (const float* data, int n, int p, float& amplitude, float& position) noexcept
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
    inline float hannShare (float d) noexcept
    {
        d = std::abs (d);
        if (d <= 1.5f)
            return hannResponse (d);
        return 1.0f / (juce::MathConstants<float>::pi * d * (d * d - 1.0f));
    }

    class Regions
    {
    public:
        void prepare (int n)
        {
            fftSize = n;
            const size_t bins = (size_t) (n / 2 + 1);
            mag.assign (bins, 0.0f);
            level.assign (bins, 0.0f);
            peakAmp.assign (bins, 0.0f);
            peakPos.assign (bins, 0.0f);
            tonality.assign (bins, 1.0f);
            owner.assign (bins, 0);
            peaks.clear();
            peaks.reserve (bins);
            leakage.assign (bins, 0.0f);
            for (size_t i = 0; i < bins; ++i)
            {
                const float d = juce::jmax (0.0f, (float) i - 0.5f);
                leakage[i] = d < 1.5f ? 1.0f
                                      : juce::jmin (1.0f, 2.0f / (juce::MathConstants<float>::pi * d * (d * d - 1.0f)));
            }
        }

        void analyse (const float* data, float tonalityCoeff)
        {
            const int last = fftSize / 2;
            float* magPtr = mag.data();
            float* levelPtr = level.data();
            float* peakAmpPtr = peakAmp.data();
            float* peakPosPtr = peakPos.data();
            int* ownerPtr = owner.data();
    for (int k = 0; k <= last; ++k)
        magPtr[k] = std::sqrt (data[2 * k] * data[2 * k] + data[2 * k + 1] * data[2 * k + 1]);

    // A pure DC or Nyquist component has no mirror image: its bin reads twice
    // as high and its neighbour is half of that.
    const bool dcPeak = magPtr[0] > 0.0f && magPtr[0] >= 1.9f * magPtr[1];
    const bool nyquistPeak = magPtr[last] > 0.0f && magPtr[last] >= 1.9f * magPtr[last - 1];
    magPtr[0] *= 0.5f;
    magPtr[last] *= 0.5f;

    
    peaks.clear();
    if (dcPeak || magPtr[0] > magPtr[1])
        peaks.push_back (0);
    for (int k = dcPeak ? 2 : 1; k < (nyquistPeak ? last - 1 : last); ++k)
        if (magPtr[k] > magPtr[k - 1] && magPtr[k] >= magPtr[k + 1])
            peaks.push_back (k);
    if (nyquistPeak || magPtr[last] > magPtr[last - 1])
        peaks.push_back (last);

    
    
    float frameMax = 0.0f;
    for (int p : peaks)
    {
        float offset = 0.0f;
        peakAmpPtr[p] = (p == 0 || p == last) ? magPtr[p] : hannPeakAmplitude (magPtr[p - 1], magPtr[p], magPtr[p + 1], offset);
        peakPosPtr[p] = (float) p + offset;
        ownerPtr[p] = p;
        frameMax = juce::jmax (frameMax, magPtr[p]);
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
            if (ownerPtr[p] != p)
                continue;
            if (magPtr[p] < noiseFloor)
            {
                ownerPtr[p] = -1;
                continue;
            }
            float strongest = 0.0f;
            int weakestSlot = 0;
            float weakest = std::numeric_limits<float>::max();
            for (int j = 0; j < numActive; ++j)
            {
                const int q = active[(size_t) j];
                const float l = peakAmpPtr[q] * leak[std::abs (p - q)];
                strongest = juce::jmax (strongest, l);
                if (l < weakest)
                {
                    weakest = l;
                    weakestSlot = j;
                }
            }
            if (magPtr[p] <= strongest)
            {
                ownerPtr[p] = -1;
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
        if (ownerPtr[p] == p)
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
        if (magPtr[outer] < 0.1f * magPtr[p])
            fitEdgeSinusoid (data, fftSize, p, peakAmpPtr[p], peakPosPtr[p]);
    }

    // Remove the leakage of close tonal neighbours before estimating amplitude.
    using C = std::complex<float>;
    auto bin = [data] (int k) { return C (data[2 * k], data[2 * k + 1]); };
    auto isTonal = [&] (int k)
    {
        if (k < 4 || k > last - 4)
            return false;
        const float side = juce::jmin (juce::jmin (magPtr[k - 2], magPtr[k - 3]), juce::jmin (magPtr[k + 2], magPtr[k + 3]));
        return side * 8.0f < magPtr[k];
    };
    for (int i = 0; i < kept; ++i)
    {
        const int p = peaks[(size_t) i];
        levelPtr[p] = peakAmpPtr[p];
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
            const C cq = bin (q) / hannTransform ((float) q - peakPosPtr[q], fftSize);
            for (int o = 0; o < 3; ++o)
                y[(size_t) o] -= cq * hannTransform ((float) (p - 1 + o) - peakPosPtr[q], fftSize);
        }
        const float l = std::abs (y[0]), c = std::abs (y[1]), r = std::abs (y[2]);
        if (c >= l && c >= r && c > 0.5f * magPtr[p] && c < 2.0f * magPtr[p])
        {
            float offset = 0.0f;
            levelPtr[p] = hannPeakAmplitude (l, c, r, offset);
        }
    }
    for (int p : peaks)
        peakAmpPtr[p] = levelPtr[p];


            if (kept == 0)
            {
                for (int k = 0; k <= last; ++k)
                {
                    ownerPtr[k] = k;
                    levelPtr[k] = magPtr[k];
                    peakPosPtr[k] = (float) k;
                }
                return;
            }

            int start = 0;
            for (int i = 0; i < kept; ++i)
            {
                const int p = peaks[(size_t) i];
                int end = last;
                if (i + 1 < kept)
                {
                    const int q = peaks[(size_t) i + 1];
                    int lo = p, hi = q;
                    while (hi - lo > 1)
                    {
                        const int mid = (lo + hi) / 2;
                        if (peakAmpPtr[p] * hannShare ((float) mid - peakPosPtr[p]) >= peakAmpPtr[q] * hannShare (peakPosPtr[q] - (float) mid))
                            lo = mid;
                        else
                            hi = mid;
                    }
                    end = lo;
                }

                float regionLevel = peakAmpPtr[p];
                if (p >= 4 && p <= last - 4)
                {
                    const float leftMin = juce::jmin (magPtr[p - 1], magPtr[p - 2], magPtr[p - 3]);
                    const float rightMin = juce::jmin (magPtr[p + 1], magPtr[p + 2], magPtr[p + 3]);
                    const float leftMax = juce::jmax (magPtr[p - 2], magPtr[p - 3], magPtr[p - 4]);
                    const float rightMax = juce::jmax (magPtr[p + 2], magPtr[p + 3], magPtr[p + 4]);
                    float floorLevel = juce::jmax (leftMin, rightMin);
                    if (leftMax > 1.5f * magPtr[p] && rightMax < magPtr[p])
                        floorLevel = rightMin;
                    else if (rightMax > 1.5f * magPtr[p] && leftMax < magPtr[p])
                        floorLevel = leftMin;
                    const float prominence = magPtr[p] / juce::jmax (floorLevel, 1.0e-20f);
                    const float raw = juce::jlimit (0.0f, 1.0f, (prominence - 4.0f) / 6.0f);
                    float& state = tonality[(size_t) p];
                    // Trust a clean lobe at once; become noise-like gradually.
                    state += (raw > state ? 1.0f : tonalityCoeff) * (raw - state);
                    tonality[(size_t) p - 1] = tonality[(size_t) p + 1] = state;
                    if (state < 1.0f)
                    {
                        // Noise-like content keeps the earlier neighbourhood-peak detector.
                        float local = magPtr[p];
                        for (int k = juce::jmax (0, p - 5); k <= juce::jmin (last, p + 5); ++k)
                            local = juce::jmax (local, magPtr[k]);
                        regionLevel = local + state * (peakAmpPtr[p] - local);
                    }
                }

                for (int k = start; k <= end; ++k)
                {
                    ownerPtr[k] = p;
                    levelPtr[k] = regionLevel;
                }
                start = end + 1;
            }
        }

        std::vector<float> mag, level, peakPos;
        std::vector<int> owner, peaks;

    private:
        int fftSize = 0;
        std::vector<float> peakAmp, tonality, leakage;
    };
}
