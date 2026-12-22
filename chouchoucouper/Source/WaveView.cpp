#include "WaveView.h"
#include "Theme.h"
#include "PixelOps.h"

namespace choucp
{
WaveView::WaveView (ChouchouCouperAudioProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    for (auto* b : { &hBar, &vBar })
    {
        b->addListener (this);
        b->setAutoHide (false);
        addAndMakeVisible (b);
    }
}

WaveView::~WaveView()
{
    hBar.removeListener (this);
    vBar.removeListener (this);
}

void WaveView::resized()
{
    const int n = numSamples();
    const bool wasAll = lastLength > 0 && view.viewStart <= 0.0
                        && view.spp >= nav::maxSpp (n, waveWidth()) * 0.999;
    auto r = getLocalBounds();
    infoR = r.removeFromBottom (kInfoH);
    overviewR = r.removeFromBottom (kOverviewH).withTrimmedLeft (kAmpW).withTrimmedRight (kBarT).reduced (0, 3);
    hBar.setBounds (r.removeFromBottom (kBarT).withTrimmedLeft (kAmpW).withTrimmedRight (kBarT));
    rulerR = r.removeFromTop (kRulerH).withTrimmedLeft (kAmpW).withTrimmedRight (kBarT);
    vBar.setBounds (r.removeFromRight (kBarT));
    ampR = r.removeFromLeft (kAmpW);
    waveR = r;
    if (wasAll) nav::fitAll (view, n, waveWidth());
    viewChanged();
}

int WaveView::numSamples() const
{
    auto& doc = proc.document();
    return doc.hasPreview() ? doc.playback().getNumSamples() : doc.getNumSamples();
}

double WaveView::sampleRate() const { return juce::jmax (1.0, proc.document().getSampleRate()); }

int WaveView::laneCount() const
{
    return chView == ChannelView::Split ? juce::jmax (1, proc.document().getNumChannels()) : 1;
}

int WaveView::xToSample (int x) const { return (int) std::floor (xToSampleD ((double) x)); }
double WaveView::xToSampleD (double x) const { return nav::sampleAtX (view, x - waveR.getX()); }
float WaveView::sampleToX (double i) const { return (float) (waveR.getX() + nav::xOfSample (view, i)); }

juce::Rectangle<int> WaveView::laneRect (int lane) const
{
    const int lanes = laneCount();
    const int lh = juce::jmax (1, waveR.getHeight() / lanes);
    return { waveR.getX(), waveR.getY() + juce::jlimit (0, lanes - 1, lane) * lh, waveR.getWidth(), lh };
}

int WaveView::laneAt (int y) const
{
    const int lanes = laneCount();
    const int lh = juce::jmax (1, waveR.getHeight() / lanes);
    return juce::jlimit (0, lanes - 1, (y - waveR.getY()) / lh);
}

float WaveView::channelSample (int ch, int i) const
{
    auto& doc = proc.document();
    if (chView == ChannelView::Mid && doc.getNumChannels() > 1)
        return 0.5f * (doc.getSample (0, i) + doc.getSample (1, i));
    if (chView == ChannelView::Side && doc.getNumChannels() > 1)
        return 0.5f * (doc.getSample (0, i) - doc.getSample (1, i));
    if (chView == ChannelView::Left) return doc.getSample (0, i);
    if (chView == ChannelView::Right) return doc.getSample (juce::jmin (1, doc.getNumChannels() - 1), i);
    return doc.getSample (ch, i);
}

float WaveView::ampToY (float a, int, int lane) const
{
    const auto lr = laneRect (juce::jmax (0, lane));
    return (float) nav::ampToY (view, a, lr.getY(), lr.getHeight());
}

float WaveView::yToAmp (int y, int) const
{
    const auto lr = laneRect (laneAt (y));
    return (float) juce::jlimit (-4.0, 4.0, nav::yToAmp (view, y, lr.getY(), lr.getHeight()));
}

void WaveView::clampView() { nav::clamp (view, numSamples(), waveWidth()); }

void WaveView::viewChanged()
{
    clampView();
    syncScrollBars();
    repaint();
    if (onViewChanged) onViewChanged();
}

void WaveView::syncScrollBars()
{
    const double n = (double) juce::jmax (1, numSamples());
    const double vis = juce::jmin (n, nav::visibleSamples (view, waveWidth()));
    hBar.setRangeLimits (0.0, n, juce::dontSendNotification);
    hBar.setCurrentRange (view.viewStart, vis, juce::dontSendNotification);
    hBar.setSingleStepSize (juce::jmax (1.0, vis * 0.05));

    const double bh = nav::baseHalf (view), bc = nav::baseCenter (view);
    const double h = juce::jmin (bh, nav::visibleHalf (view));
    const double c = nav::visibleCenter (view);
    vBar.setRangeLimits (0.0, 2.0 * bh, juce::dontSendNotification);
    vBar.setCurrentRange ((bc + bh) - (c + h), 2.0 * h, juce::dontSendNotification);
    vBar.setSingleStepSize (h * 0.1);
}

void WaveView::scrollBarMoved (juce::ScrollBar* bar, double newRangeStart)
{
    if (bar == &hBar)
        view.viewStart = newRangeStart;
    else
    {
        const double bh = nav::baseHalf (view), bc = nav::baseCenter (view);
        const double h = juce::jmin (bh, nav::visibleHalf (view));
        view.vCenter = (bc + bh - newRangeStart - h) - bc;
    }
    viewChanged();
}

double WaveView::zoomAnchorX() const
{
    const double cx = nav::xOfSample (view, (double) proc.document().getCursor());
    if (cx >= 0.0 && cx <= (double) waveWidth()) return cx;
    return 0.5 * waveWidth();
}

void WaveView::pushNav()
{
    if (! navBackStack.empty())
    {
        const auto& t = navBackStack.back();
        if (t.viewStart == view.viewStart && t.spp == view.spp && t.vZoom == view.vZoom && t.vCenter == view.vCenter)
            return;
    }
    navBackStack.push_back (view);
    if (navBackStack.size() > 200) navBackStack.erase (navBackStack.begin());
    navFwdStack.clear();
}

bool WaveView::navBack()
{
    if (navBackStack.empty()) return false;
    navFwdStack.push_back (view);
    view = navBackStack.back();
    navBackStack.pop_back();
    viewChanged();
    return true;
}

bool WaveView::navForward()
{
    if (navFwdStack.empty()) return false;
    navBackStack.push_back (view);
    view = navFwdStack.back();
    navFwdStack.pop_back();
    viewChanged();
    return true;
}

void WaveView::zoomToFit()
{
    pushNav();
    nav::fitAll (view, numSamples(), waveWidth());
    zoomToggleSaved.reset();
    viewChanged();
}

void WaveView::zoomToSelection()
{
    auto& doc = proc.document();
    if (! doc.hasSelection()) { zoomToFit(); return; }
    pushNav();
    nav::zoomToRange (view, doc.selectionStart(), doc.selectionEnd() + 1.0, numSamples(), waveWidth());
    viewChanged();
}

void WaveView::toggleZoomSelection()
{
    if (zoomToggleSaved.has_value())
    {
        pushNav();
        view = *zoomToggleSaved;
        zoomToggleSaved.reset();
        viewChanged();
        return;
    }
    zoomToggleSaved = view;
    zoomToSelection();
}

void WaveView::zoomToSample()
{
    pushNav();
    view.spp = 1.0 / 16.0;
    nav::centerOn (view, proc.document().getCursor() + 0.5, numSamples(), waveWidth());
    viewChanged();
}

void WaveView::zoomToCursor()
{
    pushNav();
    view.spp = 1.0;
    nav::centerOn (view, proc.document().getCursor(), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::zoomInH()
{
    pushNav();
    nav::zoomH (view, 0.5, zoomAnchorX(), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::zoomOutH()
{
    pushNav();
    nav::zoomH (view, 2.0, zoomAnchorX(), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::zoomToDuration (double seconds)
{
    pushNav();
    const double anchor = nav::sampleAtX (view, zoomAnchorX());
    view.spp = seconds * sampleRate() / (double) waveWidth();
    nav::clampH (view, numSamples(), waveWidth());
    nav::centerOn (view, anchor, numSamples(), waveWidth());
    viewChanged();
}

void WaveView::setCustomZoom (double samplesPerPixel)
{
    if (! (samplesPerPixel > 0.0)) return;
    pushNav();
    nav::setSpp (view, samplesPerPixel, zoomAnchorX(), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::zoomSamples (double samplesPerPixel) { setCustomZoom (samplesPerPixel); }

void WaveView::scrollPages (double pages)
{
    nav::scrollH (view, pages * 0.9 * nav::visibleSamples (view, waveWidth()), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::zoomInV() { nav::zoomV (view, std::sqrt (2.0)); viewChanged(); }
void WaveView::zoomOutV() { nav::zoomV (view, 1.0 / std::sqrt (2.0)); viewChanged(); }

void WaveView::scrollVPages (double pages)
{
    nav::scrollV (view, pages * nav::visibleHalf (view));
    viewChanged();
}

void WaveView::fitAmplitude()
{
    auto& doc = proc.document();
    if (! doc.isLoaded()) return;
    const juce::ScopedReadLock sl (doc.getLock());
    const auto& buf = doc.hasPreview() ? doc.playback() : doc.samples();
    const int n = buf.getNumSamples();
    const int i0 = juce::jlimit (0, juce::jmax (0, n - 1), (int) view.viewStart);
    const int i1 = juce::jlimit (i0 + 1, n, (int) std::ceil (view.viewStart + nav::visibleSamples (view, waveWidth())));
    const int stride = juce::jmax (1, (i1 - i0) / 2000000);
    double pk = 0.0;
    for (int c = 0; c < buf.getNumChannels(); ++c)
        for (int i = i0; i < i1; i += stride)
            pk = juce::jmax (pk, (double) std::abs (buf.getSample (c, i)));
    if (pk < 1.0e-9) { nav::resetV (view); viewChanged(); return; }
    nav::setVisibleAmpRange (view, -pk, pk);
    viewChanged();
}

void WaveView::centerAmplitude() { nav::resetV (view); viewChanged(); }

void WaveView::setCustomAmp (double mn, double mx)
{
    if (mx < mn) std::swap (mn, mx);
    if (mx - mn < 1.0e-6) return;
    view.customAmp = true;
    view.vMin = mn;
    view.vMax = mx;
    view.vZoom = 1.0;
    view.vCenter = 0.0;
    viewChanged();
}

void WaveView::scrollToSample (int index)
{
    pushNav();
    proc.document().setCursor (index);
    nav::centerOn (view, proc.document().getCursor(), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::centerOnCursor()
{
    nav::centerOn (view, proc.document().getCursor(), numSamples(), waveWidth());
    viewChanged();
}

bool WaveView::goTo (const juce::String& position)
{
    auto& doc = proc.document();
    int idx = 0;
    if (! doc.isLoaded() || ! nav::parsePosition (position, sampleRate(), numSamples(), doc.getCursor(), idx))
        return false;
    pushNav();
    doc.setCursor (idx);
    nav::ensureVisible (view, idx, numSamples(), waveWidth(), 0.5);
    viewChanged();
    if (onHover) onHover();
    return true;
}

void WaveView::moveCursorTo (int index, bool extendSelection)
{
    auto& doc = proc.document();
    const int n = numSamples();
    if (n <= 0) return;
    index = juce::jlimit (0, n - 1, index);
    if (extendSelection)
    {
        const int cur = doc.getCursor();
        int anchor = cur;
        if (doc.hasSelection())
        {
            const int s = doc.selectionStart(), e = doc.selectionEnd();
            if (cur == s) anchor = e;
            else if (cur == e) anchor = s;
        }
        doc.selectRange (anchor, index, false);
        doc.pushSelectionHistory();
    }
    doc.setCursor (index);
    nav::ensureVisible (view, index, n, waveWidth(), 0.1);
    viewChanged();
    if (onHover) onHover();
}

void WaveView::followPlayback()
{
    const int n = numSamples();
    if (n != lastLength)
    {
        if (lastLength <= 0 && n > 0 && waveR.getWidth() > 0) nav::fitAll (view, n, waveWidth());
        lastLength = n;
        viewChanged();
    }
    const auto ph = proc.playheadView();
    if (followMode != FollowMode::Off && ph.running && ph.index >= 0.0
        && nav::follow (view, ph.index, followMode, n, waveWidth()))
        viewChanged();
}

void WaveView::addMarkerAtCursor()
{
    const int c = proc.document().getCursor();
    auto it = std::lower_bound (cueMarkers.begin(), cueMarkers.end(), c);
    if (it != cueMarkers.end() && *it == c) cueMarkers.erase (it);
    else cueMarkers.insert (it, c);
    repaint();
    if (onViewChanged) onViewChanged();
}

void WaveView::removeMarkerNearCursor()
{
    if (cueMarkers.empty()) return;
    const int c = proc.document().getCursor();
    auto best = std::min_element (cueMarkers.begin(), cueMarkers.end(),
                                  [c] (int a, int b) { return std::abs (a - c) < std::abs (b - c); });
    cueMarkers.erase (best);
    repaint();
    if (onViewChanged) onViewChanged();
}

bool WaveView::gotoMarker (int direction)
{
    const int c = proc.document().getCursor();
    if (direction > 0)
    {
        auto it = std::upper_bound (cueMarkers.begin(), cueMarkers.end(), c);
        if (it == cueMarkers.end()) return false;
        moveCursorTo (*it, false);
    }
    else
    {
        auto it = std::lower_bound (cueMarkers.begin(), cueMarkers.end(), c);
        if (it == cueMarkers.begin()) return false;
        moveCursorTo (*std::prev (it), false);
    }
    return true;
}

void WaveView::storeZoomMemory (int slot)
{
    if (slot >= 0 && slot < (int) zoomMemory.size()) zoomMemory[(size_t) slot] = view;
    if (onViewChanged) onViewChanged();
}

bool WaveView::recallZoomMemory (int slot)
{
    if (slot < 0 || slot >= (int) zoomMemory.size() || ! zoomMemory[(size_t) slot].has_value()) return false;
    pushNav();
    view = *zoomMemory[(size_t) slot];
    viewChanged();
    return true;
}

void WaveView::setTool (Tool t)
{
    if (t == tool) return;
    if ((t == Tool::Hand || t == Tool::Zoom) && tool != Tool::Hand && tool != Tool::Zoom)
        toolBeforeToggle = tool;
    tool = t;
    if (onToolChanged) onToolChanged();
}

int WaveView::snapIndex (int i) const
{
    auto& doc = proc.document();
    i = juce::jlimit (0, juce::jmax (0, doc.getNumSamples() - 1), i);
    if (snap == SnapMode::Zero) return nearestZeroCrossing (doc, i, activeCh);
    if (snap == SnapMode::Grid)
    {
        const int g = juce::jmax (1, (int) std::lround (view.spp * 8.0));
        return juce::jlimit (0, doc.getNumSamples() - 1, ((i + g / 2) / g) * g);
    }
    if (snap == SnapMode::Beat)
    {
        const auto& tl = proc.timelineMap();
        const auto& tm = proc.tempoMap();
        const double q = tm.quartersAt (tl.secondsAt ((double) i));
        const auto bb = tm.barBeatAt (q);
        const double barStart = tm.quartersOfBar (bb.bar);
        const double beatQ = 4.0 / (double) tm.sigAt (q).den;
        const double snapped = barStart + std::round ((q - barStart) / beatQ) * beatQ;
        return juce::jlimit (0, doc.getNumSamples() - 1, (int) std::lround (tl.docIndexAt (tm.secondsAt (snapped))));
    }
    return i;
}

int WaveView::zeroCrossingFrom (int index, int direction) const
{
    auto& doc = proc.document();
    const int n = doc.getNumSamples();
    const int ch = juce::jlimit (0, juce::jmax (0, doc.getNumChannels() - 1), activeCh);
    for (int i = index + (direction > 0 ? 1 : 0); i >= 1 && i < n; i += direction > 0 ? 1 : -1)
    {
        if (direction < 0 && i >= index) continue;
        if ((doc.getSample (ch, i - 1) >= 0.0f) != (doc.getSample (ch, i) >= 0.0f)) return i;
    }
    return index;
}

void WaveView::applyEditAt (int i, float v)
{
    auto& doc = proc.document();
    const int c0 = proc.stereoLinked() ? 0 : activeCh;
    const int c1 = proc.stereoLinked() ? doc.getNumChannels() : activeCh + 1;
    if (tool == Tool::Erase) v = 0.0f;
    if (tool == Tool::Brush) v = brushValue;
    doc.beginEdit ("Point edit");
    for (int c = c0; c < c1; ++c)
    {
        const float before = doc.samples().getSample (c, i);
        doc.setSampleNoHistory (c, i, v);
        doc.recordDelta (c, i, before, doc.samples().getSample (c, i));
    }
    doc.endEdit();
}

double WaveView::overviewSampleAt (int x) const
{
    return (double) (x - overviewR.getX()) / (double) juce::jmax (1, overviewR.getWidth()) * (double) juce::jmax (1, numSamples());
}

juce::Range<float> WaveView::overviewViewBox() const
{
    const double n = (double) juce::jmax (1, numSamples());
    const double ow = (double) overviewR.getWidth();
    float x0 = (float) (overviewR.getX() + view.viewStart / n * ow);
    float x1 = (float) (overviewR.getX() + juce::jmin (n, view.viewStart + nav::visibleSamples (view, waveWidth())) / n * ow);
    if (x1 - x0 < 3.0f) { const float m = 0.5f * (x0 + x1); x0 = m - 1.5f; x1 = m + 1.5f; }
    return { x0, x1 };
}

void WaveView::timeTicks (std::vector<double>& major, std::vector<double>& minor, std::vector<juce::String>& labels) const
{
    const double fs = sampleRate();
    const double vis = nav::visibleSamples (view, waveWidth());
    const double rough = 90.0 * view.spp;
    const auto& tl = proc.timelineMap();
    if (ruler == RulerMode::Bars)
    {
        std::vector<double> majS, minS;
        proc.tempoMap().ticks (tl.secondsAt (view.viewStart), tl.secondsAt (view.viewStart + vis),
                               70.0 * view.spp / juce::jmax (1.0, tl.docRate), majS, minS, labels);
        for (double s : majS) major.push_back (tl.docIndexAt (s));
        for (double s : minS) minor.push_back (tl.docIndexAt (s));
        return;
    }
    if (ruler == RulerMode::Timeline)
    {
        const double rate = juce::jmax (1.0, tl.docRate);
        const double step = nav::niceTimeStep (rough / rate);
        const int tdec = nav::timeDecimals (step);
        const double t0 = tl.secondsAt (view.viewStart), t1 = tl.secondsAt (view.viewStart + vis);
        const auto k0 = (juce::int64) std::floor (t0 / step), k1 = (juce::int64) std::ceil (t1 / step);
        for (auto k = k0; k <= k1 && k - k0 < 400; ++k)
        {
            major.push_back (tl.docIndexAt ((double) k * step));
            labels.push_back (nav::formatTime ((double) k * step, tdec));
            for (int j = 1; j < 5; ++j) minor.push_back (tl.docIndexAt (((double) k + j / 5.0) * step));
        }
        return;
    }
    double stepS = 1.0;
    int div = 5, dec = 0;
    bool timeMode = ruler == RulerMode::Time;
    if (timeMode)
    {
        const double step = nav::niceTimeStep (rough / fs);
        stepS = step * fs;
        dec = nav::timeDecimals (step);
        const double m = step / std::pow (10.0, std::floor (std::log10 (step)));
        div = std::abs (m - 2.0) < 0.01 ? 4 : (std::abs (m - 1.5) < 0.01 || std::abs (m - 3.0) < 0.01) ? 3 : 5;
    }
    else
    {
        stepS = juce::jmax (1.0, nav::niceStep (rough));
        const double m = stepS / std::pow (10.0, std::floor (std::log10 (stepS)));
        div = std::abs (m - 2.0) < 0.01 ? 4 : 5;
        if (stepS < 5.0) div = (int) stepS;
    }
    const auto k0 = (juce::int64) std::floor (view.viewStart / stepS);
    const auto k1 = (juce::int64) std::ceil ((view.viewStart + vis) / stepS);
    for (auto k = k0; k <= k1 && k - k0 < 400; ++k)
    {
        const double s = (double) k * stepS;
        major.push_back (s);
        labels.push_back (timeMode ? nav::formatTime ((double) k * (stepS / fs), dec) : juce::String (std::llround (s)));
        for (int j = 1; j < div; ++j) minor.push_back (s + stepS * j / div);
    }
}

std::vector<double> WaveView::ampTicks (int lane, std::vector<juce::String>& labels) const
{
    std::vector<double> out;
    const auto lr = laneRect (lane);
    const double lo = nav::yToAmp (view, lr.getBottom(), lr.getY(), lr.getHeight());
    const double hi = nav::yToAmp (view, lr.getY(), lr.getY(), lr.getHeight());
    if (ampScale == AmpScale::Decibel)
    {
        std::vector<float> ys;
        auto tryAdd = [&] (double a, const juce::String& lab)
        {
            if (a < lo || a > hi) return;
            const float y = ampToY ((float) a, 0, lane);
            for (float o : ys) if (std::abs (o - y) < 14.0f) return;
            ys.push_back (y);
            out.push_back (a);
            labels.push_back (lab);
        };
        tryAdd (0.0, "-inf");
        for (double db : { 0.0, -6.0, -12.0, -3.0, -18.0, -24.0, -1.0, -2.0, -9.0, -15.0, -30.0, -36.0, -48.0,
                           -4.0, -5.0, -8.0, -10.0, -21.0, -42.0, -54.0, -60.0, -72.0, -84.0, -96.0, -108.0, -120.0 })
        {
            const double a = std::pow (10.0, db / 20.0);
            const juce::String lab = db == 0.0 ? "0" : juce::String ((int) db);
            tryAdd (a, lab);
            tryAdd (-a, lab);
        }
        return out;
    }
    const double step = nav::niceStep ((hi - lo) / juce::jmax (1.0, lr.getHeight() / 26.0));
    const int dec = juce::jmax (0, (int) std::ceil (-std::log10 (step) - 1.0e-9));
    for (double k = std::ceil (lo / step); k * step <= hi && out.size() < 200; k += 1.0)
    {
        double a = k * step;
        if (std::abs (a) < step * 1.0e-6) a = 0.0;
        out.push_back (a);
        if (ampScale == AmpScale::Percent) labels.push_back (juce::String (a * 100.0, juce::jmax (0, dec - 2)) + "%");
        else if (ampScale == AmpScale::Pcm16) labels.push_back (juce::String (juce::roundToInt (a * 32768.0)));
        else labels.push_back (juce::String (a, dec));
    }
    return out;
}

void WaveView::paintRuler (juce::Graphics& g, int n, double fs)
{
    auto& doc = proc.document();
    juce::ignoreUnused (fs);
    g.setColour (theme::panel());
    g.fillRect (getLocalBounds().removeFromTop (kRulerH));
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (rulerR);

    if (doc.hasSelection())
    {
        const float x0 = sampleToX (doc.selectionStart()), x1 = sampleToX (doc.selectionEnd() + 1.0);
        g.setColour (theme::sel().withMultipliedAlpha (1.6f));
        g.fillRect (juce::Rectangle<float> (x0, (float) rulerR.getBottom() - 5.0f, juce::jmax (1.0f, x1 - x0), 5.0f));
    }

    std::vector<double> major, minor;
    std::vector<juce::String> labels;
    timeTicks (major, minor, labels);
    g.setColour (theme::dim());
    for (double s : minor)
    {
        if (s > n) break;
        g.drawVerticalLine ((int) sampleToX (s), (float) rulerR.getBottom() - 4.0f, (float) rulerR.getBottom());
    }
    g.setFont (10.0f);
    for (size_t k = 0; k < major.size(); ++k)
    {
        if (major[k] > n) break;
        const float x = sampleToX (major[k]);
        g.setColour (theme::dim());
        g.drawVerticalLine ((int) x, (float) rulerR.getY() + 4.0f, (float) rulerR.getBottom());
        if (x < (float) rulerR.getX()) continue;
        g.setColour (theme::text());
        g.drawText (labels[k], (int) x + 3, rulerR.getY(), 90, rulerR.getHeight() - 6, juce::Justification::centredLeft);
    }

    {
        const float top = (float) rulerR.getY();
        if (proc.isLoopOn())
        {
            const auto lr = proc.getLoopRange();
            const float x0 = sampleToX (lr.getStart()), x1 = sampleToX (lr.getEnd());
            g.setColour (theme::play().withAlpha (0.75f));
            g.fillRect (juce::Rectangle<float> (x0, top, juce::jmax (1.0f, x1 - x0), 4.0f));
        }
        double h0 = 0.0, h1 = 0.0;
        if (proc.hostLoopRange (h0, h1))
        {
            const float x0 = sampleToX (h0), x1 = sampleToX (h1);
            g.setColour (theme::accent().withAlpha (0.6f));
            g.fillRect (juce::Rectangle<float> (x0, top + 4.0f, juce::jmax (1.0f, x1 - x0), 3.0f));
        }
        const auto ph = proc.playheadView();
        if (ph.index >= 0.0 && ph.index <= n)
        {
            const float px = sampleToX (ph.index);
            juce::Path tri;
            tri.addTriangle (px - 5.0f, (float) rulerR.getBottom() - 9.0f, px + 5.0f, (float) rulerR.getBottom() - 9.0f,
                             px, (float) rulerR.getBottom() - 1.0f);
            g.setColour (ph.running ? theme::play() : theme::play().withAlpha (0.5f));
            g.fillPath (tri);
        }
    }

    int num = 1;
    for (int m : cueMarkers)
    {
        const float x = sampleToX (m);
        juce::Path tri;
        tri.addTriangle (x - 5.0f, (float) rulerR.getY(), x + 5.0f, (float) rulerR.getY(), x, (float) rulerR.getY() + 8.0f);
        g.setColour (theme::accent());
        g.fillPath (tri);
        g.setFont (9.0f);
        g.drawText (juce::String (num++), (int) x + 5, rulerR.getY(), 20, 10, juce::Justification::centredLeft);
    }

    const float cx = sampleToX (doc.getCursor());
    juce::Path cur;
    cur.addTriangle (cx - 5.0f, (float) rulerR.getBottom() - 8.0f, cx + 5.0f, (float) rulerR.getBottom() - 8.0f, cx, (float) rulerR.getBottom());
    g.setColour (theme::point());
    g.fillPath (cur);
}

void WaveView::paintAmpRuler (juce::Graphics& g)
{
    g.setColour (theme::panel());
    g.fillRect (ampR);
    g.setFont (10.0f);
    auto& doc = proc.document();
    for (int lane = 0; lane < laneCount(); ++lane)
    {
        const auto lr = laneRect (lane);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (ampR.getX(), lr.getY(), ampR.getWidth(), lr.getHeight());
        std::vector<juce::String> labels;
        const auto ticks = ampTicks (lane, labels);
        for (size_t k = 0; k < ticks.size(); ++k)
        {
            const int y = (int) ampToY ((float) ticks[k], 0, lane);
            g.setColour (theme::dim());
            g.drawHorizontalLine (y, (float) ampR.getRight() - 5.0f, (float) ampR.getRight());
            g.setColour (theme::text());
            g.drawText (labels[k], ampR.getX() + 2, y - 6, ampR.getWidth() - 8, 12, juce::Justification::centredRight);
        }
        if (laneCount() > 1)
        {
            g.setColour (theme::accent());
            g.drawText (lane == 0 ? "L" : lane == 1 ? "R" : juce::String (lane + 1), ampR.getX() + 2, lr.getY() + 2, 14, 12,
                        juce::Justification::centredLeft);
            g.setColour (theme::gridHi());
            g.drawHorizontalLine (lr.getBottom(), (float) ampR.getX(), (float) ampR.getRight());
        }
    }
    juce::ignoreUnused (doc);
    const juce::String unit = ampScale == AmpScale::Decibel ? "dB" : ampScale == AmpScale::Percent ? "%"
                            : ampScale == AmpScale::Pcm16 ? "int16" : "lin";
    g.setColour (theme::dim());
    g.setFont (9.0f);
    g.drawText (unit + (view.vZoom != 1.0 ? juce::String::formatted (" x%.3g", view.vZoom) : juce::String()),
                0, 0, kAmpW, kRulerH, juce::Justification::centred);
}

void WaveView::paintOverview (juce::Graphics& g, const juce::AudioBuffer<float>& shown)
{
    auto& doc = proc.document();
    g.setColour (theme::panel());
    g.fillRect (overviewR);
    const int n = shown.getNumSamples();
    const int ow = overviewR.getWidth();
    if (n <= 0 || ow <= 0) return;
    const float mid = (float) overviewR.getCentreY();
    const float half = 0.5f * (float) overviewR.getHeight() - 1.0f;
    const int chs = juce::jmin (2, shown.getNumChannels());

    if (doc.hasSelection())
    {
        const float x0 = (float) overviewR.getX() + (float) doc.selectionStart() / (float) n * (float) ow;
        const float x1 = (float) overviewR.getX() + (float) (doc.selectionEnd() + 1) / (float) n * (float) ow;
        g.setColour (theme::sel());
        g.fillRect (juce::Rectangle<float> (x0, (float) overviewR.getY(), juce::jmax (1.0f, x1 - x0), (float) overviewR.getHeight()));
    }

    g.setColour (theme::wave().withAlpha (0.75f));
    for (int x = 0; x < ow; ++x)
    {
        const int i0 = (int) ((juce::int64) x * n / ow);
        const int i1 = juce::jmax (i0 + 1, (int) ((juce::int64) (x + 1) * n / ow));
        const int stride = juce::jmax (1, (i1 - i0) / 96);
        float mn = 0.0f, mx = 0.0f;
        for (int c = 0; c < chs; ++c)
            for (int i = i0; i < juce::jmin (n, i1); i += stride)
            {
                const float v = shown.getSample (c, i);
                mn = juce::jmin (mn, v);
                mx = juce::jmax (mx, v);
            }
        g.drawVerticalLine (overviewR.getX() + x, mid - juce::jmin (1.0f, mx) * half, mid - juce::jmax (-1.0f, mn) * half + 1.0f);
    }

    auto xOf = [&] (double s) { return (float) overviewR.getX() + (float) (s / n * ow); };
    g.setColour (theme::accent());
    for (int m : cueMarkers) g.drawVerticalLine ((int) xOf (m), (float) overviewR.getY(), (float) overviewR.getBottom());
    g.setColour (theme::point());
    g.drawVerticalLine ((int) xOf (doc.getCursor()), (float) overviewR.getY(), (float) overviewR.getBottom());
    if (proc.isLoopOn())
    {
        const auto lr = proc.getLoopRange();
        g.setColour (theme::play().withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (xOf (lr.getStart()), (float) overviewR.getY(),
                                            juce::jmax (1.0f, xOf (lr.getEnd()) - xOf (lr.getStart())), 3.0f));
    }
    const auto ph = proc.playheadView();
    if (ph.index >= 0.0 && ph.index <= n)
    {
        g.setColour (ph.running ? theme::play() : theme::play().withAlpha (0.5f));
        g.drawVerticalLine ((int) xOf (ph.index), (float) overviewR.getY(), (float) overviewR.getBottom());
    }

    const auto box = overviewViewBox();
    juce::Rectangle<float> br (box.getStart(), (float) overviewR.getY(), box.getLength(), (float) overviewR.getHeight());
    g.setColour (theme::text().withAlpha (0.12f));
    g.fillRect (br);
    g.setColour (theme::text().withAlpha (0.8f));
    g.drawRect (br, 1.0f);
}

juce::String WaveView::viewSummary() const
{
    auto& doc = proc.document();
    const double fs = sampleRate();
    const double vis = juce::jmin ((double) numSamples(), nav::visibleSamples (view, waveWidth()));
    const int cur = doc.getCursor();
    juce::String s;
    s << "Cursor " << nav::formatTime (cur / fs, 6) << "  n=" << cur
      << "   View " << nav::formatTime (view.viewStart / fs, 3) << " - " << nav::formatTime ((view.viewStart + vis) / fs, 3)
      << " (" << juce::String (vis / fs, vis / fs < 1.0 ? 4 : 2) << " s)"
      << "   " << (view.spp >= 1.0 ? "1 px = " + juce::String (view.spp, view.spp < 10.0 ? 2 : 0) + " smp"
                                   : "1 smp = " + juce::String (1.0 / view.spp, 1) + " px")
      << "   V x" << juce::String (view.vZoom, view.vZoom < 10.0 ? 2 : 0);
    if (doc.hasSelection())
    {
        const int len = doc.selectionEnd() - doc.selectionStart() + 1;
        s << "   Sel " << nav::formatTime (doc.selectionStart() / fs, 3) << " +" << juce::String (len / fs, 4) << " s (" << len << " smp)";
    }
    s << "   Follow " << (followMode == FollowMode::Off ? "off" : followMode == FollowMode::Page ? "page" : "cont.");
    if (! cueMarkers.empty()) s << "   Markers " << (int) cueMarkers.size();
    return s;
}

void WaveView::paintInfo (juce::Graphics& g)
{
    g.setColour (theme::panel());
    g.fillRect (infoR);
    g.setColour (theme::dim());
    g.setFont (11.0f);
    g.drawText (viewSummary(), infoR.reduced (6, 0), juce::Justification::centredLeft, true);
}

void WaveView::paintTransportMarks (juce::Graphics& g, int n)
{
    const float top = (float) waveR.getY(), bottom = (float) waveR.getBottom();
    if (proc.isLoopOn())
    {
        const auto lr = proc.getLoopRange();
        const float x0 = sampleToX (lr.getStart()), x1 = sampleToX (lr.getEnd());
        g.setColour (theme::play().withAlpha (0.05f));
        g.fillRect (juce::Rectangle<float> (x0, top, juce::jmax (1.0f, x1 - x0), bottom - top));
        g.setColour (theme::play().withAlpha (0.6f));
        g.drawVerticalLine ((int) x0, top, bottom);
        g.drawVerticalLine ((int) x1, top, bottom);
    }
    double h0 = 0.0, h1 = 0.0;
    if (proc.hostLoopRange (h0, h1))
    {
        const float dashes[] = { 2.0f, 4.0f };
        g.setColour (theme::accent().withAlpha (0.5f));
        for (double s : { h0, h1 })
        {
            const float x = sampleToX (s);
            g.drawDashedLine ({ x, top, x, bottom }, dashes, 2, 1.0f);
        }
    }
    const auto ph = proc.playheadView();
    if (ph.index < 0.0 || ph.index > n) return;
    const float x = sampleToX (ph.index);
    if (ph.running)
    {
        g.setColour (theme::play());
        g.fillRect (juce::Rectangle<float> (x - 0.75f, top, 1.5f, bottom - top));
    }
    else
    {
        const float dashes[] = { 5.0f, 3.0f };
        g.setColour (theme::play().withAlpha (0.55f));
        g.drawDashedLine ({ x, top, x, bottom }, dashes, 2, 1.0f);
    }
}

void WaveView::paint (juce::Graphics& g)
{
    for (auto* b : { &hBar, &vBar })
    {
        b->setColour (juce::ScrollBar::thumbColourId, theme::dim().withAlpha (0.7f));
        b->setColour (juce::ScrollBar::trackColourId, theme::panel());
    }
    g.fillAll (theme::bg());
    auto& doc = proc.document();
    if (! doc.isLoaded())
    {
        g.setColour (theme::panel());
        g.fillRect (getLocalBounds().removeFromTop (kRulerH));
        g.setColour (theme::dim());
        g.setFont (16.0f);
        g.drawFittedText (proc.isBoundToAra()
                              ? "Waiting for ARA audio source..."
                              : "Load an audio file, or open this plugin on an ARA clip in the DAW.",
                          waveR, juce::Justification::centred, 3);
        return;
    }

    const juce::ScopedReadLock sl (doc.getLock());
    const auto& shown = doc.hasPreview() ? doc.playback() : doc.samples();
    const int n = shown.getNumSamples();
    const int chs = doc.getNumChannels();
    const int wx0 = waveR.getX(), wx1 = waveR.getRight();

    paintRuler (g, n, sampleRate());
    paintAmpRuler (g);

    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (waveR);

        std::vector<double> majorT, minorT;
        std::vector<juce::String> tickLabels;
        timeTicks (majorT, minorT, tickLabels);

        const int lanes = laneCount();
        for (int lane = 0; lane < lanes; ++lane)
        {
            const auto lr = laneRect (lane);
            if (gridH)
            {
                std::vector<juce::String> labels;
                g.setColour (theme::grid());
                for (double a : ampTicks (lane, labels))
                    g.drawHorizontalLine ((int) ampToY ((float) a, 0, lane), (float) wx0, (float) wx1);
            }
            if (gridV)
            {
                g.setColour (theme::grid());
                for (double s : majorT)
                    if (s <= n) g.drawVerticalLine ((int) sampleToX (s), (float) lr.getY(), (float) lr.getBottom());
            }
            g.setColour (theme::gridHi());
            g.drawHorizontalLine ((int) ampToY (0.0f, 0, lane), (float) wx0, (float) wx1);
            for (float a : { -1.0f, 1.0f })
            {
                g.setColour (theme::clip().withAlpha (0.35f));
                g.drawHorizontalLine ((int) ampToY (a, 0, lane), (float) wx0, (float) wx1);
            }
            if (lanes > 1)
            {
                g.setColour (theme::gridHi());
                g.drawHorizontalLine (lr.getBottom(), (float) wx0, (float) wx1);
            }

            auto drawBuf = [&] (int c, juce::Colour col, const juce::AudioBuffer<float>& buf)
            {
                if (c >= buf.getNumChannels() || buf.getNumSamples() <= 0) return;
                const int bn = buf.getNumSamples();
                const int cc = juce::jmin (c, buf.getNumChannels() - 1);
                auto valueAt = [&] (int i)
                {
                    if (chView == ChannelView::Mid && buf.getNumChannels() > 1)
                        return 0.5f * (buf.getSample (0, i) + buf.getSample (1, i));
                    if (chView == ChannelView::Side && buf.getNumChannels() > 1)
                        return 0.5f * (buf.getSample (0, i) - buf.getSample (1, i));
                    return buf.getSample (cc, i);
                };
                g.setColour (col);
                if (view.spp > 1.25)
                {
                    juce::Path pth;
                    bool started = false;
                    for (int x = wx0; x < wx1; ++x)
                    {
                        const int i0 = juce::jmax (0, xToSample (x));
                        if (i0 >= bn) break;
                        const int i1 = juce::jlimit (i0 + 1, bn, xToSample (x + 1));
                        float mn = 1.0e9f, mx = -1.0e9f;
                        for (int i = i0; i < i1; ++i)
                        {
                            const float v = valueAt (i);
                            mn = juce::jmin (mn, v);
                            mx = juce::jmax (mx, v);
                        }
                        const float y1 = ampToY (mx, c, lane), y2 = ampToY (mn, c, lane);
                        if (! started) { pth.startNewSubPath ((float) x, y1); started = true; }
                        else pth.lineTo ((float) x, y1);
                        pth.lineTo ((float) x, y2);
                    }
                    g.strokePath (pth, juce::PathStrokeType (1.0f));
                }
                else
                {
                    const int i0 = juce::jmax (0, xToSample (wx0) - 1);
                    const int i1 = juce::jmin (bn - 1, xToSample (wx1) + 1);
                    juce::Path line;
                    bool started = false;
                    for (int i = i0; i <= i1; ++i)
                    {
                        const float v = valueAt (i);
                        const float x = sampleToX ((double) i);
                        const float y = ampToY (v, c, lane);
                        if (! started) { line.startNewSubPath (x, y); started = true; }
                        else line.lineTo (x, y);
                        if (markers)
                        {
                            g.setColour (doc.isSelected (i) ? theme::point() : col);
                            g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
                        }
                        if (view.spp <= 0.35)
                        {
                            g.setColour (theme::dim());
                            g.setFont (10.0f);
                            g.drawText (juce::String (i), (int) x - 18, (int) y + 6, 36, 12, juce::Justification::centred);
                            g.drawText (juce::String (v, 4), (int) x - 24, (int) y - 18, 48, 12, juce::Justification::centred);
                        }
                        g.setColour (col);
                    }
                    g.strokePath (line, juce::PathStrokeType (1.2f));
                }
            };

            if (doc.original().getNumSamples() > 0)
                drawBuf (lane < chs ? lane : 0, theme::orig(), doc.original());
            if (chView == ChannelView::Split)
                drawBuf (lane, lane == 0 ? theme::wave() : theme::accent(), shown);
            else if (chView == ChannelView::Overlay)
                for (int c = 0; c < chs; ++c)
                    drawBuf (c, c == 0 ? theme::wave() : theme::accent(), shown);
            else
                drawBuf (0, theme::wave(), shown);
        }

        g.setColour (theme::sel());
        const int selN = juce::jmin (n, doc.getNumSamples());
        const int s0 = juce::jlimit (0, selN, xToSample (wx0) - 1);
        const int s1 = juce::jlimit (0, selN, xToSample (wx1) + 2);
        int run = -1;
        for (int i = s0; i <= s1; ++i)
        {
            const bool on = i < s1 && doc.isSelected (i);
            if (on && run < 0) run = i;
            if (! on && run >= 0)
            {
                g.fillRect (sampleToX ((double) run), (float) waveR.getY(),
                            juce::jmax (1.0f, sampleToX ((double) i) - sampleToX ((double) run)), (float) waveR.getHeight());
                run = -1;
            }
        }

        const float dashes[] = { 4.0f, 3.0f };
        for (int m : cueMarkers)
        {
            const float x = sampleToX (m);
            if (x < wx0 - 1 || x > wx1 + 1) continue;
            g.setColour (theme::accent().withAlpha (0.8f));
            g.drawDashedLine ({ x, (float) waveR.getY(), x, (float) waveR.getBottom() }, dashes, 2, 1.0f);
        }

        if (hoverX >= wx0 && hoverX < wx1 && dragMode == DragMode::None)
        {
            g.setColour (theme::dim().withAlpha (0.35f));
            g.drawVerticalLine (hoverX, (float) waveR.getY(), (float) waveR.getBottom());
        }

        g.setColour (theme::point());
        g.drawVerticalLine ((int) sampleToX ((double) doc.getCursor()), (float) waveR.getY(), (float) waveR.getBottom());

        paintTransportMarks (g, n);

        if (dragMode == DragMode::ZoomBox)
        {
            const auto zr = juce::Rectangle<int> (panOrigin, zoomBoxEnd).toFloat();
            g.setColour (theme::accent().withAlpha (0.12f));
            g.fillRect (zr);
            g.setColour (theme::accent());
            g.drawRect (zr, 1.0f);
        }

        const bool pointerActive = (hoverX >= wx0 && hoverX < wx1) || dragMode == DragMode::Edit || dragMode == DragMode::RulerSelect;
        if (pointerActive && hover >= 0 && hover < doc.getNumSamples())
        {
            g.setColour (theme::text());
            g.setFont (12.0f);
            const double fs = sampleRate();
            juce::String t = "n=" + juce::String (hover) + "  t=" + nav::formatTime (hover / fs, 6);
            if (ruler == RulerMode::Bars || ruler == RulerMode::Timeline)
            {
                const double ts = proc.timelineMap().secondsAt ((double) hover);
                t << "  @" << nav::formatTime (ts, 3) << "  bar " << proc.tempoMap().formatBarBeat (ts);
            }
            t = t
                + "  L=" + juce::String (doc.getSample (0, hover), 6)
                + (chs > 1 ? "  R=" + juce::String (doc.getSample (1, hover), 6) : juce::String());
            if (hoverX >= wx0 && hoverX < wx1)
                t << "  y=" << juce::String (yToAmp (getMouseXYRelative().y), 5);
            g.drawText (t, wx0 + 8, waveR.getY() + 4, waveR.getWidth() - 16, 16, juce::Justification::centredLeft);
        }
    }

    paintOverview (g, shown);
    paintInfo (g);
}

void WaveView::mouseMove (const juce::MouseEvent& e)
{
    auto& doc = proc.document();
    const auto pos = e.getPosition();
    hoverX = waveR.contains (pos) ? e.x : -1;
    if (doc.isLoaded() && (waveR.contains (pos) || rulerR.contains (pos)))
    {
        hover = juce::jlimit (0, doc.getNumSamples() - 1, xToSample (e.x));
        hoverVal = doc.getSample (0, hover);
    }

    auto cursor = juce::MouseCursor::NormalCursor;
    if (overviewR.contains (pos))
    {
        const auto box = overviewViewBox();
        if (std::abs ((float) e.x - box.getStart()) <= 4.0f || std::abs ((float) e.x - box.getEnd()) <= 4.0f)
            cursor = juce::MouseCursor::LeftRightResizeCursor;
        else cursor = box.contains ((float) e.x) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::PointingHandCursor;
    }
    else if (ampR.contains (pos)) cursor = juce::MouseCursor::UpDownResizeCursor;
    else if (rulerR.contains (pos)) cursor = juce::MouseCursor::IBeamCursor;
    else if (waveR.contains (pos))
    {
        if (tool == Tool::Hand || e.mods.isAltDown()) cursor = juce::MouseCursor::DraggingHandCursor;
        else if (tool == Tool::Zoom || tool == Tool::Draw || tool == Tool::Brush || tool == Tool::Erase) cursor = juce::MouseCursor::CrosshairCursor;
        else if (tool == Tool::Select || tool == Tool::MultiRange) cursor = juce::MouseCursor::IBeamCursor;
    }
    setMouseCursor (cursor);

    if (onHover) onHover();
    repaint();
}

void WaveView::mouseExit (const juce::MouseEvent&)
{
    hoverX = -1;
    repaint();
}

void WaveView::mouseDown (const juce::MouseEvent& e)
{
    auto& doc = proc.document();
    if (! doc.isLoaded()) return;
    grabKeyboardFocus();
    const auto pos = e.getPosition();
    dragMode = DragMode::None;
    panOrigin = pos;

    if (overviewR.contains (pos))
    {
        const auto box = overviewViewBox();
        if (std::abs ((float) e.x - box.getStart()) <= 4.0f) dragMode = DragMode::OverviewLeft;
        else if (std::abs ((float) e.x - box.getEnd()) <= 4.0f) dragMode = DragMode::OverviewRight;
        else
        {
            if (! box.contains ((float) e.x))
            {
                pushNav();
                nav::centerOn (view, overviewSampleAt (e.x), numSamples(), waveWidth());
                viewChanged();
            }
            dragMode = DragMode::OverviewMove;
            overviewGrab = overviewSampleAt (e.x) - view.viewStart;
        }
        return;
    }
    if (ampR.contains (pos) && pos.y >= waveR.getY())
    {
        dragMode = DragMode::AmpZoom;
        panVStart = view.vZoom;
        return;
    }
    if (rulerR.contains (pos))
    {
        const int i = snapIndex (xToSample (e.x));
        if (e.mods.isShiftDown()) { moveCursorTo (i, true); dragAnchor = doc.hasSelection() ? (i == doc.selectionEnd() ? doc.selectionStart() : doc.selectionEnd()) : i; }
        else { doc.setCursor (i); dragAnchor = i; }
        dragMode = DragMode::RulerSelect;
        if (onHover) onHover();
        repaint();
        return;
    }
    if (! waveR.contains (pos)) return;

    if (tool == Tool::Zoom)
    {
        dragMode = DragMode::ZoomBox;
        zoomBoxEnd = pos;
        return;
    }
    if (tool == Tool::Hand || e.mods.isMiddleButtonDown() || e.mods.isAltDown())
    {
        dragMode = DragMode::Pan;
        panStart = view.viewStart;
        panVStart = view.vCenter;
        return;
    }

    dragMode = DragMode::Edit;
    const int i = snapIndex (xToSample (e.x));
    doc.setCursor (i);
    dragAnchor = i;
    lastDrawIndex = i;
    lastDrawValue = yToAmp (e.y);
    if (chView == ChannelView::Split)
        activeCh = juce::jlimit (0, juce::jmax (0, doc.getNumChannels() - 1), laneAt (e.y));

    if (tool == Tool::Select || tool == Tool::MultiRange || tool == Tool::NonContig)
    {
        const bool add = tool != Tool::Select || e.mods.isCommandDown() || e.mods.isShiftDown() || tool == Tool::MultiRange || tool == Tool::NonContig;
        if (tool == Tool::NonContig) doc.selectPoint (i, true);
        else doc.selectRange (i, i, add && (e.mods.isCommandDown() || tool == Tool::MultiRange));
        selecting = true;
    }
    else if (tool == Tool::Point)
        doc.selectPoint (i, e.mods.isCommandDown());
    else if (tool == Tool::Draw || tool == Tool::Brush || tool == Tool::Erase)
        applyEditAt (i, lastDrawValue);
    else if (tool == Tool::Drag || tool == Tool::Move)
    {
        if (! doc.isSelected (i)) doc.selectPoint (i, false);
        applyEditAt (i, yToAmp (e.y));
    }
    else if (tool == Tool::MultiPoint)
    {
        multiPts.push_back ({ i, yToAmp (e.y) });
        applyEditAt (i, yToAmp (e.y));
    }
    if (onEdit) onEdit();
    proc.notifyEdited();
    repaint();
}

void WaveView::mouseDrag (const juce::MouseEvent& e)
{
    auto& doc = proc.document();
    if (! doc.isLoaded()) return;
    const int n = numSamples(), w = waveWidth();

    auto edgeScroll = [&]
    {
        if (e.x > waveR.getRight()) nav::scrollH (view, (e.x - waveR.getRight()) * view.spp, n, w);
        else if (e.x < waveR.getX()) nav::scrollH (view, (e.x - waveR.getX()) * view.spp, n, w);
        else return;
        viewChanged();
    };

    switch (dragMode)
    {
        case DragMode::Pan:
        {
            const auto lr = laneRect (0);
            const double ampPerPx = nav::visibleHalf (view) / juce::jmax (1.0, 0.5 * lr.getHeight() * nav::kFill);
            view.viewStart = panStart - (double) (e.x - panOrigin.x) * view.spp;
            view.vCenter = panVStart + (double) (e.y - panOrigin.y) * ampPerPx;
            viewChanged();
            return;
        }
        case DragMode::AmpZoom:
            view.vZoom = panVStart * std::exp (-(double) (e.y - panOrigin.y) * 0.01);
            viewChanged();
            return;
        case DragMode::OverviewMove:
            view.viewStart = overviewSampleAt (e.x) - overviewGrab;
            viewChanged();
            return;
        case DragMode::OverviewLeft:
        case DragMode::OverviewRight:
        {
            const double vis = nav::visibleSamples (view, w);
            double a = view.viewStart, b = view.viewStart + vis;
            if (dragMode == DragMode::OverviewLeft) a = juce::jmin (overviewSampleAt (e.x), b - 1.0);
            else b = juce::jmax (overviewSampleAt (e.x), a + 1.0);
            view.spp = (b - a) / (double) w;
            view.viewStart = a;
            viewChanged();
            return;
        }
        case DragMode::ZoomBox:
            zoomBoxEnd = { juce::jlimit (waveR.getX(), waveR.getRight(), e.x), juce::jlimit (waveR.getY(), waveR.getBottom(), e.y) };
            repaint();
            return;
        case DragMode::RulerSelect:
        {
            edgeScroll();
            const int i = snapIndex (xToSample (e.x));
            if (std::abs (e.x - panOrigin.x) > 2) doc.selectRange (dragAnchor, i, false);
            doc.setCursor (i);
            hover = i;
            if (onHover) onHover();
            repaint();
            return;
        }
        case DragMode::None:
            return;
        case DragMode::Edit:
            break;
    }

    if (selecting) edgeScroll();
    const int i = snapIndex (xToSample (e.x));
    doc.setCursor (i);
    if (selecting && (tool == Tool::Select || tool == Tool::MultiRange))
        doc.selectRange (dragAnchor, i, e.mods.isCommandDown() || e.mods.isShiftDown() || tool == Tool::MultiRange);
    else if (tool == Tool::Draw || tool == Tool::Brush || tool == Tool::Erase)
    {
        const int a = lastDrawIndex, b = i;
        const int i0 = juce::jmin (a, b), i1 = juce::jmax (a, b);
        for (int k = i0; k <= i1; ++k)
        {
            const float t = i1 == i0 ? 1.0f : (float) (k - i0) / (float) (i1 - i0);
            applyEditAt (k, lastDrawValue + (yToAmp (e.y) - lastDrawValue) * t);
        }
        lastDrawIndex = i;
        lastDrawValue = yToAmp (e.y);
        proc.notifyEdited();
    }
    else if (tool == Tool::Drag || tool == Tool::Move)
    {
        if (tool == Tool::Move)
        {
            const int di = i - dragAnchor;
            if (di != 0 && doc.hasSelection())
            {
                auto idx = doc.selectedIndices();
                doc.beginEdit ("Move");
                std::vector<float> tmp;
                for (int c = 0; c < doc.getNumChannels(); ++c)
                {
                    tmp.clear();
                    for (int s : idx) tmp.push_back (doc.samples().getSample (c, s));
                    for (size_t k = 0; k < idx.size(); ++k)
                    {
                        const int d = juce::jlimit (0, doc.getNumSamples() - 1, idx[k] + di);
                        const float before = doc.samples().getSample (c, d);
                        doc.setSampleNoHistory (c, d, tmp[k]);
                        doc.recordDelta (c, d, before, doc.samples().getSample (c, d));
                    }
                }
                doc.endEdit();
                dragAnchor = i;
            }
        }
        else applyEditAt (i, yToAmp (e.y));
        proc.notifyEdited();
    }
    else if (tool == Tool::Point || tool == Tool::NonContig)
        doc.selectPoint (i, true);
    hover = i;
    hoverVal = doc.getSample (0, i);
    if (onHover) onHover();
    if (onEdit) onEdit();
    repaint();
}

void WaveView::mouseUp (const juce::MouseEvent& e)
{
    auto& doc = proc.document();
    if (dragMode == DragMode::ZoomBox)
    {
        const auto zr = juce::Rectangle<int> (panOrigin, zoomBoxEnd);
        pushNav();
        if (zr.getWidth() < 4 && zr.getHeight() < 4)
            nav::zoomH (view, e.mods.isAltDown() ? 2.0 : 0.5, panOrigin.x - waveR.getX(), numSamples(), waveWidth());
        else
        {
            if (zr.getWidth() >= 4)
                nav::zoomToRange (view, xToSampleD (zr.getX()), xToSampleD (zr.getRight()), numSamples(), waveWidth());
            if (zr.getHeight() >= 24)
            {
                const auto lr = laneRect (laneAt (zr.getCentreY()));
                nav::setVisibleAmpRange (view, nav::yToAmp (view, zr.getBottom(), lr.getY(), lr.getHeight()),
                                         nav::yToAmp (view, zr.getY(), lr.getY(), lr.getHeight()));
            }
        }
        dragMode = DragMode::None;
        viewChanged();
        return;
    }
    if (dragMode == DragMode::Edit || dragMode == DragMode::RulerSelect)
        doc.pushSelectionHistory();
    if (dragMode == DragMode::RulerSelect && onEdit) onEdit();
    dragMode = DragMode::None;
    selecting = false;
    repaint();
}

void WaveView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wd)
{
    if (! proc.document().isLoaded()) return;
    const auto pos = e.getPosition();
    const int n = numSamples(), w = waveWidth();
    const double dy = wd.deltaY, dx = wd.deltaX;
    const double vis = nav::visibleSamples (view, w);

    if (ampR.contains (pos) || e.mods.isAltDown())
        nav::zoomV (view, std::exp (dy * 2.0));
    else if (e.mods.isCommandDown())
        nav::scrollV (view, dy * nav::visibleHalf (view));
    else if (e.mods.isShiftDown() || std::abs (dx) > std::abs (dy) || overviewR.contains (pos) || hBar.getBounds().contains (pos))
        nav::scrollH (view, -(std::abs (dx) > std::abs (dy) ? dx : dy) * vis * 0.5, n, w);
    else
        nav::zoomH (view, std::exp (-dy * 2.0), juce::jlimit (0.0, (double) w, (double) (e.x - waveR.getX())), n, w);
    viewChanged();
}

void WaveView::mouseMagnify (const juce::MouseEvent& e, float scaleFactor)
{
    if (! proc.document().isLoaded() || scaleFactor <= 0.0f) return;
    nav::zoomH (view, 1.0 / scaleFactor, juce::jlimit (0.0, (double) waveWidth(), (double) (e.x - waveR.getX())), numSamples(), waveWidth());
    viewChanged();
}

void WaveView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (ampR.contains (e.getPosition())) { centerAmplitude(); return; }
    zoomToFit();
}

bool WaveView::keyPressed (const juce::KeyPress& k)
{
    auto& doc = proc.document();
    if (! doc.isLoaded()) return false;
    const auto m = k.getModifiers();
    const bool cmd = m.isCommandDown(), alt = m.isAltDown(), shift = m.isShiftDown();
    const int kc = k.getKeyCode();
    const juce_wchar ch = kc > 0 && kc < 256 ? juce::CharacterFunctions::toLowerCase ((juce_wchar) kc) : 0;
    const int n = numSamples();
    const int cur = doc.getCursor();

    if (kc == juce::KeyPress::leftKey || kc == juce::KeyPress::rightKey)
    {
        const int dir = kc == juce::KeyPress::rightKey ? 1 : -1;
        if (cmd && alt) { gotoMarker (dir); return true; }
        if (cmd)
        {
            int target = dir < 0 ? 0 : n - 1;
            if (doc.hasSelection())
            {
                if (dir < 0 && cur > doc.selectionStart()) target = doc.selectionStart();
                if (dir > 0 && cur < doc.selectionEnd()) target = doc.selectionEnd();
            }
            moveCursorTo (target, shift);
            return true;
        }
        const int step = alt ? 1 : juce::jmax (1, (int) std::lround (view.spp));
        moveCursorTo (cur + dir * step, shift);
        return true;
    }
    if (kc == juce::KeyPress::upKey || kc == juce::KeyPress::downKey)
    {
        const bool up = kc == juce::KeyPress::upKey;
        if (cmd) { if (up) zoomToSample(); else zoomToFit(); }
        else if (shift) scrollVPages (up ? 0.25 : -0.25);
        else if (up) zoomInV();
        else zoomOutV();
        return true;
    }
    if (kc == juce::KeyPress::pageUpKey) { scrollPages (-1.0); return true; }
    if (kc == juce::KeyPress::pageDownKey) { scrollPages (1.0); return true; }
    if (kc == juce::KeyPress::homeKey) { moveCursorTo (0, shift); return true; }
    if (kc == juce::KeyPress::endKey) { moveCursorTo (n - 1, shift); return true; }
    if (kc == juce::KeyPress::tabKey && ! cmd && ! alt) { moveCursorTo (zeroCrossingFrom (cur, shift ? -1 : 1), false); return true; }

    if (ch == '=' || ch == '+')
    {
        if (alt) zoomInV(); else if (! cmd) zoomInH(); else return false;
        return true;
    }
    if (ch == '-' || ch == '_')
    {
        if (alt) zoomOutV(); else if (! cmd) zoomOutH(); else return false;
        return true;
    }
    if (ch == ']')
    {
        if (cmd && alt) zoomInV(); else if (cmd) zoomInH(); else navForward();
        return true;
    }
    if (ch == '[')
    {
        if (cmd && alt) zoomOutV(); else if (cmd) zoomOutH(); else navBack();
        return true;
    }
    if (ch == '\\' && ! cmd) { zoomToFit(); return true; }
    if (ch == '0' && cmd && ! alt) { zoomToFit(); return true; }
    if (ch >= '1' && ch <= '5' && alt)
    {
        const int slot = (int) (ch - '1');
        if (cmd) storeZoomMemory (slot); else recallZoomMemory (slot);
        return true;
    }
    if (ch == 'g' && ! alt && ! shift) { if (onGoToRequest) onGoToRequest(); return true; }

    if (cmd) return false;
    if (alt)
    {
        if (ch == 'a') { zoomToFit(); return true; }
        if (ch == 'f') { toggleZoomSelection(); return true; }
        return false;
    }

    switch (ch)
    {
        case 'z': zoomToSelection(); return true;
        case 'e': toggleZoomSelection(); return true;
        case 't': zoomInH(); return true;
        case 'r': zoomOutH(); return true;
        case 'c': centerOnCursor(); return true;
        case 'v': if (shift) centerAmplitude(); else fitAmplitude(); return true;
        case 'm': if (shift) removeMarkerNearCursor(); else addMarkerAtCursor(); return true;
        case 'f':
            setFollowMode (followMode == FollowMode::Off ? FollowMode::Page
                         : followMode == FollowMode::Page ? FollowMode::Continuous : FollowMode::Off);
            repaint();
            return true;
        case 'h': setTool (tool == Tool::Hand ? toolBeforeToggle : Tool::Hand); return true;
        case 'q': setTool (tool == Tool::Zoom ? toolBeforeToggle : Tool::Zoom); return true;
        case 'i':
        {
            const int e = doc.hasSelection() ? juce::jmax (doc.selectionEnd(), cur) : cur;
            doc.selectRange (cur, e, false);
            doc.pushSelectionHistory();
            repaint();
            return true;
        }
        case 'o':
        {
            const int s = doc.hasSelection() ? juce::jmin (doc.selectionStart(), cur) : cur;
            doc.selectRange (s, cur, false);
            doc.pushSelectionHistory();
            repaint();
            return true;
        }
        default: break;
    }
    return false;
}

juce::String WaveView::shortcutHelp()
{
    return
        "ZOOM HORIZONTAL\n"
        "  = / + / T / Cmd+]      zoom in (x2, around cursor)\n"
        "  - / R / Cmd+[          zoom out (x2)\n"
        "  Wheel / pinch          zoom at the mouse\n"
        "  \\  Cmd+0  Alt+A  Cmd+Down   whole file\n"
        "  Z                      zoom to selection\n"
        "  E / Alt+F              zoom toggle (selection <-> previous)\n"
        "  Cmd+Up                 sample level at cursor\n"
        "  [ / ]                  previous / next zoom (view history)\n"
        "  Alt+1..5 / Cmd+Alt+1..5   recall / store zoom memory\n"
        "\nZOOM VERTICAL (AMPLITUDE)\n"
        "  Up / Down, Alt+= / Alt+-, Cmd+Alt+] / [   zoom in / out\n"
        "  Alt+wheel, wheel or drag on the amplitude ruler\n"
        "  V fit amplitude to view,  Shift+V reset (double-click ruler)\n"
        "\nSCROLL\n"
        "  Shift+wheel / trackpad swipe   horizontal scroll\n"
        "  Cmd+wheel / Shift+Up/Down      vertical scroll\n"
        "  Page Up / Page Down            one page left / right\n"
        "  Hand tool (H), Alt-drag or middle-drag   grab and move\n"
        "  Overview: click / drag the box, drag its edges to zoom\n"
        "  Scroll bars at bottom and right\n"
        "\nCURSOR / NAVIGATION\n"
        "  Left / Right           1 pixel   (Alt: exactly 1 sample)\n"
        "  Shift + any move       extend the selection\n"
        "  Home / End             start / end of file\n"
        "  Cmd+Left / Right       selection start / end\n"
        "  Tab / Shift+Tab        next / previous zero crossing\n"
        "  M / Shift+M            add-toggle / remove marker\n"
        "  Cmd+Alt+Left / Right   previous / next marker\n"
        "  I / O                  selection in / out at cursor\n"
        "  C                      centre view on cursor\n"
        "  G / Cmd+G              go to (1:02.5, 2.5s, 120ms, 48000, +100)\n"
        "  F                      follow playhead: off / page / continuous\n"
        "\nTRANSPORT (synchronised with the DAW)\n"
        "  Space                  play / stop (stop returns to the play start)\n"
        "  Shift+Space            play the selection\n"
        "  Alt+Space              pause / resume\n"
        "  Return                 back to the start of the clip / file\n"
        "  L                      loop on/off (loops the selection, or the clip)\n"
        "  With Link on, moving the cursor moves the DAW playhead\n"
        "\nTOOLS\n"
        "  Q zoom tool: click = zoom in, Alt-click = zoom out, drag = zoom to box\n"
        "  H hand tool.  Click / drag in the time ruler: cursor / selection\n";
}
}
