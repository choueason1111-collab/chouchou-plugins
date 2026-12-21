#include "EditingEngine.h"
#include "Expression.h"
#include <cmath>

namespace choucp
{
void EditingEngine::forEachSelected (const std::function<float (int, int, float)>& fn, const juce::String& name)
{
    if (! doc.hasSelection()) return;
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit (name);
    for (int i : doc.selectedIndices())
        for (int c = 0; c < doc.getNumChannels(); ++c)
        {
            const float before = doc.getSample (c, i);
            const float after = juce::jlimit (-4.0f, 4.0f, fn (c, i, before));
            doc.setSampleNoHistory (c, i, after);
            doc.recordDelta (c, i, before, after);
        }
    doc.endEdit();
}

void EditingEngine::setSample (int ch, int index, float value)
{
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit ("Set sample");
    const float before = doc.getSample (ch, index);
    doc.setSampleNoHistory (ch, index, value);
    doc.recordDelta (ch, index, before, doc.getSample (ch, index));
    doc.endEdit();
}

void EditingEngine::dragSample (int index, float value, int channel)
{
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit ("Drag sample");
    const int c0 = channel < 0 ? 0 : channel;
    const int c1 = channel < 0 ? doc.getNumChannels() : channel + 1;
    for (int c = c0; c < c1; ++c)
    {
        const float before = doc.getSample (c, index);
        doc.setSampleNoHistory (c, index, value);
        doc.recordDelta (c, index, before, doc.getSample (c, index));
    }
    doc.endEdit();
}

void EditingEngine::drawFreehand (int i0, float v0, int i1, float v1, int channel)
{
    if (i0 == i1) { dragSample (i0, v1, channel); return; }
    if (i0 > i1) { std::swap (i0, i1); std::swap (v0, v1); }
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit ("Freehand");
    const int c0 = channel < 0 ? 0 : channel;
    const int c1 = channel < 0 ? doc.getNumChannels() : channel + 1;
    for (int i = i0; i <= i1; ++i)
    {
        const float t = (float) (i - i0) / (float) juce::jmax (1, i1 - i0);
        const float v = v0 + (v1 - v0) * t;
        for (int c = c0; c < c1; ++c)
        {
            const float before = doc.getSample (c, i);
            doc.setSampleNoHistory (c, i, v);
            doc.recordDelta (c, i, before, doc.getSample (c, i));
        }
    }
    doc.endEdit();
}

void EditingEngine::deleteSelection() { forEachSelected ([] (int, int, float) { return 0.0f; }, "Delete"); }
void EditingEngine::scaleSelection (float gain) { forEachSelected ([gain] (int, int, float x) { return x * gain; }, "Scale"); }
void EditingEngine::flipSelection() { forEachSelected ([] (int, int, float x) { return -x; }, "Flip"); }
void EditingEngine::multiply (float a) { forEachSelected ([a] (int, int, float x) { return x * a; }, "Multiply"); }
void EditingEngine::add (float a) { forEachSelected ([a] (int, int, float x) { return x + a; }, "Add"); }
void EditingEngine::power (float a) { forEachSelected ([a] (int, int, float x) { return (float) std::pow ((double) x, (double) a); }, "Power"); }
void EditingEngine::absolute() { forEachSelected ([] (int, int, float x) { return std::abs (x); }, "Absolute"); }
void EditingEngine::invertPolarity() { flipSelection(); }

void EditingEngine::reverseSelection()
{
    auto idx = doc.selectedIndices();
    if (idx.size() < 2) return;
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit ("Reverse");
    for (int c = 0; c < doc.getNumChannels(); ++c)
    {
        std::vector<float> tmp (idx.size());
        for (size_t k = 0; k < idx.size(); ++k) tmp[k] = doc.getSample (c, idx[k]);
        std::reverse (tmp.begin(), tmp.end());
        for (size_t k = 0; k < idx.size(); ++k)
        {
            const int i = idx[k];
            const float before = doc.getSample (c, i);
            doc.setSampleNoHistory (c, i, tmp[k]);
            doc.recordDelta (c, i, before, tmp[k]);
        }
    }
    doc.endEdit();
}

void EditingEngine::normalizeSelection()
{
    auto idx = doc.selectedIndices();
    if (idx.empty()) return;
    float peak = 0.0f;
    for (int i : idx)
        for (int c = 0; c < doc.getNumChannels(); ++c)
            peak = juce::jmax (peak, std::abs (doc.getSample (c, i)));
    if (peak < 1.0e-9f) return;
    scaleSelection (1.0f / peak);
}

bool EditingEngine::applyFormula (const juce::String& expr, float a, juce::String& error)
{
    double probe = 0;
    if (! evalFormula (expr, 0.0, 0.0, a, 0.0, probe, error)) return false;
    forEachSelected ([&] (int c, int i, float x)
    {
        double y = 0; juce::String err;
        if (! evalFormula (expr, x, (double) i, a, (double) c, y, err)) return x;
        return (float) y;
    }, "Formula");
    return true;
}

static float lerp (float a, float b, float t) { return a + (b - a) * t; }

static float cubic (float y0, float y1, float y2, float y3, float t)
{
    const float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
    const float b = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c = -0.5f * y0 + 0.5f * y2;
    return ((a * t + b) * t + c) * t + y1;
}

void EditingEngine::resampleSelection (int newLength)
{
    auto idx = doc.selectedIndices();
    if (idx.size() < 2 || newLength < 1) return;
    const int start = idx.front();
    const int end = idx.back();
    if (end - start + 1 != (int) idx.size()) return; // range only

    juce::AudioBuffer<float> before; before.makeCopyOf (doc.samples());
    const juce::ScopedWriteLock sl (doc.getLock());

    const int oldLen = doc.getNumSamples();
    const int selLen = end - start + 1;
    const int delta = newLength - selLen;
    const int newTotal = oldLen + delta;
    if (newTotal < 1) return;

    juce::AudioBuffer<float> out (doc.getNumChannels(), newTotal);
    out.clear();
    for (int c = 0; c < doc.getNumChannels(); ++c)
    {
        // copy head
        if (start > 0) out.copyFrom (c, 0, doc.samples(), c, 0, start);
        // resample selection
        for (int i = 0; i < newLength; ++i)
        {
            const float src = (newLength == 1) ? 0.0f : (float) i * (float) (selLen - 1) / (float) (newLength - 1);
            const int s0 = start + (int) std::floor (src);
            const int s1 = juce::jmin (end, s0 + 1);
            const float t = src - std::floor (src);
            out.setSample (c, start + i, lerp (doc.getSample (c, s0), doc.getSample (c, s1), t));
        }
        // copy tail
        const int tailSrc = end + 1;
        const int tailDst = start + newLength;
        const int tailN = oldLen - tailSrc;
        if (tailN > 0) out.copyFrom (c, tailDst, doc.samples(), c, tailSrc, tailN);
    }
    doc.samples().makeCopyOf (out);
    doc.captureLengthChange ("Resample", before);
    doc.selectRange (start, start + newLength - 1, false);
}

void EditingEngine::timeStretchSelection (double factor)
{
    auto idx = doc.selectedIndices();
    if (idx.size() < 2 || factor <= 0.0) return;
    resampleSelection (juce::jmax (1, (int) std::lround ((double) idx.size() * factor)));
}

void EditingEngine::timeCompressSelection (double factor)
{
    if (factor <= 0.0) return;
    timeStretchSelection (1.0 / factor);
}

void EditingEngine::interpolateSelection (int mode)
{
    auto idx = doc.selectedIndices();
    if (idx.size() < 3) return;
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit (mode == 0 ? "Interpolate linear" : "Interpolate cubic");
    const int a = idx.front(), b = idx.back();
    for (int c = 0; c < doc.getNumChannels(); ++c)
    {
        const float ya = doc.getSample (c, a);
        const float yb = doc.getSample (c, b);
        for (int i = a + 1; i < b; ++i)
        {
            const float t = (float) (i - a) / (float) (b - a);
            float y = lerp (ya, yb, t);
            if (mode != 0)
            {
                const float y0 = doc.getSample (c, juce::jmax (0, a - 1));
                const float y3 = doc.getSample (c, juce::jmin (doc.getNumSamples() - 1, b + 1));
                y = cubic (y0, ya, yb, y3, t);
            }
            const float before = doc.getSample (c, i);
            doc.setSampleNoHistory (c, i, y);
            doc.recordDelta (c, i, before, y);
        }
    }
    doc.endEdit();
}

void EditingEngine::smoothSelection (int radius)
{
    auto idx = doc.selectedIndices();
    if (idx.empty() || radius < 1) return;
    const juce::ScopedWriteLock sl (doc.getLock());
    doc.beginEdit ("Smooth");
    juce::AudioBuffer<float> copy; copy.makeCopyOf (doc.samples());
    for (int i : idx)
        for (int c = 0; c < doc.getNumChannels(); ++c)
        {
            double sum = 0; int n = 0;
            for (int k = i - radius; k <= i + radius; ++k)
                if (k >= 0 && k < copy.getNumSamples()) { sum += copy.getSample (c, k); ++n; }
            const float after = n > 0 ? (float) (sum / n) : copy.getSample (c, i);
            const float before = doc.getSample (c, i);
            doc.setSampleNoHistory (c, i, after);
            doc.recordDelta (c, i, before, after);
        }
    doc.endEdit();
}
}
