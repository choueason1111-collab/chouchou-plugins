#include "SampleDocument.h"

namespace choucp
{
void SampleDocument::clear()
{
    const juce::ScopedWriteLock sl (lock);
    orig.setSize (0, 0); working.setSize (0, 0); committed.setSize (0, 0); clipboard.setSize (0, 0);
    zBuf.setSize (0, 0); preview.setSize (0, 0); previewOn = false; zTitle.clear();
    selected.clear(); selHist.clear(); selHistPos = -1; cursor = 0;
    history.clear(); undoPos = 0; editing = false; dirty = false; title.clear();
    notify();
}

void SampleDocument::load (const juce::AudioBuffer<float>& src, double sampleRate, const juce::String& name)
{
    const juce::ScopedWriteLock sl (lock);
    orig.makeCopyOf (src);
    working.makeCopyOf (src);
    committed.makeCopyOf (src);
    clipboard.setSize (0, 0);
    zBuf.setSize (0, 0); zTitle.clear();
    preview.setSize (0, 0); previewOn = false;
    fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    title = name;
    rebuildMaskSize();
    selHist.clear(); selHistPos = -1; cursor = 0;
    history.clear(); undoPos = 0; editing = false; dirty = false;
    notify();
}

float SampleDocument::getSample (int ch, int i) const
{
    const auto& buf = previewOn ? preview : working;
    if (ch < 0 || ch >= buf.getNumChannels() || i < 0 || i >= buf.getNumSamples()) return 0.0f;
    return buf.getSample (ch, i);
}

void SampleDocument::setSampleNoHistory (int ch, int i, float v)
{
    if (ch < 0 || ch >= working.getNumChannels() || i < 0 || i >= working.getNumSamples()) return;
    working.setSample (ch, i, juce::jlimit (-4.0f, 4.0f, v));
}

void SampleDocument::loadZ (const juce::AudioBuffer<float>& src, const juce::String& name)
{
    const juce::ScopedWriteLock sl (lock);
    zBuf.makeCopyOf (src);
    zTitle = name;
    notify();
}

float SampleDocument::getZ (int ch, int i) const
{
    if (! hasZ()) return 0.0f;
    const int c = juce::jlimit (0, zBuf.getNumChannels() - 1, ch);
    const int n = juce::jlimit (0, zBuf.getNumSamples() - 1, i);
    return zBuf.getSample (c, n);
}

void SampleDocument::setPreview (const juce::AudioBuffer<float>& buf)
{
    const juce::ScopedWriteLock sl (lock);
    preview.makeCopyOf (buf);
    previewOn = preview.getNumSamples() > 0;
    notify();
}

void SampleDocument::clearPreview()
{
    const juce::ScopedWriteLock sl (lock);
    previewOn = false;
    preview.setSize (0, 0);
    notify();
}

void SampleDocument::clearSelection()
{
    std::fill (selected.begin(), selected.end(), (char) 0);
    notify();
}

void SampleDocument::selectPoint (int index, bool add)
{
    if (index < 0 || index >= (int) selected.size()) return;
    if (! add) std::fill (selected.begin(), selected.end(), (char) 0);
    selected[(size_t) index] = 1;
    notify();
}

void SampleDocument::selectRange (int a, int b, bool add)
{
    if (selected.empty()) return;
    if (a > b) std::swap (a, b);
    a = juce::jlimit (0, (int) selected.size() - 1, a);
    b = juce::jlimit (0, (int) selected.size() - 1, b);
    if (! add) std::fill (selected.begin(), selected.end(), (char) 0);
    for (int i = a; i <= b; ++i) selected[(size_t) i] = 1;
    notify();
}

void SampleDocument::selectMask (const std::vector<char>& mask, bool add)
{
    if (selected.empty()) return;
    const int n = juce::jmin ((int) selected.size(), (int) mask.size());
    if (! add) std::fill (selected.begin(), selected.end(), (char) 0);
    for (int i = 0; i < n; ++i)
        if (mask[(size_t) i]) selected[(size_t) i] = 1;
    notify();
}

void SampleDocument::invertSelection()
{
    for (auto& s : selected) s = s ? (char) 0 : (char) 1;
    notify();
}

void SampleDocument::selectAll()
{
    std::fill (selected.begin(), selected.end(), (char) 1);
    notify();
}

void SampleDocument::expandSelection (int amount)
{
    if (selected.empty() || amount == 0) return;
    std::vector<char> next = selected;
    const int n = (int) selected.size();
    if (amount > 0)
    {
        for (int i = 0; i < n; ++i)
            if (selected[(size_t) i])
                for (int k = i - amount; k <= i + amount; ++k)
                    if (k >= 0 && k < n) next[(size_t) k] = 1;
    }
    else
    {
        const int r = -amount;
        for (int i = 0; i < n; ++i)
        {
            if (! selected[(size_t) i]) continue;
            bool keep = true;
            for (int k = i - r; k <= i + r && keep; ++k)
                if (k < 0 || k >= n || ! selected[(size_t) k]) keep = false;
            next[(size_t) i] = keep ? (char) 1 : (char) 0;
        }
    }
    selected.swap (next);
    notify();
}

void SampleDocument::contractSelection (int amount) { expandSelection (-std::abs (amount)); }

bool SampleDocument::isSelected (int index) const
{
    return index >= 0 && index < (int) selected.size() && selected[(size_t) index] != 0;
}

bool SampleDocument::hasSelection() const
{
    for (auto s : selected) if (s) return true;
    return false;
}

int SampleDocument::selectionCount() const
{
    int c = 0;
    for (auto s : selected) if (s) ++c;
    return c;
}

int SampleDocument::selectionStart() const
{
    for (int i = 0; i < (int) selected.size(); ++i) if (selected[(size_t) i]) return i;
    return 0;
}

int SampleDocument::selectionEnd() const
{
    for (int i = (int) selected.size() - 1; i >= 0; --i) if (selected[(size_t) i]) return i;
    return juce::jmax (0, (int) selected.size() - 1);
}

std::vector<int> SampleDocument::selectedIndices() const
{
    std::vector<int> out;
    for (int i = 0; i < (int) selected.size(); ++i) if (selected[(size_t) i]) out.push_back (i);
    return out;
}

void SampleDocument::pushSelectionHistory()
{
    if (selHistPos + 1 < (int) selHist.size())
        selHist.resize ((size_t) (selHistPos + 1));
    selHist.push_back (selected);
    selHistPos = (int) selHist.size() - 1;
    if (selHist.size() > 64)
    {
        selHist.erase (selHist.begin());
        --selHistPos;
    }
}

bool SampleDocument::selectionPrev()
{
    if (selHistPos <= 0) return false;
    --selHistPos;
    selected = selHist[(size_t) selHistPos];
    notify();
    return true;
}

bool SampleDocument::selectionNext()
{
    if (selHistPos < 0 || selHistPos + 1 >= (int) selHist.size()) return false;
    ++selHistPos;
    selected = selHist[(size_t) selHistPos];
    notify();
    return true;
}

void SampleDocument::setCursor (int index)
{
    cursor = juce::jlimit (0, juce::jmax (0, working.getNumSamples() - 1), index);
    notify();
}

void SampleDocument::copySelection()
{
    const auto idx = selectedIndices();
    if (idx.empty()) return;
    clipboard.setSize (working.getNumChannels(), (int) idx.size());
    for (int c = 0; c < working.getNumChannels(); ++c)
        for (int i = 0; i < (int) idx.size(); ++i)
            clipboard.setSample (c, i, working.getSample (c, idx[(size_t) i]));
}

void SampleDocument::pasteAt (int destIndex)
{
    if (clipboard.getNumSamples() <= 0) return;
    beginEdit ("Paste");
    for (int i = 0; i < clipboard.getNumSamples(); ++i)
    {
        const int di = destIndex + i;
        if (di < 0 || di >= working.getNumSamples()) continue;
        for (int c = 0; c < working.getNumChannels(); ++c)
        {
            const float before = working.getSample (c, di);
            const int srcC = juce::jmin (c, clipboard.getNumChannels() - 1);
            const float after = clipboard.getSample (srcC, i);
            working.setSample (c, di, after);
            recordDelta (c, di, before, after);
        }
    }
    endEdit();
}

void SampleDocument::duplicateSelection()
{
    copySelection();
    if (! hasClipboard()) return;
    const int dest = hasSelection() ? selectionEnd() + 1 : cursor;
    pasteAt (dest);
}

void SampleDocument::replaceSelectionFromClipboard()
{
    if (! hasClipboard() || ! hasSelection()) return;
    auto idx = selectedIndices();
    beginEdit ("Replace selection");
    for (int k = 0; k < (int) idx.size(); ++k)
    {
        const int di = idx[(size_t) k];
        const int si = juce::jmin (k, clipboard.getNumSamples() - 1);
        for (int c = 0; c < working.getNumChannels(); ++c)
        {
            const float before = working.getSample (c, di);
            const float after = clipboard.getSample (juce::jmin (c, clipboard.getNumChannels() - 1), si);
            working.setSample (c, di, after);
            recordDelta (c, di, before, after);
        }
    }
    endEdit();
}

void SampleDocument::beginEdit (const juce::String& name)
{
    if (editing) endEdit();
    current = {};
    current.name = name;
    editing = true;
}

void SampleDocument::recordDelta (int ch, int i, float before, float after)
{
    if (! editing) return;
    if (before == after) return;
    current.deltas.push_back ({ ch, i, before, after });
}

void SampleDocument::endEdit()
{
    if (! editing) return;
    editing = false;
    if (current.deltas.empty() && ! current.lengthChanged) { current = {}; return; }
    if (undoPos < (int) history.size())
        history.resize ((size_t) undoPos);
    history.push_back (std::move (current));
    current = {};
    undoPos = (int) history.size();
    dirty = true;
    notify();
}

void SampleDocument::captureLengthChange (const juce::String& name, const juce::AudioBuffer<float>& before)
{
    if (undoPos < (int) history.size())
        history.resize ((size_t) undoPos);
    HistoryEntry e;
    e.name = name;
    e.lengthChanged = true;
    e.snapshotBefore.makeCopyOf (before);
    e.snapshotAfter.makeCopyOf (working);
    history.push_back (std::move (e));
    undoPos = (int) history.size();
    rebuildMaskSize();
    dirty = true;
    notify();
}

void SampleDocument::replaceWorking (const juce::String& name, const juce::AudioBuffer<float>& next)
{
    juce::AudioBuffer<float> before; before.makeCopyOf (working);
    working.makeCopyOf (next);
    if (working.getNumSamples() != before.getNumSamples() || working.getNumChannels() != before.getNumChannels())
        captureLengthChange (name, before);
    else
    {
        beginEdit (name);
        for (int c = 0; c < working.getNumChannels(); ++c)
            for (int i = 0; i < working.getNumSamples(); ++i)
                recordDelta (c, i, before.getSample (c, i), working.getSample (c, i));
        endEdit();
    }
}

void SampleDocument::applyDeltas (const std::vector<SampleDelta>& deltas, bool after)
{
    for (const auto& d : deltas)
        if (d.channel >= 0 && d.channel < working.getNumChannels()
            && d.index >= 0 && d.index < working.getNumSamples())
            working.setSample (d.channel, d.index, after ? d.after : d.before);
}

void SampleDocument::undo()
{
    if (! canUndo()) return;
    const juce::ScopedWriteLock sl (lock);
    previewOn = false;
    const auto& e = history[(size_t) (undoPos - 1)];
    if (e.lengthChanged)
    {
        working.makeCopyOf (e.snapshotBefore);
        rebuildMaskSize();
    }
    else applyDeltas (e.deltas, false);
    --undoPos;
    dirty = undoPos > 0;
    notify();
}

void SampleDocument::redo()
{
    if (! canRedo()) return;
    const juce::ScopedWriteLock sl (lock);
    previewOn = false;
    const auto& e = history[(size_t) undoPos];
    if (e.lengthChanged)
    {
        working.makeCopyOf (e.snapshotAfter);
        rebuildMaskSize();
    }
    else applyDeltas (e.deltas, true);
    ++undoPos;
    dirty = true;
    notify();
}

void SampleDocument::commit()
{
    const juce::ScopedWriteLock sl (lock);
    committed.makeCopyOf (working);
    dirty = false;
    notify();
}

void SampleDocument::revert()
{
    const juce::ScopedWriteLock sl (lock);
    previewOn = false;
    juce::AudioBuffer<float> before; before.makeCopyOf (working);
    working.makeCopyOf (committed.getNumSamples() > 0 ? committed : orig);
    captureLengthChange ("Revert", before);
}

void SampleDocument::revertToOriginal()
{
    const juce::ScopedWriteLock sl (lock);
    previewOn = false;
    juce::AudioBuffer<float> before; before.makeCopyOf (working);
    working.makeCopyOf (orig);
    committed.makeCopyOf (orig);
    captureLengthChange ("Revert to original", before);
}

juce::MemoryBlock SampleDocument::serialize() const
{
    juce::MemoryOutputStream out;
    out.writeInt (1);
    out.writeDouble (fs);
    out.writeString (title);
    out.writeInt (working.getNumChannels());
    out.writeInt (working.getNumSamples());
    out.writeInt (orig.getNumSamples());
    for (int c = 0; c < working.getNumChannels(); ++c)
        out.write (working.getReadPointer (c), (size_t) working.getNumSamples() * sizeof (float));
    for (int c = 0; c < orig.getNumChannels(); ++c)
        out.write (orig.getReadPointer (c), (size_t) orig.getNumSamples() * sizeof (float));
    return out.getMemoryBlock();
}

bool SampleDocument::deserialize (const juce::MemoryBlock& data)
{
    juce::MemoryInputStream in (data, false);
    if (in.readInt() != 1) return false;
    const double rate = in.readDouble();
    const auto name = in.readString();
    const int ch = in.readInt();
    const int n = in.readInt();
    const int nOrig = in.readInt();
    if (ch <= 0 || ch > 8 || n < 0 || nOrig < 0) return false;
    juce::AudioBuffer<float> w (ch, n), o (ch, nOrig);
    for (int c = 0; c < ch; ++c)
        if (in.read (w.getWritePointer (c), n * (int) sizeof (float)) != n * (int) sizeof (float))
            return false;
    for (int c = 0; c < ch; ++c)
        if (nOrig > 0 && in.read (o.getWritePointer (c), nOrig * (int) sizeof (float)) != nOrig * (int) sizeof (float))
            return false;
    load (o.getNumSamples() > 0 ? o : w, rate, name);
    {
        const juce::ScopedWriteLock sl (lock);
        working.makeCopyOf (w);
        committed.makeCopyOf (w);
        rebuildMaskSize();
        dirty = true;
    }
    notify();
    return true;
}

void SampleDocument::notify()
{
    if (onChanged) onChanged();
}

void SampleDocument::rebuildMaskSize()
{
    const int n = juce::jmax (0, working.getNumSamples());
    std::vector<char> next ((size_t) n, 0);
    const int keep = juce::jmin (n, (int) selected.size());
    for (int i = 0; i < keep; ++i) next[(size_t) i] = selected[(size_t) i];
    selected.swap (next);
    cursor = juce::jlimit (0, juce::jmax (0, n - 1), cursor);
}
}
