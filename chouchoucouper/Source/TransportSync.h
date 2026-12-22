#pragma once

#include <JuceHeader.h>
#include <vector>

namespace choucp
{
namespace sync
{
constexpr int kTicksPerBeat = 960;

struct TempoPoint { double seconds = 0.0, quarters = 0.0; };
struct BarSig { double quarter = 0.0; int num = 4, den = 4; };
struct BarBeat { int bar = 1, beat = 1, tick = 0; };

// Tempo and bar-signature map of the host timeline (ARA musical context or the host playhead).
class TempoMap
{
public:
    TempoMap();
    static TempoMap constant (double bpm, int num, int den,
                              double refSeconds = 0.0, double refQuarters = 0.0,
                              double barStartQuarters = 0.0, int barNumberAtBarStart = -1);

    // points sorted by time (>= 2 for a tempo change, 1 point + bpm for a constant tempo)
    void setTempo (std::vector<TempoPoint> points, double fallbackBpm = 120.0);
    // firstBarNumber < 0: number the bars so that quarter 0 starts bar 1
    void setBars (std::vector<BarSig> sigs, int firstBarNumber = -1);

    double quartersAt (double seconds) const;
    double secondsAt (double quarters) const;
    double bpmAt (double seconds) const;

    BarSig sigAt (double quarters) const;
    BarBeat barBeatAt (double quarters) const;
    double quartersOfBar (int bar) const;
    double barLengthQuarters (double quarters) const;

    juce::String formatBarBeat (double seconds) const;
    juce::String signatureText (double seconds) const;

    // Ruler positions in timeline seconds between sec0 and sec1; major lines are at least
    // minMajorSec apart and labelled bar / bar.beat / bar.beat.tick.
    void ticks (double sec0, double sec1, double minMajorSec,
                std::vector<double>& major, std::vector<double>& minor, std::vector<juce::String>& labels) const;

    const std::vector<TempoPoint>& tempoPoints() const { return tempo; }
    const std::vector<BarSig>& barSigs() const { return bars; }

private:
    struct BarSeg { BarSig sig; int firstBar = 1; };
    BarSeg segmentAt (double quarters) const;

    std::vector<TempoPoint> tempo;
    double constBpm = 120.0;
    std::vector<BarSig> bars;
    std::vector<int> barNumbers;
};

// Maps document sample indices to host timeline seconds (ARA playback region or insert anchor).
struct TimelineMap
{
    double playStart = 0.0;            // timeline seconds where docStart plays
    double docStart = 0.0;             // document sample index at playStart
    double playEnd = 1.0e12;           // end of the region in timeline seconds (exclusive)
    double docRate = 48000.0;
    bool fromRegion = false;

    double docIndexAt (double seconds) const { return docStart + (seconds - playStart) * docRate; }
    double secondsAt (double docIndex) const { return playStart + (docIndex - docStart) / juce::jmax (1.0, docRate); }
    bool contains (double seconds) const { return seconds >= playStart && seconds < playEnd; }
};

// Plays a buffer from a fractional position with linear interpolation, optional loop and stop index.
// Adds into dst[dstStart, dstStart + num). Returns false once the end (or stopAt) has been reached.
struct PlayRange
{
    double loopStart = 0.0, loopEnd = 0.0;    // loop when loopEnd > loopStart
    double stopAt = -1.0;                     // stop before this index when >= 0
};

bool renderInto (const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst, int dstStart, int num,
                 double& pos, double step, const PlayRange& range, float gain = 1.0f);
}
}
