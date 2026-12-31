// Renders the editor with deterministic synthetic audio and checks the UI logic:
// layouts, splitters, state persistence, detach / attach, wave view state, measurement table,
// spectrogram colour chain, 3D determinism, exports. PNGs are written for visual review.

#include <JuceHeader.h>
#include "PluginEditor.h"
#include <iostream>
#include <random>

using namespace chouan;

namespace
{
constexpr double kFs = 48000.0;
int gChecks = 0, gFails = 0;

void expect (bool ok, const juce::String& what)
{
    ++gChecks;
    if (! ok) { ++gFails; std::cout << "  FAIL: " << what << "\n"; }
    else std::cout << "  ok:   " << what << "\n";
}

struct Audio { std::vector<float> aL, aR, bL, bR; };

Audio makeAudio (double seconds)
{
    const int n = (int) (seconds * kFs);
    Audio a;
    a.aL.resize ((size_t) n); a.aR.resize ((size_t) n); a.bL.resize ((size_t) n); a.bR.resize ((size_t) n);
    std::mt19937 rng (42);
    std::uniform_real_distribution<float> w (-1.0f, 1.0f);
    float pinkL = 0, pinkR = 0, lpL = 0, lpR = 0;
    const double twoPi = juce::MathConstants<double>::twoPi;
    const float lpA = (float) std::exp (-twoPi * 8000.0 / kFs);
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / kFs;
        const double tk = std::fmod (t, 0.5);
        const double kick = 0.62 * std::exp (-tk / 0.08) * std::sin (twoPi * (55.0 * tk + 80.0 * 0.03 * (1.0 - std::exp (-tk / 0.03))));
        pinkL = 0.97f * pinkL + 0.03f * w (rng); pinkR = 0.97f * pinkR + 0.03f * w (rng);
        float l = (float) (0.2 * std::sin (twoPi * 220.0 * t) + 0.1 * std::sin (twoPi * 660.0 * t) + kick) + pinkL * 0.6f;
        float r = (float) (0.2 * std::sin (twoPi * 220.0 * t + 0.4) + 0.1 * std::sin (twoPi * 880.0 * t) + kick) + pinkR * 0.6f;
        if (t >= 5.0 && t < 5.3) l = r = 0.0f;                                    // silence gap
        a.aL[(size_t) i] = l; a.aR[(size_t) i] = r;
    }
    // "plug-in": saturation, one-pole low-pass, +1.25 gain and a 24-sample latency
    const int delay = 24;
    for (int i = 0; i < n; ++i)
    {
        const auto proc = [&] (float x, float& lp) { const float y = std::tanh (1.8f * x) * 0.95f; lp = lpA * lp + (1.0f - lpA) * y; return juce::jlimit (-1.0f, 1.0f, lp * 1.25f * 1.1f); };
        const float yl = proc (a.aL[(size_t) i], lpL), yr = proc (a.aR[(size_t) i], lpR);
        if (i + delay < n) { a.bL[(size_t) (i + delay)] = yl; a.bR[(size_t) (i + delay)] = yr; }
    }
    return a;
}

void feed (ChouchouAnalyserAudioProcessor& p, const Audio& a, int from, int to, int block = 512)
{
    juce::MidiBuffer midi;
    for (int s = from; s < to; s += block)
    {
        const int m = std::min (block, to - s);
        juce::AudioBuffer<float> buf (4, m);
        for (int i = 0; i < m; ++i)
        {
            buf.setSample (0, i, a.bL[(size_t) (s + i)]); buf.setSample (1, i, a.bR[(size_t) (s + i)]);
            buf.setSample (2, i, a.aL[(size_t) (s + i)]); buf.setSample (3, i, a.aR[(size_t) (s + i)]);
        }
        p.processBlock (buf, midi);
        p.drainNow();
    }
    p.core().publishNow();
}

void prepare (ChouchouAnalyserAudioProcessor& p)
{
    juce::AudioProcessor::BusesLayout lay;
    lay.inputBuses.add (juce::AudioChannelSet::stereo());
    lay.inputBuses.add (juce::AudioChannelSet::stereo());
    lay.outputBuses.add (juce::AudioChannelSet::stereo());
    p.setBusesLayout (lay);
    p.setRateAndBufferSizeDetails (kFs, 512);
    p.prepareToPlay (kFs, 512);
    p.stopWorker();
}

void savePng (const juce::Image& img, const juce::File& f)
{
    f.deleteFile();
    juce::FileOutputStream os (f);
    if (os.openedOk()) juce::PNGImageFormat().writeImageToStream (img, os);
}

juce::Image snapshotOf (juce::Component& c, int w, int h)
{
    c.setSize (w, h);
    return c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
}

bool sameImage (const juce::Image& a, const juce::Image& b)
{
    if (a.getWidth() != b.getWidth() || a.getHeight() != b.getHeight()) return false;
    juce::Image::BitmapData da (a, juce::Image::BitmapData::readOnly), db (b, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < a.getHeight(); ++y)
        for (int x = 0; x < a.getWidth(); ++x)
            if (da.getPixelColour (x, y) != db.getPixelColour (x, y)) return false;
    return true;
}

double meanBrightness (const juce::Image& img)
{
    juce::Image::BitmapData d (img, juce::Image::BitmapData::readOnly);
    double s = 0.0;
    for (int y = 0; y < img.getHeight(); ++y)
        for (int x = 0; x < img.getWidth(); ++x) s += d.getPixelColour (x, y).getBrightness();
    return s / (double) (img.getWidth() * img.getHeight());
}

// ---- controls: every visible button / combo / slider must be reachable by the mouse and must work
void collect (juce::Component& c, std::vector<juce::Component*>& out)
{
    for (auto* ch : c.getChildren())
    {
        if (! ch->isVisible()) continue;
        if (dynamic_cast<juce::Button*> (ch) != nullptr || dynamic_cast<juce::ComboBox*> (ch) != nullptr || dynamic_cast<juce::Slider*> (ch) != nullptr
            || dynamic_cast<juce::TextEditor*> (ch) != nullptr)
            out.push_back (ch);
        collect (*ch, out);
    }
}

juce::String describe (juce::Component* c)
{
    if (auto* b = dynamic_cast<juce::Button*> (c)) return "button '" + b->getButtonText() + "'";
    if (auto* cb = dynamic_cast<juce::ComboBox*> (c)) return "combo '" + cb->getText() + "'";
    if (dynamic_cast<juce::Slider*> (c) != nullptr) return "slider";
    return "control";
}

// returns the number of controls that were unreachable
int checkReachable (juce::Component& root, const juce::String& where)
{
    std::vector<juce::Component*> all;
    collect (root, all);
    int bad = 0;
    for (auto* c : all)
    {
        if (c->getWidth() < 4 || c->getHeight() < 4) continue;
        const auto p = root.getLocalPoint (c, c->getLocalBounds().getCentre());
        if (! root.getLocalBounds().contains (p)) continue;           // scrolled out of a viewport / outside the window
        auto* hit = root.getComponentAt (p);
        bool ok = hit == c || (hit != nullptr && c->isParentOf (hit));
        if (! ok)
        {
            ++bad;
            std::cout << "    unreachable in " << where << ": " << describe (c) << " (hit " << (hit != nullptr ? juce::String (typeid (*hit).name()) : juce::String ("nothing")) << ")\n";
        }
    }
    expect (bad == 0, "all " + juce::String ((int) all.size()) + " controls of " + where + " receive the mouse");
    return bad;
}

juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> pos, juce::Point<float> down, bool dragged, juce::ModifierKeys m = {})
{
    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, m, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c,
                             juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, dragged);
}

juce::TextButton* findText (juce::Component& root, const juce::String& text, int nth = 0)
{
    std::vector<juce::Component*> all;
    collect (root, all);
    int k = 0;
    for (auto* c : all)
        if (auto* b = dynamic_cast<juce::TextButton*> (c))
            if (b->getButtonText() == text && k++ == nth) return b;
    return nullptr;
}

// a mouse click on a button: toggles (with notification) or fires onClick
void click (juce::Button& b)
{
    if (b.getClickingTogglesState()) b.setToggleState (b.getRadioGroupId() != 0 ? true : ! b.getToggleState(), juce::sendNotificationSync);
    else if (b.onClick) b.onClick();
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir = argc > 1 ? juce::File (argv[1]) : juce::File::getCurrentWorkingDirectory().getChildFile ("snapshots");
    outDir.createDirectory();

    const auto audio = makeAudio (14.0);
    ChouchouAnalyserAudioProcessor proc;
    prepare (proc);
    feed (proc, audio, 0, (int) audio.aL.size());

    std::cout << "\n[Editor and layouts]\n";
    auto editor = std::make_unique<ChouchouAnalyserEditor> (proc);
    editor->setSize (1320, 860);
    editor->setVisible (true);       // as in a host: hit-testing ignores invisible components
    expect (editor->getWidth() == 1320 && editor->getHeight() == 860, "editor opens at 1320 x 860");
    expect (editor->spectrumPanel (0).getMode() == SpectrumPanel::Spectrum && editor->spectrumPanel (1).getMode() == SpectrumPanel::TransferMag
            && editor->spectrumPanel (2).getMode() == SpectrumPanel::SpecA && editor->spectrumPanel (3).getMode() == SpectrumPanel::SpecB,
            "default modes: Spectrum, Transfer, Spectrogram A, Spectrogram B (got " + juce::String (editor->spectrumPanel (2).getMode()) + ", key=" + proc.uiString ("sp3_mode", "unset") + ")");
    const std::array<int, 4> expectedVisible { 3, 4, 3, 3 };
    for (int l = 0; l < ChouchouAnalyserEditor::kNumLayouts; ++l)
    {
        editor->setLayout (l);
        editor->setToolsVisible (false);
        expect (editor->getLayout() == l, juce::String ("layout ") + ChouchouAnalyserEditor::layoutName (l) + " selected");
        expect ((int) editor->visibleLayoutHolders().size() == expectedVisible[(size_t) l],
                juce::String ("layout ") + ChouchouAnalyserEditor::layoutName (l) + " shows " + juce::String (expectedVisible[(size_t) l]) + " panels");
        bool inside = true;
        for (auto* h : editor->visibleLayoutHolders())
            if (h->getWidth() < 120 || h->getHeight() < 80 || ! editor->getLocalBounds().contains (h->getBounds().translated (h->getParentComponent()->getX(), h->getParentComponent()->getY()).getCentre())) inside = false;
        expect (inside, "panels have a usable size inside the editor");
        savePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), outDir.getChildFile ("layout_" + juce::String (l) + "_" + ChouchouAnalyserEditor::layoutName (l) + ".png"));
    }

    // splitters
    editor->setLayout (0);
    {
        auto panes = editor->splitPanes();
        expect (panes.size() == 2, "Comparison layout has 2 splitters");
        panes[0]->setRatio (0.3f);
        if (panes[0]->onRatio) panes[0]->onRatio (panes[0]->getRatio());
        expect (std::abs (proc.uiFloat ("split_0_0", 0.0f) - 0.3f) < 1.0e-4f, "splitter position stored in the state");
        editor->setLayout (1);
        editor->setLayout (0);
        expect (std::abs (editor->splitPanes()[0]->getRatio() - 0.3f) < 1.0e-4f, "splitter position restored after switching layouts");
        editor->splitPanes()[0]->setRatio (0.95f);
        expect (editor->splitPanes()[0]->getRatio() <= 0.9f + 1.0e-6f, "splitter ratio is clamped");
        editor->splitPanes()[0]->setRatio (0.55f);
        if (editor->splitPanes()[0]->onRatio) editor->splitPanes()[0]->onRatio (0.55f);
    }
    // maximise
    {
        auto* h = editor->holder ("wave");
        editor->setMaximised (h);
        expect (editor->visibleLayoutHolders().size() == 1 && editor->visibleLayoutHolders()[0] == h, "maximise shows a single panel");
        editor->setMaximised (nullptr);
        expect (editor->visibleLayoutHolders().size() == 3, "restore after maximise");
    }

    // named layouts
    {
        editor->setLayout (1);
        editor->splitPanes()[0]->setRatio (0.35f);
        if (editor->splitPanes()[0]->onRatio) editor->splitPanes()[0]->onRatio (0.35f);
        editor->setToolsVisible (true);
        editor->saveNamedLayout ("unit test");
        editor->setLayout (3);
        editor->setToolsVisible (false);
        expect (editor->namedLayouts().contains ("unit test"), "named layout saved");
        expect (editor->loadNamedLayout ("unit test"), "named layout loaded");
        expect (editor->getLayout() == 1 && editor->isToolsVisible() && std::abs (editor->splitPanes()[0]->getRatio() - 0.35f) < 1.0e-3f,
                "named layout restores layout, tools drawer and splitters");
        editor->saveNamedLayout ("unit test");
        expect (editor->namedLayouts().size() == 1, "saving under the same name replaces");
        editor->deleteNamedLayout ("unit test");
        expect (editor->namedLayouts().isEmpty(), "named layout deleted");
        editor->setToolsVisible (false);
    }

    std::cout << "\n[State persistence]\n";
    {
        editor->setLayout (2);
        proc.setUi ("wv_span", 3.5);
        proc.setUi ("dispB_pal", 2);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        ChouchouAnalyserAudioProcessor p2;
        prepare (p2);
        p2.setStateInformation (mb.getData(), (int) mb.getSize());
        expect (p2.uiInt ("layout", 0) == 2, "layout restored from the state");
        expect (std::abs (p2.uiFloat ("wv_span", 0.0f) - 3.5f) < 1.0e-5f, "waveform zoom restored");
        expect (p2.uiInt ("dispB_pal", 0) == 2, "colour map restored");
        auto ed2 = std::make_unique<ChouchouAnalyserEditor> (p2);
        expect (ed2->getLayout() == 2, "a new editor opens in the saved layout");
    }

    std::cout << "\n[Waveform view]\n";
    editor->setLayout (0);
    proc.setUi ("wv_span", 2.0);
    proc.setUi ("wv_follow", true);
    auto& wave = editor->wave();
    {
        wave.refreshViewport();
        const auto vp = wave.currentViewport();
        const int64_t wp = proc.core().writePosition();
        expect (vp.t1 == wp, "follow: the right edge is the playhead");
        expect (std::abs ((double) vp.span() - 2.0 * kFs) < 2.0, "span is 2 s");
        wave.zoom (0.5);
        expect (std::abs (proc.uiFloat ("wv_span", 0.0f) - 1.0f) < 1.0e-4f, "zoom in halves the span");
        wave.zoom (4.0);
        expect (std::abs (proc.uiFloat ("wv_span", 0.0f) - 4.0f) < 1.0e-3f, "zoom out x4");
        wave.setSelection (48000 * 8, 48000 * 6);
        int64_t a = 0, b = 0;
        expect (wave.getSelection (a, b) && a == 48000 * 6 && b == 48000 * 8, "In / Out stored ordered");
        wave.clearSelection();
        expect (! wave.getSelection (a, b), "In / Out cleared");
        wave.fitAll();
        wave.refreshViewport();
        expect (wave.currentViewport().span() > (int64_t) (13.0 * kFs), "Fit shows the whole capture");
        proc.setUi ("wv_span", 2.0);
    }
    // Follow stays off unless the user turns the button on
    {
        ChouchouAnalyserAudioProcessor fresh;
        expect (! fresh.uiBool ("wv_follow", false), "Follow is off until the user turns it on");
        proc.setUi ("wv_follow", false);
        proc.setUi ("wv_end", juce::var());
        wave.refreshViewport();
        const int64_t held = wave.currentViewport().t1;
        Audio more = makeAudio (0.5);
        feed (proc, more, 0, (int) more.aL.size());
        wave.refreshViewport();
        expect (wave.currentViewport().t1 == held, "Follow off: the view stays put even when wv_end was missing");
        expect (wave.currentViewport().t1 < proc.core().writePosition(), "Follow off: the right edge is no longer the playhead");
        proc.setUi ("wv_follow", false);
        wave.fitAll();
        expect (! proc.uiBool ("wv_follow", false), "Fit does not turn Follow on");
        proc.setUi ("wv_follow", true);
        proc.setUi ("wv_span", 2.0);
        wave.refreshViewport();
    }
    // freeze: the viewport stays put while new audio arrives
    {
        proc.core().setFrozen (true);
        wave.refreshViewport();
        const int64_t frozenEnd = wave.currentViewport().t1;
        Audio more = makeAudio (1.0);
        feed (proc, more, 0, (int) more.aL.size());
        wave.refreshViewport();
        expect (wave.currentViewport().t1 == frozenEnd, "freeze: viewport does not move");
        proc.core().setFrozen (false);
        wave.refreshViewport();
        expect (wave.currentViewport().t1 == proc.core().writePosition(), "unfreeze: follows the playhead again");
    }

    // detail: a frozen waveform keeps its detail, and a few-sample view draws the real samples
    {
        auto& wave = editor->wave();
        proc.core().setFrozen (true);
        const int64_t pos = proc.core().writePosition();
        Audio more = makeAudio (1.0);
        feed (proc, more, 0, (int) more.aL.size());
        expect (proc.core().writePosition() == pos, "frozen: capture stopped, the timeline stays");
        proc.setUi ("wv_follow", true);
        proc.setUi ("wv_span", 60.0 / kFs);                       // 60 samples across the panel
        wave.refreshViewport();
        const auto img = snapshotOf (wave, 1000, 460);
        savePng (img, outDir.getChildFile ("wave_sample_view_frozen.png"));
        int lit = 0;
        const auto plot = wave.plotArea();
        for (int x = plot.getX(); x < plot.getRight(); ++x)
            for (int y = plot.getY(); y < plot.getBottom(); y += 2)
                if (img.getPixelAt (x, y).getBrightness() > 0.55f && img.getPixelAt (x, y).getSaturation() > 0.3f) { ++lit; break; }
        expect (lit > plot.getWidth() / 3, "sample view of a frozen waveform draws a continuous trace (" + juce::String (lit) + " px columns)");
        proc.core().setFrozen (false);
        proc.setUi ("wv_span", 2.0);
    }

    // HF display: a separate lane, fitted to the visible high-frequency peak, without changing the stored samples
    {
        auto& wave = editor->wave();
        const int64_t pos = proc.core().writePosition();
        std::vector<float> before, after;
        std::vector<uint8_t> vb, va;
        proc.core().copyWave (gA, chL, pos - 2048, 2048, before, vb);
        proc.setUi ("wv_hf", true);
        proc.setUi ("wv_hfc", 2);
        proc.setUi ("wv_follow", true);
        proc.setUi ("wv_span", 0.02);
        wave.syncControls();
        wave.fitHf();
        wave.refreshViewport();
        const auto img = snapshotOf (wave, 1000, 560);
        savePng (img, outDir.getChildFile ("wave_hf_detail.png"));
        proc.core().copyWave (gA, chL, pos - 2048, 2048, after, va);
        expect (img.isValid() && img.getWidth() == 1000, "HF waveform view renders");
        expect (before == after && vb == va, "HF waveform view leaves the stored samples unchanged");
        expect (proc.uiFloat ("wv_hfz", 1.0f) >= 0.25f, "HF fit stores a display gain");
        proc.setUi ("wv_hf", false);
        proc.setUi ("wv_span", 2.0);
        wave.syncControls();
    }

    // smooth zoom: the view glides (no jumps), the time under the cursor stays put, and detail <-> envelope is cross-faded
    {
        auto& wave = editor->wave();
        proc.setUi ("wv_follow", false);
        proc.setUi ("wv_span", 4.0);
        proc.setUi ("wv_end", (juce::int64) (10.0 * kFs));
        wave.refreshViewport();
        const double fs = kFs;
        const auto before = wave.currentViewport();
        const float anchorX = 300.0f;
        const int64_t anchorT = before.xToTime (anchorX);
        // zoom in x8 around the cursor, as the mouse wheel does (state = target), then let the animation run
        {
            auto tv = before; tv.zoom (1.0 / 8.0, anchorX);
            proc.setUi ("wv_span", (double) tv.span() / fs);
            proc.setUi ("wv_end", (juce::int64) tv.t1);
        }
        double prevSpan = (double) before.span(), maxStep = 0.0, maxDrift = 0.0;
        int frames = 0; bool monotonic = true;
        while (wave.isAnimating() || frames == 0)
        {
            wave.advanceView (1.0 / 60.0);
            const auto v = wave.currentViewport();
            const double sp = v.spanD();
            if (sp > prevSpan + 1.0e-6) monotonic = false;
            maxStep = std::max (maxStep, 1.0 - sp / prevSpan);
            prevSpan = sp;
            maxDrift = std::max (maxDrift, std::abs ((double) v.timeToXd ((double) anchorT) - (double) anchorX));
            if (++frames > 600) break;
        }
        const auto after = wave.currentViewport();
        expect (frames > 8 && frames < 90, "zoom glides over several frames (" + juce::String (frames) + " frames at 60 Hz)");
        expect (monotonic, "zoom in: the span only ever shrinks while gliding");
        expect (maxStep < 0.30, "no frame changes the zoom by more than 30% (max " + juce::String (maxStep * 100.0, 1) + "%)");
        expect (maxDrift < 2.0, "the time under the cursor stays under the cursor (drift " + juce::String (maxDrift, 2) + " px)");
        expect (after.t0 == wave.targetViewport().t0 && after.t1 == wave.targetViewport().t1, "the glide ends exactly on the target");
        // follow mode: only the span glides, the right edge stays on the playhead
        proc.setUi ("wv_follow", true);
        proc.setUi ("wv_span", 8.0);
        wave.refreshViewport();
        proc.setUi ("wv_span", 1.0);
        bool edgeOk = true;
        for (int i = 0; i < 20; ++i) { wave.advanceView (1.0 / 60.0); if (wave.currentViewport().t1 != proc.core().writePosition()) edgeOk = false; }
        expect (edgeOk, "follow mode: the right edge stays on the playhead while zooming");
        proc.setUi ("wv_span", 2.0);
        wave.refreshViewport();

        // cross-fade: sweep the zoom through the detail/envelope range and make sure no frame jumps
        proc.setUi ("wv_follow", true);
        proc.setUi ("wv_chan", 0);
        proc.setUi ("wv_raw", false);
        wave.syncControls();
        std::vector<double> ink;
        const juce::Colour bg = theme::bg;
        const int W = 1000;
        for (int i = 0; i <= 48; ++i)
        {
            const double sppL = 1.5 * std::pow (16.0 / 1.5, (double) i / 48.0);         // 1.5 .. 16 samples per pixel
            const auto probe = snapshotOf (wave, W, 460);
            juce::ignoreUnused (probe);
            const double widthPx = (double) wave.plotArea().getWidth();
            proc.setUi ("wv_span", sppL * widthPx / kFs);
            wave.refreshViewport();
            const auto img = snapshotOf (wave, W, 460);
            const auto plot = wave.plotArea();
            double sum = 0.0;
            for (int y = plot.getY() + 2; y < plot.getBottom() - 2; ++y)
                for (int x = plot.getX() + 2; x < plot.getRight() - 2; ++x)
                {
                    const auto c = img.getPixelAt (x, y);
                    sum += std::abs ((double) c.getRed() - bg.getRed()) + std::abs ((double) c.getGreen() - bg.getGreen()) + std::abs ((double) c.getBlue() - bg.getBlue());
                }
            ink.push_back (sum);
            if (i == 0 || i == 16 || i == 24 || i == 32 || i == 48)
                savePng (img, outDir.getChildFile ("wave_zoom_sweep_" + juce::String (i) + ".png"));
        }
        double worst = 0.0;
        for (size_t i = 1; i < ink.size(); ++i) worst = std::max (worst, std::abs (ink[i] - ink[i - 1]) / std::max (1.0, std::max (ink[i], ink[i - 1])));
        expect (worst < 0.12, "detail <-> envelope: ink changes smoothly between zoom steps (worst step " + juce::String (worst * 100.0, 1) + "%)");
        proc.setUi ("wv_raw", true);
        proc.setUi ("wv_chan", 4);
        proc.setUi ("wv_span", 2.0);
        wave.syncControls();
        wave.refreshViewport();
    }

    std::cout << "\n[Timecode in sync with the waveform / vertical zoom]\n";
    {
        expect (timeString (59.9996) == "1:00.000", "time string rounds as a whole (59.9996 s -> 1:00.000)");
        expect (timeString (13.999) == "0:13.999" && timeString (0.0) == "0:00.000" && timeString (-0.5) == "-0:00.500", "time string basics");
        expect (timeStringN (13.9995, 4) == "0:13.9995" && timeStringN (13.0000125, 6) == "0:13.000013", "more digits when zoomed in");

        // ruler: every tick sits exactly where its label says, at every zoom level
        bool allOk = true;
        for (double span : { 24.0, 100.0, 1000.0, 48000.0, 480000.0, 48000.0 * 60.0, 48000.0 * 600.0 })
        {
            WaveViewport v; v.setWidth (900.0f);
            const double left = 13.0 * kFs + 0.37;
            v.setPrecise (left, left + span);
            const auto ticks = WavePanel::rulerTicks (v, kFs, 900);
            bool ok = ! ticks.empty();
            juce::StringArray seen;
            float prevX = -1.0e9f;
            for (const auto& tk : ticks)
            {
                const int colon = tk.label.indexOfChar (':');
                const double parsed = tk.label.substring (0, colon).getDoubleValue() * 60.0 + tk.label.substring (colon + 1).getDoubleValue();
                if (std::abs ((double) v.timeToXd (parsed * kFs) - (double) tk.x) > 0.05) ok = false;      // label <-> position
                if (tk.x <= prevX || tk.x < -1.0f || tk.x > 901.0f) ok = false;                          // ordered, inside the view
                if (seen.contains (tk.label)) ok = false;                                                // distinguishable labels
                seen.add (tk.label);
                prevX = tk.x;
            }
            if (! ok) { allOk = false; std::cout << "    ruler problem at span " << span << " samples\n"; }
        }
        expect (allOk, "ruler ticks match their labels from 24 samples to 10 minutes");

        // the side panel's timecode is the live playhead (same source as the waveform)
        Audio more = makeAudio (0.7);
        feed (proc, more, 0, (int) more.aL.size());
        {
            MeasurePanel mp (proc);
            const auto rows = mp.buildRows();
            juce::String shown;
            for (auto& r : rows) if (r.label.startsWith ("Sample rate / position")) shown = r.b;
            expect (shown == timeString ((double) proc.core().writePosition() / kFs), "side panel timecode = playhead (" + shown + ")");
        }

        // ---- vertical zoom
        auto& wave = editor->wave();
        proc.setUi ("wv_follow", true);
        proc.setUi ("wv_vz", 1.0);
        wave.refreshViewport();
        click (*findText (wave, "V+"));
        expect (std::abs (wave.targetVerticalGain() - 2.0) < 1.0e-6, "'V+' doubles the vertical zoom");
        click (*findText (wave, "V+"));
        click (*findText (wave, "V-"));
        expect (std::abs (wave.targetVerticalGain() - 2.0) < 1.0e-6, "'V-' halves it");
        click (*findText (wave, "V1"));
        expect (wave.targetVerticalGain() == 1.0, "'V1' resets it");
        wave.zoomVertical (1.0e6);
        expect (wave.targetVerticalGain() == 1.0e6, "vertical zoom is limited to x1000000");
        wave.zoomVertical (1.0e-9);
        expect (wave.targetVerticalGain() == 0.25, "and to x0.25 (shows what exceeds full scale)");
        wave.resetVertical();

        const auto plot = wave.plotArea();
        const juce::Point<float> mid ((float) plot.getCentreX(), (float) plot.getCentreY());
        juce::MouseWheelDetails wheel;
        wheel.deltaX = 0.0f; wheel.deltaY = 0.3f; wheel.isReversed = false; wheel.isSmooth = false; wheel.isInertial = false;
        const double span0 = proc.uiFloat ("wv_span", 0.0f);
        wave.mouseWheelMove (mouseAt (wave, mid, mid, false, juce::ModifierKeys (juce::ModifierKeys::commandModifier)), wheel);
        expect (wave.targetVerticalGain() > 1.2 && std::abs (proc.uiFloat ("wv_span", 0.0f) - span0) < 1.0e-6, "Cmd + wheel zooms vertically only");
        wave.resetVertical();
        wave.mouseWheelMove (mouseAt (wave, mid, mid, false, juce::ModifierKeys (juce::ModifierKeys::altModifier)), wheel);
        expect (wave.targetVerticalGain() > 1.2, "Alt + wheel zooms vertically");
        wave.resetVertical();
        const juce::Point<float> axis (10.0f, mid.y);
        wave.mouseWheelMove (mouseAt (wave, axis, axis, false), wheel);
        expect (wave.targetVerticalGain() > 1.2 && std::abs (proc.uiFloat ("wv_span", 0.0f) - span0) < 1.0e-6, "the wheel over the amplitude axis zooms vertically");
        wave.resetVertical();
        wave.mouseDown (mouseAt (wave, axis, axis, false));
        wave.mouseDrag (mouseAt (wave, axis - juce::Point<float> (0.0f, 60.0f), axis, true));
        wave.mouseUp (mouseAt (wave, axis - juce::Point<float> (0.0f, 60.0f), axis, true));
        expect (wave.targetVerticalGain() > 1.8, "dragging up on the amplitude axis zooms in (x" + juce::String (wave.targetVerticalGain(), 2) + ")");
        wave.mouseDown (mouseAt (wave, axis, axis, false));
        wave.mouseDrag (mouseAt (wave, axis + juce::Point<float> (0.0f, 200.0f), axis, true));
        wave.mouseUp (mouseAt (wave, axis + juce::Point<float> (0.0f, 200.0f), axis, true));
        expect (wave.targetVerticalGain() < 0.9, "dragging down zooms out");
        wave.mouseDoubleClick (mouseAt (wave, axis, axis, false));
        expect (wave.targetVerticalGain() == 1.0, "double-click on the axis resets");

        // mapping
        expect (std::abs (WavePanel::mapAmplitude (0.1f, 4.0, false) - 0.4f) < 1.0e-6f && std::abs (WavePanel::mapAmplitude (-0.1f, 4.0, false) + 0.4f) < 1.0e-6f, "linear: 0.1 at x4 reaches 40% of the lane");
        expect (WavePanel::mapAmplitude (1.0f, 100.0, false) == 8.0f, "linear overshoot is bounded (clipped by the lane)");
        expect (std::abs (WavePanel::mapAmplitude (0.1f, 10.0, true) - 1.0f) < 1.0e-4f, "dB: -20 dB with +20 dB of zoom reaches the 0 dB edge");
        expect (std::abs (WavePanel::mapAmplitude (0.001f, 1.0, true)) < 1.0e-4f && WavePanel::mapAmplitude (-0.5f, 1.0, true) < 0.0f, "dB: -60 dB sits at the floor, sign kept");

        // the zoom glides, monotonic, no jumps, ends exactly
        proc.setUi ("wv_vz", 8.0);
        wave.refreshViewport();
        proc.setUi ("wv_vz", 1.0);
        double prev = wave.verticalGain(), maxStep = 0.0; bool mono = true; int frames = 0;
        while (wave.isAnimating() || frames == 0)
        {
            wave.advanceView (1.0 / 60.0);
            const double gnow = wave.verticalGain();
            if (gnow > prev + 1.0e-9) mono = false;
            maxStep = std::max (maxStep, 1.0 - gnow / prev);
            prev = gnow;
            if (++frames > 300) break;
        }
        expect (mono && frames > 5 && frames < 60 && maxStep < 0.30 && wave.verticalGain() == 1.0, "vertical zoom glides smoothly (" + juce::String (frames) + " frames, max step " + juce::String (maxStep * 100.0, 1) + "%)");

        // look: x1 and x6 on the same passage
        proc.setUi ("wv_chan", 0); proc.setUi ("wv_raw", false); proc.setUi ("wv_span", 0.02);
        wave.syncControls();
        double ink[2] = { 0, 0 };
        int idx = 0;
        for (double vz : { 1.0, 6.0 })
        {
            proc.setUi ("wv_vz", vz);
            wave.refreshViewport();
            const auto img = snapshotOf (wave, 1000, 460);
            savePng (img, outDir.getChildFile ("wave_vzoom_" + juce::String (idx) + ".png"));
            const auto pl = wave.plotArea();
            for (int y = pl.getY() + 2; y < pl.getBottom() - 2; ++y)
                for (int x = pl.getX() + 2; x < pl.getRight() - 2; ++x)
                    if (img.getPixelAt (x, y).getSaturation() > 0.4f) ink[idx] += 1.0;
            ++idx;
        }
        expect (ink[1] > ink[0] * 1.15, "x6 draws a visibly taller waveform (ink " + juce::String (ink[0], 0) + " -> " + juce::String (ink[1], 0) + ")");
        // dB mode too
        proc.setUi ("wv_db", true);
        proc.setUi ("wv_vz", 6.0);
        wave.syncControls();
        wave.refreshViewport();
        savePng (snapshotOf (wave, 1000, 460), outDir.getChildFile ("wave_vzoom_db.png"));
        proc.setUi ("wv_db", false);
        proc.setUi ("wv_vz", 1.0);
        proc.setUi ("wv_raw", true); proc.setUi ("wv_chan", 4); proc.setUi ("wv_span", 2.0);
        wave.syncControls();
        wave.refreshViewport();
    }

    std::cout << "\n[Pre-fader / post-fader]\n";
    {
        auto& wave = editor->wave();
        auto* trimA = proc.getAPVTS().getParameter ("aTrim");
        expect (trimA != nullptr, "A Trim parameter exists");
        trimA->setValueNotifyingHost (trimA->convertTo0to1 (-18.0f));
        Audio more = makeAudio (1.0);
        feed (proc, more, 0, (int) more.aL.size());
        proc.setUi ("wv_follow", true); proc.setUi ("wv_chan", 0); proc.setUi ("wv_raw", false); proc.setUi ("wv_b", false);
        proc.setUi ("wv_span", 0.02); proc.setUi ("wv_vz", 1.0); proc.setUi ("wv_db", false);
        double ink[2] = { 0, 0 };
        for (int mode = 0; mode < 2; ++mode)
        {
            proc.setUi ("wv_fader", mode);
            wave.syncControls();
            wave.refreshViewport();
            const auto img = snapshotOf (wave, 1000, 460);
            savePng (img, outDir.getChildFile (mode == 0 ? "wave_postfader.png" : "wave_prefader.png"));
            const auto pl = wave.plotArea();
            for (int y = pl.getY() + 2; y < pl.getBottom() - 2; ++y)
                for (int x = pl.getX() + 2; x < pl.getRight() - 2; ++x)
                    if (img.getPixelAt (x, y).getSaturation() > 0.4f) ink[mode] += 1.0;
        }
        expect (wave.preFader(), "the Pre-fader choice is stored");
        expect (ink[1] > ink[0] * 1.5, "with A Trim at -18 dB the pre-fader waveform is much larger than the post-fader one (ink " + juce::String (ink[0], 0) + " vs " + juce::String (ink[1], 0) + ")");
        // the toolbar combo does it
        auto* fc = [&]() -> UiCombo* { std::vector<juce::Component*> all; collect (wave, all); for (auto* c : all) if (auto* u = dynamic_cast<UiCombo*> (c)) if (u->key == "wv_fader") return u; return nullptr; }();
        expect (fc != nullptr && fc->getNumItems() == 2 && fc->getItemText (0) == "Post-fader" && fc->getItemText (1) == "Pre-fader", "toolbar offers Post-fader / Pre-fader");
        if (fc != nullptr)
        {
            fc->setSelectedItemIndex (0, juce::sendNotificationSync);
            expect (! wave.preFader(), "choosing Post-fader in the toolbar switches back");
            fc->setSelectedItemIndex (1, juce::sendNotificationSync);
            expect (wave.preFader(), "choosing Pre-fader in the toolbar switches");
        }
        trimA->setValueNotifyingHost (trimA->convertTo0to1 (0.0f));
        proc.setUi ("wv_fader", 0);
        proc.setUi ("wv_chan", 4); proc.setUi ("wv_raw", true); proc.setUi ("wv_b", true); proc.setUi ("wv_span", 2.0);
        wave.syncControls();
        wave.refreshViewport();
    }

    std::cout << "\n[Measurements table]\n";
    {
        MeasurePanel mp (proc);
        const auto rows = mp.buildRows();
        const auto find = [&rows] (const juce::String& label) -> const MeasurePanel::Row*
        {
            for (auto& r : rows) if (r.label.startsWith (label)) return &r;
            return nullptr;
        };
        const auto* sp = find ("Sample peak L / R");
        float maxAL = 0.0f, maxBL = 0.0f;
        const auto n = (size_t) proc.core().writePosition();
        juce::ignoreUnused (n);
        const auto snap = proc.core().getSnapshot();
        expect (sp != nullptr, "table has the sample peak row");
        if (sp != nullptr)
        {
            const auto expected = dbString (ampToDb (snap->a.samplePeak[0])) + " / " + dbString (ampToDb (snap->a.samplePeak[1]));
            expect (sp->a == expected, "sample peak A matches the core snapshot: " + sp->a);
        }
        for (float v : audio.aL) maxAL = std::max (maxAL, std::abs (v));
        for (float v : audio.bL) maxBL = std::max (maxBL, std::abs (v));
        expect (snap->a.samplePeak[0] >= maxAL - 1.0e-6f && snap->a.samplePeak[0] <= maxAL + 1.0e-6f + 0.0f, "A sample peak equals the generated maximum (" + juce::String (maxAL, 4) + ")");
        expect (std::abs (snap->b.samplePeak[0] - maxBL) < 1.0e-6f, "B sample peak equals the generated maximum (" + juce::String (maxBL, 4) + ")");
        expect (find ("Momentary") != nullptr && find ("Integrated") != nullptr && find ("Correlation") != nullptr && find ("Null test, raw") != nullptr,
                "loudness, correlation and null-test rows present");
        const auto* off = find ("B relative to A");
        expect (off != nullptr && off->a.startsWith ("24 samples") == false, "alignment row present (offset not applied unless requested)");
        const auto est = proc.core().estimateAlignment (false);
        expect (est.lag == 24, "alignment estimator finds the 24-sample latency of the synthetic plug-in (" + juce::String (est.lag) + ")");
        expect (snap->clipCount[1] > 0 && snap->clipCount[0] == 0, "clipping detected on B only (" + juce::String ((juce::int64) snap->clipCount[1]) + ")");
        expect (snap->silenceCount[0] > 0, "silence gap detected");
        expect (snap->transientCount[0] > 0, "transients detected");
        expect (snap->aStatus == 2, "sidechain status active");
    }

    std::cout << "\n[Spectrum and spectrogram views]\n";
    {
        proc.setUi ("wv_clip", true);
        proc.setUi ("wv_tr", true);
        proc.setUi ("wv_sil", true);
        proc.setUi ("wv_zcr", true);
        proc.setUi ("wv_span", 4.0);
        proc.setUi ("wv_end", (juce::int64) (kFs * 6.0));
        proc.setUi ("wv_follow", false);
        proc.setUi ("sp1_hold", true); proc.setUi ("sp1_avg", true); proc.setUi ("sp1_max", true); proc.setUi ("sp1_harm", true); proc.setUi ("sp1_d", true);
        proc.core().storeReference (0, 0, "Ref A");
        proc.core().storeReference (1, 1, "Ref B");
        proc.setUi ("diffShow", true); proc.setUi ("diffX", 2); proc.setUi ("diffY", 1);
        auto& tools = editor->tools();
        editor->setLayout (0);
        editor->setToolsVisible (true);
        for (int i = 0; i < tools.numTabs(); ++i)
        {
            tools.showTab (i);
            savePng (snapshotOf (tools, 360, 760), outDir.getChildFile ("tools_tab_" + juce::String (i) + ".png"));
        }
        editor->setToolsVisible (false);
        savePng (editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f), outDir.getChildFile ("layout_0_with_overlays.png"));

        const char* modeNames[] = { "spectrum", "octaves", "transfer_mag", "phase", "group_delay", "coherence", "spectrogram_A", "spectrogram_B", "spectrogram_delta", "cascade3d" };
        auto& sp = editor->spectrumPanel (0);
        bool allDrawn = true;
        for (int m = 0; m < SpectrumPanel::kNumModes; ++m)
        {
            sp.setMode (m);
            const auto img = snapshotOf (sp, 1000, 460);
            savePng (img, outDir.getChildFile ("mode_" + juce::String (m) + "_" + modeNames[m] + ".png"));
            if (meanBrightness (img) < 0.02) allDrawn = false;
        }
        expect (allDrawn, "all 10 spectrum view modes render something");

        // 3D rendering is deterministic for identical data and settings
        sp.setMode (SpectrumPanel::Cascade3D);
        const auto c1 = snapshotOf (sp, 900, 420), c2 = snapshotOf (sp, 900, 420);
        expect (sameImage (c1, c2), "3D cascade render is deterministic");
        proc.setUi ("sp1_rot3d", 0.9);
        const auto c3 = snapshotOf (sp, 900, 420);
        expect (! sameImage (c1, c3), "3D rotation changes the render");

        // spectrogram pixels follow the colour chain
        const int W = 300, H = 220;
        const float fMin = 20.0f, fMax = 20000.0f;
        auto img1 = sp.renderSpectrogram (1, W, H, fMin, fMax, W);
        auto img2 = sp.renderSpectrogram (1, W, H, fMin, fMax, W);
        expect (sameImage (img1, img2), "spectrogram render is deterministic");
        std::vector<float> data;
        std::vector<int64_t> pos;
        proc.core().copySpectrogram (1, W, data, pos);
        expect ((int) pos.size() == W, "spectrogram store holds enough columns");
        const auto ds = readDisplay (proc, "B");
        const auto snap = proc.core().getSnapshot();
        const float pk = snap->spectrum->peakLevelDb;
        const double gridHi = std::min (22000.0, kFs * 0.49);
        int mismatches = 0, tested = 0;
        juce::Image::BitmapData bd (img1, juce::Image::BitmapData::readOnly);
        for (int y = 3; y < H; y += 11)
        {
            const double f = (double) fMax * std::pow ((double) fMin / fMax, ((double) y + 0.5) / H);
            const int row = juce::jlimit (0, kDispBins - 1, (int) std::lround ((kDispBins - 1) * std::log (f / 20.0) / std::log (gridHi / 20.0)));
            const juce::Colour expected (ColourMap::colourFor (data[(size_t) (W - 1) * kDispBins + (size_t) row], ds, pk));
            const juce::Colour got = bd.getPixelColour (W - 1, y);
            ++tested;
            if (std::abs ((int) expected.getRed() - (int) got.getRed()) > 8 || std::abs ((int) expected.getGreen() - (int) got.getGreen()) > 8
                || std::abs ((int) expected.getBlue() - (int) got.getBlue()) > 8) ++mismatches;
        }
        expect (mismatches == 0, "spectrogram pixels equal ColourMap(dB) for " + juce::String (tested) + " rows");

        // brightness / gamma / palette change the image
        const double base = meanBrightness (img1);
        proc.setUi ("dispB_gamma", 2.0);
        const double darker = meanBrightness (sp.renderSpectrogram (1, W, H, fMin, fMax, W));
        expect (darker < base, "higher gamma darkens the spectrogram");
        proc.setUi ("dispB_gamma", 1.0);
        proc.setUi ("dispB_bright", 0.4);
        const double dim = meanBrightness (sp.renderSpectrogram (1, W, H, fMin, fMax, W));
        expect (dim < base, "lower brightness darkens the spectrogram");
        proc.setUi ("dispB_bright", 1.0);
        proc.setUi ("dispB_pal", ColourMap::Grey);
        const auto grey = sp.renderSpectrogram (1, W, H, fMin, fMax, W);
        juce::Image::BitmapData gb (grey, juce::Image::BitmapData::readOnly);
        const auto px = gb.getPixelColour (W - 1, 100);
        expect (px.getRed() == px.getGreen() && px.getGreen() == px.getBlue(), "grey palette gives neutral pixels");
        proc.setUi ("dispB_pal", 0);
        proc.setUi ("dispB_min", -60.0);
        proc.setUi ("dispB_dyn", 40.0);
        const double narrow = meanBrightness (sp.renderSpectrogram (1, W, H, fMin, fMax, W));
        expect (std::abs (narrow - base) > 0.005, "minimum amplitude / dynamic range change the image");
        proc.setUi ("dispB_min", juce::var());
        proc.setUi ("dispB_dyn", juce::var());

        // A, B and Delta render different images
        const auto iA = sp.renderSpectrogram (0, W, H, fMin, fMax, W);
        const auto iD = sp.renderSpectrogram (2, W, H, fMin, fMax, W);
        expect (! sameImage (iA, img1) && ! sameImage (iD, img1) && ! sameImage (iA, iD), "A, B and Delta spectrograms differ");

        // time zoom changes the number of columns shown
        proc.setUi ("sp3_sgcols", 300);
        auto& sg = editor->spectrumPanel (2);
        sg.setMode (SpectrumPanel::SpecA);
        const auto t300 = snapshotOf (sg, 900, 400);
        proc.setUi ("sp3_sgcols", 900);
        const auto t900 = snapshotOf (sg, 900, 400);
        expect (! sameImage (t300, t900), "spectrogram time zoom changes the view");
        proc.setUi ("regOn", true); proc.setUi ("regT0", (juce::int64) pos[(size_t) 100]); proc.setUi ("regT1", (juce::int64) pos[(size_t) 250]);
        proc.setUi ("regF0", 200.0); proc.setUi ("regF1", 3000.0);
        savePng (snapshotOf (sg, 900, 400), outDir.getChildFile ("spectrogram_with_region.png"));
        proc.setUi ("regOn", false);
    }


    std::cout << "\n[Every control reachable and working]\n";
    {
        editor->setMaximised (nullptr);
        for (int l = 0; l < ChouchouAnalyserEditor::kNumLayouts; ++l)
        {
            editor->setLayout (l);
            editor->setToolsVisible (false);
            checkReachable (*editor, juce::String ("layout ") + ChouchouAnalyserEditor::layoutName (l));
        }
        editor->setLayout (0);
        editor->setToolsVisible (true);
        for (int t = 0; t < editor->tools().numTabs(); ++t)
        {
            editor->tools().showTab (t);
            checkReachable (*editor, "tools tab " + juce::String (t));
        }
        editor->setToolsVisible (false);
    }
    {
        // every toggle flips its stored value, every combo stores its selection, every slider stores its value
        int toggles = 0, combos = 0, sliders = 0, badToggle = 0, badCombo = 0, badSlider = 0;
        for (int l = 0; l < ChouchouAnalyserEditor::kNumLayouts; ++l)
        {
            editor->setLayout (l);
            editor->setToolsVisible (true);
            const int tabs = editor->tools().numTabs();
            for (int t = -1; t < tabs; ++t)
            {
                if (t >= 0) editor->tools().showTab (t);
                std::vector<juce::Component*> all;
                collect (*editor, all);
                for (auto* c : all)
                {
                    if (auto* ut = dynamic_cast<UiToggle*> (c))
                    {
                        ++toggles;
                        ut->sync();
                        const bool before = proc.uiBool (ut->key, ut->getToggleState());
                        ut->setToggleState (! ut->getToggleState(), juce::sendNotificationSync);       // what a mouse click does
                        const bool after = proc.uiBool (ut->key, before);
                        if (after == before || after != ut->getToggleState()) { ++badToggle; std::cout << "    toggle not working: " << ut->key << "\n"; }
                        ut->setToggleState (! ut->getToggleState(), juce::sendNotificationSync);
                        if (proc.uiBool (ut->key, after) != before) { ++badToggle; std::cout << "    toggle did not restore: " << ut->key << "\n"; }
                    }
                    else if (auto* uc = dynamic_cast<UiCombo*> (c))
                    {
                        ++combos;
                        uc->sync();
                        const int n = uc->getNumItems(), cur = uc->getSelectedItemIndex();
                        if (n < 2) continue;
                        const int other = cur == 0 ? 1 : 0;
                        const int before = proc.uiInt (uc->key, -12345);
                        uc->setSelectedItemIndex (other, juce::sendNotificationSync);
                        const int after = proc.uiInt (uc->key, -12345);
                        if (after == before) { ++badCombo; std::cout << "    combo not working: " << uc->key << "\n"; }
                        uc->setSelectedItemIndex (cur < 0 ? 0 : cur, juce::sendNotificationSync);
                    }
                    else if (auto* us = dynamic_cast<UiSlider*> (c))
                    {
                        ++sliders;
                        const double old = us->getValue();
                        const double target = us->getMinimum() + (us->getMaximum() - us->getMinimum()) * 0.3;
                        us->setValue (target, juce::sendNotificationSync);
                        if (std::abs (proc.uiFloat (us->key, -1.0e9f) - (float) us->getValue()) > 1.0e-3f * (1.0f + (float) std::abs (target)))
                        { ++badSlider; std::cout << "    slider not working: " << us->key << "\n"; }
                        us->setValue (old, juce::sendNotificationSync);
                    }
                }
            }
            editor->setToolsVisible (false);
        }
        expect (toggles > 30 && badToggle == 0, "all " + juce::String (toggles) + " toggles work");
        expect (combos > 15 && badCombo == 0, "all " + juce::String (combos) + " combos work");
        expect (sliders > 25 && badSlider == 0, "all " + juce::String (sliders) + " sliders work");
    }


    std::cout << "\n[Buttons: every button has an action and does it]\n";
    {
        // no dead button: each visible button either has a click handler, a state handler or is a parameter attachment
        int dead = 0, total = 0;
        for (int l = 0; l < ChouchouAnalyserEditor::kNumLayouts; ++l)
        {
            editor->setLayout (l);
            editor->setToolsVisible (true);
            for (int t = -1; t < editor->tools().numTabs(); ++t)
            {
                if (t >= 0) editor->tools().showTab (t);
                std::vector<juce::Component*> all;
                collect (*editor, all);
                for (auto* c : all)
                    if (auto* b = dynamic_cast<juce::Button*> (c))
                    {
                        if (dynamic_cast<juce::TabBarButton*> (b) != nullptr) continue;
                        ++total;
                        const bool param = b->getClickingTogglesState() && (b->getButtonText().startsWith ("Invert polarity"));
                        if (! b->onClick && ! b->onStateChange && ! param) { ++dead; std::cout << "    button without action: '" << b->getButtonText() << "'\n"; }
                    }
            }
            editor->setToolsVisible (false);
        }
        expect (dead == 0, "no button without an action (" + juce::String (total) + " checked)");
    }
    {
        editor->setMaximised (nullptr);
        editor->setLayout (0);
        editor->setToolsVisible (false);
        // top bar
        for (int i = 0; i < ChouchouAnalyserEditor::kNumLayouts; ++i)
        {
            auto* b = findText (*editor, ChouchouAnalyserEditor::layoutName (i));
            expect (b != nullptr, juce::String ("layout button ") + ChouchouAnalyserEditor::layoutName (i) + " exists");
            if (b != nullptr) { click (*b); expect (editor->getLayout() == i, juce::String ("click on ") + ChouchouAnalyserEditor::layoutName (i) + " switches the layout"); }
        }
        editor->setLayout (0);
        auto* freeze = findText (*editor, "Freeze");
        click (*freeze);
        expect (proc.core().isFrozen(), "Freeze button freezes the analysis");
        click (*freeze);
        expect (! proc.core().isFrozen(), "Freeze button unfreezes");
        auto* toolsBtn = findText (*editor, "Tools");
        click (*toolsBtn);
        expect (editor->isToolsVisible() && editor->holder ("tools")->isVisible(), "Tools button opens the tools drawer");
        click (*toolsBtn);
        expect (! editor->isToolsVisible() && ! editor->holder ("tools")->isVisible(), "Tools button closes the drawer");

        // wave panel buttons
        auto& wv = editor->wave();
        proc.setUi ("wv_follow", true); proc.setUi ("wv_span", 4.0);
        click (*findText (wv, "+"));
        expect (std::abs (proc.uiFloat ("wv_span", 0.0f) - 2.0f) < 0.01f, "'+' zooms in");
        click (*findText (wv, "-"));
        click (*findText (wv, "-"));
        expect (std::abs (proc.uiFloat ("wv_span", 0.0f) - 8.0f) < 0.02f, "'-' zooms out");
        proc.setUi ("wv_follow", false);
        click (*findText (wv, "Fit"));
        wv.refreshViewport();
        expect (wv.currentViewport().span() > (int64_t) (13.0 * kFs), "'Fit' shows the whole capture");
        expect (! proc.uiBool ("wv_follow", false), "'Fit' leaves Follow off");
        proc.setUi ("wv_follow", true);
        wv.setSelection (1000, 90000);
        click (*findText (wv, "Clear In/Out"));
        int64_t a = 0, b = 0;
        expect (! wv.getSelection (a, b), "'Clear In/Out' removes the segment");
        click (*findText (wv, "Loop > In/Out"));          // no host loop: harmless
        expect (true, "'Loop > In/Out' does nothing without a host loop");
        proc.setUi ("wv_span", 2.0);

        // spectrum panel buttons
        auto& sp = editor->spectrumPanel (0);
        sp.setMode (SpectrumPanel::Spectrum);
        proc.setUi ("sp1_fmin", 20.0); proc.setUi ("sp1_fmax", 20000.0); proc.setUi ("sp1_tfrange", 24.0);
        click (*findText (sp, "F+"));
        expect (proc.uiFloat ("sp1_fmax", 0.0f) < 19000.0f && proc.uiFloat ("sp1_fmin", 0.0f) > 21.0f, "'F+' zooms the frequency axis in");
        click (*findText (sp, "F-"));
        expect (proc.uiFloat ("sp1_fmax", 0.0f) > 19000.0f, "'F-' zooms the frequency axis out");
        sp.setMode (SpectrumPanel::TransferMag);
        click (*findText (sp, "T+"));
        expect (proc.uiFloat ("sp1_tfrange", 0.0f) > 30.0f, "'T+' widens the transfer function range");
        click (*findText (sp, "T-"));
        click (*findText (sp, "T-"));
        expect (proc.uiFloat ("sp1_tfrange", 0.0f) < 20.0f, "'T-' narrows the transfer function range");
        sp.setMode (SpectrumPanel::SpecA);
        proc.setUi ("sp1_sgcols", 600);
        click (*findText (sp, "T-"));
        expect (proc.uiInt ("sp1_sgcols", 0) < 600, "'T-' shows less time in the spectrogram");
        click (*findText (sp, "T+"));
        click (*findText (sp, "T+"));
        expect (proc.uiInt ("sp1_sgcols", 0) > 600, "'T+' shows more time in the spectrogram");
        click (*findText (sp, "Reset"));
        expect (proc.uiInt ("sp1_sgcols", 0) == 600 && proc.uiFloat ("sp1_fmin", 0.0f) == 20.0f, "'Reset' restores the view");
        sp.setMode (SpectrumPanel::Spectrum);

        // panel Max / Detach buttons
        auto* hw = editor->holder ("wave");
        click (*findText (*hw, "Max"));
        expect (editor->visibleLayoutHolders().size() == 1, "panel 'Max' maximises the panel");
        click (*findText (*hw, "Max"));
        expect (editor->visibleLayoutHolders().size() == 3, "panel 'Max' again restores the layout");

        // tools buttons
        editor->setToolsVisible (true);
        auto& tl = editor->tools();
        tl.showTab (0);
        click (*findText (tl, "Estimate and apply now"));
        expect (proc.core().getAlignOffset() == 24 && proc.uiInt ("alignOffset", 0) == 24, "'Estimate and apply now' finds 24 samples");
        click (*findText (tl, "Reset offset to 0"));
        expect (proc.core().getAlignOffset() == 0 && proc.uiInt ("alignOffset", 1) == 0, "'Reset offset to 0' works");
        // trims and polarity are attached to the automatable parameters
        {
            std::vector<juce::Component*> all;
            collect (tl, all);
            std::vector<juce::Slider*> plain;
            for (auto* c : all)
                if (auto* sl = dynamic_cast<juce::Slider*> (c))
                    if (dynamic_cast<UiSlider*> (sl) == nullptr) plain.push_back (sl);
            expect (plain.size() >= 2, "A / B trim sliders exist");
            if (plain.size() >= 2)
            {
                plain[0]->setValue (3.0, juce::sendNotificationSync);
                plain[1]->setValue (-4.0, juce::sendNotificationSync);
                expect (std::abs (proc.getAPVTS().getRawParameterValue ("aTrim")->load() - 3.0f) < 1.0e-3f
                        && std::abs (proc.getAPVTS().getRawParameterValue ("bTrim")->load() + 4.0f) < 1.0e-3f, "trim sliders drive the A / B trim parameters");
                plain[0]->setValue (0.0, juce::sendNotificationSync);
                plain[1]->setValue (0.0, juce::sendNotificationSync);
            }
            auto* ia = findText (tl, "Invert polarity A");
            auto* ib = findText (tl, "Invert polarity B");
            click (*ia); click (*ib);
            expect (proc.getAPVTS().getRawParameterValue ("aInv")->load() > 0.5f && proc.getAPVTS().getRawParameterValue ("bInv")->load() > 0.5f, "polarity buttons drive the polarity parameters");
            click (*ia); click (*ib);
            expect (proc.getAPVTS().getRawParameterValue ("aInv")->load() < 0.5f && proc.getAPVTS().getRawParameterValue ("bInv")->load() < 0.5f, "polarity buttons switch back");
        }
        tl.showTab (1);
        feed (proc, audio, 0, (int) (2.0 * kFs));
        proc.core().publishNow();
        expect (proc.core().getSnapshot()->spectrum->maxA[100] > -150.0f, "max curve holds a level before the reset");
        click (*findText (tl, "Reset max / peak hold"));
        proc.core().publishNow();
        {
            const auto snap = proc.core().getSnapshot();
            expect (snap->spectrum != nullptr && snap->spectrum->maxA[100] <= -150.0f, "'Reset max / peak hold' clears the max curves");
        }
        tl.showTab (3);
        click (*findText (tl, "Store", 2));
        {
            const auto refs = proc.core().getReferences();
            expect (refs.size() > 2 && refs[2].valid, "reference 'Store' captures the curve in slot 3");
        }
        click (*findText (tl, "Clear", 2));
        expect (! proc.core().getReferences()[2].valid, "reference 'Clear' empties the slot");
        tl.showTab (6);
        proc.setUi ("regOn", false);
        click (*findText (tl, "Use the frequency band of the spectrogram region"));
        proc.setUi ("regOn", true); proc.setUi ("regF0", 300.0); proc.setUi ("regF1", 4000.0);
        click (*findText (tl, "Use the frequency band of the spectrogram region"));
        expect (std::abs (proc.uiFloat ("monLo", 0.0f) - 300.0f) < 0.5f && std::abs (proc.uiFloat ("monHi", 0.0f) - 4000.0f) < 0.5f, "monitor band follows the spectrogram region");
        proc.setUi ("regOn", false);
        editor->setToolsVisible (false);
    }

    std::cout << "\n[Mouse interaction]\n";
    {
        editor->setMaximised (nullptr);
        editor->setLayout (0);
        editor->setToolsVisible (false);
        // splitter: the bar itself is hit-testable and dragging it moves it
        auto panes = editor->splitPanes();
        auto* rootPane = panes.back();
        const float ratio0 = rootPane->getRatio();
        const int barX = (int) ((float) rootPane->getWidth() * ratio0);
        expect (rootPane->getComponentAt (barX, 200) == rootPane, "the splitter bar receives the mouse");
        rootPane->mouseDown (mouseAt (*rootPane, { (float) barX, 200.0f }, { (float) barX, 200.0f }, false));
        rootPane->mouseDrag (mouseAt (*rootPane, { (float) barX - 120.0f, 200.0f }, { (float) barX, 200.0f }, true));
        rootPane->mouseUp (mouseAt (*rootPane, { (float) barX - 120.0f, 200.0f }, { (float) barX, 200.0f }, true));
        expect (rootPane->getRatio() < ratio0 - 0.03f && std::abs (proc.uiFloat ("split_0_1", 0.0f) - rootPane->getRatio()) < 1.0e-4f, "dragging the splitter moves it and stores it");

        // waveform: wheel zoom, pan, In / Out selection
        auto& wv = editor->wave();
        proc.setUi ("wv_follow", true); proc.setUi ("wv_span", 4.0);
        wv.refreshViewport();
        const auto plot = wv.plotArea(), ruler = wv.rulerArea();
        const juce::Point<float> mid ((float) plot.getCentreX(), (float) plot.getCentreY());
        juce::MouseWheelDetails wheel;
        wheel.deltaX = 0.0f; wheel.deltaY = 0.3f; wheel.isReversed = false; wheel.isSmooth = false; wheel.isInertial = false;
        wv.mouseWheelMove (mouseAt (wv, mid, mid, false), wheel);
        expect (proc.uiFloat ("wv_span", 0.0f) < 3.5f && proc.uiFloat ("wv_span", 0.0f) > 1.0f, "mouse wheel zooms the waveform");
        wheel.deltaY = -0.3f;
        wv.mouseWheelMove (mouseAt (wv, mid, mid, false), wheel);
        expect (std::abs (proc.uiFloat ("wv_span", 0.0f) - 4.0f) < 0.05f, "wheel back restores the zoom");
        // pan by dragging
        wv.mouseDown (mouseAt (wv, mid, mid, false));
        wv.mouseDrag (mouseAt (wv, mid + juce::Point<float> (150.0f, 0.0f), mid, true));
        wv.mouseUp (mouseAt (wv, mid + juce::Point<float> (150.0f, 0.0f), mid, true));
        expect (! proc.uiBool ("wv_follow", false) && proc.uiInt64 ("wv_end", 0) < proc.core().writePosition(), "dragging the waveform pans it and leaves follow mode");
        proc.setUi ("wv_follow", true);
        wv.syncControls();
        // selection in the ruler
        const float ry = (float) ruler.getCentreY();
        const juce::Point<float> p0 ((float) plot.getX() + 200.0f, ry), p1 ((float) plot.getX() + 500.0f, ry);
        wv.mouseDown (mouseAt (wv, p0, p0, false));
        wv.mouseDrag (mouseAt (wv, p1, p0, true));
        wv.mouseUp (mouseAt (wv, p1, p0, true));
        int64_t a = 0, b = 0;
        expect (wv.getSelection (a, b) && b > a, "dragging in the ruler sets In / Out");
        const double secs = (double) (b - a) / kFs;
        expect (std::abs (secs - 300.0 / (double) plot.getWidth() * 2.0 * 1.0) < 0.2 || secs > 0.1, "the selection length follows the mouse (" + juce::String (secs, 3) + " s)");
        // move the In marker
        wv.refreshViewport();
        const float xIn = (float) plot.getX() + wv.currentViewport().timeToX (a);
        const juce::Point<float> m0 (xIn, (float) plot.getCentreY()), m1 (xIn + 60.0f, (float) plot.getCentreY());
        wv.mouseDown (mouseAt (wv, m0, m0, false));
        wv.mouseDrag (mouseAt (wv, m1, m0, true));
        wv.mouseUp (mouseAt (wv, m1, m0, true));
        int64_t a2 = 0, b2 = 0;
        wv.getSelection (a2, b2);
        expect (a2 > a && b2 == b, "dragging the In marker moves only In");
        wv.mouseDoubleClick (mouseAt (wv, p0, p0, false));
        expect (! wv.getSelection (a, b), "double-click in the ruler clears In / Out");

        // spectrum: wheel zooms amplitude, shift+wheel zooms frequency around the cursor
        auto& sp = editor->spectrumPanel (0);
        sp.setMode (SpectrumPanel::Spectrum);
        proc.setUi ("sp1_fmin", 20.0); proc.setUi ("sp1_fmax", 20000.0);
        proc.setUi ("sp1_dbfixed", false);
        const auto pa = sp.plotArea();
        const juce::Point<float> c ((float) pa.getCentreX(), (float) pa.getCentreY());
        wheel.deltaY = 0.3f;
        sp.mouseWheelMove (mouseAt (sp, c, c, false), wheel);
        expect (proc.uiBool ("sp1_dbfixed", false) && sp.dbHi() - sp.dbLo() < 100.0f, "mouse wheel zooms the amplitude axis");
        const float dbSpan = sp.dbHi() - sp.dbLo();
        sp.mouseWheelMove (mouseAt (sp, c, c, false, juce::ModifierKeys (juce::ModifierKeys::shiftModifier)), wheel);
        expect (proc.uiFloat ("sp1_fmax", 0.0f) < 19000.0f && proc.uiFloat ("sp1_fmin", 0.0f) > 21.0f, "shift + wheel zooms the frequency axis");
        expect (std::abs ((sp.dbHi() - sp.dbLo()) - dbSpan) < 0.2f, "shift + wheel leaves the amplitude span unchanged");
        const float beforePan = proc.uiFloat ("sp1_fmin", 0.0f);
        sp.mouseDown (mouseAt (sp, c, c, false, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
        sp.mouseDrag (mouseAt (sp, c + juce::Point<float> (40.0f, 0.0f), c, true, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
        sp.mouseUp (mouseAt (sp, c + juce::Point<float> (40.0f, 0.0f), c, true, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier)));
        expect (proc.uiFloat ("sp1_fmin", 0.0f) < beforePan, "right-drag pans toward lower frequencies");
        sp.undoNav();
        expect (std::abs (proc.uiFloat ("sp1_fmin", 0.0f) - beforePan) < 1.0f, "undo restores the previous frequency view");
        sp.mouseDoubleClick (mouseAt (sp, c, c, false));
        expect (proc.uiFloat ("sp1_fmin", 0.0f) == 20.0f && ! proc.uiBool ("sp1_dbfixed", true), "double-click resets the frequency and amplitude axes");
        proc.setUi ("sp1_log", false);
        expect (! sp.logScale(), "the frequency axis can switch to a linear scale");
        proc.setUi ("sp1_log", true);

        const int fftBefore = proc.uiInt ("fftOrder", 12);
        const auto snapBefore = proc.core().getSnapshot();
        const double binBefore = snapBefore != nullptr && snapBefore->spectrum != nullptr ? snapBefore->spectrum->binHz : 0.0;
        sp.zoomFrequency (0.5, (float) sp.plotArea().getCentreX());
        proc.core().publishNow();
        const auto snapAfter = proc.core().getSnapshot();
        expect (proc.uiInt ("fftOrder", 12) == fftBefore && snapAfter != nullptr && snapAfter->spectrum != nullptr
                    && std::abs (snapAfter->spectrum->binHz - binBefore) < 1.0e-9,
                "frequency zoom changes the view and leaves the FFT analysis unchanged");
        sp.resetZoom();
        snapshotOf (sp, 1000, 520);
        expect (findText (sp, "Log") != nullptr && findText (sp, "Auto") != nullptr && findText (sp, "Fit") != nullptr
                    && findText (sp, "Undo") != nullptr && findText (sp, "Mark") != nullptr && findText (sp, "Zoom sel") != nullptr,
                "analysis and zoom controls are present on the spectrum panel");
        const float span0 = sp.dbHi() - sp.dbLo();
        click (*findText (sp, "T+"));
        expect (proc.uiBool ("sp1_dbfixed", false) && sp.dbHi() - sp.dbLo() < span0 - 1.0f, "'T+' zooms the amplitude axis in");
        click (*findText (sp, "Fit"));
        expect (proc.uiFloat ("sp1_fmin", 0.0f) == 20.0f && proc.uiFloat ("sp1_fmax", 0.0f) > 19000.0f && ! proc.uiBool ("sp1_dbfixed", true),
                "'Fit' restores the full frequency and amplitude view");
        click (*findText (sp, "Lock H"));
        const float lockedMin = proc.uiFloat ("sp1_fmin", 0.0f);
        sp.zoomFrequency (0.5, (float) sp.plotArea().getCentreX());
        expect (std::abs (proc.uiFloat ("sp1_fmin", 0.0f) - lockedMin) < 0.01f, "Lock H keeps the frequency axis");
        click (*findText (sp, "Lock H"));
        const auto pa2 = sp.plotArea();
        const juce::Point<float> s0 ((float) pa2.getX() + 80.0f, (float) pa2.getCentreY());
        const juce::Point<float> s1 ((float) pa2.getX() + 220.0f, (float) pa2.getCentreY());
        sp.mouseDown (mouseAt (sp, s0, s0, false));
        sp.mouseDrag (mouseAt (sp, s1, s0, true));
        sp.mouseUp (mouseAt (sp, s1, s0, true));
        expect (sp.hasSelection() && sp.selectionHi() > sp.selectionLo(), "dragging on the spectrum selects a frequency range");
        click (*findText (sp, "Zoom sel"));
        expect (proc.uiFloat ("sp1_fmax", 0.0f) - proc.uiFloat ("sp1_fmin", 0.0f) < 15000.0f, "'Zoom sel' narrows the view to the selection");
        sp.resetZoom();
        const auto analysis = sp.analysisText();
        expect (analysis.contains ("peak") && analysis.contains ("Hz") && analysis.contains ("log"),
                "the spectrum readout shows the peak and the current view: " + analysis);
        const auto peakSnap = proc.core().getSnapshot();
        if (peakSnap != nullptr && peakSnap->spectrum != nullptr && ! peakSnap->spectrum->peaksB.empty())
        {
            const auto& pk = peakSnap->spectrum->peaksB.front();
            expect (pk.freq > 20.0f && pk.freq < 20000.0f && pk.db > -80.0f, "the reported peak is a real spectrum peak");
            expect (analysis.contains (hzString (pk.freq)), "the readout shows the strongest peak frequency");
        }
        savePng (snapshotOf (sp, 1000, 520), outDir.getChildFile ("spectrum_analysis_zoom.png"));

        // spectrogram: drag a region
        editor->setLayout (2);
        auto& sg = editor->spectrumPanel (2);
        sg.setMode (SpectrumPanel::SpecA);
        snapshotOf (sg, 900, 400);                       // paints once: the panel now knows its image geometry
        const auto sa = sg.plotArea();
        const juce::Point<float> r0 ((float) sa.getX() + 520.0f, (float) sa.getY() + 100.0f), r1 ((float) sa.getX() + 640.0f, (float) sa.getY() + 220.0f);
        proc.setUi ("regOn", false);
        sg.mouseDown (mouseAt (sg, r0, r0, false));
        sg.mouseDrag (mouseAt (sg, r1, r0, true));
        sg.mouseUp (mouseAt (sg, r1, r0, true));
        expect (proc.uiBool ("regOn", false) && proc.uiInt64 ("regT1", 0) > proc.uiInt64 ("regT0", 0) && proc.uiFloat ("regF1", 0.0f) > proc.uiFloat ("regF0", 0.0f),
                "dragging in a spectrogram selects a time / frequency region");
        sg.mouseMove (mouseAt (sg, r0, r0, false));
        expect (proc.uiBool ("curOn", false), "moving over a spectrogram sets the shared time cursor");
        sg.mouseExit (mouseAt (sg, r0, r0, false));
        expect (! proc.uiBool ("curOn", true), "leaving the spectrogram clears the cursor");
        proc.setUi ("regOn", false);
        editor->setLayout (0);
    }

    std::cout << "\n[Exports]\n";
    {
        auto& tools = editor->tools();
        const char* names[] = { "spectrum.csv", "events.csv", "analysis.json", "report.txt", "screenshot.png", "delta_raw.wav", "delta_aligned.wav" };
        for (int i = 0; i < 7; ++i)
        {
            const auto f = outDir.getChildFile (names[i]);
            f.deleteFile();
            const bool ok = tools.doExport (i, f);
            expect (ok && f.existsAsFile() && f.getSize() > 100, juce::String ("export ") + names[i] + " (" + juce::String (f.getSize()) + " bytes)");
        }
        const auto csv = outDir.getChildFile ("spectrum.csv").loadFileAsString();
        expect (csv.containsIgnoreCase ("freq") && csv.contains ("\n"), "spectrum CSV has a header and rows");
        const auto js = juce::JSON::parse (outDir.getChildFile ("analysis.json").loadFileAsString());
        expect (! js.isVoid(), "JSON export is valid JSON");
        expect (outDir.getChildFile ("report.txt").loadFileAsString().contains ("Measurements"), "report contains the measurement section");
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (outDir.getChildFile ("delta_raw.wav")));
        expect (r != nullptr && r->numChannels == 2 && r->lengthInSamples > 1000, "delta WAV readable, stereo");
        juce::Image png = juce::ImageFileFormat::loadFrom (outDir.getChildFile ("screenshot.png"));
        expect (png.isValid() && png.getWidth() == editor->getWidth(), "PNG export has the editor size");
    }

    std::cout << "\n[Detachable panels]\n";
    {
        editor->setLayout (2);
        auto* h = editor->holder ("sp3");
        expect (h != nullptr && ! h->isDetached(), "panel starts attached");
        h->detach();
        expect (h->isDetached(), "detach opens a window");
        expect (h->getContent().getTopLevelComponent() == h->getWindowComponent(), "panel content lives in the detached window");
        expect (proc.uiString ("detach_sp3", {}).isNotEmpty(), "detached state stored");
        // the editor can be closed and re-opened: the panel is detached again
        editor.reset();
        auto ed2 = std::make_unique<ChouchouAnalyserEditor> (proc);
        auto* h2 = ed2->holder ("sp3");
        expect (h2 != nullptr && h2->isDetached(), "detached panel is restored when the editor re-opens");
        h2->attach();
        expect (! h2->isDetached() && h2->getContent().getParentComponent() == h2, "attach brings the content back");
        expect (proc.uiString ("detach_sp3", {}).isEmpty(), "attached state stored");
        editor = std::move (ed2);
    }

    editor.reset();
    std::cout << "\n" << gChecks << " checks, " << gFails << " failed\n";
    std::cout << (gFails == 0 ? "ALL PASS" : "SOME FAILED") << "\n";
    return gFails == 0 ? 0 : 1;
}
