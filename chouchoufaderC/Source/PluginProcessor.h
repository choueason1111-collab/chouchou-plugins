#pragma once

#include <JuceHeader.h>
#include "FaderEngine.h"
#include <atomic>

class ChouchouFaderCAudioProcessor : public juce::AudioProcessor
{
public:
    ChouchouFaderCAudioProcessor();
    ~ChouchouFaderCAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "chouchoufaderC"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }

    float getGainDb() const noexcept { return gainDb.load(); }
    float getGainDbL() const noexcept { return gainDbL.load(); }
    float getGainDbR() const noexcept { return gainDbR.load(); }
    float getReductionDb() const noexcept { return reductionDb.load(); }
    float getReductionDbL() const noexcept { return reductionDbL.load(); }
    float getReductionDbR() const noexcept { return reductionDbR.load(); }
    float getInputDb() const noexcept { return inputDb.load(); }
    float getOutputDb() const noexcept { return outputDb.load(); }
    bool  isDual() const noexcept { return dual.load(); }

    static constexpr const char* kThreshold = "threshold";
    static constexpr const char* kRatio     = "ratio";
    static constexpr const char* kAttack    = "attack";
    static constexpr const char* kRelease   = "release";
    static constexpr const char* kKnee      = "knee";
    static constexpr const char* kMix       = "mix";
    static constexpr const char* kOutput    = "output";
    static constexpr const char* kStereo    = "stereo";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    chouchou_fader::Settings readSettings() const noexcept;

    juce::AudioProcessorValueTreeState apvts;
    chouchou_fader::Engine engineL;
    chouchou_fader::Engine engineR;
    bool lastDual = false;
    std::atomic<float> gainDb { 0.0f };
    std::atomic<float> gainDbL { 0.0f };
    std::atomic<float> gainDbR { 0.0f };
    std::atomic<float> reductionDb { 0.0f };
    std::atomic<float> reductionDbL { 0.0f };
    std::atomic<float> reductionDbR { 0.0f };
    std::atomic<float> inputDb { -120.0f };
    std::atomic<float> outputDb { -120.0f };
    std::atomic<bool> dual { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChouchouFaderCAudioProcessor)
};
