/*
  ==============================================================================

    ChouChou Compressor — three serial stages in one plugin

      Stage 1  BOOST   — upward expand quiet bins (own thresh / ratio / ballistics)
      Stage 2  COMP    — downward compress loud bins after boost (own params)
      Stage 3  MIX     — latency-aligned dry/wet + Makeup on wet only

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "SpectralRegions.h"
#include <atomic>
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

//==============================================================================
class NewProjectAudioProcessor  : public juce::AudioProcessor,
                                  private juce::AudioProcessorValueTreeState::Listener,
                                  private juce::AsyncUpdater
{
public:
    //==============================================================================
    NewProjectAudioProcessor();
    ~NewProjectAudioProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void reset() override;
    void numChannelsChanged() override;
    void processorLayoutsChanged() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    //==============================================================================
    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    //==============================================================================
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    int getFftSize() const noexcept { return fftSize; }
    int getHopSize() const noexcept { return hopSize; }
    double getCurrentSampleRate() const noexcept { return currentSampleRate; }
    float getHopMilliseconds() const noexcept;

    /** Samples reported to the host via setLatencySamples (= FFT size / dry-align delay). */
    int getReportedLatencySamples() const noexcept { return getLatencySamples(); }

    /** Same latency in milliseconds at the current sample rate. */
    float getReportedLatencyMilliseconds() const noexcept
    {
        const double sr = juce::jmax (1.0, currentSampleRate);
        return (float) (1000.0 * (double) getLatencySamples() / sr);
    }

    /** Mix-stage dry delay length (samples) — matches reported latency for phase align. */
    int getDryAlignSamples() const noexcept { return fftSize; }

    float getMeterBoostDb() const noexcept { return meterBoostDb.load (std::memory_order_relaxed); }
    float getMeterGrDb() const noexcept { return meterGrDb.load (std::memory_order_relaxed); }
    float getMeterInputDb() const noexcept { return meterInputDb.load (std::memory_order_relaxed); }
    float getMeterScDb() const noexcept { return meterScDb.load (std::memory_order_relaxed); }
    bool isSidechainConnected() const noexcept { return sidechainConnected.load (std::memory_order_relaxed); }

    static constexpr int kTessituras = 10;
    static constexpr int kWavePoints = 512;
    /** Spectrum UI always spans this axis (even when SR Nyquist is lower). */
    static constexpr float kSpectrumMinHz = 1.0f;
    static constexpr float kSpectrumMaxHz = 96000.0f;

    /** Recent input, output, and compression amount in dB (0 = no reduction). */
    void copyWaveform (std::vector<float>& input,
                       std::vector<float>& output,
                       std::vector<float>& compressionDb) const;

    void copySpectrum (std::vector<float>& magnitudeDb,
                       std::vector<float>& reductionDb,
                       double& sampleRate,
                       int& fftSizeOut) const;

    void copySpectrum (std::vector<float>& magnitudeDb,
                       std::vector<float>& reductionDb,
                       std::vector<float>& expansionDb,
                       double& sampleRate,
                       int& fftSizeOut) const;

    float getTessituraGrDb (int index) const noexcept
    {
        if (index < 0 || index >= kTessituras)
            return 0.0f;
        return tessMeter[(size_t) index].load (std::memory_order_relaxed);
    }

    float getTessituraBoostDb (int index) const noexcept
    {
        if (index < 0 || index >= kTessituras)
            return 0.0f;
        return tessBoostMeter[(size_t) index].load (std::memory_order_relaxed);
    }

    /** Bumps every processBlock; editor uses this to detect host pause (no callbacks). */
    uint32_t getProcessCounter() const noexcept { return processCounter.load (std::memory_order_relaxed); }

    /** Apply FFT size off the audio thread (holds callback lock). */
    void applyFftSizeFromParameterLocked (bool forceRebuild);

private:
    //==============================================================================
    static constexpr int kMinFftOrder = 9;
    static constexpr int kMaxFftOrder = 12;
    static constexpr int kDefaultFftOrder = 11;

    struct ChannelState
    {
        std::vector<float> inputFifo;
        std::vector<float> ola;
        std::vector<float> outFifo;
        std::vector<float> fftData;
        std::vector<float> window;
        std::vector<float> boostGain;      // Stage 1 smoothed gain (>= 1)
        std::vector<float> grGain;         // Stage 2 smoothed gain (<= 1)
        std::vector<float> boostEnv;       // Stage 1 detector envelope, linear magnitude
        std::vector<float> grEnv;          // Stage 2 detector envelope, linear magnitude
        std::vector<int>   boostDelayHops; // Attack wait before Boost engages (-1 = idle)
        std::vector<int>   grDelayHops;    // Attack wait before Comp engages (-1 = idle)
        std::vector<float> bandBoost, bandGr, bandBoostEnv, bandGrEnv;
        std::vector<int>   bandBoostDelay, bandGrDelay;
        std::vector<float> binMag, detectMag, scDetectMag;
        chouchou_spectral::Regions regions, scRegions;
        std::vector<float> dryDelay;       // Stage 3 latency-aligned dry
        std::vector<float> scInputFifo;    // Sidechain samples, same writePos as inputFifo
        std::vector<float> scFftData;
        int writePos = 0;
        int outRead = 0;
        int outAvailable = 0;
        int dryWrite = 0;
    };

    struct HopParams
    {
        float boostThreshLin = 0.0f;
        float boostRatio = 1.0f;
        int   boostAttackDelayHops = 0;  // Attack: wait this many hops before moving
        float boostSpeedCoeff = 1.0f;    // Speed: how fast to reach target once moving
        float boostRelCoeff = 1.0f;

        float compThreshLin = 0.0f;
        float compRatio = 1.0f;
        int   compAttackDelayHops = 0;
        float compSpeedCoeff = 1.0f;
        float compRelCoeff = 1.0f;

        float makeupLin = 1.0f;
        float boostKneeDb = 0.0f;
        float compKneeDb = 0.0f;
        float boostDetAtk = 1.0f;
        float boostDetRel = 1.0f;
        float compDetAtk = 1.0f;
        float compDetRel = 1.0f;
        bool  auditory = false;

        bool useBoostSc = false;  // Already false when no sidechain is connected
        bool useCompSc = false;
        // Expand and compress tessituras are independent — a band can expand
        // without compressing, or the reverse.
        bool tessExpOn[kTessituras]  = { true, true, true, true, true, true, true, true, true, true };
        bool tessCompOn[kTessituras] = { true, true, true, true, true, true, true, true, true, true };
    };

    void applyFftSizeFromParameter (bool forceRebuild);
    void configureTransform (int order);
    void resetChannel (ChannelState& ch);

    /** STFT hop: Stage 1 Boost → Stage 2 Comp (+ Makeup). Mix is Stage 3 in processBlock. */
    void processHop (ChannelState& ch,
                     const HopParams& hp,
                     float& hopBoostDb,
                     float& hopGrDb);

    void resetDynamicsToUnity() noexcept;

    void parameterChanged (const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;

    static float timeMsToCoeff (float timeMs, float hopSeconds) noexcept;
    static float speedToEngageCoeff (float speed0to100, float hopSeconds) noexcept;
    static int attackMsToDelayHops (float attackMs, float hopSeconds) noexcept;
    static int fftSizeChoiceToOrder (int choiceIndex) noexcept;
    static float boostTargetGain (float magLin, float lowLin, float upRatio, float kneeDb) noexcept;
    static float grTargetGain (float magLin, float highLin, float downRatio, float kneeDb) noexcept;
    static float followEnvelope (float env, float mag, float atkCoeff, float relCoeff) noexcept;
    void rebuildErbBands();

    void publishMeters (float grDb, float boostDb) noexcept;

    juce::AudioProcessorValueTreeState apvts;

    // Read-only meter parameters (0..40 dB) so hosts and control surfaces can show them.
    juce::AudioParameterFloat* grMeter = nullptr;
    juce::AudioParameterFloat* boostMeter = nullptr;
    juce::AudioParameterFloat* latencyParam = nullptr;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<ChannelState> channels;

    struct ErbBand { int firstBin = 0; int lastBin = 0; float centreHz = 0.0f; };
    std::vector<ErbBand> erbBands;
    std::vector<int> binBand;

    int fftOrder = kDefaultFftOrder;
    int fftSize  = 1 << kDefaultFftOrder;
    int hopSize  = (1 << kDefaultFftOrder) / 4;
    double currentSampleRate = 44100.0;
    int preparedBlockSize = 512;

    std::atomic<float> meterBoostDb { 0.0f };
    std::atomic<float> meterGrDb { 0.0f };
    std::atomic<float> meterInputDb { -120.0f };
    std::atomic<float> meterScDb { -120.0f };
    std::atomic<bool> sidechainConnected { false };
    std::atomic<uint32_t> processCounter { 0 };

    float agCoeff = 0.01f;
    float agGainCoeff = 0.01f;
    float agGain = 1.0f;
    float inPower = 1.0e-8f;
    float wetPower = 1.0e-8f;
    std::array<std::atomic<float>, kTessituras> tessMeter;
    std::array<std::atomic<float>, kTessituras> tessBoostMeter;
    std::array<float, kTessituras> tessAccum {};
    std::array<float, kTessituras> tessBoostAccum {};

    std::array<float, kWavePoints> waveIn {}, waveOut {}, waveGr {};
    int wavePos = 0;
    int waveCount = 0;
    int waveHold = 0;
    float liveGrDb = 0.0f;
    mutable std::mutex waveMutex;
    std::vector<float> specMag, specGr, specBoost, pubMag, pubGr, pubBoost;
    double specSr = 48000.0;
    int specFft = 2048;
    bool captureSpectrum = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NewProjectAudioProcessor)
};
