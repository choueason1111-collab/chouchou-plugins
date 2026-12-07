#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

using namespace chouchou_delay_ui;

namespace
{
    const juce::Colour kBg       { 0xff14161b };
    const juce::Colour kPanel    { 0xff1e222a };
    const juce::Colour kPanelHi  { 0xff2a303b };
    const juce::Colour kText     { 0xffe6e9ef };
    const juce::Colour kTextDim  { 0xff8a93a3 };
    const juce::Colour kAccent   { 0xff4fd1c5 };
    const juce::Colour kWarm     { 0xffff9f43 };
    const juce::Colour kCool     { 0xff8c7bff };

    juce::Colour pitchColour (double semis)
    {
        const float t = (float) juce::jlimit (-1.0, 1.0, semis / 24.0);
        return t >= 0.0f ? kAccent.interpolatedWith (kWarm, t) : kAccent.interpolatedWith (kCool, -t);
    }

    juce::String formatSeconds (double sec)
    {
        const double a = std::abs (sec);
        if (a >= 1.0)  return juce::String (sec, 3) + " s";
        if (a >= 0.01) return juce::String (sec * 1000.0, 2) + " ms";
        return juce::String (sec * 1000.0, 3) + " ms";
    }

    juce::String signedString (double v, int decimals)
    {
        return (v > 0.0 ? "+" : "") + juce::String (v, decimals);
    }

    juce::String gainToDbString (float g)
    {
        if (g <= 0.0f)
            return "-inf dB";
        return juce::String (juce::Decibels::gainToDecibels (g), 1) + " dB";
    }

    juce::String formatMegabytes (juce::int64 bytes)
    {
        return juce::String ((double) bytes / (1024.0 * 1024.0), 1) + " MB";
    }
}

//==============================================================================
DelayLookAndFeel::DelayLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, kPanelHi);
    setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    setColour (juce::Label::textColourId, kText);
    setColour (juce::TextButton::buttonColourId, kPanelHi);
    setColour (juce::TextButton::buttonOnColourId, kAccent.darker (0.3f));
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, kText);
    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, kAccent);
    setColour (juce::ToggleButton::tickDisabledColourId, kTextDim);
    setColour (juce::ComboBox::backgroundColourId, kPanelHi);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::outlineColourId, kTextDim);
    setColour (juce::ComboBox::arrowColourId, kAccent);
    setColour (juce::PopupMenu::backgroundColourId, kPanel);
    setColour (juce::PopupMenu::textColourId, kText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccent.darker (0.4f));
    setColour (juce::PopupMenu::highlightedTextColourId, kText);
}

void DelayLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (3.0f, radius * 0.14f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (kPanelHi);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    float fromAngle = startAngle;
    if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
        fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f,
                         juce::jmin (fromAngle, angle), juce::jmax (fromAngle, angle), true);
    g.setColour (s.findColour (juce::Slider::rotarySliderFillColourId));
    g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobR = arcR - lineW * 1.2f;
    g.setColour (kPanel.brighter (0.15f));
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-lineW * 0.35f, -knobR, lineW * 0.7f, knobR * 0.55f, lineW * 0.3f);
    g.setColour (kText);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

//==============================================================================
void CloseButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    g.setColour (down ? juce::Colour (0xffc0392b) : highlighted ? juce::Colour (0xffe74c3c) : kPanelHi);
    g.fillEllipse (r);

    const auto c = r.reduced (r.getWidth() * 0.3f);
    g.setColour (kText);
    g.drawLine (c.getX(), c.getY(), c.getRight(), c.getBottom(), 2.0f);
    g.drawLine (c.getRight(), c.getY(), c.getX(), c.getBottom(), 2.0f);
}

//==============================================================================
void TimelineView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (kPanel);
    g.fillRoundedRectangle (area, 8.0f);

    auto plot = area.reduced (14.0f, 10.0f).withTrimmedBottom (16.0f).withTrimmedLeft (34.0f);
    const int count = proc.getEchoCount();

    double maxT = 0.0;
    for (int e = 1; e <= count; ++e)
        maxT = juce::jmax (maxT, proc.getEchoTimeSeconds (e));
    maxT = juce::jmax (1.0e-4, maxT * 1.08);

    auto dbToY = [&] (float db)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (db + 80.0f) / 86.0f);
        return plot.getBottom() - t * plot.getHeight();
    };
    auto timeToX = [&] (double t) { return plot.getX() + (float) (t / maxT) * plot.getWidth(); };

    g.setFont (juce::FontOptions (11.0f));
    for (float db : { 0.0f, -40.0f, -80.0f })
    {
        const float y = dbToY (db);
        g.setColour (kPanelHi);
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (kTextDim);
        g.drawText (juce::String ((int) db) + " dB", juce::Rectangle<float> (area.getX() + 4.0f, y - 7.0f, 44.0f, 14.0f),
                    juce::Justification::centredLeft);
    }

    g.drawText ("0", juce::Rectangle<float> (plot.getX() - 4.0f, plot.getBottom() + 2.0f, 40.0f, 14.0f),
                juce::Justification::centredLeft);
    g.drawText (formatSeconds (maxT), juce::Rectangle<float> (plot.getRight() - 90.0f, plot.getBottom() + 2.0f, 90.0f, 14.0f),
                juce::Justification::centredRight);
    g.drawText ("decay curve / echo gain", juce::Rectangle<float> (plot.getCentreX() - 100.0f, plot.getBottom() + 2.0f, 200.0f, 14.0f),
                juce::Justification::centred);

    const double decay = juce::jmax (ChouchouDelayAudioProcessor::kMinDecaySeconds,
                                     (double) proc.getAPVTS().getRawParameterValue ("decay")->load());
    juce::Path curve;
    for (int i = 0; i <= 200; ++i)
    {
        const double t = maxT * i / 200.0;
        const float db = (float) (ChouchouDelayAudioProcessor::kDecayTargetDb * t / decay);
        const float x = timeToX (t), y = dbToY (db);
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    g.setColour (kTextDim.withAlpha (0.6f));
    g.strokePath (curve, juce::PathStrokeType (1.2f));

    struct Mark
    {
        int echo = 0;
        float trueX = 0.0f;
        float drawX = 0.0f;
        float top = 0.0f;
        bool audible = false;
        juce::Colour colour { 0xff4fd1c5 };
    };
    std::vector<Mark> marks;
    marks.reserve ((size_t) count);
    const float barW = juce::jlimit (3.0f, 12.0f, plot.getWidth() / (float) (count * 2 + 1));
    for (int e = 1; e <= count; ++e)
    {
        Mark m;
        m.echo = e;
        m.trueX = timeToX (proc.getEchoTimeSeconds (e));
        m.drawX = m.trueX;
        const float gain = proc.getEchoTotalGain (e);
        m.audible = gain > 0.0f;
        m.top = m.audible ? dbToY (juce::Decibels::gainToDecibels (gain)) : plot.getBottom() - 8.0f;
        m.colour = pitchColour (proc.getEchoPitchSemitones (e));
        marks.push_back (m);
    }
    std::sort (marks.begin(), marks.end(), [] (const Mark& a, const Mark& b) { return a.trueX < b.trueX; });

    const float gap = barW + 4.0f;
    for (size_t i = 0; i < marks.size();)
    {
        size_t j = i + 1;
        while (j < marks.size() && marks[j].trueX - marks[i].trueX < gap * (float) (j - i))
            ++j;
        const float centre = 0.5f * (marks[i].trueX + marks[j - 1].trueX);
        const float span = gap * (float) (j - i);
        float start = centre - span * 0.5f + gap * 0.5f;
        const float left = plot.getX() + barW * 0.5f;
        const float right = plot.getRight() - span + gap * 0.5f;
        start = right > left ? juce::jlimit (left, right, start) : left;
        for (size_t k = i; k < j; ++k)
            marks[k].drawX = start + gap * (float) (k - i);
        i = j;
    }

    g.setFont (juce::FontOptions (11.0f));
    for (const auto& m : marks)
    {
        if (std::abs (m.drawX - m.trueX) > 2.0f)
        {
            g.setColour (m.colour.withAlpha (0.45f));
            g.drawLine (m.trueX, plot.getBottom(), m.drawX, m.top, 1.0f);
        }
        if (m.audible)
        {
            g.setColour (m.colour);
            g.fillRoundedRectangle (m.drawX - barW * 0.5f, m.top, barW, plot.getBottom() - m.top, 2.0f);
        }
        else
        {
            g.setColour (kTextDim.withAlpha (0.5f));
            g.drawRoundedRectangle (m.drawX - barW * 0.5f, plot.getBottom() - 8.0f, barW, 8.0f, 2.0f, 1.0f);
        }
        g.setColour (kText);
        g.drawText (juce::String (m.echo), juce::Rectangle<float> (m.drawX - 12.0f, plot.getY() - 1.0f, 24.0f, 12.0f),
                    juce::Justification::centred);
    }
}

//==============================================================================
EchoCell::EchoCell (ChouchouDelayAudioProcessor& p, int echoIndex) : proc (p), echo (echoIndex)
{
    onButton.setTooltip ("Echo " + juce::String (echo) + " on/off");
    addAndMakeVisible (onButton);
    onAttach = std::make_unique<ButtonAttachment> (proc.getAPVTS(), ChouchouDelayAudioProcessor::idOn (echo), onButton);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void EchoCell::refresh (bool selected)
{
    isSelected = selected;
    setAlpha (echo <= proc.getEchoCount() ? 1.0f : 0.35f);
    repaint();
}

void EchoCell::resized()
{
    onButton.setBounds (getWidth() - 26, 2, 24, 22);
}

void EchoCell::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = proc.isEchoOn (echo);
    const double semis = proc.getEchoPitchSemitones (echo);

    g.setColour (isSelected ? kPanelHi.brighter (0.15f) : kPanel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? pitchColour (semis).withAlpha (0.9f) : kPanelHi);
    g.drawRoundedRectangle (r, 6.0f, isSelected ? 2.0f : 1.0f);

    auto text = r.reduced (6.0f, 4.0f);
    g.setColour (on ? kText : kTextDim);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    {
        auto head = text.removeFromTop (18.0f);
        g.drawText (juce::String (echo), head, juce::Justification::centredLeft);
        juce::String fx;
        if (proc.isEchoGateOn (echo)) fx += "G";
        if (proc.isEchoCompOn (echo)) fx += (fx.isEmpty() ? "" : " ") + juce::String ("C");
        if (proc.isEchoInsertLoaded (echo) && ! proc.isEchoInsertBypassed (echo))
            fx += (fx.isEmpty() ? "" : " ") + juce::String ("I");
        if (fx.isNotEmpty())
        {
            g.setColour (kWarm);
            g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (fx, head.withTrimmedLeft (22).withTrimmedRight (20), juce::Justification::centredLeft);
            g.setColour (on ? kText : kTextDim);
            g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        }
    }

    const float lvlDb = proc.getAPVTS().getRawParameterValue (ChouchouDelayAudioProcessor::idLevel (echo))->load();
    const auto lvl = lvlDb <= ChouchouDelayAudioProcessor::kLevelFloorDb ? juce::String ("-inf") : signedString (lvlDb, 1);
    const float pan = proc.getEchoPan (echo);

    auto bar = text.removeFromBottom (7.0f).reduced (2.0f, 1.0f);
    g.setColour (kPanelHi);
    g.fillRoundedRectangle (bar, 2.0f);
    const float x = bar.getX() + (pan + 1.0f) * 0.5f * bar.getWidth();
    g.setColour (on ? kAccent : kTextDim);
    g.fillRoundedRectangle (juce::Rectangle<float> (x - 2.0f, bar.getY(), 4.0f, bar.getHeight()), 1.0f);

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (on ? kText.withAlpha (0.85f) : kTextDim);
    const float lineH = juce::jmin (14.0f, text.getHeight() / 4.0f);
    const bool wholeSemis = std::abs (semis - std::round (semis)) < 1.0e-6;
    static const char* shortNote[] = { "1/2", "1/4", "1/8", "1/16", "1/32", "1/64" };
    static const char* tupletMark[] = { "", "t", "/5", "/6", "/7" };
    juce::String timeLine = formatSeconds (proc.getEchoTimeSeconds (echo));
    if (proc.getTempoMode() != 0)
        timeLine = juce::String (shortNote[proc.getEchoRhythm (echo)])
                   + tupletMark[proc.getEchoTuplet (echo)]
                   + " x" + juce::String (proc.getEchoRhythmCount (echo));
    const int fbPct = (int) std::lround (proc.getEchoFeedback (echo) * 100.0f);
    const juce::String lines[] = { "L " + lvl,
                                   "P " + signedString (semis, wholeSemis ? 0 : 2),
                                   timeLine,
                                   "FB " + juce::String (fbPct) + "%" };
    for (const auto& line : lines)
        g.drawFittedText (line, text.removeFromTop (lineH).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
}

void EchoCell::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && onOpen)
        onOpen (echo);
}

//==============================================================================
EchoPage::EchoPage (ChouchouDelayAudioProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);

    title.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    title.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (title);

    closeButton.onClick = [this] { close(); };
    addAndMakeVisible (closeButton);

    prevButton.setTooltip ("Previous echo");
    nextButton.setTooltip ("Next echo");
    prevButton.onClick = [this] { showEcho (echo > 1 ? echo - 1 : ChouchouDelayAudioProcessor::kMaxEchoes); };
    nextButton.onClick = [this] { showEcho (echo < ChouchouDelayAudioProcessor::kMaxEchoes ? echo + 1 : 1); };
    addAndMakeVisible (prevButton);
    addAndMakeVisible (nextButton);
    addAndMakeVisible (onButton);

    tapButton.setTooltip ("Click repeatedly with the mouse to set this echo Time (ms)");
    tapButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a3338));
    tapButton.setColour (juce::TextButton::buttonOnColourId, kAccent);
    tapButton.setColour (juce::TextButton::textColourOffId, kText);
    tapButton.onClick = [this] { proc.tapEchoTime (echo); refresh(); };
    addAndMakeVisible (tapButton);

    setupKnob (timeKnob, timeName, "Time");
    setupKnob (feedbackKnob, feedbackName, "Feedback");
    setupKnob (levelKnob, levelName, "Level");
    setupKnob (panKnob, panName, "Pan");
    setupKnob (lowCutKnob, lowCutName, "Low Cut");
    setupKnob (highCutKnob, highCutName, "High Cut");
    setupKnob (pitchKnob, pitchName, "Pitch");
    setupKnob (fineKnob, fineName, "Fine");
    setupKnob (offsetKnob, offsetName, "Offset");
    setupKnob (countKnob, countName, "Count");
    panKnob.setTooltip ("Pan for this echo. Centre feeds both sides.");
    timeKnob.setTooltip ("Absolute delay time for this echo in Manual mode");
    feedbackKnob.setTooltip ("How much of this echo feeds back into the delay line");
    lowCutKnob.setTooltip ("High-pass filter on this echo (20 Hz = off)");
    highCutKnob.setTooltip ("Low-pass filter on this echo (20000 Hz = open)");
    countKnob.setTooltip ("How many of the chosen note, from 1 to 64.");

    rhythmName.setText ("Rhythm", juce::dontSendNotification);
    rhythmName.setJustificationType (juce::Justification::centred);
    rhythmName.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (rhythmName);
    rhythmBox.addItemList ({ "Half", "Quarter", "8th", "16th", "32nd", "64th" }, 1);
    rhythmBox.setTooltip ("Note for this echo when tempo is Real-time or Tap.");
    addAndMakeVisible (rhythmBox);

    tupletName.setText ("Tuplet", juce::dontSendNotification);
    tupletName.setJustificationType (juce::Justification::centred);
    tupletName.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (tupletName);
    tupletBox.addItemList ({ "Straight", "Triplet", "Quintuplet", "Sextuplet", "Septuplet" }, 1);
    tupletBox.setTooltip ("Straight or tuplet subdivision when tempo-synced.");
    addAndMakeVisible (tupletBox);

    for (auto* l : { &offsetReadout, &infoReadout, &tapReadout })
    {
        l->setJustificationType (juce::Justification::centred);
        l->setColour (juce::Label::textColourId, kText);
        addAndMakeVisible (*l);
    }
    offsetReadout.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    offsetReadout.setColour (juce::Label::textColourId, kAccent);
    infoReadout.setFont (juce::FontOptions (12.0f));
    infoReadout.setColour (juce::Label::textColourId, kTextDim);
    delayReadout.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    delayReadout.setJustificationType (juce::Justification::centred);
    delayReadout.setColour (juce::Label::textColourId, kAccent);
    addAndMakeVisible (delayReadout);
    tapReadout.setFont (juce::FontOptions (12.0f));
    tapReadout.setColour (juce::Label::textColourId, kAccent);

    // ---- tabs ----------------------------------------------------------------------------------
    delayTab.setClickingTogglesState (false);
    fxTab.setClickingTogglesState (false);
    delayTab.setTooltip ("Time, feedback, filters, pan, pitch and rhythm of this echo");
    fxTab.setTooltip ("Gate, Comp and one Insert plug-in on this echo");
    delayTab.onClick = [this] { setTab (0); };
    fxTab.onClick = [this] { setTab (1); };
    addAndMakeVisible (delayTab);
    addAndMakeVisible (fxTab);

    // ---- FX tab --------------------------------------------------------------------------------
    struct Def { const char* id; const char* label; };
    static const Def defs[14] = {
        { "gateAmt", "Amount" }, { "gateThresh", "Threshold" }, { "gateAtk", "Attack" },
        { "gateRel", "Release" }, { "gateMix", "Mix" }, { "gateMakeup", "Makeup" },
        { "compLowThresh", "Boost Thresh" }, { "compUpRatio", "Boost Ratio" }, { "compHighThresh", "Thresh" },
        { "compDownRatio", "Ratio" }, { "compGrAtk", "Attack" }, { "compGrRel", "Release" },
        { "compMix", "Mix" }, { "compMakeup", "Makeup" } };
    auto& apvtsRef = proc.getAPVTS();
    for (size_t i = 0; i < fxKnobs.size(); ++i)
    {
        auto& k = fxKnobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 20);
        k.name.setText (defs[i].label, juce::dontSendNotification);
        k.name.setJustificationType (juce::Justification::centred);
        k.name.setColour (juce::Label::textColourId, kTextDim);
        k.attach = std::make_unique<SliderAttachment> (apvtsRef, defs[i].id, k.slider);
        addAndMakeVisible (k.slider);
        addAndMakeVisible (k.name);
    }
    gateTitle.setText ("Gate  (settings shared by every echo that has Gate on)", juce::dontSendNotification);
    compTitle.setText ("Comp  (settings shared by every echo that has Comp on)", juce::dontSendNotification);
    for (auto* l : { &gateTitle, &compTitle })
    {
        l->setFont (juce::FontOptions (14.0f, juce::Font::bold));
        l->setColour (juce::Label::textColourId, kAccent);
        addAndMakeVisible (*l);
    }
    gateAutoAttach = std::make_unique<ButtonAttachment> (apvtsRef, "gateAutoGain", gateAutoButton);
    compAutoAttach = std::make_unique<ButtonAttachment> (apvtsRef, "compAutoGain", compAutoButton);
    gateOnButton.setTooltip ("Spectral gate on this echo only");
    compOnButton.setTooltip ("Boost + compressor on this echo only");
    insertBypassButton.setTooltip ("Bypass the insert plug-in on this echo");
    for (auto* b : { &gateOnButton, &compOnButton, &gateAutoButton, &compAutoButton, &insertBypassButton })
        addAndMakeVisible (*b);
    for (auto* b : { &insertLoadButton, &insertClearButton, &insertOpenButton })
        addAndMakeVisible (*b);

    insertLoadButton.onClick = [this]
    {
        auto& list = proc.getPluginList();
        juce::PopupMenu menu;
        juce::KnownPluginList::addToMenu (menu, list.getTypes(), juce::KnownPluginList::sortAlphabetically);
        if (list.getNumTypes() == 0)
            menu.addItem (-1, "No plug-ins found yet (scan from the Standalone)", false);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&insertLoadButton),
                            [this] (int result)
                            {
                                if (result <= 0) return;
                                const auto types = proc.getPluginList().getTypes();
                                const int index = juce::KnownPluginList::getIndexChosenByMenu (types, result);
                                if (juce::isPositiveAndBelow (index, types.size()))
                                    proc.loadEchoInsertAsync (echo, types.getReference (index));
                            });
    };
    insertClearButton.onClick = [this]
    {
        insertWindow.reset();
        insertEditor.reset();
        insertKeepAlive.reset();
        proc.clearEchoInsert (echo);
        refresh();
    };
    insertOpenButton.onClick = [this]
    {
        insertKeepAlive = proc.getEchoInsertShared (echo);
        insertEditor = proc.createEchoInsertEditor (echo);
        if (insertEditor == nullptr)
            return;
        class InsertWindow : public juce::DocumentWindow
        {
        public:
            InsertWindow (const juce::String& name, std::unique_ptr<juce::AudioProcessorEditor> ed)
                : DocumentWindow (name, kPanel, DocumentWindow::closeButton)
            {
                setUsingNativeTitleBar (true);
                setContentOwned (ed.release(), true);
                setResizable (true, false);
                centreWithSize (getWidth(), getHeight());
                setVisible (true);
            }
            void closeButtonPressed() override { setVisible (false); }
        };
        insertWindow = std::make_unique<InsertWindow> (proc.getEchoInsertName (echo), std::move (insertEditor));
    };
    insertNameLabel.setColour (juce::Label::textColourId, kAccent);
    fxStatusLabel.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (insertNameLabel);
    addAndMakeVisible (fxStatusLabel);

    setVisible (false);
    setTab (0);
}

void EchoPage::setTab (int newTab)
{
    tab = newTab == 1 ? 1 : 0;
    const bool delayShown = tab == 0;

    for (auto* c : std::initializer_list<juce::Component*> {
             &timeKnob, &feedbackKnob, &levelKnob, &panKnob, &lowCutKnob, &highCutKnob, &pitchKnob, &fineKnob,
             &offsetKnob, &countKnob, &timeName, &feedbackName, &levelName, &panName, &lowCutName, &highCutName,
             &pitchName, &fineName, &offsetName, &countName, &rhythmName, &tupletName, &rhythmBox, &tupletBox,
             &offsetReadout, &delayReadout, &tapReadout, &tapButton })
        c->setVisible (delayShown);

    for (auto& k : fxKnobs)
    {
        k.slider.setVisible (! delayShown);
        k.name.setVisible (! delayShown);
    }
    for (auto* c : std::initializer_list<juce::Component*> {
             &gateTitle, &compTitle, &gateOnButton, &compOnButton, &gateAutoButton, &compAutoButton,
             &insertBypassButton, &insertLoadButton, &insertClearButton, &insertOpenButton, &insertNameLabel,
             &fxStatusLabel })
        c->setVisible (! delayShown);

    delayTab.setColour (juce::TextButton::buttonColourId, delayShown ? kAccent.darker (0.3f) : kPanelHi);
    fxTab.setColour (juce::TextButton::buttonColourId, delayShown ? kPanelHi : kAccent.darker (0.3f));
    resized();
    refresh();
    repaint();
}

void EchoPage::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, 22);
    addAndMakeVisible (s);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (l);
}

void EchoPage::showEcho (int echoIndex)
{
    echo = juce::jlimit (1, ChouchouDelayAudioProcessor::kMaxEchoes, echoIndex);
    auto& apvts = proc.getAPVTS();

    gateOnAttach.reset(); compOnAttach.reset(); insertBypassAttach.reset();
    onAttach.reset();
    timeAttach.reset(); feedbackAttach.reset(); levelAttach.reset(); panAttach.reset();
    lowCutAttach.reset(); highCutAttach.reset(); pitchAttach.reset(); fineAttach.reset();
    offsetAttach.reset(); countAttach.reset(); rhythmAttach.reset(); tupletAttach.reset();

    gateOnAttach       = std::make_unique<ButtonAttachment> (apvts, ChouchouDelayAudioProcessor::idGateOn (echo), gateOnButton);
    compOnAttach       = std::make_unique<ButtonAttachment> (apvts, ChouchouDelayAudioProcessor::idCompOn (echo), compOnButton);
    insertBypassAttach = std::make_unique<ButtonAttachment> (apvts, ChouchouDelayAudioProcessor::idInsBypass (echo), insertBypassButton);
    onAttach       = std::make_unique<ButtonAttachment> (apvts, ChouchouDelayAudioProcessor::idOn (echo), onButton);
    timeAttach     = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idTimeMs (echo), timeKnob);
    feedbackAttach = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idFeedback (echo), feedbackKnob);
    levelAttach    = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idLevel (echo), levelKnob);
    panAttach      = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idPan (echo), panKnob);
    lowCutAttach   = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idLowCut (echo), lowCutKnob);
    highCutAttach  = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idHighCut (echo), highCutKnob);
    pitchAttach    = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idPitch (echo), pitchKnob);
    fineAttach     = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idFine (echo), fineKnob);
    offsetAttach   = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idOffset (echo), offsetKnob);
    countAttach    = std::make_unique<SliderAttachment> (apvts, ChouchouDelayAudioProcessor::idRhythmCount (echo), countKnob);
    rhythmAttach   = std::make_unique<ComboAttachment> (apvts, ChouchouDelayAudioProcessor::idRhythm (echo), rhythmBox);
    tupletAttach   = std::make_unique<ComboAttachment> (apvts, ChouchouDelayAudioProcessor::idTuplet (echo), tupletBox);

    title.setText ("Echo " + juce::String (echo), juce::dontSendNotification);
    setVisible (true);
    toFront (true);
    grabKeyboardFocus();
    refresh();
    repaint();
}

void EchoPage::close()
{
    setVisible (false);
    if (onClosed)
        onClosed();
}

void EchoPage::refresh()
{
    if (! isVisible())
        return;

    const double pct = proc.getEchoOffsetPercent (echo);
    const bool tempo = proc.getTempoMode() != 0;
    const double delaySec = proc.getEchoTimeSeconds (echo);
    const auto delaySamples = (juce::int64) proc.getEchoDelaySamples (echo);

    if (tempo)
    {
        offsetReadout.setText (juce::String (proc.getEchoRhythmCount (echo)) + " x "
                                   + ChouchouDelayAudioProcessor::rhythmName (proc.getEchoRhythm (echo))
                                   + " " + ChouchouDelayAudioProcessor::tupletName (proc.getEchoTuplet (echo))
                                   + "  offset " + signedString (pct, 1) + "%  =  "
                                   + formatSeconds (delaySec),
                               juce::dontSendNotification);
    }
    else
    {
        offsetReadout.setText ("Time " + juce::String (proc.getEchoTimeMs (echo), 1) + " ms  x (1 + "
                                   + signedString (pct, 1) + "%)  =  " + formatSeconds (delaySec)
                                   + " / " + juce::String (delaySamples) + " smp",
                               juce::dontSendNotification);
    }

    const float manualAlpha = tempo ? 0.35f : 1.0f;
    const float rhythmAlpha = tempo ? 1.0f : 0.35f;
    timeKnob.setAlpha (manualAlpha);
    timeName.setAlpha (manualAlpha);
    tapButton.setAlpha (manualAlpha);
    rhythmBox.setAlpha (rhythmAlpha);
    rhythmName.setAlpha (rhythmAlpha);
    tupletBox.setAlpha (rhythmAlpha);
    tupletName.setAlpha (rhythmAlpha);
    countKnob.setAlpha (rhythmAlpha);
    countName.setAlpha (rhythmAlpha);

    const auto pitchCol = pitchColour (proc.getEchoPitchSemitones (echo));
    pitchKnob.setColour (juce::Slider::rotarySliderFillColourId, pitchCol);
    fineKnob.setColour (juce::Slider::rotarySliderFillColourId, pitchCol);

    delayReadout.setText ("Delay  " + formatSeconds (delaySec) + "   |   FB "
                              + juce::String ((int) std::lround (proc.getEchoFeedback (echo) * 100.0f)) + "%"
                              + "   |   HP " + juce::String (proc.getEchoLowCutHz (echo), 0) + " Hz"
                              + "   LP " + juce::String (proc.getEchoHighCutHz (echo), 0) + " Hz",
                          juce::dontSendNotification);

    const float tapMs = proc.getEchoTapMs (echo);
    tapReadout.setText (tapMs > 0.0f ? ("Last tap: " + juce::String (tapMs, 0) + " ms") : "Tap with mouse to set Time",
                        juce::dontSendNotification);

    juce::String info = "Gain " + gainToDbString (proc.getEchoTotalGain (echo))
                        + "  (decay " + gainToDbString (proc.getEchoDecayGain (echo))
                        + ", level " + gainToDbString (proc.getEchoLevelGain (echo)) + ")"
                        + "   |   Pitch " + signedString (proc.getEchoPitchSemitones (echo), 2) + " st"
                        + "   |   Pan " + signedString (proc.getEchoPan (echo), 2);
    if (echo > proc.getEchoCount())
        info = "Inactive: beyond Echo Count (" + juce::String (proc.getEchoCount()) + ")   |   " + info;
    else if (echo > proc.getBufferCapacityEchoes())
        info = "Buffer growing, echo will fade in shortly   |   " + info;
    infoReadout.setText (info, juce::dontSendNotification);

    const auto insName = proc.getEchoInsertName (echo);
    insertNameLabel.setText (insName.isNotEmpty() ? ("Insert: " + insName) : "Insert: (empty)",
                             juce::dontSendNotification);
    fxStatusLabel.setText (proc.getUiStatus(), juce::dontSendNotification);
    insertOpenButton.setEnabled (proc.isEchoInsertLoaded (echo));
    insertClearButton.setEnabled (proc.isEchoInsertLoaded (echo));
    fxTab.setButtonText (proc.isEchoGateOn (echo) || proc.isEchoCompOn (echo) || proc.isEchoInsertLoaded (echo)
                             ? "FX *" : "FX");
}

juce::Rectangle<int> EchoPage::panelBounds() const
{
    const int w = juce::jmin (980, getWidth() - 40);
    const int h = juce::jmin (700, getHeight() - 40);
    return getLocalBounds().withSizeKeepingCentre (w, h);
}

void EchoPage::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    const auto panel = panelBounds().toFloat();
    g.setColour (kPanel);
    g.fillRoundedRectangle (panel, 12.0f);
    g.setColour (pitchColour (proc.getEchoPitchSemitones (echo)).withAlpha (0.8f));
    g.drawRoundedRectangle (panel.reduced (0.5f), 12.0f, 1.5f);
}

void EchoPage::resized()
{
    auto r = panelBounds().reduced (18, 14);

    auto header = r.removeFromTop (36);
    closeButton.setBounds (header.removeFromRight (36));
    header.removeFromRight (8);
    nextButton.setBounds (header.removeFromRight (40).reduced (0, 4));
    header.removeFromRight (4);
    prevButton.setBounds (header.removeFromRight (40).reduced (0, 4));
    header.removeFromRight (8);
    tapButton.setBounds (header.removeFromRight (70).reduced (0, 4));
    header.removeFromRight (8);
    onButton.setBounds (header.removeFromRight (70));
    header.removeFromRight (8);
    fxTab.setBounds (header.removeFromRight (70).reduced (0, 4));
    delayTab.setBounds (header.removeFromRight (70).reduced (0, 4));
    title.setBounds (header);

    r.removeFromTop (6);
    infoReadout.setBounds (r.removeFromBottom (20));
    fxStatusLabel.setBounds (r.removeFromBottom (18));
    tapReadout.setBounds (fxStatusLabel.getBounds());
    offsetReadout.setBounds (r.removeFromBottom (22));
    delayReadout.setBounds (r.removeFromBottom (26));
    r.removeFromBottom (6);

    // ---- FX tab layout (same content area) ----
    {
        auto fx = r.withTrimmedBottom (26);
        auto insertRow = fx.removeFromBottom (40);
        insertLoadButton.setBounds (insertRow.removeFromLeft (100).reduced (2));
        insertClearButton.setBounds (insertRow.removeFromLeft (70).reduced (2));
        insertOpenButton.setBounds (insertRow.removeFromLeft (90).reduced (2));
        insertBypassButton.setBounds (insertRow.removeFromLeft (100).reduced (2));
        insertNameLabel.setBounds (insertRow.reduced (8, 0));

        auto place = [] (juce::Rectangle<int> area, FxKnob* first, int n)
        {
            const int w = area.getWidth() / n;
            for (int i = 0; i < n; ++i)
            {
                auto col = area.removeFromLeft (w).reduced (4, 0);
                first[i].name.setBounds (col.removeFromTop (18));
                first[i].slider.setBounds (col);
            }
        };

        auto gateArea = fx.removeFromTop (fx.getHeight() / 2);
        auto gateHead = gateArea.removeFromTop (26);
        gateOnButton.setBounds (gateHead.removeFromLeft (160));
        gateAutoButton.setBounds (gateHead.removeFromLeft (110));
        gateTitle.setBounds (gateHead);
        place (gateArea, &fxKnobs[0], 6);

        auto compHead = fx.removeFromTop (26);
        compOnButton.setBounds (compHead.removeFromLeft (160));
        compAutoButton.setBounds (compHead.removeFromLeft (110));
        compTitle.setBounds (compHead);
        place (fx, &fxKnobs[6], 8);
    }

    auto row1 = r.removeFromTop (r.getHeight() / 3);
    auto row2 = r.removeFromTop (r.getHeight() / 2);
    auto row3 = r;

    const int w1 = row1.getWidth() / 4;
    juce::Slider* row1Knobs[] = { &timeKnob, &feedbackKnob, &levelKnob, &panKnob };
    juce::Label* row1Names[] = { &timeName, &feedbackName, &levelName, &panName };
    for (int i = 0; i < 4; ++i)
    {
        auto col = row1.removeFromLeft (w1).reduced (6, 0);
        row1Names[i]->setBounds (col.removeFromTop (18));
        row1Knobs[i]->setBounds (col.withTrimmedBottom (10));
    }

    const int w2 = row2.getWidth() / 4;
    juce::Slider* row2Knobs[] = { &lowCutKnob, &highCutKnob, &pitchKnob, &fineKnob };
    juce::Label* row2Names[] = { &lowCutName, &highCutName, &pitchName, &fineName };
    for (int i = 0; i < 4; ++i)
    {
        auto col = row2.removeFromLeft (w2).reduced (6, 0);
        row2Names[i]->setBounds (col.removeFromTop (18));
        row2Knobs[i]->setBounds (col.withTrimmedBottom (10));
    }

    const int w3 = row3.getWidth() / 4;
    auto rhythmCol = row3.removeFromLeft (w3).reduced (6, 0);
    rhythmName.setBounds (rhythmCol.removeFromTop (18));
    rhythmBox.setBounds (rhythmCol.removeFromTop (28).reduced (4, 0));

    auto countCol = row3.removeFromLeft (w3).reduced (6, 0);
    countName.setBounds (countCol.removeFromTop (18));
    countKnob.setBounds (countCol);

    auto tupletCol = row3.removeFromLeft (w3).reduced (6, 0);
    tupletName.setBounds (tupletCol.removeFromTop (18));
    tupletBox.setBounds (tupletCol.removeFromTop (28).reduced (4, 0));

    auto offsetCol = row3.reduced (6, 0);
    offsetName.setBounds (offsetCol.removeFromTop (18));
    offsetKnob.setBounds (offsetCol);
}

void EchoPage::mouseDown (const juce::MouseEvent& e)
{
    if (! panelBounds().contains (e.getPosition()))
        close();
}

bool EchoPage::keyPressed (const juce::KeyPress& key)
{
    if (dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        close();
        return true;
    }
    return false;
}

//==============================================================================
ChouchouDelayAudioProcessorEditor::ChouchouDelayAudioProcessorEditor (ChouchouDelayAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), timeline (p), page (p)
{
    setLookAndFeel (&lnf);
    setWantsKeyboardFocus (true);

    title.setText ("chouchouDelay", juce::dontSendNotification);
    title.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    addAndMakeVisible (title);
    subtitle.setText ("multi-tap delay  |  time / feedback / filter / pan per echo  |  Tap per echo", juce::dontSendNotification);
    subtitle.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (subtitle);

    auto& apvts = proc.getAPVTS();
    setupKnob (countKnob, countName, "Echo Count");
    setupKnob (intervalKnob, intervalName, "Interval (all echoes)");
    intervalKnob.setTooltip ("Manual mode: turning this sets the Time of every echo to n x Interval "
                             "(echo 1 = 1 x, echo 2 = 2 x ...). Fine-tune each echo afterwards on its own page.");
    setupKnob (decayKnob, decayName, "Decay (to -80 dB)");
    setupKnob (mixKnob, mixName, "Mix (dry / wet)");

    countAttach    = std::make_unique<SliderAttachment> (apvts, "echoCount", countKnob);
    intervalAttach = std::make_unique<SliderAttachment> (apvts, "interval", intervalKnob);
    decayAttach    = std::make_unique<SliderAttachment> (apvts, "decay", decayKnob);
    mixAttach      = std::make_unique<SliderAttachment> (apvts, "mix", mixKnob);

    tempoModeBox.addItemList ({ "Manual", "Real-time", "Tap" }, 1);
    tempoModeBox.setTooltip ("Manual: time in seconds. Real-time: tempo is measured from the signal. Tap: click the Tap button with the mouse.");
    addAndMakeVisible (tempoModeBox);
    tempoModeAttach = std::make_unique<chouchou_delay_ui::ComboAttachment> (apvts, "tempoMode", tempoModeBox);

    tapButton.setButtonText ("Tap");
    tapButton.setTooltip ("Click repeatedly with the mouse to set the tempo. Switches to Tap mode.");
    tapButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a3338));
    tapButton.setColour (juce::TextButton::buttonOnColourId, kAccent);
    tapButton.setColour (juce::TextButton::textColourOffId, kText);
    tapButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff1a1f22));
    tapButton.onClick = [this]
    {
        proc.tapTempo();
        if (auto* mode = proc.getAPVTS().getParameter ("tempoMode"))
        {
            mode->beginChangeGesture();
            mode->setValueNotifyingHost (mode->convertTo0to1 (2.0f));
            mode->endChangeGesture();
        }
    };
    addAndMakeVisible (tapButton);

    bpmReadout.setJustificationType (juce::Justification::centredLeft);
    bpmReadout.setColour (juce::Label::textColourId, kAccent);
    addAndMakeVisible (bpmReadout);
    tempoHint.setJustificationType (juce::Justification::centredLeft);
    tempoHint.setColour (juce::Label::textColourId, kTextDim);
    tempoHint.setText ("Global Tap sets BPM. Open an echo and use its Tap to set that echo Time with the mouse.",
                       juce::dontSendNotification);
    addAndMakeVisible (tempoHint);

    unitButton.setTooltip ("Show interval in milliseconds or samples");
    unitButton.onClick = [this]
    {
        proc.getAPVTS().state.setProperty ("intervalUnit", intervalInSamples() ? "ms" : "smp", nullptr);
        applyIntervalUnit();
    };
    addAndMakeVisible (unitButton);

    intervalReadout.setJustificationType (juce::Justification::centred);
    intervalReadout.setColour (juce::Label::textColourId, kAccent);
    addAndMakeVisible (intervalReadout);

    addAndMakeVisible (timeline);

    gridTitle.setText ("Echoes  (click a cell to open its page)", juce::dontSendNotification);
    gridTitle.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (gridTitle);

    for (int i = 0; i < ChouchouDelayAudioProcessor::kMaxEchoes; ++i)
    {
        cells[(size_t) i] = std::make_unique<EchoCell> (proc, i + 1);
        cells[(size_t) i]->onOpen = [this] (int e) { openEcho (e); };
        addAndMakeVisible (*cells[(size_t) i]);
    }

    footer.setColour (juce::Label::textColourId, kTextDim);
    footer.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (footer);

    page.onClosed = [this] { grabKeyboardFocus(); timerCallback(); };
    addChildComponent (page);

    applyIntervalUnit();

    setResizable (true, true);
    setResizeLimits (1000, 660, 1800, 1200);
    setSize (1200, 760);

    timerCallback();
    intervalParam = apvts.getParameter ("interval");
    if (intervalParam != nullptr)
        intervalParam->addListener (this);
    startTimerHz (20);
}

ChouchouDelayAudioProcessorEditor::~ChouchouDelayAudioProcessorEditor()
{
    stopTimer();
    if (intervalParam != nullptr)
        intervalParam->removeListener (this);
    setLookAndFeel (nullptr);
}

void ChouchouDelayAudioProcessorEditor::parameterGestureChanged (int, bool starting)
{
    intervalGesture.store (starting);
}

void ChouchouDelayAudioProcessorEditor::parameterValueChanged (int, float)
{
    // Only a change made by the user (inside a gesture) re-spaces the echoes. Host automation or a
    // preset load of the Interval must never overwrite the per-echo Times.
    if (intervalGesture.load())
        intervalGridPending.store (true);
}

void ChouchouDelayAudioProcessorEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 120, 24);
    addAndMakeVisible (s);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (l);
}

bool ChouchouDelayAudioProcessorEditor::intervalInSamples() const
{
    return proc.getAPVTS().state.getProperty ("intervalUnit", "ms").toString() == "smp";
}

void ChouchouDelayAudioProcessorEditor::applyIntervalUnit()
{
    const bool smp = intervalInSamples();
    unitButton.setButtonText (smp ? "unit: samples" : "unit: ms");

    intervalKnob.textFromValueFunction = [this] (double v)
    {
        if (intervalInSamples())
            return juce::String (juce::jmax ((juce::int64) 1, (juce::int64) std::llround (v * proc.getSampleRateSafe()))) + " smp";
        return formatSeconds (v);
    };
    intervalKnob.valueFromTextFunction = [this] (const juce::String& text)
    {
        auto t = text.trim().toLowerCase();
        const double v = t.getDoubleValue();
        const double sr = proc.getSampleRateSafe();
        double sec;
        if (t.contains ("smp") || t.contains ("sample")) sec = v / sr;
        else if (t.contains ("ms"))                      sec = v / 1000.0;
        else if (t.endsWith ("s"))                       sec = v;
        else                                             sec = intervalInSamples() ? v / sr : v / 1000.0;
        return juce::jlimit (ChouchouDelayAudioProcessor::kMinIntervalSeconds,
                             ChouchouDelayAudioProcessor::kMaxIntervalSeconds, sec);
    };
    intervalKnob.updateText();
}

void ChouchouDelayAudioProcessorEditor::openEcho (int echo)
{
    page.setBounds (getLocalBounds());
    page.showEcho (echo);
    timerCallback();
}

bool ChouchouDelayAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent()) != nullptr)
        return false;

    if (key == juce::KeyPress::escapeKey && page.isVisible())
    {
        page.close();
        return true;
    }
    return false;
}

void ChouchouDelayAudioProcessorEditor::timerCallback()
{
    if (intervalGridPending.exchange (false) && proc.getTempoMode() == 0)
        proc.applyIntervalToEchoTimes();

    const double sr = proc.getSampleRateSafe();
    const double interval = proc.getIntervalSeconds();
    const int mode = proc.getTempoMode();
    intervalReadout.setText ("= " + juce::String (juce::jmax ((juce::int64) 1, (juce::int64) std::llround (interval * sr)))
                                 + " smp  |  " + formatSeconds (interval)
                                 + "  @ " + juce::String (sr / 1000.0, 1) + " kHz",
                             juce::dontSendNotification);
    const float bpmAlpha = mode == 0 ? 0.35f : 1.0f;
    intervalKnob.setAlpha (mode == 0 ? 1.0f : 0.35f);
    intervalName.setAlpha (mode == 0 ? 1.0f : 0.35f);
    unitButton.setAlpha (mode == 0 ? 1.0f : 0.35f);
    juce::String bpmText ("interval, no tempo");
    if (mode != 0)
        bpmText = (mode == 1 ? juce::String ("real-time ") : juce::String ("tap "))
                  + juce::String (proc.getCurrentBpm(), 1) + " BPM";
    bpmReadout.setText (bpmText, juce::dontSendNotification);
    bpmReadout.setAlpha (bpmAlpha);

    const int selected = page.isVisible() ? page.getEcho() : -1;
    for (int i = 0; i < ChouchouDelayAudioProcessor::kMaxEchoes; ++i)
        cells[(size_t) i]->refresh (i + 1 == selected);

    page.refresh();
    timeline.repaint();

    juce::String status = "Buffer: " + juce::String (proc.getBufferCapacityEchoes()) + " echoes, "
                          + formatMegabytes (proc.getBufferBytes())
                          + " (" + juce::String (proc.getBufferChannels()) + " ch)";
    if (proc.isBufferResizePending())
        status << "  |  resizing to " << proc.getEchoCount() << " echoes...";
    status << "  |  latency 0 smp";
    footer.setText (status, juce::dontSendNotification);
}

void ChouchouDelayAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
}

void ChouchouDelayAudioProcessorEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 14);

    auto header = r.removeFromTop (36);
    title.setBounds (header.removeFromLeft (220));
    subtitle.setBounds (header);

    auto tempo = r.removeFromTop (28);
    tempoModeBox.setBounds (tempo.removeFromLeft (168).reduced (0, 2));
    tempo.removeFromLeft (6);
    tapButton.setBounds (tempo.removeFromLeft (110).reduced (0, 1));
    tempo.removeFromLeft (8);
    bpmReadout.setBounds (tempo.removeFromLeft (150));
    tempoHint.setBounds (tempo);

    footer.setBounds (r.removeFromBottom (24));
    r.removeFromBottom (6);

    auto top = r.removeFromTop (juce::jlimit (190, 260, r.getHeight() / 3));
    const int colW = top.getWidth() / 4;
    juce::Slider* knobs[] = { &countKnob, &intervalKnob, &decayKnob, &mixKnob };
    juce::Label* names[] = { &countName, &intervalName, &decayName, &mixName };
    for (int i = 0; i < 4; ++i)
    {
        auto col = top.removeFromLeft (colW).reduced (16, 0);
        names[i]->setBounds (col.removeFromTop (22));
        if (i == 1)
        {
            auto bottom = col.removeFromBottom (52);
            intervalReadout.setBounds (bottom.removeFromTop (24));
            unitButton.setBounds (bottom.withSizeKeepingCentre (juce::jmin (140, bottom.getWidth()), 24));
        }
        knobs[i]->setBounds (col);
    }

    r.removeFromTop (10);
    timeline.setBounds (r.removeFromTop (juce::jlimit (130, 220, r.getHeight() / 3)));
    r.removeFromTop (10);
    gridTitle.setBounds (r.removeFromTop (22));
    r.removeFromTop (4);

    constexpr int perRow = 16;
    const int rowH = r.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
    {
        auto line = r.removeFromTop (rowH);
        const int cellW = line.getWidth() / perRow;
        for (int c = 0; c < perRow; ++c)
            cells[(size_t) (row * perRow + c)]->setBounds (line.removeFromLeft (cellW).reduced (2));
    }

    page.setBounds (getLocalBounds());
}
