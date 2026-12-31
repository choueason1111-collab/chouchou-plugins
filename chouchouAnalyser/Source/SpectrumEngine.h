#pragma once

#include "Common.h"
#include <complex>
#include <functional>

namespace chouan
{
struct SpectrumConfig
{
    int   fftOrder = 12;          // 10 .. 15
    int   window = 0;             // 0 Hann, 1 Hamming, 2 Blackman-Harris, 3 Flat-top, 4 Rectangular
    float overlap = 50.0f;        // percent
    int   zeroPad = 1;            // 1, 2, 4
    float averaging = 0.5f;       // 0 .. 0.98 (power domain)
    int   channelMode = 2;        // 0 L, 1 R, 2 M, 3 S, 4 L+R
    int   normMode = 0;           // 0 amplitude dB, 1 power dB, 2 PSD dB/Hz
    float noiseFloorDb = -90.0f;  // Delta is faded out under this level
    float peakDecay = 20.0f;      // dB / s
    float avgSeconds = 5.0f;      // time constant of the long-term average
    int   octaveFraction = 3;     // 1, 3, 6, 12 (0 = off)

    bool structurallyDiffers (const SpectrumConfig& o) const
    {
        return fftOrder != o.fftOrder || window != o.window || zeroPad != o.zeroPad
            || channelMode != o.channelMode || normMode != o.normMode;
    }
};

struct SpecPeak { float freq = 0.0f, db = kFloorDb; };

struct HarmonicInfo
{
    float f0 = 0.0f;
    int   count = 0;
    float levelDb[10] {};
    float relDb[10] {};
    float thdPercent = 0.0f;
    float thdDb = kFloorDb;
};

struct SpecStats
{
    float centroid = 0, spread = 0, skew = 0, kurtosis = 0, rolloff = 0, flatness = 0, slope = 0, flux = 0;
};

struct SpectrumSnapshot
{
    double fs = 48000.0, binHz = 1.0;
    int fftSize = 4096, zeroPad = 1, nbins = 0, normMode = 0, channelMode = 2;
    int64_t framePos = 0;
    int64_t frameCount = 0;
    std::vector<float> dbA, dbB, dbDelta, peakA, peakB, avgA, avgB, maxA, maxB;
    std::vector<float> tfMagDb, tfPhase, tfPhaseUnwrapped, tfGroupDelay, coherence, lrPhaseA, lrPhaseB;
    std::vector<float> octCentres, octA, octB;
    std::vector<SpecPeak> peaksA, peaksB;
    HarmonicInfo harmA, harmB;
    SpecStats statsA, statsB, statsD;
    float peakLevelDb = kFloorDb;
    float coherenceMean = 0.0f;
};

struct SpecFrame
{
    int64_t pos = 0;
    const float* dbA = nullptr;
    const float* dbB = nullptr;
    const float* dbDelta = nullptr;
    int nbins = 0;
    double binHz = 1.0, fs = 48000.0;
    float fluxA = 0, fluxB = 0, fluxD = 0;
};

class SpectrumEngine
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ringLen = 1 << 16;
        for (auto& r : ring) r.assign ((size_t) ringLen, 0.0f);
        writeIdx = 0;
        configure (cfg, true);
    }

    void setConfig (const SpectrumConfig& c)
    {
        const bool structural = c.structurallyDiffers (cfg);
        cfg = c;
        cfg.fftOrder = juce::jlimit (10, 15, cfg.fftOrder);
        cfg.zeroPad = cfg.zeroPad >= 4 ? 4 : (cfg.zeroPad >= 2 ? 2 : 1);
        cfg.averaging = juce::jlimit (0.0f, 0.98f, cfg.averaging);
        cfg.overlap = juce::jlimit (0.0f, 90.0f, cfg.overlap);
        cfg.channelMode = juce::jlimit (0, 4, cfg.channelMode);
        cfg.normMode = juce::jlimit (0, 2, cfg.normMode);
        cfg.window = juce::jlimit (0, 4, cfg.window);
        if (structural || nb == 0) configure (cfg, true);
        else updateHop();
    }

    const SpectrumConfig& config() const { return cfg; }

    void reset() { configure (cfg, true); }
    void resetMax() { std::fill (maxA.begin(), maxA.end(), kFloorDb); std::fill (maxB.begin(), maxB.end(), kFloorDb); }

    // a/b: left / right of the analysis streams.
    void push (int64_t pos, const float* aL, const float* aR, const float* bL, const float* bR, int n,
               const std::function<void (const SpecFrame&)>& onFrame)
    {
        const int mask = ringLen - 1;
        for (int i = 0; i < n; ++i)
        {
            ring[0][(size_t) writeIdx] = aL[i];
            ring[1][(size_t) writeIdx] = aR[i];
            ring[2][(size_t) writeIdx] = bL[i];
            ring[3][(size_t) writeIdx] = bR[i];
            writeIdx = (writeIdx + 1) & mask;
            ++filled;
            if (++sinceHop >= hop && filled >= N)
            {
                sinceHop = 0;
                processFrame (pos + i + 1);
                if (onFrame)
                {
                    SpecFrame f;
                    f.pos = pos + i + 1; f.dbA = dbA.data(); f.dbB = dbB.data(); f.dbDelta = dbD.data();
                    f.nbins = nb; f.binHz = binHz; f.fs = fs;
                    f.fluxA = fluxA; f.fluxB = fluxB; f.fluxD = fluxD;
                    onFrame (f);
                }
            }
        }
    }

    int64_t frames() const { return frameCount; }

    std::shared_ptr<SpectrumSnapshot> buildSnapshot() const
    {
        auto s = std::make_shared<SpectrumSnapshot>();
        if (nb == 0 || frameCount == 0) { s->fs = fs; return s; }
        s->fs = fs; s->binHz = binHz; s->fftSize = N; s->zeroPad = cfg.zeroPad; s->nbins = nb;
        s->normMode = cfg.normMode; s->channelMode = cfg.channelMode;
        s->framePos = lastPos; s->frameCount = frameCount;
        s->dbA = dbA; s->dbB = dbB; s->dbDelta = dbD;
        s->peakA = peakA; s->peakB = peakB; s->avgA = avgDbA; s->avgB = avgDbB; s->maxA = maxA; s->maxB = maxB;

        // peak level for the auto dynamic range
        float pk = kFloorDb;
        for (int k = 1; k < nb; ++k) pk = std::max (pk, std::max (dbA[(size_t) k], dbB[(size_t) k]));
        s->peakLevelDb = pk;

        buildTransfer (*s);
        buildOctaves (*s);
        s->peaksA = findPeaks (ampA);
        s->peaksB = findPeaks (ampB);
        s->harmA = harmonics (ampA);
        s->harmB = harmonics (ampB);
        s->statsA = stats (pA, fluxA);
        s->statsB = stats (pB, fluxB);
        s->statsD = stats (pD, fluxD);
        return s;
    }

    double windowSum() const { return sumW; }
    double windowSumSq() const { return sumW2; }
    int fftLength() const { return N; }
    // Harris 1978: coherent gain = (sum w) / N, ENBW in bins = N * sum(w^2) / (sum w)^2.
    double coherentGain() const { return N > 0 ? sumW / (double) N : 0.0; }
    double enbwBins() const { return sumW > 0.0 ? (double) N * sumW2 / (sumW * sumW) : 0.0; }
    double enbwHz() const { return sumW > 0.0 ? fs * sumW2 / (sumW * sumW) : 0.0; }

private:
    using C = std::complex<float>;

    void configure (const SpectrumConfig& c, bool realloc)
    {
        juce::ignoreUnused (realloc);
        N = 1 << c.fftOrder;
        ntot = N * c.zeroPad;
        nb = ntot / 2 + 1;
        binHz = fs / (double) ntot;
        fft = std::make_unique<juce::dsp::FFT> ((int) std::lround (std::log2 ((double) ntot)));
        buildWindow();
        fftBuf.assign ((size_t) ntot * 2, 0.0f);
        for (auto& x : X) x.assign ((size_t) nb, C{});
        XA.assign ((size_t) nb, C{});
        XB.assign ((size_t) nb, C{});
        const auto z = [this] (std::vector<float>& v, float val = 0.0f) { v.assign ((size_t) nb, val); };
        z (pA); z (pB); z (pD); z (sxx); z (syy); z (sxyRe); z (sxyIm); z (slaRe); z (slaIm); z (slbRe); z (slbIm);
        z (avgPA); z (avgPB); z (prevMagA); z (prevMagB); z (prevMagD);
        z (dbA, kFloorDb); z (dbB, kFloorDb); z (dbD); z (ampA, kFloorDb); z (ampB, kFloorDb);
        z (peakA, kFloorDb); z (peakB, kFloorDb); z (maxA, kFloorDb); z (maxB, kFloorDb); z (avgDbA, kFloorDb); z (avgDbB, kFloorDb);
        frameCount = 0; tfCount = 0; filled = 0; sinceHop = 0;
        fluxA = fluxB = fluxD = 0.0f;
        updateHop();
    }

    void updateHop() { hop = std::max (1, (int) std::lround (N * (1.0 - cfg.overlap / 100.0))); }

    void buildWindow()
    {
        win.assign ((size_t) N, 1.0f);
        sumW = 0.0; sumW2 = 0.0;
        const double twoPi = juce::MathConstants<double>::twoPi;
        for (int i = 0; i < N; ++i)
        {
            const double x = twoPi * i / N;
            double w = 1.0;
            switch (cfg.window)
            {
                case 0: w = 0.5 - 0.5 * std::cos (x); break;
                case 1: w = 0.54 - 0.46 * std::cos (x); break;
                case 2: w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2 * x) - 0.01168 * std::cos (3 * x); break;
                case 3: w = 0.21557895 - 0.41663158 * std::cos (x) + 0.277263158 * std::cos (2 * x)
                          - 0.083578947 * std::cos (3 * x) + 0.006947368 * std::cos (4 * x); break;
                default: w = 1.0; break;
            }
            win[(size_t) i] = (float) w;
            sumW += w; sumW2 += w * w;
        }
    }

    float level (float p) const
    {
        switch (cfg.normMode)
        {
            case 1:  return powToDb (2.0 * p / (sumW * sumW));                       // mean square of a sinusoid
            case 2:  return powToDb (2.0 * p / (fs * sumW2));                        // one-sided PSD, per Hz
            default: return powToDb (4.0 * p / (sumW * sumW));                       // amplitude, 0 dB = full-scale sine
        }
    }
    float ampLevel (float p) const { return powToDb (4.0 * p / (sumW * sumW)); }

    void transformStream (int src, std::vector<C>& out)
    {
        const int mask = ringLen - 1;
        for (int i = 0; i < N; ++i)
            fftBuf[(size_t) i] = ring[(size_t) src][(size_t) ((writeIdx - N + i) & mask)] * win[(size_t) i];
        std::fill (fftBuf.begin() + N, fftBuf.end(), 0.0f);
        fft->performRealOnlyForwardTransform (fftBuf.data(), true);
        for (int k = 0; k < nb; ++k)
            out[(size_t) k] = C (fftBuf[(size_t) (2 * k)], fftBuf[(size_t) (2 * k + 1)]);
    }

    void combine (const std::vector<C>& L, const std::vector<C>& R, std::vector<C>& out) const
    {
        for (int k = 0; k < nb; ++k)
        {
            const C l = L[(size_t) k], r = R[(size_t) k];
            switch (cfg.channelMode)
            {
                case 0: out[(size_t) k] = l; break;
                case 1: out[(size_t) k] = r; break;
                case 2: out[(size_t) k] = 0.5f * (l + r); break;
                case 3: out[(size_t) k] = 0.5f * (l - r); break;
                default: out[(size_t) k] = l + r; break;
            }
        }
    }

    float fluxOf (const std::vector<float>& p, std::vector<float>& prev) const
    {
        double num = 0.0, den = 1.0e-20;
        for (int k = 1; k < nb; ++k)
        {
            const float m = std::sqrt (p[(size_t) k]);
            const float d = m - prev[(size_t) k];
            if (d > 0.0f) num += (double) d * d;
            den += (double) m * m;
            prev[(size_t) k] = m;
        }
        return (float) std::sqrt (num / den);
    }

    void processFrame (int64_t pos)
    {
        lastPos = pos;
        transformStream (0, X[0]); transformStream (1, X[1]);
        transformStream (2, X[2]); transformStream (3, X[3]);
        combine (X[0], X[1], XA);
        combine (X[2], X[3], XB);

        const double hopSec = (double) hop / fs;
        const float a = frameCount == 0 ? 0.0f : cfg.averaging;
        const float tw = std::max (1.0f / (float) (tfCount + 1), 1.0f / 16.0f);
        const float lw = std::exp ((float) (-hopSec / std::max (0.05, (double) cfg.avgSeconds)));
        const float lwUse = frameCount == 0 ? 0.0f : lw;
        const float decay = (float) (cfg.peakDecay * hopSec);
        const float nf = cfg.noiseFloorDb;

        // instantaneous (un-averaged) powers used for flux
        instA.resize ((size_t) nb); instB.resize ((size_t) nb); instD.resize ((size_t) nb);

        for (int k = 0; k < nb; ++k)
        {
            const C xa = XA[(size_t) k], xb = XB[(size_t) k], xd = xb - xa;
            const float pa = std::norm (xa), pb = std::norm (xb), pd = std::norm (xd);
            instA[(size_t) k] = pa; instB[(size_t) k] = pb; instD[(size_t) k] = pd;
            pA[(size_t) k] = a * pA[(size_t) k] + (1.0f - a) * pa;
            pB[(size_t) k] = a * pB[(size_t) k] + (1.0f - a) * pb;
            pD[(size_t) k] = a * pD[(size_t) k] + (1.0f - a) * pd;
            avgPA[(size_t) k] = lwUse * avgPA[(size_t) k] + (1.0f - lwUse) * pa;
            avgPB[(size_t) k] = lwUse * avgPB[(size_t) k] + (1.0f - lwUse) * pb;

            // Welch-style averages for the transfer function (x = A, y = B)
            const float w = frameCount == 0 ? 1.0f : tw;
            const C sxy = xb * std::conj (xa);
            sxx[(size_t) k]   = (1.0f - w) * sxx[(size_t) k] + w * pa;
            syy[(size_t) k]   = (1.0f - w) * syy[(size_t) k] + w * pb;
            sxyRe[(size_t) k] = (1.0f - w) * sxyRe[(size_t) k] + w * sxy.real();
            sxyIm[(size_t) k] = (1.0f - w) * sxyIm[(size_t) k] + w * sxy.imag();
            const C la = X[0][(size_t) k] * std::conj (X[1][(size_t) k]);
            const C lb = X[2][(size_t) k] * std::conj (X[3][(size_t) k]);
            slaRe[(size_t) k] = (1.0f - w) * slaRe[(size_t) k] + w * la.real();
            slaIm[(size_t) k] = (1.0f - w) * slaIm[(size_t) k] + w * la.imag();
            slbRe[(size_t) k] = (1.0f - w) * slbRe[(size_t) k] + w * lb.real();
            slbIm[(size_t) k] = (1.0f - w) * slbIm[(size_t) k] + w * lb.imag();

            dbA[(size_t) k] = level (pA[(size_t) k]);
            dbB[(size_t) k] = level (pB[(size_t) k]);
            ampA[(size_t) k] = ampLevel (pA[(size_t) k]);
            ampB[(size_t) k] = ampLevel (pB[(size_t) k]);
            const float lowest = std::min (ampA[(size_t) k], ampB[(size_t) k]);
            const float wgt = juce::jlimit (0.0f, 1.0f, (lowest - (nf - 10.0f)) / 10.0f);
            dbD[(size_t) k] = (dbB[(size_t) k] - dbA[(size_t) k]) * wgt;

            peakA[(size_t) k] = std::max (peakA[(size_t) k] - decay, dbA[(size_t) k]);
            peakB[(size_t) k] = std::max (peakB[(size_t) k] - decay, dbB[(size_t) k]);
            maxA[(size_t) k] = std::max (maxA[(size_t) k], dbA[(size_t) k]);
            maxB[(size_t) k] = std::max (maxB[(size_t) k], dbB[(size_t) k]);
            avgDbA[(size_t) k] = level (avgPA[(size_t) k]);
            avgDbB[(size_t) k] = level (avgPB[(size_t) k]);
        }
        fluxA = fluxOf (instA, prevMagA);
        fluxB = fluxOf (instB, prevMagB);
        fluxD = fluxOf (instD, prevMagD);
        ++frameCount;
        ++tfCount;
    }

    void buildTransfer (SpectrumSnapshot& s) const
    {
        s.tfMagDb.resize ((size_t) nb); s.tfPhase.resize ((size_t) nb); s.tfPhaseUnwrapped.resize ((size_t) nb);
        s.tfGroupDelay.assign ((size_t) nb, 0.0f); s.coherence.resize ((size_t) nb);
        s.lrPhaseA.resize ((size_t) nb); s.lrPhaseB.resize ((size_t) nb);
        double cohSum = 0.0;
        for (int k = 0; k < nb; ++k)
        {
            const float xx = std::max (sxx[(size_t) k], 1.0e-30f), yy = std::max (syy[(size_t) k], 1.0e-30f);
            const C sxy (sxyRe[(size_t) k], sxyIm[(size_t) k]);
            const C H = sxy / xx;
            s.tfMagDb[(size_t) k] = ampToDb (std::abs (H));
            s.tfPhase[(size_t) k] = std::arg (H);
            s.coherence[(size_t) k] = juce::jlimit (0.0f, 1.0f, std::norm (sxy) / (xx * yy));
            s.lrPhaseA[(size_t) k] = std::arg (C (slaRe[(size_t) k], slaIm[(size_t) k]));
            s.lrPhaseB[(size_t) k] = std::arg (C (slbRe[(size_t) k], slbIm[(size_t) k]));
            cohSum += s.coherence[(size_t) k];
        }
        s.coherenceMean = (float) (cohSum / nb);
        const float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;
        float acc = s.tfPhase[0];
        s.tfPhaseUnwrapped[0] = acc;
        for (int k = 1; k < nb; ++k)
        {
            float d = s.tfPhase[(size_t) k] - s.tfPhase[(size_t) k - 1];
            while (d > pi) d -= twoPi;
            while (d < -pi) d += twoPi;
            acc += d;
            s.tfPhaseUnwrapped[(size_t) k] = acc;
        }
        for (int k = 1; k < nb - 1; ++k)
        {
            const double dphi = (double) s.tfPhaseUnwrapped[(size_t) k + 1] - (double) s.tfPhaseUnwrapped[(size_t) k - 1];
            const double dw = twoPi * 2.0 * binHz;
            s.tfGroupDelay[(size_t) k] = (float) (-dphi / dw);
        }
        if (nb > 2) { s.tfGroupDelay[0] = s.tfGroupDelay[1]; s.tfGroupDelay[(size_t) nb - 1] = s.tfGroupDelay[(size_t) nb - 2]; }
    }

    void buildOctaves (SpectrumSnapshot& s) const
    {
        const int n = cfg.octaveFraction;
        if (n <= 0) return;
        const int iLo = (int) std::ceil (n * std::log2 (20.0 / 1000.0));
        const int iHi = (int) std::floor (n * std::log2 (std::min (20000.0, fs * 0.5) / 1000.0));
        for (int i = iLo; i <= iHi; ++i)
        {
            const double fc = 1000.0 * std::pow (2.0, (double) i / n);
            const double lo = fc * std::pow (2.0, -0.5 / n), hi = fc * std::pow (2.0, 0.5 / n);
            double sa = 0.0, sb = 0.0;
            for (int k = std::max (1, (int) std::ceil (lo / binHz)); k < nb && k * binHz < hi; ++k)
            {
                sa += pA[(size_t) k];
                sb += pB[(size_t) k];
            }
            const double scale = 2.0 / ((double) ntot * sumW2);
            s.octCentres.push_back ((float) fc);
            s.octA.push_back (powToDb (2.0 * sa * scale));   // 0 dB = full-scale sine inside the band
            s.octB.push_back (powToDb (2.0 * sb * scale));
        }
    }

    std::vector<SpecPeak> findPeaks (const std::vector<float>& db) const
    {
        std::vector<SpecPeak> all;
        float top = kFloorDb;
        for (int k = 1; k < nb; ++k) top = std::max (top, db[(size_t) k]);
        for (int k = 2; k < nb - 1; ++k)
        {
            const float b = db[(size_t) k];
            if (b > db[(size_t) k - 1] && b >= db[(size_t) k + 1] && b > top - 70.0f && b > -120.0f)
            {
                const float a = db[(size_t) k - 1], c = db[(size_t) k + 1];
                const float den = a - 2.0f * b + c;
                const float d = std::abs (den) < 1.0e-9f ? 0.0f : 0.5f * (a - c) / den;
                SpecPeak p;
                p.freq = (float) ((k + d) * binHz);
                p.db = b;                              // raw bin level; gain correction is applied to the kept peaks only
                all.push_back (p);
            }
        }
        std::sort (all.begin(), all.end(), [] (const SpecPeak& x, const SpecPeak& y) { return x.db > y.db; });
        std::vector<SpecPeak> out;
        for (const auto& p : all)
        {
            bool near = false;
            for (const auto& q : out) if (std::abs (p.freq - q.freq) < 3.0f * (float) binHz) near = true;
            if (! near)
            {
                SpecPeak q = p;
                // Amplitude estimator: undo the window gain at the estimated offset.
                // The stored bin spectrum itself is left unchanged.
                const int k = juce::jlimit (1, nb - 2, (int) std::lround ((double) p.freq / binHz));
                const double gain = windowGainHz ((double) p.freq - (double) k * binHz);
                q.db = p.db - (float) (20.0 * std::log10 (std::max (1.0e-12, gain)));
                out.push_back (q);
            }
            if (out.size() >= 8) break;
        }
        return out;
    }

    // |W(df)| / sum(w): response of the analysis window, relative to its coherent gain.
    double windowGainHz (double dfHz) const
    {
        if (std::abs (dfHz) < 1.0e-9 || win.empty() || sumW <= 0.0) return 1.0;
        double re = 0.0, im = 0.0;
        const double step = juce::MathConstants<double>::twoPi * dfHz / fs;
        for (int i = 0; i < N; ++i)
        {
            const double a = step * (double) i;
            re += (double) win[(size_t) i] * std::cos (a);
            im -= (double) win[(size_t) i] * std::sin (a);
        }
        return std::sqrt (re * re + im * im) / sumW;
    }

    // level (dB) of the strongest peak near f, or kFloorDb when there is none
    float peakNear (const std::vector<float>& db, double f, double tol, float* freqOut = nullptr) const
    {
        const int k0 = std::max (2, (int) std::floor (f * (1.0 - tol) / binHz));
        const int k1 = std::min (nb - 2, (int) std::ceil (f * (1.0 + tol) / binHz));
        float best = kFloorDb; int bk = -1;
        for (int k = k0; k <= k1; ++k)
            if (db[(size_t) k] > best && db[(size_t) k] > db[(size_t) k - 1] && db[(size_t) k] >= db[(size_t) k + 1]) { best = db[(size_t) k]; bk = k; }
        if (bk < 0) return kFloorDb;
        const float a = db[(size_t) bk - 1], c = db[(size_t) bk + 1];
        const float den = a - 2.0f * best + c;
        const float d = std::abs (den) < 1.0e-9f ? 0.0f : 0.5f * (a - c) / den;
        const float freq = (float) ((bk + d) * binHz);
        if (freqOut != nullptr) *freqOut = freq;
        const double gain = windowGainHz ((double) freq - (double) bk * binHz);
        return best - (float) (20.0 * std::log10 (std::max (1.0e-12, gain)));
    }

    HarmonicInfo harmonics (const std::vector<float>& db) const
    {
        HarmonicInfo h;
        const auto peaks = findPeaks (db);
        if (peaks.empty()) return h;
        const float top = peaks.front().db;
        double bestScore = 0.0; float bestF = 0.0f;
        std::vector<std::pair<float, double>> scored;
        for (const auto& p : peaks)
        {
            if (p.db < top - 50.0f) continue;
            double score = 0.0;
            for (int m = 1; m <= 8; ++m)
            {
                const double f = (double) p.freq * m;
                if (f >= fs * 0.5) break;
                const float lv = peakNear (db, f, 0.02);
                if (lv > top - 70.0f) score += std::pow (10.0, (double) lv / 20.0);
            }
            scored.push_back ({ p.freq, score });
            bestScore = std::max (bestScore, score);
        }
        for (const auto& s : scored)
            if (s.second >= 0.95 * bestScore && (bestF == 0.0f || s.first < bestF)) bestF = s.first;
        if (bestF <= 0.0f) return h;
        h.f0 = bestF;
        double sumSq = 0.0, a1 = 0.0;
        for (int m = 1; m <= 10; ++m)
        {
            const double f = (double) bestF * m;
            if (f >= fs * 0.5) break;
            float fr = 0.0f;
            const float lv = peakNear (db, f, 0.03, &fr);
            h.levelDb[m - 1] = lv;
            h.count = m;
            const double amp = lv > top - 100.0f ? std::pow (10.0, (double) lv / 20.0) : 0.0;
            if (m == 1) a1 = amp; else sumSq += amp * amp;
        }
        for (int m = 0; m < h.count; ++m) h.relDb[m] = h.levelDb[m] - h.levelDb[0];
        if (a1 > 0.0)
        {
            const double thd = std::sqrt (sumSq) / a1;
            h.thdPercent = (float) (100.0 * thd);
            h.thdDb = ampToDb (thd);
        }
        return h;
    }

    SpecStats stats (const std::vector<float>& p, float flux) const
    {
        SpecStats s;
        s.flux = flux;
        double sm = 0.0, sf = 0.0, tot = 0.0;
        for (int k = 1; k < nb; ++k)
        {
            const double f = k * binHz, m = std::sqrt ((double) p[(size_t) k]);
            sm += m; sf += f * m; tot += p[(size_t) k];
        }
        if (sm < 1.0e-20) return s;
        const double c = sf / sm;
        double v2 = 0.0, v3 = 0.0, v4 = 0.0;
        for (int k = 1; k < nb; ++k)
        {
            const double f = k * binHz, m = std::sqrt ((double) p[(size_t) k]), d = f - c;
            v2 += d * d * m; v3 += d * d * d * m; v4 += d * d * d * d * m;
        }
        const double sd = std::sqrt (v2 / sm);
        s.centroid = (float) c; s.spread = (float) sd;
        s.skew = sd > 0.0 ? (float) (v3 / sm / (sd * sd * sd)) : 0.0f;
        s.kurtosis = sd > 0.0 ? (float) (v4 / sm / (sd * sd * sd * sd)) : 0.0f;
        double cum = 0.0;
        for (int k = 1; k < nb; ++k) { cum += p[(size_t) k]; if (cum >= 0.85 * tot) { s.rolloff = (float) (k * binHz); break; } }
        double lsum = 0.0, psum = 0.0; int cnt = 0;
        double sx = 0, sy = 0, sxy2 = 0, sxx2 = 0; int rc = 0;
        for (int k = std::max (1, (int) std::ceil (20.0 / binHz)); k < nb; ++k)
        {
            const double pk = (double) p[(size_t) k] + 1.0e-20;
            lsum += std::log (pk); psum += pk; ++cnt;
            const double f = k * binHz;
            if (f >= 50.0 && f <= std::min (10000.0, fs * 0.5))
            {
                const double x = std::log2 (f), y = 10.0 * std::log10 (pk);
                sx += x; sy += y; sxy2 += x * y; sxx2 += x * x; ++rc;
            }
        }
        if (cnt > 0 && psum > 0.0) s.flatness = (float) (std::exp (lsum / cnt) / (psum / cnt));
        const double den = rc * sxx2 - sx * sx;
        if (rc > 2 && std::abs (den) > 1.0e-12) s.slope = (float) ((rc * sxy2 - sx * sy) / den);
        return s;
    }

    double fs = 48000.0, binHz = 1.0;
    SpectrumConfig cfg;
    int N = 4096, ntot = 4096, nb = 0, hop = 2048, ringLen = 65536, writeIdx = 0;
    int64_t filled = 0, sinceHop = 0, frameCount = 0, tfCount = 0, lastPos = 0;
    double sumW = 1.0, sumW2 = 1.0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> win, fftBuf;
    std::array<std::vector<float>, 4> ring;
    std::array<std::vector<C>, 4> X;
    std::vector<C> XA, XB;
    std::vector<float> pA, pB, pD, sxx, syy, sxyRe, sxyIm, slaRe, slaIm, slbRe, slbIm, avgPA, avgPB;
    std::vector<float> prevMagA, prevMagB, prevMagD, instA, instB, instD;
    std::vector<float> dbA, dbB, dbD, ampA, ampB, peakA, peakB, maxA, maxB, avgDbA, avgDbB;
    float fluxA = 0, fluxB = 0, fluxD = 0;
};
} // namespace chouan
