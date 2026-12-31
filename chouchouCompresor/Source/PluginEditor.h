/*
  ==============================================================================

    ChouChou Compressor — editor
    (ASCII-only UI strings)

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <cstdint>
#include "PluginProcessor.h"

//==============================================================================
class MeterBar  : public juce::Component
{
public:
    void setValueDb (float db, float maxDb)
    {
        const float span = juce::jmax (1.0f, maxDb);
        // Positive = gain-reduction / boost amount; negative = input peak (dBFS).
        if (db < 0.0f)
            level = juce::jlimit (0.0f, 1.0f, (db + span) / span);
        else
            level = juce::jlimit (0.0f, 1.0f, db / span);
        readout = db;
        repaint();
    }

    void setColours (juce::Colour fillIn, juce::Colour trackIn)
    {
        fill = fillIn;
        track = trackIn;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (track);
        g.fillRoundedRectangle (r, 4.0f);

        auto filled = r.withWidth (juce::jmax (0.0f, r.getWidth() * level));
        g.setColour (fill);
        g.fillRoundedRectangle (filled, 4.0f);

        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.setFont (juce::FontOptions (13.0f).withStyle ("Bold"));
        g.drawText (juce::String (readout, 1) + " dB", r, juce::Justification::centred);
    }

private:
    float level = 0.0f;
    float readout = 0.0f;
    juce::Colour fill { 0xff7ec8a3 };
    juce::Colour track { 0xff3a3e44 };
};

//==============================================================================
class NewProjectAudioProcessorEditor  : public juce::AudioProcessorEditor,
                                        private juce::Timer
{
public:
    explicit NewProjectAudioProcessorEditor (NewProjectAudioProcessor&);
    ~NewProjectAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    enum class ViewMode { spectrum, wave, both };

    void timerCallback() override;
    void updateInfoLabel();
    void updateLatencyLabels();
    void updateMeters();
    void updateFftButtons();
    void setFftChoice (int index);
    void cycleViewMode();
    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& text, juce::Colour fill);
    void paintWaveform (juce::Graphics& g, juce::Rectangle<int> area);
    void paintSpectrum (juce::Graphics& g, juce::Rectangle<int> area);
    juce::String compressedSummary() const;
    float spectrumMinHz() const noexcept;
    float spectrumMaxHz() const noexcept;

    NewProjectAudioProcessor& audioProcessor;

    juce::Slider lowSlider, highSlider, upSlider, downSlider;
    juce::Slider boostAtkSlider, boostRelSlider, boostSpeedSlider;
    juce::Slider grAtkSlider, grRelSlider, compSpeedSlider;
    juce::Slider mixSlider, makeupSlider;
    juce::Slider expKneeSlider, compKneeSlider;

    juce::Label lowLabel, highLabel, upLabel, downLabel;
    juce::Label boostAtkLabel, boostRelLabel, boostSpeedLabel, expKneeLabel;
    juce::Label grAtkLabel, grRelLabel, compSpeedLabel, compKneeLabel;
    juce::Label mixLabel, makeupLabel;
    juce::Label titleLabel, subtitleLabel, infoLabel, fftLabel;
    juce::Label boostTitle, grTitle, inTitle, rowBoostLabel, rowGrLabel, rowMixLabel;
    juce::Label tessExpLabel, tessCompLabel;

    juce::Label latencySectionLabel;
    juce::Label latencyValueLabel;
    juce::Label latencyFormulaLabel;
    juce::Label pdcValueLabel;
    juce::Label dryAlignLabel;

    juce::TextButton fft512 { "512" }, fft1024 { "1024" }, fft2048 { "2048" }, fft4096 { "4096" };

    juce::ToggleButton boostScButton { "Sidechain" }, compScButton { "Sidechain" };
    juce::ToggleButton autoGainButton { "Auto Gain" };
    juce::ToggleButton bandsButton { "Auditory bands" };
    juce::Label scTitle;

    MeterBar boostMeter, grMeter, inMeter, scMeter;
    float smoothBoost = 0.0f, smoothGr = 0.0f, smoothIn = -120.0f, smoothSc = -120.0f;
    uint32_t lastProcessCounter = 0;
    int stalledTicks = 0;

    std::unique_ptr<SliderAttachment> lowAttachment, highAttachment,
                                      upAttachment, downAttachment,
                                      boostAtkAttachment, boostRelAttachment, boostSpeedAttachment,
                                      grAtkAttachment, grRelAttachment, compSpeedAttachment,
                                      mixAttachment, makeupAttachment,
                                      expKneeAttachment, compKneeAttachment;

    std::unique_ptr<ButtonAttachment> boostScAttachment, compScAttachment, autoGainAttachment, bandsAttachment;
    std::array<juce::TextButton, NewProjectAudioProcessor::kTessituras> tessExpButtons;
    std::array<juce::TextButton, NewProjectAudioProcessor::kTessituras> tessCompButtons;
    std::array<std::unique_ptr<ButtonAttachment>, NewProjectAudioProcessor::kTessituras> tessExpAttachments;
    std::array<std::unique_ptr<ButtonAttachment>, NewProjectAudioProcessor::kTessituras> tessCompAttachments;

    std::vector<float> waveIn, waveOut, waveGr, specMag, specGr, specBoost;
    double specSr = 48000.0;
    int specFft = 2048;
    juce::TextButton viewButton { "Wave" };
    ViewMode viewMode = ViewMode::spectrum;
    bool cursorOn = false;
    juce::Point<float> cursorPos;
    juce::Rectangle<int> waveBounds;
    juce::Rectangle<int> spectrumBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NewProjectAudioProcessorEditor)
};
