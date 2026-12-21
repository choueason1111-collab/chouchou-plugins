#include "WaveNavigation.h"

namespace choucp::nav
{
double maxSpp (int numSamples, int widthPx)
{
    return juce::jmax (kMinSpp, (double) juce::jmax (1, numSamples) / (double) juce::jmax (1, widthPx));
}

double visibleSamples (const ViewState& v, int widthPx)
{
    return v.spp * (double) juce::jmax (1, widthPx);
}

void clampH (ViewState& v, int numSamples, int widthPx)
{
    if (! std::isfinite (v.spp)) v.spp = maxSpp (numSamples, widthPx);
    if (! std::isfinite (v.viewStart)) v.viewStart = 0.0;
    v.spp = juce::jlimit (kMinSpp, maxSpp (numSamples, widthPx), v.spp);
    const double n = (double) juce::jmax (1, numSamples);
    v.viewStart = juce::jlimit (0.0, juce::jmax (0.0, n - visibleSamples (v, widthPx)), v.viewStart);
}

double baseCenter (const ViewState& v) { return v.customAmp ? 0.5 * (v.vMin + v.vMax) : 0.0; }
double baseHalf (const ViewState& v) { return v.customAmp ? juce::jmax (1.0e-6, 0.5 * (v.vMax - v.vMin)) : 1.0; }
double visibleHalf (const ViewState& v) { return baseHalf (v) / v.vZoom; }
double visibleCenter (const ViewState& v) { return baseCenter (v) + v.vCenter; }

void clampV (ViewState& v)
{
    if (! std::isfinite (v.vZoom)) v.vZoom = 1.0;
    if (! std::isfinite (v.vCenter)) v.vCenter = 0.0;
    v.vZoom = juce::jlimit (kMinVZoom, kMaxVZoom, v.vZoom);
    const double lim = juce::jmax (0.0, baseHalf (v) - visibleHalf (v));
    v.vCenter = juce::jlimit (-lim, lim, v.vCenter);
}

double sampleAtX (const ViewState& v, double x) { return v.viewStart + x * v.spp; }
double xOfSample (const ViewState& v, double index) { return (index - v.viewStart) / v.spp; }

void zoomH (ViewState& v, double factor, double anchorX, int numSamples, int widthPx)
{
    setSpp (v, v.spp * factor, anchorX, numSamples, widthPx);
}

void setSpp (ViewState& v, double spp, double anchorX, int numSamples, int widthPx)
{
    const double anchor = sampleAtX (v, anchorX);
    v.spp = juce::jlimit (kMinSpp, maxSpp (numSamples, widthPx), spp);
    v.viewStart = anchor - anchorX * v.spp;
    clampH (v, numSamples, widthPx);
}

void scrollH (ViewState& v, double deltaSamples, int numSamples, int widthPx)
{
    v.viewStart += deltaSamples;
    clampH (v, numSamples, widthPx);
}

void zoomToRange (ViewState& v, double first, double endExclusive, int numSamples, int widthPx)
{
    if (endExclusive < first) std::swap (first, endExclusive);
    const double len = juce::jmax (1.0, endExclusive - first);
    v.spp = juce::jlimit (kMinSpp, maxSpp (numSamples, widthPx), len / (double) juce::jmax (1, widthPx));
    v.viewStart = 0.5 * (first + endExclusive) - 0.5 * visibleSamples (v, widthPx);
    clampH (v, numSamples, widthPx);
}

void fitAll (ViewState& v, int numSamples, int widthPx)
{
    v.spp = maxSpp (numSamples, widthPx);
    v.viewStart = 0.0;
    clampH (v, numSamples, widthPx);
}

void centerOn (ViewState& v, double index, int numSamples, int widthPx)
{
    v.viewStart = index - 0.5 * visibleSamples (v, widthPx);
    clampH (v, numSamples, widthPx);
}

bool ensureVisible (ViewState& v, double index, int numSamples, int widthPx, double marginFrac)
{
    const double vis = visibleSamples (v, widthPx);
    const double old = v.viewStart;
    if (index < v.viewStart) v.viewStart = index - vis * marginFrac;
    else if (index >= v.viewStart + vis) v.viewStart = index - vis * (1.0 - marginFrac);
    clampH (v, numSamples, widthPx);
    return v.viewStart != old;
}

bool follow (ViewState& v, double playhead, FollowMode mode, int numSamples, int widthPx)
{
    if (mode == FollowMode::Off) return false;
    const double old = v.viewStart;
    const double vis = visibleSamples (v, widthPx);
    if (mode == FollowMode::Page)
    {
        if (playhead < v.viewStart || playhead >= v.viewStart + vis)
            v.viewStart = playhead;
    }
    else
        v.viewStart = playhead - 0.5 * vis;
    clampH (v, numSamples, widthPx);
    return v.viewStart != old;
}

void zoomV (ViewState& v, double factor)
{
    v.vZoom *= factor;
    clampV (v);
}

void scrollV (ViewState& v, double deltaAmp)
{
    v.vCenter += deltaAmp;
    clampV (v);
}

void setVisibleAmpRange (ViewState& v, double lo, double hi)
{
    if (hi < lo) std::swap (lo, hi);
    const double h = juce::jmax (1.0e-7, 0.5 * (hi - lo));
    v.vZoom = baseHalf (v) / h;
    v.vCenter = 0.5 * (lo + hi) - baseCenter (v);
    clampV (v);
}

void resetV (ViewState& v)
{
    v.vZoom = 1.0;
    v.vCenter = 0.0;
    v.customAmp = false;
    v.vMin = -1.0;
    v.vMax = 1.0;
}

double ampToY (const ViewState& v, double amp, double laneTop, double laneH)
{
    const double half = 0.5 * laneH * kFill;
    return laneTop + 0.5 * laneH - (amp - visibleCenter (v)) / visibleHalf (v) * half;
}

double yToAmp (const ViewState& v, double y, double laneTop, double laneH)
{
    const double half = juce::jmax (1.0e-9, 0.5 * laneH * kFill);
    return visibleCenter (v) + (laneTop + 0.5 * laneH - y) / half * visibleHalf (v);
}

double niceStep (double rough)
{
    if (! (rough > 0.0) || ! std::isfinite (rough)) return 1.0;
    const double p = std::pow (10.0, std::floor (std::log10 (rough)));
    const double m = rough / p;
    const double nice = m <= 1.0 ? 1.0 : m <= 2.0 ? 2.0 : m <= 5.0 ? 5.0 : 10.0;
    return nice * p;
}

double niceTimeStep (double roughSeconds)
{
    if (roughSeconds < 1.0) return niceStep (roughSeconds);
    for (double s : { 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0, 120.0, 300.0, 600.0, 900.0, 1800.0, 3600.0 })
        if (s >= roughSeconds) return s;
    return 3600.0 * niceStep (roughSeconds / 3600.0);
}

int timeDecimals (double stepSeconds)
{
    if (! (stepSeconds > 0.0) || stepSeconds >= 1.0) return 0;
    return juce::jlimit (0, 6, (int) std::ceil (-std::log10 (stepSeconds) - 1.0e-9));
}

juce::String formatTime (double seconds, int decimals)
{
    decimals = juce::jlimit (0, 6, decimals);
    const bool neg = seconds < 0.0;
    const double scale = std::pow (10.0, decimals);
    const auto units = (juce::int64) std::llround (std::abs (seconds) * scale);
    const auto unitsPerSec = (juce::int64) std::llround (scale);
    const juce::int64 whole = units / unitsPerSec;
    const juce::int64 frac = units % unitsPerSec;
    const juce::int64 h = whole / 3600, m = (whole / 60) % 60, s = whole % 60;
    juce::String out = neg ? "-" : "";
    if (h > 0) out << juce::String (h) << ":" << juce::String (m).paddedLeft ('0', 2);
    else out << juce::String (m);
    out << ":" << juce::String (s).paddedLeft ('0', 2);
    if (decimals > 0) out << "." << juce::String (frac).paddedLeft ('0', decimals);
    return out;
}

namespace
{
bool parseNumber (const juce::String& s, double& out)
{
    if (s.isEmpty() || ! s.containsOnly ("0123456789.")) return false;
    if (s.indexOfChar ('.') != s.lastIndexOfChar ('.') || s == ".") return false;
    out = s.getDoubleValue();
    return true;
}

bool parseAbsolute (juce::String t, double fs, double& samples)
{
    double x = 0.0;
    if (t.containsChar (':'))
    {
        auto parts = juce::StringArray::fromTokens (t, ":", "");
        if (parts.size() < 2 || parts.size() > 3) return false;
        double secs = 0.0;
        for (int i = 0; i < parts.size(); ++i)
        {
            double v = 0.0;
            if (! parseNumber (parts[i], v)) return false;
            if (i + 1 < parts.size() && parts[i].containsChar ('.')) return false;
            secs = secs * 60.0 + v;
        }
        samples = secs * fs;
        return true;
    }
    if (t.startsWith ("n=")) t = t.substring (2);
    if (t.endsWith ("ms")) { if (! parseNumber (t.dropLastCharacters (2), x)) return false; samples = x * fs / 1000.0; return true; }
    if (t.endsWith ("smp")) { if (! parseNumber (t.dropLastCharacters (3), x)) return false; samples = x; return true; }
    if (t.endsWith ("n")) { if (! parseNumber (t.dropLastCharacters (1), x)) return false; samples = x; return true; }
    if (t.endsWith ("s")) { if (! parseNumber (t.dropLastCharacters (1), x)) return false; samples = x * fs; return true; }
    if (! parseNumber (t, x)) return false;
    samples = t.containsChar ('.') ? x * fs : x;
    return true;
}
}

bool parsePosition (const juce::String& text, double sampleRate, int numSamples, int currentIndex, int& outIndex)
{
    auto t = text.trim().toLowerCase().removeCharacters (" ").replaceCharacter (',', '.');
    if (t.isEmpty() || numSamples <= 0) return false;
    const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    double sign = 0.0;
    if (t[0] == '+' || t[0] == '-')
    {
        sign = t[0] == '+' ? 1.0 : -1.0;
        t = t.substring (1);
    }
    double samples = 0.0;
    if (! parseAbsolute (t, fs, samples)) return false;
    const double target = sign == 0.0 ? samples : (double) currentIndex + sign * samples;
    outIndex = (int) juce::jlimit (0.0, (double) (numSamples - 1), std::round (target));
    return true;
}
}
