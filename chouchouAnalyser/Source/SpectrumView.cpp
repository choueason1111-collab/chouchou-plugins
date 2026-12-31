#include "Views.h"

namespace chouan
{
static const juce::Colour kRefColours[8] = { juce::Colour (0xffe6e6e6), juce::Colour (0xff9be564), juce::Colour (0xffd78bff), juce::Colour (0xffff8a8a),
                                             juce::Colour (0xff62e0d0), juce::Colour (0xfff2e35a), juce::Colour (0xff8aa8ff), juce::Colour (0xffffb27a) };

juce::StringArray diffSourceNames()
{
    return { "None", "A", "B", "A average", "B average", "A max", "B max", "Ref 1", "Ref 2", "Ref 3", "Ref 4", "Ref 5", "Ref 6", "Ref 7", "Ref 8" };
}

// per-pixel curve from a linear-frequency dB array (max of the bins under a pixel, interpolation when a pixel is narrower than a bin)
static void curvePerPixel (const std::vector<float>& lin, double binHz, double fMin, double fMax, int w, std::vector<float>& out, bool logScale = true)
{
    out.assign ((size_t) std::max (0, w), kFloorDb);
    const int n = (int) lin.size();
    if (n < 2 || w <= 0) return;
    const double ratio = fMax / std::max (1.0e-6, fMin);
    for (int px = 0; px < w; ++px)
    {
        const double t0 = (double) px / w, t1 = (double) (px + 1) / w;
        const double f0 = logScale ? fMin * std::pow (ratio, t0) : fMin + (fMax - fMin) * t0;
        const double f1 = logScale ? fMin * std::pow (ratio, t1) : fMin + (fMax - fMin) * t1;
        const double b0 = f0 / binHz, b1 = f1 / binHz;
        const int k0 = (int) std::ceil (b0), k1 = (int) std::floor (b1);
        if (k1 >= k0)
        {
            float m = kFloorDb;
            for (int k = juce::jlimit (0, n - 1, k0); k <= juce::jlimit (0, n - 1, k1); ++k) m = std::max (m, lin[(size_t) k]);
            out[(size_t) px] = m;
        }
        else
        {
            const double x = 0.5 * (f0 + f1) / binHz;
            const int k = juce::jlimit (0, n - 2, (int) std::floor (x));
            const float fr = (float) juce::jlimit (0.0, 1.0, x - k);
            out[(size_t) px] = lin[(size_t) k] * (1.0f - fr) + lin[(size_t) k + 1] * fr;
        }
    }
}

// the same for the log grid (references, differences)
static float gridValue (const std::vector<float>& g, double f, double fs)
{
    const int n = (int) g.size();
    if (n < 2) return kFloorDb;
    const double hi = std::min (22000.0, fs * 0.49);
    const double x = (double) (n - 1) * std::log (f / 20.0) / std::log (hi / 20.0);
    if (x < 0.0 || x > n - 1) return kFloorDb;
    const int k = juce::jlimit (0, n - 2, (int) std::floor (x));
    const float fr = (float) (x - k);
    return g[(size_t) k] * (1.0f - fr) + g[(size_t) k + 1] * fr;
}

static bool diffSource (int id, const Snapshot& snap, std::vector<float>& out)
{
    const auto sp = snap.spectrum;
    if (id <= 0) return false;
    if (id <= 6)
    {
        if (sp == nullptr || sp->nbins < 2) return false;
        const std::vector<float>* src = &sp->dbA;
        switch (id) { case 2: src = &sp->dbB; break; case 3: src = &sp->avgA; break; case 4: src = &sp->avgB; break;
                      case 5: src = &sp->maxA; break; case 6: src = &sp->maxB; break; default: break; }
        out.assign ((size_t) kDispBins, kFloorDb);
        resampleToLog (src->data(), sp->nbins, sp->binHz, sp->fs, out.data());
        return true;
    }
    const int slot = id - 7;
    if (snap.refs == nullptr || slot >= (int) snap.refs->size() || ! (*snap.refs)[(size_t) slot].valid) return false;
    out = (*snap.refs)[(size_t) slot].db;
    return true;
}

// ================================================================== construction
SpectrumPanel::SpectrumPanel (Proc& p, const juce::String& pfx, int defaultMode)
    : proc (p), prefix (pfx), defMode (defaultMode),
      mode (p, pfx + "_mode", { "Spectrum", "Octaves", "Transfer |H|", "Phase", "Group delay", "Coherence", "Spectrogram A", "Spectrogram B",
                                "Spectrogram Delta", "3D cascade" }, 0, defaultMode),
      showA (p, pfx + "_a", "A", true), showB (p, pfx + "_b", "B", true), showDelta (p, pfx + "_d", "Delta", false),
      peaks (p, pfx + "_pk", "Peaks", true), hold (p, pfx + "_hold", "Hold", false), avg (p, pfx + "_avg", "Avg", false),
      mx_ (p, pfx + "_max", "Max", false), refs (p, pfx + "_ref", "Refs", true), fill (p, pfx + "_fill", "Fill", true),
      harm (p, pfx + "_harm", "Harm", false), unwrap (p, pfx + "_unw", "Unwrap", false), lr (p, pfx + "_lr", "L/R", false),
      logBtn (p, pfx + "_log", "Log", true), autoBtn (p, pfx + "_autodb", "Auto", true),
      lockH (p, pfx + "_lockh", "Lock H", false), lockV (p, pfx + "_lockv", "Lock V", false),
      hideBar (p, pfx + "_hide", "Hide", false)
{
    for (auto* c : std::initializer_list<juce::Component*> { &mode, &showA, &showB, &showDelta, &peaks, &hold, &avg, &mx_, &refs, &fill, &harm, &unwrap, &lr,
                                                             &logBtn, &autoBtn, &lockH, &lockV, &hideBar,
                                                             &fDown, &fUp, &tDown, &tUp, &reset, &fit, &undoBtn, &redoBtn, &zoomSel, &fitSel,
                                                             &markBtn, &saveViewBtn, &view1, &view2, &view3,
                                                             &fMinEdit, &fMaxEdit, &dbMinEdit, &dbMaxEdit, &goEdit, &gridEdit, &analysis })
        addAndMakeVisible (*c);
    analysis.setColour (juce::Label::textColourId, theme::text);
    analysis.setColour (juce::Label::backgroundColourId, theme::panel);
    analysis.setFont (juce::FontOptions (12.0f));
    analysis.setJustificationType (juce::Justification::centredLeft);
    analysis.setInterceptsMouseClicks (false, false);
    for (auto* b : { &fDown, &fUp, &tDown, &tUp, &reset, &fit, &undoBtn, &redoBtn, &zoomSel, &fitSel, &markBtn, &saveViewBtn, &view1, &view2, &view3 })
    {
        b->setColour (juce::TextButton::buttonColourId, theme::panel2);
        b->setColour (juce::TextButton::textColourOffId, theme::text);
    }
    for (auto* ed : { &fMinEdit, &fMaxEdit, &dbMinEdit, &dbMaxEdit, &goEdit, &gridEdit })
    {
        ed->setColour (juce::TextEditor::backgroundColourId, theme::panel2);
        ed->setColour (juce::TextEditor::textColourId, theme::text);
        ed->setColour (juce::TextEditor::outlineColourId, theme::grid);
        ed->setJustification (juce::Justification::centred);
        ed->setFont (juce::FontOptions (12.0f));
    }
    fMinEdit.setTooltip ("Minimum frequency (Hz)");
    fMaxEdit.setTooltip ("Maximum frequency (Hz)");
    dbMinEdit.setTooltip ("Minimum amplitude (dBFS)");
    dbMaxEdit.setTooltip ("Reference level / maximum amplitude (dBFS)");
    goEdit.setTooltip ("Centre the view on this frequency (Hz)");
    gridEdit.setTooltip ("Grid density: 1 sparse, 2 normal, 3 dense");
    fMinEdit.setTextToShowWhenEmpty ("f min", theme::dim);
    fMaxEdit.setTextToShowWhenEmpty ("f max", theme::dim);
    dbMinEdit.setTextToShowWhenEmpty ("dB min", theme::dim);
    dbMaxEdit.setTextToShowWhenEmpty ("dB max", theme::dim);
    goEdit.setTextToShowWhenEmpty ("centre", theme::dim);
    gridEdit.setTextToShowWhenEmpty ("grid", theme::dim);
    setWantsKeyboardFocus (true);
    showA.setColour (juce::TextButton::buttonOnColourId, theme::colourA (proc).darker (0.4f));
    showB.setColour (juce::TextButton::buttonOnColourId, theme::colourB (proc).darker (0.4f));
    showDelta.setColour (juce::TextButton::buttonOnColourId, theme::raw.darker (0.4f));

    fDown.onClick = [this] { zoomFrequency (2.0, (float) plotArea().getCentreX()); };
    fUp.onClick = [this] { zoomFrequency (0.5, (float) plotArea().getCentreX()); };
    tDown.onClick = [this]
    {
        const int m = getMode();
        if (m >= SpecA && m <= SpecDelta)
            proc.setUi (key ("sgcols"), juce::jlimit (60, AnalysisCore::kSpecCols, (int) std::lround (proc.uiInt (key ("sgcols"), 600) / 1.5)));
        else if (m == Spectrum || m == Octaves)
            zoomAmplitude (1.5, (float) plotArea().getCentreY());
        else
            proc.setUi (key ("tfrange"), (double) juce::jlimit (3.0, 120.0, proc.uiFloat (key ("tfrange"), 24.0f) / 1.5));
    };
    tUp.onClick = [this]
    {
        const int m = getMode();
        if (m >= SpecA && m <= SpecDelta)
            proc.setUi (key ("sgcols"), juce::jlimit (60, AnalysisCore::kSpecCols, (int) std::lround (proc.uiInt (key ("sgcols"), 600) * 1.5)));
        else if (m == Spectrum || m == Octaves)
            zoomAmplitude (1.0 / 1.5, (float) plotArea().getCentreY());
        else
            proc.setUi (key ("tfrange"), (double) juce::jlimit (3.0, 120.0, proc.uiFloat (key ("tfrange"), 24.0f) * 1.5));
    };
    reset.onClick = [this]
    {
        resetZoom();
        proc.setUi (key ("sgcols"), 600); proc.setUi (key ("tfrange"), 24.0);
        proc.core().resetMaxSpectrum();
    };
    fit.onClick = [this] { fitAll(); };
    undoBtn.onClick = [this] { undoNav(); };
    redoBtn.onClick = [this] { redoNav(); };
    zoomSel.onClick = [this] { zoomToSelection(); };
    fitSel.onClick = [this] { fitSelection(); };
    markBtn.onClick = [this] { placeMarker(); };
    saveViewBtn.onClick = [this]
    {
        const int slot = juce::jlimit (1, 3, proc.uiInt (key ("vslot"), 1));
        saveView (slot);
        proc.setUi (key ("vslot"), slot == 3 ? 1 : slot + 1);
    };
    view1.onClick = [this] { recallView (1); };
    view2.onClick = [this] { recallView (2); };
    view3.onClick = [this] { recallView (3); };
    auto applyFreqEditors = [this]
    {
        pushNav();
        double f0 = fMinEdit.getText().getDoubleValue();
        double f1 = fMaxEdit.getText().getDoubleValue();
        clampFrequency (f0, f1);
        proc.setUi (key ("fmin"), f0);
        proc.setUi (key ("fmax"), f1);
        syncRangeEditors();
    };
    fMinEdit.onReturnKey = applyFreqEditors;
    fMaxEdit.onReturnKey = applyFreqEditors;
    auto applyDbEditors = [this]
    {
        pushNav();
        const float d0 = (float) dbMinEdit.getText().getDoubleValue();
        const float d1 = (float) dbMaxEdit.getText().getDoubleValue();
        applyRange (fMinHz(), fMaxHz(), std::min (d0, d1 - 1.0f), std::max (d1, d0 + 1.0f), true);
        syncRangeEditors();
    };
    dbMinEdit.onReturnKey = applyDbEditors;
    dbMaxEdit.onReturnKey = applyDbEditors;
    goEdit.onReturnKey = [this]
    {
        const double f = goEdit.getText().getDoubleValue();
        if (f <= 0.0) return;
        pushNav();
        const double span = logScale() ? std::log ((double) fMaxHz() / (double) fMinHz()) : (double) (fMaxHz() - fMinHz());
        double f0 = 0.0, f1 = 0.0;
        if (logScale())
        {
            f0 = f / std::exp (0.5 * span);
            f1 = f * std::exp (0.5 * span);
        }
        else
        {
            f0 = f - 0.5 * span;
            f1 = f + 0.5 * span;
        }
        clampFrequency (f0, f1);
        proc.setUi (key ("fmin"), f0);
        proc.setUi (key ("fmax"), f1);
        syncRangeEditors();
    };
    gridEdit.onReturnKey = [this]
    {
        proc.setUi (key ("grid"), juce::jlimit (1, 3, gridEdit.getText().getIntValue()));
        syncRangeEditors();
    };
    hideBar.onClick = [this] { proc.setUi (key ("hide"), hideBar.getToggleState()); resized(); repaint(); };
    logBtn.onClick = [this] { proc.setUi (key ("log"), logBtn.getToggleState()); repaint(); };
    autoBtn.onClick = [this]
    {
        proc.setUi (key ("autodb"), autoBtn.getToggleState());
        if (autoBtn.getToggleState()) autoScale();
        else applyRange (fMinHz(), fMaxHz(), dbLo(), dbHi(), true);
    };
    fDown.setTooltip ("Frequency zoom out"); fUp.setTooltip ("Frequency zoom in");
    tDown.setTooltip ("Amplitude zoom out on Spectrum, time or range on the other views");
    tUp.setTooltip ("Amplitude zoom in on Spectrum, time or range on the other views");
    fit.setTooltip ("Show the whole spectrum");
    undoBtn.setTooltip ("Undo the last zoom or pan");
    redoBtn.setTooltip ("Redo the last zoom or pan");
    zoomSel.setTooltip ("Zoom to the selected frequency range");
    fitSel.setTooltip ("Fit the view to the selection");
    markBtn.setTooltip ("Place a marker at the cursor");
    logBtn.setTooltip ("Logarithmic or linear frequency axis");
    autoBtn.setTooltip ("Fit the amplitude scale to the visible spectrum");
    lockH.setTooltip ("Lock the frequency axis");
    lockV.setTooltip ("Lock the amplitude axis");
    setOpaque (true);
    startTimerHz (30);
}

SpectrumPanel::~SpectrumPanel() = default;

int SpectrumPanel::getMode() const { return juce::jlimit (0, (int) kNumModes - 1, proc.uiInt (key ("mode"), defMode)); }
void SpectrumPanel::setMode (int m) { proc.setUi (key ("mode"), m); mode.sync(); }

void SpectrumPanel::syncControls()
{
    mode.sync();
    for (auto* t : { &showA, &showB, &showDelta, &peaks, &hold, &avg, &mx_, &refs, &fill, &harm, &unwrap, &lr, &logBtn, &autoBtn, &lockH, &lockV, &hideBar }) t->sync();
    autoBtn.setToggleState (! proc.uiBool (key ("dbfixed"), false), juce::dontSendNotification);
    if (! fMinEdit.hasKeyboardFocus (true)) syncRangeEditors();
}

void SpectrumPanel::timerCallback()
{
    syncControls();
    refreshAnalysis();
    if (isShowing()) repaint();
}

void SpectrumPanel::resized()
{
    const int h = 22, w = getWidth();
    int x = 3, y = 3;
    const auto place = [&] (juce::Component& c, int cw)
    {
        if (x + cw > w - 3 && x > 3) { x = 3; y += h + 2; }
        c.setBounds (x, y, cw, h);
        x += cw + 3;
    };
    const auto nextRow = [&]
    {
        x = 3;
        y += h + 2;
    };
    const bool hidden = proc.uiBool (key ("hide"), false);
    hideBar.setButtonText (hidden ? "Show" : "Hide");
    place (hideBar, 44);
    if (! hidden)
    {
        place (mode, 118); place (showA, 28); place (showB, 28); place (showDelta, 44); place (peaks, 46); place (hold, 38); place (avg, 36);
        place (mx_, 36); place (refs, 40); place (fill, 34); place (harm, 42); place (unwrap, 54); place (lr, 32);
        nextRow();
        place (logBtn, 36); place (autoBtn, 40); place (lockH, 52); place (lockV, 52);
        place (fDown, 28); place (fUp, 28); place (tDown, 28); place (tUp, 28);
        place (fit, 32); place (reset, 48); place (undoBtn, 42); place (redoBtn, 42);
        place (zoomSel, 62); place (fitSel, 52); place (markBtn, 42);
        nextRow();
        place (fMinEdit, 62); place (fMaxEdit, 62); place (dbMinEdit, 56); place (dbMaxEdit, 56);
        place (goEdit, 62); place (gridEdit, 28); place (saveViewBtn, 40); place (view1, 28); place (view2, 28); place (view3, 28);
    }
    else
    {
        for (auto* c : std::initializer_list<juce::Component*> { &mode, &showA, &showB, &showDelta, &peaks, &hold, &avg, &mx_, &refs, &fill, &harm, &unwrap, &lr,
                                                                 &logBtn, &autoBtn, &lockH, &lockV, &fDown, &fUp, &tDown, &tUp, &reset, &fit, &undoBtn, &redoBtn,
                                                                 &zoomSel, &fitSel, &markBtn, &saveViewBtn, &view1, &view2, &view3,
                                                                 &fMinEdit, &fMaxEdit, &dbMinEdit, &dbMaxEdit, &goEdit, &gridEdit })
            c->setBounds ({});
    }
    toolbarH = y + h + 4;
    analysis.setBounds (4, getHeight() - 18, std::max (40, getWidth() - 8), 16);
}

static constexpr int kLeft = 52, kBottom = 34;

static float levelAt (const std::vector<float>& db, double binHz, float f)
{
    const int n = (int) db.size();
    if (n < 2 || binHz <= 0.0) return kFloorDb;
    const double x = (double) f / binHz;
    if (x <= 0.0) return db.front();
    if (x >= (double) (n - 1)) return db.back();
    const int k = (int) std::floor (x);
    const float fr = (float) (x - (double) k);
    return db[(size_t) k] * (1.0f - fr) + db[(size_t) k + 1] * fr;
}

juce::Rectangle<int> SpectrumPanel::ampArea() const
{
    return lastMain.getHeight() > 10 ? lastMain : plotArea();
}

void SpectrumPanel::refreshAnalysis()
{
    const auto snap = proc.core().getSnapshot();
    juce::String t;
    if (getMode() == Spectrum && ampArea().contains (mx, my))
    {
        const float f = xToFreq ((float) mx);
        t << hzString (f) << "  " << dbString (yToDb ((float) my, ampArea()));
        if (snap != nullptr && snap->spectrum != nullptr)
        {
            const auto& sp = *snap->spectrum;
            const float a = levelAt (sp.dbA, sp.binHz, f), b = levelAt (sp.dbB, sp.binHz, f);
            t << "   A " << dbString (a) << "   B " << dbString (b) << "   B-A " << dbString (b - a, 2);
        }
    }
    if (snap != nullptr && snap->spectrum != nullptr)
    {
        const auto& sp = *snap->spectrum;
        const auto& peaksNow = ! sp.peaksB.empty() ? sp.peaksB : sp.peaksA;
        if (! peaksNow.empty())
            t << "   peak " << hzString (peaksNow.front().freq) << " " << dbString (peaksNow.front().db);
        const auto& h = sp.harmB.f0 > 0.0f ? sp.harmB : sp.harmA;
        if (h.f0 > 0.0f)
            t << "   f0 " << hzString (h.f0) << "  THD " << juce::String (h.thdPercent, 2) << "%";
        if (sp.statsB.centroid > 0.0f)
            t << "   centroid " << hzString (sp.statsB.centroid);
    }
    juce::StringArray parts;
    parts.addTokens (proc.uiString (key ("marks"), {}), ";", "");
    parts.removeEmptyStrings();
    if (parts.size() >= 2)
    {
        const float f0 = parts[parts.size() - 2].upToFirstOccurrenceOf (":", false, false).getFloatValue();
        const float d0 = parts[parts.size() - 2].fromFirstOccurrenceOf (":", false, false).getFloatValue();
        const float f1 = parts[parts.size() - 1].upToFirstOccurrenceOf (":", false, false).getFloatValue();
        const float d1 = parts[parts.size() - 1].fromFirstOccurrenceOf (":", false, false).getFloatValue();
        t << "   dF " << hzString (std::abs (f1 - f0)) << "  dB " << juce::String (d1 - d0, 2);
    }
    t << "   " << hzString (fMinHz()) << "-" << hzString (fMaxHz())
      << "  " << juce::String (dbLo(), 1) << ".." << juce::String (dbHi(), 1) << " dB"
      << (logScale() ? "  log" : "  lin");
    analysis.setText (t.trim(), juce::dontSendNotification);
}

juce::Rectangle<int> SpectrumPanel::plotArea() const
{
    return getLocalBounds().withTrimmedTop (toolbarH).withTrimmedLeft (kLeft).withTrimmedBottom (kBottom).withTrimmedRight (6);
}

bool SpectrumPanel::logScale() const { return proc.uiBool (key ("log"), true); }

float SpectrumPanel::fMinHz() const
{
    const double fs = proc.core().sampleRate();
    return (float) juce::jlimit (5.0, fs * 0.49 - 10.0, (double) proc.uiFloat (key ("fmin"), 20.0f));
}
float SpectrumPanel::fMaxHz() const
{
    const double fs = proc.core().sampleRate();
    const float def = (float) std::min (20000.0, fs * 0.49);
    const float minSpan = logScale() ? fMinHz() * 1.05f : fMinHz() + 20.0f;
    return juce::jlimit (minSpan, (float) (fs * 0.49), proc.uiFloat (key ("fmax"), def));
}
float SpectrumPanel::xToFreq (float x) const
{
    const auto r = plotArea();
    const float t = juce::jlimit (0.0f, 1.0f, (x - (float) r.getX()) / (float) std::max (1, r.getWidth()));
    if (! logScale()) return fMinHz() + (fMaxHz() - fMinHz()) * t;
    return fMinHz() * std::pow (fMaxHz() / fMinHz(), t);
}
float SpectrumPanel::freqToX (float f) const
{
    const auto r = plotArea();
    const float lo = fMinHz(), hi = fMaxHz();
    const float t = logScale() ? std::log (juce::jmax (1.0e-3f, f) / lo) / std::log (hi / lo)
                               : (f - lo) / std::max (1.0e-3f, hi - lo);
    return (float) r.getX() + (float) r.getWidth() * juce::jlimit (0.0f, 1.0f, t);
}
float SpectrumPanel::yToFreq (float y, juce::Rectangle<int> img) const
{
    const float t = 1.0f - juce::jlimit (0.0f, 1.0f, (y - (float) img.getY()) / (float) std::max (1, img.getHeight()));
    if (! logScale()) return fMinHz() + (fMaxHz() - fMinHz()) * t;
    return fMinHz() * std::pow (fMaxHz() / fMinHz(), t);
}
float SpectrumPanel::freqToY (float f, juce::Rectangle<int> img) const
{
    const float lo = fMinHz(), hi = fMaxHz();
    const float t = logScale() ? std::log (juce::jlimit (lo, hi, f) / lo) / std::log (hi / lo)
                               : (juce::jlimit (lo, hi, f) - lo) / std::max (1.0e-3f, hi - lo);
    return (float) img.getY() + (float) img.getHeight() * (1.0f - t);
}
float SpectrumPanel::dbHi() const
{
    if (proc.uiBool (key ("dbfixed"), false))
        return proc.uiFloat (key ("dbhi"), 0.0f);
    const auto snap = proc.core().getSnapshot();
    const float pk = snap != nullptr && snap->spectrum != nullptr ? snap->spectrum->peakLevelDb : 0.0f;
    const auto dsA = displayFor ("A"), dsB = displayFor ("B");
    const bool sA = proc.uiBool (key ("a"), true), sB = proc.uiBool (key ("b"), true);
    float hi = -1000.0f;
    if (sA || ! sB) hi = std::max (hi, ColourMap::effectiveMax (dsA, pk));
    if (sB) hi = std::max (hi, ColourMap::effectiveMax (dsB, pk));
    return hi > -999.0f ? hi : ColourMap::effectiveMax (dsB, pk);
}
float SpectrumPanel::dbLo() const
{
    if (proc.uiBool (key ("dbfixed"), false))
        return std::min (proc.uiFloat (key ("dblo"), -110.0f), dbHi() - 1.0f);
    const auto snap = proc.core().getSnapshot();
    const float pk = snap != nullptr && snap->spectrum != nullptr ? snap->spectrum->peakLevelDb : 0.0f;
    const auto dsA = displayFor ("A"), dsB = displayFor ("B");
    const bool sA = proc.uiBool (key ("a"), true), sB = proc.uiBool (key ("b"), true);
    const float hi = dbHi();
    float lo = 1000.0f;
    if (sA || ! sB)
    {
        const float h = ColourMap::effectiveMax (dsA, pk);
        lo = std::min (lo, ColourMap::effectiveMin (dsA, h));
    }
    if (sB)
    {
        const float h = ColourMap::effectiveMax (dsB, pk);
        lo = std::min (lo, ColourMap::effectiveMin (dsB, h));
    }
    if (lo > 999.0f) lo = ColourMap::effectiveMin (dsB, hi);
    return std::min (lo, hi - 1.0f);
}
float SpectrumPanel::yToDb (float y, juce::Rectangle<int> plot) const
{
    const float t = juce::jlimit (0.0f, 1.0f, ((float) plot.getBottom() - y) / (float) std::max (1, plot.getHeight()));
    return dbLo() + t * (dbHi() - dbLo());
}

DisplaySettings SpectrumPanel::displayFor (const juce::String& set) const { return readDisplay (proc, set); }

float SpectrumPanel::autoPeak (const std::shared_ptr<const SpectrumSnapshot>& s, int kind) const
{
    if (s == nullptr) return 0.0f;
    if (kind < 2) return s->peakLevelDb;
    float pk = kFloorDb;
    for (float v : s->dbDelta) pk = std::max (pk, v);
    return pk;
}

// ================================================================== grid & legend
void SpectrumPanel::paintFreqGrid (juce::Graphics& g, juce::Rectangle<int> r, bool labels)
{
    const float lo = fMinHz(), hi = fMaxHz();
    const int density = juce::jlimit (1, 3, proc.uiInt (key ("grid"), 2));
    g.setFont (10.0f);
    if (logScale())
    {
        for (float dec = 1.0f; dec <= 100000.0f; dec *= 10.0f)
            for (int m = 1; m <= 9; ++m)
            {
                if (density == 1 && m != 1) continue;
                if (density == 2 && m != 1 && m != 2 && m != 5) continue;
                const float f = dec * (float) m;
                if (f < lo || f > hi) continue;
                const float x = freqToX (f);
                g.setColour (m == 1 ? theme::gridHi : theme::grid);
                g.drawVerticalLine ((int) x, (float) r.getY(), (float) r.getBottom());
                if (labels && (m == 1 || (density >= 2 && (m == 2 || m == 5))))
                {
                    g.setColour (theme::dim);
                    g.drawText (hzString (f), (int) x - 24, getHeight() - kBottom + 2, 48, 12, juce::Justification::centred, false);
                }
            }
    }
    else
    {
        const float span = std::max (1.0f, hi - lo);
        const float raw = span / (float) (density == 1 ? 4 : density == 2 ? 8 : 12);
        const float mag = std::pow (10.0f, std::floor (std::log10 (std::max (1.0f, raw))));
        const float step = raw > 5.0f * mag ? 10.0f * mag : raw > 2.0f * mag ? 5.0f * mag : 2.0f * mag;
        for (float f = std::ceil (lo / step) * step; f <= hi; f += step)
        {
            const float x = freqToX (f);
            g.setColour (theme::grid);
            g.drawVerticalLine ((int) x, (float) r.getY(), (float) r.getBottom());
            if (labels)
            {
                g.setColour (theme::dim);
                g.drawText (hzString (f), (int) x - 24, getHeight() - kBottom + 2, 48, 12, juce::Justification::centred, false);
            }
        }
    }
}

void SpectrumPanel::paintLegend (juce::Graphics& g, juce::Rectangle<int> r, const DisplaySettings& ds, float autoPk)
{
    const float hi = ColourMap::effectiveMax (ds, autoPk), lo = ColourMap::effectiveMin (ds, hi);
    auto bar = r.removeFromLeft (12);
    for (int y = 0; y < bar.getHeight(); ++y)
    {
        const float db = hi - (hi - lo) * (float) y / (float) std::max (1, bar.getHeight() - 1);
        g.setColour (juce::Colour (ColourMap::colourFor (db, ds, autoPk)));
        g.fillRect (bar.getX(), bar.getY() + y, bar.getWidth(), 1);
    }
    g.setColour (theme::grid);
    g.drawRect (bar);
    g.setFont (10.0f);
    g.setColour (theme::dim);
    const int steps = 5;
    for (int i = 0; i <= steps; ++i)
    {
        const float db = hi - (hi - lo) * (float) i / steps;
        const int y = bar.getY() + (int) ((bar.getHeight() - 1) * (float) i / steps);
        g.drawText (juce::String (db, 0), r.getX() + 2, y - 6, r.getWidth() - 2, 12, juce::Justification::centredLeft, false);
    }
}

// ================================================================== spectrum
void SpectrumPanel::paintSpectrum (juce::Graphics& g, juce::Rectangle<int> r, const Snapshot& snap)
{
    const auto sp = snap.spectrum;
    const bool sA = proc.uiBool (key ("a"), true), sB = proc.uiBool (key ("b"), true), sD = proc.uiBool (key ("d"), false);
    const bool sPk = proc.uiBool (key ("pk"), true), sHold = proc.uiBool (key ("hold"), false), sAvg = proc.uiBool (key ("avg"), false);
    const bool sMax = proc.uiBool (key ("max"), false), sRef = proc.uiBool (key ("ref"), true), sFill = proc.uiBool (key ("fill"), true);
    const bool sHarm = proc.uiBool (key ("harm"), false);
    const int dx = proc.uiInt ("diffX", 0), dy = proc.uiInt ("diffY", 0);
    const bool diffOn = proc.uiBool ("diffShow", false) && dx > 0 && dy > 0;

    auto main = r;
    juce::Rectangle<int> dStrip, xStrip;
    const int stripH = (int) ((float) r.getHeight() * 0.22f);
    if (diffOn) { xStrip = main.removeFromBottom (stripH); main.removeFromBottom (4); }
    if (sD)     { dStrip = main.removeFromBottom (stripH); main.removeFromBottom (4); }

    lastMain = main;
    const auto dsA = displayFor ("A"), dsB = displayFor ("B"), dsD = displayFor ("D");
    float hi = dbHi(), lo = dbLo();
    if (hi - lo < 1.0f) lo = hi - 1.0f;

    const auto yOf = [&] (float db, juce::Rectangle<int> rr, float h2, float l2) { return (float) rr.getBottom() - juce::jlimit (0.0f, 1.0f, (db - l2) / (h2 - l2)) * (float) rr.getHeight(); };

    // grids
    g.setColour (theme::bg);
    g.fillRect (main);
    paintFreqGrid (g, main, ! sD && ! diffOn);
    {
        const int density = juce::jlimit (1, 3, proc.uiInt (key ("grid"), 2));
        const float minPx = density == 1 ? 40.0f : density == 2 ? 26.0f : 16.0f;
        float step = 40.0f;
        for (float s : { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 40.0f }) { step = s; if ((float) main.getHeight() * s / (hi - lo) >= minPx) break; }
        g.setFont (10.0f);
        for (float db = std::ceil (lo / step) * step; db <= hi; db += step)
        {
            const float y = yOf (db, main, hi, lo);
            g.setColour (theme::grid);
            g.drawHorizontalLine ((int) y, (float) main.getX(), (float) main.getRight());
            g.setColour (theme::dim);
            g.drawText (juce::String (db, 0), main.getX() - kLeft, (int) y - 6, kLeft - 4, 12, juce::Justification::centredRight, false);
        }
    }
    g.setColour (theme::dim);
    g.setFont (10.0f);
    const char* unit = (sp != nullptr && sp->normMode == 2) ? "dB/Hz" : (sp != nullptr && sp->normMode == 1 ? "dB (power)" : "dBFS");
    g.drawText (unit, main.getX() + 4, main.getY() + 2, 80, 12, juce::Justification::centredLeft, false);

    curA.clear(); curB.clear(); curD.clear();
    if (sp != nullptr && sp->nbins > 2)
    {
        const double fMin = fMinHz(), fMax = fMaxHz();
        const int w = main.getWidth();
        std::vector<float> c;
        const auto curve = [&] (const std::vector<float>& lin, juce::Colour col, float thick, float alpha, juce::Rectangle<int> rr, float h2, float l2, bool filled, const DisplaySettings* ds)
        {
            curvePerPixel (lin, sp->binHz, fMin, fMax, w, c, logScale());
            juce::Path path;
            for (int px = 0; px < w; ++px)
            {
                const float y = yOf (c[(size_t) px], rr, h2, l2);
                if (px == 0) path.startNewSubPath ((float) rr.getX(), y); else path.lineTo ((float) (rr.getX() + px), y);
            }
            if (filled && ds != nullptr)
            {
                juce::Path area (path);
                area.lineTo ((float) rr.getRight(), (float) rr.getBottom());
                area.lineTo ((float) rr.getX(), (float) rr.getBottom());
                area.closeSubPath();
                juce::ColourGradient grad (juce::Colours::black, 0.0f, (float) rr.getY(), juce::Colours::black, 0.0f, (float) rr.getBottom(), false);
                const float eh = ColourMap::effectiveMax (*ds, sp->peakLevelDb), el = ColourMap::effectiveMin (*ds, eh);
                for (int i = 0; i <= 8; ++i)
                {
                    const float pos = (float) i / 8.0f;
                    const float db = h2 - (h2 - l2) * pos;
                    juce::ignoreUnused (eh, el);
                    grad.addColour ((double) pos, juce::Colour (ColourMap::colourFor (db, *ds, sp->peakLevelDb)).withAlpha (0.45f));
                }
                g.setGradientFill (grad);
                g.fillPath (area);
            }
            g.setColour (col.withAlpha (alpha));
            g.strokePath (path, juce::PathStrokeType (thick));
        };
        g.saveState();
        g.reduceClipRegion (main);

        if (sRef && snap.refs != nullptr)
            for (size_t i = 0; i < snap.refs->size() && i < 8; ++i)
            {
                const auto& rf = (*snap.refs)[i];
                if (! rf.valid || ! proc.uiBool ("refShow_" + juce::String ((int) i), true)) continue;
                juce::Path p;
                bool st = false;
                for (int px = 0; px < w; ++px)
                {
                    const float f = xToFreq ((float) main.getX() + (float) px + 0.5f);
                    const float y = yOf (gridValue (rf.db, f, rf.fs), main, hi, lo);
                    if (! st) { p.startNewSubPath ((float) main.getX(), y); st = true; } else p.lineTo ((float) (main.getX() + px), y);
                }
                g.setColour (kRefColours[i].withAlpha (0.85f));
                g.strokePath (p, juce::PathStrokeType (1.2f));
                g.setFont (10.0f);
                g.drawText (rf.name, main.getRight() - 90, main.getY() + 14 + (int) i * 11, 86, 11, juce::Justification::centredRight, false);
            }

        if (sMax) { if (sA) curve (sp->maxA, theme::colourA (proc), 1.0f, 0.35f, main, hi, lo, false, nullptr); if (sB) curve (sp->maxB, theme::colourB (proc), 1.0f, 0.35f, main, hi, lo, false, nullptr); }
        if (sAvg) { if (sA) curve (sp->avgA, theme::colourA (proc).brighter (0.5f), 1.4f, 0.8f, main, hi, lo, false, nullptr); if (sB) curve (sp->avgB, theme::colourB (proc).brighter (0.5f), 1.4f, 0.8f, main, hi, lo, false, nullptr); }
        if (sHold) { if (sA) curve (sp->peakA, theme::colourA (proc), 1.0f, 0.55f, main, hi, lo, false, nullptr); if (sB) curve (sp->peakB, theme::colourB (proc), 1.0f, 0.55f, main, hi, lo, false, nullptr); }
        if (sA) curve (sp->dbA, theme::colourA (proc), 1.6f, 1.0f, main, hi, lo, sFill && ! sB, &dsA);
        if (sB) curve (sp->dbB, theme::colourB (proc), 1.6f, 1.0f, main, hi, lo, sFill, &dsB);
        if (sFill && sA && sB) { /* B filled, A line on top is already drawn before: redraw A outline */ curve (sp->dbA, theme::colourA (proc), 1.6f, 1.0f, main, hi, lo, false, nullptr); }

        // data used by the cursor read-out
        curvePerPixel (sp->dbA, sp->binHz, fMin, fMax, w, curA, logScale());
        curvePerPixel (sp->dbB, sp->binHz, fMin, fMax, w, curB, logScale());
        curvePerPixel (sp->dbDelta, sp->binHz, fMin, fMax, w, curD, logScale());

        if (sPk)
        {
            g.setFont (10.0f);
            const auto drawPeaks = [&] (const std::vector<SpecPeak>& pk, juce::Colour col, int dyOff)
            {
                int n = 0;
                for (const auto& p : pk)
                {
                    if (p.freq < fMin || p.freq > fMax || p.db < lo) continue;
                    const float x = freqToX (p.freq), y = yOf (p.db, main, hi, lo);
                    g.setColour (col);
                    g.fillEllipse (x - 2.5f, y - 2.5f, 5.0f, 5.0f);
                    g.drawText (hzString (p.freq) + " " + juce::String (p.db, 1), (int) x - 40, (int) y - 14 - dyOff, 80, 11, juce::Justification::centred, false);
                    if (++n >= 5) break;
                }
            };
            if (sB) drawPeaks (sp->peaksB, theme::colourB (proc).brighter (0.4f), 0);
            if (sA) drawPeaks (sp->peaksA, theme::colourA (proc).brighter (0.4f), sB ? 12 : 0);
        }

        if (sHarm)
        {
            const auto& h = sB ? sp->harmB : sp->harmA;
            if (h.f0 > 0.0f)
                for (int k = 0; k < h.count && k < 10; ++k)
                {
                    const float f = h.f0 * (float) (k + 1);
                    if (f < fMin || f > fMax) continue;
                    const float x = freqToX (f);
                    g.setColour (juce::Colours::yellow.withAlpha (0.45f));
                    for (float yy = (float) main.getY(); yy < (float) main.getBottom(); yy += 6.0f) g.drawVerticalLine ((int) x, yy, yy + 3.0f);
                    g.setColour (juce::Colours::yellow);
                    g.setFont (10.0f);
                    g.drawText ("H" + juce::String (k + 1) + (k > 0 ? " " + juce::String (h.relDb[k], 1) : juce::String()), (int) x + 2, main.getY() + 2 + (k % 3) * 11, 70, 11, juce::Justification::left, false);
                }
        }
        g.restoreState();

        // Delta strip
        if (sD)
        {
            g.setColour (theme::bg);
            g.fillRect (dStrip);
            paintFreqGrid (g, dStrip, ! diffOn);
            const float eh = ColourMap::effectiveMax (dsD, autoPeak (sp, 2)), el = ColourMap::effectiveMin (dsD, eh);
            g.saveState(); g.reduceClipRegion (dStrip);
            {
                const float y0 = yOf (0.0f, dStrip, eh, el);
                g.setColour (theme::gridHi);
                g.drawHorizontalLine ((int) y0, (float) dStrip.getX(), (float) dStrip.getRight());
            }
            curve (sp->dbDelta, theme::raw, 1.4f, 1.0f, dStrip, eh, el, false, &dsD);
            g.restoreState();
            g.setColour (theme::dim);
            g.setFont (10.0f);
            g.drawText (juce::String (eh, 0), dStrip.getX() - kLeft, dStrip.getY() - 2, kLeft - 4, 12, juce::Justification::centredRight, false);
            g.drawText (juce::String (el, 0), dStrip.getX() - kLeft, dStrip.getBottom() - 10, kLeft - 4, 12, juce::Justification::centredRight, false);
            g.setColour (theme::raw);
            g.drawText ("Delta B - A (dB)", dStrip.getX() + 4, dStrip.getY() + 2, 120, 12, juce::Justification::left, false);
            g.setColour (theme::grid); g.drawRect (dStrip);
        }

        // spectrum difference X - Y
        if (diffOn)
        {
            std::vector<float> gx, gy;
            const auto names = diffSourceNames();
            g.setColour (theme::bg);
            g.fillRect (xStrip);
            paintFreqGrid (g, xStrip, true);
            const float range = juce::jlimit (3.0f, 80.0f, proc.uiFloat ("diffRange", 12.0f));
            g.setColour (theme::gridHi);
            g.drawHorizontalLine ((int) xStrip.getCentreY(), (float) xStrip.getX(), (float) xStrip.getRight());
            if (diffSource (dx, snap, gx) && diffSource (dy, snap, gy))
            {
                juce::Path p;
                for (int px = 0; px < w; ++px)
                {
                    const float f = xToFreq ((float) xStrip.getX() + (float) px + 0.5f);
                    const float d = gridValue (gx, f, sp->fs) - gridValue (gy, f, sp->fs);
                    const float y = (float) xStrip.getCentreY() - juce::jlimit (-1.0f, 1.0f, d / range) * (float) xStrip.getHeight() * 0.5f;
                    if (px == 0) p.startNewSubPath ((float) xStrip.getX(), y); else p.lineTo ((float) (xStrip.getX() + px), y);
                }
                g.saveState(); g.reduceClipRegion (xStrip);
                g.setColour (theme::aligned);
                g.strokePath (p, juce::PathStrokeType (1.4f));
                g.restoreState();
            }
            g.setColour (theme::dim);
            g.setFont (10.0f);
            g.drawText ("+" + juce::String (range, 0), xStrip.getX() - kLeft, xStrip.getY() - 2, kLeft - 4, 12, juce::Justification::centredRight, false);
            g.drawText ("-" + juce::String (range, 0), xStrip.getX() - kLeft, xStrip.getBottom() - 10, kLeft - 4, 12, juce::Justification::centredRight, false);
            g.setColour (theme::aligned);
            g.drawText (names[dx] + " - " + names[dy] + " (dB)", xStrip.getX() + 4, xStrip.getY() + 2, 220, 12, juce::Justification::left, false);
            g.setColour (theme::grid); g.drawRect (xStrip);
        }
    }
    else
    {
        g.setColour (theme::dim);
        g.drawText ("Waiting for audio...", main, juce::Justification::centred);
    }
    g.setColour (theme::grid);
    g.drawRect (main);

    // cursor read-out
    if (sp != nullptr && mx >= main.getX() && mx < main.getRight() && my >= r.getY() && my < r.getBottom() && ! curA.empty())
    {
        const int px = mx - main.getX();
        const float f = xToFreq ((float) mx);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawVerticalLine (mx, (float) r.getY(), (float) r.getBottom());
        const float yDb = yToDb ((float) my, main);
        juce::String nearest = "-";
        float best = 1.0e9f;
        const auto consider = [&] (const std::vector<SpecPeak>& pk)
        {
            for (const auto& p : pk)
            {
                const float d = std::abs (p.freq - f);
                if (d < best) { best = d; nearest = hzString (p.freq) + " " + dbString (p.db); }
            }
        };
        consider (sp->peaksA); consider (sp->peaksB);
        juce::String t = hzString (f) + "  " + dbString (yDb) + "   A " + dbString (curA[(size_t) px])
                       + "   B " + dbString (curB[(size_t) px]) + "   pk " + nearest
                       + "   x " + juce::String (mx) + " y " + juce::String (my);
        if (sp->harmB.f0 > 0.0f || sp->harmA.f0 > 0.0f)
            t += "   f0 " + hzString (sp->harmB.f0 > 0.0f ? sp->harmB.f0 : sp->harmA.f0);
        const auto marks = proc.uiString (key ("marks"), {});
        if (marks.isNotEmpty())
        {
            juce::StringArray parts;
            parts.addTokens (marks, ";", "");
            if (parts.size() >= 2)
            {
                const float f0 = parts[parts.size() - 2].upToFirstOccurrenceOf (":", false, false).getFloatValue();
                const float d0 = parts[parts.size() - 2].fromFirstOccurrenceOf (":", false, false).getFloatValue();
                const float f1 = parts[parts.size() - 1].upToFirstOccurrenceOf (":", false, false).getFloatValue();
                const float d1 = parts[parts.size() - 1].fromFirstOccurrenceOf (":", false, false).getFloatValue();
                t += "   dF " + hzString (std::abs (f1 - f0)) + "  dB " + juce::String (d1 - d0, 2);
            }
        }
        g.setColour (theme::bg.withAlpha (0.85f));
        g.fillRect (main.getX() + 4, main.getBottom() - 18, main.getWidth() - 8, 16);
        g.setColour (theme::text);
        g.setFont (11.0f);
        g.drawText (t, main.getX() + 6, main.getBottom() - 18, main.getWidth() - 10, 16, juce::Justification::centredLeft, false);
    }

    if (selOn)
    {
        const float x0 = freqToX (selectionLo()), x1 = freqToX (selectionHi());
        g.setColour (theme::accent.withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float> (std::min (x0, x1), (float) main.getY(), std::abs (x1 - x0), (float) main.getHeight()));
    }
    {
        juce::StringArray parts;
        parts.addTokens (proc.uiString (key ("marks"), {}), ";", "");
        for (const auto& m : parts)
        {
            const float mf = m.upToFirstOccurrenceOf (":", false, false).getFloatValue();
            const float md = m.fromFirstOccurrenceOf (":", false, false).getFloatValue();
            if (mf < fMinHz() || mf > fMaxHz()) continue;
            const float x = freqToX (mf), y = yOf (md, main, hi, lo);
            g.setColour (juce::Colours::white);
            g.drawLine (x, y - 6.0f, x, y + 6.0f, 1.0f);
            g.drawLine (x - 6.0f, y, x + 6.0f, y, 1.0f);
        }
    }
    g.setColour (theme::dim);
    g.setFont (10.0f);
    g.drawText (hzString (fMinHz()) + " - " + hzString (fMaxHz()) + "    " + juce::String (lo, 1) + " .. " + juce::String (hi, 1) + " dB"
                    + (logScale() ? "    log" : "    lin"),
                main.getX() + 4, main.getY() + 14, 360, 12, juce::Justification::centredLeft, false);
}

// ================================================================== octave bands
void SpectrumPanel::paintOctaves (juce::Graphics& g, juce::Rectangle<int> r, const Snapshot& snap)
{
    const auto sp = snap.spectrum;
    g.setColour (theme::bg);
    g.fillRect (r);
    const bool sA = proc.uiBool (key ("a"), true), sB = proc.uiBool (key ("b"), true);
    const auto dsA = displayFor ("A"), dsB = displayFor ("B");
    const float pk = sp != nullptr ? sp->peakLevelDb : 0.0f;
    float hi = std::max (ColourMap::effectiveMax (dsA, pk), ColourMap::effectiveMax (dsB, pk));
    float lo = std::min (ColourMap::effectiveMin (dsA, ColourMap::effectiveMax (dsA, pk)), ColourMap::effectiveMin (dsB, ColourMap::effectiveMax (dsB, pk)));
    if (hi - lo < 6.0f) lo = hi - 6.0f;
    g.setFont (10.0f);
    for (float db = std::ceil (lo / 10.0f) * 10.0f; db <= hi; db += 10.0f)
    {
        const float y = (float) r.getBottom() - (db - lo) / (hi - lo) * (float) r.getHeight();
        g.setColour (theme::grid);
        g.drawHorizontalLine ((int) y, (float) r.getX(), (float) r.getRight());
        g.setColour (theme::dim);
        g.drawText (juce::String (db, 0), r.getX() - kLeft, (int) y - 6, kLeft - 4, 12, juce::Justification::centredRight, false);
    }
    if (sp == nullptr || sp->octCentres.empty())
    {
        g.setColour (theme::dim);
        g.drawText (proc.uiInt ("octave", 3) == 0 ? "Octave analysis is off (Spectrum tab)" : "Waiting for audio...", r, juce::Justification::centred);
    }
    else
    {
        const int n = (int) sp->octCentres.size();
        const float bw = (float) r.getWidth() / (float) n;
        const int labelEvery = std::max (1, (int) std::ceil (44.0f / bw));
        for (int i = 0; i < n; ++i)
        {
            const float x = (float) r.getX() + (float) i * bw;
            const auto bar = [&] (float db, juce::Colour c, float x0, float w)
            {
                const float y = (float) r.getBottom() - juce::jlimit (0.0f, 1.0f, (db - lo) / (hi - lo)) * (float) r.getHeight();
                g.setColour (c.withAlpha (0.85f));
                g.fillRect (x0, y, w, (float) r.getBottom() - y);
            };
            const float half = bw * 0.46f;
            if (sA && sB)
            {
                bar (sp->octA[(size_t) i], theme::colourA (proc), x + bw * 0.04f, half);
                bar (sp->octB[(size_t) i], theme::colourB (proc), x + bw * 0.04f + half, half);
            }
            else if (sA) bar (sp->octA[(size_t) i], theme::colourA (proc), x + bw * 0.08f, bw * 0.84f);
            else if (sB) bar (sp->octB[(size_t) i], theme::colourB (proc), x + bw * 0.08f, bw * 0.84f);
            if (i % labelEvery == 0)
            {
                g.setColour (theme::dim);
                g.drawText (hzString (sp->octCentres[(size_t) i]), (int) x - 10, getHeight() - kBottom + 2, (int) bw + 20, 12, juce::Justification::centred, false);
            }
        }
        if (mx >= r.getX() && mx < r.getRight())
        {
            const int i = juce::jlimit (0, n - 1, (int) ((float) (mx - r.getX()) / bw));
            g.setColour (theme::text);
            g.setFont (11.0f);
            g.drawText (hzString (sp->octCentres[(size_t) i]) + "   A " + dbString (sp->octA[(size_t) i]) + "   B " + dbString (sp->octB[(size_t) i])
                        + "   B-A " + dbString (sp->octB[(size_t) i] - sp->octA[(size_t) i], 2),
                        r.getRight() - 340, r.getY() + 2, 336, 14, juce::Justification::centredRight, false);
        }
    }
    g.setColour (theme::grid);
    g.drawRect (r);
}

// ================================================================== transfer function: magnitude / phase / group delay / coherence
void SpectrumPanel::paintTransfer (juce::Graphics& g, juce::Rectangle<int> r, const Snapshot& snap, int m)
{
    const auto sp = snap.spectrum;
    g.setColour (theme::bg);
    g.fillRect (r);
    auto main = r;
    juce::Rectangle<int> coh;
    if (m != Coherence) { coh = main.removeFromBottom ((int) ((float) r.getHeight() * 0.2f)); main.removeFromBottom (4); }
    g.setColour (theme::bg); g.fillRect (main);
    paintFreqGrid (g, main, m == Coherence);

    const float range = juce::jlimit (3.0f, 120.0f, proc.uiFloat (key ("tfrange"), 24.0f));
    float lo = -range, hi = range;
    const std::vector<float>* data = nullptr;
    std::vector<float> scaled;
    juce::String unit, title;
    const bool unw = proc.uiBool (key ("unw"), false), lrOn = proc.uiBool (key ("lr"), false);

    if (sp != nullptr && sp->nbins > 2)
    {
        const double rad2deg = 180.0 / juce::MathConstants<double>::pi;
        if (m == TransferMag) { data = &sp->tfMagDb; unit = "dB"; title = "Transfer function B/A: magnitude"; }
        else if (m == Phase)
        {
            title = lrOn ? "Phase L-R: A and B" : (unw ? "Transfer function B/A: unwrapped phase" : "Transfer function B/A: phase");
            unit = "deg";
            const auto& src = lrOn ? sp->lrPhaseA : (unw ? sp->tfPhaseUnwrapped : sp->tfPhase);
            scaled.resize (src.size());
            for (size_t i = 0; i < src.size(); ++i) scaled[i] = (float) (src[i] * rad2deg);
            data = &scaled;
            if (unw && ! lrOn)
            {
                float mn = 0, mxv = 0;
                for (float v : scaled) { mn = std::min (mn, v); mxv = std::max (mxv, v); }
                hi = std::max (180.0f, mxv); lo = std::min (-180.0f, mn);
            }
            else { lo = -180.0f; hi = 180.0f; }
        }
        else if (m == GroupDelay)
        {
            title = "Transfer function B/A: group delay"; unit = "ms";
            scaled.resize (sp->tfGroupDelay.size());
            for (size_t i = 0; i < scaled.size(); ++i) scaled[i] = sp->tfGroupDelay[i] * 1000.0f;
            data = &scaled;
            const float ra = std::max (0.1f, range / 24.0f);      // 1 ms per 24 on the range slider
            lo = -ra; hi = ra;
        }
        else { data = &sp->coherence; unit = ""; title = "Coherence B/A"; lo = 0.0f; hi = 1.0f; }
    }

    const auto yOf = [&] (float v, juce::Rectangle<int> rr, float h2, float l2) { return (float) rr.getBottom() - juce::jlimit (0.0f, 1.0f, (v - l2) / (h2 - l2)) * (float) rr.getHeight(); };
    // horizontal grid
    {
        const float span = hi - lo;
        float step = span / 8.0f;
        const float mag = std::pow (10.0f, std::floor (std::log10 (step)));
        for (float s : { 1.0f, 2.0f, 5.0f, 10.0f }) { if (s * mag >= step) { step = s * mag; break; } }
        g.setFont (10.0f);
        for (float v = std::ceil (lo / step) * step; v <= hi + 1.0e-4f; v += step)
        {
            const float y = yOf (v, main, hi, lo);
            g.setColour (std::abs (v) < 1.0e-6f ? theme::gridHi : theme::grid);
            g.drawHorizontalLine ((int) y, (float) main.getX(), (float) main.getRight());
            g.setColour (theme::dim);
            g.drawText (juce::String (v, step < 1 ? 2 : (step < 10 ? 1 : 0)), main.getX() - kLeft, (int) y - 6, kLeft - 4, 12, juce::Justification::centredRight, false);
        }
    }

    std::vector<float> c, cohPx;
    if (data != nullptr && sp != nullptr)
    {
        const int w = main.getWidth();
        const double fMin = fMinHz(), fMax = fMaxHz();
        std::vector<float> cohLin;
        curvePerPixel (sp->coherence, sp->binHz, fMin, fMax, w, cohPx);
        g.saveState(); g.reduceClipRegion (main);
        const auto drawCurve = [&] (const std::vector<float>& src, juce::Colour col, bool weighted)
        {
            // phase/magnitude curves are not max-pooled (the sign matters): sample the centre of each pixel
            std::vector<float> v ((size_t) w);
            for (int px = 0; px < w; ++px)
            {
                const double f = fMin * std::pow (fMax / fMin, ((double) px + 0.5) / w);
                const double x = f / sp->binHz;
                const int k = juce::jlimit (0, (int) src.size() - 2, (int) std::floor (x));
                const float fr = (float) juce::jlimit (0.0, 1.0, x - k);
                v[(size_t) px] = src[(size_t) k] * (1.0f - fr) + src[(size_t) k + 1] * fr;
            }
            c = v;
            for (int px = 1; px < w; ++px)
            {
                const float a = weighted ? 0.2f + 0.8f * cohPx[(size_t) px] : 1.0f;
                g.setColour (col.withAlpha (a));
                const float y0 = yOf (v[(size_t) px - 1], main, hi, lo), y1 = yOf (v[(size_t) px], main, hi, lo);
                if (m == Phase && ! unw && std::abs (v[(size_t) px] - v[(size_t) px - 1]) > 200.0f) continue;     // wrap
                g.drawLine ((float) (main.getX() + px - 1), y0, (float) (main.getX() + px), y1, 1.6f);
            }
        };
        if (m == Phase && lrOn)
        {
            drawCurve (*data, theme::colourA (proc), false);
            std::vector<float> sb (sp->lrPhaseB.size());
            for (size_t i = 0; i < sb.size(); ++i) sb[i] = (float) (sp->lrPhaseB[i] * 180.0 / juce::MathConstants<double>::pi);
            drawCurve (sb, theme::colourB (proc), false);
        }
        else drawCurve (*data, m == Coherence ? theme::aligned : theme::accent, m != Coherence);
        g.restoreState();

        if (! coh.isEmpty())
        {
            g.setColour (theme::bg); g.fillRect (coh);
            paintFreqGrid (g, coh, true);
            juce::Path p;
            for (int px = 0; px < w; ++px)
            {
                const float y = yOf (cohPx[(size_t) px], coh, 1.0f, 0.0f);
                if (px == 0) p.startNewSubPath ((float) coh.getX(), y); else p.lineTo ((float) (coh.getX() + px), y);
            }
            g.setColour (theme::aligned);
            g.strokePath (p, juce::PathStrokeType (1.3f));
            g.setColour (theme::dim);
            g.setFont (10.0f);
            g.drawText ("coherence", coh.getX() + 4, coh.getY() + 2, 80, 12, juce::Justification::left, false);
            g.drawText ("1", coh.getX() - kLeft, coh.getY() - 2, kLeft - 4, 12, juce::Justification::centredRight, false);
            g.drawText ("0", coh.getX() - kLeft, coh.getBottom() - 10, kLeft - 4, 12, juce::Justification::centredRight, false);
            g.setColour (theme::grid); g.drawRect (coh);
        }
        if (mx >= main.getX() && mx < main.getRight() && my >= r.getY() && my < r.getBottom() && ! c.empty())
        {
            const int px = mx - main.getX();
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawVerticalLine (mx, (float) r.getY(), (float) r.getBottom());
            g.setColour (theme::text);
            g.setFont (11.0f);
            g.drawText (hzString (xToFreq ((float) mx)) + "   " + juce::String (c[(size_t) px], 2) + " " + unit + "   coh " + juce::String (cohPx[(size_t) px], 2),
                        main.getRight() - 300, main.getY() + 2, 296, 14, juce::Justification::centredRight, false);
        }
    }
    else
    {
        g.setColour (theme::dim);
        g.drawText ("Waiting for audio (needs a signal on A and B)...", main, juce::Justification::centred);
    }
    g.setColour (theme::dim);
    g.setFont (11.0f);
    g.drawText (title + (unit.isNotEmpty() ? " (" + unit + ")" : juce::String()), main.getX() + 6, main.getY() + 2, 360, 14, juce::Justification::left, false);
    g.setColour (theme::grid);
    g.drawRect (main);
}

// ================================================================== spectrogram
juce::Image SpectrumPanel::renderSpectrogram (int kind, int width, int height, float fMin, float fMax, int cols)
{
    auto& core = proc.core();
    juce::Image img (juce::Image::ARGB, std::max (1, width), std::max (1, height), true);
    std::vector<float> data;
    std::vector<int64_t> pos;
    core.copySpectrogram (kind, cols, data, pos);
    const int n = (int) pos.size();
    const auto snap = core.getSnapshot();
    const juce::String set = kind == 0 ? "A" : (kind == 1 ? "B" : "D");
    const auto ds = readDisplay (proc, set);
    const float pk = autoPeak (snap != nullptr ? snap->spectrum : nullptr, kind);

    // 1024-entry LUT over [minDb, maxDb]
    static constexpr int kLut = 1024;
    std::array<uint32_t, kLut> lut {};
    const float lo = ds.symmetric ? -ds.maxDb : ds.minDb;
    for (int i = 0; i < kLut; ++i) lut[(size_t) i] = ColourMap::colourFor (lo + (ds.maxDb - lo) * (float) i / (kLut - 1), ds, pk);
    const float inv = (float) (kLut - 1) / (ds.maxDb - lo);

    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    const double fs = core.sampleRate();
    const double gridHi = std::min (22000.0, fs * 0.49);
    std::vector<int> rowOf ((size_t) height);
    for (int y = 0; y < height; ++y)
    {
        const double t = 1.0 - ((double) y + 0.5) / height;
        const double f = logScale() ? (double) fMin * std::pow ((double) fMax / fMin, t)
                                    : (double) fMin + ((double) fMax - fMin) * t;
        const double x = (double) (kDispBins - 1) * std::log (f / 20.0) / std::log (gridHi / 20.0);
        rowOf[(size_t) y] = juce::jlimit (0, kDispBins - 1, (int) std::lround (x));
    }
    for (int x = 0; x < width; ++x)
    {
        const int virt = (int) ((int64_t) x * cols / std::max (1, width));
        const int col = virt - (cols - n);
        if (col < 0 || col >= n) continue;
        const float* cd = &data[(size_t) col * kDispBins];
        for (int y = 0; y < height; ++y)
        {
            const float db = cd[rowOf[(size_t) y]];
            const int idx = juce::jlimit (0, kLut - 1, (int) ((db - lo) * inv));
            bd.setPixelColour (x, y, juce::Colour (lut[(size_t) idx]));
        }
    }
    return img;
}

void SpectrumPanel::paintSpectrogram (juce::Graphics& g, juce::Rectangle<int> r, const Snapshot& snap, int kind)
{
    auto& core = proc.core();
    const double fs = core.sampleRate();
    g.setColour (theme::bg);
    g.fillRect (r);
    auto legend = r.removeFromRight (54);
    legend.removeFromLeft (4);
    auto axis = r.removeFromBottom (14);
    auto fluxR = r.removeFromBottom ((int) ((float) r.getHeight() * 0.16f));
    auto img = r;
    const juce::String set = kind == 0 ? "A" : (kind == 1 ? "B" : "D");
    const auto ds = readDisplay (proc, set);
    const float pk = autoPeak (snap.spectrum, kind);
    const float fMin = fMinHz(), fMax = fMaxHz();
    const int cols = juce::jlimit (60, AnalysisCore::kSpecCols, proc.uiInt (key ("sgcols"), 600));

    lastImgRect = img;
    specImage = renderSpectrogram (kind, img.getWidth(), img.getHeight(), fMin, fMax, cols);
    g.drawImageAt (specImage, img.getX(), img.getY());

    std::vector<float> data, flux;
    core.copySpectrogram (kind, cols, data, lastColPos, &flux);
    lastColsShown = cols;
    const int n = (int) lastColPos.size();

    // frequency axis
    g.setFont (10.0f);
    for (float dec = 1.0f; dec <= 10000.0f; dec *= 10.0f)
        for (int m : { 1, 2, 5 })
        {
            const float f = dec * (float) m;
            if (f < fMin || f > fMax) continue;
            const float y = freqToY (f, img);
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawHorizontalLine ((int) y, (float) img.getX(), (float) img.getRight());
            g.setColour (theme::dim);
            g.drawText (hzString (f), img.getX() - kLeft, (int) y - 6, kLeft - 4, 12, juce::Justification::centredRight, false);
        }
    // time axis (relative to the newest column)
    if (n > 1)
    {
        const double spanSamples = (double) (lastColPos.back() - lastColPos.front());
        const double secs = spanSamples / fs * (double) cols / (double) n;
        for (int i = 0; i <= 4; ++i)
        {
            const float x = (float) img.getX() + (float) img.getWidth() * (float) i / 4.0f;
            g.setColour (theme::dim);
            g.drawText ("-" + juce::String (secs * (1.0 - i / 4.0), 1) + " s", (int) x - 30, axis.getY(), 60, axis.getHeight(), juce::Justification::centred, false);
        }
    }

    // flux strip
    g.setColour (theme::panel);
    g.fillRect (fluxR.withTrimmedTop (3));
    if (n > 1 && ! flux.empty())
    {
        float mxf = 1.0e-6f;
        for (float f : flux) mxf = std::max (mxf, f);
        juce::Path p;
        for (int i = 0; i < n; ++i)
        {
            const float x = (float) img.getX() + (float) img.getWidth() * (float) (i + (cols - n)) / (float) cols;
            const float y = (float) fluxR.getBottom() - flux[(size_t) i] / mxf * (float) (fluxR.getHeight() - 6);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (kind == 0 ? theme::colourA (proc) : (kind == 1 ? theme::colourB (proc) : theme::raw));
        g.strokePath (p, juce::PathStrokeType (1.2f));
        g.setColour (theme::dim);
        g.drawText ("spectral flux", fluxR.getX() + 4, fluxR.getY() + 4, 90, 11, juce::Justification::left, false);
    }
    g.setColour (theme::grid);
    g.drawRect (img);
    g.drawRect (fluxR.withTrimmedTop (3));
    paintLegend (g, legend, ds, pk);

    // shared cursor (time synchronised between all the spectrogram panels) and region
    const auto colX = [&] (int64_t pos) -> float
    {
        if (n < 2) return -1.0f;
        int i = (int) (std::lower_bound (lastColPos.begin(), lastColPos.end(), pos) - lastColPos.begin());
        i = juce::jlimit (0, n - 1, i);
        return (float) img.getX() + (float) img.getWidth() * ((float) (i + (cols - n)) + 0.5f) / (float) cols;
    };
    const auto freqY = [&] (float f) { return freqToY (f, img); };

    if (proc.uiBool ("regOn", false) && n > 1)
    {
        const int64_t t0 = proc.uiInt64 ("regT0", 0), t1 = proc.uiInt64 ("regT1", 0);
        const float f0 = proc.uiFloat ("regF0", 100.0f), f1 = proc.uiFloat ("regF1", 1000.0f);
        const float xa = std::min (colX (t0), colX (t1)), xb = std::max (colX (t0), colX (t1));
        const float ya = std::min (freqY (f0), freqY (f1)), yb = std::max (freqY (f0), freqY (f1));
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRect (xa, ya, xb - xa, yb - ya);
        g.setColour (juce::Colours::white);
        g.drawRect (xa, ya, xb - xa, yb - ya, 1.0f);

        // region spectrum inset (average + peak), recomputed at most every 250 ms
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (t0 != regionKey0 || t1 != regionKey1 || now - regionStamp > 250.0)
        {
            core.regionSpectrum (kind, t0, t1, regionAvg, regionPeak);
            regionKey0 = t0; regionKey1 = t1; regionStamp = now;
        }
        auto inset = juce::Rectangle<int> (img.getRight() - img.getWidth() * 2 / 5 - 6, img.getBottom() - img.getHeight() * 2 / 5 - 6, img.getWidth() * 2 / 5, img.getHeight() * 2 / 5);
        g.setColour (theme::bg.withAlpha (0.88f));
        g.fillRect (inset);
        g.setColour (theme::grid);
        g.drawRect (inset);
        if (! regionAvg.empty())
        {
            const float lo = ds.minDb, hi = ds.maxDb;
            const auto plotC = [&] (const std::vector<float>& v, juce::Colour col)
            {
                juce::Path p;
                for (int i = 0; i < (int) v.size(); ++i)
                {
                    const float x = (float) inset.getX() + (float) inset.getWidth() * (float) i / (float) (v.size() - 1);
                    const float y = (float) inset.getBottom() - juce::jlimit (0.0f, 1.0f, (v[(size_t) i] - lo) / (hi - lo)) * (float) inset.getHeight();
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                g.setColour (col);
                g.strokePath (p, juce::PathStrokeType (1.2f));
            };
            plotC (regionPeak, theme::clip);
            plotC (regionAvg, juce::Colours::white);
            // frequency band of the region
            const double gridHi = std::min (22000.0, fs * 0.49);
            const auto gx = [&] (float f) { return (float) inset.getX() + (float) inset.getWidth() * (float) (std::log ((double) f / 20.0) / std::log (gridHi / 20.0)); };
            g.setColour (theme::accent.withAlpha (0.25f));
            g.fillRect (gx (std::min (f0, f1)), (float) inset.getY(), gx (std::max (f0, f1)) - gx (std::min (f0, f1)), (float) inset.getHeight());
            // peak frequency inside the region
            int bi = 0; float bv = kFloorDb;
            for (int i = 0; i < (int) regionAvg.size(); ++i)
            {
                const float f = logGridHz (i, kDispBins, fs);
                if (f >= std::min (f0, f1) && f <= std::max (f0, f1) && regionAvg[(size_t) i] > bv) { bv = regionAvg[(size_t) i]; bi = i; }
            }
            g.setColour (theme::text);
            g.setFont (10.0f);
            g.drawText ("region avg (white) / peak (red)   max avg " + hzString (logGridHz (bi, kDispBins, fs)) + " " + dbString (bv), inset.getX() + 4, inset.getY() + 2, inset.getWidth() - 8, 11, juce::Justification::left, false);
        }
    }

    if (img.contains (mx, my) && n > 1)
    {
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawVerticalLine (mx, (float) img.getY(), (float) img.getBottom());
        g.drawHorizontalLine (my, (float) img.getX(), (float) img.getRight());
    }
    else if (proc.uiBool ("curOn", false) && n > 1)
    {
        const float x = colX (proc.uiInt64 ("curT", 0));
        if (x >= (float) img.getX() && x <= (float) img.getRight())
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawVerticalLine ((int) x, (float) img.getY(), (float) img.getBottom());
        }
    }
    if (img.contains (mx, my) && n > 1)
    {
        const float f = yToFreq ((float) my, img);
        const int virt = (int) ((int64_t) (mx - img.getX()) * cols / std::max (1, img.getWidth()));
        const int col = juce::jlimit (0, n - 1, virt - (cols - n));
        const double gridHi = std::min (22000.0, fs * 0.49);
        const int row = juce::jlimit (0, kDispBins - 1, (int) std::lround ((kDispBins - 1) * std::log ((double) f / 20.0) / std::log (gridHi / 20.0)));
        float v[3] { kFloorDb, kFloorDb, kFloorDb };
        core.spectrogramValues (lastColPos[(size_t) col], row, v);
        const juce::String t = hzString (f) + "   " + timeString ((double) lastColPos[(size_t) col] / fs) + "   A " + dbString (v[0]) + "  B " + dbString (v[1]) + "  Delta " + dbString (v[2]);
        g.setColour (theme::bg.withAlpha (0.88f));
        g.fillRect (img.getX() + 4, img.getY() + 4, 372, 16);
        g.setColour (theme::text);
        g.setFont (11.0f);
        g.drawText (t, img.getX() + 8, img.getY() + 4, 366, 16, juce::Justification::centredLeft, false);
    }
    g.setColour (theme::text);
    g.setFont (11.0f);
    g.drawText (juce::String ("Spectrogram ") + (kind == 0 ? "A (original)" : kind == 1 ? "B (after plug-in)" : "Delta (B - A, dB)"), img.getX() + 6, img.getBottom() - 16, 220, 14, juce::Justification::left, false);
}

// ================================================================== 3D cascade (software projection)
void SpectrumPanel::paintCascade (juce::Graphics& g, juce::Rectangle<int> r, const Snapshot& snap)
{
    auto& core = proc.core();
    g.setColour (theme::bg);
    g.fillRect (r);
    const bool sA = proc.uiBool (key ("a"), true), sB = proc.uiBool (key ("b"), true), sD = proc.uiBool (key ("d"), false);
    const int kind = sD ? 2 : (sA && ! sB ? 0 : 1);
    const juce::String set = kind == 0 ? "A" : (kind == 1 ? "B" : "D");
    const auto ds = readDisplay (proc, set);
    const float pk = autoPeak (snap.spectrum, kind);
    const int slices = 72, points = 180;
    std::vector<float> data;
    std::vector<int64_t> pos;
    core.copySpectrogram (kind, std::min (AnalysisCore::kSpecCols, slices * 4), data, pos);
    const int n = (int) pos.size();
    if (n < 2)
    {
        g.setColour (theme::dim);
        g.drawText ("Waiting for audio...", r, juce::Justification::centred);
        return;
    }
    const int step = std::max (1, n / slices);
    std::vector<int> picks;
    for (int i = n - 1; i >= 0 && (int) picks.size() < slices; i -= step) picks.push_back (i);
    std::reverse (picks.begin(), picks.end());       // oldest first (drawn at the back)
    const int ns = (int) picks.size();

    const float rot = juce::jlimit (0.0f, 1.0f, proc.uiFloat (key ("rot3d"), 0.35f));
    const float elev = juce::jlimit (0.1f, 1.0f, proc.uiFloat (key ("elev3d"), 0.45f));
    const float fMin = fMinHz(), fMax = fMaxHz();
    const double fs = core.sampleRate();
    const double gridHi = std::min (22000.0, fs * 0.49);
    const auto inner = r.reduced (20, 14);
    const float depthX = (float) inner.getWidth() * 0.22f * rot, depthY = (float) inner.getHeight() * 0.5f * elev;
    const float plotW = (float) inner.getWidth() - depthX, plotH = (float) inner.getHeight() - depthY - 10.0f;
    const float hiDb = ColourMap::effectiveMax (ds, pk), loDb = ColourMap::effectiveMin (ds, hiDb);

    std::vector<int> rowOf ((size_t) points);
    for (int i = 0; i < points; ++i)
    {
        const double f = (double) fMin * std::pow ((double) fMax / fMin, (double) i / (points - 1));
        rowOf[(size_t) i] = juce::jlimit (0, kDispBins - 1, (int) std::lround ((kDispBins - 1) * std::log (f / 20.0) / std::log (gridHi / 20.0)));
    }
    g.saveState();
    g.reduceClipRegion (r);
    for (int s = 0; s < ns; ++s)
    {
        const float depth = ns > 1 ? 1.0f - (float) s / (float) (ns - 1) : 0.0f;       // 1 = oldest/back, 0 = newest/front
        const float ox = (float) inner.getX() + depth * depthX;
        const float oy = (float) inner.getBottom() - depth * depthY;
        const float* cd = &data[(size_t) picks[(size_t) s] * kDispBins];
        juce::Path area;
        std::vector<juce::Point<float>> pts ((size_t) points);
        for (int i = 0; i < points; ++i)
        {
            const float db = cd[rowOf[(size_t) i]];
            const float v = juce::jlimit (0.0f, 1.0f, (db - loDb) / (hiDb - loDb));
            pts[(size_t) i] = { ox + plotW * (float) i / (float) (points - 1), oy - v * plotH };
        }
        area.startNewSubPath (pts[0].x, oy);
        for (auto& p : pts) area.lineTo (p);
        area.lineTo (pts.back().x, oy);
        area.closeSubPath();
        g.setColour (theme::bg.interpolatedWith (theme::panel2, 0.4f));
        g.fillPath (area);
        for (int i = 1; i < points; ++i)
        {
            const float db = cd[rowOf[(size_t) i]];
            g.setColour (juce::Colour (ColourMap::colourFor (db, ds, pk)));
            g.drawLine (pts[(size_t) i - 1].x, pts[(size_t) i - 1].y, pts[(size_t) i].x, pts[(size_t) i].y, 1.2f);
        }
    }
    g.restoreState();
    g.setColour (theme::dim);
    g.setFont (10.0f);
    for (float f : { 100.0f, 1000.0f, 10000.0f })
        if (f > fMin && f < fMax)
        {
            const float x = (float) inner.getX() + plotW * std::log (f / fMin) / std::log (fMax / fMin);
            g.drawText (hzString (f), (int) x - 24, inner.getBottom() - 8, 48, 12, juce::Justification::centred, false);
        }
    g.setColour (theme::text);
    g.setFont (11.0f);
    g.drawText (juce::String ("3D cascade ") + (kind == 0 ? "A" : kind == 1 ? "B" : "Delta") + "   (wheel = rotation, shift+wheel = elevation)", r.getX() + 6, r.getY() + 2, 400, 14, juce::Justification::left, false);
    g.setColour (theme::grid);
    g.drawRect (r);
}

// ================================================================== paint & mouse
void SpectrumPanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
    const auto snap = proc.core().getSnapshot();
    if (snap == nullptr) return;
    const auto r = plotArea();
    if (r.getWidth() < 40 || r.getHeight() < 40) return;
    switch (getMode())
    {
        case Spectrum:    paintSpectrum (g, r, *snap); break;
        case Octaves:     paintOctaves (g, r, *snap); break;
        case TransferMag: paintTransfer (g, r, *snap, TransferMag); break;
        case Phase:       paintTransfer (g, r, *snap, Phase); break;
        case GroupDelay:  paintTransfer (g, r, *snap, GroupDelay); break;
        case Coherence:   paintTransfer (g, r, *snap, Coherence); break;
        case SpecA:       paintSpectrogram (g, r, *snap, 0); break;
        case SpecB:       paintSpectrogram (g, r, *snap, 1); break;
        case SpecDelta:   paintSpectrogram (g, r, *snap, 2); break;
        default:          paintCascade (g, r, *snap); break;
    }
}

void SpectrumPanel::mouseMove (const juce::MouseEvent& e)
{
    mx = e.x; my = e.y;
    const int m = getMode();
    if (m >= SpecA && m <= SpecDelta && lastImgRect.contains (mx, my) && ! lastColPos.empty())
    {
        const int n = (int) lastColPos.size();
        const int virt = (int) ((int64_t) (mx - lastImgRect.getX()) * lastColsShown / std::max (1, lastImgRect.getWidth()));
        const int col = juce::jlimit (0, n - 1, virt - (lastColsShown - n));
        proc.setUi ("curT", (juce::int64) lastColPos[(size_t) col]);
        proc.setUi ("curOn", true);
    }
}
void SpectrumPanel::mouseExit (const juce::MouseEvent&) { mx = my = -1; proc.setUi ("curOn", false); }

void SpectrumPanel::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    mx = e.x; my = e.y;
    const int m = getMode();
    if (e.mods.isRightButtonDown() || e.mods.isMiddleButtonDown())
    {
        dragPan = true;
        panX = (float) e.x; panY = (float) e.y;
        pushNav();
        return;
    }
    if (e.mods.isAltDown() && m == Spectrum)
    {
        placeMarker();
        return;
    }
    if (m >= SpecA && m <= SpecDelta && lastImgRect.contains (e.getPosition()) && ! lastColPos.empty())
    {
        const int n = (int) lastColPos.size();
        const int virt = (int) ((int64_t) (e.x - lastImgRect.getX()) * lastColsShown / std::max (1, lastImgRect.getWidth()));
        const int col = juce::jlimit (0, n - 1, virt - (lastColsShown - n));
        regAnchorT = lastColPos[(size_t) col];
        regAnchorF = yToFreq ((float) e.y, lastImgRect);
        dragRegion = true;
        proc.setUi ("regOn", false);
        return;
    }
    if (m == Spectrum && plotArea().contains (e.getPosition()))
    {
        dragSelect = true;
        selF0 = selF1 = xToFreq ((float) e.x);
        selOn = false;
    }
}

void SpectrumPanel::mouseDrag (const juce::MouseEvent& e)
{
    mx = e.x; my = e.y;
    if (dragPan)
    {
        const auto r = plotArea();
        const float dx = (float) e.x - panX, dy = (float) e.y - panY;
        panX = (float) e.x; panY = (float) e.y;
        if (! proc.uiBool (key ("lockh"), false) && r.getWidth() > 0)
            panFrequency (-(double) dx / (double) r.getWidth());
        const auto amp = ampArea();
        if (! proc.uiBool (key ("lockv"), false) && amp.getHeight() > 0 && getMode() == Spectrum)
            panAmplitude ((double) dy / (double) amp.getHeight() * (double) (dbHi() - dbLo()));
        return;
    }
    if (dragSelect)
    {
        selF1 = xToFreq ((float) e.x);
        selOn = std::abs (selF1 - selF0) > 1.0f;
        repaint();
        return;
    }
    if (! dragRegion || lastColPos.empty()) return;
    const int n = (int) lastColPos.size();
    const int ex = juce::jlimit (lastImgRect.getX(), lastImgRect.getRight() - 1, e.x), ey = juce::jlimit (lastImgRect.getY(), lastImgRect.getBottom() - 1, e.y);
    const int virt = (int) ((int64_t) (ex - lastImgRect.getX()) * lastColsShown / std::max (1, lastImgRect.getWidth()));
    const int col = juce::jlimit (0, n - 1, virt - (lastColsShown - n));
    const float f = yToFreq ((float) ey, lastImgRect);
    const int64_t t = lastColPos[(size_t) col];
    proc.setUi ("regT0", (juce::int64) std::min (regAnchorT, t));
    proc.setUi ("regT1", (juce::int64) std::max (regAnchorT, t));
    proc.setUi ("regF0", std::min (regAnchorF, f));
    proc.setUi ("regF1", std::max (regAnchorF, f));
    proc.setUi ("regOn", true);
}

void SpectrumPanel::mouseUp (const juce::MouseEvent& e)
{
    if (dragRegion && std::abs (e.getDistanceFromDragStartX()) < 4 && std::abs (e.getDistanceFromDragStartY()) < 4)
        proc.setUi ("regOn", false);           // a click only clears
    if (dragSelect && std::abs (e.getDistanceFromDragStartX()) < 4)
        selOn = false;
    dragRegion = false;
    dragPan = false;
    dragSelect = false;
}

void SpectrumPanel::mouseDoubleClick (const juce::MouseEvent&)
{
    proc.setUi ("regOn", false);
    resetZoom();
}

void SpectrumPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int m = getMode();
    if (m == Cascade3D)
    {
        if (e.mods.isShiftDown()) proc.setUi (key ("elev3d"), (double) juce::jlimit (0.1f, 1.0f, proc.uiFloat (key ("elev3d"), 0.45f) + w.deltaY * 0.3f));
        else proc.setUi (key ("rot3d"), (double) juce::jlimit (0.0f, 1.0f, proc.uiFloat (key ("rot3d"), 0.35f) + w.deltaY * 0.3f));
        return;
    }

    const bool precise = e.mods.isCtrlDown() || e.mods.isCommandDown();
    const double speed = precise ? 0.28 : 1.0;

    if (std::abs (w.deltaX) > std::abs (w.deltaY) && ! proc.uiBool (key ("lockh"), false))
    {
        pushNav();
        panFrequency ((double) w.deltaX * 0.35);
        return;
    }

    // Shift + wheel: frequency. Plain wheel: amplitude on the spectrum, frequency on the other views.
    if (e.mods.isShiftDown() || m != Spectrum)
    {
        if (m >= SpecA && m <= SpecDelta && ! e.mods.isShiftDown())
        {
            // spectrogram wheel still zooms frequency, as before, unless Shift asks for time
        }
        if (e.mods.isShiftDown() && (m >= SpecA && m <= SpecDelta))
        {
            const double f = std::exp (-(double) w.deltaY * speed);
            proc.setUi (key ("sgcols"), juce::jlimit (60, AnalysisCore::kSpecCols, (int) std::lround (proc.uiInt (key ("sgcols"), 600) * f)));
            return;
        }
        if (e.mods.isShiftDown() && m != Spectrum && m < SpecA)
        {
            const double f = std::exp (-(double) w.deltaY * speed);
            proc.setUi (key ("tfrange"), (double) juce::jlimit (3.0, 120.0, proc.uiFloat (key ("tfrange"), 24.0f) * f));
            return;
        }
        const float anchorX = (m >= SpecA && m <= SpecDelta) ? (float) plotArea().getX() + (float) plotArea().getWidth() * (1.0f - (float) (e.y - plotArea().getY()) / (float) std::max (1, plotArea().getHeight()))
                                                            : (float) e.x;
        zoomFrequency (std::exp (-(double) w.deltaY * 1.2 * speed), anchorX);
        return;
    }

    if (e.mods.isAltDown())
    {
        pushNav();
        panAmplitude (-(double) w.deltaY * (double) (dbHi() - dbLo()) * 0.15);
        return;
    }
    zoomAmplitude (std::exp (-(double) w.deltaY * 1.1 * speed), (float) e.y);
}

bool SpectrumPanel::keyPressed (const juce::KeyPress& k)
{
    const auto hit = [&] (const char* id, const char* def)
    {
        return k.getTextCharacter() != 0 && juce::String::charToString (k.getTextCharacter()).equalsIgnoreCase (shortcut (id, def));
    };
    if (k == juce::KeyPress::escapeKey) { selOn = false; proc.setUi ("regOn", false); repaint(); return true; }
    if (k == juce::KeyPress::leftKey)  { pushNav(); panFrequency (-0.08); return true; }
    if (k == juce::KeyPress::rightKey) { pushNav(); panFrequency (0.08); return true; }
    if (k == juce::KeyPress::upKey)    { pushNav(); panAmplitude (0.08 * (dbHi() - dbLo())); return true; }
    if (k == juce::KeyPress::downKey)  { pushNav(); panAmplitude (-0.08 * (dbHi() - dbLo())); return true; }
    if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'z')
    {
        if (k.getModifiers().isShiftDown()) redoNav(); else undoNav();
        return true;
    }
    if (hit ("sc_in", "+") || k.getTextCharacter() == '=') { zoomFrequency (0.5, (float) plotArea().getCentreX()); return true; }
    if (hit ("sc_out", "-")) { zoomFrequency (2.0, (float) plotArea().getCentreX()); return true; }
    if (hit ("sc_fit", "f")) { fitAll(); return true; }
    if (hit ("sc_sel", "z")) { zoomToSelection(); return true; }
    return false;
}

// ================================================================== navigation
SpectrumPanel::NavState SpectrumPanel::captureNav() const
{
    return { fMinHz(), fMaxHz(), dbLo(), dbHi(), proc.uiBool (key ("dbfixed"), false), logScale() };
}

void SpectrumPanel::pushNav()
{
    undoStack.push_back (captureNav());
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void SpectrumPanel::clampFrequency (double& f0, double& f1) const
{
    const double fs = proc.core().sampleRate();
    const double ny = fs * 0.49;
    if (f1 < f0) std::swap (f0, f1);
    f0 = juce::jlimit (5.0, ny - 20.0, f0);
    f1 = juce::jlimit (f0 + (logScale() ? f0 * 0.05 : 20.0), ny, f1);
}

void SpectrumPanel::applyRange (float f0, float f1, float d0, float d1, bool fixedDb)
{
    double a = f0, b = f1;
    clampFrequency (a, b);
    proc.setUi (key ("fmin"), a);
    proc.setUi (key ("fmax"), b);
    proc.setUi (key ("dblo"), (double) d0);
    proc.setUi (key ("dbhi"), (double) std::max (d1, d0 + 1.0f));
    proc.setUi (key ("dbfixed"), fixedDb);
    syncRangeEditors();
    repaint();
}

void SpectrumPanel::zoomFrequency (double factor, float anchorX)
{
    if (proc.uiBool (key ("lockh"), false)) return;
    pushNav();
    const auto r = plotArea();
    const double frac = juce::jlimit (0.0, 1.0, (double) (anchorX - (float) r.getX()) / (double) std::max (1, r.getWidth()));
    double f0 = fMinHz(), f1 = fMaxHz();
    if (logScale())
    {
        const double lo = std::log (f0), hi = std::log (f1);
        const double anchor = lo + (hi - lo) * frac;
        const double span = juce::jlimit (std::log (1.05), std::log (proc.core().sampleRate() * 0.49 / 5.0), (hi - lo) * factor);
        f0 = std::exp (anchor - span * frac);
        f1 = std::exp (anchor - span * frac + span);
    }
    else
    {
        const double anchor = f0 + (f1 - f0) * frac;
        const double span = (f1 - f0) * factor;
        f0 = anchor - span * frac;
        f1 = f0 + span;
    }
    clampFrequency (f0, f1);
    proc.setUi (key ("fmin"), f0);
    proc.setUi (key ("fmax"), f1);
    syncRangeEditors();
    repaint();
}

void SpectrumPanel::zoomAmplitude (double factor, float anchorY)
{
    if (proc.uiBool (key ("lockv"), false) || getMode() != Spectrum) return;
    pushNav();
    const auto r = ampArea();
    const float hi = dbHi(), lo = dbLo();
    const float frac = juce::jlimit (0.0f, 1.0f, ((float) r.getBottom() - anchorY) / (float) std::max (1, r.getHeight()));
    const float anchor = lo + frac * (hi - lo);
    const float range = juce::jlimit (3.0f, 200.0f, (hi - lo) * (float) factor);
    const float nlo = anchor - frac * range;
    applyRange (fMinHz(), fMaxHz(), nlo, nlo + range, true);
}

void SpectrumPanel::panFrequency (double fraction)
{
    if (proc.uiBool (key ("lockh"), false)) return;
    double f0 = fMinHz(), f1 = fMaxHz();
    if (logScale())
    {
        const double span = std::log (f1 / f0);
        f0 *= std::exp (span * fraction);
        f1 *= std::exp (span * fraction);
    }
    else
    {
        const double span = f1 - f0;
        f0 += span * fraction;
        f1 += span * fraction;
    }
    clampFrequency (f0, f1);
    proc.setUi (key ("fmin"), f0);
    proc.setUi (key ("fmax"), f1);
    syncRangeEditors();
    repaint();
}

void SpectrumPanel::panAmplitude (double db)
{
    if (proc.uiBool (key ("lockv"), false) || getMode() != Spectrum) return;
    applyRange (fMinHz(), fMaxHz(), dbLo() + (float) db, dbHi() + (float) db, true);
}

void SpectrumPanel::fitAll()
{
    pushNav();
    const double fs = proc.core().sampleRate();
    applyRange (20.0f, (float) std::min (20000.0, fs * 0.49), -110.0f, 0.0f, false);
    proc.setUi (key ("dbfixed"), false);
}

void SpectrumPanel::resetZoom()
{
    fitAll();
    selOn = false;
}

void SpectrumPanel::zoomToSelection()
{
    if (! selOn) return;
    pushNav();
    applyRange (selectionLo(), selectionHi(), dbLo(), dbHi(), proc.uiBool (key ("dbfixed"), false));
    selOn = false;
}

void SpectrumPanel::fitSelection()
{
    zoomToSelection();
    autoScale();
}

void SpectrumPanel::autoScale()
{
    const auto snap = proc.core().getSnapshot();
    if (snap == nullptr || snap->spectrum == nullptr) { fitAll(); return; }
    pushNav();
    const bool sA = proc.uiBool (key ("a"), true), sB = proc.uiBool (key ("b"), true);
    float hi = -200.0f, lo = 0.0f;
    const double binHz = snap->spectrum->binHz;
    const auto consider = [&] (const std::vector<float>& db)
    {
        for (int k = 1; k < (int) db.size(); ++k)
        {
            const float f = (float) (k * binHz);
            if (f < fMinHz() || f > fMaxHz()) continue;
            hi = std::max (hi, db[(size_t) k]);
            if (db[(size_t) k] > -140.0f) lo = std::min (lo, db[(size_t) k]);
        }
    };
    if (sA || ! sB) consider (snap->spectrum->dbA);
    if (sB) consider (snap->spectrum->dbB);
    if (hi < lo + 6.0f) { hi = 0.0f; lo = -110.0f; }
    applyRange (fMinHz(), fMaxHz(), lo - 6.0f, hi + 6.0f, true);
}

void SpectrumPanel::undoNav()
{
    if (undoStack.empty()) return;
    redoStack.push_back (captureNav());
    const auto s = undoStack.back();
    undoStack.pop_back();
    proc.setUi (key ("log"), s.log);
    applyRange (s.fmin, s.fmax, s.dblo, s.dbhi, s.fixed);
}

void SpectrumPanel::redoNav()
{
    if (redoStack.empty()) return;
    undoStack.push_back (captureNav());
    const auto s = redoStack.back();
    redoStack.pop_back();
    proc.setUi (key ("log"), s.log);
    applyRange (s.fmin, s.fmax, s.dblo, s.dbhi, s.fixed);
}

void SpectrumPanel::saveView (int slot)
{
    const auto s = captureNav();
    const juce::String p = key ("view" + juce::String (slot) + "_");
    proc.setUi (p + "fmin", (double) s.fmin);
    proc.setUi (p + "fmax", (double) s.fmax);
    proc.setUi (p + "dblo", (double) s.dblo);
    proc.setUi (p + "dbhi", (double) s.dbhi);
    proc.setUi (p + "fixed", s.fixed);
    proc.setUi (p + "log", s.log);
    proc.setUi (p + "ok", true);
}

void SpectrumPanel::recallView (int slot)
{
    const juce::String p = key ("view" + juce::String (slot) + "_");
    if (! proc.uiBool (p + "ok", false)) return;
    pushNav();
    proc.setUi (key ("log"), proc.uiBool (p + "log", true));
    applyRange (proc.uiFloat (p + "fmin", 20.0f), proc.uiFloat (p + "fmax", 20000.0f),
                proc.uiFloat (p + "dblo", -110.0f), proc.uiFloat (p + "dbhi", 0.0f),
                proc.uiBool (p + "fixed", false));
}

void SpectrumPanel::placeMarker()
{
    const auto r = ampArea();
    if (! r.contains (mx, my) || getMode() != Spectrum) return;
    const float f = xToFreq ((float) mx);
    const float db = yToDb ((float) my, r);
    auto marks = proc.uiString (key ("marks"), {});
    juce::StringArray parts;
    parts.addTokens (marks, ";", "");
    parts.removeEmptyStrings();
    if (parts.size() >= 8) parts.remove (0);
    parts.add (juce::String (f, 2) + ":" + juce::String (db, 2));
    proc.setUi (key ("marks"), parts.joinIntoString (";"));
    repaint();
}

juce::String SpectrumPanel::shortcut (const char* id, const char* def) const
{
    return proc.uiString (id, def);
}

void SpectrumPanel::syncRangeEditors()
{
    fMinEdit.setText (juce::String (fMinHz(), 1), juce::dontSendNotification);
    fMaxEdit.setText (juce::String (fMaxHz(), 1), juce::dontSendNotification);
    dbMinEdit.setText (juce::String (dbLo(), 1), juce::dontSendNotification);
    dbMaxEdit.setText (juce::String (dbHi(), 1), juce::dontSendNotification);
    gridEdit.setText (juce::String (juce::jlimit (1, 3, proc.uiInt (key ("grid"), 2))), juce::dontSendNotification);
}
} // namespace chouan
