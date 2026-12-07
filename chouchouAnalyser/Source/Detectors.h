#pragma once

#include "Common.h"

namespace chouan
{
struct DetectorConfig
{
    float clipThresholdDb = -0.001f;   // |x| >= threshold counts as clipped
    int   clipMinRun = 3;
    float transientRiseDb = 9.0f;
    float transientFloorDb = -50.0f;
    float silenceDb = -60.0f;
    float silenceMinMs = 100.0f;
};

struct ZcrFrame { int64_t pos = 0; float zcrA = 0.0f, zcrB = 0.0f; };

// Clipping, transient, silence and zero-crossing detection on the A / B analysis streams.
class Detectors
{
public:
    static constexpr int kFrame = 256;       // energy frame
    static constexpr int kZcrFrame = 1024;
    static constexpr int kMaxEvents = 8192;
    static constexpr int kMaxZcr = 8192;

    void prepare (double fs)
    {
        sampleRate = fs;
        reset();
    }

    void reset()
    {
        events.clear();
        zcr.clear();
        for (int s = 0; s < 2; ++s) st[s] = StreamState{};
        expected = INT64_MIN;
    }

    void setConfig (const DetectorConfig& c) { cfg = c; }
    const DetectorConfig& config() const { return cfg; }

    // x[0]=A.L x[1]=A.R x[2]=B.L x[3]=B.R
    void push (int64_t pos, const float* const* x, int n)
    {
        if (pos != expected) breakRuns();
        expected = pos + n;
        const float thr = (float) dbToAmp (cfg.clipThresholdDb);
        for (int i = 0; i < n; ++i)
        {
            const int64_t p = pos + i;
            for (int s = 0; s < 2; ++s)
            {
                StreamState& S = st[s];
                const float l = x[s * 2][i], r = x[s * 2 + 1][i];
                const float mx = std::max (std::abs (l), std::abs (r));

                // clipping runs
                if (mx >= thr)
                {
                    if (S.clipRun == 0) S.clipStart = p;
                    ++S.clipRun;
                    S.clipPeak = std::max (S.clipPeak, mx);
                }
                else endClip (s, p);

                // energy frame (mono mix)
                const float m = 0.5f * (l + r);
                S.frameSum += (double) m * m;
                if (++S.frameCnt == kFrame)
                {
                    frameDone (s, p + 1);
                }

                // zero crossings (mono mix)
                if ((m >= 0.0f) != (S.lastSign >= 0.0f)) ++S.zc;
                S.lastSign = m;
                if (++S.zcCnt == kZcrFrame)
                {
                    // crossings per second: zc / (kZcrFrame / fs)
                    S.zcrValue = (float) ((double) S.zc * sampleRate / (double) kZcrFrame);
                    S.zc = 0; S.zcCnt = 0;
                    if (s == 1)
                    {
                        ZcrFrame f; f.pos = p + 1; f.zcrA = st[0].zcrValue; f.zcrB = st[1].zcrValue;
                        zcr.push_back (f);
                        if ((int) zcr.size() > kMaxZcr) zcr.erase (zcr.begin(), zcr.begin() + 512);
                    }
                }
            }
        }
    }

    std::vector<Event> eventsIn (int64_t t0, int64_t t1) const
    {
        std::vector<Event> out;
        for (const auto& e : events)
            if (e.end >= t0 && e.start <= t1) out.push_back (e);
        return out;
    }

    const std::vector<Event>& allEvents() const { return events; }

    int countIn (EventType type, int stream, int64_t t0, int64_t t1) const
    {
        int c = 0;
        for (const auto& e : events)
            if (e.type == (int) type && e.stream == stream && e.end >= t0 && e.start <= t1) ++c;
        return c;
    }

    std::vector<ZcrFrame> zcrIn (int64_t t0, int64_t t1) const
    {
        std::vector<ZcrFrame> out;
        for (const auto& f : zcr)
            if (f.pos >= t0 && f.pos <= t1 + kZcrFrame) out.push_back (f);
        return out;
    }

private:
    struct StreamState
    {
        int clipRun = 0; int64_t clipStart = 0; float clipPeak = 0.0f;
        double frameSum = 0.0; int frameCnt = 0;
        float history[8] {}; int histN = 0, histPos = 0;
        int sinceTransient = 100;
        int silentFrames = 0; int silentEventIndex = -1; int64_t silentStart = 0;
        int zc = 0, zcCnt = 0; float lastSign = 0.0f; float zcrValue = 0.0f;
    };

    void breakRuns()
    {
        for (int s = 0; s < 2; ++s) { endClip (s, expected == INT64_MIN ? 0 : expected); st[s].frameSum = 0.0; st[s].frameCnt = 0; st[s].silentFrames = 0; st[s].silentEventIndex = -1; }
    }

    void addEvent (const Event& e)
    {
        events.push_back (e);
        if ((int) events.size() > kMaxEvents)
        {
            events.erase (events.begin(), events.begin() + 1024);
            for (auto& s : st) if (s.silentEventIndex >= 0) s.silentEventIndex = std::max (-1, s.silentEventIndex - 1024);
        }
    }

    void endClip (int s, int64_t endPos)
    {
        StreamState& S = st[s];
        if (S.clipRun >= cfg.clipMinRun)
        {
            Event e; e.type = (int) EventType::Clip; e.stream = s; e.start = S.clipStart; e.end = S.clipStart + S.clipRun - 1; e.level = ampToDb (S.clipPeak);
            addEvent (e);
        }
        S.clipRun = 0; S.clipPeak = 0.0f;
        juce::ignoreUnused (endPos);
    }

    void frameDone (int s, int64_t endPos)
    {
        StreamState& S = st[s];
        const float rms = (float) std::sqrt (S.frameSum / kFrame);
        const float db = ampToDb (rms);
        S.frameSum = 0.0; S.frameCnt = 0;
        const int64_t startPos = endPos - kFrame;

        // transient: rise above the mean of the previous 8 frames
        if (S.histN >= 4)
        {
            double m = 0.0; const int cnt = std::min (S.histN, 8);
            for (int i = 0; i < cnt; ++i) m += S.history[i];
            const float prev = (float) (m / cnt);
            if (db > cfg.transientFloorDb && db - prev > cfg.transientRiseDb && S.sinceTransient >= 8)
            {
                Event e; e.type = (int) EventType::Transient; e.stream = s; e.start = startPos; e.end = endPos - 1; e.level = db - prev;
                addEvent (e);
                S.sinceTransient = 0;
            }
        }
        ++S.sinceTransient;
        S.history[S.histPos] = db; S.histPos = (S.histPos + 1) % 8; S.histN = std::min (S.histN + 1, 8);

        // silence
        const int minFrames = std::max (1, (int) std::lround (cfg.silenceMinMs * 0.001 * sampleRate / kFrame));
        if (db < cfg.silenceDb)
        {
            if (S.silentFrames == 0) S.silentStart = startPos;
            ++S.silentFrames;
            if (S.silentFrames == minFrames)
            {
                Event e; e.type = (int) EventType::Silence; e.stream = s; e.start = S.silentStart; e.end = endPos - 1; e.level = db;
                addEvent (e);
                S.silentEventIndex = (int) events.size() - 1;
            }
            else if (S.silentFrames > minFrames && S.silentEventIndex >= 0 && S.silentEventIndex < (int) events.size())
                events[(size_t) S.silentEventIndex].end = endPos - 1;
        }
        else { S.silentFrames = 0; S.silentEventIndex = -1; }
    }

    double sampleRate = 48000.0;
    DetectorConfig cfg;
    StreamState st[2];
    std::vector<Event> events;
    std::vector<ZcrFrame> zcr;
    int64_t expected = INT64_MIN;
};
} // namespace chouan
