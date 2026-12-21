#pragma once

#include "SampleDocument.h"

namespace choucp
{
class EditingEngine
{
public:
    explicit EditingEngine (SampleDocument& d) : doc (d) {}

    void setSample (int ch, int index, float value);
    void dragSample (int index, float value, int channel = -1); // -1 = all channels
    void drawFreehand (int i0, float v0, int i1, float v1, int channel = -1);

    void deleteSelection();
    void scaleSelection (float gain);
    void reverseSelection();
    void normalizeSelection();
    void flipSelection();

    void multiply (float a);
    void add (float a);
    void power (float a);
    void absolute();
    void invertPolarity();
    bool applyFormula (const juce::String& expr, float a, juce::String& error);

    void timeStretchSelection (double factor);     // factor > 1 stretches duration
    void timeCompressSelection (double factor);    // factor > 1 compresses duration
    void interpolateSelection (int mode);          // 0 linear, 1 cubic
    void resampleSelection (int newLength);
    void smoothSelection (int radius);

private:
    void forEachSelected (const std::function<float (int ch, int i, float x)>& fn, const juce::String& name);
    SampleDocument& doc;
};
}
