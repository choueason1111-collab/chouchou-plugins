#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <vector>

namespace chouan
{
constexpr int   kDispBins = 512;        // log-frequency grid used for references and spectrogram rows
constexpr float kFloorDb  = -200.0f;

inline float powToDb (double p) { return p <= 1.0e-20 ? kFloorDb : (float) (10.0 * std::log10 (p)); }
inline float ampToDb (double a) { return a <= 1.0e-10 ? kFloorDb : (float) (20.0 * std::log10 (a)); }
inline double dbToAmp (double db) { return std::pow (10.0, db / 20.0); }

inline int64_t floorDiv (int64_t a, int64_t b)
{
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0))) --q;
    return q;
}

// Pyramid / wave groups and channels.
enum Group { gA = 0, gB = 1, gRaw = 2, gAl = 3 };
constexpr int kPreOffset = 4;          // group + kPreOffset = the same trace taken BEFORE the A / B trim and polarity (pre-fader)
enum Chan  { chL = 0, chR = 1, chM = 2, chS = 3 };
constexpr int kPyrChannels = 16;
inline int pyrIndex (int g, int c) { return g * 4 + c; }

// Timeline = host sample position while the host plays, free running otherwise.
struct BlockInfo
{
    int64_t hostPos = 0;
    int     n = 0;
    bool    hostValid = false;
    bool    playing = false;
    bool    aBusEnabled = false;
    bool    loopValid = false;
    int64_t loopStart = 0, loopEnd = 0;
    float   aGain = 1.0f, bGain = 1.0f;     // linear trims
    bool    aInv = false, bInv = false;
    double  sampleRate = 48000.0;
};

enum class EventType : int { Clip = 0, Transient = 1, Silence = 2 };

struct Event
{
    int       type = 0;       // EventType
    int       stream = 0;     // 0 = A, 1 = B
    int64_t   start = 0, end = 0;
    float     level = 0.0f;   // dBFS peak (clip) / rise in dB (transient) / rms dB (silence)
};

inline float logGridHz (int i, int n, double fs)
{
    const double lo = 20.0, hi = std::min (22000.0, fs * 0.49);
    return (float) (lo * std::pow (hi / lo, (double) i / (double) (n - 1)));
}

// Resamples a linear-frequency dB array onto the log grid (max inside a cell, interpolation below one bin).
inline void resampleToLog (const float* lin, int nbins, double binHz, double fs, float* out, int n = kDispBins)
{
    for (int i = 0; i < n; ++i)
    {
        const double f  = logGridHz (i, n, fs);
        const double fp = i > 0 ? logGridHz (i - 1, n, fs) : f * f / logGridHz (1, n, fs);
        const double fn = i < n - 1 ? logGridHz (i + 1, n, fs) : f * f / logGridHz (n - 2, n, fs);
        const double b0 = std::sqrt (fp * f) / binHz, b1 = std::sqrt (f * fn) / binHz;
        const int k0 = std::max (0, (int) std::ceil (b0)), k1 = std::min (nbins - 1, (int) std::floor (b1));
        if (k1 >= k0 && (b1 - b0) >= 1.0)
        {
            float m = lin[k0];
            for (int k = k0 + 1; k <= k1; ++k) m = std::max (m, lin[k]);
            out[i] = m;
        }
        else
        {
            const double x = f / binHz;
            const int k = juce::jlimit (0, nbins - 2, (int) std::floor (x));
            const float fr = (float) juce::jlimit (0.0, 1.0, x - k);
            out[i] = lin[k] * (1.0f - fr) + lin[k + 1] * fr;
        }
    }
}
} // namespace chouan
