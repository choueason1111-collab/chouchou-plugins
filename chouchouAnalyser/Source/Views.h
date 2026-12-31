#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Export.h"
#include "SpectrumColourMap.h"
#include "WaveMapping.h"

namespace chouan
{
using Proc = ChouchouAnalyserAudioProcessor;

namespace theme
{
const juce::Colour bg      { 0xff101216 };
const juce::Colour panel   { 0xff181b21 };
const juce::Colour panel2  { 0xff20242c };
const juce::Colour grid    { 0xff2b313b };
const juce::Colour gridHi  { 0xff3b4350 };
const juce::Colour text    { 0xffd0d6e0 };
const juce::Colour dim     { 0xff7d8795 };
const juce::Colour accent  { 0xff5aa9ff };
const juce::Colour raw     { 0xffe05cc0 };     // Delta (raw)
const juce::Colour aligned { 0xff6be08a };     // Delta (aligned)
const juce::Colour clip    { 0xffff4d4d };
const juce::Colour trans   { 0xffffd84d };
const juce::Colour silent  { 0xff8c96a6 };

juce::Colour colourA (const Proc& p);
juce::Colour colourB (const Proc& p);
} // namespace theme

// ------------------------------------------------------------------ small ui-bound controls (stored in the plug-in state)
class UiToggle : public juce::TextButton
{
public:
    UiToggle (Proc& p, const juce::String& keyIn, const juce::String& text, bool def, std::function<void()> changed = {});
    void sync();
    void rebind (const juce::String& newKey, bool def) { key = newKey; defValue = def; sync(); }
    juce::String key;
private:
    Proc& proc;
    bool defValue;
};

class UiCombo : public juce::ComboBox
{
public:
    // item i has the value firstValue + i
    UiCombo (Proc& p, const juce::String& keyIn, const juce::StringArray& items, int firstValue, int def, std::function<void()> changed = {});
    UiCombo (Proc& p, const juce::String& keyIn, const juce::StringArray& items, const std::vector<int>& values, int def, std::function<void()> changed = {});
    void sync();
    void rebind (const juce::String& newKey, int def) { key = newKey; defValue = def; sync(); }
    juce::String key;
private:
    void fill (const juce::StringArray& items);
    Proc& proc;
    std::vector<int> vals;
    int defValue;
};

class UiSlider : public juce::Slider
{
public:
    UiSlider (Proc& p, const juce::String& keyIn, double lo, double hi, double step, double def,
              const juce::String& suffix = {}, double skewMid = 0.0, std::function<void()> changed = {});
    void sync();
    void rebind (const juce::String& newKey, double def) { key = newKey; defValue = def; sync(); }
    juce::String key;
private:
    Proc& proc;
    double defValue;
};

class UiText : public juce::TextEditor
{
public:
    UiText (Proc& p, const juce::String& keyIn, const juce::String& def, bool multiline);
    void sync();
    const juce::String key;
private:
    Proc& proc;
    juce::String defValue;
};

juce::StringArray diffSourceNames();
DisplaySettings readDisplay (const Proc& p, const juce::String& set);         // set = "A", "B" or "D"
DisplaySettings displayDefaults (const juce::String& set);

// ------------------------------------------------------------------ panel container with detach / maximise
class DetachedWindow : public juce::DocumentWindow
{
public:
    DetachedWindow (const juce::String& title) : juce::DocumentWindow (title, theme::panel, juce::DocumentWindow::closeButton | juce::DocumentWindow::maximiseButton) {}
    void closeButtonPressed() override { if (onClose) onClose(); }
    void moved() override { if (onBounds) onBounds(); }
    void resized() override { juce::DocumentWindow::resized(); if (onBounds) onBounds(); }
    std::function<void()> onClose, onBounds;
};

class PanelHolder : public juce::Component
{
public:
    PanelHolder (Proc& p, const juce::String& id, const juce::String& title, juce::Component& content);
    ~PanelHolder() override;

    bool isDetached() const { return window != nullptr; }
    void detach();
    void attach();
    void restoreIfDetached();                 // re-opens the window saved in the plug-in state
    const juce::String& panelId() const { return id; }
    juce::Component& getContent() { return content; }
    juce::Component* getWindowComponent() { return window.get(); }

    std::function<void (PanelHolder*)> onMaximise;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void saveBounds();

    Proc& proc;
    juce::String id, title;
    juce::Component& content;
    std::unique_ptr<DetachedWindow> window;
    juce::TextButton btnDetach { "Detach" }, btnMax { "Max" };
};

// ------------------------------------------------------------------ waveform view
class WavePanel : public juce::Component, private juce::Timer
{
public:
    explicit WavePanel (Proc& p);
    ~WavePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void zoom (double factor);
    void zoomVertical (double factor);                 // amplitude zoom (gain before the lane scaling); 1 = full scale
    void resetVertical();
    double verticalGain() const { return std::exp (dispLogV); }     // drawn (animated)
    double targetVerticalGain() const;
    // amplitude -> lane position in [-8, 8] (1 = lane edge) for a vertical gain; dB mode maps a 60 dB window below 0 dB
    static float mapAmplitude (float v, double gain, bool dbScale);
    struct Tick { double seconds; float x; juce::String label; };
    // ruler ticks for a viewport: x is in plot pixels, labels carry enough decimals to tell neighbours apart
    static std::vector<Tick> rulerTicks (const WaveViewport& vp, double fs, int widthPx);
    void fitAll();
    void fitHf();                                      // display gain so the visible HF peak fills the HF lane
    double hfGain() const;
    bool followOn() const;
    void setSelection (int64_t a, int64_t b);          // timeline samples
    bool getSelection (int64_t& a, int64_t& b) const;
    void clearSelection();
    void syncControls();
    WaveViewport currentViewport() const { return vp; }            // what is drawn (animated)
    WaveViewport targetViewport() const { return tvp; }            // where the animation is heading
    void refreshViewport();                            // jump straight to the state (mouse handlers, tests)
    void advanceView (double seconds);                 // one animation step towards the target (paint calls it)
    bool isAnimating() const { return animating; }
    bool preFader() const { return proc.uiInt ("wv_fader", 0) == 1; }
    juce::Rectangle<int> plotArea() const;
    juce::Rectangle<int> rulerArea() const;

private:
    void timerCallback() override;
    int64_t playhead() const;
    void drawLane (juce::Graphics&, juce::Rectangle<int> r, const juce::String& label,
                   const std::vector<std::array<int, 4>>& traces, int stream, const std::vector<Event>& ev,
                   const std::vector<ZcrFrame>& zcr, double fs, bool hfDetail, double hfCutoffHz);

    void computeTarget();                              // state (span / end / follow) -> tvp
    Proc& proc;
    WaveViewport vp, tvp;                              // drawn / target viewport
    bool dispInit = false, animating = false, lastFollow = true;
    double logSpan = 0.0, dispEnd = 0.0, lastTSpan = 0.0, lastTEnd = 0.0, anchorTime = 0.0, anchorFrac = 0.0;
    bool anchorMode = false;
    double spanVel = 0.0, endVel = 0.0;
    double dispLogV = 0.0, vVel = 0.0;
    float lastY = 0.0f;
    double lastPaintMs = 0.0;
    int currentHz = 30;
    int64_t frozenPos = 0;
    bool wasFrozen = false;
    int dragMode = 0;                                  // 1 pan, 2 select, 3 move In, 4 move Out, 5 vertical zoom (axis drag)
    int64_t selAnchor = 0;
    float lastX = 0.0f;
    int mouseX = -1, mouseY = -1;
    int toolbarH = 52;

    UiToggle follow, dbScale, stack, showA, showB, showRaw, showAl, showClip, showTrans, showSil, showZcr, showHf;
    UiCombo chan, fader, hfCut;                        // fader: 0 = post-fader (after trim / polarity), 1 = pre-fader
    juce::TextButton zoomIn { "+" }, zoomOut { "-" }, vIn { "V+" }, vOut { "V-" }, vReset { "V1" }, fit { "Fit" }, clearSel { "Clear In/Out" }, loopSel { "Loop > In/Out" };
    juce::TextButton hfFit { "HF fit" }, hfIn { "HF+" }, hfOut { "HF-" };
};

// ------------------------------------------------------------------ spectrum / transfer function / spectrogram view
class SpectrumPanel : public juce::Component, private juce::Timer
{
public:
    enum Mode { Spectrum = 0, Octaves, TransferMag, Phase, GroupDelay, Coherence, SpecA, SpecB, SpecDelta, Cascade3D, kNumModes };

    SpectrumPanel (Proc& p, const juce::String& prefix, int defaultMode);
    ~SpectrumPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    int getMode() const;
    void setMode (int m);
    void syncControls();

    // Spectrogram image rendered with the shared ColourMap chain (also used by the self-test of the UI).
    juce::Image renderSpectrogram (int kind, int width, int height, float fMin, float fMax, int cols);
    juce::Rectangle<int> plotArea() const;

    bool logScale() const;
    float dbHi() const;
    float dbLo() const;
    void zoomFrequency (double factor, float anchorX);
    void zoomAmplitude (double factor, float anchorY);
    void panFrequency (double fraction);
    void panAmplitude (double db);
    void fitAll();
    void resetZoom();
    void zoomToSelection();
    void fitSelection();
    void autoScale();
    void undoNav();
    void redoNav();
    void saveView (int slot);
    void recallView (int slot);
    bool hasSelection() const { return selOn; }
    float selectionLo() const { return std::min (selF0, selF1); }
    float selectionHi() const { return std::max (selF0, selF1); }
    juce::String analysisText();

private:
    void timerCallback() override;
    juce::String key (const juce::String& k) const { return prefix + "_" + k; }
    float fMinHz() const;
    float fMaxHz() const;
    float xToFreq (float x) const;
    float freqToX (float f) const;
    float yToFreq (float y, juce::Rectangle<int> img) const;
    float freqToY (float f, juce::Rectangle<int> img) const;
    float yToDb (float y, juce::Rectangle<int> plot) const;
    juce::Rectangle<int> ampArea() const;
    void pushNav();
    void applyRange (float f0, float f1, float d0, float d1, bool fixedDb);
    void clampFrequency (double& f0, double& f1) const;
    void syncRangeEditors();
    void placeMarker();
    juce::String shortcut (const char* id, const char* def) const;
    DisplaySettings displayFor (const juce::String& set) const;
    float autoPeak (const std::shared_ptr<const SpectrumSnapshot>& s, int kind) const;

    void paintSpectrum (juce::Graphics&, juce::Rectangle<int> r, const Snapshot& snap);
    void paintOctaves (juce::Graphics&, juce::Rectangle<int> r, const Snapshot& snap);
    void paintTransfer (juce::Graphics&, juce::Rectangle<int> r, const Snapshot& snap, int mode);
    void paintSpectrogram (juce::Graphics&, juce::Rectangle<int> r, const Snapshot& snap, int kind);
    void paintCascade (juce::Graphics&, juce::Rectangle<int> r, const Snapshot& snap);
    void paintFreqGrid (juce::Graphics&, juce::Rectangle<int> r, bool labels);
    void paintLegend (juce::Graphics&, juce::Rectangle<int> r, const DisplaySettings& ds, float autoPk);

    Proc& proc;
    juce::String prefix;
    int defMode = 0;
    int mx = -1, my = -1;
    int toolbarH = 28;
    bool dragRegion = false;
    bool dragPan = false, dragSelect = false;
    float panX = 0.0f, panY = 0.0f;
    bool selOn = false;
    float selF0 = 0.0f, selF1 = 0.0f;
    struct NavState { float fmin = 20.0f, fmax = 20000.0f, dblo = -110.0f, dbhi = 0.0f; bool fixed = false, log = true; };
    std::vector<NavState> undoStack, redoStack;
    NavState captureNav() const;
    int64_t regAnchorT = 0;
    float regAnchorF = 0.0f;
    juce::Rectangle<int> lastMain;
    // geometry / data of the last painted spectrogram (for the cursor)
    juce::Rectangle<int> lastImgRect;
    std::vector<int64_t> lastColPos;
    int lastColsShown = 0;
    std::vector<float> regionAvg, regionPeak;
    double regionStamp = 0.0;
    int64_t regionKey0 = -1, regionKey1 = -1;
    std::vector<float> curA, curB, curD;
    juce::Image specImage;

    UiCombo mode;
    UiToggle showA, showB, showDelta, peaks, hold, avg, mx_, refs, fill, harm, unwrap, lr;
    UiToggle logBtn, autoBtn, lockH, lockV, hideBar;
    juce::TextButton fDown { "F-" }, fUp { "F+" }, tDown { "T-" }, tUp { "T+" }, reset { "Reset" };
    juce::TextButton fit { "Fit" }, undoBtn { "Undo" }, redoBtn { "Redo" }, zoomSel { "Zoom sel" }, fitSel { "Fit sel" };
    juce::TextButton markBtn { "Mark" }, saveViewBtn { "Save" }, view1 { "V1" }, view2 { "V2" }, view3 { "V3" };
    juce::TextEditor fMinEdit, fMaxEdit, dbMinEdit, dbMaxEdit, goEdit, gridEdit;
    juce::Label analysis;
    void refreshAnalysis();
};

inline juce::String SpectrumPanel::analysisText()
{
    refreshAnalysis();
    return analysis.getText();
}

// ------------------------------------------------------------------ measurement table
class MeasurePanel : public juce::Component, private juce::Timer
{
public:
    explicit MeasurePanel (Proc& p);
    ~MeasurePanel() override;
    void paint (juce::Graphics&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    struct Row { juce::String label, a, b, c; bool header = false; };
    std::vector<Row> buildRows() const;               // exposed for the self-test

private:
    void timerCallback() override { if (isShowing()) repaint(); }
    Proc& proc;
    float scrollY = 0.0f;
    WavePanel* wave = nullptr;
    mutable SegmentStats segCache;
    mutable int64_t segKey0 = -1, segKey1 = -1;
    mutable double segTime = 0.0;
public:
    void setWavePanel (WavePanel* w) { wave = w; }
};

// ------------------------------------------------------------------ tools (tabs)
class ControlPage : public juce::Component
{
public:
    ControlPage() = default;
    void resized() override;

    UiSlider* addSlider (Proc& p, const juce::String& label, const juce::String& key, double lo, double hi, double step, double def,
                    const juce::String& suffix = {}, double skewMid = 0.0);
    UiCombo* addCombo (Proc& p, const juce::String& label, const juce::String& key, const juce::StringArray& items, int first, int def, std::function<void()> changed = {});
    UiCombo* addComboValues (Proc& p, const juce::String& label, const juce::String& key, const juce::StringArray& items, const std::vector<int>& values, int def);
    UiToggle* addToggle (Proc& p, const juce::String& label, const juce::String& key, bool def);
    void addParamSlider (Proc& p, const juce::String& label, const juce::String& paramId, const juce::String& suffix = {});
    void addParamToggle (Proc& p, const juce::String& label, const juce::String& paramId);
    void addButton (const juce::String& text, std::function<void()> fn);
    void addLabel (const juce::String& text);
    juce::Label* addInfo();                             // dynamic text row (returned for updating)
    void addCustom (juce::Component* c, int height);
    void sync();
    int totalHeight() const { return height; }

private:
    struct Row { std::unique_ptr<juce::Label> label; juce::Component* control = nullptr; int h = 26; bool full = false; };
    std::vector<Row> rows;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<juce::Component*> syncables;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAtt;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAtt;
    int height = 6;
};

class DisplayPreview : public juce::Component, private juce::Timer
{
public:
    explicit DisplayPreview (Proc& p);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { if (isShowing()) repaint(); }
    Proc& proc;
};

class ToolsPanel : public juce::Component, private juce::Timer
{
public:
    ToolsPanel (Proc& p, std::function<juce::Component*()> exportTarget, WavePanel* wave);
    ~ToolsPanel() override;
    void resized() override;
    void syncControls();
    void showTab (int i) { tabs.setCurrentTabIndex (i); }
    int numTabs() const { return tabs.getNumTabs(); }

    // exports (also called by the self-test)
    bool doExport (int what, const juce::File& file);   // 0 csv spectrum, 1 csv events, 2 json, 3 txt, 4 png, 5 wav raw delta, 6 wav aligned delta
    juce::String lastMessage;

private:
    void timerCallback() override;
    void exportAsync (int what, const juce::String& defaultName, const juce::String& pattern);

    Proc& proc;
    std::function<juce::Component*()> exportTarget;
    WavePanel* wave;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    std::vector<std::unique_ptr<ControlPage>> pages;
    std::vector<std::unique_ptr<juce::Viewport>> views;
    juce::Label* alignInfo = nullptr;
    juce::Label* refInfo = nullptr;
    juce::Label* exportInfo = nullptr;
    juce::Label* monitorInfo = nullptr;
    std::unique_ptr<DisplayPreview> preview;
    std::unique_ptr<juce::FileChooser> chooser;
};
} // namespace chouan
