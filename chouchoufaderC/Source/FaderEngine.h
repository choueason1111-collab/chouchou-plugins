#pragma once

#include <cmath>

// Output fader whose movement follows a compressor gain law.
// The audio path is only a multiplication by one gain, shared by every channel.
namespace chouchou_fader
{
    struct Settings
    {
        double thresholdDb = -18.0;
        double ratio       = 4.0;    // 1 = no automatic move
        double attackMs    = 30.0;
        double releaseMs   = 200.0;
        double kneeDb      = 6.0;
        double mix         = 1.0;    // 0 = dry, 1 = fader fully applied
        double outputDb    = 0.0;
    };

    class Engine
    {
    public:
        void prepare (double sampleRate) noexcept;
        void reset() noexcept;

        // Moves the fader by one sample and returns the linear gain to apply.
        double tick (double detectorMeanSquare, const Settings& s) noexcept;

        double gainDb() const noexcept { return gainDb_; }
        double reductionDb() const noexcept { return reductionDb_; }
        double detectorDb() const noexcept;

        static double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
        static double gainToDb (double g) noexcept;

    private:
        static constexpr int kDetectStages = 8;

        double sampleRate_ = 48000.0;
        double detect_[kDetectStages] {};
        double meanSq_ = 0.0;
        double gainDb_ = 0.0;
        double reductionDb_ = 0.0;   // <= 0
        double outputDb_ = 0.0;
        bool   primed_ = false;
    };
}
