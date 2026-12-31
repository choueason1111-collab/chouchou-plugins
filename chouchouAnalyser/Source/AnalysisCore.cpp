#include "AnalysisCore.h"

namespace chouan
{
AnalysisCore::AnalysisCore()
{
    refs = std::make_shared<std::vector<RefSlot>> (8);
    snapshot = std::make_shared<Snapshot>();
}

void AnalysisCore::prepare (double sampleRate, double rawSeconds)
{
    std::lock_guard<std::mutex> lk (mtx);
    fs = sampleRate > 0.0 ? sampleRate : 48000.0;
    pyramid.prepare (fs, rawSeconds);
    pyramidPre.prepare (fs, std::min (rawSeconds, 20.0), 120.0);      // fine level keeps as much history as the raw ring (sample-exact zoom)
    detectors.prepare (fs);
    engine.prepare (fs);
    engine.setConfig (cfg.spectrum);
    loudA.prepare (fs); loudB.prepare (fs);
    for (int c = 0; c < 2; ++c)
    {
        statsA[c].prepare (fs, cfg.rmsWindowMs * 0.001);
        statsB[c].prepare (fs, cfg.rmsWindowMs * 0.001);
        delayA[c].prepare (maxAlign());
        delayB[c].prepare (maxAlign());
        delayPA[c].prepare (maxAlign());
        delayPB[c].prepare (maxAlign());
        uA[c].assign (kChunk, 0.0f); uB[c].assign (kChunk, 0.0f);
        alUA[c].assign (kChunk, 0.0f); alUB[c].assign (kChunk, 0.0f);
        dRawU[c].assign (kChunk, 0.0f); dAlU[c].assign (kChunk, 0.0f);
        tA[c].assign (kChunk, 0.0f); tB[c].assign (kChunk, 0.0f);
        alA[c].assign (kChunk, 0.0f); alB[c].assign (kChunk, 0.0f);
        dRaw[c].assign (kChunk, 0.0f); dAl[c].assign (kChunk, 0.0f);
    }
    mixA.assign (kChunk, 0.0f); mixB.assign (kChunk, 0.0f); mixAAl.assign (kChunk, 0.0f); mixBAl.assign (kChunk, 0.0f);
    for (auto& p : pyr) p.assign (kChunk, 0.0f);
    for (auto& p : pyrU) p.assign (kChunk, 0.0f);
    corrRaw.prepare (fs); corrAl.prepare (fs);

    rawCap = ((int64_t) std::ceil (rawSeconds * fs) + 63) / 64 * 64;
    for (auto& r : raw) r.assign ((size_t) rawCap, 0.0f);
    rawStamp.assign ((size_t) (rawCap / 64), 0);
    rawPreCap = ((int64_t) std::ceil (std::min (rawSeconds, 20.0) * fs) + 63) / 64 * 64;
    for (auto& r : rawPre) r.assign ((size_t) rawPreCap, 0.0f);
    rawPreStamp.assign ((size_t) (rawPreCap / 64), 0);

    for (int k = 0; k < 3; ++k)
    {
        specData[(size_t) k].assign ((size_t) kSpecCols * kDispBins, kFloorDb);
        specFlux[(size_t) k].assign ((size_t) kSpecCols, 0.0f);
    }
    specPos.assign ((size_t) kSpecCols, 0);
    specCount = 0;
    writePos.store (0); freeRunPos = 0;
    sumA2 = sumDRaw2 = sumDAl2 = 0.0; sumNeff = 0.0; peakTpA = peakTpB = 0.0f;
    aActiveLeft = 0; blocks = 0; sinceAutoAlign = sincePublish = 0;
    publishLocked();
}

void AnalysisCore::clearLocked()
{
    pyramid.clear();
    pyramidPre.clear();
    std::fill (rawPreStamp.begin(), rawPreStamp.end(), (int64_t) 0);
    for (int c = 0; c < 2; ++c) { delayPA[c].reset(); delayPB[c].reset(); }
    detectors.reset();
    engine.reset();
    loudA.reset(); loudB.reset();
    for (int c = 0; c < 2; ++c) { statsA[c].reset(); statsB[c].reset(); delayA[c].reset(); delayB[c].reset(); }
    corrRaw.reset(); corrAl.reset();
    std::fill (rawStamp.begin(), rawStamp.end(), (int64_t) 0);
    for (int k = 0; k < 3; ++k) std::fill (specData[(size_t) k].begin(), specData[(size_t) k].end(), kFloorDb);
    for (int k = 0; k < 3; ++k) std::fill (specFlux[(size_t) k].begin(), specFlux[(size_t) k].end(), 0.0f);
    std::fill (specPos.begin(), specPos.end(), (int64_t) 0);
    specCount = 0;
    sumA2 = sumDRaw2 = sumDAl2 = 0.0; sumNeff = 0.0; peakTpA = peakTpB = 0.0f;
    blocks = 0;
}

void AnalysisCore::clear()
{
    std::lock_guard<std::mutex> lk (mtx);
    clearLocked();
    publishLocked();
}

void AnalysisCore::setFrozen (bool f) { frozen.store (f); }

void AnalysisCore::setConfig (const CoreConfig& c)
{
    std::lock_guard<std::mutex> lk (mtx);
    cfg = c;
    engine.setConfig (cfg.spectrum);
    detectors.setConfig (cfg.detectors);
    for (int ch = 0; ch < 2; ++ch) { statsA[ch].setWindow (fs, cfg.rmsWindowMs * 0.001); statsB[ch].setWindow (fs, cfg.rmsWindowMs * 0.001); }
}

CoreConfig AnalysisCore::getConfig() const
{
    std::lock_guard<std::mutex> lk (mtx);
    return cfg;
}

void AnalysisCore::resetMaxSpectrum()
{
    std::lock_guard<std::mutex> lk (mtx);
    engine.resetMax();
}

void AnalysisCore::publishNow()
{
    std::lock_guard<std::mutex> lk (mtx);
    publishLocked();
}

void AnalysisCore::process (const BlockInfo& info, const float* aL, const float* aR, const float* bL, const float* bR)
{
    std::lock_guard<std::mutex> lk (mtx);
    lastInfo = info;
    // Freeze = the capture stops. Nothing is written any more, so the frozen waveform (and the raw history behind it)
    // stays intact however long the freeze lasts; the timeline resumes where it stopped on unfreeze.
    if (frozen.load()) return;
    const int64_t pos0 = (info.hostValid && info.playing) ? info.hostPos : freeRunPos;
    int done = 0;
    while (done < info.n)
    {
        const int m = std::min (kChunk, info.n - done);
        processChunk (info, aL + done, aR + done, bL + done, bR + done, m, pos0 + done);
        done += m;
    }
    freeRunPos = pos0 + info.n;
    writePos.store (freeRunPos);
    ++blocks;
    sincePublish += info.n;
    if (sincePublish >= (int64_t) (fs / 30.0))
    {
        sincePublish = 0;
        if (! frozen.load()) publishLocked();
    }
}

void AnalysisCore::processChunk (const BlockInfo& bi, const float* aL, const float* aR, const float* bL, const float* bR, int n, int64_t pos)
{
    const float ga = bi.aGain * (bi.aInv ? -1.0f : 1.0f), gb = bi.bGain * (bi.bInv ? -1.0f : 1.0f);
    const int off = alignOffset.load();
    const int dA = std::max (off, 0), dB = std::max (-off, 0);

    float actMax = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        tA[0][(size_t) i] = aL[i] * ga; tA[1][(size_t) i] = aR[i] * ga;
        tB[0][(size_t) i] = bL[i] * gb; tB[1][(size_t) i] = bR[i] * gb;
        actMax = std::max (actMax, std::max (std::abs (aL[i]), std::abs (aR[i])));
    }
    if (bi.aBusEnabled && actMax > 1.0e-6f) aActiveLeft = (int64_t) fs;
    else aActiveLeft = std::max<int64_t> (0, aActiveLeft - n);

    for (int i = 0; i < n; ++i)
    {
        const int64_t p = pos + i;
        const int64_t idx = ((p % rawCap) + rawCap) % rawCap;
        raw[0][(size_t) idx] = tA[0][(size_t) i]; raw[1][(size_t) idx] = tA[1][(size_t) i];
        raw[2][(size_t) idx] = tB[0][(size_t) i]; raw[3][(size_t) idx] = tB[1][(size_t) i];
        rawStamp[(size_t) (idx >> 6)] = floorDiv (p, 64) + 1;
        for (int c = 0; c < 2; ++c)
        {
            alA[c][(size_t) i] = delayA[c].process (tA[c][(size_t) i], dA);
            alB[c][(size_t) i] = delayB[c].process (tB[c][(size_t) i], dB);
            dRaw[c][(size_t) i] = tB[c][(size_t) i] - tA[c][(size_t) i];
            dAl[c][(size_t) i] = alB[c][(size_t) i] - alA[c][(size_t) i];
        }
        mixA[(size_t) i] = 0.5f * (tA[0][(size_t) i] + tA[1][(size_t) i]);
        mixB[(size_t) i] = 0.5f * (tB[0][(size_t) i] + tB[1][(size_t) i]);
        mixAAl[(size_t) i] = 0.5f * (alA[0][(size_t) i] + alA[1][(size_t) i]);
        mixBAl[(size_t) i] = 0.5f * (alB[0][(size_t) i] + alB[1][(size_t) i]);
    }

    // pyramid channels: group * 4 + (L, R, M, S)
    const auto fill = [&] (int g, const std::vector<float>* ch)
    {
        for (int i = 0; i < n; ++i)
        {
            const float l = ch[0][(size_t) i], r = ch[1][(size_t) i];
            pyr[(size_t) pyrIndex (g, chL)][(size_t) i] = l;
            pyr[(size_t) pyrIndex (g, chR)][(size_t) i] = r;
            pyr[(size_t) pyrIndex (g, chM)][(size_t) i] = 0.5f * (l + r);
            pyr[(size_t) pyrIndex (g, chS)][(size_t) i] = 0.5f * (l - r);
        }
    };
    fill (gA, tA); fill (gB, tB); fill (gRaw, dRaw); fill (gAl, dAl);
    const float* ptrs[kPyrChannels];
    for (int k = 0; k < kPyrChannels; ++k) ptrs[k] = pyr[(size_t) k].data();
    pyramid.push (pos, ptrs, n);

    // pre-fader copy: the same signals before the trim / polarity, kept for the waveform's Pre-fader view
    for (int i = 0; i < n; ++i)
    {
        const int64_t p = pos + i;
        const int64_t idx = ((p % rawPreCap) + rawPreCap) % rawPreCap;
        uA[0][(size_t) i] = aL[i]; uA[1][(size_t) i] = aR[i];
        uB[0][(size_t) i] = bL[i]; uB[1][(size_t) i] = bR[i];
        rawPre[0][(size_t) idx] = aL[i]; rawPre[1][(size_t) idx] = aR[i];
        rawPre[2][(size_t) idx] = bL[i]; rawPre[3][(size_t) idx] = bR[i];
        rawPreStamp[(size_t) (idx >> 6)] = floorDiv (p, 64) + 1;
        for (int c = 0; c < 2; ++c)
        {
            alUA[c][(size_t) i] = delayPA[c].process (uA[c][(size_t) i], dA);
            alUB[c][(size_t) i] = delayPB[c].process (uB[c][(size_t) i], dB);
            dRawU[c][(size_t) i] = uB[c][(size_t) i] - uA[c][(size_t) i];
            dAlU[c][(size_t) i] = alUB[c][(size_t) i] - alUA[c][(size_t) i];
        }
    }
    {
        const auto fillU = [&] (int g, const std::vector<float>* ch)
        {
            for (int i = 0; i < n; ++i)
            {
                const float l = ch[0][(size_t) i], r = ch[1][(size_t) i];
                pyrU[(size_t) pyrIndex (g, chL)][(size_t) i] = l;
                pyrU[(size_t) pyrIndex (g, chR)][(size_t) i] = r;
                pyrU[(size_t) pyrIndex (g, chM)][(size_t) i] = 0.5f * (l + r);
                pyrU[(size_t) pyrIndex (g, chS)][(size_t) i] = 0.5f * (l - r);
            }
        };
        fillU (gA, uA); fillU (gB, uB); fillU (gRaw, dRawU); fillU (gAl, dAlU);
        const float* uptrs[kPyrChannels];
        for (int k = 0; k < kPyrChannels; ++k) uptrs[k] = pyrU[(size_t) k].data();
        pyramidPre.push (pos, uptrs, n);
    }

    const float* dets[4] = { tA[0].data(), tA[1].data(), tB[0].data(), tB[1].data() };
    detectors.push (pos, dets, n);

    for (int c = 0; c < 2; ++c) { statsA[c].process (tA[c].data(), n); statsB[c].process (tB[c].data(), n); }
    loudA.process (tA[0].data(), tA[1].data(), n);
    loudB.process (tB[0].data(), tB[1].data(), n);
    corrRaw.process (mixA.data(), mixB.data(), n);
    corrAl.process (mixAAl.data(), mixBAl.data(), n);
    {
        const double decay = std::exp (-(double) n / (fs * 2.0));
        sumA2 *= decay; sumDRaw2 *= decay; sumDAl2 *= decay; sumNeff *= decay;
    }
    for (int i = 0; i < n; ++i)
        for (int c = 0; c < 2; ++c)
        {
            sumA2 += (double) tA[c][(size_t) i] * tA[c][(size_t) i];
            sumDRaw2 += (double) dRaw[c][(size_t) i] * dRaw[c][(size_t) i];
            sumDAl2 += (double) dAl[c][(size_t) i] * dAl[c][(size_t) i];
        }
    sumNeff += n;

    const bool al = cfg.useAligned;
    const auto onFrame = [this] (const SpecFrame& f)
    {
        if (frozen.load()) return;
        const int col = (int) (specCount % kSpecCols);
        const float* src[3] = { f.dbA, f.dbB, f.dbDelta };
        const float fl[3] = { f.fluxA, f.fluxB, f.fluxD };
        for (int k = 0; k < 3; ++k)
        {
            resampleToLog (src[k], f.nbins, f.binHz, f.fs, &specData[(size_t) k][(size_t) col * kDispBins]);
            specFlux[(size_t) k][(size_t) col] = fl[k];
        }
        specPos[(size_t) col] = f.pos;
        ++specCount;
    };
    engine.push (pos, al ? alA[0].data() : tA[0].data(), al ? alA[1].data() : tA[1].data(),
                 al ? alB[0].data() : tB[0].data(), al ? alB[1].data() : tB[1].data(), n, onFrame);

    // continuous auto alignment (once per second of audio)
    sinceAutoAlign += n;
    if (alignAuto.load() && ! alignLocked.load() && sinceAutoAlign >= (int64_t) fs)
    {
        sinceAutoAlign = 0;
        // estimateAlignment locks the mutex itself, so do the work inline here
        const int64_t endP = pos + n;
        int64_t cnt = 0;
        while (cnt < 65536 && rawValid (endP - 1 - cnt)) ++cnt;
        if (cnt >= 4096)
        {
            std::vector<float> a ((size_t) cnt), b ((size_t) cnt);
            for (int64_t i = 0; i < cnt; ++i)
            {
                const int64_t p = endP - cnt + i;
                a[(size_t) i] = 0.5f * (rawAt (0, p) + rawAt (1, p));
                b[(size_t) i] = 0.5f * (rawAt (2, p) + rawAt (3, p));
            }
            const auto est = estimateLag (a.data(), b.data(), (int) cnt, std::min ((int) cnt / 2, maxAlign()));
            alignConf = est.confidence;
            if (std::abs (est.confidence) > 0.3f) alignOffset.store (est.lag);
        }
    }
}

LagEstimate AnalysisCore::estimateAlignment (bool apply)
{
    std::lock_guard<std::mutex> lk (mtx);
    const int64_t endP = writePos.load();
    int64_t cnt = 0;
    while (cnt < 65536 && cnt < rawCap && rawValid (endP - 1 - cnt)) ++cnt;
    LagEstimate est;
    if (cnt < 2048) return est;
    std::vector<float> a ((size_t) cnt), b ((size_t) cnt);
    for (int64_t i = 0; i < cnt; ++i)
    {
        const int64_t p = endP - cnt + i;
        a[(size_t) i] = 0.5f * (rawAt (0, p) + rawAt (1, p));
        b[(size_t) i] = 0.5f * (rawAt (2, p) + rawAt (3, p));
    }
    est = estimateLag (a.data(), b.data(), (int) cnt, std::min ((int) cnt / 2, maxAlign()));
    alignConf = est.confidence;
    if (apply && std::abs (est.confidence) > 0.05f) alignOffset.store (est.lag);
    return est;
}

void AnalysisCore::publishLocked()
{
    auto s = std::make_shared<Snapshot>();
    s->fs = fs;
    s->writePos = freeRunPos;
    s->hostValid = lastInfo.hostValid; s->playing = lastInfo.playing;
    s->loopValid = lastInfo.loopValid; s->loopStart = lastInfo.loopStart; s->loopEnd = lastInfo.loopEnd;
    s->aStatus = ! lastInfo.aBusEnabled ? 0 : (aActiveLeft > 0 ? 2 : 1);

    const auto fillMeters = [] (StreamMeters& m, const ChannelStats* st, const LoudnessMeter& l, float& tpMax)
    {
        for (int c = 0; c < 2; ++c)
        {
            m.samplePeak[c] = st[c].samplePeak(); m.truePeak[c] = st[c].truePeak();
            m.rmsWin[c] = st[c].rmsWindow(); m.rmsAll[c] = st[c].rmsAll(); m.dc[c] = st[c].dc();
            m.crest[c] = crestDb (st[c].samplePeak(), st[c].rmsAll());
            tpMax = std::max (tpMax, st[c].truePeak());
        }
        m.loud = l.result();
        m.plr = m.loud.integrated > -150.0f ? ampToDb (tpMax) - m.loud.integrated : 0.0f;
        m.psr = m.loud.shortTerm > -150.0f ? ampToDb (tpMax) - m.loud.shortTerm : 0.0f;
    };
    float tpA = 0.0f, tpB = 0.0f;
    fillMeters (s->a, statsA, loudA, tpA);
    fillMeters (s->b, statsB, loudB, tpB);

    s->corrRaw = corrRaw.value(); s->corrAligned = corrAl.value();
    s->polarityInverted = s->corrAligned < -0.3f || s->corrRaw < -0.3f;
    s->alignOffset = alignOffset.load(); s->alignConfidence = alignConf;
    s->alignLocked = alignLocked.load(); s->alignAuto = alignAuto.load();

    if (sumNeff > 0.0)
    {
        const double den = 2.0 * sumNeff;
        s->aRmsDb = powToDb (sumA2 / den);
        s->deltaRawRmsDb = powToDb (sumDRaw2 / den);
        s->deltaAlignedRmsDb = powToDb (sumDAl2 / den);
        s->nullRawDb = s->deltaRawRmsDb - s->aRmsDb;
        s->nullAlignedDb = s->deltaAlignedRmsDb - s->aRmsDb;
    }
    s->loudDiffMomentary = (s->b.loud.momentary > -150.0f && s->a.loud.momentary > -150.0f) ? s->b.loud.momentary - s->a.loud.momentary : 0.0f;
    s->loudDiffIntegrated = (s->b.loud.integrated > -150.0f && s->a.loud.integrated > -150.0f) ? s->b.loud.integrated - s->a.loud.integrated : 0.0f;

    for (const auto& e : detectors.allEvents())
    {
        if (e.type == (int) EventType::Clip) ++s->clipCount[e.stream];
        else if (e.type == (int) EventType::Transient) ++s->transientCount[e.stream];
        else ++s->silenceCount[e.stream];
    }
    s->blocks = blocks;
    lastSpec = engine.buildSnapshot();     // an empty snapshot after Clear / FFT change, so the display does not keep stale curves
    s->spectrum = lastSpec;
    s->refs = std::make_shared<const std::vector<RefSlot>> (*refs);
    {
        const juce::SpinLock::ScopedLockType sl (snapLock);
        snapshot = s;
    }
}

std::shared_ptr<const Snapshot> AnalysisCore::getSnapshot() const
{
    const juce::SpinLock::ScopedLockType sl (snapLock);
    return snapshot;
}

int64_t AnalysisCore::earliestRawPos() const { return writePos.load() - rawCap; }

void AnalysisCore::queryWave (int group, int chan, int64_t t0, int64_t t1, int numPix, PeakPyramid::Result& r, bool allowExact)
{
    std::lock_guard<std::mutex> lk (mtx);
    const bool pre = group >= kPreOffset;                 // pre-fader trace: same data before trim / polarity
    if (pre) group -= kPreOffset;
    const PeakPyramid& pyrSrc = pre ? pyramidPre : pyramid;
    const auto rv = [this, pre] (int64_t p) { return pre ? rawPreValid (p) : rawValid (p); };
    const auto ra = [this, pre] (int ch, int64_t p) { return pre ? rawPreAt (ch, p) : rawAt (ch, p); };
    // the pre-fader history is shorter than the post-fader one: beyond it show the post-fader curve instead of a hole
    const auto fillFromPost = [&] (PeakPyramid::Result& res)
    {
        if (std::find (res.valid.begin(), res.valid.end(), (uint8_t) 0) == res.valid.end()) return;
        PeakPyramid::Result post;
        pyramid.query (pyrIndex (group, chan), t0, t1, numPix, post);
        for (size_t px = 0; px < res.valid.size() && px < post.valid.size(); ++px)
            if (! res.valid[px] && post.valid[px])
            {
                res.mn[px] = post.mn[px]; res.mx[px] = post.mx[px]; res.rms[px] = post.rms[px]; res.valid[px] = 1;
            }
    };
    const double spp = numPix > 0 ? (double) (t1 - t0) / numPix : 1e9;
    if (allowExact && spp < 64.0 && numPix > 0)
    {
        // sample-exact view from the raw ring
        r.mn.assign ((size_t) numPix, 0.0f); r.mx.assign ((size_t) numPix, 0.0f);
        r.rms.assign ((size_t) numPix, 0.0f); r.valid.assign ((size_t) numPix, 0);
        const int off = alignOffset.load();
        const int dA = std::max (off, 0), dB = std::max (-off, 0);
        const auto sampleAt = [&] (int64_t p, bool& ok) -> float
        {
            float l = 0, rr = 0;
            if (group == gAl)            // aligned delta, sample exact: B(p - dB) - A(p - dA)
            {
                ok = rv (p - dA) && rv (p - dB);
                if (! ok) return 0.0f;
                l = ra (2, p - dB) - ra (0, p - dA);
                rr = ra (3, p - dB) - ra (1, p - dA);
            }
            else
            {
                ok = rv (p);
                if (! ok) return 0.0f;
                const float al = ra (0, p), ar = ra (1, p), bl = ra (2, p), br = ra (3, p);
                if (group == gA) { l = al; rr = ar; }
                else if (group == gB) { l = bl; rr = br; }
                else { l = bl - al; rr = br - ar; }
            }
            switch (chan) { case chL: return l; case chR: return rr; case chM: return 0.5f * (l + rr); default: return 0.5f * (l - rr); }
        };
        for (int px = 0; px < numPix; ++px)
        {
            const int64_t a = t0 + (int64_t) std::floor ((double) (t1 - t0) * px / numPix);
            int64_t b = t0 + (int64_t) std::floor ((double) (t1 - t0) * (px + 1) / numPix);
            if (b <= a) b = a + 1;
            bool any = false; float mn = 0, mx = 0; double ss = 0; int cnt = 0;
            for (int64_t p = a; p < b; ++p)
            {
                bool ok; const float v = sampleAt (p, ok);
                if (! ok) continue;
                if (! any) { mn = mx = v; any = true; } else { mn = std::min (mn, v); mx = std::max (mx, v); }
                ss += (double) v * v; ++cnt;
            }
            if (any) { r.mn[(size_t) px] = mn; r.mx[(size_t) px] = mx; r.rms[(size_t) px] = (float) std::sqrt (ss / cnt); r.valid[(size_t) px] = 1; }
        }
        // older than the raw ring: fall back to the coarser history instead of leaving a hole
        if (std::find (r.valid.begin(), r.valid.end(), (uint8_t) 0) != r.valid.end())
        {
            PeakPyramid::Result coarse;
            pyrSrc.query (pyrIndex (group, chan), t0, t1, numPix, coarse);
            for (int px = 0; px < numPix; ++px)
                if (! r.valid[(size_t) px] && coarse.valid[(size_t) px])
                {
                    r.mn[(size_t) px] = coarse.mn[(size_t) px]; r.mx[(size_t) px] = coarse.mx[(size_t) px];
                    r.rms[(size_t) px] = coarse.rms[(size_t) px]; r.valid[(size_t) px] = 1;
                }
        }
        if (pre) fillFromPost (r);
        return;
    }
    pyrSrc.query (pyrIndex (group, chan), t0, t1, numPix, r);
    if (pre) fillFromPost (r);
}

void AnalysisCore::copyWave (int group, int chan, int64_t t0, int n, std::vector<float>& out, std::vector<uint8_t>& valid)
{
    std::lock_guard<std::mutex> lk (mtx);
    const int count = std::max (0, n);
    out.assign ((size_t) count, 0.0f);
    valid.assign ((size_t) count, 0);
    if (count == 0) return;

    const bool pre = group >= kPreOffset;
    if (pre) group -= kPreOffset;
    const auto rv = [this, pre] (int64_t p) { return pre ? rawPreValid (p) : rawValid (p); };
    const auto ra = [this, pre] (int ch, int64_t p) { return pre ? rawPreAt (ch, p) : rawAt (ch, p); };
    const int off = alignOffset.load();
    const int dA = std::max (off, 0), dB = std::max (-off, 0);

    for (int i = 0; i < count; ++i)
    {
        const int64_t p = t0 + i;
        float l = 0.0f, rr = 0.0f;
        bool ok = false;
        if (group == gAl)
        {
            ok = rv (p - dA) && rv (p - dB);
            if (ok)
            {
                l = ra (2, p - dB) - ra (0, p - dA);
                rr = ra (3, p - dB) - ra (1, p - dA);
            }
        }
        else if (rv (p))
        {
            ok = true;
            const float al = ra (0, p), ar = ra (1, p), bl = ra (2, p), br = ra (3, p);
            if (group == gA) { l = al; rr = ar; }
            else if (group == gB) { l = bl; rr = br; }
            else { l = bl - al; rr = br - ar; }
        }
        if (! ok) continue;
        valid[(size_t) i] = 1;
        switch (chan)
        {
            case chL: out[(size_t) i] = l; break;
            case chR: out[(size_t) i] = rr; break;
            case chM: out[(size_t) i] = 0.5f * (l + rr); break;
            default:  out[(size_t) i] = 0.5f * (l - rr); break;
        }
    }
}

std::vector<Event> AnalysisCore::getEvents (int64_t t0, int64_t t1)
{
    std::lock_guard<std::mutex> lk (mtx);
    return detectors.eventsIn (t0, t1);
}

std::vector<ZcrFrame> AnalysisCore::getZcr (int64_t t0, int64_t t1)
{
    std::lock_guard<std::mutex> lk (mtx);
    return detectors.zcrIn (t0, t1);
}

SegmentStats AnalysisCore::segmentStats (int64_t t0, int64_t t1)
{
    std::lock_guard<std::mutex> lk (mtx);
    SegmentStats r;
    if (t1 < t0) std::swap (t0, t1);
    std::vector<float> a[2], b[2];
    const int off = alignOffset.load();
    const int dA = std::max (off, 0), dB = std::max (-off, 0);
    double sA = 0, sRaw = 0, sAl = 0; int64_t nAl = 0;
    std::vector<float> mA, mB;
    for (int64_t p = t0; p <= t1; ++p)
    {
        if (! rawValid (p)) continue;
        for (int c = 0; c < 2; ++c) { a[c].push_back (rawAt (c, p)); b[c].push_back (rawAt (2 + c, p)); }
        mA.push_back (0.5f * (a[0].back() + a[1].back()));
        mB.push_back (0.5f * (b[0].back() + b[1].back()));
        for (int c = 0; c < 2; ++c)
        {
            const float x = a[c].back(), y = b[c].back();
            sA += (double) x * x; sRaw += (double) (y - x) * (y - x);
            if (rawValid (p - dA) && rawValid (p - dB))
            {
                const float xa = rawAt (c, p - dA), yb = rawAt (2 + c, p - dB);
                sAl += (double) (yb - xa) * (yb - xa);
                if (c == 0) ++nAl;
            }
        }
    }
    const int64_t n = (int64_t) a[0].size();
    if (n == 0) return r;
    r.valid = true; r.t0 = t0; r.t1 = t1; r.samples = n; r.seconds = (double) n / fs;
    const auto measure = [&] (SegmentStats::S& s, std::vector<float>* ch)
    {
        ChannelStats cs[2];
        LoudnessMeter lm; lm.prepare (fs);
        for (int c = 0; c < 2; ++c)
        {
            cs[c].prepare (fs, (double) n / fs);
            cs[c].process (ch[c].data(), (int) n);
            s.peak[c] = cs[c].samplePeak(); s.tp[c] = cs[c].truePeak(); s.rms[c] = cs[c].rmsAll(); s.dc[c] = cs[c].dc();
            s.crest[c] = crestDb (s.peak[c], s.rms[c]);
        }
        lm.process (ch[0].data(), ch[1].data(), (int) n);
        s.loud = lm.result();
    };
    measure (r.a, a); measure (r.b, b);
    Correlator cor; cor.prepare (fs, std::max (1.0, (double) n / fs * 4.0));
    cor.process (mA.data(), mB.data(), (int) n);
    r.corr = cor.value();
    {
        Correlator cal; cal.prepare (fs, std::max (1.0, (double) n / fs * 4.0));
        std::vector<float> xa, xb;
        for (int64_t p = t0; p <= t1; ++p)
        {
            if (! rawValid (p) || ! rawValid (p - dA) || ! rawValid (p - dB)) continue;
            xa.push_back (0.5f * (rawAt (0, p - dA) + rawAt (1, p - dA)));
            xb.push_back (0.5f * (rawAt (2, p - dB) + rawAt (3, p - dB)));
        }
        if (! xa.empty()) { cal.process (xa.data(), xb.data(), (int) xa.size()); r.corrAligned = cal.value(); }
    }
    const double den = 2.0 * (double) n;
    r.deltaRawRmsDb = powToDb (sRaw / den);
    const float aRms = powToDb (sA / den);
    r.nullRawDb = r.deltaRawRmsDb - aRms;
    if (nAl > 0)
    {
        r.deltaAlignedRmsDb = powToDb (sAl / (2.0 * (double) nAl));
        r.nullAlignedDb = r.deltaAlignedRmsDb - aRms;
    }
    for (int s = 0; s < 2; ++s)
    {
        r.clips[s] = detectors.countIn (EventType::Clip, s, t0, t1);
        r.transients[s] = detectors.countIn (EventType::Transient, s, t0, t1);
        r.silences[s] = detectors.countIn (EventType::Silence, s, t0, t1);
    }
    return r;
}

int64_t AnalysisCore::specColumnCount()
{
    std::lock_guard<std::mutex> lk (mtx);
    return specCount;
}

void AnalysisCore::copySpectrogram (int kind, int nCols, std::vector<float>& out, std::vector<int64_t>& pos, std::vector<float>* flux)
{
    std::lock_guard<std::mutex> lk (mtx);
    const int avail = (int) std::min<int64_t> (specCount, kSpecCols);
    const int n = std::min (nCols, avail);
    out.assign ((size_t) n * kDispBins, kFloorDb);
    pos.assign ((size_t) n, 0);
    if (flux != nullptr) flux->assign ((size_t) n, 0.0f);
    for (int i = 0; i < n; ++i)
    {
        const int64_t idx = specCount - n + i;
        const int col = (int) (idx % kSpecCols);
        std::copy_n (&specData[(size_t) kind][(size_t) col * kDispBins], kDispBins, &out[(size_t) i * kDispBins]);
        pos[(size_t) i] = specPos[(size_t) col];
        if (flux != nullptr) (*flux)[(size_t) i] = specFlux[(size_t) kind][(size_t) col];
    }
}

bool AnalysisCore::spectrogramValues (int64_t pos, int row, float out[3])
{
    std::lock_guard<std::mutex> lk (mtx);
    const int avail = (int) std::min<int64_t> (specCount, kSpecCols);
    if (avail <= 0 || row < 0 || row >= kDispBins) return false;
    int64_t best = std::numeric_limits<int64_t>::max();
    int bestCol = -1;
    for (int i = 0; i < avail; ++i)
    {
        const int col = (int) ((specCount - avail + i) % kSpecCols);
        const int64_t d = std::abs (specPos[(size_t) col] - pos);
        if (d < best) { best = d; bestCol = col; }
    }
    if (bestCol < 0) return false;
    for (int k = 0; k < 3; ++k) out[k] = specData[(size_t) k][(size_t) bestCol * kDispBins + (size_t) row];
    return true;
}

void AnalysisCore::regionSpectrum (int kind, int64_t t0, int64_t t1, std::vector<float>& avgDb, std::vector<float>& peakDb)
{
    std::lock_guard<std::mutex> lk (mtx);
    if (t1 < t0) std::swap (t0, t1);
    std::vector<double> acc ((size_t) kDispBins, 0.0);
    peakDb.assign ((size_t) kDispBins, kFloorDb);
    int cnt = 0;
    const int avail = (int) std::min<int64_t> (specCount, kSpecCols);
    for (int i = 0; i < avail; ++i)
    {
        const int64_t idx = specCount - avail + i;
        const int col = (int) (idx % kSpecCols);
        const int64_t p = specPos[(size_t) col];
        if (p < t0 || p > t1) continue;
        ++cnt;
        const float* row = &specData[(size_t) kind][(size_t) col * kDispBins];
        for (int k = 0; k < kDispBins; ++k)
        {
            acc[(size_t) k] += kind == 2 ? (double) row[k] : std::pow (10.0, (double) row[k] / 10.0);
            peakDb[(size_t) k] = std::max (peakDb[(size_t) k], row[k]);
        }
    }
    avgDb.assign ((size_t) kDispBins, kFloorDb);
    if (cnt == 0) { peakDb.assign ((size_t) kDispBins, kFloorDb); return; }
    for (int k = 0; k < kDispBins; ++k)
        avgDb[(size_t) k] = kind == 2 ? (float) (acc[(size_t) k] / cnt) : powToDb (acc[(size_t) k] / cnt);
}

void AnalysisCore::storeReference (int slot, int source, const juce::String& name)
{
    std::lock_guard<std::mutex> lk (mtx);
    if (slot < 0 || slot >= (int) refs->size() || lastSpec == nullptr || lastSpec->nbins == 0) return;
    const SpectrumSnapshot& s = *lastSpec;
    const std::vector<float>* src = &s.dbA;
    switch (source) { case 1: src = &s.dbB; break; case 2: src = &s.avgA; break; case 3: src = &s.avgB; break;
                      case 4: src = &s.dbDelta; break; case 5: src = &s.maxA; break; case 6: src = &s.maxB; break; default: break; }
    RefSlot r;
    r.valid = true; r.name = name.isEmpty() ? juce::String ("Ref ") + juce::String (slot + 1) : name;
    r.source = source; r.fs = s.fs;
    r.db.assign ((size_t) kDispBins, kFloorDb);
    resampleToLog (src->data(), s.nbins, s.binHz, s.fs, r.db.data());
    (*refs)[(size_t) slot] = r;
    publishLocked();
}

void AnalysisCore::clearReference (int slot)
{
    std::lock_guard<std::mutex> lk (mtx);
    if (slot < 0 || slot >= (int) refs->size()) return;
    (*refs)[(size_t) slot] = RefSlot{};
    publishLocked();
}

std::vector<RefSlot> AnalysisCore::getReferences() const
{
    std::lock_guard<std::mutex> lk (mtx);
    return *refs;
}

void AnalysisCore::setReferences (const std::vector<RefSlot>& r)
{
    std::lock_guard<std::mutex> lk (mtx);
    for (size_t i = 0; i < refs->size() && i < r.size(); ++i) (*refs)[i] = r[i];
    publishLocked();
}

void AnalysisCore::exportStreams (int64_t t0, int64_t t1, std::vector<float>& aL, std::vector<float>& aR, std::vector<float>& bL, std::vector<float>& bR)
{
    std::lock_guard<std::mutex> lk (mtx);
    aL.clear(); aR.clear(); bL.clear(); bR.clear();
    if (t1 < t0) std::swap (t0, t1);
    for (int64_t p = t0; p <= t1; ++p)
    {
        if (! rawValid (p)) continue;
        aL.push_back (rawAt (0, p)); aR.push_back (rawAt (1, p));
        bL.push_back (rawAt (2, p)); bR.push_back (rawAt (3, p));
    }
}

void AnalysisCore::exportDelta (int64_t t0, int64_t t1, bool aligned, std::vector<float>& left, std::vector<float>& right)
{
    std::lock_guard<std::mutex> lk (mtx);
    left.clear(); right.clear();
    if (t1 < t0) std::swap (t0, t1);
    const int off = alignOffset.load();
    const int dA = aligned ? std::max (off, 0) : 0, dB = aligned ? std::max (-off, 0) : 0;
    for (int64_t p = t0; p <= t1; ++p)
    {
        if (! rawValid (p) || ! rawValid (p - dA) || ! rawValid (p - dB)) continue;
        left.push_back (rawAt (2, p - dB) - rawAt (0, p - dA));
        right.push_back (rawAt (3, p - dB) - rawAt (1, p - dA));
    }
}
} // namespace chouan
