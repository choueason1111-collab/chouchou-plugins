#include "OperationSequencer.h"

namespace choucp
{
void OperationSequencer::removeStep (int i)
{
    if (i >= 0 && i < (int) steps.size()) steps.erase (steps.begin() + i);
}

void OperationSequencer::moveStep (int from, int to)
{
    if (from < 0 || to < 0 || from >= (int) steps.size() || to >= (int) steps.size()) return;
    auto s = steps[(size_t) from];
    steps.erase (steps.begin() + from);
    steps.insert (steps.begin() + to, s);
}

void OperationSequencer::setEnabled (int i, bool on)
{
    if (i >= 0 && i < (int) steps.size()) steps[(size_t) i].enabled = on;
}

bool OperationSequencer::previewTo (SampleDocument& doc, PreviewSession& preview, int stepIndex, juce::String& error)
{
    preview.cancel (doc);
    juce::AudioBuffer<float> chain; chain.makeCopyOf (doc.samples());
    const int last = stepIndex < 0 ? (int) steps.size() - 1 : stepIndex;
    for (int i = 0; i <= last && i < (int) steps.size(); ++i)
    {
        if (! steps[(size_t) i].enabled) continue;
        auto p = steps[(size_t) i].params;
        p.bypass = false;
        if (p.op.startsWith ("sel_"))
        {
            if (! applyNamedOp (doc, p, error)) return false;
            continue;
        }
        if (! applyNamedOp (doc, p, error, &chain)) return false;
        if (chain.getNumSamples() != doc.getNumSamples())
        {
            // length-changing step: keep chained buffer
        }
    }
    doc.setPreview (chain);
    previewStep = last;
    return true;
}

bool OperationSequencer::applyAll (SampleDocument& doc, juce::String& error)
{
    for (auto& s : steps)
    {
        if (! s.enabled) continue;
        if (! applyNamedOp (doc, s.params, error)) return false;
    }
    doc.clearPreview();
    return true;
}

juce::String OperationSequencer::saveJson() const
{
    juce::Array<juce::var> arr;
    for (const auto& s : steps)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", s.name);
        o->setProperty ("enabled", s.enabled);
        o->setProperty ("op", s.params.op);
        o->setProperty ("formula", s.params.formula);
        o->setProperty ("script", s.params.script);
        o->setProperty ("a", s.params.a);
        o->setProperty ("b", s.params.b);
        o->setProperty ("window", s.params.window);
        o->setProperty ("radius", s.params.radius);
        o->setProperty ("seed", s.params.seed);
        o->setProperty ("rep", (int) s.params.rep);
        arr.add (juce::var (o));
    }
    return juce::JSON::toString (juce::var (arr), true);
}

bool OperationSequencer::loadJson (const juce::String& json)
{
    auto parsed = juce::JSON::parse (json);
    if (! parsed.isArray()) return false;
    steps.clear();
    for (const auto& v : *parsed.getArray())
    {
        SeqStep s;
        s.name = v.getProperty ("name", {}).toString();
        s.enabled = (bool) v.getProperty ("enabled", true);
        s.params.op = v.getProperty ("op", {}).toString();
        s.params.formula = v.getProperty ("formula", {}).toString();
        s.params.script = v.getProperty ("script", {}).toString();
        s.params.a = (double) v.getProperty ("a", 1.0);
        s.params.b = (double) v.getProperty ("b", 0.0);
        s.params.window = (int) v.getProperty ("window", 512);
        s.params.radius = (int) v.getProperty ("radius", 2);
        s.params.seed = (int) v.getProperty ("seed", 1);
        s.params.rep = (NumericRep) (int) v.getProperty ("rep", 2);
        steps.push_back (s);
    }
    return true;
}
}
