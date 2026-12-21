#pragma once

#include "SampleDocument.h"
#include "FormulaEngine.h"
#include "FeatureAnalysis.h"
#include <vector>

namespace choucp
{
enum class CmpOp { Gt, Lt, Eq, Ge, Le, Between, NotBetween };
enum class LogicOp { Replace, And, Or, Not };
enum class FeatureId
{
    Amplitude, AbsAmplitude, Variation, Peak, Silence,
    Rms, Crest, Attack, Decay, Transient, DynRange,
    Zcr, Slope, FreqContent, Centroid, Flux, Periodicity, Correlation, Entropy
};

struct SelectionRule
{
    juce::String name;
    FeatureId feature = FeatureId::Amplitude;
    CmpOp cmp = CmpOp::Gt;
    LogicOp logic = LogicOp::Replace;
    float threshold = 0.5f;
    float threshold2 = 1.0f;
    int window = 512;
    int channel = 0;
    juce::String formula; // if set, used instead of feature
};

void applySelectionRule (SampleDocument& doc, const SelectionRule& rule);
void selectByFormula (SampleDocument& doc, const juce::String& formula, LogicOp logic, const FormulaEnv& envBase);
void selectByIndex (SampleDocument& doc, int index, bool add);
void selectByTime (SampleDocument& doc, double t0, double t1, bool add);
void selectByAmplitude (SampleDocument& doc, float lo, float hi, bool add);
juce::String serializeRules (const std::vector<SelectionRule>& rules);
bool deserializeRules (const juce::String& json, std::vector<SelectionRule>& rules);
}
