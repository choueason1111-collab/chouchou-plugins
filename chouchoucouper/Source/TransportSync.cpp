#include "TransportSync.h"
#include <algorithm>
#include <cmath>

namespace choucp
{
namespace sync
{
namespace
{
double barLen (const BarSig& s) { return (double) s.num * 4.0 / (double) s.den; }
double beatLen (const BarSig& s) { return 4.0 / (double) s.den; }
}

TempoMap::TempoMap()
{
    setTempo ({ { 0.0, 0.0 } }, 120.0);
    setBars ({ { 0.0, 4, 4 } });
}

TempoMap TempoMap::constant (double bpm, int num, int den, double refSeconds, double refQuarters,
                             double barStartQuarters, int barNumberAtBarStart)
{
    TempoMap m;
    m.setTempo ({ { refSeconds, refQuarters } }, bpm);
    m.setBars ({ { barStartQuarters, num, den } }, barNumberAtBarStart);
    return m;
}

void TempoMap::setTempo (std::vector<TempoPoint> points, double fallbackBpm)
{
    std::sort (points.begin(), points.end(), [] (const TempoPoint& a, const TempoPoint& b) { return a.seconds < b.seconds; });
    if (points.empty()) points.push_back ({ 0.0, 0.0 });
    tempo = std::move (points);
    constBpm = fallbackBpm > 1.0e-3 ? fallbackBpm : 120.0;
}

void TempoMap::setBars (std::vector<BarSig> sigs, int firstBarNumber)
{
    for (auto& s : sigs)
        if (s.num <= 0 || s.den <= 0) { s.num = 4; s.den = 4; }
    std::stable_sort (sigs.begin(), sigs.end(), [] (const BarSig& a, const BarSig& b) { return a.quarter < b.quarter; });
    if (sigs.empty()) sigs.push_back ({ 0.0, 4, 4 });
    bars = std::move (sigs);
    barNumbers.assign (bars.size(), 1);
    barNumbers[0] = firstBarNumber >= 0 ? firstBarNumber
                                        : 1 + (int) std::floor (bars[0].quarter / barLen (bars[0]) + 1.0e-9);
    for (size_t i = 1; i < bars.size(); ++i)
        barNumbers[i] = barNumbers[i - 1]
                      + (int) std::ceil ((bars[i].quarter - bars[i - 1].quarter) / barLen (bars[i - 1]) - 1.0e-9);
}

double TempoMap::quartersAt (double s) const
{
    if (tempo.size() < 2)
        return tempo[0].quarters + (s - tempo[0].seconds) * constBpm / 60.0;
    size_t i = 0;
    while (i + 2 < tempo.size() && tempo[i + 1].seconds <= s) ++i;
    const auto& a = tempo[i];
    const auto& b = tempo[i + 1];
    const double dt = b.seconds - a.seconds;
    if (dt <= 1.0e-12) return a.quarters;
    return a.quarters + (s - a.seconds) * (b.quarters - a.quarters) / dt;
}

double TempoMap::secondsAt (double q) const
{
    if (tempo.size() < 2)
        return tempo[0].seconds + (q - tempo[0].quarters) * 60.0 / constBpm;
    size_t i = 0;
    while (i + 2 < tempo.size() && tempo[i + 1].quarters <= q) ++i;
    const auto& a = tempo[i];
    const auto& b = tempo[i + 1];
    const double dq = b.quarters - a.quarters;
    if (dq <= 1.0e-12) return a.seconds;
    return a.seconds + (q - a.quarters) * (b.seconds - a.seconds) / dq;
}

double TempoMap::bpmAt (double s) const
{
    if (tempo.size() < 2) return constBpm;
    size_t i = 0;
    while (i + 2 < tempo.size() && tempo[i + 1].seconds <= s) ++i;
    const double dt = tempo[i + 1].seconds - tempo[i].seconds;
    if (dt <= 1.0e-12) return constBpm;
    return (tempo[i + 1].quarters - tempo[i].quarters) / dt * 60.0;
}

TempoMap::BarSeg TempoMap::segmentAt (double q) const
{
    size_t i = 0;
    while (i + 1 < bars.size() && bars[i + 1].quarter <= q + 1.0e-9) ++i;
    return { bars[i], barNumbers[i] };
}

BarSig TempoMap::sigAt (double q) const { return segmentAt (q).sig; }
double TempoMap::barLengthQuarters (double q) const { return barLen (sigAt (q)); }

BarBeat TempoMap::barBeatAt (double q) const
{
    const auto seg = segmentAt (q);
    const double len = barLen (seg.sig);
    const double nb = std::floor ((q - seg.sig.quarter) / len + 1.0e-9);
    const double barStart = seg.sig.quarter + nb * len;
    const double bl = beatLen (seg.sig);
    const double within = juce::jmax (0.0, q - barStart);
    const int beat = juce::jlimit (0, seg.sig.num - 1, (int) std::floor (within / bl + 1.0e-9));
    const int tick = juce::jlimit (0, kTicksPerBeat - 1,
                                   (int) std::floor ((within - beat * bl) / bl * kTicksPerBeat + 1.0e-6));
    return { seg.firstBar + (int) nb, beat + 1, tick };
}

double TempoMap::quartersOfBar (int bar) const
{
    size_t i = 0;
    while (i + 1 < bars.size() && barNumbers[i + 1] <= bar) ++i;
    return bars[i].quarter + (double) (bar - barNumbers[i]) * barLen (bars[i]);
}

juce::String TempoMap::formatBarBeat (double seconds) const
{
    const auto bb = barBeatAt (quartersAt (seconds));
    return juce::String (bb.bar) + "." + juce::String (bb.beat) + "." + juce::String (bb.tick).paddedLeft ('0', 3);
}

juce::String TempoMap::signatureText (double seconds) const
{
    const auto s = sigAt (quartersAt (seconds));
    return juce::String (s.num) + "/" + juce::String (s.den);
}

void TempoMap::ticks (double sec0, double sec1, double minMajorSec,
                      std::vector<double>& major, std::vector<double>& minor, std::vector<juce::String>& labels) const
{
    const double q0 = quartersAt (sec0), q1 = quartersAt (sec1);
    if (! (q1 > q0)) return;
    const double qMid = 0.5 * (q0 + q1);
    const double minQ = juce::jmax (1.0e-6, minMajorSec * bpmAt (0.5 * (sec0 + sec1)) / 60.0);
    const auto midSig = sigAt (qMid);

    struct Unit { int kind; int mult; };   // 0 = beat subdivision, 1 = beat, 2 = bars
    const Unit cands[] = { { 0, 8 }, { 0, 4 }, { 0, 2 }, { 1, 1 }, { 2, 1 }, { 2, 2 }, { 2, 4 }, { 2, 8 }, { 2, 16 },
                           { 2, 32 }, { 2, 64 }, { 2, 128 }, { 2, 256 }, { 2, 512 }, { 2, 1024 } };
    auto unitLen = [&] (Unit u)
    {
        return u.kind == 0 ? beatLen (midSig) / u.mult : u.kind == 1 ? beatLen (midSig) : barLen (midSig) * u.mult;
    };
    int pick = (int) std::size (cands) - 1;
    for (int i = 0; i < (int) std::size (cands); ++i)
        if (unitLen (cands[i]) >= minQ) { pick = i; break; }
    const Unit majorU = cands[pick];
    const bool hasMinor = pick > 0 && unitLen (cands[pick - 1]) >= minQ / 6.0;
    const Unit minorU = hasMinor ? cands[pick - 1] : majorU;

    const int b0 = barBeatAt (q0).bar - 1;
    const int b1 = barBeatAt (q1).bar + 1;
    auto emit = [&] (Unit u, std::vector<double>& out, std::vector<juce::String>* labs)
    {
        for (int b = b0; b <= b1 && out.size() < 2000; ++b)
        {
            const double qb = quartersOfBar (b);
            const auto s = sigAt (qb + 1.0e-9);
            if (u.kind == 2)
            {
                if (((b - 1) % u.mult + u.mult) % u.mult != 0) continue;
                if (qb < q0 - 1.0e-9 || qb > q1 + 1.0e-9) continue;
                out.push_back (secondsAt (qb));
                if (labs != nullptr) labs->push_back (juce::String (b));
                continue;
            }
            const double bl = beatLen (s);
            const double step = u.kind == 1 ? bl : bl / u.mult;
            const double len = barLen (s);
            for (int j = 0; (double) j * step < len - 1.0e-9 && out.size() < 2000; ++j)
            {
                const double q = qb + (double) j * step;
                if (q < q0 - 1.0e-9 || q > q1 + 1.0e-9) continue;
                out.push_back (secondsAt (q));
                if (labs == nullptr) continue;
                const double within = (double) j * step;
                const int beat = (int) std::floor (within / bl + 1.0e-9);
                const int tick = (int) std::lround ((within - beat * bl) / bl * kTicksPerBeat);
                if (j == 0) labs->push_back (juce::String (b));
                else if (tick == 0) labs->push_back (juce::String (b) + "." + juce::String (beat + 1));
                else labs->push_back (juce::String (b) + "." + juce::String (beat + 1) + "." + juce::String (tick).paddedLeft ('0', 3));
            }
        }
    };
    emit (majorU, major, &labels);
    if (hasMinor) emit (minorU, minor, nullptr);
}

bool renderInto (const juce::AudioBuffer<float>& src, juce::AudioBuffer<float>& dst, int dstStart, int num,
                 double& pos, double step, const PlayRange& range, float gain)
{
    const int n = src.getNumSamples();
    const int srcChs = src.getNumChannels();
    const int dstChs = dst.getNumChannels();
    if (n <= 0 || srcChs <= 0) return false;
    num = juce::jmin (num, dst.getNumSamples() - dstStart);

    const double loopEnd = juce::jmin ((double) n, range.loopEnd);
    const bool loop = loopEnd - range.loopStart >= 1.0;
    double end = (double) n;
    if (range.stopAt >= 0.0) end = juce::jmin (end, range.stopAt);

    for (int i = 0; i < num; ++i)
    {
        if (loop && pos >= loopEnd)
            pos = range.loopStart + std::fmod (pos - loopEnd, loopEnd - range.loopStart);
        if (pos < 0.0) { pos += step; continue; }
        if (pos >= end) return false;
        const int i0 = (int) pos;
        const int i1 = juce::jmin (i0 + 1, n - 1);
        const float frac = (float) (pos - (double) i0);
        for (int c = 0; c < dstChs; ++c)
        {
            const int sc = juce::jmin (c, srcChs - 1);
            const float a = src.getSample (sc, i0), b = src.getSample (sc, i1);
            dst.addSample (c, dstStart + i, gain * (a + frac * (b - a)));
        }
        pos += step;
    }
    if (loop && pos >= loopEnd)
        pos = range.loopStart + std::fmod (pos - loopEnd, loopEnd - range.loopStart);
    return pos < end || loop;
}
}
}
