#pragma once

#include "Common.h"
#include "PeakPyramid.h"
#include "Meters.h"
#include "Alignment.h"
#include "Detectors.h"
#include "SpectrumEngine.h"

namespace chouan
{
struct RefSlot
{
    bool valid = false;
    juce::String name;
    int source = 0;
    double fs = 48000.0;
    std::vector<float> db;       // kDispBins values on the log grid
};

struct StreamMeters
{
    float samplePeak[2] {}, truePeak[2] {}, rmsWin[2] {}, rmsAll[2] {}, dc[2] {}, crest[2] {};
    LoudnessMeter::Result loud;
    float plr = 0.0f, psr = 0.0f;
};

struct Snapshot
{
    double fs = 48000.0;
    int64_t writePos = 0;
    bool hostValid = false, playing = false, loopValid = false;
    int64_t loopStart = 0, loopEnd = 0;
    int aStatus = 0;                  // 0 bus disabled, 1 no signal, 2 active
    StreamMeters a, b;
    float corrRaw = 0.0f, corrAligned = 0.0f;
    bool polarityInverted = false;
    int alignOffset = 0;
    float alignConfidence = 0.0f;
    bool alignLocked = false, alignAuto = false;
    float aRmsDb = kFloorDb, deltaRawRmsDb = kFloorDb, deltaAlignedRmsDb = kFloorDb;
    float nullRawDb = kFloorDb, nullAlignedDb = kFloorDb;       // delta RMS relative to A RMS (dB)
    float loudDiffMomentary = 0.0f, loudDiffIntegrated = 0.0f;
    int64_t clipCount[2] {}, transientCount[2] {}, silenceCount[2] {};
    int64_t blocks = 0;
    uint64_t overflow = 0;
    std::shared_ptr<const SpectrumSnapshot> spectrum;
    std::shared_ptr<const std::vector<RefSlot>> refs;
};

struct SegmentStats
{
    bool valid = false;
    int64_t t0 = 0, t1 = 0, samples = 0;
    double seconds = 0.0;
    struct S { float peak[2] {}, tp[2] {}, rms[2] {}, dc[2] {}, crest[2] {}; LoudnessMeter::Result loud; } a, b;
    float corr = 0.0f, corrAligned = 0.0f;
    float nullRawDb = kFloorDb, nullAlignedDb = kFloorDb, deltaRawRmsDb = kFloorDb, deltaAlignedRmsDb = kFloorDb;
    int clips[2] {}, transients[2] {}, silences[2] {};
};

struct CoreConfig
{
    SpectrumConfig spectrum;
    DetectorConfig detectors;
    bool  useAligned = false;       // spectrum / transfer function fed from the aligned streams
    float rmsWindowMs = 300.0f;
};

// All audio analysis. process() is called from the worker thread (or directly in tests); the UI reads snapshots
// and queries under the same mutex. The audio thread never touches this class.
class AnalysisCore
{
public:
    static constexpr int kChunk = 2048;
    static constexpr int kSpecCols = 1536;

    AnalysisCore();

    void prepare (double sampleRate, double rawSeconds = 60.0);
    void process (const BlockInfo& info, const float* aL, const float* aR, const float* bL, const float* bR);

    // commands
    void clear();
    void setFrozen (bool f);
    bool isFrozen() const { return frozen.load(); }
    void setConfig (const CoreConfig& c);
    CoreConfig getConfig() const;
    void resetMaxSpectrum();
    void publishNow();                                   // force a fresh snapshot (also while frozen)

    // alignment
    void setAlignOffset (int samples) { alignOffset.store (juce::jlimit (-maxAlign(), maxAlign(), samples)); }
    int  getAlignOffset() const { return alignOffset.load(); }
    void setAlignAuto (bool b) { alignAuto.store (b); }
    void setAlignLock (bool b) { alignLocked.store (b); }
    LagEstimate estimateAlignment (bool apply);          // from the raw ring, B relative to A
    int maxAlign() const { return (int) std::max (1.0, fs) - 1; }

    // data access (UI thread)
    std::shared_ptr<const Snapshot> getSnapshot() const;
    void queryWave (int group, int chan, int64_t t0, int64_t t1, int numPix, PeakPyramid::Result& r, bool allowExact = true);
    // Exact stored samples for [t0, t0 + n). A sample outside the raw history stays invalid: no pyramid fallback.
    void copyWave (int group, int chan, int64_t t0, int n, std::vector<float>& out, std::vector<uint8_t>& valid);
    std::vector<Event> getEvents (int64_t t0, int64_t t1);
    std::vector<ZcrFrame> getZcr (int64_t t0, int64_t t1);
    SegmentStats segmentStats (int64_t t0, int64_t t1);
    int64_t writePosition() const { return writePos.load(); }
    int64_t earliestRawPos() const;
    size_t pyramidBytes() const { return pyramid.memoryBytes(); }

    // spectrogram store
    int specRows() const { return kDispBins; }
    int64_t specColumnCount();
    void copySpectrogram (int kind, int nCols, std::vector<float>& out, std::vector<int64_t>& pos, std::vector<float>* flux = nullptr);
    bool spectrogramValues (int64_t pos, int row, float out[3]);      // A, B, Delta at the column nearest to pos
    void regionSpectrum (int kind, int64_t t0, int64_t t1, std::vector<float>& avgDb, std::vector<float>& peakDb);

    // references
    void storeReference (int slot, int source, const juce::String& name);
    void clearReference (int slot);
    std::vector<RefSlot> getReferences() const;
    void setReferences (const std::vector<RefSlot>& r);

    // raw delta export; returns the valid samples of [t0, t1]
    void exportDelta (int64_t t0, int64_t t1, bool aligned, std::vector<float>& left, std::vector<float>& right);
    void exportStreams (int64_t t0, int64_t t1, std::vector<float>& aL, std::vector<float>& aR, std::vector<float>& bL, std::vector<float>& bR);
    double sampleRate() const { return fs; }

private:
    void processChunk (const BlockInfo& bi, const float* aL, const float* aR, const float* bL, const float* bR, int n, int64_t pos);
    void publishLocked();
    void clearLocked();
    bool rawValid (int64_t p) const
    {
        const int64_t idx = ((p % rawCap) + rawCap) % rawCap;
        return rawStamp[(size_t) (idx >> 6)] == floorDiv (p, 64) + 1;
    }
    float rawAt (int ch, int64_t p) const { return raw[(size_t) ch][(size_t) (((p % rawCap) + rawCap) % rawCap)]; }
    bool rawPreValid (int64_t p) const
    {
        const int64_t idx = ((p % rawPreCap) + rawPreCap) % rawPreCap;
        return rawPreStamp[(size_t) (idx >> 6)] == floorDiv (p, 64) + 1;
    }
    float rawPreAt (int ch, int64_t p) const { return rawPre[(size_t) ch][(size_t) (((p % rawPreCap) + rawPreCap) % rawPreCap)]; }

    mutable std::mutex mtx;
    mutable juce::SpinLock snapLock;
    std::shared_ptr<const Snapshot> snapshot;
    std::shared_ptr<const SpectrumSnapshot> lastSpec;

    double fs = 48000.0;
    CoreConfig cfg;
    PeakPyramid pyramid;
    Detectors detectors;
    SpectrumEngine engine;
    LoudnessMeter loudA, loudB;
    ChannelStats statsA[2], statsB[2];
    Correlator corrRaw, corrAl;
    DelayLine delayA[2], delayB[2];

    std::array<std::vector<float>, 4> raw;
    std::vector<int64_t> rawStamp;
    int64_t rawCap = 64;

    std::vector<float> tA[2], tB[2], alA[2], alB[2], dRaw[2], dAl[2], mixA, mixB, mixAAl, mixBAl;
    std::array<std::vector<float>, kPyrChannels> pyr;

    // pre-fader waveform history (signal before the A / B trim and polarity), shorter than the post-fader one
    PeakPyramid pyramidPre;
    DelayLine delayPA[2], delayPB[2];
    std::array<std::vector<float>, 4> rawPre;
    std::vector<int64_t> rawPreStamp;
    int64_t rawPreCap = 64;
    std::vector<float> uA[2], uB[2], alUA[2], alUB[2], dRawU[2], dAlU[2];
    std::array<std::vector<float>, kPyrChannels> pyrU;

    // spectrogram store: [kind][col * rows + row]
    std::array<std::vector<float>, 3> specData;
    std::array<std::vector<float>, 3> specFlux;
    std::vector<int64_t> specPos;
    int64_t specCount = 0;

    std::atomic<int64_t> writePos { 0 };
    int64_t freeRunPos = 0;
    BlockInfo lastInfo;
    int64_t aActiveLeft = 0;
    std::atomic<bool> frozen { false };
    std::atomic<int> alignOffset { 0 };
    std::atomic<bool> alignAuto { false }, alignLocked { false };
    float alignConf = 0.0f;
    int64_t sinceAutoAlign = 0, sincePublish = 0, blocks = 0;

    double sumA2 = 0.0, sumDRaw2 = 0.0, sumDAl2 = 0.0;
    double sumNeff = 0.0;               // exponentially weighted sample count (null test window, ~2 s)
    float peakTpA = 0.0f, peakTpB = 0.0f;
    std::shared_ptr<std::vector<RefSlot>> refs;
};
} // namespace chouan
