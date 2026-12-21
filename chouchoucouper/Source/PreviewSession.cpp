#include "PreviewSession.h"

namespace choucp
{
bool PreviewSession::previewOp (SampleDocument& doc, const OpParams& p, juce::String& err)
{
    error.clear();
    previewBuf.makeCopyOf (doc.samples());
    if (p.op.startsWith ("sel_"))
    {
        // Selection preview: run on a temp document copy of selection only.
        SampleDocument tmp;
        tmp.load (doc.samples(), doc.getSampleRate(), "preview");
        tmp.selectMask (doc.selectionMask(), false);
        if (doc.hasZ()) tmp.loadZ (doc.z(), doc.zName());
        if (! applyNamedOp (tmp, p, err)) { error = err; return false; }
        doc.selectMask (tmp.selectionMask(), false);
        active = false;
        return true;
    }
    if (! applyNamedOp (doc, p, err, &previewBuf)) { error = err; return false; }
    doc.setPreview (previewBuf);
    lastName = p.op;
    active = true;
    return true;
}

bool PreviewSession::previewDelete (SampleDocument& doc, DeleteMode mode, juce::String& err)
{
    if (mode == DeleteMode::RemoveSamples)
    {
        juce::AudioBuffer<float> out;
        const int keep = doc.getNumSamples() - doc.selectionCount();
        if (keep < 1) { err = "cannot remove all samples"; return false; }
        out.setSize (doc.getNumChannels(), keep);
        int w = 0;
        for (int i = 0; i < doc.getNumSamples(); ++i)
            if (! doc.isSelected (i))
            {
                for (int c = 0; c < doc.getNumChannels(); ++c)
                    out.setSample (c, w, doc.samples().getSample (c, i));
                ++w;
            }
        doc.setPreview (out);
        lastName = "Delete compact";
        active = true;
        return true;
    }
    previewBuf.makeCopyOf (doc.samples());
    if (mode == DeleteMode::SetZero)
    {
        for (int i : doc.selectedIndices())
            for (int c = 0; c < previewBuf.getNumChannels(); ++c)
                previewBuf.setSample (c, i, 0.0f);
    }
    else
    {
        auto idx = doc.selectedIndices();
        if (idx.size() >= 2)
        {
            const int a = idx.front(), b = idx.back();
            for (int c = 0; c < previewBuf.getNumChannels(); ++c)
            {
                const float ya = previewBuf.getSample (c, a), yb = previewBuf.getSample (c, b);
                for (int i = a + 1; i < b; ++i)
                {
                    const float t = (float) (i - a) / (float) juce::jmax (1, b - a);
                    previewBuf.setSample (c, i, ya + (yb - ya) * t);
                }
            }
        }
    }
    doc.setPreview (previewBuf);
    lastName = "Delete preview";
    active = true;
    juce::ignoreUnused (err);
    return true;
}

bool PreviewSession::apply (SampleDocument& doc)
{
    if (! active) return false;
    if (previewBuf.getNumSamples() != doc.getNumSamples() || previewBuf.getNumChannels() != doc.getNumChannels())
        doc.replaceWorking (lastName, previewBuf);
    else
    {
        doc.beginEdit (lastName);
        for (int c = 0; c < doc.getNumChannels(); ++c)
            for (int i = 0; i < doc.getNumSamples(); ++i)
            {
                const float before = doc.samples().getSample (c, i);
                const float after = previewBuf.getSample (c, i);
                doc.setSampleNoHistory (c, i, after);
                doc.recordDelta (c, i, before, after);
            }
        doc.endEdit();
    }
    doc.clearPreview();
    active = false;
    return true;
}

void PreviewSession::cancel (SampleDocument& doc)
{
    doc.clearPreview();
    active = false;
}
}
