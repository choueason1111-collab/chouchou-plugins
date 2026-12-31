#include "Views.h"
#include "WaveDetail.h"
#include <cstdio>

namespace chouan
{
static const char* kChanNames[] = { "L", "R", "M", "S" };

WavePanel::WavePanel (Proc& p)
    : proc (p),
      follow (p, "wv_follow", "Follow", false, [this]
      {
          if (! this->follow.getToggleState())
              proc.setUi ("wv_end", (juce::int64) vp.t1);       // keep the view where it is
      }),
      dbScale (p, "wv_db", "dB", false),
      stack (p, "wv_stack", "Stacked", false),
      showA (p, "wv_a", "A", true),
      showB (p, "wv_b", "B", true),
      showRaw (p, "wv_raw", "Delta raw", true),
      showAl (p, "wv_al", "Delta aligned", false),
      showClip (p, "wv_clip", "Clip", true),
      showTrans (p, "wv_tr", "Transients", false),
      showSil (p, "wv_sil", "Silence", false),
      showZcr (p, "wv_zcr", "ZCR", false),
      showHf (p, "wv_hf", "HF", false, [this]
      {
          if (proc.uiBool ("wv_hf", false)) fitHf();
      }),
      chan (p, "wv_chan", { "L", "R", "M", "S", "L / R" }, 0, 4),
      fader (p, "wv_fader", { "Post-fader", "Pre-fader" }, 0, 0),
      hfCut (p, "wv_hfc", { "HF > 1 kHz", "HF > 2 kHz", "HF > 4 kHz", "HF > 8 kHz" }, 0, 2, [this]
      {
          if (proc.uiBool ("wv_hf", false)) fitHf();
      })
{
    for (auto* c : std::initializer_list<juce::Component*> { &follow, &dbScale, &stack, &showA, &showB, &showRaw, &showAl, &showClip,
                                                             &showTrans, &showSil, &showZcr, &showHf, &chan, &fader, &hfCut,
                                                             &zoomIn, &zoomOut, &vIn, &vOut, &vReset, &fit, &clearSel, &loopSel,
                                                             &hfFit, &hfIn, &hfOut })
        addAndMakeVisible (*c);

    for (auto* b : { &zoomIn, &zoomOut, &vIn, &vOut, &vReset, &fit, &clearSel, &loopSel, &hfFit, &hfIn, &hfOut })
    {
        b->setColour (juce::TextButton::buttonColourId, theme::panel2);
        b->setColour (juce::TextButton::textColourOffId, theme::text);
    }
    showA.setColour (juce::TextButton::buttonOnColourId, theme::colourA (proc).darker (0.4f));
    showB.setColour (juce::TextButton::buttonOnColourId, theme::colourB (proc).darker (0.4f));
    showRaw.setColour (juce::TextButton::buttonOnColourId, theme::raw.darker (0.4f));
    showAl.setColour (juce::TextButton::buttonOnColourId, theme::aligned.darker (0.4f));

    zoomIn.onClick = [this] { zoom (0.5); };
    zoomOut.onClick = [this] { zoom (2.0); };
    vIn.onClick = [this] { zoomVertical (2.0); };
    vOut.onClick = [this] { zoomVertical (0.5); };
    vReset.onClick = [this] { resetVertical(); };
    fader.setTooltip ("Post-fader: the waveform shows A and B after the A / B Trim and polarity (what is analysed).\nPre-fader: the same signals before the Trim and polarity, as they enter the plug-in.");
    vIn.setTooltip ("Vertical zoom in (also: Cmd/Alt + wheel, or wheel / drag on the amplitude axis)");
    vOut.setTooltip ("Vertical zoom out");
    vReset.setTooltip ("Vertical zoom back to full scale (also: double-click the amplitude axis)");
    follow.setTooltip ("Follow the playhead. Leave this off to keep the waveform where you placed it.");
    showHf.setTooltip ("Adds a display-only high-frequency lane under the waveform.\nThe stored samples stay unchanged. The lane uses a zero-phase high-pass so a peak stays at its measured time.");
    hfCut.setTooltip ("Cutoff of the display high-pass. This filter is not applied to the measurement.");
    hfFit.setTooltip ("Scale the HF lane so the visible high-frequency peak fills the lane. The axis still shows the true filtered level.");
    hfIn.setTooltip ("Magnify the HF lane");
    hfOut.setTooltip ("Reduce the HF lane magnification");
    hfFit.onClick = [this] { fitHf(); };
    hfIn.onClick = [this] { proc.setUi ("wv_hfz", juce::jlimit (0.25, 1.0e6, hfGain() * 2.0)); };
    hfOut.onClick = [this] { proc.setUi ("wv_hfz", juce::jlimit (0.25, 1.0e6, hfGain() * 0.5)); };
    fit.onClick = [this] { fitAll(); };
    clearSel.onClick = [this] { clearSelection(); };
    loopSel.onClick = [this]
    {
        const auto s = proc.core().getSnapshot();
        if (s != nullptr && s->loopValid && s->loopEnd > s->loopStart) setSelection (s->loopStart, s->loopEnd);
    };
    hfCut.setVisible (false);
    hfFit.setVisible (false);
    hfIn.setVisible (false);
    hfOut.setVisible (false);
    setOpaque (true);
    startTimerHz (30);
}

WavePanel::~WavePanel() = default;

void WavePanel::syncControls()
{
    for (auto* t : { &follow, &dbScale, &stack, &showA, &showB, &showRaw, &showAl, &showClip, &showTrans, &showSil, &showZcr, &showHf }) t->sync();
    chan.sync();
    fader.sync();
    hfCut.sync();
    const bool hf = proc.uiBool ("wv_hf", false);
    const bool layoutChanged = hfCut.isVisible() != hf;
    hfCut.setVisible (hf);
    hfFit.setVisible (hf);
    hfIn.setVisible (hf);
    hfOut.setVisible (hf);
    if (layoutChanged) resized();
}

int64_t WavePanel::playhead() const { return wasFrozen ? frozenPos : proc.core().writePosition(); }

bool WavePanel::followOn() const { return proc.uiBool ("wv_follow", false); }

static constexpr int kRuler = 20, kAxis = 62;
static constexpr double kVertMin = 0.25, kVertMax = 1.0e6;

void WavePanel::resized()
{
    // two-row (wrapping) toolbar
    int x = 3, y = 3;
    const int h = 22;
    const int w = getWidth();
    const auto place = [&] (juce::Component& c, int cw)
    {
        if (x + cw > w - 3 && x > 3) { x = 3; y += h + 2; }
        c.setBounds (x, y, cw, h);
        x += cw + 3;
    };
    place (zoomOut, 28); place (zoomIn, 28); place (vOut, 30); place (vIn, 30); place (vReset, 30); place (fit, 36); place (follow, 56); place (chan, 64); place (fader, 96);
    place (dbScale, 34); place (stack, 62); place (showA, 30); place (showB, 30); place (showRaw, 78); place (showAl, 96);
    place (showClip, 44); place (showTrans, 76); place (showSil, 58); place (showZcr, 44); place (showHf, 36);
    if (proc.uiBool ("wv_hf", false))
    {
        place (hfCut, 96); place (hfFit, 52); place (hfOut, 36); place (hfIn, 36);
    }
    place (clearSel, 90); place (loopSel, 96);
    toolbarH = y + h + 4;
}

juce::Rectangle<int> WavePanel::plotArea() const
{
    return getLocalBounds().withTrimmedTop (toolbarH + kRuler).withTrimmedLeft (kAxis).withTrimmedBottom (16).withTrimmedRight (4);
}
juce::Rectangle<int> WavePanel::rulerArea() const
{
    return getLocalBounds().withTrimmedTop (toolbarH).withTrimmedLeft (kAxis).withTrimmedRight (4).withHeight (kRuler);
}

bool WavePanel::getSelection (int64_t& a, int64_t& b) const
{
    if (! proc.uiBool ("selOn", false)) return false;
    a = proc.uiInt64 ("selIn", 0);
    b = proc.uiInt64 ("selOut", 0);
    WaveViewport::orderSegment (a, b);
    return b > a;
}

void WavePanel::setSelection (int64_t a, int64_t b)
{
    WaveViewport::orderSegment (a, b);
    proc.setUi ("selIn", (juce::int64) a);
    proc.setUi ("selOut", (juce::int64) b);
    proc.setUi ("selOn", true);
}

void WavePanel::clearSelection() { proc.setUi ("selOn", false); }

void WavePanel::computeTarget()
{
    auto& core = proc.core();
    const bool frozen = core.isFrozen();
    if (frozen && ! wasFrozen) frozenPos = core.writePosition();
    wasFrozen = frozen;

    const double fs = core.sampleRate();
    const double minSpanSec = fs > 0.0 ? (double) WaveViewport::kMinSpan / fs : 0.0005;
    const int64_t span = juce::jlimit<int64_t> (WaveViewport::kMinSpan, WaveViewport::kMaxSpan,
                                                (int64_t) std::llround (juce::jlimit (minSpanSec, 600.0, (double) proc.uiFloat ("wv_span", 8.0f)) * fs));
    const int64_t wp = playhead();
    const bool follows = followOn();
    int64_t end = wp;
    if (! follows)
    {
        // A missing end must freeze the current view. Falling back to the playhead
        // would keep scrolling even though Follow is off.
        if (! proc.uiHas ("wv_end"))
            proc.setUi ("wv_end", (juce::int64) wp);
        end = proc.uiInt64 ("wv_end", wp);
    }
    tvp.set (end - span, end);
    tvp.setWidth ((float) juce::jmax (1, plotArea().getWidth()));
}

void WavePanel::refreshViewport()
{
    computeTarget();
    vp = tvp;
    logSpan = std::log ((double) tvp.span());
    dispEnd = (double) tvp.t1;
    lastTSpan = (double) tvp.span(); lastTEnd = (double) tvp.t1;
    lastFollow = followOn();
    dispLogV = std::log (targetVerticalGain()); vVel = 0.0;
    dispInit = true; animating = false; anchorMode = false; spanVel = endVel = 0.0;
}

// critically damped spring (ease-in / ease-out, velocity survives re-targeting, e.g. repeated wheel events)
static void smoothDamp (double& cur, double target, double& vel, double smoothTime, double dt)
{
    const double omega = 2.0 / smoothTime, x = omega * dt;
    const double e = 1.0 / (1.0 + x + 0.48 * x * x + 0.235 * x * x * x);
    const double change = cur - target;
    const double temp = (vel + omega * change) * dt;
    vel = (vel - omega * temp) * e;
    cur = target + (change + temp) * e;
}

// Zoom / scroll glide: the span relaxes exponentially in the log domain (constant zoom speed), and the time under the
// zoom anchor stays put on screen. In follow mode the right edge simply stays on the playhead.
void WavePanel::advanceView (double dt)
{
    computeTarget();
    const double tSpan = (double) tvp.span(), tEnd = (double) tvp.t1;
    const bool follows = followOn();
    if (! dispInit || follows != lastFollow || dt <= 0.0 || dt > 0.5
        || std::abs (std::log (tSpan / std::max (1.0, lastTSpan))) > 8.0)
    {
        refreshViewport();
        return;
    }
    const double dSpan = std::exp (logSpan);
    const bool changed = std::abs (tSpan - lastTSpan) > 0.5 || (! follows && std::abs (tEnd - lastTEnd) > 0.5);
    if (changed && ! follows)
    {
        const double L = dispEnd - dSpan, Lt = tEnd - tSpan;
        anchorMode = false;
        if (std::abs (dSpan - tSpan) > 1.0e-3 * dSpan)
        {
            const double f = (Lt - L) / (dSpan - tSpan);              // the point that does not move on screen
            if (std::isfinite (f) && std::abs (f) <= 50.0) { anchorFrac = f; anchorTime = L + f * dSpan; anchorMode = true; }
        }
    }
    lastTSpan = tSpan; lastTEnd = tEnd;

    constexpr double kGlide = 0.16;                                 // seconds
    smoothDamp (logSpan, std::log (tSpan), spanVel, kGlide, dt);
    bool done = std::abs (std::log (tSpan) - logSpan) < 2.0e-4 && std::abs (spanVel) < 2.0e-3;
    if (follows)
    {
        dispEnd = tEnd;
    }
    else if (anchorMode)
    {
        const double S = std::exp (logSpan);
        dispEnd = anchorTime - anchorFrac * S + S;
        if (done) { logSpan = std::log (tSpan); dispEnd = tEnd; anchorMode = false; spanVel = endVel = 0.0; }
    }
    else
    {
        smoothDamp (dispEnd, tEnd, endVel, kGlide, dt);
        done = done && std::abs (tEnd - dispEnd) < 0.05 && std::abs (endVel) < 1.0;
        if (done) { dispEnd = tEnd; endVel = 0.0; }
    }
    if (done) { logSpan = std::log (tSpan); spanVel = 0.0; }
    {
        const double tv = std::log (targetVerticalGain());
        smoothDamp (dispLogV, tv, vVel, 0.12, dt);
        const bool vDone = std::abs (tv - dispLogV) < 1.0e-3 && std::abs (vVel) < 1.0e-2;
        if (vDone) { dispLogV = tv; vVel = 0.0; }
        done = done && vDone;
    }
    animating = ! done;
    const double S = std::exp (logSpan);
    vp.setPrecise (dispEnd - S, dispEnd);
    vp.setWidth (tvp.width);
}

double WavePanel::targetVerticalGain() const { return juce::jlimit (kVertMin, kVertMax, (double) proc.uiFloat ("wv_vz", 1.0f)); }

double WavePanel::hfGain() const { return juce::jlimit (kVertMin, kVertMax, (double) proc.uiFloat ("wv_hfz", 1.0f)); }

void WavePanel::zoomVertical (double factor)
{
    proc.setUi ("wv_vz", juce::jlimit (kVertMin, kVertMax, targetVerticalGain() * factor));
}

void WavePanel::resetVertical() { proc.setUi ("wv_vz", 1.0); }

float WavePanel::mapAmplitude (float v, double gain, bool dbScale)
{
    const float x = v * (float) gain;
    if (! dbScale) return juce::jlimit (-8.0f, 8.0f, x);
    const float a = std::abs (x);
    const float d = a <= 1.0e-6f ? -120.0f : 20.0f * std::log10 (a);
    const float m = juce::jlimit (0.0f, 1.0f, (d + 60.0f) / 60.0f);
    return x < 0.0f ? -m : m;
}

std::vector<WavePanel::Tick> WavePanel::rulerTicks (const WaveViewport& v, double fs, int widthPx)
{
    std::vector<Tick> out;
    if (fs <= 0.0 || widthPx <= 0) return out;
    const double left = v.left(), spanSamples = v.spanD();
    const double spanSec = spanSamples / fs;
    double step = 600.0;
    {
        const double want = spanSec / juce::jmax (1.0, (double) widthPx / 90.0);
        bool found = false;
        for (int e = -6; e <= 2 && ! found; ++e)
            for (double m : { 1.0, 2.0, 5.0 })
                if (m * std::pow (10.0, e) >= want) { step = m * std::pow (10.0, e); found = true; break; }
        if (! found || step > 100.0)
            for (double s2 : { 120.0, 300.0, 600.0 }) if (s2 >= want) { step = s2; break; }
    }
    const int decimals = juce::jmax (3, (int) std::ceil (-std::log10 (step) - 1.0e-9));
    const double t0 = left / fs, t1 = (left + spanSamples) / fs;
    const auto k0 = (juce::int64) std::ceil (t0 / step - 1.0e-9), k1 = (juce::int64) std::floor (t1 / step + 1.0e-9);
    for (juce::int64 k = k0; k <= k1 && (int) out.size() < 400; ++k)
    {
        const double t = (double) k * step;
        out.push_back ({ t, v.timeToXd (t * fs), timeStringN (t, decimals) });
    }
    return out;
}

void WavePanel::zoom (double factor)
{
    computeTarget();
    const bool follows = followOn();
    tvp.zoom (factor, follows ? tvp.width : tvp.width * 0.5f);
    proc.setUi ("wv_span", (double) tvp.span() / proc.core().sampleRate());
    if (! follows) proc.setUi ("wv_end", (juce::int64) tvp.t1);
}

void WavePanel::fitAll()
{
    auto& core = proc.core();
    const double fs = core.sampleRate();
    const int64_t wp = playhead();
    int64_t first = wp;
    PeakPyramid::Result r;
    const int64_t back = (int64_t) (600.0 * fs);
    core.queryWave (gA, chL, wp - back, wp, 256, r, false);
    for (size_t i = 0; i < r.valid.size(); ++i)
        if (r.valid[i]) { first = wp - back + (int64_t) ((double) i * (double) back / 256.0); break; }
    first = std::min (first, wp - (int64_t) (0.05 * fs));
    proc.setUi ("wv_span", (double) (wp - first) / fs);
    if (! followOn())
        proc.setUi ("wv_end", (juce::int64) wp);     // Fit never turns Follow on
}

static juce::String amplitudeText (double v, int dec)
{
    if (v != 0.0 && std::abs (v) < 1.0e-3)
    {
        char buf[32];
        std::snprintf (buf, sizeof (buf), "%.3g", v);
        return juce::String (buf);
    }
    auto txt = juce::String (v, dec).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
    return txt.isEmpty() ? juce::String ("0") : txt;
}

void WavePanel::fitHf()
{
    refreshViewport();
    auto& core = proc.core();
    const double fs = core.sampleRate();
    const double fc = WaveDetail::cutoffHz (proc.uiInt ("wv_hfc", 2));
    const int64_t t0 = vp.t0, t1 = std::max (vp.t1, vp.t0 + 1);
    const int64_t nVis = t1 - t0;
    if (fs <= 0.0 || nVis <= 0 || nVis > WaveDetail::kMaxSamples) return;

    const int margin = WaveDetail::marginSamples (fs, fc);
    const int64_t c0 = t0 - margin;
    const int n = (int) (nVis + 2 * margin);
    const int qOff = preFader() ? kPreOffset : 0;
    const int mode = proc.uiInt ("wv_chan", 4);
    std::vector<int> chans;
    if (mode == 4) chans = { chL, chR }; else chans = { juce::jlimit (0, 3, mode) };
    const bool sA = proc.uiBool ("wv_a", true), sB = proc.uiBool ("wv_b", true);
    const bool sRaw = proc.uiBool ("wv_raw", true), sAl = proc.uiBool ("wv_al", false);

    double peak = 0.0;
    std::vector<float> samples;
    std::vector<uint8_t> valid;
    const auto consider = [&] (int group, int ch)
    {
        core.copyWave (group + qOff, ch, c0, n, samples, valid);
        WaveDetail::highpassZeroPhase (samples, valid, fs, fc);
        for (int64_t p = t0; p < t1; ++p)
        {
            const int i = (int) (p - c0);
            if (i < 0 || i >= n || valid[(size_t) i] == 0) continue;
            peak = std::max (peak, (double) std::abs (samples[(size_t) i]));
        }
    };
    for (int ch : chans)
    {
        if (sA) consider (gA, ch);
        if (sB) consider (gB, ch);
        if (sRaw) consider (gRaw, ch);
        if (sAl) consider (gAl, ch);
    }
    const double gain = peak > 1.0e-12 ? juce::jlimit (kVertMin, kVertMax, 0.9 / peak) : 1.0;
    proc.setUi ("wv_hfz", gain);
}

// ------------------------------------------------------------------ painting
void WavePanel::drawLane (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& label,
                          const std::vector<std::array<int, 4>>& traces, int stream, const std::vector<Event>& ev,
                          const std::vector<ZcrFrame>& zcr, double fs, bool hfDetail, double hfCutoffHz)
{
    const bool db = proc.uiBool ("wv_db", false);
    auto& core = proc.core();
    g.setColour (theme::panel);
    g.fillRect (r);
    g.saveState();
    g.reduceClipRegion (r);

    const float cy = (float) r.getCentreY();
    const float hh = (float) r.getHeight() * 0.5f - 3.0f;
    const double vz = hfDetail ? hfGain() : verticalGain();
    const int qOff = preFader() ? kPreOffset : 0;           // pre-fader: query the copy taken before trim / polarity
    const auto mapM = [db, vz] (float v) -> float { return mapAmplitude (v, vz, db); };
    const auto mapY = [&] (float v) { return cy - mapM (v) * hh; };

    // amplitude grid
    g.setFont (10.0f);
    std::vector<std::pair<int, juce::String>> axisLabels;      // drawn after the clip is released (they sit left of the lane)
    const auto gridLine = [&] (float m, const juce::String& txt)
    {
        const float y = cy - m * hh;
        g.setColour (m == 0.0f ? theme::gridHi : theme::grid);
        g.drawHorizontalLine ((int) y, (float) r.getX(), (float) r.getRight());
        axisLabels.emplace_back ((int) y, txt);
    };
    if (! db)
    {
        // linear: "nice" amplitude lines, as dense as the zoom allows (>= 26 px apart)
        const double pxPerAmp = (double) hh * vz;
        double step = 10.0;
        for (int e = -6; e <= 1; ++e)
        {
            bool found = false;
            for (double m : { 1.0, 2.0, 5.0 })
                if (m * std::pow (10.0, e) * pxPerAmp >= 26.0) { step = m * std::pow (10.0, e); found = true; break; }
            if (found) break;
        }
        // A short lane can make the 26 px step larger than the visible amplitude. Keep at least
        // one true-level line inside the lane so the scale stays readable.
        const double edgeAmp = 1.0 / std::max (vz, 1.0e-12);
        while (step > edgeAmp * 0.5 && step > 1.0e-15) step *= 0.5;
        int dec = 2;
        for (double s = 0.1; step < s * 0.999 && dec < 12; s *= 0.1) ++dec;
        gridLine (0.0f, "0");
        for (int k = 1; (double) k * step * vz <= 8.0 && k < 400; ++k)
        {
            const float m = (float) ((double) k * step * vz);
            if (m > 1.06f) break;
            const auto txt = amplitudeText ((double) k * step, dec);
            gridLine (m, txt); gridLine (-m, "-" + txt);
        }
        gridLine (1.0f, amplitudeText (edgeAmp, std::max (dec, 3)));
        gridLine (-1.0f, "-" + amplitudeText (edgeAmp, std::max (dec, 3)));
    }
    else
    {
        // dB: levels are labelled with the TRUE level, the window moves with the vertical gain
        const double gainDb = 20.0 * std::log10 (vz);
        gridLine (0.0f, "-inf");
        const double pxPerDb = (double) hh / 60.0;
        double stepDb = 48.0;
        for (double c : { 3.0, 6.0, 12.0, 24.0 }) if (c * pxPerDb >= 22.0) { stepDb = c; break; }
        for (int k = 0; k < 60; ++k)
        {
            const double lvl = -(double) k * stepDb;
            const float m = (float) ((lvl + gainDb + 60.0) / 60.0);
            if (m <= 0.0f || lvl < -150.0) break;
            if (m > 1.0f) continue;
            const auto txt = juce::String ((int) std::lround (lvl)) + (k == 0 ? " dB" : "");
            gridLine (m, txt); gridLine (-m, txt);
        }
    }

    // Detail first: the real waveform (a line through the actual samples, dots when there is room) is kept as long as
    // possible; the min/max envelope only fades in -- cross-faded, never switched -- when many samples share a pixel.
    const float scale = juce::jmax (1.0f, (float) g.getInternalContext().getPhysicalPixelScaleFactor());
    const float pw = 1.0f / scale;
    const int widthPx = juce::jmax (1, r.getWidth());
    const double sppL = vp.spanD() / (double) widthPx;                       // samples per logical pixel
    constexpr double kDetailFull = 3.0, kDetailEnd = 8.0;
    const float envMix = (float) juce::jlimit (0.0, 1.0, (sppL - kDetailFull) / (kDetailEnd - kDetailFull));
    const float envMixS = envMix * envMix * (3.0f - 2.0f * envMix);          // smoothstep
    const float dotMix = (float) juce::jlimit (0.0, 1.0, (1.0 / sppL - 5.0) / 3.0);
    const int envPix = juce::jmax (1, (int) std::lround ((float) widthPx * scale));
    PeakPyramid::Result res;
    const int64_t visN = std::max<int64_t> (0, vp.t1 - vp.t0);
    if (hfDetail && visN > WaveDetail::kMaxSamples)
    {
        g.restoreState();
        g.setColour (theme::grid);
        g.drawRect (r);
        g.setColour (theme::dim);
        g.setFont (12.0f);
        g.drawText ("HF detail: zoom the time window until it holds at most 1000000 samples", r.reduced (8), juce::Justification::centred);
        return;
    }

    std::vector<float> hfSamp;
    std::vector<uint8_t> hfValid;
    int64_t hfOrigin = 0;
    double hfPeak = 0.0;
    bool hfAny = false;
    const auto loadFiltered = [&] (int group, int ch, int64_t a, int64_t b)
    {
        const int margin = WaveDetail::marginSamples (fs, hfCutoffHz);
        hfOrigin = a - margin;
        const int n = (int) std::max<int64_t> (0, b - a + 2 * (int64_t) margin);
        core.copyWave (group + qOff, ch, hfOrigin, n, hfSamp, hfValid);
        WaveDetail::highpassZeroPhase (hfSamp, hfValid, fs, hfCutoffHz);
    };
    const auto fillFromFiltered = [&] (int64_t a, int64_t b, int numPix)
    {
        res.mn.assign ((size_t) numPix, 0.0f);
        res.mx.assign ((size_t) numPix, 0.0f);
        res.rms.assign ((size_t) numPix, 0.0f);
        res.valid.assign ((size_t) numPix, 0);
        if (numPix <= 0 || b <= a) return;
        for (int px = 0; px < numPix; ++px)
        {
            const int64_t p0 = a + (int64_t) std::floor ((double) (b - a) * px / numPix);
            int64_t p1 = a + (int64_t) std::floor ((double) (b - a) * (px + 1) / numPix);
            if (p1 <= p0) p1 = p0 + 1;
            bool any = false;
            float mn = 0.0f, mx = 0.0f;
            double ss = 0.0;
            int cnt = 0;
            for (int64_t p = p0; p < p1; ++p)
            {
                const int i = (int) (p - hfOrigin);
                if (i < 0 || i >= (int) hfSamp.size() || hfValid[(size_t) i] == 0) continue;
                const float v = hfSamp[(size_t) i];
                if (! any) { mn = mx = v; any = true; }
                else { mn = std::min (mn, v); mx = std::max (mx, v); }
                ss += (double) v * v;
                ++cnt;
                if (p >= vp.t0 && p < vp.t1)
                {
                    hfAny = true;
                    hfPeak = std::max (hfPeak, (double) std::abs (v));
                }
            }
            if (any)
            {
                res.mn[(size_t) px] = mn;
                res.mx[(size_t) px] = mx;
                res.rms[(size_t) px] = (float) std::sqrt (ss / cnt);
                res.valid[(size_t) px] = 1;
            }
        }
    };

    for (auto it = traces.begin(); it != traces.end(); ++it)       // delta first (back), A last (front)
    {
        const int group = (*it)[0], ch = (*it)[1], kind = (*it)[2];
        const juce::Colour col = kind == 0 ? theme::colourA (proc) : kind == 1 ? theme::colourB (proc) : kind == 2 ? theme::raw : theme::aligned;

        if (envMixS > 0.0f)                                                  // envelope layer
        {
            // True signed min/max only — never force ±|peak| or ±rms. Symmetrising around 0
            // would hide polarity / phase (a unipolar pulse would look like a bipolar one).
            if (hfDetail)
            {
                loadFiltered (group, ch, vp.t0, vp.t1);
                fillFromFiltered (vp.t0, vp.t1, envPix);
            }
            else core.queryWave (group + qOff, ch, vp.t0, vp.t1, envPix, res);
            for (int px = 0; px < (int) res.valid.size(); ++px)
            {
                if (! res.valid[(size_t) px]) continue;
                const float mx = res.mx[(size_t) px], mn = res.mn[(size_t) px];
                const float yT = mapY (mx);
                float yB = mapY (mn);
                if (yB - yT < pw) yB = yT + pw;
                const float x = (float) r.getX() + (float) px * pw;
                g.setColour (col.withAlpha (0.72f * envMixS));
                g.fillRect (x, yT, pw, yB - yT);
            }
        }

        if (envMixS < 1.0f)                                                  // detailed layer: every sample, exact position
        {
            const int64_t q0 = (int64_t) std::floor (vp.left()) - 1;
            const int n = (int) juce::jlimit<int64_t> (2, (int64_t) widthPx * 10 + 8, (int64_t) std::ceil (vp.left() + vp.spanD()) + 1 - q0);
            if (hfDetail)
            {
                loadFiltered (group, ch, q0, q0 + n);
                fillFromFiltered (q0, q0 + n, n);                                  // one filtered sample per column
            }
            else core.queryWave (group + qOff, ch, q0, q0 + n, n, res);            // n columns over n samples: one sample per column
            if (! res.valid.empty())
            {
                juce::Path line;
                line.preallocateSpace (3 * n);
                std::vector<juce::Point<float>> pts;
                const bool dots = dotMix > 0.0f;
                if (dots) pts.reserve ((size_t) n);
                bool started = false;
                for (int i = 0; i < n && i < (int) res.valid.size(); ++i)
                {
                    if (! res.valid[(size_t) i]) { started = false; continue; }
                    const float x = (float) r.getX() + vp.timeToX (q0 + i), y = mapY (res.mx[(size_t) i]);
                    if (! started) { line.startNewSubPath (x, y); started = true; } else line.lineTo (x, y);
                    if (dots) pts.push_back ({ x, y });
                }
                g.setColour (col.withAlpha (1.0f - envMixS));
                g.strokePath (line, juce::PathStrokeType (1.4f));
                if (dots)
                {
                    g.setColour (col.withAlpha (dotMix * (1.0f - envMixS)));
                    const float rad = 1.5f + 1.0f * dotMix;
                    for (auto& pt : pts) g.fillEllipse (pt.x - rad, pt.y - rad, 2.0f * rad, 2.0f * rad);
                }
            }
        }
    }

    // detections
    const auto xOf = [this, &r] (int64_t t) { return (float) r.getX() + vp.timeToX (t); };
    for (const auto& e : ev)
    {
        if (stream == 2) break;
        if (stream >= 0 && e.stream != stream) continue;
        const float x0 = xOf (e.start), x1 = std::max (x0 + 1.5f, xOf (e.end));
        const juce::Colour sc = e.stream == 0 ? theme::colourA (proc) : theme::colourB (proc);
        if (e.type == (int) EventType::Clip)
        {
            g.setColour (theme::clip.withAlpha (0.28f));
            g.fillRect (x0 - 1.0f, (float) r.getY(), x1 - x0 + 2.0f, (float) r.getHeight());
            g.setColour (theme::clip);
            g.fillRect (x0 - 1.0f, (float) r.getY(), std::max (3.0f, x1 - x0 + 2.0f), 3.0f);
        }
        else if (e.type == (int) EventType::Transient)
        {
            juce::Path t;
            t.addTriangle (x0 - 4.0f, (float) r.getY() + 3.0f, x0 + 4.0f, (float) r.getY() + 3.0f, x0, (float) r.getY() + 11.0f);
            g.setColour (theme::trans);
            g.fillPath (t);
            g.setColour (theme::trans.withAlpha (0.35f));
            g.drawVerticalLine ((int) x0, (float) r.getY() + 11.0f, (float) r.getBottom());
        }
        else
        {
            g.setColour (theme::silent.withAlpha (0.55f));
            g.fillRect (x0, (float) r.getBottom() - 5.0f, x1 - x0, 4.0f);
            g.setColour (sc.withAlpha (0.8f));
            g.drawHorizontalLine ((int) r.getBottom() - 6, x0, x1);
        }
    }

    if (! zcr.empty() && stream != 2)
    {
        for (int s = 0; s < 2; ++s)
        {
            if (stream >= 0 && s != stream) continue;
            juce::Path zp;
            bool st = false;
            for (const auto& f : zcr)
            {
                const float v = juce::jlimit (0.0f, 1.0f, (s == 0 ? f.zcrA : f.zcrB) / (float) (fs * 0.25));
                const float x = xOf (f.pos), y = (float) r.getBottom() - 2.0f - v * (float) r.getHeight() * 0.35f;
                if (! st) { zp.startNewSubPath (x, y); st = true; } else zp.lineTo (x, y);
            }
            g.setColour ((s == 0 ? theme::colourA (proc) : theme::colourB (proc)).withAlpha (0.85f));
            g.strokePath (zp, juce::PathStrokeType (1.0f));
        }
    }
    g.restoreState();

    g.setFont (10.0f);
    g.setColour (theme::dim);
    for (auto& al : axisLabels)
        g.drawText (al.second, r.getX() - kAxis, al.first - 6, kAxis - 4, 12, juce::Justification::centredRight, false);

    g.setColour (theme::grid);
    g.drawRect (r);
    g.setColour (theme::text.withAlpha (0.8f));
    g.setFont (11.0f);
    juce::String shown = label;
    if (hfDetail)
    {
        shown += "   peak " + juce::String (ampToDb (hfPeak), 1) + " dB";
        if (! hfAny) shown += "   (no raw samples in this window)";
    }
    g.drawText (shown, r.getX() + 4, r.getY() + 2, juce::jmax (40, r.getWidth() - 8), 14, juce::Justification::centredLeft, false);
}

void WavePanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double dt = lastPaintMs > 0.0 ? (now - lastPaintMs) * 0.001 : 0.0;
        lastPaintMs = now;
        if (isShowing()) advanceView (dt); else refreshViewport();     // off-screen renders (tests, exports) are never mid-animation
    }
    auto& core = proc.core();
    const auto snap = core.getSnapshot();
    const double fs = core.sampleRate();
    const auto plot = plotArea();
    const auto ruler = rulerArea();
    if (plot.getWidth() < 20 || plot.getHeight() < 20) return;

    // ruler
    g.setColour (theme::panel2);
    g.fillRect (ruler);
    {
        g.setFont (10.0f);
        for (const auto& tk : rulerTicks (vp, fs, plot.getWidth()))
        {
            const float x = (float) plot.getX() + tk.x;
            g.setColour (theme::grid);
            g.fillRect (x, (float) ruler.getBottom(), 1.0f, (float) (plot.getBottom() - ruler.getBottom()));
            g.setColour (theme::dim);
            g.fillRect (x, (float) ruler.getBottom() - 5.0f, 1.0f, 5.0f);
            g.drawText (tk.label, (int) x + 3, ruler.getY(), 110, ruler.getHeight(), juce::Justification::centredLeft, false);
        }
    }

    // lanes
    const int mode = proc.uiInt ("wv_chan", 4);
    const bool stacked = proc.uiBool ("wv_stack", false);
    const bool sA = proc.uiBool ("wv_a", true), sB = proc.uiBool ("wv_b", true);
    const bool sRaw = proc.uiBool ("wv_raw", true), sAl = proc.uiBool ("wv_al", false);
    std::vector<int> chans;
    if (mode == 4) { chans = { chL, chR }; } else chans = { juce::jlimit (0, 3, mode) };

    struct Lane { juce::String label; std::vector<std::array<int, 4>> traces; int stream; bool hf = false; };
    std::vector<Lane> lanes;
    const bool wantHf = proc.uiBool ("wv_hf", false);
    const double hfHz = WaveDetail::cutoffHz (proc.uiInt ("wv_hfc", 2));
    const juce::String hfTag = "HF display > " + juce::String ((int) std::lround (hfHz)) + " Hz";
    for (int ch : chans)
    {
        const juce::String cn = kChanNames[ch];
        std::vector<std::array<int, 4>> tr;
        if (sRaw) tr.push_back ({ gRaw, ch, 2, 0 });
        if (sAl)  tr.push_back ({ gAl, ch, 3, 0 });
        if (sB)   tr.push_back ({ gB, ch, 1, 0 });
        if (sA)   tr.push_back ({ gA, ch, 0, 0 });
        if (! stacked)
        {
            lanes.push_back ({ cn + "  " + juce::String (sA ? "A " : "") + (sB ? "B " : "") + (sRaw ? "Delta " : "") + (sAl ? "Delta(al) " : ""), tr, -1, false });
        }
        else
        {
            if (sA) lanes.push_back ({ cn + "  A", { { gA, ch, 0, 0 } }, 0, false });
            if (sB) lanes.push_back ({ cn + "  B", { { gB, ch, 1, 0 } }, 1, false });
            std::vector<std::array<int, 4>> dt;
            if (sRaw) dt.push_back ({ gRaw, ch, 2, 0 });
            if (sAl) dt.push_back ({ gAl, ch, 3, 0 });
            if (! dt.empty()) lanes.push_back ({ cn + "  Delta", dt, 2, false });
        }
    }
    if (wantHf)
        for (int ch : chans)
        {
            std::vector<std::array<int, 4>> tr;
            if (sRaw) tr.push_back ({ gRaw, ch, 2, 0 });
            if (sAl)  tr.push_back ({ gAl, ch, 3, 0 });
            if (sB)   tr.push_back ({ gB, ch, 1, 0 });
            if (sA)   tr.push_back ({ gA, ch, 0, 0 });
            if (! tr.empty())
                lanes.push_back ({ juce::String (kChanNames[ch]) + "  " + hfTag, tr, -1, true });
        }

    std::vector<Event> events;
    std::vector<ZcrFrame> zcr;
    {
        const bool wc = proc.uiBool ("wv_clip", true), wt = proc.uiBool ("wv_tr", false), ws = proc.uiBool ("wv_sil", false);
        if (wc || wt || ws)
            for (auto& e : core.getEvents (vp.t0 - (int64_t) fs, vp.t1))
                if ((e.type == (int) EventType::Clip && wc) || (e.type == (int) EventType::Transient && wt) || (e.type == (int) EventType::Silence && ws))
                    if (e.end >= vp.t0) events.push_back (e);
        if (proc.uiBool ("wv_zcr", false)) zcr = core.getZcr (vp.t0, vp.t1);
    }

    if (! lanes.empty())
    {
        const int n = (int) lanes.size();
        const int gap = 3;
        const int laneH = (plot.getHeight() - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i)
        {
            auto r = juce::Rectangle<int> (plot.getX(), plot.getY() + i * (laneH + gap), plot.getWidth(), laneH);
            drawLane (g, r, lanes[(size_t) i].label, lanes[(size_t) i].traces, lanes[(size_t) i].stream, events, zcr, fs,
                      lanes[(size_t) i].hf, hfHz);
        }
    }
    else
    {
        g.setColour (theme::dim);
        g.drawText ("No trace selected", plot, juce::Justification::centred);
    }

    // In / Out
    int64_t sa = 0, sb = 0;
    const bool haveSel = getSelection (sa, sb);
    if (haveSel)
    {
        const float x0 = (float) plot.getX() + vp.timeToX (sa), x1 = (float) plot.getX() + vp.timeToX (sb);
        const float cx0 = juce::jlimit ((float) plot.getX(), (float) plot.getRight(), x0), cx1 = juce::jlimit ((float) plot.getX(), (float) plot.getRight(), x1);
        g.setColour (theme::accent.withAlpha (0.12f));
        g.fillRect (cx0, (float) ruler.getY(), cx1 - cx0, (float) (plot.getBottom() - ruler.getY()));
        g.setColour (theme::accent);
        if (x0 >= plot.getX() && x0 <= plot.getRight()) { g.drawVerticalLine ((int) x0, (float) ruler.getY(), (float) plot.getBottom()); g.drawText ("In", (int) x0 + 2, ruler.getBottom() - 12, 20, 12, juce::Justification::left); }
        if (x1 >= plot.getX() && x1 <= plot.getRight()) { g.drawVerticalLine ((int) x1, (float) ruler.getY(), (float) plot.getBottom()); g.drawText ("Out", (int) x1 - 24, ruler.getBottom() - 12, 22, 12, juce::Justification::right); }
        g.setFont (11.0f);
        g.drawText ("segment " + juce::String ((double) (sb - sa) / fs, 3) + " s", (int) cx0 + 4, plot.getBottom() - 14, 160, 12, juce::Justification::left);
    }

    // host loop
    if (snap != nullptr && snap->loopValid && snap->loopEnd > snap->loopStart)
    {
        const float x0 = (float) plot.getX() + vp.timeToX (snap->loopStart), x1 = (float) plot.getX() + vp.timeToX (snap->loopEnd);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRect (juce::jlimit ((float) plot.getX(), (float) plot.getRight(), x0), (float) ruler.getBottom() - 3.0f,
                    juce::jlimit ((float) plot.getX(), (float) plot.getRight(), x1) - juce::jlimit ((float) plot.getX(), (float) plot.getRight(), x0), 3.0f);
    }

    // playhead
    {
        const int64_t wp = playhead();
        if (vp.contains (wp))
        {
            const float x = (float) plot.getX() + vp.timeToX (wp);
            g.setColour (juce::Colours::white);
            g.drawVerticalLine ((int) x, (float) ruler.getY(), (float) plot.getBottom());
            juce::Path tri;
            tri.addTriangle (x - 5.0f, (float) ruler.getY(), x + 5.0f, (float) ruler.getY(), x, (float) ruler.getY() + 8.0f);
            g.fillPath (tri);
        }
    }

    // status line
    g.setFont (11.0f);
    g.setColour (theme::dim);
    const bool follows = followOn();
    juce::String st = "span " + juce::String ((double) vp.span() / fs, vp.span() < fs ? 4 : 2) + " s  |  " + (follows ? "follow" : "free") + (core.isFrozen() ? "  |  FROZEN" : "") + (preFader() ? "  |  PRE-FADER" : "  |  post-fader")
                    + (std::abs (verticalGain() - 1.0) > 0.005 ? "  |  V x" + juce::String (verticalGain(), verticalGain() < 10.0 ? 2 : 1) + " (" + juce::String (20.0 * std::log10 (verticalGain()), 1) + " dB)" : juce::String())
                    + (proc.uiBool ("wv_hf", false) ? "  |  " + hfTag + "  HF V x" + juce::String (hfGain(), hfGain() < 10.0 ? 2 : 1) : juce::String())
                    + (snap != nullptr && snap->playing ? "  |  host playing" : "");
    if (mouseX >= plot.getX() && mouseX <= plot.getRight())
        st = "t = " + timeString ((double) vp.xToTime ((float) (mouseX - plot.getX())) / fs) + "   " + st;
    g.drawText (st, getLocalBounds().withTrimmedLeft (kAxis).removeFromBottom (16), juce::Justification::centredLeft, false);
    if (snap != nullptr && snap->overflow > 0)
    {
        g.setColour (theme::clip);
        g.drawText ("capture overflow: " + juce::String ((juce::int64) snap->overflow), getLocalBounds().removeFromBottom (16).withTrimmedRight (6), juce::Justification::centredRight, false);
    }
}

// ------------------------------------------------------------------ mouse
void WavePanel::mouseMove (const juce::MouseEvent& e) { mouseX = e.x; mouseY = e.y; }

void WavePanel::mouseDown (const juce::MouseEvent& e)
{
    refreshViewport();
    const auto plot = plotArea(), ruler = rulerArea();
    lastX = (float) e.x;
    lastY = (float) e.y;
    dragMode = 0;
    if (e.x < plot.getX() && e.y >= plot.getY() && e.y <= plot.getBottom()) { dragMode = 5; return; }     // amplitude axis: drag = vertical zoom
    int64_t a = 0, b = 0;
    const bool haveSel = getSelection (a, b);
    if (haveSel)
    {
        const float xa = (float) plot.getX() + vp.timeToX (a), xb = (float) plot.getX() + vp.timeToX (b);
        if (std::abs ((float) e.x - xa) <= 6.0f) { dragMode = 3; return; }
        if (std::abs ((float) e.x - xb) <= 6.0f) { dragMode = 4; return; }
    }
    if (ruler.contains (e.getPosition()))
    {
        dragMode = 2;
        selAnchor = vp.xToTime ((float) (e.x - plot.getX()));
        setSelection (selAnchor, selAnchor);
    }
    else if (plot.contains (e.getPosition()))
        dragMode = 1;
}

void WavePanel::mouseDrag (const juce::MouseEvent& e)
{
    refreshViewport();
    const auto plot = plotArea();
    const int64_t t = vp.xToTime ((float) (e.x - plot.getX()));
    int64_t a = proc.uiInt64 ("selIn", 0), b = proc.uiInt64 ("selOut", 0);
    switch (dragMode)
    {
        case 1:
        {
            const double spp = (double) vp.span() / (double) vp.width;
            const int64_t shift = (int64_t) std::llround (-((double) e.x - (double) lastX) * spp);
            lastX = (float) e.x;
            if (shift == 0) break;
            const int64_t end = vp.t1 + shift;
            const int64_t limit = playhead() + vp.span() / 2;
            if (followOn()) { proc.setUi ("wv_follow", false); follow.sync(); }
            proc.setUi ("wv_end", (juce::int64) std::min (end, limit));
            break;
        }
        case 5:
        {
            const float dy = lastY - (float) e.y;                      // drag up = zoom in
            lastY = (float) e.y;
            if (dy != 0.0f) zoomVertical (std::exp ((double) dy * 0.012));
            break;
        }
        case 2: setSelection (selAnchor, t); break;
        case 3: setSelection (t, b); break;
        case 4: setSelection (a, t); break;
        default: break;
    }
}

void WavePanel::mouseUp (const juce::MouseEvent&)
{
    if (dragMode == 2 || dragMode == 3 || dragMode == 4)
    {
        int64_t a = 0, b = 0;
        if (proc.uiBool ("selOn", false))
        {
            a = proc.uiInt64 ("selIn", 0); b = proc.uiInt64 ("selOut", 0);
            WaveViewport::orderSegment (a, b);
            if ((double) (b - a) / (double) vp.span() * (double) vp.width < 3.0) clearSelection();   // a click is not a segment
            else setSelection (a, b);
        }
    }
    dragMode = 0;
}

void WavePanel::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.x < plotArea().getX() && e.y >= plotArea().getY()) { resetVertical(); return; }
    if (rulerArea().contains (e.getPosition())) { clearSelection(); return; }
    int64_t a, b;
    if (getSelection (a, b))
    {
        proc.setUi ("wv_span", (double) (b - a) / proc.core().sampleRate());
        proc.setUi ("wv_end", (juce::int64) b);
        proc.setUi ("wv_follow", false);
        follow.sync();
    }
    else
        fitAll();
}

void WavePanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    computeTarget();                       // work on the target: repeated wheel events accumulate while the view glides
    if (e.mods.isCommandDown() || e.mods.isAltDown() || e.x < plotArea().getX())
    {
        // vertical zoom: Cmd / Alt + wheel anywhere, or the wheel over the amplitude axis
        const double d = std::abs (w.deltaY) >= std::abs (w.deltaX) ? w.deltaY : w.deltaX;
        zoomVertical (std::exp (d * 1.2));
        return;
    }
    const double fs = proc.core().sampleRate();
    const bool follows = followOn();
    if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const double d = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        tvp.scroll (-d * 0.8);
        if (follows) { proc.setUi ("wv_follow", false); follow.sync(); }
        proc.setUi ("wv_end", (juce::int64) std::min (tvp.t1, playhead() + tvp.span() / 2));
    }
    else
    {
        const double factor = std::exp (-(double) w.deltaY * 1.2);
        tvp.zoom (factor, follows ? tvp.width : (float) (e.x - plotArea().getX()));
        proc.setUi ("wv_span", (double) tvp.span() / fs);
        if (! follows) proc.setUi ("wv_end", (juce::int64) tvp.t1);
    }
}

void WavePanel::timerCallback()
{
    syncControls();
    if (isShowing()) repaint();
    const int hz = animating ? 60 : 30;                // smoother frames only while the view is gliding
    if (hz != currentHz) { currentHz = hz; startTimerHz (hz); }
}
} // namespace chouan
