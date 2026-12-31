/*
  Distortion and precision regression test for chouchouEQGate2.
  Reference signals have known frequency and amplitude. Each line prints the
  measured value and the accepted tolerance.

  The intended static response is the documented law
      gain_dB = min (0, amount * (level_dBFS - threshold_dBFS)),
  floored at -80 dB, applied to the tone as a whole.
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
    float amt = 0.8f, thr = -40.0f, att = 5.0f, rel = 80.0f, mix = 1.0f, makeup = 0.0f;
    bool ag = false;
    int fft = 2;
    double fs = kFs;
    int block = 512;
};

void setParam (NewProjectAudioProcessor& p, const char* id, float value)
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
    setParam (p, "amt", s.amt);
    setParam (p, "threshold", s.thr);
    setParam (p, "attack", s.att);
    setParam (p, "release", s.rel);
    setParam (p, "mix", s.mix);
    setParam (p, "makeup", s.makeup);
    setParam (p, "autoGain", s.ag ? 1.0f : 0.0f);
    setParam (p, "fftsize", (float) s.fft);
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

std::vector<float> tones (const std::vector<std::pair<double, double>>& list, double secs = 2.0, double fs = kFs)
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

// Amplitude of a coherent component in the last kN samples.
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

double idealGainDb (double levelDb, double thr, double amount)
{
    return std::max (-80.0, std::min (0.0, amount * (levelDb - thr)));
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
    std::cout << "\n=== chouchouEQGate2 Distortion SelfTest ===\n";

    std::cout << "\n[A] Latency and transparency with the gate fully open\n";
    for (int choice = 0; choice < 4; ++choice)
    {
        const int size = 512 << choice;
        Settings s;
        s.amt = 0.0f;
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
                     "Null test amt=0 FFT " + std::to_string (size), "dB");
    }
    for (double f : { 50.0, 997.0, 10007.0 })
    {
        Settings s;
        s.amt = 4.0f;
        s.thr = -60.0f;
        const auto x = tones ({ { f, fromDb (-6.0) } });
        const auto r = run (s, x);
        expectNear (toDb (amp (r.out, f) / fromDb (-6.0)), 0.0, 0.05, "Open gate gain " + str (f, 0) + " Hz", "dB");
        expectBelow (residualDb (r.out, { f }), -90.0, "Open gate residual " + str (f, 0) + " Hz", "dB");
    }

    std::cout << "\n[B] Harmonic distortion near and below threshold\n";
    for (double f : { 50.0, 110.0, 997.0, 3011.0, 8009.0 })
    {
        for (double rel : { 1.0, -1.0, -6.0 })
        {
            Settings s;
            s.amt = 2.0f;
            s.thr = -30.0f;
            const double level = -30.0 + rel;
            const auto r = run (s, tones ({ { f, fromDb (level) } }));
            const std::string tag = str (f, 0) + " Hz @ thr" + (rel >= 0 ? "+" : "") + str (rel, 0) + " dB";
            expectBelow (thdDb (r.out, f), -100.0, "THD " + tag, "dB");
            expectBelow (residualDb (r.out, { f }), -80.0, "THD+N " + tag, "dB");
            expectNear (toDb (amp (r.out, f) / fromDb (level)), idealGainDb (level, -30.0, 2.0), 0.2,
                        "Gain " + tag, "dB");
        }
    }

    std::cout << "\n[C] Hard gate and zero attack/release\n";
    {
        Settings s;
        s.amt = 20.0f;
        s.thr = -30.0f;
        s.att = 0.0f;
        s.rel = 0.0f;
        const double f = 997.0;
        auto r = run (s, tones ({ { f, fromDb (-29.0) } }));
        expectNear (toDb (amp (r.out, f) / fromDb (-29.0)), 0.0, 0.1, "Hard gate, tone 1 dB above threshold", "dB");
        expectBelow (residualDb (r.out, { f }), -80.0, "Hard gate residual above threshold", "dB");
        r = run (s, tones ({ { f, fromDb (-31.0) } }));
        expectNear (toDb (amp (r.out, f) / fromDb (-31.0)), -20.0, 0.5, "Hard gate, tone 1 dB below threshold", "dB");
        expectBelow (residualDb (r.out, { f }), -80.0, "Hard gate residual below threshold", "dB");
    }

    std::cout << "\n[D] Two-tone intermodulation\n";
    for (auto pair : { std::pair<double, double> { 60.0, 7000.0 }, { 1000.0, 1300.0 }, { 19000.0, 20000.0 } })
    {
        Settings s;
        s.amt = 2.0f;
        s.thr = -30.0f;
        const double a = fromDb (-33.0);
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
        Settings s;
        s.amt = 2.0f;
        s.thr = -30.0f;
        std::vector<std::pair<double, double>> list;
        std::vector<double> freqs;
        for (int h = 1; h <= 20; ++h)
        {
            list.push_back ({ f0 * h, fromDb (-36.0) });
            freqs.push_back (f0 * h);
        }
        const auto r = run (s, tones (list));
        const std::string tag = "20 harmonics of " + str (f0, 0) + " Hz";
        expectBelow (residualDb (r.out, freqs), -65.0, "Residual " + tag, "dB");
        double worst = 0.0;
        for (double f : freqs)
            worst = std::max (worst, std::abs (toDb (amp (r.out, f) / fromDb (-36.0)) + 12.0));
        expectBelow (worst, 0.5, "Worst gain error " + tag, "dB");
    }

    std::cout << "\n[E] Threshold calibration across FFT sizes and range\n";
    for (int choice = 0; choice < 4; ++choice)
    {
        Settings s;
        s.amt = 1.0f;
        s.thr = -30.0f;
        s.fft = choice;
        const int size = 512 << choice;
        expectNear (gainDb (s, 1500.0, -40.0), -10.0, 0.2, "Calibration FFT " + std::to_string (size), "dB");
        const auto bass = run (s, tones ({ { 40.0, fromDb (-40.0) } }));
        expectNear (toDb (amp (bass.out, 40.0) / fromDb (-40.0)), -10.0, 0.2, "40 Hz calibration FFT " + std::to_string (size), "dB");
        expectBelow (residualDb (bass.out, { 40.0 }), -80.0, "40 Hz residual FFT " + std::to_string (size), "dB");
    }
    {
        // Worst-case scalloping: halfway between two bins of FFT 2048.
        Settings s;
        s.amt = 1.0f;
        s.thr = -30.0f;
        const double f = 64.5 * kFs / 2048.0; // 1511.71875
        const auto x = tones ({ { f, fromDb (-40.0) } });
        const auto r = run (s, x);
        const int n = 4096 * 10;
        expectNear (toDb (amp (r.out, f, kFs, n) / fromDb (-40.0)), -10.0, 0.2, "Inter-bin tone calibration", "dB");
    }
    {
        Settings s;
        s.amt = 1.0f;
        s.thr = -110.0f;
        expectNear (gainDb (s, 1500.0, -120.0), -10.0, 0.2, "Threshold below -100 dBFS", "dB");
    }
    {
        Settings s;
        s.amt = 2.0f;
        s.thr = -30.0f;
        std::vector<float> x (96000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = (i & 1) ? -0.01f : 0.01f;
        const auto ny = run (s, x);
        expectNear (toDb (rms (ny.out, 40000, 88000) / 0.01), -20.0, 1.0, "Nyquist bin is gated", "dB");
    }

    std::cout << "\n[F] Frequency selectivity\n";
    for (double spacing : { 100.0, 200.0, 500.0 })
    {
        Settings s;
        s.amt = 2.0f;
        s.thr = -30.0f;
        const double f1 = 1000.0, f2 = 1000.0 + spacing;
        const double a1 = fromDb (-10.0), a2 = fromDb (-40.0);
        const auto r = run (s, tones ({ { f1, a1 }, { f2, a2 } }));
        const std::string tag = " (spacing " + str (spacing, 0) + " Hz)";
        expectNear (toDb (amp (r.out, f1) / a1), 0.0, 0.1, "Strong tone kept" + tag, "dB");
        expectNear (toDb (amp (r.out, f2) / a2), -20.0, 0.5, "Weak neighbour gated" + tag, "dB");
    }

    std::cout << "\n[G] Transients\n";
    {
        Settings s;
        s.amt = 4.0f;
        s.thr = -40.0f;
        s.att = 0.0f;
        s.rel = 0.0f;
        std::vector<float> x (48000, 0.0f);
        const int on = 12000, off = 24000;
        for (int i = on; i < off; ++i)
            x[(size_t) i] = (float) (fromDb (-6.0) * std::sin (kTwoPi * 1000.0 * i / kFs));
        const auto r = run (s, x);
        const double ref = rms (x, on + 2400, off - 2400);
        expectNear (toDb (rms (r.out, on + 2400, off - 2400) / ref), 0.0, 0.1, "Burst body gain", "dB");
        expectNear (toDb (rms (r.out, on, on + 480) / rms (x, on, on + 480)), 0.0, 1.0, "Burst onset (first 10 ms)", "dB");
        expectBelow (toDb (rms (r.out, on - 2048, on) / ref), -60.0, "Pre-echo before burst", "dB");
        expectBelow (toDb (rms (r.out, off, off + 2048) / ref), -60.0, "Post-ringing after burst", "dB");

        // Near threshold, a slow attack must still delay the opening of the gate.
        s.thr = -10.0f;
        const auto fast = run (s, x);
        s.att = 100.0f;
        const auto slow = run (s, x);
        const double onset = toDb (rms (slow.out, on + 480, on + 1920) / rms (fast.out, on + 480, on + 1920));
        expectBelow (onset, -3.0, "100 ms attack delays the opening vs 0 ms", "dB");
    }

    std::cout << "\n[H] Auto Gain\n";
    for (double f : { 50.0, 997.0 })
    {
        Settings s;
        s.amt = 1.5f;
        s.thr = -24.0f;
        s.ag = true;
        const double a = fromDb (-30.0);
        const auto r = run (s, tones ({ { f, a } }, 3.0));
        expectNear (toDb (amp (r.out, f) / a), 0.0, 1.0, "Auto Gain level " + str (f, 0) + " Hz", "dB");
        expectBelow (residualDb (r.out, { f }), -90.0, "Auto Gain residual " + str (f, 0) + " Hz", "dB");
    }

    {
        Settings s;
        s.amt = 2.0f;
        s.thr = -20.0f;
        s.ag = true;
        const auto r = run (s, tones ({ { 50.0, fromDb (-10.0) }, { 3000.0, fromDb (-30.0) } }, 3.0));
        expectBelow (residualDb (r.out, { 50.0, 3000.0 }), -90.0, "Auto Gain residual on mixed content", "dB");
    }

    std::cout << "\n[I] Noise gating character and stability\n";
    {
        Settings s;
        s.amt = 4.0f;
        s.thr = -55.0f;
        std::mt19937 g (11);
        std::normal_distribution<float> d (0.0f, 0.01f);
        std::vector<float> x (96000);
        for (auto& v : x) v = d (g);
        const auto r = run (s, x);
        const double cut = toDb (rms (r.out, 40000, 88000) / rms (x, 40000, 88000));
        // The previous per-bin gate measured -21.6 dB on this signal.
        expectNear (cut, -21.6, 3.0, "Noise floor attenuation keeps its character", "dB");
        // Frame-to-frame level fluctuation of the output.
        double sum = 0.0, sq = 0.0;
        int cnt = 0;
        for (int i = 40000; i + 1024 <= 88000; i += 1024)
        {
            const double l = toDb (rms (r.out, i, i + 1024));
            sum += l; sq += l * l; ++cnt;
        }
        const double sd = std::sqrt (std::max (0.0, sq / cnt - (sum / cnt) * (sum / cnt)));
        expectBelow (sd, 3.0, "Gated noise level fluctuation (std)", "dB");
    }

    std::cout << "\n[J] Other sample rate\n";
    {
        Settings s;
        s.amt = 1.0f;
        s.thr = -30.0f;
        s.fs = 96000.0;
        const double f = 1000.0, a = fromDb (-40.0);
        const auto r = run (s, tones ({ { f, a } }, 2.0, 96000.0));
        expectNear (toDb (amp (r.out, f, 96000.0, 96000) / a), -10.0, 0.2, "Calibration at 96 kHz", "dB");
    }

    std::cout << "\n=== Result: " << (gFails == 0 ? "ALL PASS" : "FAILURES")
              << " (" << gFails << " failed of " << gChecks << ") ===\n\n";
    return gFails == 0 ? 0 : 1;
}
