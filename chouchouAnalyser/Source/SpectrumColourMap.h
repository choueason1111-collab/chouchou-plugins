#pragma once

#include "Common.h"

namespace chouan
{
// One rendering chain for the spectrum curve, the spectrogram and the legend:
// dB -> clamp(min,max) -> dynamic range -> brightness -> gamma -> palette.
struct DisplaySettings
{
    float minDb = -100.0f;       // lower display limit (amplitude minimum)
    float maxDb = 0.0f;          // upper display limit (amplitude maximum)
    float brightness = 1.0f;     // 0 .. 2
    float gamma = 1.0f;          // 0.2 .. 3
    float dynRange = 140.0f;     // visible width in dB (20 .. 140)
    bool  dynAuto = false;       // anchor on the recent peak
    int   palette = 0;
    bool  invert = false;
    bool  symmetric = false;     // Delta: range is +-maxDb
};

namespace ColourMap
{
enum Palette { Inferno = 0, Magma, Viridis, Rainbow, Grey, Diverging, kNumPalettes };

inline const char* paletteName (int p)
{
    static const char* names[] = { "Inferno", "Magma", "Viridis", "Arc-en-ciel", "Gris", "Chaud/Froid" };
    return names[juce::jlimit (0, (int) kNumPalettes - 1, p)];
}

struct Stop { uint8_t r, g, b; };

inline std::array<uint32_t, 256> buildPalette (int p)
{
    static const std::vector<Stop> inferno  = { {0,0,4},{31,12,72},{85,15,109},{136,34,106},{186,54,85},{227,89,51},{249,140,10},{249,201,50},{252,255,164} };
    static const std::vector<Stop> magma    = { {0,0,4},{28,16,68},{79,18,123},{129,37,129},{181,54,122},{229,80,100},{251,135,97},{254,194,135},{252,253,191} };
    static const std::vector<Stop> viridis  = { {68,1,84},{72,40,120},{62,74,137},{49,104,142},{38,130,142},{31,158,137},{53,183,121},{109,205,89},{180,222,44},{253,231,37} };
    static const std::vector<Stop> diverge  = { {33,102,172},{103,169,207},{209,229,240},{247,247,247},{253,219,199},{239,138,98},{178,24,43} };
    static const std::vector<Stop> grey     = { {0,0,0},{255,255,255} };
    static const std::vector<Stop> rainbow  = { {20,0,60},{0,0,255},{0,200,255},{0,255,80},{255,255,0},{255,120,0},{255,0,0} };

    const std::vector<Stop>* stops = &inferno;
    switch (p)
    {
        case Magma: stops = &magma; break;
        case Viridis: stops = &viridis; break;
        case Rainbow: stops = &rainbow; break;
        case Grey: stops = &grey; break;
        case Diverging: stops = &diverge; break;
        default: break;
    }
    std::array<uint32_t, 256> t {};
    const int ns = (int) stops->size();
    for (int i = 0; i < 256; ++i)
    {
        const double x = (double) i / 255.0 * (ns - 1);
        const int k = std::min (ns - 2, (int) std::floor (x));
        const double f = x - k;
        const Stop& a = (*stops)[(size_t) k];
        const Stop& b = (*stops)[(size_t) k + 1];
        const auto mix = [f] (int u, int v) { return (uint32_t) juce::jlimit (0, 255, (int) std::lround (u + (v - u) * f)); };
        t[(size_t) i] = 0xff000000u | (mix (a.r, b.r) << 16) | (mix (a.g, b.g) << 8) | mix (a.b, b.b);
    }
    return t;
}

inline const std::array<uint32_t, 256>& palette (int p)
{
    static const std::array<std::array<uint32_t, 256>, kNumPalettes> all = []
    {
        std::array<std::array<uint32_t, 256>, kNumPalettes> a {};
        for (int i = 0; i < kNumPalettes; ++i) a[(size_t) i] = buildPalette (i);
        return a;
    }();
    return all[(size_t) juce::jlimit (0, (int) kNumPalettes - 1, p)];
}

inline float effectiveMax (const DisplaySettings& s, float autoPeakDb)
{
    const float hiLimit = s.symmetric ? std::abs (s.maxDb) : s.maxDb;
    const float loLimit = s.symmetric ? -std::abs (s.maxDb) : s.minDb;
    if (! s.dynAuto) return hiLimit;
    return juce::jlimit (loLimit + 1.0f, hiLimit, autoPeakDb);
}

inline float effectiveMin (const DisplaySettings& s, float hi)
{
    const float loLimit = s.symmetric ? -std::abs (s.maxDb) : s.minDb;
    const float range = s.symmetric ? 2.0f * std::abs (s.maxDb) : (s.maxDb - s.minDb);
    const float dyn = juce::jmin (s.dynRange, range);
    return juce::jmax (loLimit, hi - dyn);
}

// Normalised 0..1 intensity for a dB value (before palette lookup).
inline float normalise (float db, const DisplaySettings& s, float autoPeakDb = 0.0f)
{
    float hi = effectiveMax (s, autoPeakDb);
    float lo = effectiveMin (s, hi);
    if (hi <= lo) hi = lo + 1.0e-3f;
    float v = juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo));
    v = juce::jlimit (0.0f, 1.0f, v * juce::jlimit (0.0f, 2.0f, s.brightness));
    v = std::pow (v, juce::jlimit (0.2f, 3.0f, s.gamma));
    return s.invert ? 1.0f - v : v;
}

inline uint32_t argb (float v01, int pal)
{
    const int i = juce::jlimit (0, 255, (int) std::lround (v01 * 255.0f));
    return palette (pal)[(size_t) i];
}

inline uint32_t colourFor (float db, const DisplaySettings& s, float autoPeakDb = 0.0f)
{
    return argb (normalise (db, s, autoPeakDb), s.palette);
}
} // namespace ColourMap
} // namespace chouan
