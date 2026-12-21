#pragma once

#include "PreviewSession.h"
#include <vector>

namespace choucp
{
struct SeqStep
{
    juce::String name;
    OpParams params;
    bool enabled = true;
};

class OperationSequencer
{
public:
    std::vector<SeqStep> steps;
    int previewStep = -1;

    void addStep (const SeqStep& s) { steps.push_back (s); }
    void removeStep (int i);
    void moveStep (int from, int to);
    void setEnabled (int i, bool on);
    bool previewTo (SampleDocument& doc, PreviewSession& preview, int stepIndex, juce::String& error);
    bool applyAll (SampleDocument& doc, juce::String& error);
    juce::String saveJson() const;
    bool loadJson (const juce::String& json);
};
}
