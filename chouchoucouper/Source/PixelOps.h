#pragma once

#include "SampleDocument.h"
#include "FormulaEngine.h"
#include "SelectionEngine.h"
#include <vector>

namespace choucp
{
enum class DeleteMode { SetZero, RemoveSamples, Interpolate };

struct OpParams
{
    juce::String op;
    juce::String formula;
    juce::String formulaL;
    juce::String formulaR;
    juce::String script;
    double a = 1.0;
    double b = 0.0;
    int window = 512;
    int radius = 2;
    int seed = 1;
    int offset = 1;
    int region = 256;
    int channel = -1;          // -1 = all
    bool stereoLink = true;
    bool crossfade = false;
    int crossfadeLen = 32;
    bool zeroCross = false;
    BoundaryMode boundary = BoundaryMode::Clamp;
    NumericRep rep = NumericRep::Pcm16;
    DeleteMode deleteMode = DeleteMode::SetZero;
    int reconMode = 0;         // 0 lin 1 poly 2 spline 3 fourier 4 custom
    int pointDensity = 1;
    bool bypass = false;
};

struct OpInfo
{
    const char* id;
    const char* category;
    const char* name;
    const char* defaultFormula;
};

const std::vector<OpInfo>& opCatalog();
bool applyNamedOp (SampleDocument& doc, const OpParams& p, juce::String& error, juce::AudioBuffer<float>* dest = nullptr);
bool applyFormulaScript (SampleDocument& doc, const juce::String& script, const OpParams& p, juce::String& error,
                         juce::AudioBuffer<float>* dest = nullptr, juce::AudioBuffer<float>* intermediateA = nullptr,
                         juce::AudioBuffer<float>* intermediateB = nullptr);
bool applyDelete (SampleDocument& doc, DeleteMode mode, int interpMode, juce::String& error);
int nearestZeroCrossing (const SampleDocument& doc, int index, int channel = 0);
void applyCrossfade (juce::AudioBuffer<float>& buf, int start, int end, int fade);
juce::String inspectBits (float sample, NumericRep rep);
}
