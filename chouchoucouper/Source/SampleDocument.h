#pragma once

#include <JuceHeader.h>
#include <functional>
#include <vector>

namespace choucp
{
struct SampleDelta
{
    int channel = 0;
    int index = 0;
    float before = 0.0f;
    float after = 0.0f;
};

struct HistoryEntry
{
    juce::String name;
    std::vector<SampleDelta> deltas;
    juce::AudioBuffer<float> snapshotBefore;
    juce::AudioBuffer<float> snapshotAfter;
    bool lengthChanged = false;
};

class SampleDocument
{
public:
    void clear();
    void load (const juce::AudioBuffer<float>& src, double sampleRate, const juce::String& name);

    bool isLoaded() const { return working.getNumSamples() > 0; }
    int getNumChannels() const { return working.getNumChannels(); }
    int getNumSamples() const { return working.getNumSamples(); }
    double getSampleRate() const { return fs; }
    juce::String getName() const { return title; }

    const juce::AudioBuffer<float>& original() const { return orig; }
    const juce::AudioBuffer<float>& samples() const { return working; }
    juce::AudioBuffer<float>& samples() { return working; }

    float getSample (int ch, int i) const;
    void setSampleNoHistory (int ch, int i, float v);

    void loadZ (const juce::AudioBuffer<float>& src, const juce::String& name);
    bool hasZ() const { return zBuf.getNumSamples() > 0; }
    const juce::AudioBuffer<float>& z() const { return zBuf; }
    juce::String zName() const { return zTitle; }
    float getZ (int ch, int i) const;

    void setPreview (const juce::AudioBuffer<float>& buf);
    void clearPreview();
    bool hasPreview() const { return previewOn; }
    const juce::AudioBuffer<float>& playback() const { return previewOn ? preview : working; }

    void clearSelection();
    void selectPoint (int index, bool add);
    void selectRange (int a, int b, bool add);
    void selectMask (const std::vector<char>& mask, bool add);
    void invertSelection();
    void selectAll();
    void expandSelection (int amount);
    void contractSelection (int amount);
    bool isSelected (int index) const;
    bool hasSelection() const;
    int selectionCount() const;
    int selectionStart() const;
    int selectionEnd() const;
    const std::vector<char>& selectionMask() const { return selected; }
    std::vector<int> selectedIndices() const;
    void pushSelectionHistory();
    bool selectionPrev();
    bool selectionNext();

    void setCursor (int index);
    int getCursor() const { return cursor; }

    void copySelection();
    void pasteAt (int destIndex);
    void duplicateSelection();
    void replaceSelectionFromClipboard();
    bool hasClipboard() const { return clipboard.getNumSamples() > 0; }
    const juce::AudioBuffer<float>& getClipboard() const { return clipboard; }

    void beginEdit (const juce::String& name);
    void recordDelta (int ch, int i, float before, float after);
    void endEdit();
    void captureLengthChange (const juce::String& name, const juce::AudioBuffer<float>& before);
    void replaceWorking (const juce::String& name, const juce::AudioBuffer<float>& next);

    bool canUndo() const { return undoPos > 0; }
    bool canRedo() const { return undoPos < (int) history.size(); }
    void undo();
    void redo();
    const std::vector<HistoryEntry>& getHistory() const { return history; }
    int historyPosition() const { return undoPos; }

    void commit();
    void revert();
    void revertToOriginal();

    bool isDirty() const { return dirty; }
    void setDirty (bool d) { dirty = d; }

    juce::MemoryBlock serialize() const;
    bool deserialize (const juce::MemoryBlock& data);

    juce::ReadWriteLock& getLock() const { return lock; }
    std::function<void()> onChanged;

private:
    void notify();
    void applyDeltas (const std::vector<SampleDelta>& deltas, bool after);
    void rebuildMaskSize();

    juce::AudioBuffer<float> orig, working, committed, clipboard, zBuf, preview;
    juce::String zTitle;
    std::vector<char> selected;
    std::vector<std::vector<char>> selHist;
    int selHistPos = -1;
    std::vector<HistoryEntry> history;
    int undoPos = 0;
    HistoryEntry current;
    bool editing = false;
    bool previewOn = false;
    int cursor = 0;
    double fs = 48000.0;
    juce::String title;
    bool dirty = false;
    mutable juce::ReadWriteLock lock;
};
}
