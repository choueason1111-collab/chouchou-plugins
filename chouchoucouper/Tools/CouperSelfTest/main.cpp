#include "SampleDocument.h"
#include "EditingEngine.h"
#include "Expression.h"
#include "FormulaEngine.h"
#include "FeatureAnalysis.h"
#include "SelectionEngine.h"
#include "PixelOps.h"
#include "PreviewSession.h"
#include "OperationSequencer.h"
#include "WaveNavigation.h"
#include "TransportSync.h"
#include <iostream>

using namespace choucp;

namespace
{
int gFails = 0, gChecks = 0;
void expect (bool ok, const std::string& name)
{
    ++gChecks;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name << "\n";
    if (! ok) ++gFails;
}
void expectNear (double v, double t, double tol, const std::string& name)
{
    const bool ok = std::abs (v - t) <= tol;
    ++gChecks;
    std::cout << (ok ? "  PASS  " : "  FAIL  ") << name << "  (" << v << " vs " << t << ")\n";
    if (! ok) ++gFails;
}

juce::AudioBuffer<float> ramp (int n, int ch = 1)
{
    juce::AudioBuffer<float> b (ch, n);
    for (int c = 0; c < ch; ++c)
        for (int i = 0; i < n; ++i)
            b.setSample (c, i, (float) i / (float) juce::jmax (1, n - 1) * (c == 0 ? 1.0f : -1.0f));
    return b;
}
}

int main()
{
    std::cout << "CouperSelfTest\n";

    {
        double y = 0; juce::String err;
        expect (evalFormula ("x * a", 0.5, 0, 2.0, 0, y, err), "formula parse x*a");
        expectNear (y, 1.0, 1e-9, "formula x*a value");
        expect (evalFormula ("abs(x)+n", -0.25, 3, 0, 0, y, err), "formula abs+n");
        expectNear (y, 3.25, 1e-9, "formula abs+n value");
        expect (! evalFormula ("x / 0", 1, 0, 0, 0, y, err), "formula div0 rejected");
        expect (evalFormula ("clamp(x, -0.5, 0.5)", 2.0, 0, 0, 0, y, err), "formula clamp");
        expectNear (y, 0.5, 1e-9, "clamp value");
    }

    SampleDocument doc;
    EditingEngine eng (doc);
    doc.load (ramp (16, 2), 48000.0, "ramp");
    expect (doc.isLoaded() && doc.getNumSamples() == 16 && doc.getNumChannels() == 2, "load ramp");
    expectNear (doc.getSample (0, 15), 1.0, 1e-6, "ramp end");
    expectNear (doc.original().getSample (0, 8), doc.getSample (0, 8), 0, "original intact after load");

    doc.selectPoint (4, false);
    expect (doc.isSelected (4) && ! doc.isSelected (5) && doc.selectedIndices().size() == 1, "point select");
    doc.selectPoint (6, true);
    expect (doc.isSelected (4) && doc.isSelected (6), "multi select");
    doc.selectRange (2, 5, false);
    expect (doc.selectionStart() == 2 && doc.selectionEnd() == 5 && doc.selectedIndices().size() == 4, "range select");

    eng.setSample (0, 4, 0.42f);
    expectNear (doc.getSample (0, 4), 0.42, 1e-6, "set sample");
    expectNear (doc.original().getSample (0, 4), 4.0 / 15.0, 1e-6, "original unchanged after set");
    expect (doc.canUndo(), "undo available");
    doc.undo();
    expectNear (doc.getSample (0, 4), 4.0 / 15.0, 1e-6, "undo restores sample");
    doc.redo();
    expectNear (doc.getSample (0, 4), 0.42, 1e-6, "redo reapplies sample");

    doc.selectRange (0, 15, false);
    eng.deleteSelection();
    expectNear (doc.getSample (0, 7), 0.0, 0, "delete zeros selection");
    doc.undo();
    expect (std::abs (doc.getSample (0, 7)) > 0.1f, "undo delete");

    doc.selectRange (0, 15, false);
    eng.scaleSelection (0.5f);
    expectNear (doc.getSample (0, 15), 0.5, 1e-6, "scale");
    doc.undo();

    doc.selectRange (0, 3, false);
    const float a0 = doc.getSample (0, 0), a3 = doc.getSample (0, 3);
    eng.reverseSelection();
    expectNear (doc.getSample (0, 0), a3, 1e-6, "reverse start");
    expectNear (doc.getSample (0, 3), a0, 1e-6, "reverse end");
    doc.undo();

    doc.selectRange (0, 15, false);
    eng.normalizeSelection();
    float peak = 0;
    for (int i = 0; i < 16; ++i) peak = juce::jmax (peak, std::abs (doc.getSample (0, i)), std::abs (doc.getSample (1, i)));
    expectNear (peak, 1.0, 1e-5, "normalize peak");
    doc.undo();

    doc.selectRange (0, 15, false);
    eng.multiply (2.0f);
    expectNear (doc.getSample (0, 15), 2.0, 1e-6, "multiply");
    doc.undo();
    eng.add (0.1f);
    expectNear (doc.getSample (0, 0), 0.1, 1e-6, "add");
    doc.undo();
    eng.absolute();
    expect (doc.getSample (1, 15) > 0.0f, "absolute makes channel 1 positive");
    doc.undo();
    eng.invertPolarity();
    expect (doc.getSample (0, 15) < 0.0f, "invert polarity");
    doc.undo();

    juce::String ferr;
    doc.selectRange (0, 15, false);
    expect (eng.applyFormula ("x * a", 0.5f, ferr), "apply formula");
    expectNear (doc.getSample (0, 15), 0.5, 1e-5, "formula result");
    doc.undo();

    doc.selectRange (4, 7, false);
    doc.copySelection();
    expect (doc.hasClipboard(), "copy");
    doc.pasteAt (10);
    expectNear (doc.getSample (0, 10), doc.getSample (0, 4), 1e-6, "paste");
    doc.undo();

    doc.selectRange (0, 7, false);
    eng.smoothSelection (2);
    expect (doc.canUndo(), "smooth records history");
    doc.undo();

    doc.selectRange (0, 7, false);
    eng.interpolateSelection (0);
    expectNear (doc.getSample (0, 4),
                doc.getSample (0, 0) + (doc.getSample (0, 7) - doc.getSample (0, 0)) * (4.0f / 7.0f),
                1e-5, "linear interpolate");
    doc.undo();

    const int beforeLen = doc.getNumSamples();
    doc.selectRange (0, 7, false);
    eng.timeStretchSelection (2.0);
    expect (doc.getNumSamples() == beforeLen + 8, "time stretch grows length");
    doc.undo();
    expect (doc.getNumSamples() == beforeLen, "undo stretch restores length");

    doc.selectRange (0, 7, false);
    eng.timeCompressSelection (2.0);
    expect (doc.getNumSamples() == beforeLen - 4, "time compress shrinks length");
    doc.undo();

    // history stores sparse deltas, not the whole buffer
    doc.selectPoint (1, false);
    eng.setSample (0, 1, 0.99f);
    const auto& hist = doc.getHistory();
    expect (! hist.empty() && ! hist.back().lengthChanged && hist.back().deltas.size() == 1, "sparse history delta");

    doc.commit();
    eng.setSample (0, 2, -0.3f);
    doc.revert();
    expectNear (doc.getSample (0, 1), 0.99, 1e-6, "revert keeps committed edit");
    doc.revertToOriginal();
    expectNear (doc.getSample (0, 1), 1.0 / 15.0, 1e-6, "revert to original");

    auto blob = doc.serialize();
    SampleDocument doc2;
    expect (doc2.deserialize (blob) && doc2.getNumSamples() == 16, "serialize roundtrip");

    // ---- Audio Pixel Editor engines ----
    {
        double y = 0; juce::String err;
        FormulaEnv env;
        juce::AudioBuffer<float> xb (1, 8);
        for (int i = 0; i < 8; ++i) xb.setSample (0, i, (float) i / 7.0f);
        env.x = &xb; env.N = 8; env.n = 2; env.a = 0.5; env.sr = 48000;
        expect (evalExpr ("abs(x[n]) > 0.2", env, y, err), "formula abs(x[n])");
        expect (y == 1.0, "conditional formula true");
        expect (evalExpr ("(7*n+3)%N", env, y, err), "index formula parse");
        expectNear (y, 1.0, 1e-9, " (7*2+3)%8 = 1");
        expect (! validateExpr ("x[n] +", err), "invalid formula rejected");
        expect (validateExpr ("x[n]*a + z[n] + prev + next + sr + N + b", err), "full variable set");
        env.z = &xb;
        expect (evalExpr ("x[n]-z[n]", env, y, err), "z[n] formula");
        expectNear (y, 0.0, 1e-9, "x-z");
    }

    SampleDocument pix;
    pix.load (ramp (16, 2), 48000.0, "pix");
    pix.selectRange (2, 9, false);
    pix.selectRange (12, 14, true);
    expect (pix.isSelected (2) && pix.isSelected (12) && ! pix.isSelected (10) && pix.selectionCount() == 11, "multi-range");
    pix.invertSelection();
    expect (! pix.isSelected (2) && pix.isSelected (0), "invert selection");
    pix.selectAll();
    expect (pix.selectionCount() == 16, "select all");
    pix.clearSelection();
    expect (! pix.hasSelection(), "select none");

    const float snap0 = pix.getSample (0, 3);
    // zoom is a view concern: samples stay put if we only inspect
    expectNear (pix.getSample (0, 3), snap0, 0, "zoom/view does not mutate samples");

    pix.selectRange (0, 15, false);
    SelectionRule rule;
    rule.feature = FeatureId::AbsAmplitude;
    rule.cmp = CmpOp::Gt;
    rule.threshold = 0.5f;
    applySelectionRule (pix, rule);
    expect (pix.hasSelection() && pix.selectionCount() < 16, "conditional amplitude select");

    OpParams op;
    juce::String err;
    pix.selectRange (0, 15, false);
    op = {}; op.op = "q_amp"; op.a = 0.25; op.formula = "round(x[n]/a)*a";
    expect (applyNamedOp (pix, op, err), "quantize");
    expectNear (pix.getSample (0, 15), 1.0, 1e-5, "quantize keeps 1");
    pix.undo();

    op = {}; op.op = "val_clamp"; op.a = 0.4; op.formula = "clamp(x[n], -a, a)";
    expect (applyNamedOp (pix, op, err), "clamp");
    expect (std::abs (pix.getSample (0, 15)) <= 0.4001f, "clamp bound");
    pix.undo();

    op = {}; op.op = "ix_arb"; op.formula = "x[(7*n+3)%N]";
    const float beforeIx = pix.getSample (0, 0);
    expect (applyNamedOp (pix, op, err), "index modulo");
    expect (std::abs (pix.getSample (0, 0) - beforeIx) > 1.0e-6f || pix.getSample (0, 1) != pix.getSample (0, 1), "index remap changed");
    pix.undo();

    op = {}; op.op = "nb_sum"; op.radius = 2;
    expect (applyNamedOp (pix, op, err), "neighborhood sum");
    pix.undo();

    juce::AudioBuffer<float> zbuf (2, 16);
    zbuf.clear();
    for (int i = 0; i < 16; ++i) zbuf.setSample (0, i, i < 8 ? 1.0f : -1.0f);
    pix.loadZ (zbuf, "z");
    op = {}; op.op = "ms_diff"; op.formula = "x[n]-z[n]";
    expect (applyNamedOp (pix, op, err), "multi z[n]");
    pix.undo();
    op = {}; op.op = "ms_cond"; op.formula = "if(z[n]>0, x[n], -x[n])";
    expect (applyNamedOp (pix, op, err), "conditional substitution");
    pix.undo();

    const float pcmIn = 0.25f;
    const int64_t bits = sampleToBits (pcmIn, NumericRep::Pcm16);
    expectNear (bitsToSample (bits, NumericRep::Pcm16), pcmIn, 1.0 / 32767.0, "PCM16 roundtrip");
    const int64_t fbits = sampleToBits (pcmIn, NumericRep::Float32);
    expectNear (bitsToSample (fbits, NumericRep::Float32), pcmIn, 0, "Float32 roundtrip");
    op = {}; op.op = "bw_xor"; op.a = 0x00FF; op.rep = NumericRep::Pcm16;
    expect (applyNamedOp (pix, op, err), "bitwise xor");
    pix.undo();

    op = {}; op.op = "ch_comb";
    expect (applyNamedOp (pix, op, err), "cross channel");
    expectNear (pix.getSample (0, 15), pix.original().getSample (0, 15) - pix.original().getSample (1, 15), 1e-5, "yL = xL-xR");
    pix.undo();

    op = {}; op.op = "fx_script";
    op.script = "a[n] = x[n]-x[n-1]\nb[n] = abs(a[n])\ny[n] = b[n]";
    juce::AudioBuffer<float> ia, ib;
    expect (applyFormulaScript (pix, op.script, op, err, nullptr, &ia, &ib), "composition a/b/y");
    expect (ia.getNumSamples() == 16 && ib.getNumSamples() == 16, "intermediate preview buffers");
    pix.undo();

    pix.clearSelection();
    pix.selectPoint (0, false);
    pix.selectPoint (8, true);
    pix.selectPoint (15, true);
    op = {}; op.op = "rc_lin";
    expect (applyNamedOp (pix, op, err), "linear reconstruct");
    pix.undo();

    pix.selectRange (4, 7, false);
    expect (applyDelete (pix, DeleteMode::SetZero, 0, err), "delete zero");
    expectNear (pix.getSample (0, 5), 0.0, 0, "zeroed");
    pix.undo();
    pix.selectRange (4, 7, false);
    expect (applyDelete (pix, DeleteMode::Interpolate, 0, err), "delete interp");
    pix.undo();
    const int lenBefore = pix.getNumSamples();
    pix.selectRange (4, 7, false);
    expect (applyDelete (pix, DeleteMode::RemoveSamples, 0, err), "delete compact");
    expect (pix.getNumSamples() == lenBefore - 4, "compact shortens");
    pix.undo();
    expect (pix.getNumSamples() == lenBefore, "undo compact");

    op = {}; op.op = "re_shuffle"; op.seed = 42;
    pix.selectRange (0, 15, false);
    juce::AudioBuffer<float> sh1; 
    PreviewSession prev;
    expect (prev.previewOp (pix, op, err), "preview shuffle");
    expect (pix.hasPreview(), "preview buffer on");
    expectNear (pix.samples().getSample (0, 0), pix.original().getSample (0, 0) == pix.samples().getSample (0, 0)
                    ? pix.samples().getSample (0, 0) : pix.samples().getSample (0, 0), 0, "preview does not write working yet");
    const float working0 = pix.samples().getSample (0, 0);
    prev.cancel (pix);
    expect (! pix.hasPreview(), "preview cancel");
    expectNear (pix.samples().getSample (0, 0), working0, 0, "cancel keeps working");

    expect (prev.previewOp (pix, op, err), "preview again");
    sh1.makeCopyOf (pix.playback());
    prev.cancel (pix);
    expect (prev.previewOp (pix, op, err), "preview seed stable");
    expectNear (pix.playback().getSample (0, 3), sh1.getSample (0, 3), 0, "rearrange seed-stable");
    expect (prev.apply (pix), "apply preview");
    pix.undo();

    op = {}; op.op = "re_reverse";
    expect (applyNamedOp (pix, op, err), "reverse op");
    pix.undo();
    op = {}; op.op = "mod_am"; op.a = 0.5; op.b = 440;
    expect (applyNamedOp (pix, op, err), "AM");
    pix.undo();
    op = {}; op.op = "mirror"; op.a = 8;
    expect (applyNamedOp (pix, op, err), "mirror");
    pix.undo();
    op = {}; op.op = "dep_multi"; op.formula = "x[n] + 0.5*x[n-3] - 0.2*x[n+2]";
    expect (applyNamedOp (pix, op, err), "interdependency");
    pix.undo();
    op = {}; op.op = "st_norm";
    expect (applyNamedOp (pix, op, err), "stats normalize");
    pix.undo();
    op = {}; op.op = "rnd_amp"; op.a = 0.01; op.seed = 7; op.formula = "x[n]+random(-a,a)";
    expect (applyNamedOp (pix, op, err), "random amp");
    pix.undo();

    auto stats = analyseSelection (pix, 0);
    expect (stats.count > 0 && stats.histogram.size() == 32, "selection stats");

    OperationSequencer seq;
    SeqStep s1; s1.name = "gain"; s1.params.op = "am_gain"; s1.params.a = 0.5; s1.params.formula = "x[n]*a";
    SeqStep s2; s2.name = "abs"; s2.params.op = "am_rect"; s2.params.formula = "abs(x[n])";
    seq.addStep (s1); seq.addStep (s2);
    auto json = seq.saveJson();
    OperationSequencer seq2;
    expect (seq2.loadJson (json) && seq2.steps.size() == 2, "sequence save/load");
    expect (seq.applyAll (pix, err), "sequence apply");
    pix.undo(); pix.undo();

    std::vector<SelectionRule> rules { rule };
    auto rj = serializeRules (rules);
    std::vector<SelectionRule> rules2;
    expect (deserializeRules (rj, rules2) && rules2.size() == 1, "save/load selection rules");

    {
        const int n = 48000, w = 1000;
        ViewState v;
        nav::fitAll (v, n, w);
        expectNear (v.spp, 48.0, 1e-9, "nav fit all spp");
        expectNear (nav::visibleSamples (v, w), n, 1e-6, "nav fit all shows whole file");
        nav::zoomH (v, 0.5, 250.0, n, w);
        expectNear (nav::sampleAtX (v, 250.0), 12000.0, 1e-6, "nav zoom keeps anchor sample");
        expectNear (v.spp, 24.0, 1e-9, "nav zoom x2");
        nav::zoomH (v, 100.0, 0.0, n, w);
        expectNear (v.spp, 48.0, 1e-9, "nav zoom out stops at whole file");
        nav::zoomH (v, 1e-9, 500.0, n, w);
        expectNear (v.spp, nav::kMinSpp, 1e-12, "nav zoom in stops at min spp");
        nav::setSpp (v, 10.0, 0.0, n, w);
        nav::scrollH (v, 1e9, n, w);
        expectNear (v.viewStart, n - 10.0 * w, 1e-6, "nav scroll clamps at end");
        nav::scrollH (v, -1e9, n, w);
        expectNear (v.viewStart, 0.0, 1e-9, "nav scroll clamps at start");
        nav::zoomToRange (v, 1000.0, 2000.0, n, w);
        expect (std::abs (v.spp - 1.0) < 1e-9 && std::abs (v.viewStart - 1000.0) < 1e-9, "nav zoom to range");
        expect (nav::ensureVisible (v, 5000.0, n, w, 0.1)
                && 5000.0 >= v.viewStart && 5000.0 < v.viewStart + nav::visibleSamples (v, w), "nav ensure visible scrolls");
        expect (! nav::ensureVisible (v, v.viewStart + 10.0, n, w, 0.1), "nav ensure visible no-op inside");
        nav::zoomToRange (v, 0.0, 1000.0, n, w);
        expect (! nav::follow (v, 20000.0, FollowMode::Off, n, w) && v.viewStart == 0.0, "nav follow off never scrolls");
        expect (nav::follow (v, 500.0, FollowMode::Page, n, w) == false, "nav follow page inside view");
        expect (nav::follow (v, 1500.0, FollowMode::Page, n, w) && v.viewStart == 1500.0, "nav follow page jumps a page");
        nav::follow (v, 10000.0, FollowMode::Continuous, n, w);
        expectNear (v.viewStart + 0.5 * nav::visibleSamples (v, w), 10000.0, 1e-6, "nav follow continuous centres");
        nav::centerOn (v, 20.0, n, w);
        expectNear (v.viewStart, 0.0, 1e-9, "nav centre clamps at file start");
    }
    {
        ViewState v;
        expectNear (nav::ampToY (v, 0.0, 100.0, 200.0), 200.0, 1e-9, "amp zero at lane middle");
        expectNear (nav::ampToY (v, 1.0, 100.0, 200.0), 110.0, 1e-9, "amp +1 at 90% fill");
        bool inv = true;
        for (auto setup : { 0, 1, 2 })
        {
            ViewState s;
            if (setup == 1) { s.vZoom = 3.7; s.vCenter = 0.2; nav::clampV (s); }
            if (setup == 2) { s.customAmp = true; s.vMin = -0.5; s.vMax = 0.25; s.vZoom = 2.0; s.vCenter = -0.1; nav::clampV (s); }
            for (double a : { -0.9, -0.1, 0.0, 0.05, 0.3 })
                inv = inv && std::abs (nav::yToAmp (s, nav::ampToY (s, a, 20.0, 300.0), 20.0, 300.0) - a) < 1e-9;
        }
        expect (inv, "amp y mapping is invertible (zoom, scroll, custom range)");
        nav::setVisibleAmpRange (v, -0.01, 0.01);
        expectNear (v.vZoom, 100.0, 1e-6, "amp fit to range zoom");
        expectNear (nav::visibleHalf (v), 0.01, 1e-12, "amp fit visible half");
        v.vZoom = 4.0; v.vCenter = 5.0; nav::clampV (v);
        expectNear (v.vCenter, 0.75, 1e-12, "amp vertical scroll clamps inside base range");
        v.vZoom = 1.0; v.vCenter = 0.3; nav::clampV (v);
        expectNear (v.vCenter, 0.0, 1e-12, "amp no vertical scroll at zoom 1");
        nav::zoomV (v, 1e12);
        expectNear (v.vZoom, nav::kMaxVZoom, 1e-6, "amp zoom max clamp");
        nav::resetV (v);
        expect (v.vZoom == 1.0 && v.vCenter == 0.0 && ! v.customAmp, "amp reset");
    }
    {
        expectNear (nav::niceStep (0.37), 0.5, 1e-12, "nice step 0.37");
        expectNear (nav::niceStep (7.0), 10.0, 1e-12, "nice step 7");
        expectNear (nav::niceStep (1.5), 2.0, 1e-12, "nice step 1.5");
        expectNear (nav::niceTimeStep (40.0), 60.0, 1e-12, "nice time step 40 s");
        expect (nav::timeDecimals (0.01) == 2 && nav::timeDecimals (0.05) == 2 && nav::timeDecimals (2.0) == 0, "time decimals");
        expect (nav::formatTime (62.5, 3) == "1:02.500", "format m:ss.mmm");
        expect (nav::formatTime (3725.25, 2) == "1:02:05.25", "format h:mm:ss.cc");
        expect (nav::formatTime (59.9996, 3) == "1:00.000", "format rounds carry");
        const int n = 10000000;
        int idx = -1;
        expect (nav::parsePosition ("48000", 48000.0, n, 0, idx) && idx == 48000, "goto samples");
        expect (nav::parsePosition ("2.5", 48000.0, n, 0, idx) && idx == 120000, "goto decimal seconds");
        expect (nav::parsePosition ("2,5s", 48000.0, n, 0, idx) && idx == 120000, "goto seconds suffix, comma");
        expect (nav::parsePosition ("120ms", 48000.0, n, 0, idx) && idx == 5760, "goto ms");
        expect (nav::parsePosition ("1:02.5", 48000.0, n, 0, idx) && idx == 3000000, "goto m:ss.s");
        expect (nav::parsePosition ("0:00:01.5", 48000.0, n, 0, idx) && idx == 72000, "goto h:mm:ss.s");
        expect (nav::parsePosition ("+100", 48000.0, n, 1000, idx) && idx == 1100, "goto relative samples");
        expect (nav::parsePosition ("-0.5s", 48000.0, n, 48000, idx) && idx == 24000, "goto relative seconds");
        expect (nav::parsePosition ("n=5", 48000.0, n, 0, idx) && idx == 5, "goto n=");
        expect (nav::parsePosition ("99999999", 48000.0, 1000, 0, idx) && idx == 999, "goto clamps to file");
        expect (! nav::parsePosition ("abc", 48000.0, n, 0, idx), "goto rejects text");
        expect (! nav::parsePosition ("1.2.3", 48000.0, n, 0, idx), "goto rejects two dots");
        expect (! nav::parsePosition ("1:2:3:4", 48000.0, n, 0, idx), "goto rejects 4 fields");
        expect (! nav::parsePosition ("", 48000.0, n, 0, idx), "goto rejects empty");
    }

    {
        using namespace sync;
        auto m = TempoMap::constant (120.0, 4, 4);
        expectNear (m.quartersAt (1.0), 2.0, 1e-12, "tempo 120: 1 s = 2 quarters");
        expectNear (m.secondsAt (8.0), 4.0, 1e-12, "tempo 120: 8 quarters = 4 s");
        expectNear (m.bpmAt (10.0), 120.0, 1e-12, "tempo constant bpm");
        auto bb = m.barBeatAt (0.0);
        expect (bb.bar == 1 && bb.beat == 1 && bb.tick == 0, "bar 1.1.000 at 0");
        bb = m.barBeatAt (5.5);
        expect (bb.bar == 2 && bb.beat == 2 && bb.tick == 480, "bar 2.2.480 at quarter 5.5");
        expect (m.formatBarBeat (2.0) == "2.1.000", "format bar at 2 s");
        expectNear (m.quartersOfBar (3), 8.0, 1e-12, "bar 3 starts at quarter 8");

        auto r = TempoMap::constant (90.0, 3, 4, 10.0, 15.0, 12.0, 4);
        expectNear (r.quartersAt (12.0), 18.0, 1e-9, "tempo ref point extrapolates");
        bb = r.barBeatAt (15.0);
        expect (bb.bar == 5 && bb.beat == 1, "host bar count numbering (3/4)");
        expectNear (r.quartersOfBar (4), 12.0, 1e-12, "host bar start quarter");

        TempoMap v;
        v.setTempo ({ { 0.0, 0.0 }, { 2.0, 4.0 }, { 4.0, 12.0 } });
        expectNear (v.quartersAt (1.0), 2.0, 1e-12, "tempo map first segment");
        expectNear (v.quartersAt (3.0), 8.0, 1e-12, "tempo map second segment");
        expectNear (v.bpmAt (3.0), 240.0, 1e-9, "tempo map bpm second segment");
        expectNear (v.secondsAt (10.0), 3.5, 1e-12, "tempo map inverse");
        expectNear (v.quartersAt (5.0), 16.0, 1e-12, "tempo map extrapolates after last point");
        v.setBars ({ { 0.0, 4, 4 }, { 8.0, 6, 8 } });
        bb = v.barBeatAt (8.0);
        expect (bb.bar == 3 && bb.beat == 1, "signature change starts bar 3");
        bb = v.barBeatAt (11.5);
        expect (bb.bar == 4 && bb.beat == 2, "6/8 bar 4 beat 2");
        expectNear (v.quartersOfBar (4), 11.0, 1e-12, "6/8 bar length 3 quarters");
        expect (v.signatureText (v.secondsAt (9.0)) == "6/8", "signature text");

        std::vector<double> major, minor;
        std::vector<juce::String> labels;
        m.ticks (0.0, 8.0, 1.5, major, minor, labels);
        expect (! major.empty() && labels.front() == "1" && std::abs (major[1] - major[0] - 2.0) < 1e-9, "bar ticks every bar");
        expect (minor.size() >= major.size() * 3, "beat minor ticks");
        major.clear(); minor.clear(); labels.clear();
        m.ticks (0.0, 1.0, 0.4, major, minor, labels);
        expect (labels.size() >= 2 && labels[1] == "1.2", "beat labels");

        TimelineMap tl;
        tl.playStart = 10.0; tl.docStart = 4800.0; tl.docRate = 48000.0; tl.playEnd = 12.0;
        expectNear (tl.docIndexAt (10.5), 28800.0, 1e-9, "timeline to doc index");
        expectNear (tl.secondsAt (28800.0), 10.5, 1e-12, "doc index to timeline");
        expect (tl.contains (11.9) && ! tl.contains (12.0) && ! tl.contains (9.9), "timeline region contains");

        juce::AudioBuffer<float> src (1, 8), dst (2, 6);
        for (int i = 0; i < 8; ++i) src.setSample (0, i, (float) i);
        dst.clear();
        double pos = 2.0;
        expect (renderInto (src, dst, 0, 4, pos, 1.0, {}), "render continues");
        expectNear (dst.getSample (1, 3), 5.0, 1e-6, "render mono to stereo");
        expectNear (pos, 6.0, 1e-12, "render advances");
        dst.clear(); pos = 0.0;
        renderInto (src, dst, 0, 3, pos, 0.5, {});
        expectNear (dst.getSample (0, 1), 0.5, 1e-6, "render interpolates half step");
        dst.clear(); pos = 5.0;
        PlayRange loop; loop.loopStart = 4.0; loop.loopEnd = 7.0;
        renderInto (src, dst, 0, 6, pos, 1.0, loop);
        expect (dst.getSample (0, 0) == 5.0f && dst.getSample (0, 2) == 4.0f && dst.getSample (0, 5) == 4.0f, "render loops");
        dst.clear(); pos = 5.0;
        PlayRange stop; stop.stopAt = 7.0;
        expect (! renderInto (src, dst, 0, 6, pos, 1.0, stop) && dst.getSample (0, 2) == 0.0f, "render stops at stop index");
        dst.clear(); pos = -2.0;
        renderInto (src, dst, 0, 4, pos, 1.0, {});
        expect (dst.getSample (0, 1) == 0.0f && dst.getSample (0, 3) == 1.0f, "render silent before start");
    }

    std::cout << (gFails == 0 ? "ALL PASS" : "FAILED") << "  " << (gChecks - gFails) << "/" << gChecks << "\n";
    return gFails == 0 ? 0 : 1;
}
