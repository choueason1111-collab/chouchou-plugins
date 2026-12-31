#include "FaderEngine.h"

#include <algorithm>

namespace chouchou_fader
{
    namespace
    {
        constexpr double kOutputRampSeconds = 0.020;
        constexpr double kFloorDb = -120.0;
        // Cascaded power smoothing. One short average follows the square of the
        // waveform, and that 2f ripple modulates the gain and creates odd harmonics.
        // Eight stages reject that ripple down through the bass, so a steady tone
        // keeps a constant fader gain.
        constexpr double kDetectSeconds = 0.018;

        double clamp (double v, double lo, double hi) noexcept
        {
            return std::min (hi, std::max (lo, v));
        }

        // Gain that a static compressor curve would apply, in dB (<= 0).
        double curveReductionDb (double levelDb, double thresholdDb, double ratio, double kneeDb) noexcept
        {
            const double r = std::max (1.0, ratio);
            if (r <= 1.0001)
                return 0.0;

            const double slope = 1.0 / r - 1.0; // negative
            const double over = levelDb - thresholdDb;
            const double knee = std::max (0.0, kneeDb);

            double outDb = levelDb;
            if (knee > 0.0 && std::abs (over) <= knee * 0.5)
            {
                const double x = over + knee * 0.5;
                outDb = levelDb + slope * x * x / (2.0 * knee);
            }
            else if (over > 0.0)
            {
                outDb = thresholdDb + over / r;
            }

            return std::min (0.0, outDb - levelDb);
        }

        double coeffForMs (double ms, double sampleRate) noexcept
        {
            const double seconds = std::max (0.001, ms * 0.001);
            return std::exp (-1.0 / (seconds * sampleRate));
        }
    }

    double Engine::gainToDb (double g) noexcept
    {
        if (g <= 1.0e-12)
            return kFloorDb;
        return 20.0 * std::log10 (g);
    }

    void Engine::prepare (double sampleRate) noexcept
    {
        sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
        reset();
    }

    void Engine::reset() noexcept
    {
        for (double& stage : detect_)
            stage = 0.0;
        meanSq_ = 0.0;
        gainDb_ = 0.0;
        reductionDb_ = 0.0;
        outputDb_ = 0.0;
        primed_ = false;
    }

    double Engine::detectorDb() const noexcept
    {
        return gainToDb (std::sqrt (std::max (0.0, meanSq_)));
    }

    double Engine::tick (double detectorMeanSquare, const Settings& s) noexcept
    {
        const double detectCoeff = std::exp (-1.0 / (kDetectSeconds * sampleRate_));
        double power = std::max (0.0, detectorMeanSquare);
        for (int stage = 0; stage < Engine::kDetectStages; ++stage)
        {
            detect_[stage] = detectCoeff * detect_[stage] + (1.0 - detectCoeff) * power;
            power = detect_[stage];
        }
        meanSq_ = power;

        const double outputTarget = clamp (s.outputDb, -60.0, 24.0);
        if (! primed_)
        {
            outputDb_ = outputTarget;
            reductionDb_ = 0.0;
            gainDb_ = outputTarget;
            primed_ = true;
        }
        else
        {
            const double step = 60.0 / (kOutputRampSeconds * sampleRate_);
            const double delta = outputTarget - outputDb_;
            if (std::abs (delta) <= step)
                outputDb_ = outputTarget;
            else
                outputDb_ += delta > 0.0 ? step : -step;
        }

        const double targetReduction = curveReductionDb (detectorDb(), s.thresholdDb, s.ratio, s.kneeDb);
        // More reduction (fader down) uses Attack. Less reduction (fader up) uses Release.
        const bool goingDown = targetReduction < reductionDb_;
        const double c = coeffForMs (goingDown ? s.attackMs : s.releaseMs, sampleRate_);
        reductionDb_ = c * reductionDb_ + (1.0 - c) * targetReduction;

        const double compressedDb = outputDb_ + reductionDb_;
        const double mix = clamp (s.mix, 0.0, 1.0);
        const double wet = dbToGain (compressedDb);
        const double dry = dbToGain (outputDb_);
        const double linear = (1.0 - mix) * dry + mix * wet;
        gainDb_ = gainToDb (linear);

        // Host automation rarely lands on an exact 0 dB. Below 0.0001 dB the
        // change is far smaller than the control step, so treat it as unity.
        if (std::abs (gainDb_) < 1.0e-4)
        {
            gainDb_ = 0.0;
            return 1.0;
        }
        return linear;
    }
}
