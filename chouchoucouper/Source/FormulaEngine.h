#pragma once

#include <JuceHeader.h>
#include <map>
#include <vector>

namespace choucp
{
enum class BoundaryMode { Clamp, Wrap, Zero };
enum class NumericRep { Float32, Float64, Pcm16, Pcm24, Pcm32 };

struct FormulaEnv
{
    const juce::AudioBuffer<float>* x = nullptr;
    const juce::AudioBuffer<float>* yBuf = nullptr;
    const juce::AudioBuffer<float>* z = nullptr;
    int n = 0;
    int N = 1;
    int channel = 0;
    double sr = 48000.0;
    double a = 1.0;
    double b = 0.0;
    double prev = 0.0;
    int seed = 1;
    BoundaryMode boundary = BoundaryMode::Clamp;
    NumericRep rep = NumericRep::Float32;
    std::map<juce::String, std::vector<float>> series; // intermediate a[n], b[n]...
    std::vector<std::pair<double, double>> points;     // interpolate knots
};

bool evalFormula (const juce::String& expr, double x, double n, double a, double i, double& out, juce::String& error);
bool evalExpr (const juce::String& expr, FormulaEnv& env, double& out, juce::String& error);
bool validateExpr (const juce::String& expr, juce::String& error);

int64_t sampleToBits (float v, NumericRep rep);
float bitsToSample (int64_t bits, NumericRep rep);
}
