#include "PluginEditor.h"

namespace
{
    const juce::Colour kBg     { 0xff14161b };
    const juce::Colour kPanel  { 0xff1e222a };
    const juce::Colour kText   { 0xffe6e9ef };
    const juce::Colour kDim    { 0xff8a93a3 };
    const juce::Colour kAccent { 0xff4fd1c5 };
    const juce::Colour kTrack  { 0xff2a303b };
}

ChouchouFaderCAudioProcessorEditor::ChouchouFaderCAudioProcessorEditor (ChouchouFaderCAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setSize (760, 340);

    stereoLabel.setText ("Stereo", juce::dontSendNotification);
    stereoLabel.setColour (juce::Label::textColourId, kDim);
    addAndMakeVisible (stereoLabel);
    stereoBox.addItem ("Link", 1);
    stereoBox.addItem ("Dual", 2);
    stereoBox.setColour (juce::ComboBox::backgroundColourId, kPanel);
    stereoBox.setColour (juce::ComboBox::textColourId, kText);
    stereoBox.setColour (juce::ComboBox::outlineColourId, kTrack);
    addAndMakeVisible (stereoBox);

    auto setup = [this] (juce::Slider& s, juce::Label& lab, const juce::String& name, const juce::String& suffix)
    {
        styleSlider (s, suffix);
        lab.setText (name, juce::dontSendNotification);
        lab.setColour (juce::Label::textColourId, kDim);
        lab.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (s);
        addAndMakeVisible (lab);
    };

    setup (thresholdSlider, thresholdLabel, "Threshold", " dBFS");
    setup (ratioSlider,     ratioLabel,     "Ratio", "");
    setup (attackSlider,    attackLabel,    "Attack", " ms");
    setup (releaseSlider,   releaseLabel,   "Release", " ms");
    setup (kneeSlider,      kneeLabel,      "Knee", " dB");
    setup (mixSlider,       mixLabel,       "Mix", " %");
    setup (outputSlider,    outputLabel,    "Output", " dB");

    ratioSlider.textFromValueFunction = [] (double v) { return juce::String (v, 2) + " : 1"; };
    ratioSlider.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue(); };

    gainLabel.setJustificationType (juce::Justification::centred);
    gainLabel.setColour (juce::Label::textColourId, kText);
    gainLabel.setFont (juce::FontOptions (26.0f));
    addAndMakeVisible (gainLabel);

    meterLabel.setJustificationType (juce::Justification::centred);
    meterLabel.setColour (juce::Label::textColourId, kDim);
    addAndMakeVisible (meterLabel);

    noteLabel.setText ("Output fader only. One constant gain per steady tone. No added harmonics, EQ, saturation, or limiter.",
                       juce::dontSendNotification);
    noteLabel.setColour (juce::Label::textColourId, kDim);
    noteLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (noteLabel);

    auto& apvts = proc.getAPVTS();
    thresholdAttachment = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kThreshold, thresholdSlider);
    ratioAttachment     = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kRatio, ratioSlider);
    attackAttachment    = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kAttack, attackSlider);
    releaseAttachment   = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kRelease, releaseSlider);
    kneeAttachment      = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kKnee, kneeSlider);
    mixAttachment       = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kMix, mixSlider);
    outputAttachment    = std::make_unique<SliderAttachment> (apvts, ChouchouFaderCAudioProcessor::kOutput, outputSlider);
    stereoAttachment    = std::make_unique<ComboAttachment> (apvts, ChouchouFaderCAudioProcessor::kStereo, stereoBox);

    startTimerHz (30);
}

ChouchouFaderCAudioProcessorEditor::~ChouchouFaderCAudioProcessorEditor()
{
    stopTimer();
}

void ChouchouFaderCAudioProcessorEditor::styleSlider (juce::Slider& s, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
    s.setTextValueSuffix (suffix);
    s.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
    s.setColour (juce::Slider::rotarySliderOutlineColourId, kTrack);
    s.setColour (juce::Slider::textBoxTextColourId, kText);
    s.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    s.setColour (juce::Slider::textBoxBackgroundColourId, kPanel);
    s.setColour (juce::Slider::thumbColourId, kAccent);
}

void ChouchouFaderCAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    g.setColour (kText);
    g.setFont (juce::FontOptions (20.0f));
    g.drawText ("chouchoufaderC", 16, 10, 280, 26, juce::Justification::centredLeft);

    auto drawFader = [&] (float x, float db, const juce::String& name)
    {
        auto fader = juce::Rectangle<float> (x, 56.0f, 28.0f, 220.0f);
        g.setColour (kTrack);
        g.fillRoundedRectangle (fader, 6.0f);
        const float t = (juce::jlimit (-24.0f, 24.0f, db) + 24.0f) / 48.0f;
        const float y = fader.getBottom() - t * fader.getHeight();
        g.setColour (kAccent);
        g.fillRoundedRectangle (fader.getX() - 5.0f, y - 5.0f, fader.getWidth() + 10.0f, 10.0f, 3.0f);
        g.setColour (kDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (name, (int) x - 4, 278, 36, 16, juce::Justification::centred);
    };

    if (proc.isDual())
    {
        drawFader (22.0f, proc.getGainDbL(), "L");
        drawFader (62.0f, proc.getGainDbR(), "R");
    }
    else
    {
        drawFader (36.0f, proc.getGainDb(), "L+R");
    }

    g.setColour (kDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("+24", 96, 50, 36, 14, juce::Justification::centredLeft);
    g.drawText ("0", 96, 156, 36, 14, juce::Justification::centredLeft);
    g.drawText ("-24", 96, 264, 36, 14, juce::Justification::centredLeft);
}

void ChouchouFaderCAudioProcessorEditor::resized()
{
    auto place = [] (juce::Slider& s, juce::Label& lab, int x, int y)
    {
        lab.setBounds (x, y, 120, 18);
        s.setBounds (x, y + 16, 120, 108);
    };

    stereoLabel.setBounds (560, 12, 60, 22);
    stereoBox.setBounds (620, 10, 120, 24);

    place (thresholdSlider, thresholdLabel, 150, 48);
    place (ratioSlider,     ratioLabel,     280, 48);
    place (attackSlider,    attackLabel,    410, 48);
    place (releaseSlider,   releaseLabel,   540, 48);
    place (kneeSlider,      kneeLabel,      150, 176);
    place (mixSlider,       mixLabel,       280, 176);
    place (outputSlider,    outputLabel,    410, 176);

    gainLabel.setBounds (540, 196, 200, 36);
    meterLabel.setBounds (540, 232, 200, 48);
    noteLabel.setBounds (16, 308, 728, 22);
}

void ChouchouFaderCAudioProcessorEditor::timerCallback()
{
    if (proc.isDual())
        gainLabel.setText ("L " + juce::String (proc.getGainDbL(), 2) + "   R " + juce::String (proc.getGainDbR(), 2),
                           juce::dontSendNotification);
    else
        gainLabel.setText (juce::String (proc.getGainDb(), 2) + " dB", juce::dontSendNotification);

    juce::String gr = proc.isDual()
        ? "GR L " + juce::String (proc.getReductionDbL(), 2) + "  R " + juce::String (proc.getReductionDbR(), 2)
        : "GR " + juce::String (proc.getReductionDb(), 2) + " dB";
    meterLabel.setText ("in " + juce::String (proc.getInputDb(), 1) + " dB\nout "
                            + juce::String (proc.getOutputDb(), 1) + " dB\n" + gr,
                        juce::dontSendNotification);
    repaint();
}
