// Transparency tests for chouchoufaderC.
// Any difference that is not explained by the gain is a failure.

#include "PluginProcessor.h"
#include "FaderEngine.h"

#include <cmath>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace
{
    int failures = 0;
    int checks = 0;

    void expect (bool ok, const char* what)
    {
        ++checks;
        if (! ok)
        {
            ++failures;
            std::cout << "FAIL  " << what << "\n";
        }
        else
        {
            std::cout << "PASS  " << what << "\n";
        }
    }

    void setParam (ChouchouFaderCAudioProcessor& proc, const char* id, float value)
    {
        if (auto* p = proc.getAPVTS().getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    void fillSine (juce::AudioBuffer<float>& buf, double sr, double hz, float amp)
    {
        for (int ch = 0; ch < buf.getNumChannels(); ++ch)
            for (int i = 0; i < buf.getNumSamples(); ++i)
            {
                const double t = (double) i / sr;
                const float s = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * t + 0.3 * ch);
                buf.setSample (ch, i, s);
            }
    }

    double goertzel (const std::vector<double>& x, double sr, double hz)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * hz / sr;
        const double coeff = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (double v : x)
        {
            const double s0 = v + coeff * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const double re = s1 - s2 * std::cos (w);
        const double im = s2 * std::sin (w);
        return 2.0 * std::sqrt (re * re + im * im) / (double) x.size();
    }

    // Steady sine through the automatic fader. A gain that follows the waveform
    // shows up as odd harmonics. The returned value is the strongest harmonic
    // from H2 to H8, in dB relative to the fundamental.
    double worstHarmonicDb (float hz, float attackMs, float releaseMs, float& gainSpanDb)
    {
        constexpr double sr = 48000.0;
        constexpr int block = 512;
        ChouchouFaderCAudioProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, block);
        proc.prepareToPlay (sr, block);
        setParam (proc, ChouchouFaderCAudioProcessor::kThreshold, -18.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kRatio, 4.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kAttack, attackMs);
        setParam (proc, ChouchouFaderCAudioProcessor::kRelease, releaseMs);
        setParam (proc, ChouchouFaderCAudioProcessor::kKnee, 0.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kMix, 100.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kOutput, 0.0f);

        juce::MidiBuffer midi;
        juce::AudioBuffer<float> buf (2, block);
        const int settle = (int) sr * 3;
        const int capture = (int) sr;
        std::vector<double> y;
        y.reserve ((size_t) capture);
        double gMin = 1.0e9, gMax = -1.0e9;
        int n = 0;
        while ((int) y.size() < capture)
        {
            for (int i = 0; i < block; ++i)
            {
                const float s = 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * (double) hz * (double) (n + i) / sr);
                buf.setSample (0, i, s);
                buf.setSample (1, i, s);
            }
            proc.processBlock (buf, midi);
            for (int i = 0; i < block && (int) y.size() < capture; ++i)
                if (n + i >= settle)
                    y.push_back ((double) buf.getSample (0, i));
            if (n >= settle)
            {
                gMin = std::min (gMin, (double) proc.getGainDb());
                gMax = std::max (gMax, (double) proc.getGainDb());
            }
            n += block;
        }

        gainSpanDb = (float) (gMax - gMin);
        const double h1 = goertzel (y, sr, hz);
        double worst = -300.0;
        for (int m = 2; m <= 8; ++m)
        {
            const double hm = goertzel (y, sr, hz * (double) m);
            const double rel = 20.0 * std::log10 (std::max (hm, 1.0e-20) / std::max (h1, 1.0e-20));
            worst = std::max (worst, rel);
        }
        return worst;
    }

    bool identical (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        if (a.getNumChannels() != b.getNumChannels() || a.getNumSamples() != b.getNumSamples())
            return false;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            if (std::memcmp (a.getReadPointer (ch), b.getReadPointer (ch),
                             (size_t) a.getNumSamples() * sizeof (float)) != 0)
                return false;
        return true;
    }
}

int main()
{
    constexpr double sr = 48000.0;
    constexpr int n = 2048;

    {
        ChouchouFaderCAudioProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, n);
        proc.prepareToPlay (sr, n);
        setParam (proc, ChouchouFaderCAudioProcessor::kRatio, 1.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kOutput, 0.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kMix, 100.0f);

        juce::AudioBuffer<float> in (2, n), out (2, n);
        fillSine (in, sr, 997.0, 0.5f);
        out.makeCopyOf (in);
        juce::MidiBuffer midi;
        proc.processBlock (out, midi);
        expect (identical (in, out), "Ratio 1:1 and Output 0 dB: output is bit-identical to the input");
        expect (proc.getLatencySamples() == 0, "latency is zero");
    }

    {
        ChouchouFaderCAudioProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, n);
        proc.prepareToPlay (sr, n);
        setParam (proc, ChouchouFaderCAudioProcessor::kRatio, 1.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kOutput, -6.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kMix, 100.0f);

        // Let the 20 ms manual ramp settle.
        juce::AudioBuffer<float> warm (2, (int) sr);
        warm.clear();
        juce::MidiBuffer midi;
        proc.processBlock (warm, midi);

        juce::AudioBuffer<float> in (2, n), out (2, n);
        fillSine (in, sr, 440.0, 0.4f);
        out.makeCopyOf (in);
        proc.processBlock (out, midi);

        const double gain = chouchou_fader::Engine::dbToGain (-6.0);
        double worst = 0.0;
        bool sameGainBothChannels = true;
        for (int i = 0; i < n; ++i)
        {
            const double expectL = (double) in.getSample (0, i) * gain;
            const double expectR = (double) in.getSample (1, i) * gain;
            worst = std::max (worst, std::abs ((double) out.getSample (0, i) - expectL));
            worst = std::max (worst, std::abs ((double) out.getSample (1, i) - expectR));
            const double gL = in.getSample (0, i) != 0.0f ? (double) out.getSample (0, i) / (double) in.getSample (0, i) : gain;
            const double gR = in.getSample (1, i) != 0.0f ? (double) out.getSample (1, i) / (double) in.getSample (1, i) : gain;
            if (std::abs (gL - gR) > 1.0e-6)
                sameGainBothChannels = false;
        }
        expect (worst < 1.0e-6, "constant -6 dB: every sample equals input times the same gain");
        expect (sameGainBothChannels, "stereo: both channels receive the same gain");
        std::cout << "      worst residual " << worst << "\n";
    }

    {
        // The fader must not jump from one sample to the next.
        chouchou_fader::Engine engine;
        engine.prepare (sr);
        chouchou_fader::Settings s;
        s.thresholdDb = -18.0;
        s.ratio = 4.0;
        s.attackMs = 30.0;
        s.releaseMs = 200.0;
        s.kneeDb = 6.0;
        s.mix = 1.0;
        s.outputDb = 0.0;

        double prev = engine.gainDb();
        double maxStep = 0.0;
        engine.tick (0.0, s);
        prev = engine.gainDb();
        for (int i = 0; i < (int) sr; ++i)
        {
            const double amp = i < (int) sr / 2 ? 0.02 : 0.5;
            engine.tick (amp * amp, s);
            const double step = std::abs (engine.gainDb() - prev);
            maxStep = std::max (maxStep, step);
            prev = engine.gainDb();
        }
        expect (maxStep < 0.05, "Attack / Release: the fader never jumps");
        std::cout << "      max step " << maxStep << " dB\n";
        expect (engine.reductionDb() <= 0.0 + 1.0e-6, "gain reduction stays at or below 0 dB");
    }

    {
        ChouchouFaderCAudioProcessor proc;
        proc.setPlayConfigDetails (1, 1, sr, 512);
        proc.prepareToPlay (sr, 512);
        setParam (proc, ChouchouFaderCAudioProcessor::kThreshold, -18.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kRatio, 4.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kAttack, 20.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kRelease, 120.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kKnee, 0.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kMix, 100.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kOutput, 0.0f);

        juce::MidiBuffer midi;
        juce::AudioBuffer<float> block (1, 512);
        const float amp = 0.5f;
        for (int b = 0; b < 200; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const int nAbs = b * 512 + i;
                block.setSample (0, i, amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) nAbs / sr));
            }
            proc.processBlock (block, midi);
        }
        expect (proc.getGainDb() < -1.0f, "above Threshold, the fader turns the signal down");
        expect (proc.getReductionDb() < -0.5f, "gain reduction is reported");

        bool named = false;
        for (auto* p : proc.getParameters())
            if (p->getName (64) == "Threshold")
                named = true;
        expect (named, "host parameter name is Threshold");
    }

    {
        // Dual: L loud, R quiet. Each channel gets its own fader.
        ChouchouFaderCAudioProcessor proc;
        proc.setPlayConfigDetails (2, 2, sr, 512);
        proc.prepareToPlay (sr, 512);
        setParam (proc, ChouchouFaderCAudioProcessor::kThreshold, -18.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kRatio, 4.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kAttack, 20.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kRelease, 120.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kKnee, 0.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kMix, 100.0f);
        setParam (proc, ChouchouFaderCAudioProcessor::kOutput, 0.0f);
        if (auto* p = proc.getAPVTS().getParameter (ChouchouFaderCAudioProcessor::kStereo))
            p->setValueNotifyingHost (p->convertTo0to1 (1.0f));

        juce::MidiBuffer midi;
        juce::AudioBuffer<float> block (2, 512);
        for (int b = 0; b < 200; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const int nAbs = b * 512 + i;
                const float s = (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * (double) nAbs / sr);
                block.setSample (0, i, 0.5f * s);
                block.setSample (1, i, 0.02f * s);
            }
            proc.processBlock (block, midi);
        }
        expect (proc.isDual(), "Stereo Dual is active");
        expect (proc.getGainDbL() < proc.getGainDbR() - 1.0f, "Dual: the loud left fader moves more than the quiet right fader");
        std::cout << "      L " << proc.getGainDbL() << " dB, R " << proc.getGainDbR() << " dB\n";
    }

    {
        // Before the detector rejected waveform ripple, a 50 Hz tone left H3 near -66 dB
        // and a fast 100 Hz setting left H3 near -51 dB. A gain-only fader must stay clean.
        const float tones[] = { 50.0f, 100.0f, 1000.0f };
        const float attacks[] = { 30.0f, 1.0f };
        const float releases[] = { 200.0f, 10.0f };
        for (int a = 0; a < 2; ++a)
        {
            for (float hz : tones)
            {
                float span = 0.0f;
                const double worst = worstHarmonicDb (hz, attacks[a], releases[a], span);
                const std::string label = std::string ("steady ") + std::to_string ((int) hz)
                    + " Hz, attack " + std::to_string ((int) attacks[a])
                    + " ms: added harmonics stay below -110 dB";
                expect (worst < -110.0, label.c_str());
                std::cout << "      worst harmonic " << worst << " dB, gain span " << span << " dB\n";
                expect (span < 0.001f, "steady tone: the settled fader gain stays constant");
            }
        }
    }

    std::cout << (failures == 0 ? "ALL PASS " : "FAILED ") << (checks - failures) << "/" << checks << "\n";
    return failures == 0 ? 0 : 1;
}
