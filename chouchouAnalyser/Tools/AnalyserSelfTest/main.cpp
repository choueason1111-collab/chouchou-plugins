/*
  chouchouAnalyser self test. Every measurement and display rule is checked against signals with known answers.
  Prints PASS / FAIL for each check and "ALL PASS" when everything is correct (exit code 0).
*/

#include "PluginProcessor.h"
#include "Export.h"
#include "SpectrumColourMap.h"
#include "WaveMapping.h"
#include "WaveDetail.h"
#include <iostream>
#include <random>

using namespace chouan;

namespace
{
int gFails = 0, gChecks = 0;

void expect (bool ok, const std::string& name)
{
    ++gChecks;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name << "\n";
    if (! ok) ++gFails;
}

bool near (double a, double b, double tol) { return std::abs (a - b) <= tol; }

void expectNear (double v, double target, double tol, const std::string& name)
{
    const bool ok = near (v, target, tol);
    ++gChecks;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name << "  (" << v << " vs " << target << " +-" << tol << ")\n";
    if (! ok) ++gFails;
}

constexpr double kFs = 48000.0;
const double kPi = juce::MathConstants<double>::pi;

struct Sig { std::vector<float> l, r; int size() const { return (int) l.size(); } };

Sig makeSig (int n) { Sig s; s.l.assign ((size_t) n, 0.0f); s.r.assign ((size_t) n, 0.0f); return s; }

Sig sine (double f, double amp, double secs, double phase = 0.0, double fs = kFs)
{
    Sig s = makeSig ((int) std::lround (secs * fs));
    for (int i = 0; i < s.size(); ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) (amp * std::sin (2.0 * kPi * f * i / fs + phase));
    return s;
}

Sig noise (double amp, double secs, uint32_t seed = 1)
{
    std::mt19937 g (seed);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    Sig s = makeSig ((int) std::lround (secs * kFs));
    for (int i = 0; i < s.size(); ++i) { s.l[(size_t) i] = (float) amp * d (g); s.r[(size_t) i] = s.l[(size_t) i]; }
    return s;
}

Sig scaled (const Sig& a, float g) { Sig s = a; for (auto& x : s.l) x *= g; for (auto& x : s.r) x *= g; return s; }

Sig delayed (const Sig& a, int d)
{
    Sig s = makeSig (a.size());
    for (int i = 0; i < a.size(); ++i) { const int j = i - d; if (j >= 0 && j < a.size()) { s.l[(size_t) i] = a.l[(size_t) j]; s.r[(size_t) i] = a.r[(size_t) j]; } }
    return s;
}

Sig plus (const Sig& a, const Sig& b)
{
    Sig s = a;
    for (int i = 0; i < std::min (a.size(), b.size()); ++i) { s.l[(size_t) i] += b.l[(size_t) i]; s.r[(size_t) i] += b.r[(size_t) i]; }
    return s;
}

Sig concat (const Sig& a, const Sig& b)
{
    Sig s = a;
    s.l.insert (s.l.end(), b.l.begin(), b.l.end());
    s.r.insert (s.r.end(), b.r.begin(), b.r.end());
    return s;
}

struct FeedOpts
{
    int block = 512;
    bool hostValid = false, playing = false;
    int64_t hostStart = 0;
    float aGain = 1.0f, bGain = 1.0f;
    bool aInv = false, bInv = false, scEnabled = true;
};

void feed (AnalysisCore& core, const Sig& a, const Sig& b, const FeedOpts& o = {})
{
    const int n = std::min (a.size(), b.size());
    for (int start = 0; start < n; start += o.block)
    {
        const int m = std::min (o.block, n - start);
        BlockInfo bi;
        bi.n = m; bi.sampleRate = core.sampleRate(); bi.aBusEnabled = o.scEnabled;
        bi.hostValid = o.hostValid; bi.playing = o.playing; bi.hostPos = o.hostStart + start;
        bi.aGain = o.aGain; bi.bGain = o.bGain; bi.aInv = o.aInv; bi.bInv = o.bInv;
        core.process (bi, a.l.data() + start, a.r.data() + start, b.l.data() + start, b.r.data() + start);
    }
    core.publishNow();
}

std::unique_ptr<AnalysisCore> makeCore (const CoreConfig& cfg = {}, double fs = kFs, double rawSeconds = 30.0)
{
    auto c = std::make_unique<AnalysisCore>();
    c->setConfig (cfg);
    c->prepare (fs, rawSeconds);
    return c;
}

CoreConfig baseCfg (int order = 12, int window = 0, float avg = 0.5f)
{
    CoreConfig c;
    c.spectrum.fftOrder = order; c.spectrum.window = window; c.spectrum.averaging = avg;
    c.spectrum.octaveFraction = 3;
    return c;
}

int binOf (const SpectrumSnapshot& s, double hz) { return (int) std::lround (hz / s.binHz); }
double dbToLin (double db) { return std::pow (10.0, db / 20.0); }

// ------------------------------------------------------------------ tests
void testPassthroughAndBuses()
{
    std::cout << "\n[Passthrough, buses, FIFO]\n";
    ChouchouAnalyserAudioProcessor proc;
    juce::AudioProcessor::BusesLayout lay;
    lay.inputBuses.add (juce::AudioChannelSet::stereo());
    lay.inputBuses.add (juce::AudioChannelSet::stereo());
    lay.outputBuses.add (juce::AudioChannelSet::stereo());
    expect (proc.checkBusesLayoutSupported (lay), "stereo + stereo sidechain layout supported");
    proc.setBusesLayout (lay);
    proc.setRateAndBufferSizeDetails (kFs, 512);
    proc.prepareToPlay (kFs, 512);
    proc.stopWorker();
    expect (proc.getLatencySamples() == 0, "latency is 0");

    std::mt19937 g (7);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    bool exact = true;
    for (int bs : { 1, 7, 64, 100, 512, 1000, 4096, 16384, 20000 })
    {
        juce::AudioBuffer<float> buf (4, bs), ref (4, bs);
        for (int c = 0; c < 4; ++c) for (int i = 0; i < bs; ++i) buf.setSample (c, i, d (g));
        ref.makeCopyOf (buf);
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
        for (int c = 0; c < 4; ++c)
            if (std::memcmp (buf.getReadPointer (c), ref.getReadPointer (c), sizeof (float) * (size_t) bs) != 0) exact = false;
        proc.drainNow();
    }
    expect (exact, "bit-exact pass-through for block sizes 1..20000 (with sidechain)");

    // random block sizes
    bool exactRandom = true;
    std::mt19937 gs (11);
    for (int k = 0; k < 200; ++k)
    {
        const int bs = 1 + (int) (gs() % 5000);
        juce::AudioBuffer<float> buf (4, bs), ref (4, bs);
        for (int c = 0; c < 4; ++c) for (int i = 0; i < bs; ++i) buf.setSample (c, i, d (g));
        ref.makeCopyOf (buf);
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
        for (int c = 0; c < 2; ++c)
            if (std::memcmp (buf.getReadPointer (c), ref.getReadPointer (c), sizeof (float) * (size_t) bs) != 0) exactRandom = false;
        proc.drainNow();
    }
    expect (exactRandom, "bit-exact pass-through for 200 random block sizes");

    // sidechain status: enabled + active
    {
        juce::AudioBuffer<float> buf (4, 4800);
        for (int c = 0; c < 4; ++c) for (int i = 0; i < 4800; ++i) buf.setSample (c, i, 0.3f * (float) std::sin (0.05 * i));
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
        proc.drainNow();
        proc.core().publishNow();
        expect (proc.core().getSnapshot()->aStatus == 2, "sidechain enabled + signal -> A active");
        juce::AudioBuffer<float> sil (4, 4800);
        sil.clear();
        for (int k = 0; k < 15; ++k) { proc.processBlock (sil, midi); proc.drainNow(); }
        proc.core().publishNow();
        expect (proc.core().getSnapshot()->aStatus == 1, "sidechain enabled + silence -> 'no signal' (not 'disconnected')");
    }

    // sidechain disabled
    {
        ChouchouAnalyserAudioProcessor p2;
        juce::AudioProcessor::BusesLayout l2;
        l2.inputBuses.add (juce::AudioChannelSet::stereo());
        l2.inputBuses.add (juce::AudioChannelSet::disabled());
        l2.outputBuses.add (juce::AudioChannelSet::stereo());
        expect (p2.checkBusesLayoutSupported (l2), "sidechain disabled layout supported");
        p2.setBusesLayout (l2);
        p2.setRateAndBufferSizeDetails (kFs, 512);
        p2.prepareToPlay (kFs, 512);
        p2.stopWorker();
        juce::AudioBuffer<float> buf (2, 1024), ref (2, 1024);
        for (int c = 0; c < 2; ++c) for (int i = 0; i < 1024; ++i) buf.setSample (c, i, d (g));
        ref.makeCopyOf (buf);
        juce::MidiBuffer midi;
        p2.processBlock (buf, midi);
        p2.drainNow(); p2.core().publishNow();
        bool same = std::memcmp (buf.getReadPointer (0), ref.getReadPointer (0), 4096) == 0;
        expect (same, "pass-through bit-exact without sidechain");
        expect (p2.core().getSnapshot()->aStatus == 0, "sidechain bus disabled -> status 'disabled'");
    }

    // Pro Tools / AAX Key Input is mono and sits after the main stereo bus
    {
        ChouchouAnalyserAudioProcessor pSc;
        expect (pSc.getBus (true, 1) != nullptr && pSc.getBus (true, 1)->getDefaultLayout() == juce::AudioChannelSet::mono(),
                "default sidechain layout is mono (AAX / Pro Tools Key Input)");
        juce::AudioProcessor::BusesLayout lSc;
        lSc.inputBuses.add (juce::AudioChannelSet::stereo());
        lSc.inputBuses.add (juce::AudioChannelSet::mono());
        lSc.outputBuses.add (juce::AudioChannelSet::stereo());
        expect (pSc.checkBusesLayoutSupported (lSc), "stereo main + mono sidechain layout supported");
        pSc.setBusesLayout (lSc);
        pSc.setRateAndBufferSizeDetails (kFs, 512);
        pSc.prepareToPlay (kFs, 512);
        pSc.stopWorker();
        juce::AudioBuffer<float> buf (3, 4800);
        for (int i = 0; i < 4800; ++i)
        {
            buf.setSample (0, i, 0.11f);
            buf.setSample (1, i, -0.11f);
            buf.setSample (2, i, 0.4f * (float) std::sin (0.07 * i));
        }
        juce::MidiBuffer midi;
        pSc.processBlock (buf, midi);
        pSc.drainNow();
        pSc.core().publishNow();
        expect (pSc.core().getSnapshot()->aStatus == 2, "mono Key Input with signal -> A active");
        PeakPyramid::Result r;
        pSc.core().queryWave (gA, chL, pSc.core().writePosition() - 4800, pSc.core().writePosition(), 8, r);
        float mx = 0; for (auto v : r.mx) mx = std::max (mx, v);
        expect (mx > 0.3f, "mono sidechain audio is captured on A");
        pSc.core().queryWave (gA, chR, pSc.core().writePosition() - 4800, pSc.core().writePosition(), 8, r);
        float mxR = 0; for (auto v : r.mx) mxR = std::max (mxR, v);
        expect (mxR > 0.3f, "mono sidechain is copied to A right");
    }

    // mono layout
    {
        ChouchouAnalyserAudioProcessor p3;
        juce::AudioProcessor::BusesLayout l3;
        l3.inputBuses.add (juce::AudioChannelSet::mono());
        l3.inputBuses.add (juce::AudioChannelSet::disabled());
        l3.outputBuses.add (juce::AudioChannelSet::mono());
        expect (p3.checkBusesLayoutSupported (l3), "mono layout supported");
    }

    // FIFO overflow
    {
        ChouchouAnalyserAudioProcessor p4;
        p4.setRateAndBufferSizeDetails (kFs, 16384);
        p4.prepareToPlay (kFs, 16384);
        p4.stopWorker();
        juce::AudioBuffer<float> buf (2, 16384);
        buf.clear();
        juce::MidiBuffer midi;
        for (int k = 0; k < 12; ++k) p4.processBlock (buf, midi);   // 196608 frames > FIFO capacity, no consumer
        expect (p4.overflowCount() > 0, "FIFO overflow is counted when the worker lags");
        p4.drainNow();
        p4.processBlock (buf, midi);
        p4.drainNow();
        expect (true, "FIFO recovers after overflow, no deadlock");
    }
}

void testMeters()
{
    std::cout << "\n[Meters]\n";
    {
        auto core = makeCore();
        auto s = sine (1000.0, 0.5, 2.0);
        feed (*core, s, s);
        const auto snap = core->getSnapshot();
        expectNear (snap->b.samplePeak[0], 0.5, 0.001, "sample peak of a 0.5 sine");
        expectNear (snap->b.rmsWin[0], 0.5 / std::sqrt (2.0), 0.002, "RMS of a 0.5 sine");
        expectNear (snap->b.dc[0], 0.0, 0.001, "DC of a sine is ~0");
        expectNear (snap->b.crest[0], 3.01, 0.1, "crest factor of a sine (dB)");
        expectNear (snap->a.samplePeak[1], 0.5, 0.001, "per-channel peak (A right)");
    }
    {
        auto core = makeCore();
        Sig dc = makeSig (48000);
        for (auto& x : dc.l) x = 0.25f;
        for (auto& x : dc.r) x = -0.1f;
        feed (*core, dc, dc);
        const auto snap = core->getSnapshot();
        expectNear (snap->b.dc[0], 0.25, 1e-4, "DC offset left");
        expectNear (snap->b.dc[1], -0.1, 1e-4, "DC offset right (per channel)");
    }
    {
        auto core = makeCore();
        Sig s = makeSig (48000);
        for (int i = 0; i < s.size(); ++i) s.l[(size_t) i] = s.r[(size_t) i] = (float) std::sin (kPi * i / 2.0 + kPi / 4.0);
        feed (*core, s, s);
        const auto snap = core->getSnapshot();
        expectNear (snap->b.samplePeak[0], 0.7071, 0.001, "inter-sample case: sample peak 0.707");
        const double tp = ampToDb (snap->b.truePeak[0]);
        expect (tp > -0.5 && tp < 0.4, "true peak recovers the inter-sample peak (~0 dBTP): " + std::to_string (tp));
    }
    {
        auto core = makeCore();
        auto s = sine (1000.0, dbToLin (-23.0), 10.0);
        feed (*core, s, s);
        const auto snap = core->getSnapshot();
        expectNear (snap->b.loud.integrated, -23.0, 0.15, "integrated LUFS of a -23 dBFS 1 kHz stereo sine");
        expectNear (snap->b.loud.momentary, -23.0, 0.15, "momentary LUFS");
        expectNear (snap->b.loud.shortTerm, -23.0, 0.15, "short-term LUFS");
        expectNear (snap->b.loud.lra, 0.0, 0.2, "LRA of a steady tone is 0");
        expectNear (snap->b.plr, 0.0, 0.5, "PLR of a sine (true peak vs integrated)");
    }
    {
        auto core = makeCore();
        auto s = concat (sine (1000.0, dbToLin (-30.0), 10.0), sine (1000.0, dbToLin (-20.0), 10.0));
        feed (*core, s, s);
        expectNear (core->getSnapshot()->b.loud.lra, 10.0, 1.0, "LRA of -30 / -20 dB halves = 10 LU");
    }
    {
        auto core = makeCore();
        auto a = sine (1000.0, 0.3, 6.0);
        feed (*core, a, scaled (a, 0.5f));
        const auto snap = core->getSnapshot();
        expectNear (snap->loudDiffIntegrated, -6.02, 0.1, "integrated loudness difference B-A = -6.02 LU");
        expectNear (snap->loudDiffMomentary, -6.02, 0.1, "momentary loudness difference");
    }
    {   // correlation / polarity
        auto core = makeCore();
        auto a = noise (0.3, 3.0, 3);
        feed (*core, a, a);
        expectNear (core->getSnapshot()->corrRaw, 1.0, 0.01, "correlation A==B is +1");
        auto core2 = makeCore();
        feed (*core2, a, scaled (a, -1.0f));
        expectNear (core2->getSnapshot()->corrRaw, -1.0, 0.01, "correlation of inverted B is -1");
        expect (core2->getSnapshot()->polarityInverted, "polarity inversion detected");
        auto core3 = makeCore();
        feed (*core3, a, noise (0.3, 3.0, 99));
        expect (std::abs (core3->getSnapshot()->corrRaw) < 0.1, "uncorrelated noise correlation ~0");
    }
    {   // trims and polarity are applied to the analysis streams
        auto core = makeCore();
        auto s = sine (1000.0, 0.5, 1.0);
        FeedOpts o; o.bGain = 0.5f; o.aInv = true;
        feed (*core, s, s, o);
        const auto snap = core->getSnapshot();
        expectNear (snap->b.samplePeak[0], 0.25, 0.001, "B trim applied to the analysis stream");
        expectNear (snap->corrRaw, -1.0, 0.01, "A polarity invert applied");
    }
}

void testSpectrum()
{
    std::cout << "\n[Spectrum / FFT]\n";
    const double fBin = 85.0 * kFs / 4096.0;   // bin-centred
    {
        auto core = makeCore (baseCfg (12, 0, 0.5f));
        auto s = sine (fBin, 1.0, 2.0);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        const int k = binOf (*sp, fBin);
        expectNear (sp->dbB[(size_t) k], 0.0, 0.05, "full-scale sine reads 0 dBFS (Hann, coherent gain compensated)");
        expectNear (sp->dbA[(size_t) k], 0.0, 0.05, "A and B use the same normalisation");
        expectNear (sp->dbDelta[(size_t) k], 0.0, 0.01, "A == B gives delta 0 dB");
    }
    for (int w = 0; w < 5; ++w)
    {
        auto core = makeCore (baseCfg (12, w, 0.5f));
        auto s = sine (fBin, 0.5, 2.0);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        const int k = binOf (*sp, fBin);
        expectNear (sp->dbB[(size_t) k], -6.02, 0.1, "window " + std::to_string (w) + ": -6.02 dBFS sine amplitude");
    }
    {   // flat-top accuracy off-bin
        auto core = makeCore (baseCfg (13, 3, 0.5f));
        auto s = sine (1000.0, 0.5, 2.0);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        float best = -300; for (float v : sp->dbB) best = std::max (best, v);
        expectNear (best, -6.02, 0.2, "flat-top window: off-bin sine within 0.2 dB");
    }
    {   // interpolated peak
        auto core = makeCore (baseCfg (12, 0, 0.5f));
        auto s = sine (1000.0, 0.5, 2.0);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        expect (! sp->peaksB.empty(), "peak list is not empty");
        if (! sp->peaksB.empty())
        {
            expectNear (sp->peaksB[0].freq, 1000.0, 1.0, "parabolic peak interpolation between bins (Hz)");
            expectNear (sp->peaksB[0].db, -6.02, 0.5, "interpolated peak level");
        }
    }
    {   // power / PSD
        auto cfg = baseCfg (12, 0, 0.5f); cfg.spectrum.normMode = 1;
        auto core = makeCore (cfg);
        auto s = sine (fBin, 1.0, 2.0);
        feed (*core, s, s);
        auto sp = core->getSnapshot()->spectrum;
        expectNear (sp->dbB[(size_t) binOf (*sp, fBin)], -3.01, 0.06, "power mode: full-scale sine = -3.01 dB (mean square)");
        auto cfg2 = baseCfg (12, 0, 0.9f); cfg2.spectrum.normMode = 2;
        auto core2 = makeCore (cfg2);
        auto wn = noise (0.3, 4.0, 77);      // uniform +-0.3: variance 0.03 -> one-sided PSD = 2 sigma^2 / fs
        feed (*core2, wn, wn);
        sp = core2->getSnapshot()->spectrum;
        double acc = 0; int cnt = 0;
        for (int k = binOf (*sp, 500.0); k < binOf (*sp, 15000.0); ++k) { acc += std::pow (10.0, sp->dbB[(size_t) k] / 10.0); ++cnt; }
        expectNear (10.0 * std::log10 (acc / cnt), 10.0 * std::log10 (2.0 * 0.03 / kFs), 0.3, "PSD mode: white noise reads 2 sigma^2 / fs (dB/Hz)");
        auto core2b = makeCore (cfg2);
        feed (*core2b, s, s);
        sp = core2b->getSnapshot()->spectrum;
        const double enbw = kFs * 1536.0 / (2048.0 * 2048.0);   // Hann, N = 4096: sum w = 2048, sum w^2 = 1536
        expectNear (sp->dbB[(size_t) binOf (*sp, fBin)], 10.0 * std::log10 (0.5 / enbw), 0.1, "PSD mode: a sine line reads A^2 / (2 ENBW)");
    }
    for (int zp : { 2, 4 })
    {
        auto cfg = baseCfg (12, 0, 0.5f); cfg.spectrum.zeroPad = zp;
        auto core = makeCore (cfg);
        auto s = sine (fBin, 1.0, 2.0);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        expect (sp->nbins == 4096 * zp / 2 + 1, "zero padding x" + std::to_string (zp) + " increases the bin density");
        expectNear (sp->binHz, kFs / (4096.0 * zp), 1e-6, "zero padding x" + std::to_string (zp) + ": bin spacing");
        float best = -300; for (float v : sp->dbB) best = std::max (best, v);
        expectNear (best, 0.0, 0.05, "zero padding x" + std::to_string (zp) + ": amplitude unchanged");
    }
    {   // delta = applied gain
        auto cfg = baseCfg (12, 0, 0.9f);
        auto core = makeCore (cfg);
        auto a = noise (0.3, 2.0, 5);
        feed (*core, a, scaled (a, 0.5f));
        const auto sp = core->getSnapshot()->spectrum;
        double maxErr = 0;
        for (int k = binOf (*sp, 100.0); k < binOf (*sp, 10000.0); ++k) maxErr = std::max (maxErr, std::abs ((double) sp->dbDelta[(size_t) k] + 6.0206));
        expectNear (maxErr, 0.0, 0.01, "B = 0.5 A gives delta -6.02 dB on every bin");
        auto core2 = makeCore (cfg);
        feed (*core2, a, a);
        const auto sp2 = core2->getSnapshot()->spectrum;
        double mx = 0; for (float v : sp2->dbDelta) mx = std::max (mx, (double) std::abs (v));
        expectNear (mx, 0.0, 1e-4, "null test: A == B gives delta 0 on all bins");
        auto core3 = makeCore (cfg);
        feed (*core3, a, scaled (a, -1.0f));
        const auto sp3 = core3->getSnapshot()->spectrum;
        double mx3 = 0; for (int k = 1; k < sp3->nbins; ++k) mx3 = std::max (mx3, (double) std::abs (sp3->dbDelta[(size_t) k]));
        expectNear (mx3, 0.0, 1e-4, "inversion has delta 0 dB in magnitude (phase shows the difference)");
    }
    {   // noise floor compensation
        auto cfgOff = baseCfg (12, 0, 0.5f); cfgOff.spectrum.noiseFloorDb = -190.0f;
        auto cfgOn = baseCfg (12, 0, 0.5f); cfgOn.spectrum.noiseFloorDb = -90.0f;
        auto a = sine (1000.0, 0.5, 2.0);
        auto b = plus (a, sine (5000.0, 0.1, 2.0));
        auto c1 = makeCore (cfgOff); feed (*c1, a, b);
        auto c2 = makeCore (cfgOn);  feed (*c2, a, b);
        const auto s1 = c1->getSnapshot()->spectrum, s2 = c2->getSnapshot()->spectrum;
        const int k = binOf (*s1, 5000.0);
        expect (s1->dbDelta[(size_t) k] > 40.0f, "without compensation the delta explodes where A has no energy: " + std::to_string (s1->dbDelta[(size_t) k]));
        expectNear (s2->dbDelta[(size_t) k], 0.0, 0.01, "noise floor compensation bounds the delta");
        const float freeBand = s2->dbDelta[(size_t) binOf (*s2, 1000.0)];
        expectNear (freeBand, 0.0, 0.1, "compensation does not alter bins well above the floor");
    }
    {   // octave bands
        auto s = sine (fBin, 0.5, 2.0);
        for (int n : { 1, 3, 6 })
        {
            auto cfg = baseCfg (13, 0, 0.5f); cfg.spectrum.octaveFraction = n;
            auto core = makeCore (cfg);
            feed (*core, s, s);
            const auto sp = core->getSnapshot()->spectrum;
            int best = 0;
            for (size_t i = 0; i < sp->octCentres.size(); ++i) if (sp->octB[i] > sp->octB[(size_t) best]) best = (int) i;
            expectNear (sp->octCentres[(size_t) best], 1000.0, 1.0, "1/" + std::to_string (n) + " octave: strongest band is the 1 kHz band");
            expectNear (sp->octB[(size_t) best], -6.02, 0.3, "1/" + std::to_string (n) + " octave band level of a -6 dBFS sine");
            if (best > 0 && best + 1 < (int) sp->octB.size())
                expect (sp->octB[(size_t) best - 1] < sp->octB[(size_t) best] - 20.0f && sp->octB[(size_t) best + 1] < sp->octB[(size_t) best] - 20.0f,
                        "1/" + std::to_string (n) + " octave: neighbouring bands are >20 dB lower");
        }
        auto cfg = baseCfg (15, 0, 0.5f); cfg.spectrum.octaveFraction = 12;
        auto core = makeCore (cfg);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        int best = 0;
        for (size_t i = 0; i < sp->octCentres.size(); ++i) if (sp->octB[i] > sp->octB[(size_t) best]) best = (int) i;
        expectNear (sp->octB[(size_t) best], -6.02, 0.4, "1/12 octave band level (high resolution FFT)");
    }
    {   // peaks list
        auto core = makeCore (baseCfg (13, 0, 0.5f));
        auto s = plus (sine (500.0, 0.5, 2.0), sine (3000.0, 0.2, 2.0));
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        expect (sp->peaksB.size() >= 2, "two sines give two peaks");
        if (sp->peaksB.size() >= 2)
        {
            expectNear (sp->peaksB[0].freq, 500.0, 1.0, "strongest peak frequency");
            expectNear (sp->peaksB[1].freq, 3000.0, 1.5, "second peak frequency");
        }
    }
    {   // harmonics / THD
        auto cfg = baseCfg (14, 0, 0.5f); cfg.spectrum.zeroPad = 2;
        auto core = makeCore (cfg);
        auto s = plus (plus (sine (440.0, 0.5, 2.0), sine (880.0, 0.05, 2.0)), sine (1320.0, 0.025, 2.0));
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        expectNear (sp->harmB.f0, 440.0, 1.0, "fundamental detected");
        expectNear (sp->harmB.thdPercent, 100.0 * std::sqrt (0.05 * 0.05 + 0.025 * 0.025) / 0.5, 0.5, "THD (%) of a known harmonic signal");
        expectNear (sp->harmB.relDb[1], -20.0, 0.5, "second harmonic level relative to H1 (dB)");
        expectNear (sp->harmB.relDb[2], -26.02, 0.6, "third harmonic level relative to H1 (dB)");
        expectNear (sp->harmA.f0, 440.0, 1.0, "harmonics are measured for A as well");
    }
    {   // statistics
        auto core = makeCore (baseCfg (13, 0, 0.5f));
        auto s = sine (2000.0, 0.5, 2.0);
        feed (*core, s, s);
        const auto st = core->getSnapshot()->spectrum->statsB;
        expectNear (st.centroid, 2000.0, 20.0, "spectral centroid of a sine");
        expectNear (st.rolloff, 2000.0, 40.0, "spectral roll-off of a sine");
        expect (st.flatness < 0.01f, "flatness of a sine is ~0");
        auto core2 = makeCore (baseCfg (12, 0, 0.9f));
        auto n = noise (0.3, 3.0, 4);
        feed (*core2, n, n);
        const auto sn = core2->getSnapshot()->spectrum->statsB;
        expect (sn.flatness > 0.6f, "flatness of white noise is high: " + std::to_string (sn.flatness));
        expectNear (sn.slope, 0.0, 1.0, "slope of white noise ~0 dB/oct");
        expectNear (sn.centroid, 12000.0, 1500.0, "centroid of white noise ~ fs/4");
        // pink noise (Paul Kellet filter)
        Sig p = makeSig (3 * 48000);
        std::mt19937 g (21); std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
        for (int i = 0; i < p.size(); ++i)
        {
            const float w = d (g);
            b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f; b2 = 0.96900f * b2 + w * 0.1538520f;
            b3 = 0.86650f * b3 + w * 0.3104856f; b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
            const float pk = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f) * 0.05f; b6 = w * 0.115926f;
            p.l[(size_t) i] = p.r[(size_t) i] = pk;
        }
        auto core3 = makeCore (baseCfg (13, 0, 0.9f));
        feed (*core3, p, p);
        expectNear (core3->getSnapshot()->spectrum->statsB.slope, -3.0, 0.8, "pink noise slope ~ -3 dB/oct");
        // flux: steady vs changing signal
        const auto maxFlux = [] (AnalysisCore& c) { std::vector<float> d, f; std::vector<int64_t> p; c.copySpectrogram (1, 400, d, p, &f); float m = 0; for (size_t i = 2; i < f.size(); ++i) m = std::max (m, f[i]); return m; };
        auto core4 = makeCore (baseCfg (11, 0, 0.0f));
        auto steady = sine (1000.0, 0.5, 1.0);
        feed (*core4, steady, steady);
        const float fluxSteady = maxFlux (*core4);
        auto changed = concat (sine (1000.0, 0.5, 0.5), sine (3000.0, 0.5, 0.5));
        auto core5 = makeCore (baseCfg (11, 0, 0.0f));
        feed (*core5, changed, changed);
        const float fluxChanged = maxFlux (*core5);
        expect (fluxChanged > fluxSteady + 0.2f, "spectral flux rises when the spectrum changes: " + std::to_string (fluxSteady) + " -> " + std::to_string (fluxChanged));
    }
    {   // same window / FFT size / normalisation for A and B
        auto core = makeCore (baseCfg (12, 2, 0.5f));
        auto s = sine (fBin, 0.5, 1.0);
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        bool same = true;
        for (int k = 0; k < sp->nbins; ++k) if (sp->dbA[(size_t) k] != sp->dbB[(size_t) k]) same = false;
        expect (same, "identical inputs give identical A and B curves (same window, size, normalisation)");
    }
    {   // average / maximum / peak hold
        auto cfg = baseCfg (12, 0, 0.0f); cfg.spectrum.avgSeconds = 0.2f; cfg.spectrum.peakDecay = 5.0f;
        auto core = makeCore (cfg);
        auto s = concat (sine (fBin, 0.5, 1.0), sine (fBin, 0.05, 2.0));
        feed (*core, s, s);
        const auto sp = core->getSnapshot()->spectrum;
        const int k = binOf (*sp, fBin);
        expectNear (sp->dbB[(size_t) k], -26.02, 0.1, "current spectrum follows the new level");
        expectNear (sp->maxB[(size_t) k], -6.02, 0.1, "maximum spectrum keeps the loudest level");
        expectNear (sp->avgB[(size_t) k], -26.02, 1.0, "average spectrum converges to the new level");
        expect (sp->peakB[(size_t) k] > sp->dbB[(size_t) k] + 3.0f, "peak hold decays slowly");
        core->resetMaxSpectrum();
        feed (*core, sine (fBin, 0.05, 0.2), sine (fBin, 0.05, 0.2));
        expect (core->getSnapshot()->spectrum->maxB[(size_t) k] < -20.0f, "maximum spectrum can be reset");
    }
}

double lowpassMagnitude (double a, double f)
{
    const std::complex<double> z = std::polar (1.0, 2.0 * kPi * f / kFs);
    return std::abs (a / (1.0 - (1.0 - a) / z));
}
double lowpassPhase (double a, double f)
{
    const std::complex<double> z = std::polar (1.0, 2.0 * kPi * f / kFs);
    return std::arg (a / (1.0 - (1.0 - a) / z));
}

void testTransfer()
{
    std::cout << "\n[Transfer function / phase / coherence]\n";
    {   // linear low-pass
        const double a = 1.0 - std::exp (-2.0 * kPi * 2000.0 / kFs);
        auto in = noise (0.3, 6.0, 8);
        Sig out = makeSig (in.size());
        double y = 0.0;
        for (int i = 0; i < in.size(); ++i) { y += a * (in.l[(size_t) i] - y); out.l[(size_t) i] = out.r[(size_t) i] = (float) y; }
        auto cfg = baseCfg (12, 0, 0.5f);
        auto core = makeCore (cfg);
        feed (*core, in, out);
        const auto sp = core->getSnapshot()->spectrum;
        for (double f : { 200.0, 1000.0, 2000.0, 4000.0, 8000.0 })
        {
            const int k = binOf (*sp, f);
            const double fr = k * sp->binHz;
            expectNear (sp->tfMagDb[(size_t) k], 20.0 * std::log10 (lowpassMagnitude (a, fr)), 0.6, "transfer magnitude of a low-pass at " + std::to_string ((int) f) + " Hz");
            expectNear (sp->tfPhase[(size_t) k], lowpassPhase (a, fr), 0.12, "transfer phase of a low-pass at " + std::to_string ((int) f) + " Hz");
            expect (sp->coherence[(size_t) k] > 0.9f, "coherence is high for a linear system at " + std::to_string ((int) f) + " Hz");
        }
        expect (sp->coherenceMean > 0.9f, "mean coherence of a linear system");
    }
    {   // pure delay
        const int D = 137;
        auto in = noise (0.3, 6.0, 9);
        auto out = delayed (in, D);
        auto core = makeCore (baseCfg (12, 0, 0.5f));
        feed (*core, in, out);
        const auto sp = core->getSnapshot()->spectrum;
        double sum = 0; int cnt = 0;
        for (int k = binOf (*sp, 500.0); k < binOf (*sp, 15000.0); ++k) { sum += sp->tfGroupDelay[(size_t) k]; ++cnt; }
        expectNear (sum / cnt * kFs, (double) D, 2.0, "group delay of a 137-sample delay (samples)");
        const int k0 = binOf (*sp, 1000.0);
        const double w = 2.0 * kPi * k0 * sp->binHz / kFs;
        const double expectedPhase = std::remainder (-w * D, 2.0 * kPi);
        expectNear (std::remainder (sp->tfPhase[(size_t) k0] - expectedPhase, 2.0 * kPi), 0.0, 0.1, "phase difference of a delay at 1 kHz");
        // unwrapped phase is a straight line with slope -D
        const int ka = binOf (*sp, 2000.0), kb = binOf (*sp, 12000.0);
        const double slope = (sp->tfPhaseUnwrapped[(size_t) kb] - sp->tfPhaseUnwrapped[(size_t) ka]) / (2.0 * kPi * (kb - ka) * sp->binHz / kFs);
        expectNear (slope, -(double) D, 2.0, "unwrapped phase slope equals -delay");
        expect (sp->coherenceMean > 0.9f, "delay: coherence ~1");
    }
    {   // uncorrelated
        auto core = makeCore (baseCfg (12, 0, 0.5f));
        feed (*core, noise (0.3, 6.0, 12), noise (0.3, 6.0, 13));
        expect (core->getSnapshot()->spectrum->coherenceMean < 0.3f, "independent noise gives low coherence: " + std::to_string (core->getSnapshot()->spectrum->coherenceMean));
    }
    {   // non linear process lowers coherence
        auto in = noise (0.6, 6.0, 14);
        Sig out = in;
        for (auto& x : out.l) x = std::tanh (6.0f * x);
        auto core = makeCore (baseCfg (12, 0, 0.5f));
        feed (*core, in, out);
        const float mean = core->getSnapshot()->spectrum->coherenceMean;
        expect (mean < 0.995f, "saturation reduces coherence below the linear case: " + std::to_string (mean));
    }
    {   // L/R phase difference
        Sig in = makeSig (96000);
        const double f = 100.0 * kFs / 4096.0;
        for (int i = 0; i < in.size(); ++i) { in.l[(size_t) i] = (float) (0.5 * std::sin (2.0 * kPi * f * i / kFs)); in.r[(size_t) i] = (float) (0.5 * std::sin (2.0 * kPi * f * i / kFs - kPi / 2.0)); }
        auto core = makeCore (baseCfg (12, 0, 0.5f));
        feed (*core, in, sine (f, 0.5, 2.0));
        const auto sp = core->getSnapshot()->spectrum;
        const int k = binOf (*sp, f);
        expectNear (std::abs (sp->lrPhaseA[(size_t) k]), kPi / 2.0, 0.05, "L/R phase difference of A (90 degrees)");
        expectNear (sp->lrPhaseB[(size_t) k], 0.0, 0.05, "L/R phase difference of identical channels = 0");
    }
}

void testAlignment()
{
    std::cout << "\n[Alignment / null test]\n";
    const int D = 137;
    auto a = noise (0.3, 4.0, 31);
    {
        auto core = makeCore();
        feed (*core, a, delayed (a, D));
        const auto est = core->estimateAlignment (false);
        expect (est.lag == D, "auto alignment finds a delay of +137 samples (" + std::to_string (est.lag) + ")");
        expect (est.confidence > 0.95f, "alignment confidence is high: " + std::to_string (est.confidence));
    }
    {
        auto core = makeCore();
        feed (*core, a, delayed (a, 0));
        const auto est0 = core->estimateAlignment (false);
        expect (est0.lag == 0, "no delay: lag 0");
        auto core2 = makeCore();
        feed (*core2, delayed (a, 90), a);
        const auto est = core2->estimateAlignment (false);
        expect (est.lag == -90, "B earlier than A gives a negative lag (" + std::to_string (est.lag) + ")");
    }
    {   // inverted polarity still finds the lag (negative confidence)
        auto core = makeCore();
        feed (*core, a, scaled (delayed (a, D), -1.0f));
        const auto est = core->estimateAlignment (false);
        expect (est.lag == D && est.confidence < -0.9f, "inverted B: lag found, confidence negative");
    }
    {   // raw delta vs aligned delta, both kept
        auto core = makeCore();
        feed (*core, a, delayed (a, D));
        core->estimateAlignment (true);
        expect (core->getAlignOffset() == D, "estimate can be applied as the offset");
        const auto a2 = noise (0.3, 8.0, 33);
        feed (*core, a2, delayed (a2, D));
        const auto snap = core->getSnapshot();
        expect (snap->nullRawDb > -20.0f, "raw delta keeps the real time offset (large): " + std::to_string (snap->nullRawDb));
        expect (snap->nullAlignedDb < snap->nullRawDb - 10.0f, "aligned delta is much smaller than the raw delta: " + std::to_string (snap->nullAlignedDb));
        expect (snap->alignOffset == D, "snapshot reports the alignment offset in samples");
    }
    {   // null test with exact alignment (offset set from the start)
        auto core = makeCore();
        core->setAlignOffset (D);
        feed (*core, a, delayed (a, D));
        const auto snap = core->getSnapshot();
        // the first D samples of B are silent while the delayed A is not yet present; discount with a long signal
        expect (snap->nullAlignedDb < -60.0f, "null test after alignment: delta < -60 dB below A: " + std::to_string (snap->nullAlignedDb));
        expect (snap->nullRawDb > -15.0f, "null test before alignment: delta is large");
    }
    {   // A == B
        auto core = makeCore();
        feed (*core, a, a);
        expect (core->getSnapshot()->nullRawDb < -120.0f, "A == B: null depth below -120 dB");
    }
    {   // inverted polarity fixed with the invert switch
        auto core = makeCore();
        FeedOpts o; o.bInv = true;
        feed (*core, a, scaled (a, -1.0f), o);
        expect (core->getSnapshot()->nullRawDb < -120.0f, "B polarity invert cancels an inverted B (null)");
    }
    {   // auto mode and lock
        auto core = makeCore();
        core->setAlignAuto (true);
        feed (*core, a, delayed (a, D));
        feed (*core, a, delayed (a, D));
        expect (core->getAlignOffset() == D, "continuous auto alignment converges to the delay (" + std::to_string (core->getAlignOffset()) + ")");
        core->setAlignLock (true);
        auto n2 = noise (0.3, 4.0, 34);
        feed (*core, n2, delayed (n2, 50));
        expect (core->getAlignOffset() == D, "alignment lock keeps the offset when the signal changes");
        core->setAlignLock (false);
        feed (*core, n2, delayed (n2, 50));
        expect (core->getAlignOffset() == 50, "unlocked auto alignment follows again (" + std::to_string (core->getAlignOffset()) + ")");
    }
    {   // segment stats on the raw ring
        auto core = makeCore();
        core->setAlignOffset (D);
        feed (*core, a, delayed (a, D));
        const auto seg = core->segmentStats (24000, 96000);
        expect (seg.valid && seg.samples == 72001, "segment statistics cover the selected samples");
        expect (seg.nullRawDb > -15.0f && seg.nullAlignedDb < -60.0f, "segment null test: raw vs aligned");
        expectNear (seg.corrAligned, 1.0, 0.05, "segment correlation after alignment is ~1");
        expect (std::abs (seg.corr) < 0.2f, "segment correlation before alignment is low for a delayed noise");
        expectNear (seg.a.peak[0], 0.3, 0.02, "segment peak of A");
    }
    {   // spectrum can use the aligned streams
        auto cfg = baseCfg (12, 0, 0.5f); cfg.useAligned = true;
        auto core = makeCore (cfg);
        core->setAlignOffset (D);
        feed (*core, a, delayed (a, D));
        const auto sp = core->getSnapshot()->spectrum;
        double mean = 0; int cnt = 0;
        for (int k = binOf (*sp, 500.0); k < binOf (*sp, 15000.0); ++k) { mean += sp->tfGroupDelay[(size_t) k]; ++cnt; }
        expectNear (mean / cnt * kFs, 0.0, 2.0, "aligned transfer function has ~0 group delay");
        expect (sp->coherenceMean > 0.9f, "aligned transfer function coherence");
    }
}

void testDetectors()
{
    std::cout << "\n[Clipping / transients / silence / zero crossings]\n";
    {   // clipping runs at known positions
        auto core = makeCore();
        Sig a = sine (440.0, 0.3, 1.0), b = sine (440.0, 0.3, 1.0);
        for (int i = 0; i < 10; ++i) { b.l[(size_t) (10000 + i)] = 1.0f; b.r[(size_t) (10000 + i)] = 0.1f; }
        b.l[20000] = 1.0f; b.l[20001] = 1.0f;                         // too short: not a clip
        for (int i = 0; i < 5; ++i) b.r[(size_t) (30000 + i)] = -1.0f; // right channel only
        feed (*core, a, b);
        const auto ev = core->getEvents (0, 100000);
        int clipsA = 0, clipsB = 0;
        bool first = false, second = false, none20k = true;
        for (const auto& e : ev)
        {
            if (e.type != (int) EventType::Clip) continue;
            if (e.stream == 0) ++clipsA; else ++clipsB;
            if (e.stream == 1 && e.start == 10000 && e.end == 10009) first = true;
            if (e.stream == 1 && e.start == 30000 && e.end == 30004) second = true;
            if (e.start >= 19999 && e.start <= 20001) none20k = false;
        }
        expect (clipsA == 0, "A has no clipping");
        expect (clipsB == 2, "B has exactly the two clipped runs: " + std::to_string (clipsB));
        expect (first && second, "clip positions are exact (start/end samples)");
        expect (none20k, "runs shorter than the minimum are ignored");
        expect (core->getSnapshot()->clipCount[1] == 2 && core->getSnapshot()->clipCount[0] == 0, "snapshot counts clips per stream");
        const auto seg = core->segmentStats (9000, 11000);
        expect (seg.clips[1] == 1 && seg.clips[0] == 0, "segment statistics count clips inside the segment");
    }
    {   // clip threshold
        CoreConfig cfg; cfg.detectors.clipThresholdDb = -3.0f; cfg.detectors.clipMinRun = 2;
        auto core = makeCore (cfg);
        Sig s = makeSig (20000);
        for (int i = 0; i < 4; ++i) s.l[(size_t) (5000 + i)] = 0.8f;
        feed (*core, s, s);
        int n = 0; for (const auto& e : core->getEvents (0, 100000)) if (e.type == (int) EventType::Clip && e.stream == 1) ++n;
        expect (n == 1, "clip threshold is adjustable (-3 dBFS)");
    }
    {   // transient
        auto core = makeCore();
        Sig bed = noise (0.0003, 1.0, 41);
        Sig burst = noise (0.5, 0.3, 42);
        auto s = concat (bed, burst);
        feed (*core, s, s);
        int count = 0; int64_t at = -1;
        for (const auto& e : core->getEvents (0, 200000)) if (e.type == (int) EventType::Transient && e.stream == 1) { ++count; at = e.start; }
        expect (count == 1, "one transient detected: " + std::to_string (count));
        expect (at >= 48000 - 256 && at <= 48000 + 768, "transient position within a frame of the onset: " + std::to_string (at));
    }
    {   // silence
        auto core = makeCore();
        auto s = concat (concat (sine (440.0, 0.3, 1.0), makeSig (24000)), sine (440.0, 0.3, 0.5));
        feed (*core, s, s);
        int count = 0; Event found;
        for (const auto& e : core->getEvents (0, 200000)) if (e.type == (int) EventType::Silence && e.stream == 1) { ++count; found = e; }
        expect (count == 1, "one silence detected: " + std::to_string (count));
        expect (found.start >= 48000 && found.start <= 48000 + 512, "silence start position: " + std::to_string (found.start));
        expect (found.end >= 72000 - 512 && found.end <= 72000 + 256, "silence end position: " + std::to_string (found.end));
        // minimum duration respected
        auto core2 = makeCore();
        auto s2 = concat (concat (sine (440.0, 0.3, 1.0), makeSig (2400)), sine (440.0, 0.3, 0.5));   // 50 ms gap
        feed (*core2, s2, s2);
        int c2 = 0; for (const auto& e : core2->getEvents (0, 200000)) if (e.type == (int) EventType::Silence) ++c2;
        expect (c2 == 0, "gaps shorter than the minimum silence duration are ignored");
    }
    {   // zero crossings
        auto core = makeCore();
        auto s = sine (1000.0, 0.5, 1.0, 0.3);
        feed (*core, s, s);
        const auto z = core->getZcr (0, 100000);
        expect (! z.empty(), "zero crossing track is filled");
        if (! z.empty()) expectNear (z[z.size() / 2].zcrB, 2000.0, 60.0, "zero crossing rate of a 1 kHz sine (crossings/s)");
    }
    {   // host timeline mapping
        auto core = makeCore();
        Sig s = makeSig (48000);
        for (int i = 0; i < 4; ++i) s.l[(size_t) (1000 + i)] = 1.0f;
        FeedOpts o; o.hostValid = true; o.playing = true; o.hostStart = 5000000;
        feed (*core, s, s, o);
        bool ok = false;
        for (const auto& e : core->getEvents (4000000, 6000000)) if (e.type == (int) EventType::Clip && e.start == 5001000) ok = true;
        expect (ok, "events are placed on the host timeline");
    }
}

void testPyramid()
{
    std::cout << "\n[Peak pyramid / waveform data]\n";
    {
        PeakPyramid pyr;
        pyr.prepare (kFs);
        const int N = 48000 * 6;
        std::vector<std::vector<float>> ch ((size_t) kPyrChannels, std::vector<float> ((size_t) N));
        for (int c = 0; c < kPyrChannels; ++c)
            for (int i = 0; i < N; ++i)
                ch[(size_t) c][(size_t) i] = (float) ((((i * 37 + c * 11) % 2000) - 1000) / 1000.0) * (float) (c + 1) / 16.0f;
        std::vector<const float*> ptrs;
        for (auto& c : ch) ptrs.push_back (c.data());
        pyr.push (0, ptrs.data(), N);
        for (int level = 0; level < 4; ++level)
        {
            const int block = PeakPyramid::kBlock[level];
            const int pix = 8;
            const int64_t t1 = (int64_t) block * pix;     // spp == block -> this level is used
            PeakPyramid::Result r;
            pyr.query (5, 0, t1, pix, r);
            bool exact = true;
            for (int px = 0; px < pix; ++px)
            {
                float mn = 1e9f, mx = -1e9f; double ss = 0;
                for (int i = px * block; i < (px + 1) * block; ++i) { const float v = ch[5][(size_t) i]; mn = std::min (mn, v); mx = std::max (mx, v); ss += (double) v * v; }
                if (! r.valid[(size_t) px] || r.mn[(size_t) px] != mn || r.mx[(size_t) px] != mx || std::abs (r.rms[(size_t) px] - std::sqrt (ss / block)) > 1e-5) exact = false;
            }
            expect (exact, "pyramid level " + std::to_string (level) + " (" + std::to_string (block) + " samples): min / max / rms are exact");
        }
        // channels are independent
        PeakPyramid::Result r0, r1;
        pyr.query (0, 0, 6400, 100, r0); pyr.query (15, 0, 6400, 100, r1);
        expect (std::abs (r1.mx[10]) > std::abs (r0.mx[10]) * 3.0f, "channels are independent");
    }
    {   // memory is bounded and covers 10 minutes
        PeakPyramid pyr;
        pyr.prepare (kFs);
        expect (pyr.memoryBytes() < 40u * 1024u * 1024u, "pyramid memory < 40 MB for a 10 minute history: " + std::to_string (pyr.memoryBytes() / 1024 / 1024) + " MB");
        expect ((double) pyr.capacity (1) * PeakPyramid::kBlock[1] / kFs >= 600.0, "level 1 covers 10 minutes");
        const double rawBytes = 4.0 * kFs * 600.0 * 4.0;
        expect (pyr.memoryBytes() < rawBytes * 0.12, "pyramid uses <10% of the raw float history (461 MB)");
    }
    {   // fall-back to coarser levels for old data; exact path from the raw ring when zoomed in
        auto core = makeCore (CoreConfig{}, kFs, 5.0);
        auto s = sine (50.0, 0.5, 20.0);
        feed (*core, s, s, FeedOpts{ 4096 });
        PeakPyramid::Result r;
        core->queryWave (gB, chL, 0, 48000, 10, r);
        bool valid = true; for (auto v : r.valid) if (! v) valid = false;
        expect (valid, "old data (outside the fine level and raw ring) is still displayed from the coarse levels");
        float mx = 0; for (auto v : r.mx) mx = std::max (mx, v);
        expectNear (mx, 0.5, 0.02, "coarse-level peak of an old section");
        const int64_t end = core->writePosition();
        core->queryWave (gB, chL, end - 100, end, 100, r);
        bool exact = true;
        for (int px = 0; px < 100; ++px)
        {
            const int64_t i = end - 100 + px;
            if (! r.valid[(size_t) px] || std::abs (r.mx[(size_t) px] - s.l[(size_t) i]) > 1e-6f || r.mx[(size_t) px] != r.mn[(size_t) px]) exact = false;
        }
        expect (exact, "zoomed-in view reads the exact samples");
    }
    {   // channels L, R, M, S and delta groups
        auto core = makeCore();
        Sig a = makeSig (48000), b = makeSig (48000);
        for (int i = 0; i < 48000; ++i) { a.l[(size_t) i] = 0.5f; a.r[(size_t) i] = -0.5f; b.l[(size_t) i] = 0.2f; b.r[(size_t) i] = 0.2f; }
        feed (*core, a, b);
        PeakPyramid::Result r;
        const auto val = [&] (int g, int c) { core->queryWave (g, c, 20000, 30000, 4, r, false); return r.mx[1]; };
        expectNear (val (gA, chL), 0.5, 1e-5, "A left");
        expectNear (val (gA, chR), -0.5, 1e-5, "A right independent from left");
        expectNear (val (gA, chM), 0.0, 1e-5, "A mid");
        expectNear (val (gA, chS), 0.5, 1e-5, "A side");
        expectNear (val (gB, chM), 0.2, 1e-5, "B mid");
        expectNear (val (gRaw, chL), -0.3, 1e-5, "raw delta L = B - A");
        expectNear (val (gRaw, chR), 0.7, 1e-5, "raw delta R = B - A");
    }
}

void testHostPosition()
{
    std::cout << "\n[Host position: stop, seek, loop, rate change]\n";
    auto core = makeCore();
    auto s = sine (440.0, 0.5, 2.0);
    FeedOpts play; play.hostValid = true; play.playing = true; play.hostStart = 100000;
    feed (*core, s, s, play);
    expect (core->writePosition() == 100000 + s.size(), "write position follows the host while playing");
    // stop: free running continues after the last position
    FeedOpts stopped; stopped.hostValid = true; stopped.playing = false; stopped.hostStart = 100000;
    feed (*core, s, s, stopped);
    expect (core->writePosition() == 100000 + 2 * s.size(), "stopped transport: capture continues in free-run mode");
    // seek back and overwrite
    Sig quiet = scaled (s, 0.1f);
    FeedOpts seek; seek.hostValid = true; seek.playing = true; seek.hostStart = 100000;
    feed (*core, quiet, quiet, seek);
    PeakPyramid::Result r;
    core->queryWave (gB, chL, 100000, 148000, 10, r);
    float mx = 0; for (auto v : r.mx) mx = std::max (mx, v);
    expectNear (mx, 0.05, 0.01, "seek back overwrites the region with the new capture");
    // loop: repeat the same range twice
    FeedOpts loop1; loop1.hostValid = true; loop1.playing = true; loop1.hostStart = 300000;
    Sig loopSig = sine (440.0, 0.4, 0.5);
    feed (*core, loopSig, loopSig, loop1);
    feed (*core, loopSig, loopSig, loop1);
    core->queryWave (gB, chL, 300000, 324000, 8, r);
    mx = 0; for (auto v : r.mx) mx = std::max (mx, v);
    expectNear (mx, 0.4, 0.02, "loop playback keeps the same timeline region");
    // loop points are forwarded
    {
        BlockInfo bi; bi.n = 64; bi.sampleRate = kFs; bi.loopValid = true; bi.loopStart = 1000; bi.loopEnd = 5000; bi.hostValid = true; bi.playing = true; bi.hostPos = 0;
        std::vector<float> z (64, 0.0f);
        core->process (bi, z.data(), z.data(), z.data(), z.data());
        core->publishNow();
        expect (core->getSnapshot()->loopValid && core->getSnapshot()->loopStart == 1000 && core->getSnapshot()->loopEnd == 5000, "host loop points reach the snapshot");
    }
    // sample-rate change
    core->prepare (44100.0, 10.0);
    auto s2 = sine (1000.0, 0.5, 1.0, 0.0, 44100.0);
    feed (*core, s2, s2);
    expectNear (core->sampleRate(), 44100.0, 1e-9, "sample rate change re-prepares the core");
    expectNear (core->getSnapshot()->b.samplePeak[0], 0.5, 0.01, "analysis works after the sample rate change");
    core->prepare (96000.0, 10.0);
    auto s3 = sine (1000.0, 0.5, 1.0, 0.0, 96000.0);
    feed (*core, s3, s3);
    expectNear (core->getSnapshot()->spectrum->fs, 96000.0, 1e-9, "spectrum follows the sample rate (96 kHz)");
    float best = -300; int bk = 0;
    for (int k = 0; k < core->getSnapshot()->spectrum->nbins; ++k) if (core->getSnapshot()->spectrum->dbB[(size_t) k] > best) { best = core->getSnapshot()->spectrum->dbB[(size_t) k]; bk = k; }
    expectNear (bk * core->getSnapshot()->spectrum->binHz, 1000.0, 30.0, "peak frequency is right at 96 kHz");
}

void testFreeze()
{
    std::cout << "\n[Freeze / clear]\n";
    auto core = makeCore (baseCfg (12, 0, 0.0f));
    auto s = sine (1000.0, 0.5, 1.0);
    feed (*core, s, s);
    core->setFrozen (true);
    const auto before = core->getSnapshot();
    const int64_t cols = core->specColumnCount();
    FeedOpts o;
    for (int k = 0; k < 20; ++k)
    {
        BlockInfo bi; bi.n = 2048; bi.sampleRate = kFs; bi.aBusEnabled = true;
        std::vector<float> z (2048, 0.2f);
        core->process (bi, z.data(), z.data(), z.data(), z.data());
    }
    expect (core->getSnapshot() == before, "frozen: the published snapshot does not change");
    expect (core->specColumnCount() == cols, "frozen: the spectrogram stops scrolling");
    core->setFrozen (false);
    feed (*core, s, s);
    expect (core->getSnapshot() != before, "unfrozen: snapshots are published again");
    core->clear();
    const auto cleared = core->getSnapshot();
    expect (cleared->b.samplePeak[0] == 0.0f && cleared->clipCount[1] == 0, "clear resets the measurements");
    expect (core->specColumnCount() == 0, "clear empties the spectrogram");
    juce::ignoreUnused (o);
    {   // a long freeze must not erode the picture: the capture stops, the history stays sample-exact
        auto core = makeCore (CoreConfig{}, kFs, 5.0);
        auto s = plus (sine (440.0, 0.4, 2.0), noise (0.1, 2.0, 7));
        feed (*core, s, s);
        const int64_t endPos = core->writePosition();
        core->setFrozen (true);
        feed (*core, makeSig ((int) (12.0 * kFs)), makeSig ((int) (12.0 * kFs)));      // 12 s of silence (> raw ring and fine level)
        expect (core->writePosition() == endPos, "frozen: the timeline does not advance");
        PeakPyramid::Result r;
        core->queryWave (gB, chL, 1000, 1100, 100, r);
        bool exact = true;
        for (int px = 0; px < 100; ++px)
            if (! r.valid[(size_t) px] || std::abs (r.mx[(size_t) px] - s.l[(size_t) (1000 + px)]) > 1e-6f) exact = false;
        expect (exact, "frozen for 12 s: the waveform is still sample-exact");
        core->queryWave (gB, chL, endPos - 48000, endPos, 480, r);
        float mx = 0; bool allValid = true;
        for (size_t i = 0; i < r.mx.size(); ++i) { mx = std::max (mx, r.mx[i]); if (! r.valid[i]) allValid = false; }
        expect (allValid && mx > 0.3f, "frozen for 12 s: the last second is complete and not blank");
        core->setFrozen (false);
        feed (*core, makeSig (4800), makeSig (4800));
        expect (core->writePosition() == endPos + 4800, "unfreeze: the timeline resumes where it stopped");
    }
    {   // pre-fader waveform history: the signal before the A / B trim and polarity
        auto core = makeCore (CoreConfig{}, kFs, 5.0);
        auto s = plus (sine (330.0, 0.3, 2.0), noise (0.1, 2.0, 5));
        FeedOpts o; o.aGain = 0.5f; o.bGain = 2.0f; o.aInv = true;
        feed (*core, s, s, o);
        PeakPyramid::Result post, pre;
        const auto exact = [&] (int g, double k, int64_t t0, int n)
        {
            core->queryWave (g + kPreOffset, chL, t0, t0 + n, n, pre);
            bool ok = true;
            for (int i = 0; i < n; ++i) if (! pre.valid[(size_t) i] || std::abs (pre.mx[(size_t) i] - (float) (k * s.l[(size_t) (t0 + i)])) > 1.0e-5f) ok = false;
            return ok;
        };
        expect (exact (gA, 1.0, 20000, 200), "pre-fader A = the input, before the trim and polarity (sample exact)");
        expect (exact (gB, 1.0, 20000, 200), "pre-fader B = the input, before the trim");
        expect (exact (gRaw, 0.0, 20000, 200), "pre-fader delta of identical inputs is zero even with different trims");
        core->queryWave (gA, chL, 20000, 20200, 200, post);
        bool postOk = true;
        for (int i = 0; i < 200; ++i) if (std::abs (post.mx[(size_t) i] + 0.5f * s.l[(size_t) (20000 + i)]) > 1.0e-5f) postOk = false;
        expect (postOk, "post-fader A = input x trim x polarity (unchanged behaviour)");
        core->queryWave (gRaw, chL, 20000, 20200, 200, post);
        float dmax = 0; for (int i = 0; i < 200; ++i) dmax = std::max (dmax, std::abs (post.mx[(size_t) i]));
        expect (dmax > 0.3f, "post-fader delta shows the trim difference");
        // envelope levels (pyramid)
        PeakPyramid::Result e1, e2;
        core->queryWave (gB + kPreOffset, chL, 0, 96000, 50, e1);
        core->queryWave (gB, chL, 0, 96000, 50, e2);
        float m1 = 0, m2 = 0;
        for (int i = 0; i < 50; ++i) { m1 = std::max (m1, e1.mx[(size_t) i]); m2 = std::max (m2, e2.mx[(size_t) i]); }
        expectNear (m2 / m1, 2.0, 0.01, "envelope: post-fader B is the pre-fader B x2");
        // polarity / phase: envelope min/max must stay signed. A positive-only pulse must not become ±|peak|.
        {
            auto cAsym = makeCore (CoreConfig{}, kFs, 3.0);
            auto pos = makeSig ((int) (1.5 * kFs)), neg = makeSig ((int) (1.5 * kFs));
            for (int i = (int) (0.4 * kFs); i < (int) (0.6 * kFs); ++i)
            {
                pos.l[(size_t) i] = pos.r[(size_t) i] = 0.8f;
                neg.l[(size_t) i] = neg.r[(size_t) i] = -0.8f;
            }
            feed (*cAsym, pos, neg);
            PeakPyramid::Result ep, en, epC, enC;
            const int64_t a0 = (int64_t) (0.4 * kFs), a1 = (int64_t) (0.6 * kFs);
            cAsym->queryWave (gA, chL, a0, a1, 40, ep);          // sample-exact
            cAsym->queryWave (gB, chL, a0, a1, 40, en);
            cAsym->queryWave (gA, chL, a0 - 1000, a1 + 1000, 8, epC, false); // force pyramid (no exact)
            cAsym->queryWave (gB, chL, a0 - 1000, a1 + 1000, 8, enC, false);
            float pMn = 1, pMx = -1, nMn = 1, nMx = -1;
            for (size_t i = 0; i < ep.valid.size(); ++i) if (ep.valid[i]) { pMn = std::min (pMn, ep.mn[i]); pMx = std::max (pMx, ep.mx[i]); }
            for (size_t i = 0; i < en.valid.size(); ++i) if (en.valid[i]) { nMn = std::min (nMn, en.mn[i]); nMx = std::max (nMx, en.mx[i]); }
            expect (pMn > 0.5f && pMx > 0.5f,
                    "envelope of a positive pulse stays above 0 (phase / polarity kept) mn=" + std::to_string (pMn) + " mx=" + std::to_string (pMx));
            expect (nMn < -0.5f && nMx < -0.5f,
                    "envelope of a negative pulse stays below 0 (not mirrored) mn=" + std::to_string (nMn) + " mx=" + std::to_string (nMx));
            float cPMn = 1, cPMx = -1, cNMn = 1, cNMx = -1;
            for (size_t i = 0; i < epC.valid.size(); ++i) if (epC.valid[i]) { cPMn = std::min (cPMn, epC.mn[i]); cPMx = std::max (cPMx, epC.mx[i]); }
            for (size_t i = 0; i < enC.valid.size(); ++i) if (enC.valid[i]) { cNMn = std::min (cNMn, enC.mn[i]); cNMx = std::max (cNMx, enC.mx[i]); }
            expect (cPMn >= -1.0e-4f && cPMx > 0.5f,
                    "pyramid envelope of a positive pulse is not symmetrised to ±peak mn=" + std::to_string (cPMn) + " mx=" + std::to_string (cPMx));
            expect (cNMx <= 1.0e-4f && cNMn < -0.5f,
                    "pyramid envelope of a negative pulse is not symmetrised to ±peak mn=" + std::to_string (cNMn) + " mx=" + std::to_string (cNMx));
        }
        // aligned delta, pre-fader: B = A delayed by 24 -> zero with offset 24
        auto c2 = makeCore (CoreConfig{}, kFs, 5.0);
        auto a = noise (0.3, 1.0, 9);
        auto b = delayed (a, 24);
        c2->setAlignOffset (24);
        FeedOpts o2; o2.aGain = 0.25f;
        feed (*c2, a, b, o2);
        PeakPyramid::Result al;
        c2->queryWave (gAl + kPreOffset, chL, 20000, 20200, 200, al);
        float ma = 0; for (int i = 0; i < 200; ++i) ma = std::max (ma, std::abs (al.mx[(size_t) i]));
        expect (ma < 1.0e-6f, "pre-fader aligned delta of a pure delay is exactly zero");
        // freeze keeps the pre-fader history too; clear empties it
        core->setFrozen (true);
        feed (*core, makeSig ((int) (8.0 * kFs)), makeSig ((int) (8.0 * kFs)));
        core->setFrozen (false);
        expect (exact (gA, 1.0, 20000, 200), "pre-fader history survives a long freeze");
        core->clear();
        core->queryWave (gA + kPreOffset, chL, 20000, 20100, 100, pre);
        bool none = true; for (auto v : pre.valid) if (v) none = false;
        expect (none, "clear empties the pre-fader history");
    }
    {   // aligned delta is sample-exact too
        auto core = makeCore (CoreConfig{}, kFs, 5.0);
        auto a = noise (0.3, 1.0, 3);
        auto b = delayed (a, 24);
        core->setAlignOffset (24);
        feed (*core, a, b);
        PeakPyramid::Result raw, al;
        core->queryWave (gRaw, chL, 20000, 20200, 200, raw);
        core->queryWave (gAl, chL, 20000, 20200, 200, al);
        float mr = 0, ma = 0;
        for (size_t i = 0; i < 200; ++i) { mr = std::max (mr, std::abs (raw.mx[i])); ma = std::max (ma, std::abs (al.mx[i])); }
        expect (mr > 0.1f && ma < 1.0e-6f, "aligned delta of a pure delay is exactly zero at sample level (raw delta is not)");
    }
}

void testReferencesAndSpectrogram()
{
    std::cout << "\n[Reference spectra / spectrogram / regions]\n";
    auto core = makeCore (baseCfg (12, 0, 0.0f));
    auto tone = sine (1000.0, 0.5, 1.5);
    feed (*core, tone, tone);
    core->storeReference (0, 0, "A tone");
    core->storeReference (3, 1, "");
    auto refs = core->getReferences();
    expect (refs[0].valid && refs[0].name == "A tone" && refs[3].valid && refs[3].name == "Ref 4", "references are stored with names");
    // reference keeps its curve when the live signal changes
    auto tone2 = sine (4000.0, 0.5, 1.5);
    feed (*core, tone2, tone2);
    const auto snap = core->getSnapshot();
    int kRef = 0; for (int i = 0; i < kDispBins; ++i) if (snap->refs->at (0).db[(size_t) i] > snap->refs->at (0).db[(size_t) kRef]) kRef = i;
    expectNear (logGridHz (kRef, kDispBins, kFs), 1000.0, 40.0, "reference remembers the old spectrum peak (1 kHz)");
    core->clearReference (3);
    expect (! core->getReferences()[3].valid, "a reference can be cleared");
    // multi references independence
    expect (core->getReferences()[0].valid, "other references are unaffected");

    // spectrogram: 1 kHz for 1.5 s then 4 kHz
    std::vector<float> data; std::vector<int64_t> pos; std::vector<float> flux;
    core->copySpectrogram (0, 400, data, pos, &flux);
    const int cols = (int) pos.size();
    expect (cols > 20, "spectrogram columns are recorded: " + std::to_string (cols));
    const auto peakRow = [&] (int col) { int best = 0; for (int r = 0; r < kDispBins; ++r) if (data[(size_t) col * kDispBins + (size_t) r] > data[(size_t) col * kDispBins + (size_t) best]) best = r; return best; };
    expectNear (logGridHz (peakRow (0), kDispBins, kFs), 1000.0, 60.0, "first column peaks at 1 kHz");
    expectNear (logGridHz (peakRow (cols - 1), kDispBins, kFs), 4000.0, 200.0, "last column peaks at 4 kHz");
    bool ordered = true; for (int i = 1; i < cols; ++i) if (pos[(size_t) i] <= pos[(size_t) i - 1]) ordered = false;
    expect (ordered, "spectrogram columns carry increasing timeline positions (shared time axis)");
    // A, B and delta share the same columns and time stamps
    std::vector<float> dB, dD; std::vector<int64_t> pB, pD;
    core->copySpectrogram (1, 400, dB, pB); core->copySpectrogram (2, 400, dD, pD);
    expect (pB == pos && pD == pos, "A, B and delta spectrograms use exactly the same time axis");
    // cursor read-out: A / B / Delta of the column nearest to a time stamp
    {
        float v[3] {};
        const int row = 200, col = cols / 2;
        const bool ok = core->spectrogramValues (pos[(size_t) col] + 3, row, v);
        expect (ok && v[0] == data[(size_t) col * kDispBins + (size_t) row] && v[1] == dB[(size_t) col * kDispBins + (size_t) row]
                && v[2] == dD[(size_t) col * kDispBins + (size_t) row], "spectrogramValues returns A, B and Delta of the nearest column");
    }
    // region spectrum: first half only
    std::vector<float> avg, pk;
    core->regionSpectrum (0, pos.front(), pos[(size_t) cols / 4], avg, pk);
    int ka = 0; for (int r = 0; r < kDispBins; ++r) if (avg[(size_t) r] > avg[(size_t) ka]) ka = r;
    expectNear (logGridHz (ka, kDispBins, kFs), 1000.0, 60.0, "region average spectrum shows the tone inside the region");
    int kp = 0; for (int r = 0; r < kDispBins; ++r) if (pk[(size_t) r] > pk[(size_t) kp]) kp = r;
    expectNear (logGridHz (kp, kDispBins, kFs), 1000.0, 60.0, "region peak spectrum");
    core->regionSpectrum (0, pos[(size_t) cols - 3], pos.back(), avg, pk);
    int kb = 0; for (int r = 0; r < kDispBins; ++r) if (avg[(size_t) r] > avg[(size_t) kb]) kb = r;
    expectNear (logGridHz (kb, kDispBins, kFs), 4000.0, 200.0, "region selection at the end shows 4 kHz");
    expect (flux.size() == pos.size(), "flux track is aligned with the columns");

    // state round trip with references
    ChouchouAnalyserAudioProcessor p;
    p.prepareToPlay (kFs, 512); p.stopWorker();
    juce::AudioBuffer<float> buf (2, 48000);
    for (int i = 0; i < 48000; ++i) buf.setSample (0, i, 0.5f * (float) std::sin (2.0 * kPi * 1000.0 * i / kFs));
    buf.copyFrom (1, 0, buf, 0, 0, 48000);
    juce::MidiBuffer m;
    p.processBlock (buf, m);
    p.drainNow(); p.core().publishNow();
    p.core().storeReference (2, 1, "kept");
    p.setUi ("fftOrder", 13); p.setUi ("gammaA", 1.7); p.setUi ("layout", 2); p.setUi ("alignOffset", 55);
    p.getAPVTS().getParameter (ChouchouAnalyserAudioProcessor::kTrimA)->setValueNotifyingHost (p.getAPVTS().getParameter (ChouchouAnalyserAudioProcessor::kTrimA)->convertTo0to1 (-6.0f));
    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    ChouchouAnalyserAudioProcessor q;
    q.prepareToPlay (kFs, 512); q.stopWorker();
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    expect (q.uiInt ("fftOrder", 0) == 13 && std::abs (q.uiFloat ("gammaA", 0) - 1.7f) < 1e-4f && q.uiInt ("layout", 0) == 2, "display settings are restored from the state");
    expect (q.core().getAlignOffset() == 55, "alignment offset is restored and applied");
    expect (q.core().getConfig().spectrum.fftOrder == 13, "restored settings reach the analysis core");
    expectNear (q.getAPVTS().getRawParameterValue (ChouchouAnalyserAudioProcessor::kTrimA)->load(), -6.0, 0.01, "automation parameters are restored");
    const auto qr = q.core().getReferences();
    expect (qr[2].valid && qr[2].name == "kept" && qr[2].db.size() == (size_t) kDispBins, "references are restored");
    bool same = qr[2].db == p.core().getReferences()[2].db;
    expect (same, "reference data is restored exactly");
    expect (! q.getAPVTS().state.hasProperty ("fftOrder"), "display settings are separate from automation parameters");
}

void testMonitor()
{
    std::cout << "\n[Monitor mode / frequency slice]\n";
    ChouchouAnalyserAudioProcessor proc;
    juce::AudioProcessor::BusesLayout lay;
    lay.inputBuses.add (juce::AudioChannelSet::stereo()); lay.inputBuses.add (juce::AudioChannelSet::stereo()); lay.outputBuses.add (juce::AudioChannelSet::stereo());
    proc.setBusesLayout (lay);
    proc.setRateAndBufferSizeDetails (kFs, 4800);
    proc.prepareToPlay (kFs, 4800);
    proc.stopWorker();
    const int n = 4800 * 4;
    const auto makeBuf = [&] (double fB, double fA)
    {
        juce::AudioBuffer<float> b (4, n);
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 2; ++c)
            { b.setSample (c, i, (float) (0.5 * std::sin (2.0 * kPi * fB * i / kFs))); b.setSample (2 + c, i, (float) (0.5 * std::sin (2.0 * kPi * fA * i / kFs))); }
        return b;
    };
    const auto rms = [&] (const juce::AudioBuffer<float>& b, int ch)
    {
        double s = 0; for (int i = n / 2; i < n; ++i) s += (double) b.getSample (ch, i) * b.getSample (ch, i);
        return std::sqrt (s / (n / 2));
    };
    proc.setUi ("monLo", 200.0); proc.setUi ("monHi", 5000.0);
    juce::MidiBuffer midi;
    proc.setUi ("monSrc", 2);
    auto passBand = makeBuf (1000.0, 200.0); proc.processBlock (passBand, midi);
    expectNear (20.0 * std::log10 (rms (passBand, 0) / (0.5 / std::sqrt (2.0))), 0.0, 1.0, "monitor B: 1 kHz inside the slice passes");
    auto stopLow = makeBuf (50.0, 200.0); proc.processBlock (stopLow, midi);
    expect (20.0 * std::log10 (rms (stopLow, 0) / (0.5 / std::sqrt (2.0))) < -25.0, "monitor B: 50 Hz below the slice is attenuated > 25 dB");
    auto stopHigh = makeBuf (20000.0, 200.0); proc.processBlock (stopHigh, midi);
    expect (20.0 * std::log10 (rms (stopHigh, 0) / (0.5 / std::sqrt (2.0))) < -25.0, "monitor B: 20 kHz above the slice is attenuated > 25 dB");
    proc.setUi ("monSrc", 1);
    auto srcA = makeBuf (50.0, 1000.0); proc.processBlock (srcA, midi);
    expectNear (20.0 * std::log10 (rms (srcA, 0) / (0.5 / std::sqrt (2.0))), 0.0, 1.0, "monitor A: the original (sidechain) is heard");
    proc.setUi ("monSrc", 3);
    auto dBuf = makeBuf (1000.0, 1000.0); proc.processBlock (dBuf, midi);
    expect (rms (dBuf, 0) < 0.01, "monitor Delta: identical signals give silence");
    auto dBuf2 = makeBuf (1000.0, 1500.0); proc.processBlock (dBuf2, midi);
    expect (rms (dBuf2, 0) > 0.1, "monitor Delta: different signals are audible");
    proc.getAPVTS().getParameter (ChouchouAnalyserAudioProcessor::kMonGain)->setValueNotifyingHost (proc.getAPVTS().getParameter (ChouchouAnalyserAudioProcessor::kMonGain)->convertTo0to1 (-12.0f));
    proc.setUi ("monSrc", 2);
    auto gBuf = makeBuf (1000.0, 200.0); proc.processBlock (gBuf, midi);
    expectNear (20.0 * std::log10 (rms (gBuf, 0) / (0.5 / std::sqrt (2.0))), -12.0, 1.0, "monitor gain is applied");
    // off again: bit exact
    proc.setUi ("monSrc", 0);
    auto offBuf = makeBuf (1234.0, 777.0), ref = makeBuf (1234.0, 777.0);
    proc.processBlock (offBuf, midi);
    bool exact = true;
    for (int c = 0; c < 4; ++c) if (std::memcmp (offBuf.getReadPointer (c), ref.getReadPointer (c), sizeof (float) * (size_t) n) != 0) exact = false;
    expect (exact, "monitor off: pass-through is bit-exact again");
}

void testExports()
{
    std::cout << "\n[Exports]\n";
    auto core = makeCore (baseCfg (12, 0, 0.5f));
    auto a = noise (0.3, 3.0, 61);
    auto b = scaled (delayed (a, 40), 0.5f);
    feed (*core, a, b);
    const auto snap = *core->getSnapshot();
    const auto csv = exporter::spectrumCsv (snap);
    auto lines = juce::StringArray::fromLines (csv);
    lines.removeEmptyStrings();
    expect (lines[0] == "frequency_hz,db_A,db_B,delta_db,phase_diff_deg,coherence", "CSV header columns");
    expect (lines.size() == snap.spectrum->nbins + 1, "CSV has one row per frequency bin");
    const int k = binOf (*snap.spectrum, 3000.0);
    const auto cols = juce::StringArray::fromTokens (lines[k + 1], ",", "");
    expectNear (cols[0].getDoubleValue(), k * snap.spectrum->binHz, 0.01, "CSV frequency");
    expectNear (cols[1].getDoubleValue(), snap.spectrum->dbA[(size_t) k], 0.001, "CSV dB A");
    expectNear (cols[2].getDoubleValue(), snap.spectrum->dbB[(size_t) k], 0.001, "CSV dB B");
    expectNear (cols[3].getDoubleValue(), snap.spectrum->dbDelta[(size_t) k], 0.001, "CSV delta dB");
    expectNear (cols[4].getDoubleValue(), snap.spectrum->tfPhase[(size_t) k] * 180.0 / kPi, 0.001, "CSV phase difference (deg)");
    expectNear (cols[5].getDoubleValue(), snap.spectrum->coherence[(size_t) k], 0.0001, "CSV coherence");

    juce::ValueTree settings ("UI"); settings.setProperty ("fftOrder", 12, nullptr);
    const auto seg = core->segmentStats (10000, 60000);
    const auto js = exporter::json (snap, &seg, settings, "test");
    const auto parsed = juce::JSON::parse (js);
    expect (parsed.isObject(), "JSON parses");
    expectNear ((double) parsed["comparison"]["correlation_raw"], snap.corrRaw, 1e-4, "JSON correlation");
    expectNear ((double) parsed["A"]["integrated_lufs"], snap.a.loud.integrated, 1e-3, "JSON loudness A");
    expectNear ((double) parsed["comparison"]["alignment_offset_samples"], snap.alignOffset, 0.001, "JSON alignment offset");
    expect ((int) parsed["settings"]["fftOrder"] == 12, "JSON carries the analysis settings");
    expect (parsed["segment"].isObject(), "JSON carries the segment");
    expectNear ((double) parsed["spectrum"]["coherence_mean"], snap.spectrum->coherenceMean, 1e-4, "JSON coherence");

    ReportOptions ro; ro.title = "My report"; ro.notes = "note-xyz";
    const auto txt = exporter::report (ro, snap, &seg);
    expect (txt.contains ("My report") && txt.contains ("note-xyz") && txt.contains ("[Measurements]") && txt.contains ("[Alignment]")
            && txt.contains ("[Spectrum]") && txt.contains ("[Transfer function B/A]") && txt.contains ("[Spectral statistics]") && txt.contains ("[Detections]"), "report contains all selected sections");
    ro.measures = false; ro.statistics = false; ro.phase = false;
    const auto txt2 = exporter::report (ro, snap, nullptr);
    expect (! txt2.contains ("[Measurements]") && ! txt2.contains ("[Spectral statistics]") && ! txt2.contains ("[Transfer") && txt2.contains ("[Alignment]"), "report sections can be switched off");

    // events csv
    Sig c = makeSig (10000); for (int i = 0; i < 8; ++i) c.l[(size_t) (500 + i)] = 1.0f;
    auto core2 = makeCore (); feed (*core2, c, c);
    const auto ecsv = exporter::eventsCsv (core2->getEvents (0, 20000), kFs);
    expect (ecsv.contains ("clip,B,500,507"), "event list CSV");

    // WAV of the delta: raw and aligned
    auto core3 = makeCore ();
    core3->setAlignOffset (40);
    feed (*core3, a, b);
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("chouchouAnalyserTest");
    dir.createDirectory();
    for (bool aligned : { false, true })
    {
        const auto f = dir.getChildFile (aligned ? "delta_aligned.wav" : "delta_raw.wav");
        expect (exporter::writeDeltaWav (f, *core3, 20000, 30000, aligned), std::string ("WAV delta written (") + (aligned ? "aligned" : "raw") + ")");
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (f.createInputStream().release(), true));
        expect (rd != nullptr && rd->numChannels == 2 && rd->lengthInSamples == 10001, "WAV delta has the right length");
        if (rd != nullptr)
        {
            juce::AudioBuffer<float> buf (2, 10001);
            rd->read (&buf, 0, 10001, 0, true, true);
            double maxErr = 0;
            for (int i = 0; i < 10001; ++i)
            {
                const int p = 20000 + i;
                const int dA = aligned ? 40 : 0;
                const float expected = b.l[(size_t) p] - a.l[(size_t) (p - dA)];
                maxErr = std::max (maxErr, (double) std::abs (buf.getSample (0, i) - expected));
            }
            expectNear (maxErr, 0.0, 1e-7, std::string ("WAV delta equals B - A sample by sample (") + (aligned ? "aligned" : "raw") + ")");
        }
    }
    dir.deleteRecursively();
}

void testColourMap()
{
    std::cout << "\n[Spectrum colour map / display range]\n";
    DisplaySettings s;
    s.minDb = -100.0f; s.maxDb = 0.0f; s.dynRange = 140.0f; s.brightness = 1.0f; s.gamma = 1.0f;
    expect (ColourMap::normalise (-100.0f, s) == 0.0f, "minimum amplitude maps to exactly 0");
    expect (ColourMap::normalise (0.0f, s) == 1.0f, "maximum amplitude maps to exactly 1");
    expect (ColourMap::normalise (-130.0f, s) == 0.0f && ColourMap::normalise (20.0f, s) == 1.0f, "values outside the range are clamped");
    expectNear (ColourMap::normalise (-50.0f, s), 0.5, 1e-6, "gamma 1 and brightness 1 is linear (identity)");
    // monotonic in dB, brightness and gamma
    bool mono = true; float prev = -1;
    for (float db = -100; db <= 0; db += 1.0f) { const float v = ColourMap::normalise (db, s); if (v < prev) mono = false; prev = v; }
    expect (mono, "intensity is monotonic in dB");
    DisplaySettings b2 = s; b2.brightness = 2.0f;
    expect (ColourMap::normalise (-75.0f, b2) > ColourMap::normalise (-75.0f, s), "higher brightness gives a brighter value");
    DisplaySettings b0 = s; b0.brightness = 0.0f;
    expect (ColourMap::normalise (-10.0f, b0) == 0.0f, "brightness 0 gives black");
    DisplaySettings g2 = s; g2.gamma = 2.0f;
    expectNear (ColourMap::normalise (-50.0f, g2), 0.25, 1e-6, "gamma 2 squares the normalised value");
    DisplaySettings g05 = s; g05.gamma = 0.5f;
    expectNear (ColourMap::normalise (-75.0f, g05), std::sqrt (0.25), 1e-6, "gamma 0.5 takes the square root");
    // dynamic range
    DisplaySettings d = s; d.dynRange = 40.0f;
    expect (ColourMap::normalise (-60.0f, d) == 0.0f && ColourMap::normalise (-30.0f, d) > 0.0f, "dynamic range: only the top 40 dB are visible");
    expectNear (ColourMap::normalise (-20.0f, d), 0.5, 1e-6, "dynamic range 40 dB: -20 dB is half-way");
    expectNear (ColourMap::effectiveMin (d, ColourMap::effectiveMax (d, 0.0f)), -40.0, 1e-6, "dynamic range sets the visible width exactly");
    DisplaySettings wide = s; wide.dynRange = 140.0f;
    expectNear (ColourMap::effectiveMin (wide, 0.0f) , -100.0, 1e-6, "dynamic range is limited by the minimum amplitude");
    // auto range follows the peak
    DisplaySettings au = s; au.dynAuto = true; au.dynRange = 40.0f;
    expectNear (ColourMap::normalise (-30.0f, au, -10.0f), 0.5, 1e-6, "auto dynamic range anchors on the recent peak");
    expect (ColourMap::effectiveMax (au, 12.0f) <= au.maxDb, "auto range never exceeds the maximum amplitude");
    // min < max always
    DisplaySettings bad = s; bad.minDb = 0.0f; bad.maxDb = -10.0f;
    const float hi = ColourMap::effectiveMax (bad, 0.0f), lo = ColourMap::effectiveMin (bad, hi);
    juce::ignoreUnused (lo, hi);
    expect (std::isfinite (ColourMap::normalise (-5.0f, bad)), "degenerate range gives a finite value");
    // delta is symmetric around 0 dB
    DisplaySettings dl; dl.symmetric = true; dl.maxDb = 24.0f; dl.dynRange = 140.0f; dl.palette = ColourMap::Diverging;
    expectNear (ColourMap::normalise (0.0f, dl), 0.5, 1e-6, "delta: 0 dB is the centre of the range");
    expectNear (ColourMap::normalise (-12.0f, dl) + ColourMap::normalise (12.0f, dl), 1.0, 1e-6, "delta: symmetric around 0 dB");
    expect (ColourMap::normalise (-24.0f, dl) == 0.0f && ColourMap::normalise (24.0f, dl) == 1.0f, "delta: +-24 dB are the extremes");
    // palettes
    for (int p = 0; p < ColourMap::kNumPalettes; ++p)
    {
        const auto& pal = ColourMap::palette (p);
        bool ok = true; for (auto c : pal) if ((c >> 24) != 0xff) ok = false;
        expect (ok, std::string ("palette ") + ColourMap::paletteName (p) + ": 256 opaque entries, no holes");
    }
    expect (ColourMap::palette (ColourMap::Grey)[0] == 0xff000000u && ColourMap::palette (ColourMap::Grey)[255] == 0xffffffffu, "grey palette runs black to white");
    expect (ColourMap::palette (ColourMap::Inferno)[0] != ColourMap::palette (ColourMap::Inferno)[255], "palette has distinct ends");
    DisplaySettings inv = s; inv.invert = true;
    expect (ColourMap::normalise (-100.0f, inv) == 1.0f && ColourMap::normalise (0.0f, inv) == 0.0f, "invert flips the mapping");
    // legend uses the same function by construction
    expect (ColourMap::colourFor (-40.0f, g2) == ColourMap::argb (ColourMap::normalise (-40.0f, g2), g2.palette), "legend and render share one function");
}

void testWaveMapping()
{
    std::cout << "\n[Waveform view mapping]\n";
    WaveViewport v;
    v.setWidth (1000.0f);
    v.set (0, 48000);
    expectNear (v.timeToX (24000), 500.0, 1e-6, "time -> x");
    expectNear ((double) v.xToTime (250.0f), 12000.0, 1e-6, "x -> time");
    // zoom around the cursor keeps the time under the cursor fixed
    const int64_t anchor = v.xToTime (300.0f);
    v.zoom (0.5, 300.0f);
    expectNear (v.timeToX (anchor), 300.0, 1.0, "zoom in keeps the point under the cursor");
    expectNear ((double) (v.t1 - v.t0), 24000.0, 2.0, "zoom in halves the visible span");
    v.zoom (4.0, 300.0f);
    expectNear ((double) (v.t1 - v.t0), 96000.0, 4.0, "zoom out x4");
    v.set (0, 48000);
    v.scroll (0.25);
    expect (v.t0 == 12000 && v.t1 == 60000, "scroll by a fraction of the span");
    v.zoom (1.0e-9, 500.0f);
    expect (v.t1 - v.t0 >= WaveViewport::kMinSpan, "zoom in is limited to a minimum span");
    v.zoom (1.0e9, 500.0f);
    expect (v.t1 - v.t0 <= WaveViewport::kMaxSpan, "zoom out is limited to the history length");
    // follow mode: the window ends at the write position
    v.set (0, 48000);
    v.follow (200000);
    expect (v.t1 == 200000 && v.t0 == 152000, "follow keeps the playhead at the right edge");
    // fit
    v.fit (100000, 400000);
    expect (v.t0 == 100000 && v.t1 == 400000, "fit shows the whole range");
    // playhead mapping and visibility
    v.set (1000, 2000);
    expect (! v.contains (500) && v.contains (1500), "playhead visibility");
    // sample-rate change keeps seconds
    WaveViewport w; w.set (0, 48000);
    w.rescale (48000.0, 96000.0);
    expect (w.t1 == 96000, "sample-rate change rescales the window to the same seconds");
    // segment ordering (In / Out)
    int64_t in = 5000, out = 1000;
    WaveViewport::orderSegment (in, out);
    expect (in == 1000 && out == 5000, "In / Out are ordered");
}

double rmsRange (const std::vector<float>& x, int a, int b)
{
    double s = 0.0;
    const int n = std::max (1, b - a);
    for (int i = a; i < b; ++i) s += (double) x[(size_t) i] * (double) x[(size_t) i];
    return std::sqrt (s / n);
}

void testWaveDetail()
{
    std::cout << "waveform HF display\n";
    const double fs = kFs;
    const double fc = 4000.0;
    const int n = (int) fs;                       // 1 s
    const int margin = WaveDetail::marginSamples (fs, fc);
    expect (margin >= 64, "HF display margin covers the filter settling");

    auto makeTone = [&] (double f, double amp)
    {
        std::vector<float> x ((size_t) n);
        for (int i = 0; i < n; ++i) x[(size_t) i] = (float) (amp * std::sin (2.0 * kPi * f * i / fs));
        return x;
    };
    auto filtered = [&] (std::vector<float> x)
    {
        std::vector<uint8_t> valid (x.size(), 1);
        WaveDetail::highpassZeroPhase (x, valid, fs, fc);
        return x;
    };

    const auto low = makeTone (200.0, 0.5);
    const auto high = makeTone (12000.0, 0.001);
    const auto lowF = filtered (low);
    const auto highF = filtered (high);
    const int a = margin + 2000, b = n - margin - 2000;
    const double lowAtt = 20.0 * std::log10 (rmsRange (lowF, a, b) / rmsRange (low, a, b));
    const double highAtt = 20.0 * std::log10 (rmsRange (highF, a, b) / rmsRange (high, a, b));
    expect (lowAtt < -40.0, "HF display rejects a 200 Hz tone below the 4 kHz cutoff");
    expect (std::abs (highAtt) < 1.0, "HF display keeps a 12 kHz tone within 1 dB");
    std::cout << "    200 Hz " << lowAtt << " dB, 12 kHz " << highAtt << " dB\n";

    // A constant gain stays linear on the display filter: no new component is created by the view itself.
    auto half = high;
    for (auto& v : half) v *= 0.5f;
    const auto halfF = filtered (half);
    double maxErr = 0.0, maxRef = 0.0;
    for (int i = a; i < b; ++i)
    {
        maxErr = std::max (maxErr, std::abs ((double) halfF[(size_t) i] - 0.5 * (double) highF[(size_t) i]));
        maxRef = std::max (maxRef, std::abs ((double) highF[(size_t) i]));
    }
    expect (maxRef > 0.0 && maxErr < 1.0e-6 * std::max (1.0, maxRef), "HF display of a half-gain tone is exactly half");

    // Zero phase: a symmetric burst stays centred on the sample where it was placed.
    std::vector<float> burst ((size_t) n, 0.0f);
    const int centre = n / 2;
    for (int i = -80; i <= 80; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (kPi * (i + 80) / 80.0);
        burst[(size_t) (centre + i)] = (float) (w * std::sin (2.0 * kPi * 10000.0 * i / fs));
    }
    const auto burstF = filtered (burst);
    const auto peakIndex = [&] (const std::vector<float>& x)
    {
        int at = centre;
        float peak = 0.0f;
        for (int i = centre - 200; i <= centre + 200; ++i)
            if (std::abs (x[(size_t) i]) > peak) { peak = std::abs (x[(size_t) i]); at = i; }
        return at;
    };
    const auto centroid = [&] (const std::vector<float>& x)
    {
        double w = 0.0, m = 0.0;
        for (int i = centre - 200; i <= centre + 200; ++i)
        {
            const double e = (double) x[(size_t) i] * (double) x[(size_t) i];
            w += e;
            m += e * (double) i;
        }
        return w > 0.0 ? m / w : (double) centre;
    };
    const int rawPeak = peakIndex (burst), filtPeak = peakIndex (burstF);
    const double rawC = centroid (burst), filtC = centroid (burstF);
    expect (std::abs (filtPeak - rawPeak) <= 1, "HF display keeps a burst peak on its measured sample");
    expect (std::abs (filtC - rawC) <= 1.0, "HF display keeps the burst energy on its measured time");
    std::cout << "    burst peak " << rawPeak << " -> " << filtPeak << ", centroid " << rawC << " -> " << filtC << "\n";

    // The stored waveform is the measurement. Filtering a copy must leave the raw history untouched.
    auto core = makeCore();
    Sig lf = sine (200.0, 0.4, 0.25);
    Sig hf = sine (12000.0, 0.002, 0.25);
    Sig mix = plus (lf, hf);
    feed (*core, mix, mix);
    const int64_t end = core->writePosition();
    const int64_t t0 = end - (int64_t) (0.1 * fs);
    std::vector<float> stored, again;
    std::vector<uint8_t> valid, valid2;
    core->copyWave (gA, chL, t0, 4800, stored, valid);
    expect (stored.size() == 4800 && std::find (valid.begin(), valid.end(), (uint8_t) 0) == valid.end(), "copyWave returns the stored samples");
    bool same = true;
    for (int i = 0; i < 4800; ++i)
    {
        const int64_t p = t0 + i;
        const float expectSample = mix.l[(size_t) (mix.size() - (end - p))];
        if (std::abs (stored[(size_t) i] - expectSample) > 1.0e-6f) same = false;
    }
    expect (same, "copyWave matches the samples that were fed");
    auto shown = stored;
    WaveDetail::highpassZeroPhase (shown, valid, fs, fc);
    core->copyWave (gA, chL, t0, 4800, again, valid2);
    expect (again == stored, "HF display filtering leaves the stored waveform unchanged");
    const double shownRms = rmsRange (shown, 400, 4400);
    const double storedRms = rmsRange (stored, 400, 4400);
    expect (shownRms < 0.05 * storedRms, "HF display of the mixed signal is the small 12 kHz part");
    expect (shownRms > 0.0005, "HF display still shows the 12 kHz part that the full waveform hides");
    std::cout << "    stored rms " << storedRms << ", HF rms " << shownRms << "\n";
}

} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    testPassthroughAndBuses();
    testMeters();
    testSpectrum();
    testTransfer();
    testAlignment();
    testDetectors();
    testPyramid();
    testHostPosition();
    testFreeze();
    testReferencesAndSpectrogram();
    testMonitor();
    testExports();
    testColourMap();
    testWaveMapping();
    testWaveDetail();

    std::cout << "\n" << gChecks << " checks, " << gFails << " failed\n";
    std::cout << (gFails == 0 ? "ALL PASS" : "SOME FAILED") << "\n";
    return gFails == 0 ? 0 : 1;
}
