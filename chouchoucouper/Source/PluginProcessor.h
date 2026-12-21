#pragma once

#include <JuceHeader.h>
#include "SampleDocument.h"
#include "EditingEngine.h"
#include "AraSupport.h"
#include "PreviewSession.h"
#include "OperationSequencer.h"
#include "SelectionEngine.h"

class ChouchouCouperAudioProcessor : public juce::AudioProcessor,
                                     public juce::AudioProcessorARAExtension
{
public:
    ChouchouCouperAudioProcessor();
    ~ChouchouCouperAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorARAExtension* getARAClientExtensions() override { return this; }

    choucp::SampleDocument& document();
    choucp::EditingEngine& engine();
    choucp::PreviewSession& preview() { return previewSession; }
    choucp::OperationSequencer& sequencer() { return seq; }
    bool loadAudioFile (const juce::File& file);
    bool loadZFile (const juce::File& file);
    bool exportAudioFile (const juce::File& file);
    void notifyEdited();
    bool isBoundToAra() const { return isBoundToARA(); }
    bool stereoLinked() const { return stereoLink; }
    void setStereoLink (bool on) { stereoLink = on; }

    double getHostSampleRate() const { return currentSr; }
    juce::int64 getPlayheadSample() const { return playhead.load(); }
    bool isHostPlaying() const { return playing.load(); }

    std::vector<choucp::SelectionRule> savedRules;

private:
    choucp::CouperDocumentController* araController();
    choucp::SampleDocument localDoc;
    choucp::EditingEngine localEngine { localDoc };
    choucp::PreviewSession previewSession;
    choucp::OperationSequencer seq;
    double currentSr = 48000.0;
    bool stereoLink = true;
    std::atomic<juce::int64> playhead { 0 };
    std::atomic<bool> playing { false };
};
