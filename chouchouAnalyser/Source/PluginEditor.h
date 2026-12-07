#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Views.h"

namespace chouan
{
// Two components separated by a draggable splitter.
class SplitPane : public juce::Component
{
public:
    SplitPane (bool sideBySide, float initialRatio) : horizontal (sideBySide), ratio (initialRatio) {}

    void setChildren (juce::Component* a, juce::Component* b)
    {
        first = a; second = b;
        addAndMakeVisible (*a);
        addAndMakeVisible (*b);
        resized();
    }
    float getRatio() const { return ratio; }
    void setRatio (float r) { ratio = juce::jlimit (0.1f, 0.9f, r); resized(); repaint(); }
    std::function<void (float)> onRatio;

    void resized() override
    {
        if (first == nullptr || second == nullptr) return;
        auto r = getLocalBounds();
        if (horizontal)
        {
            const int w = (int) ((float) r.getWidth() * ratio);
            first->setBounds (r.removeFromLeft (w - kBar / 2));
            r.removeFromLeft (kBar);
            second->setBounds (r);
        }
        else
        {
            const int h = (int) ((float) r.getHeight() * ratio);
            first->setBounds (r.removeFromTop (h - kBar / 2));
            r.removeFromTop (kBar);
            second->setBounds (r);
        }
    }

    // The pane itself must keep the default hit-test: a parent that refuses the hit hides all of its children.
    // The children cover everything except the splitter bar, so only the bar reaches these handlers.
    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (barBounds().contains (e.getPosition()) ? (horizontal ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::UpDownResizeCursor)
                                                               : juce::MouseCursor::NormalCursor);
    }
    void mouseDown (const juce::MouseEvent& e) override { dragging = barBounds().expanded (2).contains (e.getMouseDownPosition()); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging) return;
        const float pos = horizontal ? (float) e.x / (float) std::max (1, getWidth()) : (float) e.y / (float) std::max (1, getHeight());
        setRatio (pos);
        if (onRatio) onRatio (ratio);
    }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
    void paint (juce::Graphics& g) override { g.setColour (theme::gridHi); g.fillRect (barBounds()); }

private:
    static constexpr int kBar = 6;
    juce::Rectangle<int> barBounds() const
    {
        if (horizontal) { const int w = (int) ((float) getWidth() * ratio); return { w - kBar / 2, 0, kBar, getHeight() }; }
        const int h = (int) ((float) getHeight() * ratio);
        return { 0, h - kBar / 2, getWidth(), kBar };
    }
    bool horizontal;
    float ratio;
    bool dragging = false;
    juce::Component* first = nullptr;
    juce::Component* second = nullptr;
};

class ChouchouAnalyserEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChouchouAnalyserEditor (ChouchouAnalyserAudioProcessor& p);
    ~ChouchouAnalyserEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static const char* layoutName (int i);
    static constexpr int kNumLayouts = 4;

    void setLayout (int index);
    int getLayout() const { return layout; }
    void setToolsVisible (bool v);
    bool isToolsVisible() const { return toolsVisible; }
    void setMaximised (PanelHolder* h);

    PanelHolder* holder (const juce::String& id);
    std::vector<PanelHolder*> allHolders();
    std::vector<PanelHolder*> visibleLayoutHolders();
    WavePanel& wave() { return *wavePanel; }
    ToolsPanel& tools() { return *toolsPanel; }
    SpectrumPanel& spectrumPanel (int i) { return *spectra[(size_t) i]; }
    std::vector<SplitPane*> splitPanes() { std::vector<SplitPane*> v; for (auto& p : panes) v.push_back (p.get()); return v; }

    // named layouts (stored in the plug-in state)
    juce::StringArray namedLayouts() const;
    void saveNamedLayout (const juce::String& name);
    bool loadNamedLayout (const juce::String& name);
    void deleteNamedLayout (const juce::String& name);

private:
    void timerCallback() override;
    void rebuildLayout();
    void showLayoutMenu();
    void promptSaveLayout();
    void showColours();
    juce::String statusText (const Snapshot& s) const;
    std::vector<float> currentRatios() const;

    ChouchouAnalyserAudioProcessor& proc;
    int layout = 0;
    bool toolsVisible = false;
    PanelHolder* maximised = nullptr;

    // panels (contents)
    std::unique_ptr<WavePanel> wavePanel;
    std::unique_ptr<MeasurePanel> measurePanel;
    std::array<std::unique_ptr<SpectrumPanel>, 4> spectra;
    std::unique_ptr<ToolsPanel> toolsPanel;
    // holders (declared after the contents: destroyed first)
    std::unique_ptr<PanelHolder> hWave, hMeasure, hTools;
    std::array<std::unique_ptr<PanelHolder>, 4> hSpectra;

    std::vector<std::unique_ptr<SplitPane>> panes;
    juce::Component* root = nullptr;

    juce::TextButton layoutButtons[kNumLayouts];
    juce::TextButton freezeButton { "Freeze" }, clearButton { "Clear" }, toolsButton { "Tools" }, layoutsButton { "Layouts..." }, colourButton { "A/B colours" };
    juce::Label status;
    juce::ComponentBoundsConstrainer constrainer;
    std::unique_ptr<juce::AlertWindow> saveDialog;
    static constexpr int kTopBar = 32, kToolsWidth = 360;
};
} // namespace chouan

using ChouchouAnalyserEditor = chouan::ChouchouAnalyserEditor;
