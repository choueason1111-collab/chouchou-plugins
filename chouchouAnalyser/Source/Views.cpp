#include "Views.h"

namespace chouan
{
namespace theme
{
static juce::Colour colourFromKey (const Proc& p, const char* key, juce::uint32 def)
{
    const auto s = p.uiString (key, {});
    if (s.isEmpty()) return juce::Colour (def);
    return juce::Colour ((juce::uint32) s.getHexValue64());
}
juce::Colour colourA (const Proc& p) { return colourFromKey (p, "colA", 0xff4fc3f7); }
juce::Colour colourB (const Proc& p) { return colourFromKey (p, "colB", 0xffffa040); }
} // namespace theme

// ================================================================== display settings
DisplaySettings displayDefaults (const juce::String& set)
{
    DisplaySettings d;
    d.minDb = -110.0f; d.maxDb = 0.0f; d.brightness = 1.0f; d.gamma = 1.0f; d.dynRange = 100.0f;
    d.dynAuto = false; d.palette = ColourMap::Inferno; d.invert = false; d.symmetric = false;
    if (set == "D")        // Delta is the signed level difference B - A in dB: range +-maxDb, diverging palette
    {
        d.minDb = -24.0f; d.maxDb = 24.0f; d.dynRange = 48.0f; d.palette = ColourMap::Diverging; d.symmetric = true;
    }
    return d;
}

DisplaySettings readDisplay (const Proc& p, const juce::String& set)
{
    const auto d = displayDefaults (set);
    const juce::String k = "disp" + set + "_";
    DisplaySettings s;
    s.minDb = p.uiFloat (k + "min", d.minDb);
    s.maxDb = p.uiFloat (k + "max", d.maxDb);
    s.brightness = p.uiFloat (k + "bright", d.brightness);
    s.gamma = p.uiFloat (k + "gamma", d.gamma);
    s.dynRange = p.uiFloat (k + "dyn", d.dynRange);
    s.dynAuto = p.uiBool (k + "auto", d.dynAuto);
    s.palette = p.uiInt (k + "pal", d.palette);
    s.invert = p.uiBool (k + "inv", d.invert);
    s.symmetric = set == "D";
    if (s.symmetric) s.maxDb = std::max (1.0f, std::abs (s.maxDb));
    else if (s.maxDb < s.minDb + 1.0f) s.maxDb = s.minDb + 1.0f;
    return s;
}

// ================================================================== ui-bound controls
static void styleButton (juce::TextButton& b)
{
    b.setColour (juce::TextButton::buttonColourId, theme::panel2);
    b.setColour (juce::TextButton::buttonOnColourId, theme::accent.darker (0.2f));
    b.setColour (juce::TextButton::textColourOffId, theme::text);
    b.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
}

UiToggle::UiToggle (Proc& p, const juce::String& keyIn, const juce::String& text, bool def, std::function<void()> changed)
    : juce::TextButton (text), key (keyIn), proc (p), defValue (def)
{
    styleButton (*this);
    setClickingTogglesState (true);
    sync();
    onClick = [this, changed]
    {
        proc.setUi (key, getToggleState());
        if (changed) changed();
    };
}
void UiToggle::sync() { setToggleState (proc.uiBool (key, defValue), juce::dontSendNotification); }

UiCombo::UiCombo (Proc& p, const juce::String& keyIn, const juce::StringArray& items, int firstValue, int def, std::function<void()> changed)
    : key (keyIn), proc (p), defValue (def)
{
    for (int i = 0; i < items.size(); ++i) vals.push_back (firstValue + i);
    fill (items);
    onChange = [this, changed]
    {
        const int idx = getSelectedItemIndex();
        if (idx >= 0 && idx < (int) vals.size()) proc.setUi (key, vals[(size_t) idx]);
        if (changed) changed();
    };
    sync();
}
UiCombo::UiCombo (Proc& p, const juce::String& keyIn, const juce::StringArray& items, const std::vector<int>& values, int def, std::function<void()> changed)
    : key (keyIn), proc (p), vals (values), defValue (def)
{
    fill (items);
    onChange = [this, changed]
    {
        const int idx = getSelectedItemIndex();
        if (idx >= 0 && idx < (int) vals.size()) proc.setUi (key, vals[(size_t) idx]);
        if (changed) changed();
    };
    sync();
}
void UiCombo::fill (const juce::StringArray& items)
{
    for (int i = 0; i < items.size(); ++i) addItem (items[i], i + 1);
    setColour (juce::ComboBox::backgroundColourId, theme::panel2);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::outlineColourId, theme::grid);
    setColour (juce::ComboBox::arrowColourId, theme::dim);
}
void UiCombo::sync()
{
    const int v = proc.uiInt (key, defValue);
    for (size_t i = 0; i < vals.size(); ++i)
        if (vals[i] == v) { setSelectedItemIndex ((int) i, juce::dontSendNotification); return; }
    setSelectedItemIndex (-1, juce::dontSendNotification);
}

UiSlider::UiSlider (Proc& p, const juce::String& keyIn, double lo, double hi, double step, double def,
                    const juce::String& suffix, double skewMid, std::function<void()> changed)
    : juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight), key (keyIn), proc (p), defValue (def)
{
    setRange (lo, hi, step);
    if (skewMid > lo && skewMid < hi) setSkewFactorFromMidPoint (skewMid);
    setTextValueSuffix (suffix);
    setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    setColour (juce::Slider::trackColourId, theme::accent.darker (0.3f));
    setColour (juce::Slider::thumbColourId, theme::accent);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Slider::textBoxOutlineColourId, theme::grid);
    setDoubleClickReturnValue (true, def);
    sync();
    onValueChange = [this, changed]
    {
        proc.setUi (key, getValue());
        if (changed) changed();
    };
}
void UiSlider::sync() { setValue (proc.uiFloat (key, (float) defValue), juce::dontSendNotification); }

UiText::UiText (Proc& p, const juce::String& keyIn, const juce::String& def, bool multiline)
    : key (keyIn), proc (p), defValue (def)
{
    setMultiLine (multiline, true);
    setReturnKeyStartsNewLine (multiline);
    setColour (juce::TextEditor::backgroundColourId, theme::panel2);
    setColour (juce::TextEditor::textColourId, theme::text);
    setColour (juce::TextEditor::outlineColourId, theme::grid);
    sync();
    onTextChange = [this] { proc.setUi (key, getText()); };
}
void UiText::sync() { setText (proc.uiString (key, defValue), juce::dontSendNotification); }

// ================================================================== PanelHolder
PanelHolder::PanelHolder (Proc& p, const juce::String& idIn, const juce::String& titleIn, juce::Component& c)
    : proc (p), id (idIn), title (titleIn), content (c)
{
    addAndMakeVisible (content);
    for (auto* b : { &btnDetach, &btnMax })
    {
        styleButton (*b);
        addAndMakeVisible (*b);
    }
    btnDetach.setTooltip ("Detach / re-attach this panel");
    btnDetach.onClick = [this] { if (isDetached()) attach(); else detach(); };
    btnMax.onClick = [this] { if (onMaximise) onMaximise (this); };
}

PanelHolder::~PanelHolder()
{
    if (window != nullptr)
    {
        saveBounds();                       // the "detached" state survives closing the editor
        window->clearContentComponent();
        window.reset();
    }
}

void PanelHolder::saveBounds()
{
    if (window == nullptr) return;
    const auto b = window->getBounds();
    proc.setUi ("detach_" + id, juce::String (b.getX()) + "," + juce::String (b.getY()) + "," + juce::String (b.getWidth()) + "," + juce::String (b.getHeight()));
}

void PanelHolder::detach()
{
    if (window != nullptr) return;
    juce::Rectangle<int> bounds = getScreenBounds().reduced (0).withSizeKeepingCentre (juce::jmax (400, getWidth()), juce::jmax (260, getHeight()));
    const auto saved = juce::StringArray::fromTokens (proc.uiString ("detach_" + id, {}), ",", {});
    if (saved.size() == 4) bounds = { saved[0].getIntValue(), saved[1].getIntValue(), juce::jmax (200, saved[2].getIntValue()), juce::jmax (140, saved[3].getIntValue()) };

    window = std::make_unique<DetachedWindow> (title);
    window->setUsingNativeTitleBar (true);
    window->setResizable (true, true);
    window->setContentNonOwned (&content, false);
    window->setBounds (bounds);
    // MSVC rejects SafePointer init-capture inside a nested lambda; bind first.
    window->onClose = [this]
    {
        juce::Component::SafePointer<PanelHolder> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr)
                safe->attach();
        });
    };
    window->onBounds = [this] { saveBounds(); };
    window->setVisible (true);
    window->addToDesktop (window->getDesktopWindowStyleFlags());
    saveBounds();
    btnDetach.setButtonText ("Attach");
    resized();
    repaint();
}

void PanelHolder::attach()
{
    if (window == nullptr) return;
    window->clearContentComponent();
    window.reset();
    addAndMakeVisible (content);
    proc.setUi ("detach_" + id, juce::String());
    btnDetach.setButtonText ("Detach");
    resized();
    repaint();
}

void PanelHolder::restoreIfDetached()
{
    if (proc.uiString ("detach_" + id, {}).isNotEmpty()) detach();
}

void PanelHolder::paint (juce::Graphics& g)
{
    g.fillAll (theme::panel);
    auto head = getLocalBounds().removeFromTop (20);
    g.setColour (theme::panel2);
    g.fillRect (head);
    g.setColour (theme::dim);
    g.setFont (12.0f);
    g.drawText (title + (isDetached() ? "  (detached)" : ""), head.reduced (6, 0), juce::Justification::centredLeft);
    if (isDetached())
    {
        g.setColour (theme::dim);
        g.drawText ("This panel is in its own window.\nClick \"Attach\" to bring it back.", getLocalBounds().withTrimmedTop (20), juce::Justification::centred);
    }
    g.setColour (theme::grid);
    g.drawRect (getLocalBounds());
}

void PanelHolder::resized()
{
    auto r = getLocalBounds();
    auto head = r.removeFromTop (20);
    btnMax.setBounds (head.removeFromRight (40).reduced (1));
    btnDetach.setBounds (head.removeFromRight (54).reduced (1));
    if (window == nullptr) content.setBounds (r.reduced (1));
}

// ================================================================== ControlPage
UiSlider* ControlPage::addSlider (Proc& p, const juce::String& label, const juce::String& key, double lo, double hi, double step, double def,
                             const juce::String& suffix, double skewMid)
{
    auto s = std::make_unique<UiSlider> (p, key, lo, hi, step, def, suffix, skewMid);
    Row r; r.label = std::make_unique<juce::Label> (juce::String(), label); r.control = s.get();
    r.label->setColour (juce::Label::textColourId, theme::text);
    addAndMakeVisible (*r.label); addAndMakeVisible (*s);
    syncables.push_back (s.get());
    auto* raw = s.get();
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
    return raw;
}

UiCombo* ControlPage::addCombo (Proc& p, const juce::String& label, const juce::String& key, const juce::StringArray& items, int first, int def, std::function<void()> changed)
{
    auto s = std::make_unique<UiCombo> (p, key, items, first, def, std::move (changed));
    Row r; r.label = std::make_unique<juce::Label> (juce::String(), label); r.control = s.get();
    r.label->setColour (juce::Label::textColourId, theme::text);
    addAndMakeVisible (*r.label); addAndMakeVisible (*s);
    syncables.push_back (s.get());
    auto* raw = s.get();
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
    return raw;
}

UiCombo* ControlPage::addComboValues (Proc& p, const juce::String& label, const juce::String& key, const juce::StringArray& items, const std::vector<int>& values, int def)
{
    auto s = std::make_unique<UiCombo> (p, key, items, values, def);
    Row r; r.label = std::make_unique<juce::Label> (juce::String(), label); r.control = s.get();
    r.label->setColour (juce::Label::textColourId, theme::text);
    addAndMakeVisible (*r.label); addAndMakeVisible (*s);
    syncables.push_back (s.get());
    auto* raw = s.get();
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
    return raw;
}

UiToggle* ControlPage::addToggle (Proc& p, const juce::String& label, const juce::String& key, bool def)
{
    auto s = std::make_unique<UiToggle> (p, key, label, def);
    Row r; r.control = s.get(); r.full = true;
    addAndMakeVisible (*s);
    syncables.push_back (s.get());
    auto* raw = s.get();
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
    return raw;
}

void ControlPage::addParamSlider (Proc& p, const juce::String& label, const juce::String& paramId, const juce::String& suffix)
{
    auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight);
    s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    s->setTextValueSuffix (suffix);
    s->setColour (juce::Slider::trackColourId, theme::accent.darker (0.3f));
    s->setColour (juce::Slider::thumbColourId, theme::accent);
    s->setColour (juce::Slider::textBoxTextColourId, theme::text);
    s->setColour (juce::Slider::textBoxOutlineColourId, theme::grid);
    sliderAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.getAPVTS(), paramId, *s));
    Row r; r.label = std::make_unique<juce::Label> (juce::String(), label); r.control = s.get();
    r.label->setColour (juce::Label::textColourId, theme::text);
    addAndMakeVisible (*r.label); addAndMakeVisible (*s);
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
}

void ControlPage::addParamToggle (Proc& p, const juce::String& label, const juce::String& paramId)
{
    auto s = std::make_unique<juce::TextButton> (label);
    styleButton (*s);
    s->setClickingTogglesState (true);
    buttonAtt.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.getAPVTS(), paramId, *s));
    Row r; r.control = s.get(); r.full = true;
    addAndMakeVisible (*s);
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
}

void ControlPage::addButton (const juce::String& text, std::function<void()> fn)
{
    auto s = std::make_unique<juce::TextButton> (text);
    styleButton (*s);
    s->onClick = std::move (fn);
    Row r; r.control = s.get(); r.full = true;
    addAndMakeVisible (*s);
    owned.push_back (std::move (s));
    height += r.h; rows.push_back (std::move (r));
}

void ControlPage::addLabel (const juce::String& text)
{
    auto l = std::make_unique<juce::Label> (juce::String(), text);
    l->setColour (juce::Label::textColourId, theme::accent);
    l->setFont (juce::FontOptions (13.0f, juce::Font::bold));
    Row r; r.control = l.get(); r.full = true; r.h = 24;
    addAndMakeVisible (*l);
    owned.push_back (std::move (l));
    height += r.h; rows.push_back (std::move (r));
}

juce::Label* ControlPage::addInfo()
{
    auto l = std::make_unique<juce::Label>();
    l->setColour (juce::Label::textColourId, theme::dim);
    l->setFont (juce::FontOptions (12.0f));
    l->setMinimumHorizontalScale (1.0f);
    Row r; r.control = l.get(); r.full = true; r.h = 78;
    auto* raw = l.get();
    addAndMakeVisible (*l);
    owned.push_back (std::move (l));
    height += r.h; rows.push_back (std::move (r));
    return raw;
}

void ControlPage::addCustom (juce::Component* c, int h)
{
    owned.emplace_back (c);
    Row r; r.control = c; r.full = true; r.h = h;
    addAndMakeVisible (*c);
    if (auto* t = dynamic_cast<UiText*> (c)) syncables.push_back (t);
    height += r.h; rows.push_back (std::move (r));
}

void ControlPage::sync()
{
    for (auto* c : syncables)
    {
        if (auto* s = dynamic_cast<UiSlider*> (c)) s->sync();
        else if (auto* t = dynamic_cast<UiToggle*> (c)) t->sync();
        else if (auto* cb = dynamic_cast<UiCombo*> (c)) cb->sync();
        else if (auto* tx = dynamic_cast<UiText*> (c)) tx->sync();
    }
}

void ControlPage::resized()
{
    int y = 3;
    const int w = getWidth();
    for (auto& r : rows)
    {
        if (r.full) r.control->setBounds (6, y, w - 12, r.h - 3);
        else
        {
            const int lw = juce::jmin (150, w * 2 / 5);
            r.label->setBounds (6, y, lw, r.h - 3);
            r.control->setBounds (6 + lw, y, w - lw - 12, r.h - 3);
        }
        y += r.h;
    }
}

// ================================================================== display preview (palette legend + gamma curve)
DisplayPreview::DisplayPreview (Proc& p) : proc (p) { startTimerHz (4); }

void DisplayPreview::paint (juce::Graphics& g)
{
    g.fillAll (theme::bg);
    const juce::String set = proc.uiString ("dispSet", "A");
    const auto ds = readDisplay (proc, set);
    auto r = getLocalBounds().reduced (4);
    auto bar = r.removeFromTop (22);
    for (int x = 0; x < bar.getWidth(); ++x)
    {
        const float lo = ds.symmetric ? -ds.maxDb : ds.minDb;
        const float db = lo + (ds.maxDb - lo) * (float) x / (float) juce::jmax (1, bar.getWidth() - 1);
        g.setColour (juce::Colour (ColourMap::colourFor (db, ds, ds.maxDb)));
        g.fillRect (bar.getX() + x, bar.getY(), 1, bar.getHeight());
    }
    g.setColour (theme::dim);
    g.setFont (11.0f);
    g.drawText (juce::String (ds.symmetric ? -ds.maxDb : ds.minDb, 0) + " dB", bar, juce::Justification::centredLeft);
    g.drawText (juce::String (ds.maxDb, 0) + " dB", bar, juce::Justification::centredRight);
    r.removeFromTop (6);
    // transfer curve of the chain (brightness + gamma)
    g.setColour (theme::grid);
    g.drawRect (r);
    juce::Path p;
    for (int x = 0; x < r.getWidth(); ++x)
    {
        const float lo = ds.symmetric ? -ds.maxDb : ds.minDb;
        const float db = lo + (ds.maxDb - lo) * (float) x / (float) juce::jmax (1, r.getWidth() - 1);
        const float v = ColourMap::normalise (db, ds, ds.maxDb);
        const float y = (float) r.getBottom() - v * (float) r.getHeight();
        if (x == 0) p.startNewSubPath ((float) r.getX(), y); else p.lineTo ((float) (r.getX() + x), y);
    }
    g.setColour (theme::accent);
    g.strokePath (p, juce::PathStrokeType (1.5f));
    g.setColour (theme::dim);
    g.drawText ("brightness + gamma + dynamic range", r.reduced (4), juce::Justification::topLeft);
}
} // namespace chouan
