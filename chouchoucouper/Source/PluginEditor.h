#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "WaveView.h"
#include "InspectorPanel.h"
#include "PixelOps.h"

class ChouchouCouperEditor : public juce::AudioProcessorEditor,
                             public juce::AudioProcessorEditorARAExtension,
                             private juce::Timer,
                             private juce::ChangeListener,
                             private juce::ARAEditorView::Listener
{
public:
    explicit ChouchouCouperEditor (ChouchouCouperAudioProcessor&);
    ~ChouchouCouperEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void onNewSelection (const juce::ARAViewSelection& selection) override;
    void transportPlaySelection();
    void refreshTransport();
    void setTransportMessage (const juce::String& text);
    void bindDocument();
    void refreshHistory();
    void refreshInspector();
    void applyUiColours();
    void syncToolButtons();
    void syncNavControls();
    void showShortcutHelp();
    void rebuildOpList();
    void fillParamsFromUi (choucp::OpParams& p);
    void runPreview();
    void runApply();
    void runCancel();
    void afterEdit();
    void saveLayout();
    void restoreLayout();
    void restoreDefaultLayout();
    juce::File layoutFile() const;

    ChouchouCouperAudioProcessor& proc;
    choucp::WaveView wave;
    choucp::InspectorPanel inspector;
    juce::Label title, status, formulaLabel;
    juce::TextEditor formula, script, paramA, paramB, paramWin, paramSeed, paramRadius, indexBox, valueBox, timeBox, ampMin, ampMax, zoomBox;
    juce::ComboBox category, operation, channelView, snapMode, rulerMode, deleteMode, numericRep, boundary, logicMode, featurePreset;
    juce::ComboBox zoomPreset, followMode, ampScale;
    juce::TextEditor gotoBox;
    juce::TextButton helpBtn { "?" };
    juce::TooltipWindow tooltips { this, 700 };
    std::vector<choucp::Tool> toolIds;
    juce::ToggleButton stereoLink { "Stereo link" }, crossfade { "Crossfade" }, zeroCross { "Zero-cross" }, showInspector { "Inspector" }, showOps { "Ops" }, lightTheme { "Light" };
    juce::ListBox history, seqList;
    juce::TextButton loadBtn { "Load" }, loadZBtn { "Load Z" }, exportBtn { "Export" }, fitBtn { "All" };
    juce::TextButton undoBtn { "Undo" }, redoBtn { "Redo" }, commitBtn { "Commit" }, revertBtn { "Revert" };
    juce::TextButton previewBtn { "Preview" }, applyBtn { "Apply" }, cancelBtn { "Cancel" };
    juce::TextButton zinBtn { "H+" }, zoutBtn { "H-" }, vinBtn { "V+" }, voutBtn { "V-" };
    juce::TextButton fitSelBtn { "Sel" }, fitAmpBtn { "Fit amp" }, centerAmpBtn { "Amp 1" }, zoomCurBtn { "1:1" };
    juce::TextButton selAllBtn { "All" }, selNoneBtn { "None" }, selInvBtn { "Inv" }, selExpBtn { "Expand" }, selConBtn { "Contract" };
    juce::TextButton prevSelBtn { "Prev sel" }, nextSelBtn { "Next sel" }, navBackBtn { "<" }, navFwdBtn { ">" };
    juce::TextButton copyBtn { "Copy" }, pasteBtn { "Paste" }, dupBtn { "Dup" }, replBtn { "Replace" }, delBtn { "Delete" };
    juce::TextButton seqAddBtn { "Seq+" }, seqDelBtn { "Seq-" }, seqUpBtn { "Up" }, seqDnBtn { "Dn" }, seqPrevBtn { "Seq prev" }, seqSaveBtn { "Seq save" }, seqLoadBtn { "Seq load" }, seqApplyBtn { "Seq apply" };
    juce::TextButton ruleSaveBtn { "Rule save" }, ruleLoadBtn { "Rule load" }, layoutSaveBtn { "Save layout" }, layoutDefBtn { "Default layout" };
    juce::TextButton goIndexBtn { "Go n" }, setValBtn { "Set val" }, selTimeBtn { "Sel time" }, selAmpBtn { "Sel amp" }, selFormBtn { "Sel f" };
    juce::OwnedArray<juce::TextButton> toolBtns;

    juce::TextButton startBtn { "|<" }, playBtn { "Play" }, pauseBtn { "Pause" }, stopBtn { "Stop" }, playSelBtn { "Play sel" };
    juce::TextButton loopBtn { "Loop" }, linkBtn { "Link" }, syncSelBtn { "Sync sel" }, anchorBtn { "Anchor" };
    juce::Label posLabel, barsLabel, tempoLabel, modeLabel;

    struct HistoryModel : public juce::ListBoxModel
    {
        explicit HistoryModel (ChouchouCouperAudioProcessor& p) : proc (p) {}
        int getNumRows() override { return (int) proc.document().getHistory().size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override;
        ChouchouCouperAudioProcessor& proc;
    } historyModel;

    struct SeqModel : public juce::ListBoxModel
    {
        explicit SeqModel (ChouchouCouperAudioProcessor& p) : proc (p) {}
        int getNumRows() override { return (int) proc.sequencer().steps.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override;
        ChouchouCouperAudioProcessor& proc;
    } seqModel;

    std::unique_ptr<juce::FileChooser> chooser;
    choucp::SampleDocument* boundDoc = nullptr;
    int lastCursor = -1;
    juce::String transportMessage;
    int transportMessageTicks = 0;
    bool fittedOnce = false;
    bool inspectorVisible = true;
    bool opsVisible = true;
    int inspectorW = 240;
    int opsW = 280;
};
