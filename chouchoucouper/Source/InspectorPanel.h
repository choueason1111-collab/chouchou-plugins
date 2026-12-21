#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "FeatureAnalysis.h"
#include "FormulaEngine.h"

namespace choucp
{
class InspectorPanel : public juce::Component
{
public:
    explicit InspectorPanel (ChouchouCouperAudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics& g) override;
    void refresh();
    void setRep (NumericRep r) { rep = r; repaint(); }

private:
    ChouchouCouperAudioProcessor& proc;
    NumericRep rep = NumericRep::Pcm16;
    SelectionStats stats;
};
}
