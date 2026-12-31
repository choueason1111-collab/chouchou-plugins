/*
  Distortion and precision regression test for chouchouCompressor.
  Reference signals have known frequency and amplitude. Each line prints the
  measured value and the accepted tolerance.

  Intended static response, applied to a tone as a whole:
      compression gain_dB = -(level - threshold) * (1 - 1/ratio)   when level > threshold
      expansion gain_dB   =  (threshold - level) * (1 - 1/ratio)   when level < threshold
*/

#include "PluginProcessor.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace
{
constexpr double kFs = 48000.0;
constexpr int kN = 48000; // 1 s analysis window: every integer frequency is coherent
const double kTwoPi = juce::MathConstants<double>::twoPi;
int gChecks = 0, gFails = 0;

void expectNear (double measured, double theory, double tol, const std::string& name, const char* unit)
{
    ++gChecks;
    const bool ok = std::abs (measured - theory) <= tol;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name
              << "  measured " << measured << " " << unit
              << "  theory " << theory << " " << unit
              << "  error " << (measured - theory) << " " << unit
              << "  tol +-" << tol << " " << unit << "\n";
    if (! ok) ++gFails;
}

void expectBelow (double measured, double limit, const std::string& name, const char* unit)
{
    ++gChecks;
    const bool ok = measured <= limit;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name
              << "  measured " << measured << " " << unit
              << "  limit <= " << limit << " " << unit << "\n";
    if (! ok) ++gFails;
}

void expect (bool ok, const std::string& name, const std::string& detail = {})
{
    ++gChecks;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name;
    if (! detail.empty()) std::cout << "  (" << detail << ")";
    std::cout << "\n";
    if (! ok) ++gFails;
}

double toDb (double g) { return 20.0 * std::log10 (std::max (g, 1.0e-12)); }
double fromDb (double d) { return std::pow (10.0, d / 20.0); }
std::string str (double v, int dec = 1) { return juce::String (v, dec).toStdString(); }

struct Settings
{
    float upRatio = 1.0f, lowThr = -50.0f;
    float downRatio = 1.0f, highThr = -18.0f;
    float atk = 10.0f, rel = 120.0f, speed = 50.0f, knee = 0.0f;
    float mix = 1.0f, makeup = 0.0f;
    bool ag = false, bands = false;
    int fft = 2;
    int onlyTess = -1;
    double fs = kFs;
    int block = 512;
};

Settings comp (float ratio = 4.0f, float thr = -30.0f)
{
    Settings s;
    s.downRatio = ratio;
    s.highThr = thr;
    return s;
}

Settings boost (float ratio = 4.0f, float thr = -20.0f)
{
    Settings s;
    s.upRatio = ratio;
    s.lowThr = thr;
    return s;
}

void setParam (NewProjectAudioProcessor& p, const juce::String& id, float value)
{
    if (auto* param = p.getAPVTS().getParameter (id))
        param->setValueNotifyingHost (param->convertTo0to1 (value));
}

struct Run
{
    std::vector<float> out; // latency-compensated
    int latency = 0;
};

Run run (const Settings& s, const std::vector<float>& in)
{
    NewProjectAudioProcessor p;
    setParam (p, "upratio", s.upRatio);
    setParam (p, "lowthresh", s.lowThr);
    setParam (p, "boostatk", s.atk);
    setParam (p, "boostrel", s.rel);
    setParam (p, "boostspeed", s.speed);
    setParam (p, "expknee", s.knee);
    setParam (p, "downratio", s.downRatio);
    setParam (p, "highthresh", s.highThr);
    setParam (p, "gratk", s.atk);
    setParam (p, "grrel", s.rel);
    setParam (p, "compspeed", s.speed);
    setParam (p, "compknee", s.knee);
    setParam (p, "mix", s.mix);
    setParam (p, "makeup", s.makeup);
    setParam (p, "autoGain", s.ag ? 1.0f : 0.0f);
    setParam (p, "bands", s.bands ? 1.0f : 0.0f);
    setParam (p, "fftsize", (float) s.fft);
    if (s.onlyTess >= 0)
        for (int i = 0; i < NewProjectAudioProcessor::kTessituras; ++i)
        {
            setParam (p, "tessExp" + juce::String (i), i == s.onlyTess ? 1.0f : 0.0f);
            setParam (p, "tessComp" + juce::String (i), i == s.onlyTess ? 1.0f : 0.0f);
        }
    p.setPlayConfigDetails (2, 2, s.fs, s.block);
    p.prepareToPlay (s.fs, s.block);

    Run r;
    r.latency = p.getLatencySamples();
    const int total = (int) in.size() + r.latency;
    std::vector<float> raw ((size_t) total, 0.0f);
    juce::AudioBuffer<float> buf (2, s.block);
    juce::MidiBuffer midi;
    for (int start = 0; start < total; start += s.block)
    {
        const int m = std::min (s.block, total - start);
        buf.setSize (2, m, false, false, true);
        for (int i = 0; i < m; ++i)
        {
            const float v = start + i < (int) in.size() ? in[(size_t) (start + i)] : 0.0f;
            buf.setSample (0, i, v);
            buf.setSample (1, i, v);
        }
        p.processBlock (buf, midi);
        std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + m, raw.begin() + start);
    }
    // Drop the last frame: the zero padding after the signal lowers its level.
    r.out.assign (raw.begin() + r.latency, raw.end() - r.latency);
    p.releaseResources();
    return r;
}

std::vector<float> tones (const std::vector<std::pair<double, double>>& list, double secs = 3.0, double fs = kFs)
{
    std::vector<float> x ((size_t) std::lround (secs * fs), 0.0f);
    for (size_t i = 0; i < x.size(); ++i)
    {
        double v = 0.0;
        for (auto& t : list)
            v += t.second * std::sin (kTwoPi * t.first * (double) i / fs);
        x[i] = (float) v;
    }
    return x;
}

double amp (const std::vector<float>& y, double f, double fs = kFs, int n = kN)
{
    const size_t off = y.size() - (size_t) n;
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double ph = kTwoPi * f * (double) i / fs;
        re += y[off + (size_t) i] * std::cos (ph);
        im += y[off + (size_t) i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / n;
}

double thdDb (const std::vector<float>& y, double f)
{
    const double a1 = amp (y, f);
    double h = 0.0;
    for (int k = 2; k <= 10 && k * f < kFs / 2; ++k)
    {
        const double a = amp (y, k * f);
        h += a * a;
    }
    return toDb (std::sqrt (h) / std::max (a1, 1.0e-12));
}

// Everything that is not one of the given coherent tones (THD+N / IMD+N).
double residualDb (const std::vector<float>& y, const std::vector<double>& fsList)
{
    const size_t off = y.size() - (size_t) kN;
    std::vector<double> r (y.begin() + (long) off, y.end());
    double sig = 0.0;
    for (double f : fsList)
    {
        double re = 0.0, im = 0.0;
        for (int i = 0; i < kN; ++i)
        {
            const double ph = kTwoPi * f * (double) i / kFs;
            re += y[off + (size_t) i] * std::cos (ph);
            im += y[off + (size_t) i] * std::sin (ph);
        }
        re *= 2.0 / kN;
        im *= 2.0 / kN;
        sig += 0.5 * (re * re + im * im);
        for (int i = 0; i < kN; ++i)
        {
            const double ph = kTwoPi * f * (double) i / kFs;
            r[(size_t) i] -= re * std::cos (ph) + im * std::sin (ph);
        }
    }
    double e = 0.0;
    for (double v : r) e += v * v;
    e /= kN;
    return 10.0 * std::log10 (std::max (e, 1.0e-30) / std::max (sig, 1.0e-30));
}

double rms (const std::vector<float>& y, int from, int to)
{
    double e = 0.0;
    for (int i = from; i < to; ++i) e += (double) y[(size_t) i] * y[(size_t) i];
    return std::sqrt (e / std::max (1, to - from));
}

double compGain (double level, double thr, double ratio, double knee = 0.0)
{
    const double slope = 1.0 - 1.0 / ratio;
    const double over = level - thr;
    if (knee <= 0.0) return over > 0.0 ? -over * slope : 0.0;
    if (over <= -knee / 2) return 0.0;
    if (over >= knee / 2) return -over * slope;
    const double x = over + knee / 2;
    return -slope * x * x / (2 * knee);
}

double boostGain (double level, double thr, double ratio)
{
    return level < thr ? std::min (toDb (32.0), (thr - level) * (1.0 - 1.0 / ratio)) : 0.0;
}

double gainDb (const Settings& s, double f, double levelDb)
{
    const double a = fromDb (levelDb);
    const auto r = run (s, tones ({ { f, a } }));
    return toDb (amp (r.out, f) / a);
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::cout << "\n=== chouchouCompressor Distortion SelfTest ===\n";

    std::cout << "\n[A] Latency and transparency\n";
    for (int choice = 0; choice < 4; ++choice)
    {
        const int size = 512 << choice;
        Settings s;
        s.fft = choice;
        s.block = 333;
        std::mt19937 g (7);
        std::uniform_real_distribution<float> d (-0.5f, 0.5f);
        std::vector<float> x (48000);
        for (auto& v : x) v = d (g);
        const auto r = run (s, x);
        expect (r.latency == size, "Reported latency FFT " + std::to_string (size), std::to_string (r.latency));
        double err = 0.0, ref = 0.0;
        for (int i = 2 * size; i < 48000 - size; ++i)
        {
            const double e = (double) r.out[(size_t) i] - x[(size_t) i];
            err += e * e;
            ref += (double) x[(size_t) i] * x[(size_t) i];
        }
        expectBelow (10.0 * std::log10 (std::max (err, 1e-30) / ref), -110.0,
                     "Null test ratios 1:1 FFT " + std::to_string (size), "dB");
    }
    for (double f : { 50.0, 997.0, 10007.0 })
    {
        // Tone between both thresholds: neither stage should act on it.
        Settings s;
        s.upRatio = 4.0f; s.lowThr = -40.0f;
        s.downRatio = 4.0f; s.highThr = -6.0f;
        const auto r = run (s, tones ({ { f, fromDb (-20.0) } }));
        expectNear (toDb (amp (r.out, f) / fromDb (-20.0)), 0.0, 0.05, "Idle gain " + str (f, 0) + " Hz", "dB");
        expectBelow (residualDb (r.out, { f }), -90.0, "Idle residual " + str (f, 0) + " Hz", "dB");
    }

    std::cout << "\n[B] Compression distortion and static curve\n";
    for (double f : { 50.0, 110.0, 997.0, 3011.0, 8009.0 })
        for (double rel : { 1.0, 12.0 })
        {
            const auto s = comp();
            const double level = -30.0 + rel;
            const auto r = run (s, tones ({ { f, fromDb (level) } }));
            const std::string tag = str (f, 0) + " Hz @ thr+" + str (rel, 0) + " dB";
            expectBelow (thdDb (r.out, f), -100.0, "Comp THD " + tag, "dB");
            expectBelow (residualDb (r.out, { f }), -80.0, "Comp THD+N " + tag, "dB");
            expectNear (toDb (amp (r.out, f) / fromDb (level)), compGain (level, -30.0, 4.0), 0.2, "Comp gain " + tag, "dB");
        }

    std::cout << "\n[C] Expansion distortion and static curve\n";
    for (double f : { 50.0, 997.0, 8009.0 })
        for (double rel : { -1.0, -12.0 })
        {
            const auto s = boost();
            const double level = -20.0 + rel;
            const auto r = run (s, tones ({ { f, fromDb (level) } }));
            const std::string tag = str (f, 0) + " Hz @ thr" + str (rel, 0) + " dB";
            expectBelow (thdDb (r.out, f), -100.0, "Exp THD " + tag, "dB");
            expectBelow (residualDb (r.out, { f }), -80.0, "Exp THD+N " + tag, "dB");
            expectNear (toDb (amp (r.out, f) / fromDb (level)), boostGain (level, -20.0, 4.0), 0.2, "Exp gain " + tag, "dB");
        }

    std::cout << "\n[D] Fastest settings, knee and serial stages\n";
    {
        auto s = comp (20.0f, -30.0f);
        s.atk = 0.0f; s.rel = 0.0f; s.speed = 100.0f;
        const double f = 997.0;
        auto r = run (s, tones ({ { f, fromDb (-20.0) } }));
        expectNear (toDb (amp (r.out, f) / fromDb (-20.0)), compGain (-20.0, -30.0, 20.0), 0.3, "Fast comp gain", "dB");
        expectBelow (residualDb (r.out, { f }), -80.0, "Fast comp residual", "dB");

        s = comp();
        s.knee = 12.0f;
        expectNear (gainDb (s, f, -30.0), compGain (-30.0, -30.0, 4.0, 12.0), 0.2, "Soft knee at threshold", "dB");

        s = boost (4.0f, -10.0f);
        s.downRatio = 4.0f; s.highThr = -20.0f;
        const double b = boostGain (-30.0, -10.0, 4.0);
        const double c = compGain (-30.0 + b, -20.0, 4.0);
        r = run (s, tones ({ { f, fromDb (-30.0) } }));
        expectNear (toDb (amp (r.out, f) / fromDb (-30.0)), b + c, 0.3, "Serial expansion then compression", "dB");
        expectBelow (residualDb (r.out, { f }), -80.0, "Serial residual", "dB");
    }

    std::cout << "\n[E] Two-tone intermodulation and harmonics\n";
    for (auto pair : { std::pair<double, double> { 60.0, 7000.0 }, { 1000.0, 1300.0 }, { 19000.0, 20000.0 } })
    {
        const auto s = comp();
        const double a = fromDb (-20.0);
        const auto r = run (s, tones ({ { pair.first, a }, { pair.second, a } }));
        const double f1 = pair.first, f2 = pair.second;
        const double a1 = amp (r.out, f1), a2 = amp (r.out, f2);
        double imd = 0.0;
        for (double f : { f2 - f1, f1 + f2, 2 * f1 - f2, 2 * f2 - f1 })
            if (f > 0 && f < kFs / 2 && std::abs (f - f1) > 0.5 && std::abs (f - f2) > 0.5)
                imd += std::pow (amp (r.out, f), 2.0);
        const std::string tag = str (f1, 0) + "+" + str (f2, 0) + " Hz";
        expectBelow (toDb (std::sqrt (imd) / std::sqrt (a1 * a2)), -100.0, "IMD " + tag, "dB");
        expectBelow (residualDb (r.out, { f1, f2 }), -80.0, "IMD+N " + tag, "dB");
    }
    for (double f0 : { 110.0, 220.0 })
    {
        const auto s = comp (4.0f, -40.0f);
        std::vector<std::pair<double, double>> list;
        std::vector<double> freqs;
        for (int h = 1; h <= 20; ++h)
        {
            list.push_back ({ f0 * h, fromDb (-30.0) });
            freqs.push_back (f0 * h);
        }
        const auto r = run (s, tones (list));
        const std::string tag = "20 harmonics of " + str (f0, 0) + " Hz";
        expectBelow (residualDb (r.out, freqs), -65.0, "Residual " + tag, "dB");
        double worst = 0.0;
        for (double f : freqs)
            worst = std::max (worst, std::abs (toDb (amp (r.out, f) / fromDb (-30.0)) - compGain (-30.0, -40.0, 4.0)));
        expectBelow (worst, 0.5, "Worst gain error " + tag, "dB");
    }

    std::cout << "\n[F] Calibration across FFT sizes\n";
    for (int choice = 0; choice < 4; ++choice)
    {
        auto s = comp();
        s.fft = choice;
        const std::string size = std::to_string (512 << choice);
        expectNear (gainDb (s, 1500.0, -18.0), -9.0, 0.2, "Calibration FFT " + size, "dB");
        const auto bass = run (s, tones ({ { 40.0, fromDb (-18.0) } }));
        expectNear (toDb (amp (bass.out, 40.0) / fromDb (-18.0)), -9.0, 0.2, "40 Hz calibration FFT " + size, "dB");
        expectBelow (residualDb (bass.out, { 40.0 }), -80.0, "40 Hz residual FFT " + size, "dB");
    }
    {
        const double f = 64.5 * kFs / 2048.0;
        const auto r = run (comp(), tones ({ { f, fromDb (-18.0) } }));
        expectNear (toDb (amp (r.out, f, kFs, 40960) / fromDb (-18.0)), -9.0, 0.2, "Inter-bin tone calibration", "dB");
    }
    {
        std::vector<float> x (144000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = (i & 1) ? -0.1f : 0.1f;
        const auto ny = run (comp (4.0f, -32.0f), x);
        expectNear (toDb (rms (ny.out, 88000, 136000) / 0.1), -9.0, 0.5, "Nyquist bin is compressed", "dB");
    }
    {
        auto s = comp();
        s.fs = 96000.0;
        const auto r = run (s, tones ({ { 1000.0, fromDb (-18.0) } }, 3.0, 96000.0));
        expectNear (toDb (amp (r.out, 1000.0, 96000.0, 96000) / fromDb (-18.0)), -9.0, 0.2, "Calibration at 96 kHz", "dB");
    }

    std::cout << "\n[G] Frequency selectivity and band edges\n";
    for (double spacing : { 100.0, 200.0, 500.0 })
    {
        const double f1 = 1000.0, f2 = 1000.0 + spacing;
        const double a1 = fromDb (-10.0), a2 = fromDb (-40.0);
        const auto r = run (comp(), tones ({ { f1, a1 }, { f2, a2 } }));
        const std::string tag = " (spacing " + str (spacing, 0) + " Hz)";
        expectNear (toDb (amp (r.out, f1) / a1), compGain (-10.0, -30.0, 4.0), 0.3, "Strong tone compressed" + tag, "dB");
        expectNear (toDb (amp (r.out, f2) / a2), 0.0, 0.5, "Weak neighbour kept" + tag, "dB");
    }
    {
        auto s = comp();
        s.onlyTess = 5; // 1-2 kHz
        const auto r = run (s, tones ({ { 1005.0, fromDb (-18.0) } }));
        expectNear (toDb (amp (r.out, 1005.0) / fromDb (-18.0)), -9.0, 0.3, "Tone at the edge of a selected band", "dB");
        expectBelow (residualDb (r.out, { 1005.0 }), -80.0, "Band-edge residual", "dB");
    }

    std::cout << "\n[H] Auditory bands\n";
    for (double f : { 110.0, 997.0, 3011.0 })
    {
        auto s = comp();
        s.bands = true;
        const auto r = run (s, tones ({ { f, fromDb (-18.0) } }));
        expectNear (toDb (amp (r.out, f) / fromDb (-18.0)), -9.0, 0.3, "Auditory gain " + str (f, 0) + " Hz", "dB");
        expectBelow (residualDb (r.out, { f }), -80.0, "Auditory residual " + str (f, 0) + " Hz", "dB");
    }

    std::cout << "\n[I] Transients\n";
    {
        auto s = comp (4.0f, -18.0f);
        s.atk = 0.0f; s.rel = 0.0f; s.speed = 100.0f;
        std::vector<float> x (48000, 0.0f);
        const int on = 6000, off = 36000;
        for (int i = on; i < off; ++i)
            x[(size_t) i] = (float) (fromDb (-6.0) * std::sin (kTwoPi * 1000.0 * i / kFs));
        const auto r = run (s, x);
        const double ref = rms (x, on + 19200, off - 2400);
        expectNear (toDb (rms (r.out, on + 19200, off - 2400) / ref), -9.0, 0.2, "Burst body gain", "dB");
        expectBelow (toDb (rms (r.out, on - 2048, on) / ref), -60.0, "Pre-echo before burst", "dB");
        expectBelow (toDb (rms (r.out, off, off + 2048) / ref), -60.0, "Post-ringing after burst", "dB");
    }

    std::cout << "\n[J] Auto Gain\n";
    for (double f : { 50.0, 997.0 })
    {
        auto s = comp();
        s.ag = true;
        const double a = fromDb (-18.0);
        const auto r = run (s, tones ({ { f, a } }, 3.0));
        expectNear (toDb (amp (r.out, f) / a), 0.0, 1.0, "Auto Gain level " + str (f, 0) + " Hz", "dB");
        expectBelow (residualDb (r.out, { f }), -90.0, "Auto Gain residual " + str (f, 0) + " Hz", "dB");
    }
    {
        auto s = comp (4.0f, -20.0f);
        s.ag = true;
        const auto r = run (s, tones ({ { 50.0, fromDb (-10.0) }, { 3000.0, fromDb (-30.0) } }, 3.0));
        expectBelow (residualDb (r.out, { 50.0, 3000.0 }), -90.0, "Auto Gain residual on mixed content", "dB");
    }

    std::cout << "\n[K] Noise character\n";
    {
        std::mt19937 g (11);
        std::normal_distribution<float> d (0.0f, 0.1f);
        std::vector<float> x (96000);
        for (auto& v : x) v = d (g);
        const auto c = run (comp (4.0f, -55.0f), x);
        const auto e = run (boost (4.0f, -30.0f), x);
        const double cut = toDb (rms (c.out, 40000, 88000) / rms (x, 40000, 88000));
        const double lift = toDb (rms (e.out, 40000, 88000) / rms (x, 40000, 88000));
        // The previous detector measured -11.7 dB on this signal.
        expectNear (cut, -11.7, 1.5, "Noise compression keeps its character", "dB");
        expectNear (lift, 7.0, 1.5, "Noise expansion keeps its character", "dB");
    }

    std::cout << "\n[L] Sidechain\n";
    {
        NewProjectAudioProcessor p;
        setParam (p, "upratio", 1.0f);
        setParam (p, "downratio", 4.0f);
        setParam (p, "highthresh", -30.0f);
        setParam (p, "compknee", 0.0f);
        setParam (p, "compsc", 1.0f);
        p.prepareToPlay (kFs, 512);
        const int total = 3 * 48000;
        const int lat = p.getLatencySamples();
        std::vector<float> y ((size_t) total);
        juce::AudioBuffer<float> buf (4, 512);
        juce::MidiBuffer midi;
        const double f = 997.0, main = fromDb (-40.0), side = fromDb (-18.0);
        for (int start = 0; start < total; start += 512)
        {
            const int m = std::min (512, total - start);
            buf.setSize (4, m, false, false, true);
            for (int i = 0; i < m; ++i)
            {
                const double w = std::sin (kTwoPi * f * (start + i) / kFs);
                buf.setSample (0, i, (float) (main * w));
                buf.setSample (1, i, (float) (main * w));
                buf.setSample (2, i, (float) (side * w));
                buf.setSample (3, i, (float) (side * w));
            }
            p.processBlock (buf, midi);
            std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + m, y.begin() + start);
        }
        y.erase (y.begin(), y.begin() + lat);
        expectNear (toDb (amp (y, f) / main), -9.0, 0.2, "Sidechain drives compression", "dB");
        expectBelow (residualDb (y, { f }), -80.0, "Sidechain residual", "dB");
        p.releaseResources();
    }

    std::cout << "\n=== Result: " << (gFails == 0 ? "ALL PASS" : "FAILURES")
              << " (" << gFails << " failed of " << gChecks << ") ===\n\n";
    return gFails == 0 ? 0 : 1;
}
