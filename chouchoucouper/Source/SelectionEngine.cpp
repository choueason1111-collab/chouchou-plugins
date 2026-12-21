#include "SelectionEngine.h"
#include <cmath>

namespace choucp
{
static bool compare (float v, CmpOp op, float t, float t2)
{
    switch (op)
    {
        case CmpOp::Gt: return v > t;
        case CmpOp::Lt: return v < t;
        case CmpOp::Eq: return std::abs (v - t) < 1.0e-5f;
        case CmpOp::Ge: return v >= t;
        case CmpOp::Le: return v <= t;
        case CmpOp::Between: return v >= juce::jmin (t, t2) && v <= juce::jmax (t, t2);
        case CmpOp::NotBetween: return ! (v >= juce::jmin (t, t2) && v <= juce::jmax (t, t2));
    }
    return false;
}

static float featureValue (const SampleDocument& doc, const SelectionRule& r, int n)
{
    const int ch = r.channel;
    const int w = juce::jmax (1, r.window);
    switch (r.feature)
    {
        case FeatureId::Amplitude: return doc.getSample (ch, n);
        case FeatureId::AbsAmplitude: return std::abs (doc.getSample (ch, n));
        case FeatureId::Variation: return std::abs (doc.getSample (ch, n) - sampleAt (doc, ch, n - 1, 0));
        case FeatureId::Peak: return featurePeak (doc, ch, n, w);
        case FeatureId::Silence: return featureRms (doc, ch, n, w);
        case FeatureId::Rms: return featureRms (doc, ch, n, w);
        case FeatureId::Crest: return featureCrest (doc, ch, n, w);
        case FeatureId::Attack: return featureAttack (doc, ch, n, w);
        case FeatureId::Decay: return featureDecay (doc, ch, n, w);
        case FeatureId::Transient: return std::abs (featureAttack (doc, ch, n, w));
        case FeatureId::DynRange: return featureDynRange (doc, ch, n, w);
        case FeatureId::Zcr: return featureZcr (doc, ch, n, w);
        case FeatureId::Slope: return featureSlope (doc, ch, n);
        case FeatureId::FreqContent: return featureBandEnergy (doc, ch, n, w, 3000.0, 8000.0);
        case FeatureId::Centroid: return featureCentroid (doc, ch, n, w);
        case FeatureId::Flux: return featureFlux (doc, ch, n, w);
        case FeatureId::Periodicity: return featurePeriodicity (doc, ch, n, w);
        case FeatureId::Correlation: return featureCorrLR (doc, n, w);
        case FeatureId::Entropy: return featureEntropy (doc, ch, n, w);
    }
    return 0.0f;
}

static void mergeMask (SampleDocument& doc, const std::vector<char>& mask, LogicOp logic)
{
    const int n = doc.getNumSamples();
    std::vector<char> next ((size_t) n, 0);
    for (int i = 0; i < n; ++i)
    {
        const bool cur = doc.isSelected (i);
        const bool m = i < (int) mask.size() && mask[(size_t) i];
        bool out = m;
        if (logic == LogicOp::And) out = cur && m;
        else if (logic == LogicOp::Or) out = cur || m;
        else if (logic == LogicOp::Not) out = cur && ! m;
        next[(size_t) i] = out ? (char) 1 : (char) 0;
    }
    doc.selectMask (next, false);
}

void applySelectionRule (SampleDocument& doc, const SelectionRule& rule)
{
    if (! doc.isLoaded()) return;
    if (rule.formula.isNotEmpty())
    {
        FormulaEnv env;
        env.x = &doc.samples();
        env.z = doc.hasZ() ? &doc.z() : nullptr;
        env.N = doc.getNumSamples();
        env.sr = doc.getSampleRate();
        env.a = rule.threshold;
        env.b = rule.threshold2;
        env.channel = rule.channel;
        selectByFormula (doc, rule.formula, rule.logic, env);
        return;
    }
    std::vector<char> mask ((size_t) doc.getNumSamples(), 0);
    CmpOp cmp = rule.cmp;
    float t = rule.threshold;
    if (rule.feature == FeatureId::Silence) { cmp = CmpOp::Lt; }
    for (int i = 0; i < doc.getNumSamples(); ++i)
        mask[(size_t) i] = compare (featureValue (doc, rule, i), cmp, t, rule.threshold2) ? (char) 1 : (char) 0;
    mergeMask (doc, mask, rule.logic);
}

void selectByFormula (SampleDocument& doc, const juce::String& formula, LogicOp logic, const FormulaEnv& envBase)
{
    std::vector<char> mask ((size_t) doc.getNumSamples(), 0);
    FormulaEnv env = envBase;
    env.x = &doc.samples();
    env.z = doc.hasZ() ? &doc.z() : env.z;
    env.N = doc.getNumSamples();
    env.sr = doc.getSampleRate();
    juce::String err;
    for (int i = 0; i < doc.getNumSamples(); ++i)
    {
        env.n = i;
        env.prev = i > 0 ? doc.getSample (env.channel, i - 1) : 0.0f;
        double v = 0;
        if (evalExpr (formula, env, v, err) && v != 0.0) mask[(size_t) i] = 1;
    }
    mergeMask (doc, mask, logic);
}

void selectByIndex (SampleDocument& doc, int index, bool add) { doc.selectPoint (index, add); }

void selectByTime (SampleDocument& doc, double t0, double t1, bool add)
{
    const double sr = juce::jmax (1.0, doc.getSampleRate());
    doc.selectRange ((int) std::lround (t0 * sr), (int) std::lround (t1 * sr), add);
}

void selectByAmplitude (SampleDocument& doc, float lo, float hi, bool add)
{
    std::vector<char> mask ((size_t) doc.getNumSamples(), 0);
    const float a = juce::jmin (lo, hi), b = juce::jmax (lo, hi);
    for (int i = 0; i < doc.getNumSamples(); ++i)
        if (doc.getSample (0, i) >= a && doc.getSample (0, i) <= b) mask[(size_t) i] = 1;
    if (! add) doc.selectMask (mask, false);
    else doc.selectMask (mask, true);
}

juce::String serializeRules (const std::vector<SelectionRule>& rules)
{
    juce::Array<juce::var> arr;
    for (const auto& r : rules)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", r.name);
        o->setProperty ("feature", (int) r.feature);
        o->setProperty ("cmp", (int) r.cmp);
        o->setProperty ("logic", (int) r.logic);
        o->setProperty ("threshold", r.threshold);
        o->setProperty ("threshold2", r.threshold2);
        o->setProperty ("window", r.window);
        o->setProperty ("channel", r.channel);
        o->setProperty ("formula", r.formula);
        arr.add (juce::var (o));
    }
    return juce::JSON::toString (juce::var (arr), true);
}

bool deserializeRules (const juce::String& json, std::vector<SelectionRule>& rules)
{
    auto parsed = juce::JSON::parse (json);
    if (! parsed.isArray()) return false;
    rules.clear();
    for (const auto& v : *parsed.getArray())
    {
        SelectionRule r;
        r.name = v.getProperty ("name", {}).toString();
        r.feature = (FeatureId) (int) v.getProperty ("feature", 0);
        r.cmp = (CmpOp) (int) v.getProperty ("cmp", 0);
        r.logic = (LogicOp) (int) v.getProperty ("logic", 0);
        r.threshold = (float) v.getProperty ("threshold", 0.5);
        r.threshold2 = (float) v.getProperty ("threshold2", 1.0);
        r.window = (int) v.getProperty ("window", 512);
        r.channel = (int) v.getProperty ("channel", 0);
        r.formula = v.getProperty ("formula", {}).toString();
        rules.push_back (r);
    }
    return true;
}
}
