#pragma once

#include <JuceHeader.h>
#include <atomic>
#include "SampleDocument.h"
#include "EditingEngine.h"
#include "AraSupport.h"
#include "PreviewSession.h"
#include "OperationSequencer.h"
#include "SelectionEngine.h"
#include "TransportSync.h"

class ChouchouCouperAudioProcessor : public juce::AudioProcessor,
                                     public juce::AudioProcessorARAExtension
{
public:
    // Who drives playback:
    //  AraHost     ARA clip, the plugin controls the DAW transport (ARA playback controller)
    //  AraLocal    ARA clip but the host offers no transport control: the plugin auditions by itself
    //  HostInsert  plain insert (VST3 / AU / AAX): plays the document on the host timeline, auditions when stopped
    //  Standalone  no host: the plugin's own transport
    enum class SyncMode { AraHost, AraLocal, HostInsert, Standalone };

    struct HostInfo
    {
        bool valid = false, playing = false, recording = false, looping = false;
        bool hasBpm = false, hasSig = false, hasPpq = false, hasLoop = false;
        double seconds = 0.0, ppq = 0.0, bpm = 120.0, barStartPpq = 0.0, loopStartPpq = 0.0, loopEndPpq = 0.0;
        int num = 4, den = 4, barCount = -1;
        juce::int64 samples = 0;
        double hostRate = 48000.0;
        double stampMs = 0.0;
    };

    struct PlayheadView
    {
        double index = -1.0;      // document sample index, < 0 when unknown
        bool running = false;     // playing now
        bool fromHost = false;    // host playhead (false: plugin transport)
    };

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

    // ---- transport and DAW sync (message thread) ----
    SyncMode syncMode();
    juce::String syncModeText();
    HostInfo hostInfo() const;
    double hostSecondsNow() const;
    void updateSync();
    const choucp::sync::TempoMap& tempoMap() const { return tempo; }
    const choucp::sync::TimelineMap& timelineMap() const { return timeline; }
    PlayheadView playheadView() const;
    bool hostLoopRange (double& firstIndex, double& endIndex) const;

    bool isRunning() const;
    bool isPaused() const;
    bool canControlTransport();
    bool play();
    void pause();
    void stop();
    bool togglePlayStop();
    bool playRange (int first, int endExclusive);
    void locate (int docIndex);
    void returnToStart();

    void setLoop (bool on);
    bool isLoopOn() const { return loopOn.load(); }
    void setLoopRange (int first, int endExclusive);
    juce::Range<int> getLoopRange() const { return { loopFirst.load(), loopEnd.load() }; }

    void setAnchorToHostPosition();
    void setAnchorSeconds (double s) { anchorSec.store (s); }
    double getAnchorSeconds() const { return anchorSec.load(); }

    void selectFromHost (const juce::ARAViewSelection& selection);

    std::vector<choucp::SelectionRule> savedRules;

private:
    enum LocalState { kStopped = 0, kPlaying = 1, kPaused = 2 };

    choucp::CouperDocumentController* araController();
    void captureHost();
    void renderLocal (juce::AudioBuffer<float>& buffer, choucp::SampleDocument& doc, int numSamples);
    void renderHostTimeline (juce::AudioBuffer<float>& buffer, choucp::SampleDocument& doc, const HostInfo& h);
    double timelineSecondsOf (double docIndex) const { return timeline.secondsAt (docIndex); }

    choucp::SampleDocument localDoc;
    choucp::EditingEngine localEngine { localDoc };
    choucp::PreviewSession previewSession;
    choucp::OperationSequencer seq;
    double currentSr = 48000.0;
    bool stereoLink = true;

    mutable juce::SpinLock hostLock;
    HostInfo host;
    HostInfo audioHost;

    std::atomic<int> localState { kStopped };
    std::atomic<double> localPos { 0.0 }, localStart { 0.0 }, localStopAt { -1.0 }, localSeek { -1.0 };
    std::atomic<double> localStampMs { 0.0 }, localRate { 1.0 };
    std::atomic<bool> loopOn { false };
    std::atomic<int> loopFirst { 0 }, loopEnd { 0 };
    std::atomic<double> anchorSec { 0.0 };

    choucp::sync::TempoMap tempo;
    choucp::sync::TimelineMap timeline;
    bool lastHostPlaying = false;
    double hostPlayStartSec = 0.0;
    double araStopAtSec = -1.0;
    juce::Range<int> sentCycle;
    bool sentCycleOn = false;
};
