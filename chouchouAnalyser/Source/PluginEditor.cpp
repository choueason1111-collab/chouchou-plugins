#include "PluginEditor.h"

namespace chouan
{
namespace
{
class ColourPicker : public juce::Component, private juce::ChangeListener
{
public:
    explicit ColourPicker (Proc& p) : proc (p), selA (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders, 4, 0),
                                                 selB (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders, 4, 0)
    {
        selA.setCurrentColour (theme::colourA (p));
        selB.setCurrentColour (theme::colourB (p));
        selA.addChangeListener (this);
        selB.addChangeListener (this);
        addAndMakeVisible (selA);
        addAndMakeVisible (selB);
        setSize (520, 260);
    }
    ~ColourPicker() override { selA.removeChangeListener (this); selB.removeChangeListener (this); }
    void resized() override
    {
        auto r = getLocalBounds().reduced (4);
        selA.setBounds (r.removeFromLeft (r.getWidth() / 2 - 2));
        r.removeFromLeft (4);
        selB.setBounds (r);
    }
private:
    void changeListenerCallback (juce::ChangeBroadcaster* s) override
    {
        if (s == &selA) proc.setUi ("colA", selA.getCurrentColour().toString());
        else proc.setUi ("colB", selB.getCurrentColour().toString());
    }
    Proc& proc;
    juce::ColourSelector selA, selB;
};
} // namespace

const char* ChouchouAnalyserEditor::layoutName (int i)
{
    static const char* names[] = { "Comparison", "Analysis", "Spectral", "Measurement" };
    return names[juce::jlimit (0, kNumLayouts - 1, i)];
}

ChouchouAnalyserEditor::ChouchouAnalyserEditor (ChouchouAnalyserAudioProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p)
{
    wavePanel = std::make_unique<WavePanel> (proc);
    measurePanel = std::make_unique<MeasurePanel> (proc);
    measurePanel->setWavePanel (wavePanel.get());
    spectra[0] = std::make_unique<SpectrumPanel> (proc, "sp1", SpectrumPanel::Spectrum);
    spectra[1] = std::make_unique<SpectrumPanel> (proc, "sp2", SpectrumPanel::TransferMag);
    spectra[2] = std::make_unique<SpectrumPanel> (proc, "sp3", SpectrumPanel::SpecA);
    spectra[3] = std::make_unique<SpectrumPanel> (proc, "sp4", SpectrumPanel::SpecB);
    toolsPanel = std::make_unique<ToolsPanel> (proc, [this]() -> juce::Component* { return this; }, wavePanel.get());

    hWave = std::make_unique<PanelHolder> (proc, "wave", "Waveform  A / B / Delta", *wavePanel);
    hMeasure = std::make_unique<PanelHolder> (proc, "measure", "Measurements", *measurePanel);
    hTools = std::make_unique<PanelHolder> (proc, "tools", "Tools", *toolsPanel);
    const char* titles[] = { "Spectrum", "Transfer function / analysis", "Spectrogram 1", "Spectrogram 2" };
    for (size_t i = 0; i < 4; ++i)
        hSpectra[i] = std::make_unique<PanelHolder> (proc, "sp" + juce::String ((int) i + 1), titles[i], *spectra[i]);

    for (auto* h : allHolders())
    {
        addChildComponent (*h);
        h->onMaximise = [this] (PanelHolder* hh) { setMaximised (maximised == hh ? nullptr : hh); };
    }

    for (int i = 0; i < kNumLayouts; ++i)
    {
        auto& b = layoutButtons[i];
        b.setButtonText (layoutName (i));
        b.setClickingTogglesState (true);
        b.setRadioGroupId (4711);
        b.setColour (juce::TextButton::buttonColourId, theme::panel2);
        b.setColour (juce::TextButton::buttonOnColourId, theme::accent.darker (0.2f));
        b.setColour (juce::TextButton::textColourOffId, theme::text);
        b.onClick = [this, i] { setLayout (i); };
        addAndMakeVisible (b);
    }
    for (auto* b : { &freezeButton, &clearButton, &toolsButton, &layoutsButton, &colourButton })
    {
        b->setColour (juce::TextButton::buttonColourId, theme::panel2);
        b->setColour (juce::TextButton::buttonOnColourId, theme::accent.darker (0.2f));
        b->setColour (juce::TextButton::textColourOffId, theme::text);
        addAndMakeVisible (*b);
    }
    freezeButton.setClickingTogglesState (true);
    toolsButton.setClickingTogglesState (true);
    freezeButton.onClick = [this] { proc.core().setFrozen (freezeButton.getToggleState()); };
    clearButton.onClick = [this] { proc.core().clear(); proc.core().publishNow(); };
    toolsButton.onClick = [this] { setToolsVisible (toolsButton.getToggleState()); };
    layoutsButton.onClick = [this] { showLayoutMenu(); };
    colourButton.onClick = [this] { showColours(); };
    freezeButton.setTooltip ("Freeze waveform, spectrum and spectrogram");
    clearButton.setTooltip ("Clear the captured history");
    status.setColour (juce::Label::textColourId, theme::dim);
    status.setFont (juce::FontOptions (12.0f));
    status.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (status);

    layout = juce::jlimit (0, kNumLayouts - 1, proc.uiInt ("layout", 0));
    toolsVisible = proc.uiBool ("tools", false);
    layoutButtons[layout].setToggleState (true, juce::dontSendNotification);
    toolsButton.setToggleState (toolsVisible, juce::dontSendNotification);
    freezeButton.setToggleState (proc.core().isFrozen(), juce::dontSendNotification);
    hTools->setVisible (toolsVisible);
    rebuildLayout();

    setResizable (true, true);
    setResizeLimits (860, 540, 3600, 2400);
    setSize (juce::jlimit (860, 3600, proc.uiInt ("edW", 1320)), juce::jlimit (540, 2400, proc.uiInt ("edH", 860)));
    startTimerHz (30);

    for (auto* h : allHolders()) h->restoreIfDetached();
}

ChouchouAnalyserEditor::~ChouchouAnalyserEditor()
{
    stopTimer();
    saveDialog.reset();
}

std::vector<PanelHolder*> ChouchouAnalyserEditor::allHolders()
{
    return { hWave.get(), hMeasure.get(), hSpectra[0].get(), hSpectra[1].get(), hSpectra[2].get(), hSpectra[3].get(), hTools.get() };
}

PanelHolder* ChouchouAnalyserEditor::holder (const juce::String& id)
{
    for (auto* h : allHolders()) if (h->panelId() == id) return h;
    return nullptr;
}

std::vector<PanelHolder*> ChouchouAnalyserEditor::visibleLayoutHolders()
{
    std::vector<PanelHolder*> v;
    for (auto* h : allHolders())
        if (h != hTools.get() && h->isVisible()) v.push_back (h);
    return v;
}

void ChouchouAnalyserEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
    g.setColour (theme::panel);
    g.fillRect (0, 0, getWidth(), kTopBar);
}

void ChouchouAnalyserEditor::resized()
{
    auto r = getLocalBounds();
    auto bar = r.removeFromTop (kTopBar).reduced (4, 4);
    for (auto& b : layoutButtons) b.setBounds (bar.removeFromLeft (92).reduced (1, 0));
    bar.removeFromLeft (10);
    freezeButton.setBounds (bar.removeFromLeft (64).reduced (1, 0));
    clearButton.setBounds (bar.removeFromLeft (54).reduced (1, 0));
    toolsButton.setBounds (bar.removeFromLeft (58).reduced (1, 0));
    layoutsButton.setBounds (bar.removeFromLeft (84).reduced (1, 0));
    colourButton.setBounds (bar.removeFromLeft (92).reduced (1, 0));
    status.setBounds (bar.reduced (6, 0));

    if (toolsVisible)
    {
        hTools->setBounds (r.removeFromRight (std::min (kToolsWidth, r.getWidth() / 2)));
        hTools->setVisible (true);
    }
    else hTools->setVisible (false);
    if (root != nullptr) root->setBounds (r.reduced (2));

    if (getWidth() > 100)
    {
        proc.setUi ("edW", getWidth());
        proc.setUi ("edH", getHeight());
    }
}

void ChouchouAnalyserEditor::rebuildLayout()
{
    std::vector<std::unique_ptr<SplitPane>> old;
    old.swap (panes);
    if (root != nullptr) removeChildComponent (root);
    root = nullptr;
    for (auto* h : allHolders()) if (h != hTools.get()) h->setVisible (false);

    int paneIdx = 0;
    const auto mk = [this, &paneIdx] (bool sideBySide, float def, juce::Component* a, juce::Component* b) -> SplitPane*
    {
        const juce::String k = "split_" + juce::String (layout) + "_" + juce::String (paneIdx++);
        auto sp = std::make_unique<SplitPane> (sideBySide, proc.uiFloat (k, def));
        sp->setChildren (a, b);
        sp->onRatio = [this, k] (float v) { proc.setUi (k, v); };
        panes.push_back (std::move (sp));
        return panes.back().get();
    };
    const auto H = [] (PanelHolder& h) -> juce::Component* { h.setVisible (true); return &h; };

    if (maximised != nullptr) root = H (*maximised);
    else
        switch (layout)
        {
            case 0:     // Comparison: waveform + spectrum, measurements on the right
            {
                auto* left = mk (false, 0.55f, H (*hWave), H (*hSpectra[0]));
                root = mk (true, 0.68f, left, H (*hMeasure));
                break;
            }
            case 1:     // Analysis: spectrum + transfer function | waveform + measurements
            {
                auto* left = mk (false, 0.5f, H (*hSpectra[0]), H (*hSpectra[1]));
                auto* right = mk (false, 0.6f, H (*hWave), H (*hMeasure));
                root = mk (true, 0.55f, left, right);
                break;
            }
            case 2:     // Spectral: spectrum over two synchronised spectrograms
            {
                auto* bottom = mk (true, 0.5f, H (*hSpectra[2]), H (*hSpectra[3]));
                root = mk (false, 0.4f, H (*hSpectra[0]), bottom);
                break;
            }
            default:    // Measurement
            {
                auto* right = mk (false, 0.5f, H (*hWave), H (*hSpectra[0]));
                root = mk (true, 0.42f, H (*hMeasure), right);
                break;
            }
        }
    addAndMakeVisible (*root);
    root->toBack();
    old.clear();
    resized();
}

void ChouchouAnalyserEditor::setLayout (int index)
{
    index = juce::jlimit (0, kNumLayouts - 1, index);
    layout = index;
    maximised = nullptr;
    proc.setUi ("layout", index);
    layoutButtons[index].setToggleState (true, juce::dontSendNotification);
    rebuildLayout();
}

void ChouchouAnalyserEditor::setToolsVisible (bool v)
{
    toolsVisible = v;
    proc.setUi ("tools", v);
    toolsButton.setToggleState (v, juce::dontSendNotification);
    resized();
}

void ChouchouAnalyserEditor::setMaximised (PanelHolder* h)
{
    maximised = h;
    rebuildLayout();
}

// ------------------------------------------------------------------ status
juce::String ChouchouAnalyserEditor::statusText (const Snapshot& s) const
{
    juce::String t = "A: ";
    t << (s.aStatus == 0 ? "sidechain disabled (Key Input in Pro Tools)" : (s.aStatus == 1 ? "no signal" : "active"));
    t << "   |   " << juce::String (s.fs, 0) << " Hz";
    t << "   |   " << (s.hostValid ? (s.playing ? "host playing" : "host stopped") : "free-running");
    t << "   |   " << timeString ((double) proc.core().writePosition() / s.fs);
    if (s.alignOffset != 0) t << "   |   B vs A " << s.alignOffset << " smp";
    if (s.overflow > 0) t << "   |   OVERFLOW " << (juce::int64) s.overflow;
    return t;
}

void ChouchouAnalyserEditor::timerCallback()
{
    const auto snap = proc.core().getSnapshot();
    if (snap == nullptr) return;
    status.setText (statusText (*snap), juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, snap->overflow > 0 ? theme::clip : (snap->aStatus == 2 ? theme::text : theme::trans));
    if (freezeButton.getToggleState() != proc.core().isFrozen()) freezeButton.setToggleState (proc.core().isFrozen(), juce::dontSendNotification);
    wavePanel->syncControls();
    for (auto& s : spectra) s->syncControls();

    // in auto mode the core owns the offset: mirror it into the saved state / slider
    if (proc.uiBool ("alignAuto", false) && proc.uiInt ("alignOffset", 0) != snap->alignOffset)
    {
        proc.setUi ("alignOffset", snap->alignOffset);
        toolsPanel->syncControls();
    }
}

// ------------------------------------------------------------------ colours / layouts
void ChouchouAnalyserEditor::showColours()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<ColourPicker> (proc), colourButton.getScreenBounds(), nullptr);
}

std::vector<float> ChouchouAnalyserEditor::currentRatios() const
{
    std::vector<float> v;
    for (auto& p : panes) v.push_back (p->getRatio());
    return v;
}

juce::StringArray ChouchouAnalyserEditor::namedLayouts() const
{
    juce::StringArray names;
    for (auto& line : juce::StringArray::fromLines (proc.uiString ("namedLayouts", {})))
        if (line.isNotEmpty()) names.add (line.upToFirstOccurrenceOf ("|", false, false));
    return names;
}

void ChouchouAnalyserEditor::saveNamedLayout (const juce::String& nameIn)
{
    const juce::String name = nameIn.replaceCharacters ("|\n", "  ").trim();
    if (name.isEmpty()) return;
    juce::StringArray ratios;
    for (float r : currentRatios()) ratios.add (juce::String (r, 4));
    juce::StringArray detached;
    for (auto* h : allHolders()) if (h->isDetached()) detached.add (h->panelId());
    const juce::String entry = name + "|" + juce::String (layout) + "|" + ratios.joinIntoString (",") + "|" + juce::String (toolsVisible ? 1 : 0) + "|" + detached.joinIntoString (",");

    juce::StringArray lines;
    bool replaced = false;
    for (auto& line : juce::StringArray::fromLines (proc.uiString ("namedLayouts", {})))
    {
        if (line.isEmpty()) continue;
        if (line.upToFirstOccurrenceOf ("|", false, false) == name) { lines.add (entry); replaced = true; }
        else lines.add (line);
    }
    if (! replaced) lines.add (entry);
    proc.setUi ("namedLayouts", lines.joinIntoString ("\n"));
}

bool ChouchouAnalyserEditor::loadNamedLayout (const juce::String& name)
{
    for (auto& line : juce::StringArray::fromLines (proc.uiString ("namedLayouts", {})))
    {
        const auto f = juce::StringArray::fromTokens (line, "|", {});
        if (f.size() < 4 || f[0] != name) continue;
        setLayout (f[1].getIntValue());
        const auto ratios = juce::StringArray::fromTokens (f[2], ",", {});
        for (int i = 0; i < ratios.size() && i < (int) panes.size(); ++i)
        {
            panes[(size_t) i]->setRatio (ratios[i].getFloatValue());
            proc.setUi ("split_" + juce::String (layout) + "_" + juce::String (i), panes[(size_t) i]->getRatio());
        }
        setToolsVisible (f[3].getIntValue() != 0);
        const auto detached = f.size() > 4 ? juce::StringArray::fromTokens (f[4], ",", {}) : juce::StringArray();
        for (auto* h : allHolders())
        {
            const bool want = detached.contains (h->panelId());
            if (want && ! h->isDetached()) h->detach();
            else if (! want && h->isDetached()) h->attach();
        }
        return true;
    }
    return false;
}

void ChouchouAnalyserEditor::deleteNamedLayout (const juce::String& name)
{
    juce::StringArray lines;
    for (auto& line : juce::StringArray::fromLines (proc.uiString ("namedLayouts", {})))
        if (line.isNotEmpty() && line.upToFirstOccurrenceOf ("|", false, false) != name) lines.add (line);
    proc.setUi ("namedLayouts", lines.joinIntoString ("\n"));
}

void ChouchouAnalyserEditor::promptSaveLayout()
{
    saveDialog = std::make_unique<juce::AlertWindow> ("Save layout", "Name of the layout:", juce::MessageBoxIconType::NoIcon, this);
    saveDialog->addTextEditor ("name", "My layout");
    saveDialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveDialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && saveDialog != nullptr) saveNamedLayout (saveDialog->getTextEditorContents ("name"));
    }), false);
}

void ChouchouAnalyserEditor::showLayoutMenu()
{
    juce::PopupMenu m, del;
    m.addItem (1, "Save the current layout...");
    m.addItem (2, "Reset the splitters of this layout");
    m.addSeparator();
    const auto names = namedLayouts();
    for (int i = 0; i < names.size(); ++i) m.addItem (100 + i, "Load: " + names[i]);
    for (int i = 0; i < names.size(); ++i) del.addItem (200 + i, names[i]);
    if (names.size() > 0) m.addSubMenu ("Delete", del);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (layoutsButton), [this, names] (int r)
    {
        if (r == 1) promptSaveLayout();
        else if (r == 2)
        {
            for (int i = 0; i < 8; ++i) proc.setUi ("split_" + juce::String (layout) + "_" + juce::String (i), juce::var());
            rebuildLayout();
        }
        else if (r >= 200 && r - 200 < names.size()) deleteNamedLayout (names[r - 200]);
        else if (r >= 100 && r - 100 < names.size()) loadNamedLayout (names[r - 100]);
    });
}
} // namespace chouan
