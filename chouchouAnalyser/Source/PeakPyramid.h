#pragma once

#include "Common.h"

namespace chouan
{
// Multi-resolution min/max/rms history, indexed by timeline position. 16 channels share one time stamp per column.
// Ring capacity per level is bounded: 64-sample columns keep ~30 s, the coarser levels keep ~10 min.
class PeakPyramid
{
public:
    struct Col { float mn = 0.0f, mx = 0.0f, ss = 0.0f; uint16_t n = 0; };
    static constexpr int kLevels = 4;
    static constexpr int kBlock[kLevels] = { 64, 512, 4096, 32768 };

    struct Result
    {
        std::vector<float> mn, mx, rms;
        std::vector<uint8_t> valid;
    };

    void prepare (double fs, double fineSeconds = 30.0, double maxSeconds = 600.0)
    {
        for (int l = 0; l < kLevels; ++l)
        {
            const double secs = l == 0 ? fineSeconds : maxSeconds;
            cap[l] = (int) std::ceil (secs * fs / kBlock[l]) + 2;
            data[l].assign ((size_t) cap[l] * kPyrChannels, Col{});
            stamp[l].assign ((size_t) cap[l], 0);
        }
        resetAcc();
    }

    void clear()
    {
        for (int l = 0; l < kLevels; ++l)
        {
            std::fill (data[l].begin(), data[l].end(), Col{});
            std::fill (stamp[l].begin(), stamp[l].end(), (int64_t) 0);
        }
        resetAcc();
    }

    // ch: 16 pointers, each n samples, written at timeline positions pos .. pos+n-1.
    void push (int64_t pos, const float* const* ch, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            const int64_t p = pos + i;
            for (int l = 0; l < kLevels; ++l)
            {
                const int64_t c = floorDiv (p, kBlock[l]);
                if (c != accCol[l])
                {
                    if (accCol[l] != kNone) writeLevel (l);
                    accCol[l] = c;
                    for (int k = 0; k < kPyrChannels; ++k) acc[l][k] = Col{};
                }
                for (int k = 0; k < kPyrChannels; ++k)
                {
                    const float v = ch[k][i];
                    Col& a = acc[l][k];
                    if (a.n == 0) { a.mn = a.mx = v; a.ss = v * v; a.n = 1; }
                    else { a.mn = std::min (a.mn, v); a.mx = std::max (a.mx, v); a.ss += v * v; ++a.n; }
                }
            }
        }
        for (int l = 0; l < kLevels; ++l)
            if (accCol[l] != kNone) writeLevel (l);   // keep the open column visible
    }

    // Aggregates [t0, t1) into numPix pixels. Falls back to coarser levels where finer data has been overwritten.
    void query (int channel, int64_t t0, int64_t t1, int numPix, Result& r) const
    {
        r.mn.assign ((size_t) numPix, 0.0f);
        r.mx.assign ((size_t) numPix, 0.0f);
        r.rms.assign ((size_t) numPix, 0.0f);
        r.valid.assign ((size_t) numPix, 0);
        if (numPix <= 0 || t1 <= t0) return;
        const double spp = (double) (t1 - t0) / (double) numPix;
        int startLevel = 0;
        for (int l = 0; l < kLevels; ++l)
            if ((double) kBlock[l] <= spp) startLevel = l;

        for (int px = 0; px < numPix; ++px)
        {
            const int64_t a = t0 + (int64_t) std::floor ((double) (t1 - t0) * px / numPix);
            int64_t b = t0 + (int64_t) std::floor ((double) (t1 - t0) * (px + 1) / numPix);
            if (b <= a) b = a + 1;
            for (int l = startLevel; l < kLevels; ++l)
            {
                const int64_t c0 = floorDiv (a, kBlock[l]), c1 = floorDiv (b - 1, kBlock[l]);
                bool any = false;
                float mn = 0.0f, mx = 0.0f;
                double ss = 0.0;
                int64_t cnt = 0;
                for (int64_t c = c0; c <= c1 && c - c0 < 100000; ++c)
                {
                    const int idx = (int) (((c % cap[l]) + cap[l]) % cap[l]);
                    if (stamp[l][(size_t) idx] != c + 1) continue;
                    const Col& col = data[l][(size_t) channel * (size_t) cap[l] + (size_t) idx];
                    if (col.n == 0) continue;
                    if (! any) { mn = col.mn; mx = col.mx; any = true; }
                    else { mn = std::min (mn, col.mn); mx = std::max (mx, col.mx); }
                    ss += col.ss;
                    cnt += col.n;
                }
                if (any)
                {
                    r.mn[(size_t) px] = mn;
                    r.mx[(size_t) px] = mx;
                    r.rms[(size_t) px] = (float) std::sqrt (ss / (double) std::max<int64_t> (1, cnt));
                    r.valid[(size_t) px] = 1;
                    break;
                }
            }
        }
    }

    size_t memoryBytes() const
    {
        size_t b = 0;
        for (int l = 0; l < kLevels; ++l)
            b += data[l].size() * sizeof (Col) + stamp[l].size() * sizeof (int64_t);
        return b;
    }

    int capacity (int level) const { return cap[level]; }

private:
    static constexpr int64_t kNone = INT64_MIN;

    void resetAcc()
    {
        for (int l = 0; l < kLevels; ++l)
        {
            accCol[l] = kNone;
            for (int k = 0; k < kPyrChannels; ++k) acc[l][k] = Col{};
        }
    }

    void writeLevel (int l)
    {
        const int64_t c = accCol[l];
        const int idx = (int) (((c % cap[l]) + cap[l]) % cap[l]);
        for (int k = 0; k < kPyrChannels; ++k)
            data[l][(size_t) k * (size_t) cap[l] + (size_t) idx] = acc[l][k];
        stamp[l][(size_t) idx] = c + 1;
    }

    int cap[kLevels] {};
    std::vector<Col> data[kLevels];
    std::vector<int64_t> stamp[kLevels];
    Col acc[kLevels][kPyrChannels];
    int64_t accCol[kLevels] { kNone, kNone, kNone, kNone };
};
} // namespace chouan
