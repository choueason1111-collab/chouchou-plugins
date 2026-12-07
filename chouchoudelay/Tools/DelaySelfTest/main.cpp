/*
  Offline self-test for chouchouDelay.

  Verifies:
    - echo positions (n * interval), including 1-sample and 10 s intervals
    - echo count, decay (-80 dB at decay time, down to 10 us), per-echo on/off and level
    - per-echo time offset (% of interval)
    - buffer sizing from the echo count, background resize with history kept,
      no allocation inside processBlock
    - per-echo pitch shift (+12 / -12 semitones)
    - dry/wet mix, finite output, no discontinuities while parameters move
*/

#include "PluginProcessor.h"
#include <atomic>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <new>
#include <random>
#include <string>
#include <vector>

//==============================================================================
namespace
{
    std::atomic<long> gAllocs { 0 };
    thread_local bool gCountAllocs = false;

    void* countedAlloc (std::size_t n)
    {
        if (gCountAllocs)
            ++gAllocs;
        if (void* p = std::malloc (n == 0 ? 1 : n))
            return p;
        throw std::bad_alloc();
    }
}

void* operator new (std::size_t n)                               { return countedAlloc (n); }
void* operator new[] (std::size_t n)                             { return countedAlloc (n); }
void* operator new (std::size_t n, const std::nothrow_t&) noexcept   { try { return countedAlloc (n); } catch (...) { return nullptr; } }
void* operator new[] (std::size_t n, const std::nothrow_t&) noexcept { try { return countedAlloc (n); } catch (...) { return nullptr; } }
void operator delete (void* p) noexcept                          { std::free (p); }
void operator delete[] (void* p) noexcept                        { std::free (p); }
void operator delete (void* p, std::size_t) noexcept             { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept           { std::free (p); }

//==============================================================================
namespace
{
    using Proc = ChouchouDelayAudioProcessor;
    constexpr double kSr = 48000.0;
    constexpr int kBs = 512;
    int gFails = 0;

    void expect (bool ok, const std::string& name, const std::string& detail = {})
    {
        std::cout << (ok ? "  PASS  " : "  FAIL  ") << name;
        if (! detail.empty()) std::cout << "  (" << detail << ")";
        std::cout << "\n";
        if (! ok) ++gFails;
    }

    std::string num (double v, int d = 6) { return juce::String (v, d).toStdString(); }

    void setParam (Proc& p, const juce::String& id, float value)
    {
        if (auto* param = p.getAPVTS().getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
        else
            expect (false, "parameter exists: " + id.toStdString());
    }

    void resetEchoParams (Proc& p)
    {
        for (int e = 1; e <= Proc::kMaxEchoes; ++e)
        {
            setParam (p, Proc::idOn (e), 1.0f);
            setParam (p, Proc::idLevel (e), 0.0f);
            setParam (p, Proc::idPitch (e), 0.0f);
            setParam (p, Proc::idFine (e), 0.0f);
            setParam (p, Proc::idOffset (e), 0.0f);
            setParam (p, Proc::idTimeMs (e), (float) (e * 250));
            setParam (p, Proc::idFeedback (e), 0.0f);
            setParam (p, Proc::idLowCut (e), 20.0f);
            setParam (p, Proc::idHighCut (e), 20000.0f);
            setParam (p, Proc::idGateOn (e), 0.0f);
            setParam (p, Proc::idCompOn (e), 0.0f);
            setParam (p, Proc::idInsBypass (e), 0.0f);
        }
    }

    float rmsOf (const std::vector<float>& v, size_t from, size_t to)
    {
        double s = 0.0;
        const size_t n = to > from ? to - from : 0;
        if (n == 0) return 0.0f;
        for (size_t i = from; i < to; ++i)
            s += (double) v[i] * (double) v[i];
        return (float) std::sqrt (s / (double) n);
    }

    std::vector<float> sine (size_t length, float hz, float amp)
    {
        std::vector<float> v (length);
        const double w = juce::MathConstants<double>::twoPi * (double) hz / kSr;
        double ph = 0.0;
        for (size_t i = 0; i < length; ++i)
        {
            v[i] = amp * (float) std::sin (ph);
            ph += w;
            if (ph > juce::MathConstants<double>::twoPi)
                ph -= juce::MathConstants<double>::twoPi;
        }
        return v;
    }

    class TestGainPlugin : public juce::AudioPluginInstance
    {
    public:
        float gain = 0.25f;

        void fillInPluginDescription (juce::PluginDescription& d) const override
        {
            d.name = "TestGain";
            d.pluginFormatName = "Internal";
            d.manufacturerName = "test";
            d.version = "1.0";
            d.category = "Fx";
            d.uniqueId = (int) 0x74657374;
        }

        const juce::String getName() const override { return "TestGain"; }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { b.applyGain (gain); }
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        bool isMidiEffect() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock& dest) override { dest.append (&gain, sizeof (gain)); }
        void setStateInformation (const void* data, int size) override
        {
            if (size >= (int) sizeof (float))
                std::memcpy (&gain, data, sizeof (float));
        }
        bool isBusesLayoutSupported (const BusesLayout& layouts) const override
        {
            return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet()
                && (layouts.getMainOutputChannelSet() == juce::AudioChannelSet::mono()
                    || layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo());
        }
    };

    void configure (Proc& p, int count, float intervalSec, float decaySec, float mixPct)
    {
        resetEchoParams (p);
        setParam (p, "echoCount", (float) count);
        setParam (p, "interval", intervalSec);
        setParam (p, "decay", decaySec);
        setParam (p, "mix", mixPct);
        setParam (p, "tempoMode", 0.0f);
        // Manual mode uses per-echo timeMs; mirror the old n*interval spacing.
        for (int e = 1; e <= Proc::kMaxEchoes; ++e)
            setParam (p, Proc::idTimeMs (e), (float) juce::jmax (Proc::kMinTimeMs, (double) e * (double) intervalSec * 1000.0));
    }

    /** Near-live wet path: ~1-sample delay, 100% mix, long decay. */
    void configureNearLive (Proc& p)
    {
        configure (p, 1, (float) (1.0 / kSr), 60.0f, 100.0f);
        setParam (p, Proc::idOn (1), 1.0f);
        setParam (p, Proc::idLevel (1), 0.0f);
        setParam (p, Proc::idTimeMs (1), (float) (1000.0 / kSr));
    }

    // Renders `input` (fed to both channels) and returns channel 0 and channel 1.
    std::vector<float> render (Proc& p, const std::vector<float>& input, std::vector<float>* right = nullptr)
    {
        std::vector<float> out (input.size());
        if (right) right->assign (input.size(), 0.0f);
        juce::AudioBuffer<float> buf (2, kBs);
        juce::MidiBuffer midi;

        for (size_t start = 0; start < input.size(); start += kBs)
        {
            const int n = (int) std::min ((size_t) kBs, input.size() - start);
            buf.setSize (2, n, false, false, true);
            for (int i = 0; i < n; ++i)
            {
                buf.setSample (0, i, input[start + (size_t) i]);
                buf.setSample (1, i, input[start + (size_t) i]);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < n; ++i)
            {
                out[start + (size_t) i] = buf.getSample (0, i);
                if (right) (*right)[start + (size_t) i] = buf.getSample (1, i);
            }
        }
        return out;
    }

    std::vector<float> impulse (size_t length)
    {
        std::vector<float> v (length, 0.0f);
        v[0] = 1.0f;
        return v;
    }

    float expectedDecay (double delaySamples, double decaySec)
    {
        return (float) std::pow (10.0, -4.0 * (delaySamples / kSr) / decaySec);
    }

    double maxAbsExcept (const std::vector<float>& v, const std::vector<size_t>& skip)
    {
        double m = 0.0;
        for (size_t i = 0; i < v.size(); ++i)
        {
            bool s = false;
            for (auto k : skip) if (k == i) { s = true; break; }
            if (! s) m = std::max (m, (double) std::abs (v[i]));
        }
        return m;
    }

    double measureFrequency (const std::vector<float>& v, size_t from, size_t to)
    {
        int crossings = 0;
        size_t first = 0, last = 0;
        for (size_t i = from + 1; i < to; ++i)
        {
            if (v[i - 1] < 0.0f && v[i] >= 0.0f)
            {
                if (crossings == 0) first = i;
                last = i;
                ++crossings;
            }
        }
        if (crossings < 2) return 0.0;
        return (crossings - 1) * kSr / (double) (last - first);
    }
}

//==============================================================================
int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::cout << "\n=== chouchouDelay self-test ===  SR=" << kSr << "\n";

    // -------------------------------------------------------------------------
    std::cout << "\n[1] Echo positions = n * interval\n";
    {
        Proc p;
        configure (p, 4, 0.25f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (52000));
        std::vector<size_t> pos;
        bool allOk = true;
        std::string detail;
        for (int n = 1; n <= 4; ++n)
        {
            const size_t k = (size_t) (n * 12000);
            pos.push_back (k);
            const float g = expectedDecay ((double) k, 60.0);
            if (std::abs (out[k] - g) > 1.0e-5f) { allOk = false; detail += "echo" + std::to_string (n) + "=" + num (out[k]) + " "; }
        }
        expect (allOk, "4 echoes at 12000/24000/36000/48000 with decay gain", detail);
        expect (maxAbsExcept (out, pos) < 1.0e-6, "No energy outside echo positions", "max=" + num (maxAbsExcept (out, pos), 9));
    }
    {
        Proc p;
        configure (p, 3, (float) (1.0 / kSr), 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        expect (p.getEchoDelaySamples (1) == 1.0 && p.getEchoDelaySamples (3) == 3.0, "1-sample interval maps to delays 1,2,3",
                "d1=" + num (p.getEchoDelaySamples (1), 1));
        auto out = render (p, impulse (64));
        expect (out[0] == 0.0f && out[1] > 0.99f && out[2] > 0.99f && out[3] > 0.99f && std::abs (out[4]) < 1.0e-7f,
                "1-sample interval: output at samples 1,2,3 only",
                "o0=" + num (out[0]) + " o1=" + num (out[1]) + " o3=" + num (out[3]) + " o4=" + num (out[4]));
    }
    {
        Proc p;
        configure (p, 1, 10.0f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (480600));
        const float g = expectedDecay (480000.0, 60.0);
        expect (std::abs (out[480000] - g) < 1.0e-5f && maxAbsExcept (out, { 480000 }) < 1.0e-6,
                "10 s interval: single echo at sample 480000", "o=" + num (out[480000]) + " expect=" + num (g));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[2] Echo count honoured\n";
    {
        Proc p;
        configure (p, 3, 0.1f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (48000));
        double after = 0.0;
        for (size_t i = 3 * 4800 + 1; i < out.size(); ++i) after = std::max (after, (double) std::abs (out[i]));
        expect (out[14400] > 0.1f && after < 1.0e-7, "3 echoes, nothing after echo 3", "after=" + num (after, 9));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[3] Decay: -80 dB at the decay time\n";
    {
        Proc p;
        configure (p, 6, 0.1f, 0.5f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (32000));
        expect (std::abs (out[24000] - 1.0e-4f) < 1.0e-4f * 0.01f, "Echo at t = decay (0.5 s) is -80 dB",
                "gain=" + num (out[24000], 9) + " (" + num (juce::Decibels::gainToDecibels (out[24000]), 2) + " dB)");
        bool ok = true; std::string d;
        for (int n = 1; n <= 6; ++n)
        {
            const float g = expectedDecay (n * 4800.0, 0.5);
            if (std::abs (out[(size_t) n * 4800] - g) > g * 0.001f + 1.0e-8f) { ok = false; d += std::to_string (n) + " "; }
        }
        expect (ok, "Intermediate echoes follow 10^(-4 t / decay)", d);
    }
    {
        Proc p;
        auto* decayParam = dynamic_cast<juce::RangedAudioParameter*> (p.getAPVTS().getParameter ("decay"));
        const float lo = decayParam->getNormalisableRange().start;
        expect (std::abs (lo - 1.0e-5f) < 1.0e-9f, "Decay minimum is 10 us", "min=" + num (lo * 1.0e6, 3) + " us");
        expect (decayParam->getText (0.0f, 0) == "10.0 us", "Minimum decay displays as 10.0 us",
                decayParam->getText (0.0f, 0).toStdString());
        expect (std::abs (decayParam->getValueForText ("48 smp") - decayParam->convertTo0to1 (0.001f)) < 1.0e-4f,
                "Decay text accepts samples (48 smp = 1 ms)");
    }
    {
        Proc p;
        configure (p, 4, 0.001f, 0.002f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (512));
        const float g1 = expectedDecay (48.0, 0.002);
        expect (std::abs (out[96] - 1.0e-4f) < 1.0e-6f && std::abs (out[48] - g1) < 1.0e-6f,
                "Short decay 2 ms: echo at 2 ms is -80 dB, echo at 1 ms is -40 dB",
                "o48=" + num (out[48], 7) + " o96=" + num (out[96], 9));
    }
    {
        Proc p;
        configure (p, 32, (float) (1.0 / kSr), (float) Proc::kMinDecaySeconds, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (256));
        double mx = 0.0;
        bool finite = true;
        for (float v : out) { mx = std::max (mx, (double) std::abs (v)); if (! std::isfinite (v)) finite = false; }
        expect (finite && mx < 1.0e-7, "Minimum decay (10 us) with 1-sample interval: echoes already below -80 dB",
                "max=" + num (mx, 9));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[4] Per-echo on/off, level, offset\n";
    {
        Proc p;
        configure (p, 4, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idOn (3), 0.0f);
        setParam (p, Proc::idLevel (2), -6.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (24000));
        expect (out[14400] == 0.0f, "Disabled echo 3 is silent", "o=" + num (out[14400], 9));
        const float g1 = expectedDecay (4800.0, 60.0), g2 = expectedDecay (9600.0, 60.0), g4 = expectedDecay (19200.0, 60.0);
        expect (std::abs (out[4800] - g1) < 1.0e-5f && std::abs (out[19200] - g4) < 1.0e-5f, "Other echoes unchanged");
        const float ratio = out[9600] / g2;
        expect (std::abs (ratio - 0.5f) < 0.005f, "Echo 2 at -6 dB has about half amplitude", "ratio=" + num (ratio, 5));
    }
    for (float pct : { 1.0f, -1.0f })
    {
        Proc p;
        configure (p, 3, 1.0f, 60.0f, 100.0f);
        setParam (p, Proc::idOffset (3), pct);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (150000));
        // Manual: seconds = timeMs/1000 * (1 + offset%/100); timeMs=3000 for echo 3.
        const size_t expectPos = pct > 0 ? 145440 : 142560;
        size_t peak = 100000;
        for (size_t i = 100000; i < out.size(); ++i) if (std::abs (out[i]) > std::abs (out[peak])) peak = i;
        expect (peak == expectPos && std::abs (out[144000]) < 1.0e-7f,
                "Echo 3 offset " + num (pct, 1) + "% of Manual time lands at " + std::to_string (expectPos),
                "peak=" + std::to_string (peak) + " delay=" + num (p.getEchoDelaySamples (3), 1));
        expect (std::abs (out[48000] - expectedDecay (48000.0, 60.0)) < 1.0e-5f
                    && std::abs (out[96000] - expectedDecay (96000.0, 60.0)) < 1.0e-5f,
                "Echoes 1 and 2 unaffected by echo 3 offset",
                "o1=" + num (out[48000]) + " o2=" + num (out[96000]));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[4d] Buffer sized from echo count, background resize\n";
    {
        Proc p;
        configure (p, 32, 0.25f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        expect (p.getBufferLengthSamples() == Proc::computeBufferLength (32, kSr) && p.getBufferCapacityEchoes() == 32,
                "32 echoes: buffer length matches formula",
                std::to_string (p.getBufferLengthSamples()) + " smp, " + num ((double) p.getBufferBytes() / 1048576.0, 1) + " MB");

        juce::AudioBuffer<float> buf (2, kBs);
        juce::MidiBuffer midi;
        double phase = 0.0;
        bool finite = true;
        float peakAbs = 0.0f;

        auto runUntil = [&] (int target, bool feedImpulse) -> bool
        {
            bool first = feedImpulse;
            for (int iter = 0; iter < 4000; ++iter)
            {
                for (int i = 0; i < kBs; ++i)
                {
                    float s = 0.1f * (float) std::sin (phase);
                    phase += 2.0 * juce::MathConstants<double>::pi * 220.0 / kSr;
                    if (first && i == 0) s = 1.0f;
                    buf.setSample (0, i, s);
                    buf.setSample (1, i, s);
                }
                first = false;
                gCountAllocs = true;
                p.processBlock (buf, midi);
                gCountAllocs = false;
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < kBs; ++i)
                    {
                        const float v = buf.getSample (c, i);
                        if (! std::isfinite (v)) finite = false;
                        peakAbs = std::max (peakAbs, std::abs (v));
                    }
                if (p.getBufferCapacityEchoes() == target && ! p.isBufferResizePending())
                    return true;
                juce::Thread::sleep (2);
            }
            return false;
        };

        gAllocs = 0;
        setParam (p, "echoCount", 4.0f);
        const bool shrunk = runUntil (4, false);
        expect (shrunk && p.getBufferLengthSamples() == Proc::computeBufferLength (4, kSr),
                "32 -> 4 echoes: buffer shrinks to formula",
                std::to_string (p.getBufferLengthSamples()) + " smp, " + num ((double) p.getBufferBytes() / 1048576.0, 1) + " MB");

        setParam (p, "echoCount", 16.0f);
        const bool grown = runUntil (16, false);
        expect (grown && p.getBufferLengthSamples() == Proc::computeBufferLength (16, kSr),
                "4 -> 16 echoes: buffer grows to formula",
                std::to_string (p.getBufferLengthSamples()) + " smp, " + num ((double) p.getBufferBytes() / 1048576.0, 1) + " MB");

        expect (gAllocs.load() == 0, "No allocation inside processBlock during resizes", "allocs=" + std::to_string (gAllocs.load()));
        expect (finite && peakAbs < 4.0f, "Output finite and bounded during swaps", "peak=" + num (peakAbs, 4));

        for (int n : { 1, 4, 8, 16, 32 })
            std::cout << "        info: " << n << " echoes -> "
                      << num ((double) Proc::computeBufferLength (n, kSr) * 2.0 * 4.0 / 1048576.0, 1) << " MB stereo @48k\n";
    }
    {
        // History survives a resize: impulse, then grow 2 -> 6 while echoes are pending.
        Proc p;
        configure (p, 2, 0.5f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        std::vector<float> in (8 * 48000, 0.0f);
        in[0] = 1.0f;
        std::vector<float> out (in.size());
        juce::AudioBuffer<float> buf (2, kBs);
        juce::MidiBuffer midi;
        bool requested = false;
        for (size_t start = 0; start < in.size(); start += kBs)
        {
            if (! requested && start >= 4800) { setParam (p, "echoCount", 6.0f); requested = true; }
            for (int i = 0; i < kBs; ++i) { buf.setSample (0, i, in[start + (size_t) i]); buf.setSample (1, i, in[start + (size_t) i]); }
            p.processBlock (buf, midi);
            for (int i = 0; i < kBs; ++i) out[start + (size_t) i] = buf.getSample (0, i);
            juce::Thread::sleep (1);
        }
        bool ok = true; std::string d;
        for (int n = 1; n <= 6; ++n)
        {
            const size_t k = (size_t) n * 24000;
            if (std::abs (out[k] - expectedDecay ((double) k, 60.0)) > 1.0e-4f) { ok = false; d += std::to_string (n) + "=" + num (out[k], 4) + " "; }
        }
        expect (p.getBufferCapacityEchoes() == 6, "Resize 2 -> 6 completed while playing");
        expect (ok, "Impulse history kept across resize: all 6 echoes present", d);
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[5] Per-echo pitch shift\n";
    for (float semis : { 12.0f, -12.0f, 7.0f })
    {
        Proc p;
        configure (p, 1, 0.2f, 60.0f, 100.0f);
        setParam (p, Proc::idPitch (1), semis);
        p.prepareToPlay (kSr, kBs);
        std::vector<float> in (2 * 48000);
        for (size_t i = 0; i < in.size(); ++i)
            in[i] = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (double) i / kSr);
        auto out = render (p, in);
        const double f = measureFrequency (out, 24000, 96000);
        const double expectF = 1000.0 * std::pow (2.0, semis / 12.0);
        expect (std::abs (f - expectF) / expectF < 0.03, "Pitch " + num (semis, 0) + " st: 1 kHz -> " + num (expectF, 1) + " Hz",
                "measured " + num (f, 1) + " Hz");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[6] Dry / wet mix\n";
    {
        Proc p;
        configure (p, 4, 0.01f, 60.0f, 0.0f);
        p.prepareToPlay (kSr, kBs);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> dist (-0.8f, 0.8f);
        std::vector<float> in (20000);
        for (auto& v : in) v = dist (rng);
        auto out = render (p, in);
        bool same = true;
        for (size_t i = 0; i < in.size(); ++i) if (out[i] != in[i]) { same = false; break; }
        expect (same, "Mix 0% output equals dry input exactly");
    }
    {
        Proc p;
        configure (p, 2, 0.01f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (2000));
        expect (out[0] == 0.0f && out[480] > 0.9f, "Mix 100%: no dry, wet present", "o0=" + num (out[0], 9));
    }
    {
        Proc p;
        configure (p, 1, 0.01f, 60.0f, 50.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (1000));
        const float c = std::cos (0.5f * juce::MathConstants<float>::halfPi);
        expect (std::abs (out[0] - c) < 1.0e-5f, "Mix 50%: equal-power dry gain 0.707", "o0=" + num (out[0], 5));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[7] Stability while parameters move\n";
    {
        Proc p;
        configure (p, 8, 0.05f, 4.0f, 70.0f);
        setParam (p, Proc::idPitch (2), 5.0f);
        setParam (p, Proc::idPitch (5), -7.0f);
        p.prepareToPlay (kSr, kBs);

        juce::AudioBuffer<float> buf (2, kBs);
        juce::MidiBuffer midi;
        std::mt19937 rng (3);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double phase = 0.0;
        float prev = 0.0f, maxJump = 0.0f, peak = 0.0f;
        bool finite = true;

        for (int blk = 0; blk < 500; ++blk)
        {
            if (blk % 10 == 0)
            {
                const int e = 1 + (int) (u (rng) * 7.99f);
                setParam (p, Proc::idLevel (e), -30.0f + 36.0f * u (rng));
                setParam (p, Proc::idOffset (e), -50.0f + 100.0f * u (rng));
                setParam (p, Proc::idOn (1 + (int) (u (rng) * 7.99f)), u (rng) > 0.3f ? 1.0f : 0.0f);
                setParam (p, "interval", 0.045f + 0.01f * u (rng));
                setParam (p, "mix", 100.0f * u (rng));
            }
            for (int i = 0; i < kBs; ++i)
            {
                const float s = 0.3f * (float) std::sin (phase);
                phase += 2.0 * juce::MathConstants<double>::pi * 200.0 / kSr;
                buf.setSample (0, i, s);
                buf.setSample (1, i, s);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < kBs; ++i)
            {
                const float v = buf.getSample (0, i);
                if (! std::isfinite (v) || std::fpclassify (v) == FP_SUBNORMAL) finite = false;
                maxJump = std::max (maxJump, std::abs (v - prev));
                peak = std::max (peak, std::abs (v));
                prev = v;
            }
        }
        expect (finite, "No NaN / inf / denormals");
        expect (maxJump < 0.25f, "No discontinuities while parameters change", "max step=" + num (maxJump, 4) + " peak=" + num (peak, 3));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[8] Pan, tap tempo, rhythms, real-time tempo\n";
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idPan (1), -1.0f);
        p.prepareToPlay (kSr, kBs);
        std::vector<float> right;
        auto left = render (p, impulse (8000), &right);
        expect (left[4800] > 0.5f && std::abs (right[4800]) < 1.0e-5f, "Pan full left: echo on the left only",
                "L=" + num (left[4800]) + " R=" + num (right[4800], 8));
    }
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idPan (1), 1.0f);
        p.prepareToPlay (kSr, kBs);
        std::vector<float> right;
        auto left = render (p, impulse (8000), &right);
        expect (std::abs (left[4800]) < 1.0e-5f && right[4800] > 0.5f, "Pan full right: echo on the right only",
                "L=" + num (left[4800], 8) + " R=" + num (right[4800]));
    }
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idRhythm (1), 0.0f);
        setParam (p, Proc::idRhythmCount (1), 1.0f);
        p.prepareToPlay (kSr, kBs);
        expect (std::abs (p.getEchoDelaySamples (1) - 4800.0) < 1.0, "Manuel ignores the rhythm and keeps the interval",
                "d=" + num (p.getEchoDelaySamples (1), 1));
    }
    {
        Proc p;
        configure (p, 3, 0.25f, 60.0f, 100.0f);
        setParam (p, "tempoMode", 2.0f);
        p.tapTempoAt (10000);
        p.tapTempoAt (10500);
        p.prepareToPlay (kSr, kBs);
        expect (std::abs (p.getTapBpm() - 120.0f) < 0.01f, "Two taps 500 ms apart read exactly 120 BPM",
                num (p.getTapBpm(), 1) + " BPM");
        setParam (p, Proc::idRhythm (1), 1.0f);
        setParam (p, Proc::idRhythmCount (1), 1.0f);
        setParam (p, Proc::idRhythm (2), 0.0f);
        setParam (p, Proc::idRhythmCount (2), 1.0f);
        setParam (p, Proc::idRhythm (3), 5.0f);
        setParam (p, Proc::idRhythmCount (3), 1.0f);
        const double d1 = p.getEchoDelaySamples (1);
        const double d2 = p.getEchoDelaySamples (2);
        const double d3 = p.getEchoDelaySamples (3);
        expect (std::abs (d1 - 0.5 * kSr) < 800.0, "Espace: echo 1 noire is one beat", "d=" + num (d1, 0));
        expect (std::abs (d2 - 1.0 * kSr) < 1600.0, "Espace: echo 2 blanche is two beats", "d=" + num (d2, 0));
        expect (std::abs (d3 - kSr / 32.0) < 80.0, "Espace: echo 3 quadruple croche is 1/64", "d=" + num (d3, 0));

        setParam (p, Proc::idRhythm (1), 2.0f);
        setParam (p, Proc::idRhythmCount (1), 1.0f);
        setParam (p, Proc::idTuplet (1), 1.0f);
        const double triplet = p.getEchoDelaySamples (1);
        const double beatSamples = 60.0 / (double) p.getCurrentBpm() * kSr;
        const double eighthTriplet = beatSamples * 0.5 * (2.0 / 3.0);
        expect (std::abs (triplet - eighthTriplet) < 40.0, "Triplet eighth is 2/3 of a straight eighth",
                "d=" + num (triplet, 0));

        setParam (p, Proc::idTuplet (1), 2.0f);
        const double quin = p.getEchoDelaySamples (1);
        const double eighthQuin = beatSamples * 0.5 * (4.0 / 5.0);
        expect (std::abs (quin - eighthQuin) < 40.0, "Quintuplet eighth is 4/5 of a straight eighth",
                "d=" + num (quin, 0));

        setParam (p, Proc::idRhythm (1), 1.0f);
        setParam (p, Proc::idRhythmCount (1), 1.0f);
        setParam (p, Proc::idTuplet (1), 0.0f);
        auto out = render (p, impulse (52000));
        const size_t k1 = (size_t) std::llround (d1);
        expect (out[k1] > 0.5f, "The noire echo is audible at its rhythmic time", "o=" + num (out[k1]));
    }
    {
        Proc p;
        configure (p, 1, 0.25f, 60.0f, 100.0f);
        setParam (p, "tempoMode", 1.0f);
        p.prepareToPlay (kSr, kBs);
        std::vector<float> clicks ((size_t) (kSr * 6.0), 0.0f);
        const int period = (int) std::lround (0.6 * kSr);
        for (int i = 0; i + 8 < (int) clicks.size(); i += period)
            clicks[(size_t) i] = 1.0f;
        render (p, clicks);
        expect (std::abs (p.getDetectedBpm() - 100.0f) < 6.0f, "Temps reel locks onto clicks at 100 BPM",
                num (p.getDetectedBpm(), 1) + " BPM");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX0] Wet path with all FX off matches impulse echoes\n";
    {
        Proc p;
        configure (p, 4, 0.25f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        expect (p.getFxLatencySamples() == 0, "No FX latency when Gate/Comp/Insert off");
        auto out = render (p, impulse (52000));
        const size_t k = 12000;
        const float g = expectedDecay ((double) k, 60.0);
        expect (std::abs (out[k] - g) < 1.0e-5f, "Echo 1 intact with FX off", "o=" + num (out[k]));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX1] gateOn{e} is per-echo\n";
    {
        Proc p;
        configure (p, 2, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, Proc::idGateOn (2), 0.0f);
        setParam (p, "gateAmt", 8.0f);
        setParam (p, "gateThresh", -20.0f);
        setParam (p, "gateAtk", 0.0f);
        setParam (p, "gateRel", 0.0f);
        setParam (p, "gateMix", 1.0f);
        setParam (p, "gateAutoGain", 0.0f);
        setParam (p, "gateFft", 0.0f); // 512
        p.prepareToPlay (kSr, kBs);
        expect (p.isEchoGateOn (1) && ! p.isEchoGateOn (2), "gateOn flags per echo");
        expect (p.getFxLatencySamples() >= 512, "Gate reports FFT latency",
                "lat=" + std::to_string (p.getFxLatencySamples()));
    }
    {
        // Real isolation: the same quiet tone is gated on echo 1 and untouched on echo 2.
        Proc p;
        configure (p, 2, 0.5f, 60.0f, 100.0f);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, "gateAmt", 6.0f);
        setParam (p, "gateThresh", -30.0f);
        setParam (p, "gateAtk", 0.0f);
        setParam (p, "gateRel", 0.0f);
        setParam (p, "gateMix", 1.0f);
        setParam (p, "gateAutoGain", 0.0f);
        setParam (p, "gateFft", 0.0f);
        const size_t N = 96000;
        const auto tone = sine (N, 1000.0f, juce::Decibels::decibelsToGain (-50.0f));

        setParam (p, Proc::idOn (2), 0.0f);
        p.prepareToPlay (kSr, kBs);
        auto only1 = render (p, tone);
        const float db1 = juce::Decibels::gainToDecibels (rmsOf (only1, 60000, N), -120.0f);

        Proc q;
        configure (q, 2, 0.5f, 60.0f, 100.0f);
        setParam (q, Proc::idGateOn (1), 1.0f);
        setParam (q, "gateAmt", 6.0f);
        setParam (q, "gateThresh", -30.0f);
        setParam (q, "gateAtk", 0.0f);
        setParam (q, "gateRel", 0.0f);
        setParam (q, "gateFft", 0.0f);
        setParam (q, Proc::idOn (1), 0.0f);
        q.prepareToPlay (kSr, kBs);
        auto only2 = render (q, tone);
        const float db2 = juce::Decibels::gainToDecibels (rmsOf (only2, 60000, N), -120.0f);
        expect (db1 < -56.0f, "Gate on echo 1 attenuates its quiet tone", "echo1=" + num (db1, 1) + " dB");
        expect (db2 > -55.5f && db2 < -53.0f, "Echo 2 without gate is untouched (-53 dB rms - 1.3 dB decay)", "echo2=" + num (db2, 1) + " dB");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX2] Gate cuts quiet, not loud (near-live path)\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, "gateAmt", 4.0f);
        setParam (p, "gateThresh", -30.0f);
        setParam (p, "gateAtk", 0.0f);
        setParam (p, "gateRel", 0.0f);
        setParam (p, "gateMix", 1.0f);
        setParam (p, "gateMakeup", 0.0f);
        setParam (p, "gateAutoGain", 0.0f);
        setParam (p, "gateFft", 0.0f);
        p.prepareToPlay (kSr, kBs);

        const size_t N = 48000;
        auto loud = render (p, sine (N, 1000.0f, juce::Decibels::decibelsToGain (-6.0f)));
        const float loudDb = juce::Decibels::gainToDecibels (rmsOf (loud, N / 2, N), -120.0f);
        expect (std::abs (loudDb - (-6.0f)) < 4.0f, "Loud tone stays near input",
                "out=" + num (loudDb, 1) + " dB");

        auto quiet = render (p, sine (N, 1000.0f, juce::Decibels::decibelsToGain (-50.0f)));
        const float quietDb = juce::Decibels::gainToDecibels (rmsOf (quiet, N / 2, N), -120.0f);
        expect (quietDb < -53.0f, "Quiet tone is gated down", "out=" + num (quietDb, 1) + " dB");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX3] Gate Auto Gain restores level\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, "gateAmt", 1.5f);
        setParam (p, "gateThresh", -24.0f);
        setParam (p, "gateAtk", 0.0f);
        setParam (p, "gateRel", 0.0f);
        setParam (p, "gateMix", 1.0f);
        setParam (p, "gateMakeup", 0.0f);
        setParam (p, "gateFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        const float amp = juce::Decibels::decibelsToGain (-30.0f);
        const size_t N = 60000;

        setParam (p, "gateAutoGain", 0.0f);
        auto gated = render (p, sine (N, 1000.0f, amp));
        const float gatedDb = juce::Decibels::gainToDecibels (rmsOf (gated, N / 2, N), -120.0f);

        setParam (p, "gateAutoGain", 1.0f);
        auto ag = render (p, sine (N, 1000.0f, amp));
        const float agDb = juce::Decibels::gainToDecibels (rmsOf (ag, N / 2, N), -120.0f);

        expect (gatedDb < -32.0f, "Without Auto Gain, gated quieter", "out=" + num (gatedDb, 1));
        expect (std::abs (agDb - (-30.0f)) < 5.0f, "With Auto Gain ≈ input", "out=" + num (agDb, 1));
        expect (rmsOf (ag, N / 2, N) > rmsOf (gated, N / 2, N) * 1.2f, "Auto Gain raises vs gated-only");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX4] compOn{e} isolates compression\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idCompOn (1), 1.0f);
        setParam (p, Proc::idCompOn (2), 0.0f);
        setParam (p, "compHighThresh", -24.0f);
        setParam (p, "compDownRatio", 8.0f);
        setParam (p, "compUpRatio", 1.0f); // boost bypass
        setParam (p, "compGrAtk", 0.0f);
        setParam (p, "compGrRel", 0.0f);
        setParam (p, "compSpeed", 100.0f);
        setParam (p, "compMix", 1.0f);
        setParam (p, "compMakeup", 0.0f);
        setParam (p, "compAutoGain", 0.0f);
        setParam (p, "compFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        expect (p.isEchoCompOn (1) && ! p.isEchoCompOn (2), "compOn flags per echo");

        const size_t N = 48000;
        const float amp = juce::Decibels::decibelsToGain (-6.0f);
        auto out = render (p, sine (N, 1000.0f, amp));
        const float outDb = juce::Decibels::gainToDecibels (rmsOf (out, N / 2, N), -120.0f);
        expect (outDb < -8.0f, "Comp reduces loud tone", "out=" + num (outDb, 1) + " dB");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX5] Comp Auto Gain restores level\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idCompOn (1), 1.0f);
        setParam (p, "compHighThresh", -24.0f);
        setParam (p, "compDownRatio", 8.0f);
        setParam (p, "compUpRatio", 1.0f);
        setParam (p, "compGrAtk", 0.0f);
        setParam (p, "compGrRel", 0.0f);
        setParam (p, "compSpeed", 100.0f);
        setParam (p, "compMix", 1.0f);
        setParam (p, "compMakeup", 0.0f);
        setParam (p, "compFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        const float amp = juce::Decibels::decibelsToGain (-6.0f);
        const size_t N = 60000;

        setParam (p, "compAutoGain", 0.0f);
        auto compressed = render (p, sine (N, 1000.0f, amp));
        const float cDb = juce::Decibels::gainToDecibels (rmsOf (compressed, N / 2, N), -120.0f);

        setParam (p, "compAutoGain", 1.0f);
        auto ag = render (p, sine (N, 1000.0f, amp));
        const float agDb = juce::Decibels::gainToDecibels (rmsOf (ag, N / 2, N), -120.0f);

        expect (cDb < -8.0f, "Without Auto Gain, compressed quieter", "out=" + num (cDb, 1));
        expect (std::abs (agDb - (-6.0f)) < 5.0f, "With Auto Gain ≈ input", "out=" + num (agDb, 1));
        expect (rmsOf (ag, N / 2, N) > rmsOf (compressed, N / 2, N) * 1.15f, "Auto Gain raises vs compressed-only");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX6] Gate then Comp serial chain\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, Proc::idCompOn (1), 1.0f);
        setParam (p, "gateAmt", 2.0f);
        setParam (p, "gateThresh", -20.0f);
        setParam (p, "gateAtk", 0.0f);
        setParam (p, "gateRel", 0.0f);
        setParam (p, "gateMix", 1.0f);
        setParam (p, "gateAutoGain", 0.0f);
        setParam (p, "compHighThresh", -18.0f);
        setParam (p, "compDownRatio", 4.0f);
        setParam (p, "compUpRatio", 1.0f);
        setParam (p, "compMix", 1.0f);
        setParam (p, "compAutoGain", 0.0f);
        setParam (p, "gateFft", 0.0f);
        setParam (p, "compFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        const size_t N = 48000;
        auto out = render (p, sine (N, 1000.0f, juce::Decibels::decibelsToGain (-6.0f)));
        expect (std::isfinite (rmsOf (out, N / 2, N)), "Gate→Comp output finite");
        expect (p.getFxLatencySamples() >= 512, "Latency covers Gate/Comp FFT");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX7] Empty insert / bypass is identity\n";
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        expect (! p.isEchoInsertLoaded (1), "No insert loaded by default");
        auto baseline = render (p, impulse (8000));

        auto gain = std::make_shared<TestGainPlugin>();
        gain->gain = 0.25f;
        p.setEchoInsertForTest (1, gain);
        expect (p.isEchoInsertLoaded (1), "Insert loaded for test");
        p.setEchoInsertBypassed (1, true);
        auto bypassed = render (p, impulse (8000));
        float maxDiff = 0.0f;
        for (size_t i = 0; i < baseline.size(); ++i)
            maxDiff = juce::jmax (maxDiff, std::abs (baseline[i] - bypassed[i]));
        expect (maxDiff < 1.0e-4f, "Insert bypass ≈ identity vs empty", "diff=" + num (maxDiff, 8));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX8] Insert gain then clear restores identity\n";
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto baseline = render (p, impulse (8000));

        auto gain = std::make_shared<TestGainPlugin>();
        gain->gain = 0.25f;
        p.setEchoInsertForTest (1, gain);
        p.setEchoInsertBypassed (1, false);
        auto attenuated = render (p, impulse (8000));
        const size_t k = 4800;
        expect (std::abs (attenuated[k]) < std::abs (baseline[k]) * 0.5f,
                "Insert gain 0.25 attenuates echo",
                "base=" + num (baseline[k]) + " out=" + num (attenuated[k]));

        p.clearEchoInsert (1);
        expect (! p.isEchoInsertLoaded (1), "Clear removes insert");
        auto cleared = render (p, impulse (8000));
        expect (std::abs (cleared[k] - baseline[k]) < 1.0e-4f, "Clear restores echo level",
                "o=" + num (cleared[k]));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX9] State round-trip preserves gate/comp/insert\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, Proc::idCompOn (3), 1.0f);
        setParam (p, "gateAmt", 3.5f);
        setParam (p, "compDownRatio", 6.0f);
        auto gain = std::make_shared<TestGainPlugin>();
        gain->gain = 0.5f;
        p.prepareToPlay (kSr, kBs);
        p.setEchoInsertForTest (2, gain);

        juce::MemoryBlock state;
        p.getStateInformation (state);

        Proc p2;
        p2.prepareToPlay (kSr, kBs);
        p2.setStateInformation (state.getData(), (int) state.getSize());
        // Allow async restore for insert description; APVTS is sync
        expect (p2.isEchoGateOn (1), "Restored gateOn1");
        expect (p2.isEchoCompOn (3), "Restored compOn3");
        expect (std::abs (p2.getAPVTS().getRawParameterValue ("gateAmt")->load() - 3.5f) < 0.01f,
                "Restored gateAmt");
        expect (std::abs (p2.getAPVTS().getRawParameterValue ("compDownRatio")->load() - 6.0f) < 0.01f,
                "Restored compDownRatio");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX10] Latency reported with Gate on\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, "gateFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        expect (p.getLatencySamples() >= 512, "Host latency >= Gate FFT",
                "lat=" + std::to_string (p.getLatencySamples()));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX11] echo off / beyond count skips FX contribution\n";
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idOn (2), 1.0f);
        setParam (p, Proc::idGateOn (2), 1.0f);
        setParam (p, "gateAmt", 10.0f);
        p.prepareToPlay (kSr, kBs);
        // echo 2 beyond count — should not affect latency from its gate if we only look at active
        // Gate on inactive echo should not be required; latency uses echoCount
        expect (p.getEchoCount() == 1, "echoCount is 1");
        auto out = render (p, impulse (8000));
        expect (std::isfinite (out[4800]), "Output finite with gated inactive echo");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX12] Finite output while moving FX params\n";
    {
        Proc p;
        configureNearLive (p);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, Proc::idCompOn (1), 1.0f);
        p.prepareToPlay (kSr, kBs);
        bool finite = true;
        for (int i = 0; i < 20; ++i)
        {
            setParam (p, "gateAmt", 0.5f + (float) i);
            setParam (p, "compDownRatio", 1.0f + (float) i * 0.5f);
            auto out = render (p, sine (2048, 440.0f, 0.2f));
            for (float s : out)
                if (! std::isfinite (s))
                    finite = false;
        }
        expect (finite, "No NaN/Inf while sweeping Gate/Comp params");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX13] Latency follows the on/off switches and adds up in series\n";
    {
        Proc p;
        configure (p, 2, 0.1f, 60.0f, 100.0f);
        setParam (p, "gateFft", 0.0f);
        setParam (p, "compFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        expect (p.getFxLatencySamples() == 0, "no FX = no latency");
        setParam (p, Proc::idGateOn (1), 1.0f);
        render (p, impulse (1024));
        expect (p.getFxLatencySamples() == 512, "Gate switched on after prepare is picked up", std::to_string (p.getFxLatencySamples()));
        setParam (p, Proc::idCompOn (1), 1.0f);
        render (p, impulse (1024));
        expect (p.getFxLatencySamples() == 1024, "Gate + Comp on the same echo add their latencies", std::to_string (p.getFxLatencySamples()));
        setParam (p, Proc::idGateOn (1), 0.0f);
        setParam (p, Proc::idCompOn (1), 0.0f);
        render (p, impulse (1024));
        expect (p.getFxLatencySamples() == 0, "latency returns to 0 when FX are switched off");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX14] Echoes with and without FX stay aligned\n";
    {
        Proc p;
        configure (p, 2, 0.1f, 60.0f, 100.0f);
        setParam (p, "gateFft", 0.0f);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, "gateAmt", 0.0f);
        setParam (p, "gateMix", 1.0f);
        setParam (p, "mix", 50.0f);
        p.prepareToPlay (kSr, kBs);
        auto out = render (p, impulse (16000));
        const int lat = p.getFxLatencySamples();
        auto peakIn = [&] (int from, int to)
        {
            int best = from;
            for (int i = from; i < to; ++i)
                if (std::abs (out[(size_t) i]) > std::abs (out[(size_t) best])) best = i;
            return best;
        };
        expect (lat == 512, "reported latency = Gate FFT", std::to_string (lat));
        const int dryPeak = peakIn (0, 2000);
        const int e1 = peakIn (4000, 7000);
        const int e2 = peakIn (9000, 12000);
        expect (dryPeak == lat, "dry is delayed by the reported latency", "dry at " + std::to_string (dryPeak));
        expect (e1 == 4800 + lat, "echo with Gate lands at 100 ms + latency", "e1 at " + std::to_string (e1));
        expect (e2 == 9600 + lat, "echo without FX is delayed to match (200 ms + latency)", "e2 at " + std::to_string (e2));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX15] Insert latency is reported and compensated\n";
    {
        Proc p;
        configure (p, 2, 0.1f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        auto plug = std::make_shared<TestGainPlugin>();
        plug->gain = 1.0f;
        plug->setLatencySamples (100);
        p.setEchoInsertForTest (1, plug);
        render (p, impulse (1024));
        expect (p.getFxLatencySamples() == 100, "Insert latency is reported", std::to_string (p.getFxLatencySamples()));
        p.setEchoInsertBypassed (1, true);
        render (p, impulse (1024));
        expect (p.getFxLatencySamples() == 0, "Bypassed insert adds no latency");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX16] Gate / Comp / Insert do not break feedback or mono\n";
    {
        Proc p;
        configure (p, 2, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idFeedback (1), 0.5f);
        setParam (p, Proc::idGateOn (1), 1.0f);
        setParam (p, Proc::idCompOn (2), 1.0f);
        setParam (p, "gateAmt", 0.0f);
        setParam (p, "gateFft", 0.0f);
        setParam (p, "compFft", 0.0f);
        p.prepareToPlay (kSr, kBs);
        const auto in = sine ((size_t) kSr * 2, 330.0f, 0.3f);
        auto out = render (p, in);
        bool finite = true;
        for (auto v : out) finite = finite && std::isfinite (v);
        expect (finite, "finite with feedback + Gate + Comp");

        Proc m;
        configure (m, 1, 0.1f, 60.0f, 100.0f);
        setParam (m, Proc::idGateOn (1), 1.0f);
        setParam (m, "gateFft", 0.0f);
        auto layout = m.getBusesLayout();
        layout.getChannelSet (true, 0) = juce::AudioChannelSet::mono();
        layout.getChannelSet (false, 0) = juce::AudioChannelSet::mono();
        m.setBusesLayout (layout);
        m.prepareToPlay (kSr, kBs);
        juce::AudioBuffer<float> buf (1, 8000);
        buf.clear();
        buf.setSample (0, 0, 1.0f);
        juce::MidiBuffer midi;
        m.processBlock (buf, midi);
        bool fin = true;
        for (int i = 0; i < 8000; ++i) fin = fin && std::isfinite (buf.getSample (0, i));
        expect (fin, "mono + Gate finite");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[FX17] A real Audio Unit (Apple AULowpass) loaded as an echo insert\n";
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        const size_t N = 48000;
        const auto tone = sine (N, 15000.0f, 0.5f);
        auto base = render (p, tone);
        const float baseRms = rmsOf (base, N / 2, N);

        juce::OwnedArray<juce::PluginDescription> found;
        for (auto* fmt : p.getFormatManager().getFormats())
            if (fmt->getName() == "AudioUnit")
                fmt->findAllTypesForFile (found, "AudioUnit:Effects/aufx,lpas,appl");
        if (found.isEmpty())
            expect (false, "Apple AULowpass can be found on this Mac");
        else
        {
            juce::String error;
            const bool loaded = p.loadEchoInsertBlocking (1, *found[0], error);
            expect (loaded, "loadEchoInsertBlocking loads the AU", error.toStdString());
            if (loaded)
            {
                expect (p.isEchoInsertLoaded (1) && p.getEchoInsertName (1).isNotEmpty(), "Insert slot reports the plug-in name",
                        p.getEchoInsertName (1).toStdString());
                auto withAu = render (p, tone);
                bool finite = true;
                for (auto v : withAu) finite = finite && std::isfinite (v);
                const float auRms = rmsOf (withAu, N / 2, N);
                expect (finite && auRms < baseRms * 0.5f, "AU low-pass really processes the echo (15 kHz drops)",
                        "base=" + num (baseRms, 4) + " au=" + num (auRms, 4));

                juce::MemoryBlock state;
                p.getStateInformation (state);
                p.clearEchoInsert (1);
                expect (! p.isEchoInsertLoaded (1), "Clear removes the AU");
                auto cleared = render (p, tone);
                expect (std::abs (rmsOf (cleared, N / 2, N) - baseRms) < 0.02f, "Echo is back to normal after Clear");

                // state restore re-creates the AU asynchronously (needs the message loop)
                Proc q;
                q.prepareToPlay (kSr, kBs);
                q.setStateInformation (state.getData(), (int) state.getSize());
                const auto t0 = juce::Time::getMillisecondCounter();
                while (! q.isEchoInsertLoaded (1) && juce::Time::getMillisecondCounter() - t0 < 5000)
                    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
                expect (q.isEchoInsertLoaded (1), "State restore brings the AU back on echo 1");
            }
        }
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[INST] The installed VST3 and AU load in a host and echo correctly\n";
    {
        juce::AudioPluginFormatManager fm;
        juce::addDefaultFormatsToManager (fm);
        const auto vst3 = juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                              .getChildFile ("Library/Audio/Plug-Ins/VST3/chouchouDelay.vst3");
        struct Item { juce::String format, id; };
        const Item items[] = { { "VST3", vst3.getFullPathName() }, { "AudioUnit", "AudioUnit:Effects/aufx,cDly,ChoU" } };
        for (const auto& item : items)
        {
            juce::AudioPluginFormat* fmt = nullptr;
            for (auto* f : fm.getFormats()) if (f->getName() == item.format) fmt = f;
            juce::OwnedArray<juce::PluginDescription> found;
            if (fmt != nullptr)
                fmt->findAllTypesForFile (found, item.id);
            expect (! found.isEmpty(), "installed " + item.format.toStdString() + " is found and scans");
            if (found.isEmpty())
                continue;
            juce::String err;
            auto inst = fm.createPluginInstance (*found[0], kSr, kBs, err);
            expect (inst != nullptr, "installed " + item.format.toStdString() + " instantiates", err.toStdString());
            if (inst == nullptr)
                continue;
            inst->setPlayConfigDetails (2, 2, kSr, kBs);
            inst->prepareToPlay (kSr, kBs);
            auto setP = [&] (const juce::String& name, const juce::String& text)
            {
                for (auto* par : inst->getParameters())
                    if (par->getName (64) == name) par->setValue (par->getValueForText (text));
            };
            setP ("Mix", "100");
            setP ("Echo 1 Time", "100 ms");
            setP ("Echo Count", "1");
            setP ("Echo 1 Level", "0");
            juce::AudioBuffer<float> buf (2, 12000);
            buf.clear();
            buf.setSample (0, 0, 1.0f);
            buf.setSample (1, 0, 1.0f);
            juce::MidiBuffer midi;
            for (int start = 0; start < 12000; start += kBs)
            {
                const int n = std::min (kBs, 12000 - start);
                juce::AudioBuffer<float> blk (buf.getArrayOfWritePointers(), 2, start, n);
                inst->processBlock (blk, midi);
            }
            expect (buf.getSample (0, 4800) > 0.5f && std::abs (buf.getSample (0, 100)) < 1.0e-4f,
                    "installed " + item.format.toStdString() + " echoes at 100 ms",
                    "echo=" + num (buf.getSample (0, 4800)));
            inst->releaseResources();
        }
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[D0] Per-echo delay params exist; latency 0\n";
    {
        Proc p;
        for (int e = 1; e <= 2; ++e)
        {
            expect (p.getAPVTS().getParameter (Proc::idTimeMs (e)) != nullptr, "timeMs param exists");
            expect (p.getAPVTS().getParameter (Proc::idFeedback (e)) != nullptr, "feedback param exists");
            expect (p.getAPVTS().getParameter (Proc::idLowCut (e)) != nullptr, "lowCut param exists");
            expect (p.getAPVTS().getParameter (Proc::idHighCut (e)) != nullptr, "highCut param exists");
        }
        p.prepareToPlay (kSr, kBs);
        expect (p.getLatencySamples() == 0 && p.getFxLatencySamples() == 0,
                "Host/FX latency 0 without insert plugins");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[D1] Manual timeMs sets echo delay position\n";
    {
        Proc p;
        configure (p, 1, 0.25f, 60.0f, 100.0f);
        setParam (p, Proc::idTimeMs (1), 100.0f); // 100 ms
        p.prepareToPlay (kSr, kBs);
        expect (std::abs (p.getEchoTimeMs (1) - 100.0f) < 0.2f, "timeMs param is 100");
        const size_t k = (size_t) std::llround (0.1 * kSr);
        auto out = render (p, impulse (20000));
        expect (out[k] > 0.5f, "Impulse appears at 100 ms", "o=" + num (out[k]));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[D2] Feedback raises late energy\n";
    {
        Proc p;
        configure (p, 1, 0.05f, 60.0f, 100.0f);
        setParam (p, Proc::idTimeMs (1), 50.0f);
        setParam (p, Proc::idFeedback (1), 0.0f);
        p.prepareToPlay (kSr, kBs);
        auto dryFb = render (p, impulse (48000));
        const size_t lateFrom = (size_t) (0.2 * kSr);
        const float e0 = rmsOf (dryFb, lateFrom, dryFb.size());

        setParam (p, Proc::idFeedback (1), 0.6f);
        auto wetFb = render (p, impulse (48000));
        const float e1 = rmsOf (wetFb, lateFrom, wetFb.size());
        expect (e1 > e0 * 1.5f, "Feedback increases late energy",
                "e0=" + num (e0, 6) + " e1=" + num (e1, 6));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[D3] LowCut / HighCut shape echo spectrum\n";
    {
        Proc p;
        configure (p, 1, 0.02f, 60.0f, 100.0f);
        setParam (p, Proc::idTimeMs (1), 20.0f);
        setParam (p, Proc::idLowCut (1), 20.0f);
        setParam (p, Proc::idHighCut (1), 20000.0f);
        p.prepareToPlay (kSr, kBs);
        const size_t N = 48000;
        auto lowOpen = render (p, sine (N, 80.0f, 0.3f));
        const float lowOpenRms = rmsOf (lowOpen, N / 2, N);

        setParam (p, Proc::idLowCut (1), 800.0f);
        auto lowCut = render (p, sine (N, 80.0f, 0.3f));
        const float lowCutRms = rmsOf (lowCut, N / 2, N);
        expect (lowCutRms < lowOpenRms * 0.5f, "LowCut attenuates 80 Hz",
                "open=" + num (lowOpenRms, 4) + " cut=" + num (lowCutRms, 4));

        setParam (p, Proc::idLowCut (1), 20.0f);
        setParam (p, Proc::idHighCut (1), 20000.0f);
        auto highOpen = render (p, sine (N, 8000.0f, 0.3f));
        const float highOpenRms = rmsOf (highOpen, N / 2, N);
        setParam (p, Proc::idHighCut (1), 2000.0f);
        auto highCut = render (p, sine (N, 8000.0f, 0.3f));
        const float highCutRms = rmsOf (highCut, N / 2, N);
        expect (highCutRms < highOpenRms * 0.5f, "HighCut attenuates 8 kHz",
                "open=" + num (highOpenRms, 4) + " cut=" + num (highCutRms, 4));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[D4] tapEchoTime averages click intervals into timeMs\n";
    {
        Proc p;
        configure (p, 1, 0.25f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        p.tapEchoTimeAt (1, 5000);   // arms the clock
        p.tapEchoTimeAt (1, 5500);
        p.tapEchoTimeAt (1, 6000);
        const float ms = p.getEchoTimeMs (1);
        expect (std::abs (ms - 500.0f) < 0.5f, "tapEchoTime sets timeMs to exactly 500 ms",
                "timeMs=" + num (ms, 1));
        expect (p.getEchoTapMs (1) > 0.0f, "getEchoTapMs reports last average");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E1] Tap history restarts after a pause\n";
    {
        Proc p;
        configure (p, 1, 0.25f, 60.0f, 100.0f);
        p.tapTempoAt (1000);
        p.tapTempoAt (1500);
        expect (std::abs (p.getTapBpm() - 120.0f) < 0.01f, "500 ms taps = 120 BPM");
        p.tapTempoAt (5000);   // > 2 s pause: new measurement
        p.tapTempoAt (5400);
        p.tapTempoAt (5800);
        expect (std::abs (p.getTapBpm() - 150.0f) < 0.01f, "after a pause only the new 400 ms taps count (150 BPM)",
                num (p.getTapBpm(), 2));
        p.tapTempoAt (5810);   // double click (< 50 ms) is ignored and restarts
        p.tapTempoAt (6210);
        expect (std::abs (p.getTapBpm() - 150.0f) < 0.01f, "tap interval history stays consistent");

        for (int i = 0; i < 12; ++i)
            p.tapEchoTimeAt (2, 100000 + 250 * i);
        expect (std::abs (p.getEchoTimeMs (2) - 250.0f) < 0.5f, "echo tap: 250 ms", num (p.getEchoTimeMs (2), 2));
        p.tapEchoTimeAt (2, 200000);
        p.tapEchoTimeAt (2, 200800);
        p.tapEchoTimeAt (2, 201600);
        expect (std::abs (p.getEchoTimeMs (2) - 800.0f) < 0.5f, "echo tap restarts after a pause (800 ms)",
                num (p.getEchoTimeMs (2), 2));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E2] Interval macro spaces every echo at n x Interval\n";
    {
        Proc p;
        configure (p, 4, 0.25f, 60.0f, 100.0f);
        setParam (p, "interval", 0.1f);
        p.applyIntervalToEchoTimes();
        p.prepareToPlay (kSr, kBs);
        bool ok = true;
        for (int e = 1; e <= 4; ++e)
            ok = ok && std::abs (p.getEchoDelaySamples (e) - e * 4800.0) < 1.0;
        expect (ok, "echo n sits at n x 100 ms");
        setParam (p, "interval", 4.0f);
        p.applyIntervalToEchoTimes();
        expect (std::abs (p.getEchoTimeMs (3) - 10000.0f) < 1.0f, "times are clamped to 10 s", num (p.getEchoTimeMs (3), 1));
        auto out = render (p, impulse (2000));
        bool finite = true;
        for (auto v : out) finite = finite && std::isfinite (v);
        expect (finite, "finite output after the macro");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E3] Feedback loop with more than unity gain stays bounded\n";
    {
        Proc p;
        configure (p, 8, 0.05f, 60.0f, 100.0f);
        for (int e = 1; e <= 8; ++e)
        {
            setParam (p, Proc::idFeedback (e), Proc::kMaxFeedback);
            setParam (p, Proc::idLevel (e), 6.0f);
        }
        p.prepareToPlay (kSr, kBs);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (-0.5f, 0.5f);
        std::vector<float> noise ((size_t) (kSr * 6));
        for (auto& v : noise) v = u (rng);
        auto out = render (p, noise);
        bool finite = true;
        double mx = 0.0;
        for (auto v : out) { finite = finite && std::isfinite (v); mx = std::max (mx, (double) std::abs (v)); }
        expect (finite && mx < 60.0, "8 echoes, fb 95%, +6 dB, 6 s of noise: finite and bounded", "max=" + num (mx, 3));
        // (the loop is limited to +-2 per sample; 8 echoes at +6 dB sum to a loud but finite signal)
        // And it must decay once the input stops.
        std::vector<float> silence ((size_t) (kSr * 1));
        auto after = render (p, silence);
        bool fin2 = true;
        for (auto v : after) fin2 = fin2 && std::isfinite (v);
        expect (fin2, "finite while the loop rings out");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E4] Tail length grows with feedback\n";
    {
        Proc p;
        configure (p, 1, 0.25f, 60.0f, 100.0f);
        p.prepareToPlay (kSr, kBs);
        const double t0 = p.getTailLengthSeconds();
        setParam (p, Proc::idFeedback (1), 0.5f);
        const double t1 = p.getTailLengthSeconds();
        expect (t1 > t0 + 1.0 && t1 <= 60.1, "feedback 50% lengthens the reported tail",
                num (t0, 2) + " -> " + num (t1, 2) + " s");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E5] Mono bus works\n";
    {
        Proc p;
        configure (p, 1, 0.1f, 60.0f, 100.0f);
        setParam (p, Proc::idFeedback (1), 0.5f);
        auto layout = p.getBusesLayout();
        layout.getChannelSet (true, 0) = juce::AudioChannelSet::mono();
        layout.getChannelSet (false, 0) = juce::AudioChannelSet::mono();
        expect (p.setBusesLayout (layout), "mono -> mono accepted");
        p.prepareToPlay (kSr, kBs);
        juce::AudioBuffer<float> buf (1, 12000);
        buf.clear();
        buf.setSample (0, 0, 1.0f);
        juce::MidiBuffer midi;
        p.processBlock (buf, midi);
        const float e1 = buf.getSample (0, 4800);
        const float e2 = buf.getSample (0, 9600);
        expect (e1 > 0.5f, "mono echo at 100 ms", "e1=" + num (e1));
        expect (e2 > 0.2f * e1 && e2 < 0.8f * e1, "mono feedback repeat at 200 ms is about half", "e2=" + num (e2));
        auto bad = p.getBusesLayout();
        bad.getChannelSet (true, 0) = juce::AudioChannelSet::mono();
        bad.getChannelSet (false, 0) = juce::AudioChannelSet::stereo();
        expect (! p.checkBusesLayoutSupported (bad), "mono -> stereo is rejected");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E6] State round-trip keeps every per-echo setting\n";
    {
        Proc p;
        configure (p, 5, 0.25f, 7.0f, 40.0f);
        setParam (p, "tempoMode", 2.0f);
        for (int e = 1; e <= 5; ++e)
        {
            setParam (p, Proc::idTimeMs (e), 100.0f + 37.0f * (float) e);
            setParam (p, Proc::idFeedback (e), 0.1f * (float) e);
            setParam (p, Proc::idLowCut (e), 100.0f + 50.0f * (float) e);
            setParam (p, Proc::idHighCut (e), 15000.0f - 500.0f * (float) e);
            setParam (p, Proc::idPan (e), -1.0f + 0.4f * (float) (e - 1));
            setParam (p, Proc::idPitch (e), (float) (e - 3));
            setParam (p, Proc::idRhythm (e), (float) (e % 6));
            setParam (p, Proc::idTuplet (e), (float) (e % 5));
            setParam (p, Proc::idRhythmCount (e), (float) (e + 2));
            setParam (p, Proc::idOffset (e), 2.0f * (float) e);
            setParam (p, Proc::idOn (e), e == 4 ? 0.0f : 1.0f);
        }
        p.prepareToPlay (kSr, kBs);
        juce::MemoryBlock state;
        p.getStateInformation (state);

        Proc q;
        q.prepareToPlay (kSr, kBs);
        q.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (const auto& param : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
                if (auto* o = q.getAPVTS().getParameter (r->paramID))
                    if (std::abs (o->getValue() - r->getValue()) > 1.0e-4f)
                    {
                        same = false;
                        std::cout << "        differs: " << r->paramID << "\n";
                    }
        expect (same, "all parameters restored");
        expect (q.getTempoMode() == 2 && q.getEchoCount() == 5, "tempo mode and echo count restored");
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E7] Output does not depend on the host block size\n";
    {
        auto renderWith = [] (int block)
        {
            Proc p;
            configure (p, 3, 0.07f, 4.0f, 60.0f);
            setParam (p, Proc::idFeedback (1), 0.4f);
            setParam (p, Proc::idPan (2), 0.5f);
            setParam (p, Proc::idPitch (3), 7.0f);
            setParam (p, Proc::idLowCut (1), 300.0f);
            p.prepareToPlay (kSr, block);
            const auto in = sine ((size_t) kSr, 440.0f, 0.4f);
            std::vector<float> out (in.size());
            juce::MidiBuffer midi;
            for (size_t start = 0; start < in.size(); start += (size_t) block)
            {
                const int n = (int) std::min ((size_t) block, in.size() - start);
                juce::AudioBuffer<float> b (2, n);
                for (int i = 0; i < n; ++i) { b.setSample (0, i, in[start + (size_t) i]); b.setSample (1, i, in[start + (size_t) i]); }
                p.processBlock (b, midi);
                for (int i = 0; i < n; ++i) out[start + (size_t) i] = b.getSample (0, i);
            }
            return out;
        };
        const auto a = renderWith (512);
        double worst = 0.0;
        for (int block : { 1, 7, 64, 480, 4096 })
        {
            const auto b = renderWith (block);
            double d = 0.0;
            for (size_t i = 0; i < a.size(); ++i) d = std::max (d, (double) std::abs (a[i] - b[i]));
            worst = std::max (worst, d);
        }
        expect (worst < 1.0e-4, "blocks of 1, 7, 64, 480 and 4096 give the same audio as 512", "max diff=" + num (worst, 8));
    }

    // -------------------------------------------------------------------------
    std::cout << "\n[E8] Other sample rates\n";
    for (double sr : { 44100.0, 88200.0, 96000.0 })
    {
        Proc p;
        configure (p, 2, 0.1f, 60.0f, 100.0f);
        p.prepareToPlay (sr, 256);
        const int expected = (int) std::llround (0.1 * sr);
        juce::AudioBuffer<float> buf (2, (int) (sr * 0.5));
        buf.clear();
        buf.setSample (0, 0, 1.0f);
        buf.setSample (1, 0, 1.0f);
        juce::MidiBuffer midi;
        for (int start = 0; start < buf.getNumSamples(); start += 256)
        {
            const int n = std::min (256, buf.getNumSamples() - start);
            juce::AudioBuffer<float> blk (buf.getArrayOfWritePointers(), 2, start, n);
            p.processBlock (blk, midi);
        }
        int peak = 0;
        float best = 0.0f;
        for (int i = 1; i < buf.getNumSamples(); ++i)
            if (std::abs (buf.getSample (0, i)) > best) { best = std::abs (buf.getSample (0, i)); peak = i; }
        expect (peak == expected && best > 0.5f, "echo 1 lands at 100 ms @ " + num (sr, 0) + " Hz",
                "peak at " + std::to_string (peak) + " expect " + std::to_string (expected));
    }

    std::cout << "\n=== Result: " << (gFails == 0 ? "ALL PASS" : "FAILURES") << " (" << gFails << " failed) ===\n\n";
    return gFails == 0 ? 0 : 1;
}
