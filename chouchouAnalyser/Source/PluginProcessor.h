#pragma once

#include <JuceHeader.h>
#include "AnalysisCore.h"

// Lock-free single-producer / single-consumer capture of the audio blocks (audio thread -> worker).
class CaptureFifo
{
public:
    void prepare (int frames, int blocks)
    {
        sampleFifo.setTotalSize (frames);
        blockFifo.setTotalSize (blocks);
        for (auto& c : data) c.assign ((size_t) frames, 0.0f);
        infos.assign ((size_t) blocks, chouan::BlockInfo{});
        overflow.store (0);
    }

    void reset() { sampleFifo.reset(); blockFifo.reset(); }

    // audio thread. Drops the new block (and counts it) when the worker cannot keep up.
    bool push (const chouan::BlockInfo& info, const float* aL, const float* aR, const float* bL, const float* bR)
    {
        const int n = info.n;
        if (sampleFifo.getFreeSpace() < n || blockFifo.getFreeSpace() < 1)
        {
            overflow.fetch_add (1);
            return false;
        }
        int s1, n1, s2, n2;
        sampleFifo.prepareToWrite (n, s1, n1, s2, n2);
        const float* src[4] = { aL, aR, bL, bR };
        for (int c = 0; c < 4; ++c)
        {
            if (n1 > 0) std::copy_n (src[c], n1, data[(size_t) c].data() + s1);
            if (n2 > 0) std::copy_n (src[c] + n1, n2, data[(size_t) c].data() + s2);
        }
        sampleFifo.finishedWrite (n1 + n2);
        int b1, bn1, b2, bn2;
        blockFifo.prepareToWrite (1, b1, bn1, b2, bn2);
        infos[(size_t) (bn1 > 0 ? b1 : b2)] = info;
        blockFifo.finishedWrite (1);
        return true;
    }

    // worker thread
    bool pop (chouan::BlockInfo& info, std::array<std::vector<float>, 4>& out)
    {
        if (blockFifo.getNumReady() < 1) return false;
        int b1, bn1, b2, bn2;
        blockFifo.prepareToRead (1, b1, bn1, b2, bn2);
        info = infos[(size_t) (bn1 > 0 ? b1 : b2)];
        blockFifo.finishedRead (1);
        const int n = info.n;
        int s1, n1, s2, n2;
        sampleFifo.prepareToRead (n, s1, n1, s2, n2);
        for (int c = 0; c < 4; ++c)
        {
            out[(size_t) c].resize ((size_t) n);
            if (n1 > 0) std::copy_n (data[(size_t) c].data() + s1, n1, out[(size_t) c].data());
            if (n2 > 0) std::copy_n (data[(size_t) c].data() + s2, n2, out[(size_t) c].data() + n1);
        }
        sampleFifo.finishedRead (n1 + n2);
        return true;
    }

    uint64_t overflowCount() const { return overflow.load(); }
    void clearOverflow() { overflow.store (0); }

private:
    juce::AbstractFifo sampleFifo { 1024 }, blockFifo { 16 };
    std::array<std::vector<float>, 4> data;
    std::vector<chouan::BlockInfo> infos;
    std::atomic<uint64_t> overflow { 0 };
};

class ChouchouAnalyserAudioProcessor : public juce::AudioProcessor
{
public:
    ChouchouAnalyserAudioProcessor();
    ~ChouchouAnalyserAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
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

    juce::AudioProcessorValueTreeState& getAPVTS() { return apvts; }
    chouan::AnalysisCore& core() { return analysisCore; }

    // worker control (tests run the worker synchronously through drainNow)
    void startWorker();
    void stopWorker();
    void drainNow();
    uint64_t overflowCount() const { return fifo.overflowCount(); }

    // display / analysis settings, stored in the plug-in state (not automation parameters)
    float uiFloat (const juce::String& id, float def) const;
    int   uiInt (const juce::String& id, int def) const;
    bool  uiBool (const juce::String& id, bool def) const;
    juce::int64 uiInt64 (const juce::String& id, juce::int64 def) const;
    juce::String uiString (const juce::String& id, const juce::String& def) const;
    bool  uiHas (const juce::String& id) const;
    void setUi (const juce::String& id, const juce::var& v);
    void applyUiToCore();
    juce::ValueTree uiSnapshot() const;
    void restoreUi (const juce::ValueTree& t);

    // monitor mode: 0 off, 1 A, 2 B, 3 Delta
    void applyMonitor();

    static constexpr const char* kTrimA = "aTrim";
    static constexpr const char* kTrimB = "bTrim";
    static constexpr const char* kInvA  = "aInv";
    static constexpr const char* kInvB  = "bInv";
    static constexpr const char* kMonGain = "monGain";

private:
    class Worker : public juce::Thread
    {
    public:
        explicit Worker (ChouchouAnalyserAudioProcessor& p) : juce::Thread ("chouchouAnalyser worker"), owner (p) {}
        void run() override { while (! threadShouldExit()) { if (! owner.drainOnce()) wait (3); } }
    private:
        ChouchouAnalyserAudioProcessor& owner;
    };

    bool drainOnce();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    chouan::AnalysisCore analysisCore;
    CaptureFifo fifo;
    std::unique_ptr<Worker> worker;
    std::mutex drainMutex;
    std::array<std::vector<float>, 4> scratch;
    std::vector<float> zeros;

    mutable juce::CriticalSection uiLock;
    juce::ValueTree uiTree { "UI" };

    std::atomic<float>* pTrimA = nullptr; std::atomic<float>* pTrimB = nullptr;
    std::atomic<float>* pInvA = nullptr;  std::atomic<float>* pInvB = nullptr;
    std::atomic<float>* pMonGain = nullptr;

    // monitor (audio thread reads the atomics; filters are plain biquads, no allocation)
    std::atomic<int> monSrc { 0 };
    std::atomic<float> monLo { 200.0f }, monHi { 2000.0f };
    chouan::Biquad monHp[4][2], monLp[4][2];   // [channel][stage]
    float monAppliedLo = -1.0f, monAppliedHi = -1.0f;
    double sr = 48000.0;
    int blockSize = 512;
};
