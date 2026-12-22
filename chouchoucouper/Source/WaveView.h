#pragma once

#include <JuceHeader.h>
#include <array>
#include <optional>
#include "PluginProcessor.h"
#include "PixelOps.h"
#include "WaveNavigation.h"

namespace choucp
{
enum class Tool { Select, Point, Draw, Drag, Hand, MultiPoint, Move, Brush, Erase, MultiRange, NonContig, Zoom };
enum class ChannelView { Overlay, Split, Left, Right, Mid, Side };
enum class SnapMode { None, Sample, Zero, Grid, Beat };
enum class RulerMode { Time, Index, Bars, Timeline };
enum class AmpScale { Normalized, Decibel, Percent, Pcm16 };

class WaveView : public juce::Component,
                 private juce::ScrollBar::Listener
{
public:
    explicit WaveView (ChouchouCouperAudioProcessor& p);
    ~WaveView() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;
    void mouseMagnify (const juce::MouseEvent& e, float scaleFactor) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& k) override;

    void setTool (Tool t);
    Tool getTool() const { return tool; }
    void setChannelView (ChannelView v) { chView = v; repaint(); }
    ChannelView getChannelView() const { return chView; }
    void setSnap (SnapMode s) { snap = s; }
    void setRulerMode (RulerMode m) { ruler = m; repaint(); }
    void setAmpScale (AmpScale s) { ampScale = s; repaint(); }
    AmpScale getAmpScale() const { return ampScale; }
    void setGrid (bool h, bool v) { gridH = h; gridV = v; repaint(); }
    void setMarkers (bool on) { markers = on; repaint(); }
    void setBrushValue (float v) { brushValue = v; }
    void setActiveChannel (int c) { activeCh = c; }
    int getActiveChannel() const { return activeCh; }

    // horizontal
    void zoomToFit();
    void zoomToSelection();
    void toggleZoomSelection();
    void zoomToSample();
    void zoomToCursor();
    void zoomInH();
    void zoomOutH();
    void zoomToDuration (double seconds);
    void setCustomZoom (double samplesPerPixel);
    void zoomSamples (double samplesPerPixel);
    void scrollPages (double pages);
    // vertical
    void zoomInV();
    void zoomOutV();
    void scrollVPages (double pages);
    void fitAmplitude();
    void centerAmplitude();
    void setCustomAmp (double mn, double mx);
    // navigation
    void scrollToSample (int index);
    void centerOnCursor();
    bool goTo (const juce::String& position);
    void moveCursorTo (int index, bool extendSelection);
    void followPlayback();
    void setFollowMode (FollowMode m) { followMode = m; if (onViewChanged) onViewChanged(); }
    FollowMode getFollowMode() const { return followMode; }
    void addMarkerAtCursor();
    void removeMarkerNearCursor();
    void clearMarkers() { cueMarkers.clear(); repaint(); }
    bool gotoMarker (int direction);
    const std::vector<int>& getCueMarkers() const { return cueMarkers; }
    void storeZoomMemory (int slot);
    bool recallZoomMemory (int slot);
    void pushNav();
    bool navBack();
    bool navForward();

    double getSamplesPerPixel() const { return view.spp; }
    int hoverIndex() const { return hover; }
    float hoverValue() const { return hoverVal; }
    const ViewState& getView() const { return view; }
    void setView (const ViewState& v) { view = v; viewChanged(); }
    juce::String viewSummary() const;
    static juce::String shortcutHelp();

    std::function<void()> onHover;
    std::function<void()> onEdit;
    std::function<void()> onViewChanged;
    std::function<void()> onToolChanged;
    std::function<void()> onGoToRequest;

private:
    enum class DragMode { None, Pan, Edit, RulerSelect, AmpZoom, OverviewMove, OverviewLeft, OverviewRight, ZoomBox };

    static constexpr int kRulerH = 22, kAmpW = 50, kBarT = 12, kOverviewH = 30, kInfoH = 16;

    void scrollBarMoved (juce::ScrollBar* bar, double newRangeStart) override;
    void viewChanged();
    void syncScrollBars();
    int numSamples() const;
    int waveWidth() const { return juce::jmax (1, waveR.getWidth()); }
    double zoomAnchorX() const;
    int xToSample (int x) const;
    double xToSampleD (double x) const;
    float sampleToX (double i) const;
    juce::Rectangle<int> laneRect (int lane) const;
    int laneAt (int y) const;
    float yToAmp (int y, int ch = 0) const;
    float ampToY (float a, int ch = 0, int lane = -1) const;
    juce::Rectangle<int> waveArea() const { return waveR; }
    int laneCount() const;
    void clampView();
    int snapIndex (int i) const;
    float channelSample (int ch, int i) const;
    void applyEditAt (int i, float v);
    int zeroCrossingFrom (int index, int direction) const;
    double overviewSampleAt (int x) const;
    juce::Range<float> overviewViewBox() const;
    std::vector<double> ampTicks (int lane, std::vector<juce::String>& labels) const;
    void timeTicks (std::vector<double>& major, std::vector<double>& minor, std::vector<juce::String>& labels) const;
    double sampleRate() const;
    void paintTransportMarks (juce::Graphics& g, int n);

    void paintRuler (juce::Graphics& g, int n, double fs);
    void paintAmpRuler (juce::Graphics& g);
    void paintOverview (juce::Graphics& g, const juce::AudioBuffer<float>& shown);
    void paintInfo (juce::Graphics& g);

    ChouchouCouperAudioProcessor& proc;
    juce::ScrollBar hBar { false }, vBar { true };
    juce::Rectangle<int> rulerR, ampR, waveR, overviewR, infoR;
    Tool tool = Tool::Select;
    Tool toolBeforeToggle = Tool::Select;
    ChannelView chView = ChannelView::Overlay;
    SnapMode snap = SnapMode::Sample;
    RulerMode ruler = RulerMode::Time;
    AmpScale ampScale = AmpScale::Normalized;
    FollowMode followMode = FollowMode::Off;
    ViewState view;
    int hover = -1;
    int hoverX = -1;
    float hoverVal = 0.0f;
    int dragAnchor = 0;
    int lastDrawIndex = -1;
    float lastDrawValue = 0.0f;
    DragMode dragMode = DragMode::None;
    bool selecting = false;
    juce::Point<int> panOrigin;
    juce::Point<int> zoomBoxEnd;
    double panStart = 0.0;
    double panVStart = 0.0;
    double overviewGrab = 0.0;
    int activeCh = 0;
    bool gridH = true, gridV = true, markers = true;
    float brushValue = 0.0f;
    std::vector<ViewState> navBackStack, navFwdStack;
    std::array<std::optional<ViewState>, 5> zoomMemory;
    std::optional<ViewState> zoomToggleSaved;
    std::vector<int> cueMarkers;
    std::vector<std::pair<int, float>> multiPts;
    int lastLength = -1;
};
}
