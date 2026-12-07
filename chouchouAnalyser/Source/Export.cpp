#include "Export.h"

namespace chouan
{
juce::String dbString (float db, int decimals)
{
    if (db <= -150.0f) return "-inf";
    return juce::String (db, decimals);
}

juce::String hzString (float hz)
{
    if (hz >= 1000.0f) return juce::String (hz / 1000.0f, 2) + " kHz";
    return juce::String (hz, hz < 100.0f ? 1 : 0) + " Hz";
}

// m:ss.mmm -- rounded as a whole, so 59.9996 s reads 1:00.000 (never 0:60.000)
juce::String timeStringN (double s, int decimals)
{
    decimals = juce::jlimit (0, 9, decimals);
    const double scale = std::pow (10.0, decimals);
    const auto units = (juce::int64) std::llround (std::abs (s) * scale);
    const auto perMin = (juce::int64) std::llround (60.0 * scale);
    const juce::int64 m = units / perMin;
    const double sec = (double) (units - m * perMin) / scale;
    const bool neg = s < 0.0 && units != 0;
    return (neg ? "-" : "") + juce::String (m) + ":" + juce::String (sec, decimals).paddedLeft ('0', decimals > 0 ? decimals + 3 : 2);
}

juce::String timeString (double s) { return timeStringN (s, 3); }

namespace exporter
{
juce::String spectrumCsv (const Snapshot& snap)
{
    juce::String out ("frequency_hz,db_A,db_B,delta_db,phase_diff_deg,coherence\n");
    if (snap.spectrum == nullptr || snap.spectrum->nbins == 0) return out;
    const auto& s = *snap.spectrum;
    for (int k = 0; k < s.nbins; ++k)
    {
        const size_t i = (size_t) k;
        out << juce::String (k * s.binHz, 3) << "," << juce::String (s.dbA[i], 3) << "," << juce::String (s.dbB[i], 3) << ","
            << juce::String (s.dbDelta[i], 3) << "," << juce::String (s.tfPhase[i] * 180.0f / juce::MathConstants<float>::pi, 3)
            << "," << juce::String (s.coherence[i], 4) << "\n";
    }
    return out;
}

juce::String eventsCsv (const std::vector<Event>& events, double fs)
{
    juce::String out ("type,stream,start_sample,end_sample,start_s,end_s,level\n");
    static const char* types[] = { "clip", "transient", "silence" };
    for (const auto& e : events)
        out << types[juce::jlimit (0, 2, e.type)] << "," << (e.stream == 0 ? "A" : "B") << "," << e.start << "," << e.end << ","
            << juce::String ((double) e.start / fs, 5) << "," << juce::String ((double) e.end / fs, 5) << "," << juce::String (e.level, 2) << "\n";
    return out;
}

static juce::var streamVar (const StreamMeters& m)
{
    auto* o = new juce::DynamicObject();
    const char* ch[2] = { "L", "R" };
    for (int c = 0; c < 2; ++c)
    {
        auto* co = new juce::DynamicObject();
        co->setProperty ("sample_peak_db", ampToDb (m.samplePeak[c]));
        co->setProperty ("true_peak_dbtp", ampToDb (m.truePeak[c]));
        co->setProperty ("rms_db", ampToDb (m.rmsWin[c]));
        co->setProperty ("dc_offset", m.dc[c]);
        co->setProperty ("crest_db", m.crest[c]);
        o->setProperty (ch[c], juce::var (co));
    }
    o->setProperty ("momentary_lufs", m.loud.momentary);
    o->setProperty ("short_term_lufs", m.loud.shortTerm);
    o->setProperty ("integrated_lufs", m.loud.integrated);
    o->setProperty ("lra_lu", m.loud.lra);
    o->setProperty ("plr_db", m.plr);
    o->setProperty ("psr_db", m.psr);
    return juce::var (o);
}

static juce::var statsVar (const SpecStats& s)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("centroid_hz", s.centroid); o->setProperty ("spread_hz", s.spread);
    o->setProperty ("skewness", s.skew); o->setProperty ("kurtosis", s.kurtosis);
    o->setProperty ("rolloff85_hz", s.rolloff); o->setProperty ("flatness", s.flatness);
    o->setProperty ("slope_db_per_octave", s.slope); o->setProperty ("flux", s.flux);
    return juce::var (o);
}

static juce::var harmVar (const HarmonicInfo& h)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("f0_hz", h.f0);
    o->setProperty ("thd_percent", h.thdPercent);
    o->setProperty ("thd_db", h.thdDb);
    juce::Array<juce::var> lv;
    for (int i = 0; i < h.count; ++i) lv.add (h.levelDb[i]);
    o->setProperty ("levels_db", lv);
    return juce::var (o);
}

juce::String json (const Snapshot& snap, const SegmentStats* seg, const juce::ValueTree& settings, const juce::String& title)
{
    auto* root = new juce::DynamicObject();
    juce::var rootVar (root);
    root->setProperty ("title", title);
    root->setProperty ("sample_rate", snap.fs);
    root->setProperty ("write_position", (juce::int64) snap.writePos);

    auto* set = new juce::DynamicObject();
    for (int i = 0; i < settings.getNumProperties(); ++i)
        set->setProperty (settings.getPropertyName (i), settings.getProperty (settings.getPropertyName (i)));
    root->setProperty ("settings", juce::var (set));

    root->setProperty ("A", streamVar (snap.a));
    root->setProperty ("B", streamVar (snap.b));
    auto* cmp = new juce::DynamicObject();
    cmp->setProperty ("correlation_raw", snap.corrRaw); cmp->setProperty ("correlation_aligned", snap.corrAligned);
    cmp->setProperty ("polarity_inverted", snap.polarityInverted);
    cmp->setProperty ("alignment_offset_samples", snap.alignOffset);
    cmp->setProperty ("alignment_offset_ms", 1000.0 * snap.alignOffset / snap.fs);
    cmp->setProperty ("alignment_confidence", snap.alignConfidence);
    cmp->setProperty ("null_raw_db", snap.nullRawDb); cmp->setProperty ("null_aligned_db", snap.nullAlignedDb);
    cmp->setProperty ("delta_raw_rms_db", snap.deltaRawRmsDb); cmp->setProperty ("delta_aligned_rms_db", snap.deltaAlignedRmsDb);
    cmp->setProperty ("loudness_diff_momentary_lu", snap.loudDiffMomentary);
    cmp->setProperty ("loudness_diff_integrated_lu", snap.loudDiffIntegrated);
    root->setProperty ("comparison", juce::var (cmp));

    auto* ev = new juce::DynamicObject();
    ev->setProperty ("clips_A", (juce::int64) snap.clipCount[0]); ev->setProperty ("clips_B", (juce::int64) snap.clipCount[1]);
    ev->setProperty ("transients_A", (juce::int64) snap.transientCount[0]); ev->setProperty ("transients_B", (juce::int64) snap.transientCount[1]);
    ev->setProperty ("silences_A", (juce::int64) snap.silenceCount[0]); ev->setProperty ("silences_B", (juce::int64) snap.silenceCount[1]);
    root->setProperty ("events", juce::var (ev));

    if (snap.spectrum != nullptr && snap.spectrum->nbins > 0)
    {
        const auto& s = *snap.spectrum;
        auto* sp = new juce::DynamicObject();
        sp->setProperty ("fft_size", s.fftSize); sp->setProperty ("zero_pad", s.zeroPad);
        sp->setProperty ("bin_hz", s.binHz); sp->setProperty ("coherence_mean", s.coherenceMean);
        sp->setProperty ("stats_A", statsVar (s.statsA)); sp->setProperty ("stats_B", statsVar (s.statsB)); sp->setProperty ("stats_delta", statsVar (s.statsD));
        sp->setProperty ("harmonics_A", harmVar (s.harmA)); sp->setProperty ("harmonics_B", harmVar (s.harmB));
        juce::Array<juce::var> peaks;
        for (const auto& p : s.peaksB) { auto* po = new juce::DynamicObject(); po->setProperty ("freq_hz", p.freq); po->setProperty ("db", p.db); peaks.add (juce::var (po)); }
        sp->setProperty ("peaks_B", peaks);
        root->setProperty ("spectrum", juce::var (sp));
    }
    if (seg != nullptr && seg->valid)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty ("start_sample", (juce::int64) seg->t0); so->setProperty ("end_sample", (juce::int64) seg->t1);
        so->setProperty ("seconds", seg->seconds);
        so->setProperty ("null_raw_db", seg->nullRawDb); so->setProperty ("null_aligned_db", seg->nullAlignedDb);
        so->setProperty ("correlation", seg->corr);
        root->setProperty ("segment", juce::var (so));
    }
    return juce::JSON::toString (rootVar, false);
}

static juce::String row (const juce::String& label, const juce::String& a, const juce::String& b)
{
    return label.paddedRight (' ', 30) + a.paddedRight (' ', 16) + b + "\n";
}

juce::String report (const ReportOptions& o, const Snapshot& s, const SegmentStats* seg)
{
    juce::String t;
    t << o.title << "\n" << juce::String::repeatedString ("=", o.title.length()) << "\n";
    if (o.notes.isNotEmpty()) t << o.notes << "\n";
    t << "Sample rate: " << juce::String (s.fs, 0) << " Hz   Position: " << timeString ((double) s.writePos / s.fs) << "\n\n";
    if (seg != nullptr && seg->valid)
        t << "Segment: " << timeString ((double) seg->t0 / s.fs) << " - " << timeString ((double) seg->t1 / s.fs) << " (" << juce::String (seg->seconds, 3) << " s)\n\n";

    if (o.measures)
    {
        t << "[Measurements]\n" << row ("", "A", "B");
        t << row ("Sample peak L/R (dBFS)", dbString (ampToDb (s.a.samplePeak[0])) + " / " + dbString (ampToDb (s.a.samplePeak[1])),
                  dbString (ampToDb (s.b.samplePeak[0])) + " / " + dbString (ampToDb (s.b.samplePeak[1])));
        t << row ("True peak L/R (dBTP)", dbString (ampToDb (s.a.truePeak[0])) + " / " + dbString (ampToDb (s.a.truePeak[1])),
                  dbString (ampToDb (s.b.truePeak[0])) + " / " + dbString (ampToDb (s.b.truePeak[1])));
        t << row ("RMS L/R (dBFS)", dbString (ampToDb (s.a.rmsWin[0])) + " / " + dbString (ampToDb (s.a.rmsWin[1])),
                  dbString (ampToDb (s.b.rmsWin[0])) + " / " + dbString (ampToDb (s.b.rmsWin[1])));
        t << row ("DC offset L/R", juce::String (s.a.dc[0], 5) + " / " + juce::String (s.a.dc[1], 5), juce::String (s.b.dc[0], 5) + " / " + juce::String (s.b.dc[1], 5));
        t << row ("Crest L/R (dB)", dbString (s.a.crest[0]) + " / " + dbString (s.a.crest[1]), dbString (s.b.crest[0]) + " / " + dbString (s.b.crest[1]));
        t << row ("LUFS momentary", dbString (s.a.loud.momentary), dbString (s.b.loud.momentary));
        t << row ("LUFS short-term", dbString (s.a.loud.shortTerm), dbString (s.b.loud.shortTerm));
        t << row ("LUFS integrated", dbString (s.a.loud.integrated), dbString (s.b.loud.integrated));
        t << row ("LRA (LU)", dbString (s.a.loud.lra), dbString (s.b.loud.lra));
        t << row ("PLR / PSR (dB)", dbString (s.a.plr) + " / " + dbString (s.a.psr), dbString (s.b.plr) + " / " + dbString (s.b.psr));
        t << "Loudness difference B - A: momentary " << dbString (s.loudDiffMomentary, 2) << " LU, integrated " << dbString (s.loudDiffIntegrated, 2) << " LU\n";
        t << "Correlation A/B: raw " << juce::String (s.corrRaw, 3) << ", aligned " << juce::String (s.corrAligned, 3)
          << (s.polarityInverted ? "  (polarity inverted)" : "") << "\n\n";
    }
    if (o.alignment)
    {
        t << "[Alignment]\nOffset: " << s.alignOffset << " samples (" << juce::String (1000.0 * s.alignOffset / s.fs, 3) << " ms), confidence "
          << juce::String (s.alignConfidence, 3) << (s.alignLocked ? ", locked" : "") << "\n";
        t << "Null test (delta RMS relative to A): raw " << dbString (s.nullRawDb, 2) << " dB, aligned " << dbString (s.nullAlignedDb, 2) << " dB\n\n";
    }
    if (o.clipping)
    {
        t << "[Detections]\nClips A/B: " << (juce::int64) s.clipCount[0] << " / " << (juce::int64) s.clipCount[1]
          << "   Transients A/B: " << (juce::int64) s.transientCount[0] << " / " << (juce::int64) s.transientCount[1]
          << "   Silences A/B: " << (juce::int64) s.silenceCount[0] << " / " << (juce::int64) s.silenceCount[1] << "\n\n";
    }
    if (s.spectrum != nullptr && s.spectrum->nbins > 0)
    {
        const auto& sp = *s.spectrum;
        if (o.spectrum)
        {
            t << "[Spectrum]\nFFT " << sp.fftSize << " x" << sp.zeroPad << ", resolution " << juce::String (sp.binHz * sp.zeroPad, 2) << " Hz\n";
            t << "Peaks B:";
            for (size_t i = 0; i < sp.peaksB.size() && i < 6; ++i) t << "  " << hzString (sp.peaksB[i].freq) << " " << dbString (sp.peaksB[i].db) << " dB";
            t << "\n";
            t << "Harmonics A: f0 " << hzString (sp.harmA.f0) << ", THD " << juce::String (sp.harmA.thdPercent, 2) << " %   B: f0 "
              << hzString (sp.harmB.f0) << ", THD " << juce::String (sp.harmB.thdPercent, 2) << " %\n\n";
        }
        if (o.phase)
            t << "[Transfer function B/A]\nMean coherence: " << juce::String (sp.coherenceMean, 3) << "\n\n";
        if (o.statistics)
        {
            t << "[Spectral statistics]\n" << row ("", "A", "B");
            t << row ("Centroid (Hz)", juce::String (sp.statsA.centroid, 1), juce::String (sp.statsB.centroid, 1));
            t << row ("Spread (Hz)", juce::String (sp.statsA.spread, 1), juce::String (sp.statsB.spread, 1));
            t << row ("Rolloff 85% (Hz)", juce::String (sp.statsA.rolloff, 1), juce::String (sp.statsB.rolloff, 1));
            t << row ("Flatness", juce::String (sp.statsA.flatness, 4), juce::String (sp.statsB.flatness, 4));
            t << row ("Slope (dB/oct)", juce::String (sp.statsA.slope, 2), juce::String (sp.statsB.slope, 2));
            t << row ("Flux", juce::String (sp.statsA.flux, 4), juce::String (sp.statsB.flux, 4));
        }
    }
    return t;
}

bool writeDeltaWav (const juce::File& file, AnalysisCore& core, int64_t t0, int64_t t1, bool aligned)
{
    std::vector<float> l, r;
    core.exportDelta (t0, t1, aligned, l, r);
    if (l.empty()) return false;
    file.deleteFile();
    auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream());
    if (stream == nullptr) return false;
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), core.sampleRate(), 2, 32, {}, 0));
    if (writer == nullptr) return false;
    stream.release();
    const float* ch[2] = { l.data(), r.data() };
    return writer->writeFromFloatArrays (ch, 2, (int) l.size());
}

bool writePng (juce::Component& c, const juce::File& file)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    if (! os.openedOk()) return false;
    return juce::PNGImageFormat().writeImageToStream (img, os);
}
} // namespace exporter
} // namespace chouan
