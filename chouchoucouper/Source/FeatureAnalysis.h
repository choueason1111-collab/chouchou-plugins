#pragma once

#include "SampleDocument.h"
#include <vector>

namespace choucp
{
struct FeatureParams
{
    int window = 512;
    float threshold = 0.1f;
    float threshold2 = 0.5f;
    int bandLoHz = 3000;
    int bandHiHz = 8000;
};

float sampleAt (const SampleDocument& doc, int ch, int i, int boundary);
float featureRms (const SampleDocument& doc, int ch, int n, int window);
float featurePeak (const SampleDocument& doc, int ch, int n, int window);
float featureCrest (const SampleDocument& doc, int ch, int n, int window);
float featureZcr (const SampleDocument& doc, int ch, int n, int window);
float featureSlope (const SampleDocument& doc, int ch, int n);
float featureEntropy (const SampleDocument& doc, int ch, int n, int window);
float featureCorrLR (const SampleDocument& doc, int n, int window);
float featureDynRange (const SampleDocument& doc, int ch, int n, int window);
float featureAttack (const SampleDocument& doc, int ch, int n, int window);
float featureDecay (const SampleDocument& doc, int ch, int n, int window);
float featurePeriodicity (const SampleDocument& doc, int ch, int n, int window);
void spectrumAt (const SampleDocument& doc, int ch, int n, int fftSize, std::vector<float>& mag);
float featureCentroid (const SampleDocument& doc, int ch, int n, int window);
float featureFlux (const SampleDocument& doc, int ch, int n, int window);
float featureBandEnergy (const SampleDocument& doc, int ch, int n, int window, double loHz, double hiHz);

struct SelectionStats
{
    int count = 0;
    double duration = 0;
    float minV = 0, maxV = 0, mean = 0, rms = 0, peak = 0, variance = 0, stddev = 0;
    int zeroCross = 0;
    std::vector<int> histogram; // 32 bins over [-1,1]
};

SelectionStats analyseSelection (const SampleDocument& doc, int channel = 0);
}
