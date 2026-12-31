#include "Views.h"

namespace chouan
{
// ================================================================== MeasurePanel
MeasurePanel::MeasurePanel (Proc& p) : proc (p)
{
    setOpaque (true);
    startTimerHz (30);            // same cadence as the waveform, so the timecode and the picture move together
}
MeasurePanel::~MeasurePanel() = default;

static juce::String lr (float l, float r, int dec = 1) { return dbString (l, dec) + " / " + dbString (r, dec); }
static juce::String ampLr (float l, float r) { return lr (ampToDb (l), ampToDb (r)); }

std::vector<MeasurePanel::Row> MeasurePanel::buildRows() const
{
    std::vector<Row> rows;
    const auto add = [&] (const juce::String& l, const juce::String& a = {}, const juce::String& b = {}, const juce::String& c = {}) { rows.push_back ({ l, a, b, c, false }); };
    const auto head = [&] (const juce::String& t, const juce::String& a = {}, const juce::String& b = {}, const juce::String& c = {}) { rows.push_back ({ t, a, b, c, true }); };
    auto& core = proc.core();
    const auto snap = core.getSnapshot();
    if (snap == nullptr) return rows;
    const auto& s = *snap;
    const double fs = s.fs;

    head ("Status");
    add ("Sidechain A", s.aStatus == 0 ? "bus disabled (enable the sidechain / Key Input in the host)" : (s.aStatus == 1 ? "enabled, no signal" : "active"));
    add ("Sample rate / position", juce::String (fs, 0) + " Hz", timeString ((double) core.writePosition() / fs), s.hostValid ? (s.playing ? "host playing" : "host stopped") : "free-running timeline");
    if (s.overflow > 0) add ("Capture overflow", juce::String ((juce::int64) s.overflow) + " blocks dropped (the newest were dropped)");

    head ("Levels (dBFS)", "A", "B", "B - A");
    add ("Sample peak L / R", ampLr (s.a.samplePeak[0], s.a.samplePeak[1]), ampLr (s.b.samplePeak[0], s.b.samplePeak[1]));
    add ("True peak L / R (dBTP)", ampLr (s.a.truePeak[0], s.a.truePeak[1]), ampLr (s.b.truePeak[0], s.b.truePeak[1]),
         dbString (ampToDb (std::max (s.b.truePeak[0], s.b.truePeak[1])) - ampToDb (std::max (s.a.truePeak[0], s.a.truePeak[1]))));
    add ("RMS L / R (window " + juce::String (proc.uiFloat ("rmsMs", 300.0f), 0) + " ms)", ampLr (s.a.rmsWin[0], s.a.rmsWin[1]), ampLr (s.b.rmsWin[0], s.b.rmsWin[1]),
         dbString (ampToDb (std::max (s.b.rmsWin[0], s.b.rmsWin[1])) - ampToDb (std::max (s.a.rmsWin[0], s.a.rmsWin[1]))));
    add ("RMS L / R (since reset)", ampLr (s.a.rmsAll[0], s.a.rmsAll[1]), ampLr (s.b.rmsAll[0], s.b.rmsAll[1]));
    add ("DC offset L / R", juce::String (s.a.dc[0], 5) + " / " + juce::String (s.a.dc[1], 5), juce::String (s.b.dc[0], 5) + " / " + juce::String (s.b.dc[1], 5));
    add ("Crest factor L / R (dB)", lr (s.a.crest[0], s.a.crest[1]), lr (s.b.crest[0], s.b.crest[1]));
    add ("PLR / PSR (dB)", dbString (s.a.plr) + " / " + dbString (s.a.psr), dbString (s.b.plr) + " / " + dbString (s.b.psr));

    head ("Loudness (LUFS, ITU-R BS.1770)", "A", "B", "B - A (LU)");
    add ("Momentary (400 ms)", dbString (s.a.loud.momentary), dbString (s.b.loud.momentary), dbString (s.loudDiffMomentary, 2));
    add ("Short-term (3 s)", dbString (s.a.loud.shortTerm), dbString (s.b.loud.shortTerm), dbString (s.b.loud.shortTerm - s.a.loud.shortTerm, 2));
    add ("Integrated", dbString (s.a.loud.integrated), dbString (s.b.loud.integrated), dbString (s.loudDiffIntegrated, 2));
    add ("Loudness range (LU)", dbString (s.a.loud.lra), dbString (s.b.loud.lra));

    head ("A / B comparison");
    add ("Correlation A/B (raw / aligned)", juce::String (s.corrRaw, 3), juce::String (s.corrAligned, 3), s.polarityInverted ? "POLARITY INVERTED" : "");
    add ("Delta RMS raw / aligned (dBFS)", dbString (s.deltaRawRmsDb), dbString (s.deltaAlignedRmsDb));
    add ("Null test, raw (delta vs A RMS, dB)", dbString (s.nullRawDb, 2), "", s.nullRawDb < -90.0f ? "bit-null" : "");
    add ("Null test, aligned (dB)", dbString (s.nullAlignedDb, 2), "", s.nullAlignedDb < -90.0f ? "bit-null" : "");

    head ("Alignment and latency");
    add ("B relative to A", juce::String (s.alignOffset) + " samples", juce::String (1000.0 * s.alignOffset / fs, 3) + " ms",
         s.alignLocked ? "locked" : (s.alignAuto ? "auto" : "manual"));
    add ("Estimate confidence", juce::String (s.alignConfidence, 3));
    add ("Declared plug-in latency (PDC)", juce::String (proc.getLatencySamples()) + " samples", "",
         s.aStatus == 2 ? (std::abs (s.alignOffset) > 0 ? "B is " + juce::String (s.alignOffset) + " samples late: the processed signal has latency" : "no offset") : "");

    head ("Detections", "A", "B");
    add ("Clipping events", juce::String ((juce::int64) s.clipCount[0]), juce::String ((juce::int64) s.clipCount[1]));
    add ("Transients", juce::String ((juce::int64) s.transientCount[0]), juce::String ((juce::int64) s.transientCount[1]));
    add ("Silences", juce::String ((juce::int64) s.silenceCount[0]), juce::String ((juce::int64) s.silenceCount[1]));

    if (s.spectrum != nullptr && s.spectrum->nbins > 0)
    {
        const auto& sp = *s.spectrum;
        head ("Spectral statistics", "A", "B", "Delta");
        add ("Centroid (Hz)", juce::String (sp.statsA.centroid, 0), juce::String (sp.statsB.centroid, 0), juce::String (sp.statsD.centroid, 0));
        add ("Spread (Hz)", juce::String (sp.statsA.spread, 0), juce::String (sp.statsB.spread, 0), juce::String (sp.statsD.spread, 0));
        add ("Skewness", juce::String (sp.statsA.skew, 2), juce::String (sp.statsB.skew, 2), juce::String (sp.statsD.skew, 2));
        add ("Kurtosis", juce::String (sp.statsA.kurtosis, 2), juce::String (sp.statsB.kurtosis, 2), juce::String (sp.statsD.kurtosis, 2));
        add ("Roll-off 85% (Hz)", juce::String (sp.statsA.rolloff, 0), juce::String (sp.statsB.rolloff, 0), juce::String (sp.statsD.rolloff, 0));
        add ("Flatness", juce::String (sp.statsA.flatness, 4), juce::String (sp.statsB.flatness, 4), juce::String (sp.statsD.flatness, 4));
        add ("Slope (dB/oct)", juce::String (sp.statsA.slope, 2), juce::String (sp.statsB.slope, 2), juce::String (sp.statsD.slope, 2));
        add ("Spectral flux", juce::String (sp.statsA.flux, 4), juce::String (sp.statsB.flux, 4), juce::String (sp.statsD.flux, 4));

        head ("Spectral peaks (frequency, dB)", "A", "B");
        for (size_t i = 0; i < 4; ++i)
        {
            const auto f = [&] (const std::vector<SpecPeak>& v) { return i < v.size() ? hzString (v[i].freq) + "  " + dbString (v[i].db) : juce::String ("-"); };
            add ("Peak " + juce::String ((int) i + 1), f (sp.peaksA), f (sp.peaksB));
        }
        head ("Harmonics and THD", "A", "B");
        add ("Fundamental", hzString (sp.harmA.f0), hzString (sp.harmB.f0));
        add ("THD (%)", juce::String (sp.harmA.thdPercent, 3), juce::String (sp.harmB.thdPercent, 3));
        add ("THD (dB)", dbString (sp.harmA.thdDb, 1), dbString (sp.harmB.thdDb, 1));
        for (int k = 1; k < 5; ++k)
            add ("H" + juce::String (k + 1) + " relative (dB)", sp.harmA.count > k ? dbString (sp.harmA.relDb[k]) : "-", sp.harmB.count > k ? dbString (sp.harmB.relDb[k]) : "-");
        head ("Transfer function B/A");
        add ("Mean coherence", juce::String (sp.coherenceMean, 3));
    }

    // In / Out segment
    if (proc.uiBool ("selOn", false))
    {
        int64_t a = proc.uiInt64 ("selIn", 0), b = proc.uiInt64 ("selOut", 0);
        WaveViewport::orderSegment (a, b);
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (a != segKey0 || b != segKey1 || now - segTime > 600.0)
        {
            segCache = core.segmentStats (a, b);
            segKey0 = a; segKey1 = b; segTime = now;
        }
        const auto& g = segCache;
        if (g.valid)
        {
            head ("Segment In / Out  (" + juce::String (g.seconds, 3) + " s)", "A", "B", "B - A");
            add ("Sample peak L / R", ampLr (g.a.peak[0], g.a.peak[1]), ampLr (g.b.peak[0], g.b.peak[1]));
            add ("True peak L / R (dBTP)", ampLr (g.a.tp[0], g.a.tp[1]), ampLr (g.b.tp[0], g.b.tp[1]));
            add ("RMS L / R", ampLr (g.a.rms[0], g.a.rms[1]), ampLr (g.b.rms[0], g.b.rms[1]));
            add ("Crest L / R (dB)", lr (g.a.crest[0], g.a.crest[1]), lr (g.b.crest[0], g.b.crest[1]));
            add ("Integrated loudness (LUFS)", dbString (g.a.loud.integrated), dbString (g.b.loud.integrated), dbString (g.b.loud.integrated - g.a.loud.integrated, 2));
            add ("Loudness range (LU)", dbString (g.a.loud.lra), dbString (g.b.loud.lra));
            add ("Correlation raw / aligned", juce::String (g.corr, 3), juce::String (g.corrAligned, 3));
            add ("Delta RMS raw / aligned (dBFS)", dbString (g.deltaRawRmsDb), dbString (g.deltaAlignedRmsDb));
            add ("Null test raw / aligned (dB)", dbString (g.nullRawDb, 2), dbString (g.nullAlignedDb, 2));
            add ("Clips / transients / silences", juce::String (g.clips[0]) + " / " + juce::String (g.transients[0]) + " / " + juce::String (g.silences[0]),
                 juce::String (g.clips[1]) + " / " + juce::String (g.transients[1]) + " / " + juce::String (g.silences[1]));
        }
    }
    return rows;
}

void MeasurePanel::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    scrollY = juce::jmax (0.0f, scrollY - w.deltaY * 180.0f);
    repaint();
}

void MeasurePanel::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
    const auto rows = buildRows();
    const int w = getWidth();
    const int c0 = 6, c1 = w * 40 / 100, c2 = w * 60 / 100, c3 = w * 80 / 100;
    float y = 4.0f - scrollY;
    float total = 0.0f;
    for (const auto& r : rows) total += r.header ? 24.0f : 18.0f;
    scrollY = juce::jlimit (0.0f, juce::jmax (0.0f, total - (float) getHeight() + 8.0f), scrollY);
    y = 4.0f - scrollY;
    int idx = 0;
    for (const auto& r : rows)
    {
        const float h = r.header ? 24.0f : 18.0f;
        if (y + h >= 0 && y <= (float) getHeight())
        {
            if (r.header)
            {
                g.setColour (theme::panel2);
                g.fillRect (0.0f, y + 2.0f, (float) w, h - 2.0f);
                g.setColour (theme::accent);
                g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            }
            else
            {
                if (idx++ % 2) { g.setColour (theme::panel.withAlpha (0.6f)); g.fillRect (0.0f, y, (float) w, h); }
                g.setColour (theme::text);
                g.setFont (12.0f);
            }
            const auto cell = [&] (const juce::String& t, int x0, int x1, juce::Colour col)
            {
                g.setColour (col);
                g.drawText (t, x0, (int) y, x1 - x0 - 4, (int) h, juce::Justification::centredLeft, true);
            };
            const auto base = r.header ? theme::accent : theme::text;
            cell (r.label, c0, c1, base);
            cell (r.a, c1, c2, r.header ? theme::colourA (proc) : theme::colourA (proc).brighter (0.6f));
            cell (r.b, c2, c3, r.header ? theme::colourB (proc) : theme::colourB (proc).brighter (0.6f));
            cell (r.c, c3, w, r.header ? theme::dim : theme::text);
        }
        y += h;
    }
}

// ================================================================== reference row
namespace
{
class RefRow : public juce::Component
{
public:
    RefRow (Proc& p, int slotIn)
        : proc (p), slot (slotIn),
          name (p, "refName_" + juce::String (slotIn), "Ref " + juce::String (slotIn + 1), false),
          source (p, "refSrc_" + juce::String (slotIn), { "A", "B", "A avg", "B avg", "Delta", "A max", "B max" }, 0, 1),
          show (p, "refShow_" + juce::String (slotIn), "Show", true)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &name, &source, &store, &clear, &show }) addAndMakeVisible (*c);
        store.setColour (juce::TextButton::buttonColourId, theme::panel2);
        clear.setColour (juce::TextButton::buttonColourId, theme::panel2);
        store.onClick = [this] { proc.core().storeReference (slot, source.getSelectedItemIndex() >= 0 ? source.getSelectedItemIndex() : 1, name.getText()); };
        clear.onClick = [this] { proc.core().clearReference (slot); };
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (0, 1);
        show.setBounds (r.removeFromRight (46));
        clear.setBounds (r.removeFromRight (46));
        store.setBounds (r.removeFromRight (46));
        source.setBounds (r.removeFromRight (70));
        name.setBounds (r);
    }
    Proc& proc;
    int slot;
    UiText name; UiCombo source; UiToggle show;
private:
    juce::TextButton store { "Store" }, clear { "Clear" };
};
}

// ================================================================== ToolsPanel
ToolsPanel::ToolsPanel (Proc& p, std::function<juce::Component*()> target, WavePanel* w)
    : proc (p), exportTarget (std::move (target)), wave (w)
{
    addAndMakeVisible (tabs);
    tabs.setColour (juce::TabbedComponent::backgroundColourId, theme::panel);
    tabs.setTabBarDepth (26);

    const auto addPage = [this] (const juce::String& title) -> ControlPage&
    {
        pages.push_back (std::make_unique<ControlPage>());
        views.push_back (std::make_unique<juce::Viewport>());
        views.back()->setViewedComponent (pages.back().get(), false);
        views.back()->setScrollBarsShown (true, false);
        tabs.addTab (title, theme::panel, views.back().get(), false);
        return *pages.back();
    };

    // ---- Alignment / trims
    {
        auto& pg = addPage ("Align");
        pg.addLabel ("Level and polarity (automatable)");
        pg.addParamSlider (proc, "A trim", ChouchouAnalyserAudioProcessor::kTrimA, " dB");
        pg.addParamSlider (proc, "B trim", ChouchouAnalyserAudioProcessor::kTrimB, " dB");
        pg.addParamToggle (proc, "Invert polarity A", ChouchouAnalyserAudioProcessor::kInvA);
        pg.addParamToggle (proc, "Invert polarity B", ChouchouAnalyserAudioProcessor::kInvB);
        pg.addLabel ("Time alignment (B relative to A)");
        pg.addSlider (proc, "Offset (samples)", "alignOffset", -48000.0, 48000.0, 1.0, 0.0, " smp");
        pg.addToggle (proc, "Auto-align (follow the measured delay)", "alignAuto", false);
        pg.addToggle (proc, "Lock the current alignment", "alignLock", false);
        pg.addToggle (proc, "Spectrum / transfer function from the aligned streams", "useAligned", false);
        pg.addButton ("Estimate and apply now", [this]
        {
            const auto est = proc.core().estimateAlignment (true);
            proc.setUi ("alignOffset", proc.core().getAlignOffset());
            lastMessage = "Estimate: " + juce::String (est.lag) + " samples, confidence " + juce::String (est.confidence, 3);
            syncControls();
        });
        pg.addButton ("Reset offset to 0", [this] { proc.setUi ("alignOffset", 0); proc.core().setAlignOffset (0); syncControls(); });
        alignInfo = pg.addInfo();
    }
    // ---- Spectrum analysis
    {
        auto& pg = addPage ("Spectrum");
        pg.addComboValues (proc, "FFT size", "fftOrder", { "1024", "2048", "4096", "8192", "16384", "32768" }, { 10, 11, 12, 13, 14, 15 }, 12);
        pg.addCombo (proc, "Window", "window", { "Hann", "Hamming", "Blackman-Harris", "Flat-top", "Rectangular" }, 0, 0);
        pg.addComboValues (proc, "Zero padding", "zeroPad", { "x1", "x2", "x4" }, { 1, 2, 4 }, 1);
        pg.addSlider (proc, "Overlap", "overlap", 0.0, 90.0, 1.0, 50.0, " %");
        pg.addSlider (proc, "Averaging", "averaging", 0.0, 0.98, 0.01, 0.5);
        pg.addCombo (proc, "Channels", "chMode", { "Left", "Right", "Mid (M)", "Side (S)", "Sum L+R" }, 0, 2);
        pg.addCombo (proc, "Normalisation", "normMode", { "Amplitude (dB)", "Power (dB)", "PSD (dB/Hz)" }, 0, 0);
        pg.addLabel ("Amplitude mode is calibrated for tones. A noise bin then reads high by 10 log10(ENBW). PSD mode applies that correction. Peak markers correct the window gain; the spectrum bins themselves are unchanged.");
        pg.addComboValues (proc, "Octave bands", "octave", { "Off", "1/1", "1/3", "1/6", "1/12" }, { 0, 1, 3, 6, 12 }, 3);
        pg.addSlider (proc, "Noise floor (Delta)", "noiseFloor", -140.0, -30.0, 1.0, -90.0, " dB");
        pg.addSlider (proc, "Peak hold decay", "peakDecay", 1.0, 120.0, 1.0, 20.0, " dB/s");
        pg.addSlider (proc, "Long average", "avgSeconds", 0.5, 60.0, 0.5, 5.0, " s");
        pg.addButton ("Reset max / peak hold", [this] { proc.core().resetMaxSpectrum(); });
        pg.addLabel ("Spectrum shortcuts (single key)");
        pg.addCustom (new UiText (proc, "sc_in", "+", false), 24);
        pg.addCustom (new UiText (proc, "sc_out", "-", false), 24);
        pg.addCustom (new UiText (proc, "sc_fit", "f", false), 24);
        pg.addCustom (new UiText (proc, "sc_sel", "z", false), 24);
    }
    // ---- Display (colour chain)
    {
        auto& pg = addPage ("Display");
        struct Bind { UiSlider* min = nullptr; UiSlider* max = nullptr; UiSlider* bright = nullptr; UiSlider* gamma = nullptr; UiSlider* dyn = nullptr;
                      UiToggle* autoDyn = nullptr; UiToggle* inv = nullptr; UiCombo* pal = nullptr; };
        auto bind = std::make_shared<Bind>();
        const auto rebind = [this, bind]
        {
            const int idx = proc.uiInt ("dispSetIdx", 0);
            const juce::String set = idx == 0 ? "A" : (idx == 1 ? "B" : "D");
            proc.setUi ("dispSet", set);
            const auto d = displayDefaults (set);
            const juce::String k = "disp" + set + "_";
            bind->min->rebind (k + "min", d.minDb);   bind->max->rebind (k + "max", d.maxDb);
            bind->bright->rebind (k + "bright", d.brightness); bind->gamma->rebind (k + "gamma", d.gamma);
            bind->dyn->rebind (k + "dyn", d.dynRange);
            bind->autoDyn->rebind (k + "auto", d.dynAuto); bind->inv->rebind (k + "inv", d.invert);
            bind->pal->rebind (k + "pal", d.palette);
        };
        pg.addCombo (proc, "Edit settings of", "dispSetIdx", { "Spectrum / spectrogram A", "Spectrum / spectrogram B", "Delta" }, 0, 0, rebind);
        bind->min = pg.addSlider (proc, "Minimum amplitude", "dispA_min", -200.0, 0.0, 1.0, -110.0, " dB");
        bind->max = pg.addSlider (proc, "Maximum (Delta: +/-)", "dispA_max", -60.0, 60.0, 1.0, 0.0, " dB");
        bind->bright = pg.addSlider (proc, "Brightness", "dispA_bright", 0.0, 2.0, 0.01, 1.0);
        bind->gamma = pg.addSlider (proc, "Gamma (brightness curve)", "dispA_gamma", 0.2, 3.0, 0.01, 1.0);
        bind->dyn = pg.addSlider (proc, "Dynamic range", "dispA_dyn", 20.0, 200.0, 1.0, 100.0, " dB");
        bind->autoDyn = pg.addToggle (proc, "Auto dynamic range (anchored on the peak)", "dispA_auto", false);
        bind->inv = pg.addToggle (proc, "Invert palette", "dispA_inv", false);
        bind->pal = pg.addCombo (proc, "Colour map", "dispA_pal", { "Inferno", "Magma", "Viridis", "Rainbow", "Grey", "Hot/Cold" }, 0, 0);
        preview = std::make_unique<DisplayPreview> (proc);
        pg.addCustom (preview.release(), 90);
        rebind();
    }
    // ---- References
    {
        auto& pg = addPage ("Refs");
        pg.addLabel ("Reference curves (8 slots, saved with the preset)");
        for (int i = 0; i < 8; ++i) pg.addCustom (new RefRow (proc, i), 28);
        pg.addLabel ("Spectrum difference X - Y");
        pg.addCombo (proc, "X", "diffX", diffSourceNames(), 0, 0);
        pg.addCombo (proc, "Y", "diffY", diffSourceNames(), 0, 0);
        pg.addSlider (proc, "Range", "diffRange", 3.0, 80.0, 1.0, 12.0, " dB");
        pg.addToggle (proc, "Show difference strip (Spectrum view)", "diffShow", false);
        refInfo = pg.addInfo();
    }
    // ---- Detection
    {
        auto& pg = addPage ("Detect");
        pg.addLabel ("Clipping");
        pg.addSlider (proc, "Threshold", "clipDb", -12.0, 0.0, 0.01, -0.001, " dBFS");
        pg.addSlider (proc, "Minimum run", "clipRun", 1.0, 32.0, 1.0, 3.0, " smp");
        pg.addLabel ("Transients and silence");
        pg.addSlider (proc, "Transient rise", "trRise", 3.0, 30.0, 0.5, 9.0, " dB");
        pg.addSlider (proc, "Silence threshold", "silDb", -100.0, -20.0, 1.0, -60.0, " dB");
        pg.addSlider (proc, "Silence min. duration", "silMs", 20.0, 3000.0, 10.0, 100.0, " ms");
        pg.addLabel ("Meters");
        pg.addSlider (proc, "RMS window", "rmsMs", 50.0, 3000.0, 10.0, 300.0, " ms");
    }
    // ---- Export / report
    {
        auto& pg = addPage ("Export");
        pg.addLabel ("Data (selection In/Out when set, otherwise the whole capture)");
        pg.addButton ("Spectrum CSV", [this] { exportAsync (0, "spectrum.csv", "*.csv"); });
        pg.addButton ("Events CSV (clip / transients / silences)", [this] { exportAsync (1, "events.csv", "*.csv"); });
        pg.addButton ("Measurements JSON", [this] { exportAsync (2, "analysis.json", "*.json"); });
        pg.addButton ("Report TXT", [this] { exportAsync (3, "report.txt", "*.txt"); });
        pg.addButton ("Screenshot PNG", [this] { exportAsync (4, "chouchouAnalyser.png", "*.png"); });
        pg.addButton ("Delta WAV (raw: B - A)", [this] { exportAsync (5, "delta_raw.wav", "*.wav"); });
        pg.addButton ("Delta WAV (aligned)", [this] { exportAsync (6, "delta_aligned.wav", "*.wav"); });
        pg.addLabel ("Report content");
        pg.addCustom (new UiText (proc, "repTitle", "chouchouAnalyser report", false), 26);
        pg.addCustom (new UiText (proc, "repNotes", "", true), 60);
        pg.addToggle (proc, "Measurements", "rep_measures", true);
        pg.addToggle (proc, "Spectrum", "rep_spectrum", true);
        pg.addToggle (proc, "Phase / transfer function", "rep_phase", true);
        pg.addToggle (proc, "Alignment / null test", "rep_alignment", true);
        pg.addToggle (proc, "Clipping / detections", "rep_clipping", true);
        pg.addToggle (proc, "Spectral statistics", "rep_statistics", true);
        exportInfo = pg.addInfo();
    }
    // ---- Monitor
    {
        auto& pg = addPage ("Monitor");
        pg.addLabel ("Listen to the difference (replaces the plug-in output)");
        pg.addCombo (proc, "Source", "monSrc", { "Off (pass-through)", "A (original)", "B (after plug-in)", "Delta (B - A)" }, 0, 0);
        pg.addParamSlider (proc, "Monitor gain", ChouchouAnalyserAudioProcessor::kMonGain, " dB");
        pg.addSlider (proc, "Low cut", "monLo", 20.0, 20000.0, 1.0, 200.0, " Hz", 1000.0);
        pg.addSlider (proc, "High cut", "monHi", 20.0, 20000.0, 1.0, 2000.0, " Hz", 1000.0);
        pg.addButton ("Use the frequency band of the spectrogram region", [this]
        {
            if (! proc.uiBool ("regOn", false)) { lastMessage = "Select a region in a spectrogram first (drag)."; return; }
            proc.setUi ("monLo", juce::jlimit (20.0f, 20000.0f, proc.uiFloat ("regF0", 200.0f)));
            proc.setUi ("monHi", juce::jlimit (20.0f, 20000.0f, proc.uiFloat ("regF1", 2000.0f)));
            syncControls();
        });
        monitorInfo = pg.addInfo();
    }

    syncControls();
    startTimerHz (4);
}

ToolsPanel::~ToolsPanel() { stopTimer(); }

void ToolsPanel::syncControls()
{
    for (auto& p : pages) p->sync();
}

void ToolsPanel::resized()
{
    tabs.setBounds (getLocalBounds());
    for (size_t i = 0; i < views.size(); ++i)
    {
        const int w = std::max (200, tabs.getWidth() - 14);
        pages[i]->setSize (w, pages[i]->totalHeight() + 6);
    }
}

void ToolsPanel::timerCallback()
{
    // pages keep their natural size: re-apply (cheap) so that resized() is honoured by the viewports
    for (size_t i = 0; i < views.size(); ++i)
    {
        const int w = std::max (200, views[i]->getWidth() - (views[i]->isVerticalScrollBarShown() ? 14 : 0));
        if (pages[i]->getWidth() != w) pages[i]->setSize (w, pages[i]->getHeight());
    }
    const auto snap = proc.core().getSnapshot();
    if (snap == nullptr) return;
    if (alignInfo != nullptr)
        alignInfo->setText ("Offset " + juce::String (snap->alignOffset) + " smp (" + juce::String (1000.0 * snap->alignOffset / snap->fs, 3) + " ms), confidence "
                            + juce::String (snap->alignConfidence, 2) + "\nNull test raw " + dbString (snap->nullRawDb, 1) + " dB, aligned " + dbString (snap->nullAlignedDb, 1)
                            + " dB\nDeclared latency " + juce::String (proc.getLatencySamples()) + " samples"
                            + (snap->polarityInverted ? "\nPolarity of B looks inverted" : ""), juce::dontSendNotification);
    if (refInfo != nullptr)
    {
        int n = 0;
        if (snap->refs != nullptr) for (auto& r : *snap->refs) if (r.valid) ++n;
        refInfo->setText (juce::String (n) + " reference(s) stored. They are drawn in the Spectrum view (Refs button).", juce::dontSendNotification);
    }
    if (exportInfo != nullptr) exportInfo->setText (lastMessage, juce::dontSendNotification);
    if (monitorInfo != nullptr)
    {
        const int src = proc.uiInt ("monSrc", 0);
        monitorInfo->setText (src == 0 ? "Monitor off: the audio passes through bit-exact."
                                       : "Monitor ON: the plug-in output is replaced by the " + juce::String (src == 1 ? "A" : (src == 2 ? "B" : "Delta"))
                                         + " signal filtered " + juce::String (proc.uiFloat ("monLo", 200.0f), 0) + " - " + juce::String (proc.uiFloat ("monHi", 2000.0f), 0)
                                         + " Hz. Turn it off before bouncing!", juce::dontSendNotification);
    }
}

// ------------------------------------------------------------------ exports
bool ToolsPanel::doExport (int what, const juce::File& file)
{
    auto& core = proc.core();
    core.publishNow();
    const auto snap = core.getSnapshot();
    if (snap == nullptr) { lastMessage = "No data."; return false; }
    const double fs = snap->fs;

    int64_t t0 = core.earliestRawPos(), t1 = core.writePosition();
    SegmentStats seg;
    bool haveSeg = false;
    if (proc.uiBool ("selOn", false))
    {
        t0 = proc.uiInt64 ("selIn", 0); t1 = proc.uiInt64 ("selOut", 0);
        WaveViewport::orderSegment (t0, t1);
        seg = core.segmentStats (t0, t1);
        haveSeg = seg.valid;
    }
    bool ok = false;
    switch (what)
    {
        case 0: ok = file.replaceWithText (exporter::spectrumCsv (*snap)); break;
        case 1: ok = file.replaceWithText (exporter::eventsCsv (core.getEvents (t0, t1), fs)); break;
        case 2: ok = file.replaceWithText (exporter::json (*snap, haveSeg ? &seg : nullptr, proc.uiSnapshot(), proc.uiString ("repTitle", "chouchouAnalyser report"))); break;
        case 3:
        {
            ReportOptions o;
            o.title = proc.uiString ("repTitle", "chouchouAnalyser report");
            o.notes = proc.uiString ("repNotes", {});
            o.measures = proc.uiBool ("rep_measures", true); o.spectrum = proc.uiBool ("rep_spectrum", true);
            o.phase = proc.uiBool ("rep_phase", true); o.alignment = proc.uiBool ("rep_alignment", true);
            o.clipping = proc.uiBool ("rep_clipping", true); o.statistics = proc.uiBool ("rep_statistics", true);
            ok = file.replaceWithText (exporter::report (o, *snap, haveSeg ? &seg : nullptr));
            break;
        }
        case 4:
        {
            auto* c = exportTarget ? exportTarget() : nullptr;
            ok = c != nullptr && exporter::writePng (*c, file);
            break;
        }
        case 5: ok = exporter::writeDeltaWav (file, core, t0, t1, false); break;
        case 6: ok = exporter::writeDeltaWav (file, core, t0, t1, true); break;
        default: break;
    }
    lastMessage = ok ? "Saved " + file.getFullPathName() : "Export failed: " + file.getFullPathName();
    return ok;
}

void ToolsPanel::exportAsync (int what, const juce::String& defaultName, const juce::String& pattern)
{
    chooser = std::make_unique<juce::FileChooser> ("Export", juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (defaultName), pattern);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, what] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f != juce::File()) doExport (what, f);
                          });
}
} // namespace chouan
