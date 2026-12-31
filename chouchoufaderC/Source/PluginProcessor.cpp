#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

namespace
{
    juce::AudioParameterFloatAttributes dbAttr()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("dB");
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout ChouchouFaderCAudioProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kThreshold, 1 }, "Threshold",
               juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -18.0f,
               juce::AudioParameterFloatAttributes().withLabel ("dBFS")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kRatio, 1 }, "Ratio",
               juce::NormalisableRange<float> (1.0f, 20.0f, 0.01f, 0.4f), 4.0f,
               juce::AudioParameterFloatAttributes()
                   .withStringFromValueFunction ([] (float v, int) { return juce::String (v, 2) + " : 1"; })
                   .withValueFromStringFunction ([] (const juce::String& t) { return t.getFloatValue(); })));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kAttack, 1 }, "Attack",
               juce::NormalisableRange<float> (1.0f, 500.0f, 0.1f, 0.35f), 30.0f,
               juce::AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kRelease, 1 }, "Release",
               juce::NormalisableRange<float> (10.0f, 2000.0f, 0.1f, 0.3f), 200.0f,
               juce::AudioParameterFloatAttributes().withLabel ("ms")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kKnee, 1 }, "Knee",
               juce::NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f, dbAttr()));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kMix, 1 }, "Mix",
               juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
               juce::AudioParameterFloatAttributes().withLabel ("%")));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { kOutput, 1 }, "Output",
               juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr()));
    layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { kStereo, 1 }, "Stereo",
               juce::StringArray { "Link", "Dual" }, 0));
    return layout;
}

ChouchouFaderCAudioProcessor::ChouchouFaderCAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "chouchoufaderC", createLayout())
{
}

void ChouchouFaderCAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engineL.prepare (sampleRate);
    engineR.prepare (sampleRate);
    lastDual = false;
    setLatencySamples (0);
}

void ChouchouFaderCAudioProcessor::releaseResources() {}

bool ChouchouFaderCAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out)
        return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

chouchou_fader::Settings ChouchouFaderCAudioProcessor::readSettings() const noexcept
{
    chouchou_fader::Settings s;
    s.thresholdDb = apvts.getRawParameterValue (kThreshold)->load();
    s.ratio       = apvts.getRawParameterValue (kRatio)->load();
    s.attackMs    = apvts.getRawParameterValue (kAttack)->load();
    s.releaseMs   = apvts.getRawParameterValue (kRelease)->load();
    s.kneeDb      = apvts.getRawParameterValue (kKnee)->load();
    s.mix         = apvts.getRawParameterValue (kMix)->load() * 0.01;
    s.outputDb    = apvts.getRawParameterValue (kOutput)->load();
    return s;
}

void ChouchouFaderCAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = juce::jmin (buffer.getNumChannels(), getTotalNumOutputChannels());
    if (numSamples <= 0 || numChannels <= 0)
        return;

    const auto settings = readSettings();
    const bool wantDual = numChannels >= 2
                       && apvts.getRawParameterValue (kStereo)->load() >= 0.5f;
    if (wantDual != lastDual)
    {
        engineL.reset();
        engineR.reset();
        lastDual = wantDual;
    }
    dual.store (wantDual);

    double inSq = 0.0;
    double outSq = 0.0;

    auto apply = [&] (int ch, int i, double gain, double& acc)
    {
        const double x = (double) buffer.getSample (ch, i);
        if (gain == 1.0)
        {
            acc += x * x;
            return;
        }
        const double y = x * gain;
        buffer.setSample (ch, i, (float) y);
        acc += y * y;
    };

    for (int i = 0; i < numSamples; ++i)
    {
        if (wantDual)
        {
            const double l = (double) buffer.getSample (0, i);
            const double r = (double) buffer.getSample (1, i);
            inSq += 0.5 * (l * l + r * r);
            apply (0, i, engineL.tick (l * l, settings), outSq);
            apply (1, i, engineR.tick (r * r, settings), outSq);
        }
        else
        {
            double meanSq = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const double x = (double) buffer.getSample (ch, i);
                meanSq += x * x;
            }
            meanSq /= (double) numChannels;
            inSq += meanSq;

            const double gain = engineL.tick (meanSq, settings);
            for (int ch = 0; ch < numChannels; ++ch)
                apply (ch, i, gain, outSq);
        }
    }

    const double n = (double) numSamples * (double) numChannels;
    gainDbL.store ((float) engineL.gainDb());
    gainDbR.store ((float) (wantDual ? engineR.gainDb() : engineL.gainDb()));
    reductionDbL.store ((float) engineL.reductionDb());
    reductionDbR.store ((float) (wantDual ? engineR.reductionDb() : engineL.reductionDb()));
    gainDb.store (wantDual ? 0.5f * (gainDbL.load() + gainDbR.load()) : gainDbL.load());
    reductionDb.store (wantDual ? 0.5f * (reductionDbL.load() + reductionDbR.load()) : reductionDbL.load());
    inputDb.store ((float) chouchou_fader::Engine::gainToDb (std::sqrt (inSq / (double) numSamples)));
    outputDb.store ((float) chouchou_fader::Engine::gainToDb (std::sqrt (outSq / n)));
}

void ChouchouFaderCAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ChouchouFaderCAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ChouchouFaderCAudioProcessor::createEditor()
{
    return new ChouchouFaderCAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChouchouFaderCAudioProcessor();
}
