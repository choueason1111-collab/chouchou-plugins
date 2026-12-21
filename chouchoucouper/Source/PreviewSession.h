#pragma once

#include "PixelOps.h"

namespace choucp
{
class PreviewSession
{
public:
    bool previewOp (SampleDocument& doc, const OpParams& p, juce::String& error);
    bool previewDelete (SampleDocument& doc, DeleteMode mode, juce::String& error);
    bool apply (SampleDocument& doc);
    void cancel (SampleDocument& doc);
    bool isActive() const { return active; }
    const juce::String& lastError() const { return error; }

private:
    bool active = false;
    juce::String error;
    juce::AudioBuffer<float> previewBuf;
    juce::String lastName;
};
}
