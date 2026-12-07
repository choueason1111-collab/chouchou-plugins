#pragma once

#include "AnalysisCore.h"

namespace chouan
{
struct ReportOptions
{
    juce::String title = "chouchouAnalyser report";
    juce::String notes;
    bool measures = true, spectrum = true, phase = true, alignment = true, clipping = true, statistics = true;
};

namespace exporter
{
// Frequency, dB A, dB B, Delta dB, phase difference (deg), coherence.
juce::String spectrumCsv (const Snapshot& snap);

// Per-event list (clip / transient / silence) as CSV.
juce::String eventsCsv (const std::vector<Event>& events, double fs);

// Settings, measurements and spectral results as JSON.
juce::String json (const Snapshot& snap, const SegmentStats* seg, const juce::ValueTree& settings, const juce::String& title);

// Human readable report with selectable sections.
juce::String report (const ReportOptions& opt, const Snapshot& snap, const SegmentStats* seg);

bool writeDeltaWav (const juce::File& file, AnalysisCore& core, int64_t t0, int64_t t1, bool aligned);

bool writePng (juce::Component& c, const juce::File& file);
} // namespace exporter

juce::String dbString (float db, int decimals = 1);
juce::String hzString (float hz);
juce::String timeString (double seconds);                     // m:ss.mmm
juce::String timeStringN (double seconds, int decimals);      // m:ss.xxxxxx (ruler: more digits when zoomed in)
} // namespace chouan
