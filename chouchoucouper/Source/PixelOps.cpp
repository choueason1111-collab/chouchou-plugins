#include "PixelOps.h"
#include "FeatureAnalysis.h"
#include "EditingEngine.h"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

namespace choucp
{
const std::vector<OpInfo>& opCatalog()
{
    static const std::vector<OpInfo> cat = {
        { "sel_amp_gt", "Select", "Amplitude > threshold", "abs(x[n]) > a" },
        { "sel_amp_lt", "Select", "Amplitude < threshold", "abs(x[n]) < a" },
        { "sel_var", "Select", "Variations", "abs(x[n]-x[n-1]) > a" },
        { "sel_peaks", "Select", "Peaks", "" },
        { "sel_silence", "Select", "Silence", "rms(x, a) < b" },
        { "sel_slice", "Select", "Slice by threshold", "" },
        { "sel_rms", "Select", "RMS", "rms(x, a) > b" },
        { "sel_peak", "Select", "Peak feature", "" },
        { "sel_crest", "Select", "Crest factor", "" },
        { "sel_attack", "Select", "Attack", "" },
        { "sel_decay", "Select", "Decay", "" },
        { "sel_transient", "Select", "Transient detection", "" },
        { "sel_dyn", "Select", "Dynamic range", "" },
        { "sel_zcr", "Select", "Zero-crossing rate", "" },
        { "sel_slope", "Select", "Slope", "abs(x[n]-x[n-1]) > a" },
        { "sel_freq", "Select", "Frequency content", "" },
        { "sel_centroid", "Select", "Spectral centroid", "" },
        { "sel_flux", "Select", "Spectral flux", "" },
        { "sel_period", "Select", "Periodicity", "" },
        { "sel_corr", "Select", "Correlation L/R", "" },
        { "sel_formula", "Select", "Formula selection", "abs(x[n]) > 0.5" },
        { "sel_and", "Select", "AND with previous", "abs(x[n]) > a" },
        { "sel_or", "Select", "OR with previous", "abs(x[n]) > a" },
        { "sel_not", "Select", "NOT formula", "abs(x[n]) > a" },
        { "sel_between", "Select", "Between", "between(x[n], a, b)" },
        { "sel_notbetween", "Select", "Not between", "!between(x[n], a, b)" },
        { "sel_entropy", "Select", "Entropy-based selection", "" },
        { "sel_rule", "Select", "RMS + centroid + ZCR", "rms(x,512) > a and centroid(x,512) > b and zcr(x,512) > 0.05" },

        { "re_reverse", "Rearrange", "Reverse", "x[N-1-n]" },
        { "re_shuffle", "Rearrange", "Shuffle", "x[permutation(n)]" },
        { "re_rotate", "Rearrange", "Rotate", "x[(n+a)%N]" },
        { "re_swap", "Rearrange", "Swap halves", "" },
        { "re_interleave", "Rearrange", "Interleave", "" },
        { "re_sort", "Rearrange", "Sort", "" },
        { "re_repeat", "Rearrange", "Repeat", "" },
        { "re_compact", "Rearrange", "Delete / Compact", "" },
        { "re_randperm", "Rearrange", "Random permutation", "x[permutation(n)]" },
        { "re_amp_asc", "Rearrange", "Amplitude sort ascending", "" },
        { "re_amp_desc", "Rearrange", "Amplitude sort descending", "" },
        { "re_alt", "Rearrange", "Alternating order", "" },
        { "re_prob", "Rearrange", "Probability shuffle", "" },
        { "re_pattern", "Rearrange", "Pattern-based", "" },
        { "re_periodic", "Rearrange", "Periodic rearrangement", "x[(n*a)%N]" },
        { "re_feat_rms", "Rearrange", "Feature sort RMS", "rms(region)" },
        { "re_feat_peak", "Rearrange", "Feature sort Peak", "" },
        { "re_feat_cent", "Rearrange", "Feature sort Centroid", "" },
        { "re_feat_flux", "Rearrange", "Feature sort Flux", "" },
        { "re_feat_zcr", "Rearrange", "Feature sort ZCR", "" },
        { "re_feat_freq", "Rearrange", "Feature sort Frequency", "" },
        { "re_feat_dyn", "Rearrange", "Feature sort Dynamic range", "" },
        { "re_feat_per", "Rearrange", "Feature sort Periodicity", "" },
        { "re_feat_score", "Rearrange", "Score RMS * Centroid", "rms(region)*centroid(region)" },

        { "am_gain", "Amplitude", "Amplification", "x[n]*a" },
        { "am_atten", "Amplitude", "Attenuation", "x[n]*a" },
        { "am_comp", "Amplitude", "Compression", "sign(x[n])*pow(abs(x[n]), a)" },
        { "am_dist", "Amplitude", "Distortion", "tanh(x[n]*a)" },
        { "am_rect", "Amplitude", "Rectification", "abs(x[n])" },
        { "am_nl", "Amplitude", "Non-linear", "x[n]*x[n]*sign(x[n])" },
        { "tm_stretch", "Time", "Time stretch", "" },
        { "tm_compress", "Time", "Time compression", "" },
        { "tm_delay", "Time", "Delay", "x[n-a]" },
        { "tm_redistrib", "Time", "Redistribution", "" },
        { "tm_nl", "Time", "Non-linear remap", "x[pow(n/N, a)*N]" },
        { "q_amp", "Quantize", "Amplitude quantization", "round(x[n]/a)*a" },
        { "q_time", "Quantize", "Temporal quantization", "" },
        { "q_levels", "Quantize", "Level reduction", "round(x[n]*a)/a" },
        { "q_grid", "Quantize", "Custom grid", "round(x[n]/a)*a" },
        { "rnd_amp", "Random", "Amplitude randomization", "x[n]+random(-a,a)" },
        { "rnd_jitter", "Random", "Temporal jitter", "" },
        { "rnd_perm", "Random", "Permutation", "x[permutation(n)]" },
        { "rnd_prob", "Random", "Probability", "if(random(n)>b, x[n]+random(-a,a), x[n])" },
        { "mod_am", "Modulate", "AM", "x[n]*(1+a*sin(2*pi*b*n/sr))" },
        { "mod_fm", "Modulate", "FM", "x[n+a*sin(2*pi*b*n/sr)]" },
        { "mod_ring", "Modulate", "Ring", "x[n]*sin(2*pi*b*n/sr)" },
        { "mod_per", "Modulate", "Periodic", "x[n]*sin(a*n)" },
        { "mod_aper", "Modulate", "Non-periodic", "x[n]*sin(a*n*n/N)" },
        { "mirror", "Map", "Mirroring", "x[2*a-n]" },
        { "math_sin", "Map", "Sine map", "sin(x[n]*a)" },
        { "math_exp", "Map", "Exp map", "sign(x[n])*(exp(abs(x[n])*a)-1)" },
        { "math_log", "Map", "Log map", "sign(x[n])*log(1+abs(x[n])*a)" },
        { "math_chaos", "Map", "Chaotic map", "sin(a*x[n]*(1-x[n]))" },
        { "math_combo", "Map", "Combination", "tanh(a*x[n]+b*sin(n))" },

        { "val_paint", "Value", "Sample painting", "" },
        { "val_replace", "Value", "Value replacement", "" },
        { "val_multi", "Value", "Multi-point edit", "" },
        { "val_quant", "Value", "Sample quantization", "round(x[n]*32)/32" },
        { "val_clamp", "Value", "Value clamping", "clamp(x[n], -a, a)" },
        { "val_arith", "Value", "Sample arithmetic", "x[n]+a" },
        { "val_bits", "Value", "Bit-level inspect / mask", "bitwise_mask(x[n], a)" },
        { "val_dist", "Value", "Value distribution mapping", "" },

        { "ix_arb", "Index", "Arbitrary index mapping", "x[(7*n+3)%N]" },
        { "ix_mod", "Index", "Modular indexing", "x[(n*a)%N]" },
        { "ix_prime", "Index", "Prime-based rearrangement", "" },
        { "ix_perm", "Index", "Index permutation", "x[permutation(n)]" },
        { "ix_noncontig", "Index", "Non-contiguous sampling", "x[(n*a)%N]" },
        { "ix_collision", "Index", "Index collision", "x[n]+x[(n+a)%N]" },
        { "ix_sparse", "Index", "Sparse index mapping", "" },
        { "ix_recursive", "Index", "Recursive index mapping", "" },

        { "nb_sum", "Neighbor", "Neighborhood sum", "(x[n-2]+x[n-1]+x[n]+x[n+1]+x[n+2])/5" },
        { "nb_diff", "Neighbor", "Neighborhood difference", "x[n]-x[n-1]" },
        { "nb_var", "Neighbor", "Local variance", "" },
        { "nb_median", "Neighbor", "Local median", "" },
        { "nb_corr", "Neighbor", "Local correlation", "" },
        { "nb_deriv", "Neighbor", "Derivative", "x[n]-x[n-1]" },
        { "nb_integ", "Neighbor", "Integral", "" },
        { "nb_rec", "Neighbor", "Recursive filtering", "a*x[n]+(1-a)*prev" },

        { "st_hist", "Stats", "Histogram mapping", "" },
        { "st_prob", "Stats", "Probability distribution", "" },
        { "st_rank", "Stats", "Rank-based mapping", "" },
        { "st_norm", "Stats", "Statistical normalization", "" },
        { "st_entropy", "Stats", "Entropy mapping", "" },
        { "st_corr", "Stats", "Correlation-based mapping", "" },
        { "st_match", "Stats", "Distribution matching", "" },

        { "ms_cmp", "Multi", "Sample-wise comparison", "if(x[n]>z[n], x[n], z[n])" },
        { "ms_diff", "Multi", "Difference matrix", "x[n]-z[n]" },
        { "ms_logic", "Multi", "Logical operations", "if(z[n]>0, 1, 0)" },
        { "ms_index", "Multi", "Cross-signal indexing", "x[round((z[n]+1)*0.5*(N-1))]" },
        { "ms_cond", "Multi", "Conditional substitution", "if(z[n]>0, x[n], -x[n])" },
        { "ms_comb", "Multi", "Mathematical combination", "a*x[n]+b*z[n]" },

        { "bw_and", "Bitwise", "AND", "bitwise_and(x[n], a)" },
        { "bw_or", "Bitwise", "OR", "bitwise_or(x[n], a)" },
        { "bw_xor", "Bitwise", "XOR", "bitwise_xor(x[n], a)" },
        { "bw_not", "Bitwise", "NOT", "bitwise_not(x[n])" },
        { "bw_shift", "Bitwise", "Shift", "bitwise_shift(x[n], a)" },
        { "bw_mask", "Bitwise", "Mask", "bitwise_mask(x[n], a)" },
        { "bw_rot", "Bitwise", "Rotation", "bitwise_rot(x[n], a)" },
        { "bw_pattern", "Bitwise", "Binary pattern replacement", "" },

        { "dep_prev", "Depend", "Previous sample", "x[n]+a*x[n-1]" },
        { "dep_future", "Depend", "Future sample", "x[n]+a*x[n+1]" },
        { "dep_multi", "Depend", "Multiple reference", "x[n]+0.5*x[n-3]-0.2*x[n+2]" },
        { "dep_rec", "Depend", "Recursive", "x[n]+a*prev" },
        { "dep_graph", "Depend", "Custom dependency graph", "x[n]+a*x[n-b]-0.2*x[n+b]" },
        { "dep_offset", "Depend", "Variable offset", "x[n+a]" },

        { "rc_lin", "Reconstruct", "Linear reconstruction", "interpolate(n)" },
        { "rc_poly", "Reconstruct", "Polynomial reconstruction", "" },
        { "rc_spline", "Reconstruct", "Spline reconstruction", "" },
        { "rc_fourier", "Reconstruct", "Fourier reconstruction", "" },
        { "rc_custom", "Reconstruct", "Custom interpolation", "interpolate(n)" },
        { "rc_points", "Reconstruct", "From selected points", "" },

        { "ch_cmp", "Channel", "L/R comparison", "if(xL[n]>xR[n], xL[n], xR[n])" },
        { "ch_ms", "Channel", "Mid/Side mapping", "" },
        { "ch_idx", "Channel", "Inter-channel index mapping", "" },
        { "ch_cond", "Channel", "Channel-dependent edit", "if(xR[n]>0, xL[n], -xL[n])" },
        { "ch_corr", "Channel", "Cross-channel correlation", "" },
        { "ch_indep", "Channel", "Independent channel formula", "" },
        { "ch_comb", "Channel", "Channel combination", "xL[n]-xR[n]" },

        { "fx_script", "Formula", "Formula composition a/b/y", "" },
        { "fx_custom", "Formula", "Custom formula", "x[n]*a" },
        { "fx_amp", "Formula", "Amplitude mapping model", "x[n]*a" },
        { "fx_index", "Formula", "Index mapping model", "x[(n*a)%N]" },
        { "fx_time", "Formula", "Time mapping model", "x[n-a]" },
        { "fx_nb", "Formula", "Neighborhood model", "(x[n-1]+x[n]+x[n+1])/3" },
    };
    return cat;
}

static uint32_t rngU (int seed, int n)
{
    uint32_t x = (uint32_t) seed * 747796405u + (uint32_t) n * 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    return (x >> 22u) ^ x;
}

int nearestZeroCrossing (const SampleDocument& doc, int index, int channel)
{
    if (! doc.isLoaded()) return index;
    const int n = doc.getNumSamples();
    index = juce::jlimit (0, n - 1, index);
    int best = index, bestD = n;
    for (int i = juce::jmax (1, index - 2048); i < juce::jmin (n, index + 2048); ++i)
    {
        const float a = doc.getSample (channel, i - 1);
        const float b = doc.getSample (channel, i);
        if ((a >= 0.0f) != (b >= 0.0f))
        {
            const int d = std::abs (i - index);
            if (d < bestD) { bestD = d; best = i; }
        }
    }
    return best;
}

void applyCrossfade (juce::AudioBuffer<float>& buf, int start, int end, int fade)
{
    fade = juce::jmax (1, fade);
    start = juce::jlimit (0, buf.getNumSamples() - 1, start);
    end = juce::jlimit (0, buf.getNumSamples() - 1, end);
    for (int c = 0; c < buf.getNumChannels(); ++c)
        for (int k = 0; k < fade; ++k)
        {
            const float t = (float) k / (float) fade;
            const int i0 = start + k;
            const int i1 = end - fade + 1 + k;
            if (i0 >= 0 && i0 < buf.getNumSamples())
                buf.setSample (c, i0, buf.getSample (c, i0) * t);
            if (i1 >= 0 && i1 < buf.getNumSamples())
                buf.setSample (c, i1, buf.getSample (c, i1) * (1.0f - t) + (i0 < buf.getNumSamples() ? buf.getSample (c, i0) * t : 0.0f));
        }
}

juce::String inspectBits (float sample, NumericRep rep)
{
    const int64_t bits = sampleToBits (sample, rep);
    juce::String s;
    const int width = rep == NumericRep::Pcm16 ? 16 : (rep == NumericRep::Pcm24 ? 24 : (rep == NumericRep::Float64 ? 64 : 32));
    for (int i = width - 1; i >= 0; --i)
        s << (((bits >> i) & 1) ? "1" : "0");
    return s + "  " + juce::String (bits);
}

static std::vector<int> targetIndices (const SampleDocument& doc)
{
    auto idx = doc.selectedIndices();
    if (idx.empty())
        for (int i = 0; i < doc.getNumSamples(); ++i) idx.push_back (i);
    return idx;
}

static int wrapIndex (int i, int n, BoundaryMode b)
{
    if (n <= 0) return 0;
    if (i >= 0 && i < n) return i;
    if (b == BoundaryMode::Zero) return -1;
    if (b == BoundaryMode::Wrap) { i %= n; if (i < 0) i += n; return i; }
    return juce::jlimit (0, n - 1, i);
}

static float readX (const juce::AudioBuffer<float>& buf, int c, int i, BoundaryMode b)
{
    const int j = wrapIndex (i, buf.getNumSamples(), b);
    if (j < 0) return 0.0f;
    return buf.getSample (juce::jlimit (0, buf.getNumChannels() - 1, c), j);
}

static void writeDest (SampleDocument& doc, const juce::AudioBuffer<float>& out, juce::AudioBuffer<float>* dest, const juce::String& name)
{
    if (dest != nullptr) dest->makeCopyOf (out);
    else doc.replaceWorking (name, out);
}

static FormulaEnv makeEnv (const SampleDocument& doc, const OpParams& p, const juce::AudioBuffer<float>& src)
{
    FormulaEnv env;
    env.x = &src;
    env.z = doc.hasZ() ? &doc.z() : nullptr;
    env.N = src.getNumSamples();
    env.sr = doc.getSampleRate();
    env.a = p.a;
    env.b = p.b;
    env.seed = p.seed;
    env.boundary = p.boundary;
    env.rep = p.rep;
    return env;
}

static bool evalAt (const juce::String& formula, FormulaEnv& env, double& y, juce::String& error)
{
    return evalExpr (formula, env, y, error);
}

static bool applyFormulaTo (SampleDocument& doc, const OpParams& p, const juce::String& formula,
                            juce::String& error, juce::AudioBuffer<float>* dest)
{
    const auto& src = dest != nullptr ? *dest : doc.samples();
    juce::AudioBuffer<float> in; in.makeCopyOf (src);
    juce::AudioBuffer<float> out; out.makeCopyOf (in);
    auto idx = targetIndices (doc);
    FormulaEnv env = makeEnv (doc, p, in);
    env.yBuf = &in;
    const int c0 = p.stereoLink || p.channel < 0 ? 0 : p.channel;
    const int c1 = p.stereoLink || p.channel < 0 ? in.getNumChannels() : p.channel + 1;
    for (int c = c0; c < c1; ++c)
    {
        env.channel = c;
        double prev = 0;
        for (int i : idx)
        {
            env.n = i;
            env.prev = prev;
            double y = 0;
            if (! evalAt (formula, env, y, error)) return false;
            out.setSample (c, i, juce::jlimit (-4.0f, 4.0f, (float) y));
            prev = y;
        }
    }
    if (p.stereoLink && p.channel >= 0)
    {
        // already wrote selected channel only when not linked; linked writes all
    }
    writeDest (doc, out, dest, "Formula");
    return true;
}

bool applyFormulaScript (SampleDocument& doc, const juce::String& script, const OpParams& p, juce::String& error,
                         juce::AudioBuffer<float>* dest, juce::AudioBuffer<float>* intermediateA, juce::AudioBuffer<float>* intermediateB)
{
    if (p.bypass) return true;
    juce::StringArray lines;
    lines.addLines (script);
    const auto& src0 = dest != nullptr ? *dest : doc.samples();
    juce::AudioBuffer<float> src; src.makeCopyOf (src0);
    juce::AudioBuffer<float> out; out.makeCopyOf (src);
    FormulaEnv env = makeEnv (doc, p, src);
    const int N = src.getNumSamples();
    const int C = src.getNumChannels();
    auto idx = targetIndices (doc);

    struct Assign { juce::String name; juce::String expr; };
    std::vector<Assign> assigns;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.isEmpty() || line.startsWith ("#") || line.startsWith ("//")) continue;
        if (line.endsWithChar (';')) line = line.dropLastCharacters (1).trim();
        const int eq = line.indexOfChar ('=');
        if (eq < 0) { assigns.push_back ({ "y", line }); continue; }
        auto left = line.substring (0, eq).trim();
        auto right = line.substring (eq + 1).trim();
        if (left.endsWith ("[n]")) left = left.dropLastCharacters (3);
        assigns.push_back ({ left, right });
    }
    if (assigns.empty()) { error = "empty script"; return false; }

    for (int c = 0; c < C; ++c)
    {
        env.channel = c;
        env.series.clear();
        for (const auto& as : assigns)
            env.series[as.name].assign ((size_t) N, 0.0f);
        env.series["y"].assign ((size_t) N, 0.0f);
        for (int i = 0; i < N; ++i) env.series["y"][(size_t) i] = src.getSample (c, i);

        for (const auto& as : assigns)
        {
            double prev = 0;
            for (int i : idx)
            {
                env.n = i;
                env.prev = prev;
                double v = 0;
                if (! evalExpr (as.expr, env, v, error)) return false;
                env.series[as.name][(size_t) i] = (float) v;
                prev = v;
            }
        }
        const auto& yv = env.series.count ("y") ? env.series["y"] : env.series[assigns.back().name];
        for (int i : idx) out.setSample (c, i, juce::jlimit (-4.0f, 4.0f, yv[(size_t) i]));
        if (c == 0)
        {
            if (intermediateA != nullptr && env.series.count ("a"))
            {
                intermediateA->setSize (1, N);
                for (int i = 0; i < N; ++i) intermediateA->setSample (0, i, env.series["a"][(size_t) i]);
            }
            if (intermediateB != nullptr && env.series.count ("b"))
            {
                intermediateB->setSize (1, N);
                for (int i = 0; i < N; ++i) intermediateB->setSample (0, i, env.series["b"][(size_t) i]);
            }
        }
    }
    writeDest (doc, out, dest, "Formula graph");
    return true;
}

static void permuteSelection (SampleDocument& doc, const std::vector<int>& order, juce::AudioBuffer<float>* dest, const juce::String& name)
{
    const auto& src = dest != nullptr ? *dest : doc.samples();
    juce::AudioBuffer<float> out; out.makeCopyOf (src);
    auto idx = targetIndices (doc);
    if (idx.size() != order.size()) return;
    for (int c = 0; c < src.getNumChannels(); ++c)
        for (size_t k = 0; k < idx.size(); ++k)
            out.setSample (c, idx[k], src.getSample (c, idx[(size_t) order[k]]));
    writeDest (doc, out, dest, name);
}

static std::vector<int> identityOrder (int n)
{
    std::vector<int> o ((size_t) n);
    std::iota (o.begin(), o.end(), 0);
    return o;
}

static void collectPoints (const SampleDocument& doc, const juce::AudioBuffer<float>& src, int ch, int density, std::vector<std::pair<double, double>>& pts)
{
    pts.clear();
    auto idx = doc.selectedIndices();
    if (idx.size() < 2)
    {
        if (src.getNumSamples() > 0)
        {
            pts.push_back ({ 0.0, src.getSample (ch, 0) });
            pts.push_back ({ (double) src.getNumSamples() - 1, src.getSample (ch, src.getNumSamples() - 1) });
        }
        return;
    }
    density = juce::jmax (1, density);
    for (size_t k = 0; k < idx.size(); k += (size_t) density)
        pts.push_back ({ (double) idx[k], src.getSample (ch, idx[k]) });
    if (pts.back().first != (double) idx.back())
        pts.push_back ({ (double) idx.back(), src.getSample (ch, idx.back()) });
}

static float lagrange (const std::vector<std::pair<double, double>>& p, double x)
{
    double y = 0;
    for (size_t i = 0; i < p.size(); ++i)
    {
        double li = 1;
        for (size_t j = 0; j < p.size(); ++j)
            if (i != j) li *= (x - p[j].first) / juce::jmax (1.0e-12, p[i].first - p[j].first);
        y += li * p[i].second;
    }
    return (float) y;
}

static float catmull (float y0, float y1, float y2, float y3, float t)
{
    const float a = -0.5f * y0 + 1.5f * y1 - 1.5f * y2 + 0.5f * y3;
    const float b = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
    const float c = -0.5f * y0 + 0.5f * y2;
    return ((a * t + b) * t + c) * t + y1;
}

static bool reconstruct (SampleDocument& doc, const OpParams& p, juce::String& error, juce::AudioBuffer<float>* dest)
{
    const auto& src = dest != nullptr ? *dest : doc.samples();
    juce::AudioBuffer<float> out; out.makeCopyOf (src);
    const int start = doc.hasSelection() ? doc.selectionStart() : 0;
    const int end = doc.hasSelection() ? doc.selectionEnd() : src.getNumSamples() - 1;
    for (int c = 0; c < src.getNumChannels(); ++c)
    {
        std::vector<std::pair<double, double>> pts;
        collectPoints (doc, src, c, p.pointDensity, pts);
        if (pts.size() < 2) { error = "need selected points"; return false; }
        if (p.reconMode == 3)
        {
            const int n = end - start + 1;
            juce::dsp::FFT fft ((int) std::ceil (std::log2 ((double) juce::jmax (2, n))));
            const int fftN = fft.getSize();
            std::vector<float> data ((size_t) fftN * 2, 0.0f);
            for (const auto& pt : pts)
            {
                const int i = juce::jlimit (0, fftN - 1, (int) pt.first - start);
                data[(size_t) i] = (float) pt.second;
            }
            fft.performRealOnlyForwardTransform (data.data());
            fft.performRealOnlyInverseTransform (data.data());
            for (int i = start; i <= end; ++i)
                out.setSample (c, i, data[(size_t) juce::jlimit (0, fftN - 1, i - start)]);
            continue;
        }
        for (int i = start; i <= end; ++i)
        {
            if (doc.isSelected (i) && pts.size() > 2 && p.op != "rc_points") continue;
            float y = 0;
            if (p.reconMode == 1)
                y = lagrange (pts.size() > 8 ? std::vector<std::pair<double, double>> (pts.begin(), pts.begin() + 8) : pts, (double) i);
            else if (p.reconMode == 2)
            {
                size_t k = 1;
                while (k + 1 < pts.size() && pts[k].first < i) ++k;
                const auto& a = pts[k - 1];
                const auto& b = pts[k];
                const float t = (float) ((i - a.first) / juce::jmax (1.0e-9, b.first - a.first));
                const float y0 = (float) (k >= 2 ? pts[k - 2].second : a.second);
                const float y3 = (float) (k + 1 < pts.size() ? pts[k + 1].second : b.second);
                y = catmull (y0, (float) a.second, (float) b.second, y3, t);
            }
            else if (p.formula.isNotEmpty())
            {
                FormulaEnv env = makeEnv (doc, p, src);
                env.channel = c; env.n = i; env.points = pts;
                double v = 0;
                if (! evalExpr (p.formula, env, v, error)) return false;
                y = (float) v;
            }
            else
            {
                size_t k = 1;
                while (k < pts.size() && pts[k].first < i) ++k;
                if (k >= pts.size()) y = (float) pts.back().second;
                else
                {
                    const double t = (i - pts[k - 1].first) / juce::jmax (1.0e-12, pts[k].first - pts[k - 1].first);
                    y = (float) (pts[k - 1].second + t * (pts[k].second - pts[k - 1].second));
                }
            }
            out.setSample (c, i, y);
        }
    }
    writeDest (doc, out, dest, "Reconstruct");
    return true;
}

bool applyDelete (SampleDocument& doc, DeleteMode mode, int interpMode, juce::String& error)
{
    juce::ignoreUnused (error);
    if (! doc.hasSelection()) return false;
    if (mode == DeleteMode::SetZero)
    {
        doc.beginEdit ("Delete zero");
        for (int i : doc.selectedIndices())
            for (int c = 0; c < doc.getNumChannels(); ++c)
            {
                const float before = doc.getSample (c, i);
                doc.setSampleNoHistory (c, i, 0.0f);
                doc.recordDelta (c, i, before, 0.0f);
            }
        doc.endEdit();
        return true;
    }
    if (mode == DeleteMode::Interpolate)
    {
        EditingEngine eng (doc);
        eng.interpolateSelection (interpMode);
        return true;
    }
    juce::AudioBuffer<float> before; before.makeCopyOf (doc.samples());
    const int keep = doc.getNumSamples() - doc.selectionCount();
    if (keep < 1) return false;
    juce::AudioBuffer<float> out (doc.getNumChannels(), keep);
    int w = 0;
    for (int i = 0; i < doc.getNumSamples(); ++i)
        if (! doc.isSelected (i))
        {
            for (int c = 0; c < doc.getNumChannels(); ++c)
                out.setSample (c, w, doc.getSample (c, i));
            ++w;
        }
    doc.samples().makeCopyOf (out);
    doc.captureLengthChange ("Delete compact", before);
    return true;
}

static bool runSelect (SampleDocument& doc, const OpParams& p)
{
    SelectionRule r;
    r.window = p.window;
    r.threshold = (float) p.a;
    r.threshold2 = (float) p.b;
    r.formula = p.formula;
    r.logic = LogicOp::Replace;
    const auto id = p.op;
    if (id == "sel_and") r.logic = LogicOp::And;
    if (id == "sel_or") r.logic = LogicOp::Or;
    if (id == "sel_not") r.logic = LogicOp::Not;
    if (id.contains ("formula") || id == "sel_and" || id == "sel_or" || id == "sel_not"
        || id == "sel_between" || id == "sel_notbetween" || id == "sel_rule" || id == "sel_var" || id == "sel_slope")
    {
        if (r.formula.isEmpty())
        {
            for (const auto& info : opCatalog())
                if (id == info.id) r.formula = info.defaultFormula;
        }
        applySelectionRule (doc, r);
        return true;
    }
    if (id == "sel_amp_gt") { r.feature = FeatureId::AbsAmplitude; r.cmp = CmpOp::Gt; }
    else if (id == "sel_amp_lt") { r.feature = FeatureId::AbsAmplitude; r.cmp = CmpOp::Lt; }
    else if (id == "sel_peaks") { r.feature = FeatureId::Peak; r.cmp = CmpOp::Gt; }
    else if (id == "sel_silence") { r.feature = FeatureId::Silence; r.cmp = CmpOp::Lt; r.threshold = (float) p.b; }
    else if (id == "sel_slice") { r.feature = FeatureId::AbsAmplitude; r.cmp = CmpOp::Between; }
    else if (id == "sel_rms") { r.feature = FeatureId::Rms; r.cmp = CmpOp::Gt; }
    else if (id == "sel_peak") { r.feature = FeatureId::Peak; r.cmp = CmpOp::Gt; }
    else if (id == "sel_crest") { r.feature = FeatureId::Crest; r.cmp = CmpOp::Gt; }
    else if (id == "sel_attack") { r.feature = FeatureId::Attack; r.cmp = CmpOp::Gt; }
    else if (id == "sel_decay") { r.feature = FeatureId::Decay; r.cmp = CmpOp::Gt; }
    else if (id == "sel_transient") { r.feature = FeatureId::Transient; r.cmp = CmpOp::Gt; }
    else if (id == "sel_dyn") { r.feature = FeatureId::DynRange; r.cmp = CmpOp::Gt; }
    else if (id == "sel_zcr") { r.feature = FeatureId::Zcr; r.cmp = CmpOp::Gt; }
    else if (id == "sel_freq") { r.feature = FeatureId::FreqContent; r.cmp = CmpOp::Gt; }
    else if (id == "sel_centroid") { r.feature = FeatureId::Centroid; r.cmp = CmpOp::Gt; }
    else if (id == "sel_flux") { r.feature = FeatureId::Flux; r.cmp = CmpOp::Gt; }
    else if (id == "sel_period") { r.feature = FeatureId::Periodicity; r.cmp = CmpOp::Gt; }
    else if (id == "sel_corr") { r.feature = FeatureId::Correlation; r.cmp = CmpOp::Gt; }
    else if (id == "sel_entropy") { r.feature = FeatureId::Entropy; r.cmp = CmpOp::Gt; }
    else return false;
    r.formula.clear();
    applySelectionRule (doc, r);
    return true;
}

bool applyNamedOp (SampleDocument& doc, const OpParams& pin, juce::String& error, juce::AudioBuffer<float>* dest)
{
    OpParams p = pin;
    if (! doc.isLoaded()) { error = "no audio"; return false; }
    if (p.bypass) return true;
    if (p.zeroCross && doc.hasSelection())
    {
        const int a = nearestZeroCrossing (doc, doc.selectionStart());
        const int b = nearestZeroCrossing (doc, doc.selectionEnd());
        doc.selectRange (a, b, false);
    }

    if (p.op.startsWith ("sel_")) return runSelect (doc, p);

    if (p.op == "fx_script" || p.script.isNotEmpty())
    {
        const auto script = p.script.isNotEmpty() ? p.script : juce::String ("a[n] = x[n]-x[n-1]\nb[n] = abs(a[n])\ny[n] = b[n]*z[n]");
        return applyFormulaScript (doc, script, p, error, dest);
    }

    const auto& srcRef = dest != nullptr ? *dest : doc.samples();
    juce::AudioBuffer<float> src; src.makeCopyOf (srcRef);
    juce::AudioBuffer<float> out; out.makeCopyOf (src);
    auto idx = targetIndices (doc);
    const int N = src.getNumSamples();
    const int C = src.getNumChannels();

    auto writeFormula = [&] (const juce::String& f) { return applyFormulaTo (doc, p, f, error, dest); };

    if (p.formula.isNotEmpty() && (p.op.startsWith ("fx_") || p.op == "fx_custom"))
        return writeFormula (p.formula);

    // Rearrange / index / random perm
    if (p.op == "re_reverse" || p.formula == "x[N-1-n]")
    {
        if (p.formula.isNotEmpty() && p.op != "re_reverse") return writeFormula (p.formula);
        for (int c = 0; c < C; ++c)
            for (size_t k = 0; k < idx.size(); ++k)
                out.setSample (c, idx[k], src.getSample (c, idx[idx.size() - 1 - k]));
        writeDest (doc, out, dest, "Reverse");
        return true;
    }
    if (p.op == "re_shuffle" || p.op == "re_randperm" || p.op == "rnd_perm" || p.op == "ix_perm")
    {
        auto order = identityOrder ((int) idx.size());
        std::mt19937 rng ((uint32_t) p.seed);
        std::shuffle (order.begin(), order.end(), rng);
        permuteSelection (doc, order, dest, "Shuffle");
        return true;
    }
    if (p.op == "re_rotate")
    {
        const int sh = ((int) std::lround (p.a) % juce::jmax (1, (int) idx.size()) + (int) idx.size()) % juce::jmax (1, (int) idx.size());
        auto order = identityOrder ((int) idx.size());
        std::rotate (order.begin(), order.begin() + sh, order.end());
        permuteSelection (doc, order, dest, "Rotate");
        return true;
    }
    if (p.op == "re_swap")
    {
        auto order = identityOrder ((int) idx.size());
        const int mid = (int) order.size() / 2;
        for (int i = 0; i < mid; ++i) std::swap (order[(size_t) i], order[(size_t) (i + mid)]);
        permuteSelection (doc, order, dest, "Swap");
        return true;
    }
    if (p.op == "re_interleave")
    {
        auto order = identityOrder ((int) idx.size());
        std::vector<int> o;
        const int mid = ((int) order.size() + 1) / 2;
        for (int i = 0; i < mid; ++i)
        {
            o.push_back (i);
            if (i + mid < (int) order.size()) o.push_back (i + mid);
        }
        permuteSelection (doc, o, dest, "Interleave");
        return true;
    }
    if (p.op == "re_sort" || p.op == "re_amp_asc" || p.op == "re_amp_desc")
    {
        std::vector<std::pair<float, int>> v;
        for (size_t k = 0; k < idx.size(); ++k) v.push_back ({ src.getSample (0, idx[k]), (int) k });
        const bool desc = p.op == "re_amp_desc";
        std::sort (v.begin(), v.end(), [desc] (auto& A, auto& B) { return desc ? A.first > B.first : A.first < B.first; });
        std::vector<int> order;
        for (auto& e : v) order.push_back (e.second);
        permuteSelection (doc, order, dest, "Sort");
        return true;
    }
    if (p.op == "re_repeat")
    {
        if (idx.empty()) return true;
        const int times = juce::jmax (1, (int) std::lround (p.a));
        juce::AudioBuffer<float> before; before.makeCopyOf (src);
        const int extra = (int) idx.size() * (times - 1);
        juce::AudioBuffer<float> grown (C, N + extra);
        const int start = idx.front(), end = idx.back();
        for (int c = 0; c < C; ++c)
        {
            if (start > 0) grown.copyFrom (c, 0, src, c, 0, start);
            int w = start;
            for (int t = 0; t < times; ++t)
                for (int i : idx) grown.setSample (c, w++, src.getSample (c, i));
            const int tail = N - end - 1;
            if (tail > 0) grown.copyFrom (c, w, src, c, end + 1, tail);
        }
        writeDest (doc, grown, dest, "Repeat");
        return true;
    }
    if (p.op == "re_compact")
    {
        if (dest != nullptr)
        {
            const int keep = doc.getNumSamples() - doc.selectionCount();
            if (keep < 1) { error = "cannot remove all samples"; return false; }
            dest->setSize (C, keep);
            int w = 0;
            for (int i = 0; i < N; ++i)
                if (! doc.isSelected (i))
                {
                    for (int c = 0; c < C; ++c) dest->setSample (c, w, src.getSample (c, i));
                    ++w;
                }
            return true;
        }
        return applyDelete (doc, DeleteMode::RemoveSamples, 0, error);
    }
    if (p.op == "re_alt")
    {
        std::vector<int> order;
        const int n = (int) idx.size();
        for (int i = 0; i < n; i += 2) order.push_back (i);
        for (int i = 1; i < n; i += 2) order.push_back (i);
        permuteSelection (doc, order, dest, "Alternating");
        return true;
    }
    if (p.op == "re_prob")
    {
        auto order = identityOrder ((int) idx.size());
        for (int i = 0; i < (int) order.size(); ++i)
            if ((rngU (p.seed, i) / 4294967295.0) < juce::jlimit (0.0, 1.0, p.b == 0.0 ? 0.5 : p.b))
            {
                const int j = (int) (rngU (p.seed + 9, i) % (uint32_t) order.size());
                std::swap (order[(size_t) i], order[(size_t) j]);
            }
        permuteSelection (doc, order, dest, "Prob shuffle");
        return true;
    }
    if (p.op == "re_pattern" || p.op == "re_periodic" || p.op == "ix_mod" || p.op == "ix_arb" || p.op == "ix_noncontig")
    {
        const int mul = p.op == "ix_arb" ? 7 : juce::jmax (1, (int) std::lround (p.a == 1.0 ? 2.0 : p.a));
        const int add = p.op == "ix_arb" ? 3 : (int) std::lround (p.b);
        for (int c = 0; c < C; ++c)
            for (size_t k = 0; k < idx.size(); ++k)
            {
                int srcK = (int) ((k * (size_t) mul + (size_t) add) % idx.size());
                out.setSample (c, idx[k], src.getSample (c, idx[(size_t) srcK]));
            }
        writeDest (doc, out, dest, "Index map");
        return true;
    }
    if (p.op == "ix_prime")
    {
        auto isPrime = [] (int x) { if (x < 2) return false; for (int d = 2; d * d <= x; ++d) if (x % d == 0) return false; return true; };
        int mul = 2;
        for (int cand = juce::jmax (2, (int) idx.size() / 2); cand < (int) idx.size(); ++cand)
            if (isPrime (cand)) { mul = cand; break; }
        for (int c = 0; c < C; ++c)
            for (size_t k = 0; k < idx.size(); ++k)
                out.setSample (c, idx[k], src.getSample (c, idx[(k * (size_t) mul) % idx.size()]));
        writeDest (doc, out, dest, "Prime");
        return true;
    }
    if (p.op == "ix_collision")
        return writeFormula (p.formula.isNotEmpty() ? p.formula : juce::String ("x[n]+x[(n+a)%N]"));
    if (p.op == "ix_sparse")
    {
        const int step = juce::jmax (1, (int) std::lround (p.a == 1.0 ? 2.0 : p.a));
        for (int c = 0; c < C; ++c)
            for (size_t k = 0; k < idx.size(); ++k)
                out.setSample (c, idx[k], src.getSample (c, idx[(k * (size_t) step) % idx.size()]));
        writeDest (doc, out, dest, "Sparse");
        return true;
    }
    if (p.op == "ix_recursive")
    {
        for (int c = 0; c < C; ++c)
        {
            int srcN = 0;
            for (size_t k = 0; k < idx.size(); ++k)
            {
                out.setSample (c, idx[k], src.getSample (c, idx[(size_t) juce::jlimit (0, (int) idx.size() - 1, srcN)]));
                srcN = (srcN + (int) std::lround (std::abs (src.getSample (c, idx[k])) * (idx.size() - 1) + p.a)) % (int) idx.size();
            }
        }
        writeDest (doc, out, dest, "Recursive index");
        return true;
    }
    if (p.op.startsWith ("re_feat"))
    {
        const int region = juce::jmax (8, p.region);
        std::vector<std::pair<float, int>> scores;
        for (int s = 0; s < (int) idx.size(); s += region)
        {
            const int n0 = idx[(size_t) s];
            float sc = 0;
            if (p.op == "re_feat_peak") sc = featurePeak (doc, 0, n0, region);
            else if (p.op == "re_feat_cent") sc = featureCentroid (doc, 0, n0, region);
            else if (p.op == "re_feat_flux") sc = featureFlux (doc, 0, n0, region);
            else if (p.op == "re_feat_zcr") sc = featureZcr (doc, 0, n0, region);
            else if (p.op == "re_feat_freq") sc = featureBandEnergy (doc, 0, n0, region, 3000, 8000);
            else if (p.op == "re_feat_dyn") sc = featureDynRange (doc, 0, n0, region);
            else if (p.op == "re_feat_per") sc = featurePeriodicity (doc, 0, n0, region);
            else if (p.op == "re_feat_score") sc = featureRms (doc, 0, n0, region) * featureCentroid (doc, 0, n0, region);
            else sc = featureRms (doc, 0, n0, region);
            scores.push_back ({ sc, s });
        }
        std::sort (scores.begin(), scores.end(), [] (auto& A, auto& B) { return A.first > B.first; });
        std::vector<int> order;
        for (auto& sc : scores)
            for (int k = 0; k < region && sc.second + k < (int) idx.size(); ++k)
                order.push_back (sc.second + k);
        while (order.size() < idx.size()) order.push_back ((int) order.size());
        permuteSelection (doc, order, dest, "Feature sort");
        return true;
    }

    // Time ops that change length use EditingEngine on the live document when dest is null.
    if (p.op == "tm_stretch" || p.op == "tm_compress")
    {
        if (dest != nullptr)
        {
            dest->makeCopyOf (src);
            SampleDocument tmp;
            tmp.load (src, doc.getSampleRate(), "preview");
            tmp.selectMask (doc.selectionMask(), false);
            if (! tmp.hasSelection()) tmp.selectAll();
            EditingEngine eng (tmp);
            const double f = p.a > 0 ? p.a : 1.25;
            if (p.op == "tm_stretch") eng.timeStretchSelection (f);
            else eng.timeCompressSelection (f);
            dest->makeCopyOf (tmp.samples());
            return true;
        }
        EditingEngine eng (doc);
        if (! doc.hasSelection()) doc.selectAll();
        if (p.op == "tm_stretch") eng.timeStretchSelection (p.a > 0 ? p.a : 1.25);
        else eng.timeCompressSelection (p.a > 0 ? p.a : 1.25);
        return true;
    }
    if (p.op == "tm_delay" || p.op == "tm_nl" || p.op == "tm_redistrib" || p.op == "mod_fm")
    {
        juce::String f = p.formula;
        if (f.isEmpty())
        {
            if (p.op == "tm_delay") f = "x[n-a]";
            else if (p.op == "tm_nl") f = "x[pow(n/N, a)*N]";
            else if (p.op == "mod_fm") f = "x[n+a*sin(2*pi*b*n/sr)]";
            else f = "x[(n + a*sin(2*pi*n/N)) % N]";
        }
        return writeFormula (f);
    }
    if (p.op == "q_time")
    {
        const int step = juce::jmax (1, (int) std::lround (p.a));
        for (int c = 0; c < C; ++c)
            for (int i : idx)
                out.setSample (c, i, src.getSample (c, (i / step) * step));
        writeDest (doc, out, dest, "Time quantize");
        return true;
    }
    if (p.op == "rnd_jitter")
    {
        for (int c = 0; c < C; ++c)
            for (int i : idx)
            {
                const int j = wrapIndex (i + (int) std::lround (((rngU (p.seed, i) / 4294967295.0) * 2.0 - 1.0) * p.a), N, p.boundary);
                out.setSample (c, i, j < 0 ? 0.0f : src.getSample (c, j));
            }
        writeDest (doc, out, dest, "Jitter");
        return true;
    }
    if (p.op == "mirror")
    {
        const int center = p.a == 1.0 && ! idx.empty() ? (idx.front() + idx.back()) / 2 : (int) std::lround (p.a);
        for (int c = 0; c < C; ++c)
            for (int i : idx)
            {
                const int j = wrapIndex (2 * center - i, N, p.boundary);
                out.setSample (c, i, j < 0 ? 0.0f : src.getSample (c, j));
            }
        writeDest (doc, out, dest, "Mirror");
        return true;
    }

    // Neighborhood numeric
    if (p.op == "nb_sum" || p.op == "nb_var" || p.op == "nb_median" || p.op == "nb_corr" || p.op == "nb_deriv" || p.op == "nb_diff" || p.op == "nb_integ" || p.op == "nb_rec")
    {
        const int r = juce::jmax (1, p.radius);
        for (int c = 0; c < C; ++c)
        {
            double integ = 0;
            float rec = 0;
            for (int i : idx)
            {
                if (p.op == "nb_sum")
                {
                    double s = 0; int n = 0;
                    for (int k = -r; k <= r; ++k) { s += readX (src, c, i + k, p.boundary); ++n; }
                    out.setSample (c, i, (float) (s / n));
                }
                else if (p.op == "nb_diff" || p.op == "nb_deriv")
                    out.setSample (c, i, src.getSample (c, i) - readX (src, c, i - p.offset, p.boundary));
                else if (p.op == "nb_var")
                {
                    double mean = 0; int n = 0;
                    for (int k = -r; k <= r; ++k) { mean += readX (src, c, i + k, p.boundary); ++n; }
                    mean /= n;
                    double v = 0;
                    for (int k = -r; k <= r; ++k) { const double d = readX (src, c, i + k, p.boundary) - mean; v += d * d; }
                    out.setSample (c, i, (float) (v / n));
                }
                else if (p.op == "nb_median")
                {
                    std::vector<float> w;
                    for (int k = -r; k <= r; ++k) w.push_back (readX (src, c, i + k, p.boundary));
                    std::sort (w.begin(), w.end());
                    out.setSample (c, i, w[w.size() / 2]);
                }
                else if (p.op == "nb_corr")
                    out.setSample (c, i, featureCorrLR (doc, i, r * 2 + 1) * src.getSample (c, i));
                else if (p.op == "nb_integ")
                {
                    integ += src.getSample (c, i);
                    out.setSample (c, i, (float) integ);
                }
                else
                {
                    rec = (float) (p.a * src.getSample (c, i) + (1.0 - p.a) * rec);
                    out.setSample (c, i, rec);
                }
            }
        }
        writeDest (doc, out, dest, "Neighborhood");
        return true;
    }

    // Stats
    if (p.op.startsWith ("st_") || p.op == "val_dist")
    {
        std::vector<float> vals;
        for (int i : idx) vals.push_back (src.getSample (0, i));
        if (vals.empty()) return true;
        auto sorted = vals;
        std::sort (sorted.begin(), sorted.end());
        double mean = 0, var = 0;
        for (float v : vals) mean += v;
        mean /= vals.size();
        for (float v : vals) var += (v - mean) * (v - mean);
        var /= vals.size();
        const double sd = std::sqrt (juce::jmax (1.0e-12, var));
        for (int c = 0; c < C; ++c)
            for (size_t k = 0; k < idx.size(); ++k)
            {
                const float x = src.getSample (c, idx[k]);
                float y = x;
                if (p.op == "st_norm") y = (float) ((x - mean) / sd);
                else if (p.op == "st_rank" || p.op == "st_hist" || p.op == "st_prob" || p.op == "val_dist")
                {
                    auto it = std::lower_bound (sorted.begin(), sorted.end(), x);
                    const double rank = (double) std::distance (sorted.begin(), it) / juce::jmax (1, (int) sorted.size() - 1);
                    y = (float) (rank * 2.0 - 1.0);
                    if (p.op == "st_prob") y = (float) std::erf ((x - mean) / (sd * std::sqrt (2.0)));
                }
                else if (p.op == "st_entropy")
                    y = x * featureEntropy (doc, c, idx[k], p.window);
                else if (p.op == "st_corr")
                    y = x * featureCorrLR (doc, idx[k], p.window);
                else if (p.op == "st_match")
                {
                    auto it = std::lower_bound (sorted.begin(), sorted.end(), x);
                    const size_t rnk = (size_t) std::distance (sorted.begin(), it);
                    y = doc.hasZ() ? doc.getZ (c, juce::jmin (doc.z().getNumSamples() - 1, (int) rnk * doc.z().getNumSamples() / juce::jmax (1, (int) sorted.size())))
                                   : (float) ((double) rnk / juce::jmax ((size_t) 1, sorted.size() - 1) * 2.0 - 1.0);
                }
                out.setSample (c, idx[k], y);
            }
        writeDest (doc, out, dest, "Stats");
        return true;
    }

    // Bitwise numeric with explicit representation
    if (p.op.startsWith ("bw_") || p.op == "val_bits")
    {
        const int64_t mask = (int64_t) std::llround (p.a);
        for (int c = 0; c < C; ++c)
            for (int i : idx)
            {
                int64_t bits = sampleToBits (src.getSample (c, i), p.rep);
                if (p.op == "bw_and" || p.op == "bw_mask" || p.op == "val_bits") bits &= mask;
                else if (p.op == "bw_or") bits |= mask;
                else if (p.op == "bw_xor") bits ^= mask;
                else if (p.op == "bw_not") bits = ~bits;
                else if (p.op == "bw_shift") bits = p.a >= 0 ? (bits << (int) p.a) : (bits >> (int) -p.a);
                else if (p.op == "bw_rot")
                {
                    uint32_t b = (uint32_t) bits;
                    int sh = ((int) std::lround (p.a) % 32 + 32) % 32;
                    bits = (int64_t) ((b << sh) | (b >> ((32 - sh) % 32)));
                }
                else if (p.op == "bw_pattern")
                {
                    const int64_t pat = (int64_t) std::llround (p.b);
                    bits = (bits & ~mask) | (pat & mask);
                }
                out.setSample (c, i, bitsToSample (bits, p.rep));
            }
        writeDest (doc, out, dest, "Bitwise");
        return true;
    }

    // Cross-channel
    if (p.op.startsWith ("ch_"))
    {
        if (C < 2) { error = "stereo required"; return false; }
        for (int i : idx)
        {
            const float L = src.getSample (0, i), R = src.getSample (1, i);
            if (p.op == "ch_ms")
            {
                out.setSample (0, i, 0.5f * (L + R));
                out.setSample (1, i, 0.5f * (L - R));
            }
            else if (p.op == "ch_cmp")
            {
                const float m = L > R ? L : R;
                out.setSample (0, i, m); out.setSample (1, i, m);
            }
            else if (p.op == "ch_idx")
            {
                const int j = wrapIndex ((int) std::lround ((R * 0.5f + 0.5f) * (N - 1)), N, p.boundary);
                out.setSample (0, i, j < 0 ? 0.0f : src.getSample (0, j));
                out.setSample (1, i, src.getSample (1, i));
            }
            else if (p.op == "ch_cond")
            {
                out.setSample (0, i, R > 0 ? L : -L);
                out.setSample (1, i, L > 0 ? R : -R);
            }
            else if (p.op == "ch_corr")
            {
                const float k = featureCorrLR (doc, i, p.window);
                out.setSample (0, i, L * k); out.setSample (1, i, R * k);
            }
            else if (p.op == "ch_indep")
            {
                OpParams pL = p, pR = p;
                juce::String e;
                juce::AudioBuffer<float> tmp; tmp.makeCopyOf (src);
                pL.channel = 0; pL.stereoLink = false; pL.formula = p.formulaL.isNotEmpty() ? p.formulaL : "xL[n]-xR[n]";
                applyFormulaTo (doc, pL, pL.formula, e, &tmp);
                pR.channel = 1; pR.stereoLink = false; pR.formula = p.formulaR.isNotEmpty() ? p.formulaR : "xR[n]+0.5*xL[n]";
                // evaluate R using original src
                FormulaEnv env = makeEnv (doc, p, src);
                env.channel = 1;
                for (int n : idx)
                {
                    env.n = n;
                    double y = 0;
                    if (! evalExpr (pR.formula, env, y, e)) { error = e; return false; }
                    tmp.setSample (1, n, (float) y);
                }
                writeDest (doc, tmp, dest, "Independent channels");
                return true;
            }
            else
            {
                out.setSample (0, i, L - R);
                out.setSample (1, i, R + 0.5f * L);
            }
        }
        writeDest (doc, out, dest, "Cross-channel");
        return true;
    }

    if (p.op.startsWith ("rc_"))
    {
        OpParams rp = p;
        if (p.op == "rc_lin") rp.reconMode = 0;
        else if (p.op == "rc_poly") rp.reconMode = 1;
        else if (p.op == "rc_spline") rp.reconMode = 2;
        else if (p.op == "rc_fourier") rp.reconMode = 3;
        else rp.reconMode = p.formula.isNotEmpty() ? 4 : 0;
        rp.op = p.op;
        return reconstruct (doc, rp, error, dest);
    }

    if (p.op == "val_paint" || p.op == "val_replace")
    {
        for (int c = 0; c < C; ++c)
            for (int i : idx) out.setSample (c, i, (float) p.a);
        writeDest (doc, out, dest, "Replace value");
        return true;
    }
    if (p.op == "val_multi")
    {
        auto sel = doc.selectedIndices();
        for (size_t k = 0; k < sel.size(); ++k)
            for (int c = 0; c < C; ++c)
                out.setSample (c, sel[k], (float) (p.a + p.b * (double) k));
        writeDest (doc, out, dest, "Multi-point");
        return true;
    }

    // Default: use catalog formula or custom formula
    juce::String f = p.formula;
    if (f.isEmpty())
        for (const auto& info : opCatalog())
            if (p.op == info.id) f = info.defaultFormula;
    if (f.isEmpty()) { error = "no formula for " + p.op; return false; }
    if (! writeFormula (f)) return false;
    if (p.crossfade && dest == nullptr)
    {
        juce::AudioBuffer<float> faded; faded.makeCopyOf (doc.samples());
        applyCrossfade (faded, doc.hasSelection() ? doc.selectionStart() : 0,
                        doc.hasSelection() ? doc.selectionEnd() : doc.getNumSamples() - 1, p.crossfadeLen);
        doc.replaceWorking ("Crossfade", faded);
    }
    return true;
}
}
