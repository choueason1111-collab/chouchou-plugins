#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"

class ChouchouFaderCAudioProcessorEditor : public juce::AudioProcessorEditor,
                                           private juce::Timer
{
public:
    explicit ChouchouFaderCAudioProcessorEditor (ChouchouFaderCAudioProcessor&);
    ~ChouchouFaderCAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void styleSlider (juce::Slider& s, const juce::String& suffix);

    ChouchouFaderCAudioProcessor& proc;

    juce::Slider thresholdSlider, ratioSlider, attackSlider, releaseSlider;
    juce::Slider kneeSlider, mixSlider, outputSlider;
    juce::Label thresholdLabel, ratioLabel, attackLabel, releaseLabel;
    juce::Label kneeLabel, mixLabel, outputLabel;
    juce::Label gainLabel, meterLabel, noteLabel;
    juce::ComboBox stereoBox;
    juce::Label stereoLabel;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SliderAttachment> thresholdAttachment, ratioAttachment, attackAttachment, releaseAttachment;
    std::unique_ptr<SliderAttachment> kneeAttachment, mixAttachment, outputAttachment;
    std::unique_ptr<ComboAttachment> stereoAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChouchouFaderCAudioProcessorEditor)
};
