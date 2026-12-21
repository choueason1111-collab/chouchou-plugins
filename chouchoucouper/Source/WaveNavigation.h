#pragma once

#include <JuceHeader.h>

namespace choucp
{
struct ViewState
{
    double viewStart = 0.0;   // first visible sample (fractional)
    double spp = 64.0;        // samples per pixel
    double vZoom = 1.0;       // amplitude magnification of the base range
    double vCenter = 0.0;     // vertical scroll, amplitude offset from the base range centre
    double vMin = -1.0;
    double vMax = 1.0;
    bool customAmp = false;
};

enum class FollowMode { Off, Page, Continuous };

namespace nav
{
constexpr double kMinSpp = 1.0 / 64.0;
constexpr double kMinVZoom = 0.25;
constexpr double kMaxVZoom = 65536.0;
constexpr double kFill = 0.9;

double maxSpp (int numSamples, int widthPx);
double visibleSamples (const ViewState& v, int widthPx);
void clampH (ViewState& v, int numSamples, int widthPx);
void clampV (ViewState& v);
inline void clamp (ViewState& v, int numSamples, int widthPx) { clampH (v, numSamples, widthPx); clampV (v); }

double sampleAtX (const ViewState& v, double x);
double xOfSample (const ViewState& v, double index);

void zoomH (ViewState& v, double factor, double anchorX, int numSamples, int widthPx);
void setSpp (ViewState& v, double spp, double anchorX, int numSamples, int widthPx);
void scrollH (ViewState& v, double deltaSamples, int numSamples, int widthPx);
void zoomToRange (ViewState& v, double first, double endExclusive, int numSamples, int widthPx);
void fitAll (ViewState& v, int numSamples, int widthPx);
void centerOn (ViewState& v, double index, int numSamples, int widthPx);
bool ensureVisible (ViewState& v, double index, int numSamples, int widthPx, double marginFrac);
bool follow (ViewState& v, double playhead, FollowMode mode, int numSamples, int widthPx);

double baseCenter (const ViewState& v);
double baseHalf (const ViewState& v);
double visibleCenter (const ViewState& v);
double visibleHalf (const ViewState& v);
void zoomV (ViewState& v, double factor);
void scrollV (ViewState& v, double deltaAmp);
void setVisibleAmpRange (ViewState& v, double lo, double hi);
void resetV (ViewState& v);
double ampToY (const ViewState& v, double amp, double laneTop, double laneH);
double yToAmp (const ViewState& v, double y, double laneTop, double laneH);

double niceStep (double rough);
double niceTimeStep (double roughSeconds);
int timeDecimals (double stepSeconds);
juce::String formatTime (double seconds, int decimals);
bool parsePosition (const juce::String& text, double sampleRate, int numSamples, int currentIndex, int& outIndex);
}
}
