#include "PluginProcessor.h"
#include "PluginEditor.h"

ChouchouCouperAudioProcessor::ChouchouCouperAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void ChouchouCouperAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSr = sampleRate;
    prepareToPlayForARA (sampleRate, samplesPerBlock, getMainBusNumOutputChannels(), getProcessingPrecision());
}

void ChouchouCouperAudioProcessor::releaseResources()
{
    releaseResourcesForARA();
}

bool ChouchouCouperAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    if (in != out) return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ChouchouCouperAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused (midi);
    juce::ScopedNoDenormals noDenormals;

    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            playing.store (pos->getIsPlaying());
            playhead.store (pos->getTimeInSamples().orFallback (0));
        }

    if (! processBlockForARA (buffer, isRealtime(), getPlayHead()))
    {
        // Non-ARA host: preview the edited document if loaded, otherwise passthrough.
        auto& doc = document();
        if (! doc.isLoaded())
            return;

        const juce::ScopedReadLock sl (doc.getLock());
        const int n = buffer.getNumSamples();
        const juce::int64 pos = playhead.load();
        buffer.clear();
        const auto& play = doc.playback();
        const int chs = juce::jmin (buffer.getNumChannels(), play.getNumChannels());
        for (int i = 0; i < n; ++i)
        {
            const juce::int64 src = pos + i;
            if (src < 0 || src >= play.getNumSamples()) continue;
            for (int c = 0; c < chs; ++c)
                buffer.setSample (c, i, play.getSample (c, (int) src));
        }
    }
}

double ChouchouCouperAudioProcessor::getTailLengthSeconds() const
{
    double tail = 0.0;
    if (getTailLengthSecondsForARA (tail)) return tail;
    return 0.0;
}

choucp::CouperDocumentController* ChouchouCouperAudioProcessor::araController()
{
    if (auto* dc = getDocumentController())
        return juce::ARADocumentControllerSpecialisation::getSpecialisedDocumentController<choucp::CouperDocumentController> (dc);
    return nullptr;
}

choucp::SampleDocument& ChouchouCouperAudioProcessor::document()
{
    if (auto* c = araController())
        if (auto* mod = c->getActiveModification())
            return mod->document;
    return localDoc;
}

choucp::EditingEngine& ChouchouCouperAudioProcessor::engine()
{
    if (auto* c = araController())
        if (auto* mod = c->getActiveModification())
            return mod->engine;
    return localEngine;
}

bool ChouchouCouperAudioProcessor::loadAudioFile (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return false;
    juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, true);
    document().load (buf, reader->sampleRate, file.getFileName());
    notifyEdited();
    return true;
}

bool ChouchouCouperAudioProcessor::loadZFile (const juce::File& file)
{
    juce::AudioFormatManager fm; fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr) return false;
    juce::AudioBuffer<float> buf ((int) reader->numChannels, (int) reader->lengthInSamples);
    reader->read (&buf, 0, (int) reader->lengthInSamples, 0, true, true);
    document().loadZ (buf, file.getFileName());
    return true;
}

bool ChouchouCouperAudioProcessor::exportAudioFile (const juce::File& file)
{
    auto& doc = document();
    if (! doc.isLoaded()) return false;
    juce::WavAudioFormat wav;
    file.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());
    if (stream == nullptr) return false;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), doc.getSampleRate(),
                                                                         (unsigned int) doc.getNumChannels(), 24, {}, 0));
    if (writer == nullptr) return false;
    stream.release();
    const juce::ScopedReadLock sl (doc.getLock());
    writer->writeFromAudioSampleBuffer (doc.samples(), 0, doc.getNumSamples());
    return true;
}

void ChouchouCouperAudioProcessor::notifyEdited()
{
    if (auto* c = araController())
        if (auto* mod = c->getActiveModification())
            c->notifyModificationEdited (mod);
}

void ChouchouCouperAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    destData = document().serialize();
}

void ChouchouCouperAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    juce::MemoryBlock mb (data, (size_t) sizeInBytes);
    document().deserialize (mb);
}

juce::AudioProcessorEditor* ChouchouCouperAudioProcessor::createEditor()
{
    return new ChouchouCouperEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ChouchouCouperAudioProcessor(); }
