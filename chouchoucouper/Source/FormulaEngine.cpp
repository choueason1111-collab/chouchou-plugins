#include "FormulaEngine.h"
#include <cctype>
#include <cmath>
#include <cstring>

namespace choucp
{
int64_t sampleToBits (float v, NumericRep rep)
{
    switch (rep)
    {
        case NumericRep::Float32:
        {
            int32_t bits = 0;
            std::memcpy (&bits, &v, sizeof (bits));
            return (int64_t) (uint32_t) bits;
        }
        case NumericRep::Float64:
        {
            double d = (double) v;
            int64_t bits = 0;
            std::memcpy (&bits, &d, sizeof (bits));
            return bits;
        }
        case NumericRep::Pcm16: return (int64_t) juce::jlimit (-32768, 32767, (int) std::lround (v * 32767.0f));
        case NumericRep::Pcm24: return (int64_t) juce::jlimit (-8388608, 8388607, (int) std::lround (v * 8388607.0f));
        case NumericRep::Pcm32: return (int64_t) juce::jlimit (-2147483648LL, 2147483647LL, (int64_t) std::llround ((double) v * 2147483647.0));
    }
    return 0;
}

float bitsToSample (int64_t bits, NumericRep rep)
{
    switch (rep)
    {
        case NumericRep::Float32:
        {
            uint32_t u = (uint32_t) bits;
            float v = 0;
            std::memcpy (&v, &u, sizeof (v));
            return std::isfinite (v) ? v : 0.0f;
        }
        case NumericRep::Float64:
        {
            double d = 0;
            std::memcpy (&d, &bits, sizeof (d));
            return std::isfinite (d) ? (float) d : 0.0f;
        }
        case NumericRep::Pcm16: return (float) bits / 32767.0f;
        case NumericRep::Pcm24: return (float) bits / 8388607.0f;
        case NumericRep::Pcm32: return (float) ((double) bits / 2147483647.0);
    }
    return 0.0f;
}

namespace
{
float readBuf (const juce::AudioBuffer<float>* buf, int ch, int i, const FormulaEnv& env)
{
    if (buf == nullptr || buf->getNumSamples() <= 0) return 0.0f;
    const int n = buf->getNumSamples();
    const int c = juce::jlimit (0, buf->getNumChannels() - 1, ch);
    if (i < 0 || i >= n)
    {
        if (env.boundary == BoundaryMode::Zero) return 0.0f;
        if (env.boundary == BoundaryMode::Wrap)
        {
            i %= n;
            if (i < 0) i += n;
        }
        else i = juce::jlimit (0, n - 1, i);
    }
    return buf->getSample (c, i);
}

float readSeries (const FormulaEnv& env, const juce::String& name, int i)
{
    auto it = env.series.find (name);
    if (it == env.series.end() || it->second.empty()) return 0.0f;
    const int n = (int) it->second.size();
    if (i < 0 || i >= n)
    {
        if (env.boundary == BoundaryMode::Zero) return 0.0f;
        if (env.boundary == BoundaryMode::Wrap)
        {
            i %= n;
            if (i < 0) i += n;
        }
        else i = juce::jlimit (0, n - 1, i);
    }
    return it->second[(size_t) i];
}

double interpolatePoints (const FormulaEnv& env, double x)
{
    const auto& p = env.points;
    if (p.empty()) return 0.0;
    if (p.size() == 1) return p[0].second;
    if (x <= p.front().first) return p.front().second;
    if (x >= p.back().first) return p.back().second;
    for (size_t i = 1; i < p.size(); ++i)
        if (x <= p[i].first)
        {
            const double t = (x - p[i - 1].first) / juce::jmax (1.0e-12, p[i].first - p[i - 1].first);
            return p[i - 1].second + t * (p[i].second - p[i - 1].second);
        }
    return p.back().second;
}

uint32_t hashSeed (int seed, int n)
{
    uint32_t x = (uint32_t) seed * 747796405u + (uint32_t) n * 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    return (x >> 22u) ^ x;
}

struct Parser
{
    const char* s = nullptr;
    size_t i = 0;
    FormulaEnv* env = nullptr;
    double scalarX = 0, scalarI = 0;
    bool useScalar = false;
    juce::String error;

    void skip() { while (s[i] && std::isspace ((unsigned char) s[i])) ++i; }
    bool fail (const juce::String& m) { if (error.isEmpty()) error = m; return false; }
    bool eat (char c) { skip(); if (s[i] == c) { ++i; return true; } return false; }
    bool eat2 (char a, char b)
    {
        skip();
        if (s[i] == a && s[i + 1] == b) { i += 2; return true; }
        return false;
    }

    bool parse (double& v) { return parseOr (v); }

    bool parseOr (double& v)
    {
        if (! parseAnd (v)) return false;
        for (;;)
        {
            skip();
            if (eat2 ('|', '|') || (s[i] == 'o' && juce::String (s + i).startsWith ("or") && ! std::isalnum ((unsigned char) s[i + 2])))
            {
                if (s[i] == 'o') i += 2;
                double r; if (! parseAnd (r)) return false;
                v = (v != 0.0 || r != 0.0) ? 1.0 : 0.0;
            }
            else return true;
        }
    }

    bool parseAnd (double& v)
    {
        if (! parseCmp (v)) return false;
        for (;;)
        {
            skip();
            if (eat2 ('&', '&') || (s[i] == 'a' && juce::String (s + i).startsWith ("and") && ! std::isalnum ((unsigned char) s[i + 3])))
            {
                if (s[i] == 'a') i += 3;
                double r; if (! parseCmp (r)) return false;
                v = (v != 0.0 && r != 0.0) ? 1.0 : 0.0;
            }
            else return true;
        }
    }

    bool parseCmp (double& v)
    {
        if (! parseAdd (v)) return false;
        skip();
        if (eat2 ('>', '=')) { double r; if (! parseAdd (r)) return false; v = v >= r ? 1.0 : 0.0; }
        else if (eat2 ('<', '=')) { double r; if (! parseAdd (r)) return false; v = v <= r ? 1.0 : 0.0; }
        else if (eat2 ('=', '=')) { double r; if (! parseAdd (r)) return false; v = std::abs (v - r) < 1.0e-12 ? 1.0 : 0.0; }
        else if (eat2 ('!', '=')) { double r; if (! parseAdd (r)) return false; v = std::abs (v - r) >= 1.0e-12 ? 1.0 : 0.0; }
        else if (eat ('>')) { double r; if (! parseAdd (r)) return false; v = v > r ? 1.0 : 0.0; }
        else if (eat ('<')) { double r; if (! parseAdd (r)) return false; v = v < r ? 1.0 : 0.0; }
        else if (eat ('=')) { double r; if (! parseAdd (r)) return false; v = std::abs (v - r) < 1.0e-9 ? 1.0 : 0.0; }
        return true;
    }

    bool parseAdd (double& v)
    {
        if (! parseMul (v)) return false;
        for (;;)
        {
            skip();
            if (eat ('+')) { double r; if (! parseMul (r)) return false; v += r; }
            else if (eat ('-')) { double r; if (! parseMul (r)) return false; v -= r; }
            else return true;
        }
    }

    bool parseMul (double& v)
    {
        if (! parsePow (v)) return false;
        for (;;)
        {
            skip();
            if (eat ('*')) { double r; if (! parsePow (r)) return false; v *= r; }
            else if (eat ('/'))
            {
                double r; if (! parsePow (r)) return false;
                if (r == 0.0) return fail ("division by zero");
                v /= r;
            }
            else if (eat ('%'))
            {
                double r; if (! parsePow (r)) return false;
                if (r == 0.0) return fail ("modulo by zero");
                v = std::fmod (v, r);
                if (v < 0) v += std::abs (r);
            }
            else return true;
        }
    }

    bool parsePow (double& v)
    {
        if (! parseUnary (v)) return false;
        skip();
        if (eat ('^'))
        {
            double r; if (! parsePow (r)) return false;
            v = std::pow (v, r);
        }
        return true;
    }

    bool parseUnary (double& v)
    {
        skip();
        if (eat ('+')) return parseUnary (v);
        if (eat ('-')) { if (! parseUnary (v)) return false; v = -v; return true; }
        if (eat ('!')) { if (! parseUnary (v)) return false; v = v == 0.0 ? 1.0 : 0.0; return true; }
        if (s[i] == 'n' && juce::String (s + i).startsWith ("not") && ! std::isalnum ((unsigned char) s[i + 3]))
        {
            i += 3;
            if (! parseUnary (v)) return false;
            v = v == 0.0 ? 1.0 : 0.0;
            return true;
        }
        return parsePrimary (v);
    }

    bool parseName (juce::String& name)
    {
        skip();
        if (! std::isalpha ((unsigned char) s[i]) && s[i] != '_') return false;
        const size_t start = i;
        while (std::isalnum ((unsigned char) s[i]) || s[i] == '_') ++i;
        name = juce::String (s + start, (int) (i - start));
        return true;
    }

    bool parseArgs (std::vector<double>& args)
    {
        if (! eat ('(')) return fail ("expected (");
        skip();
        if (eat (')')) return true;
        for (;;)
        {
            double v; if (! parseOr (v)) return false;
            args.push_back (v);
            skip();
            if (eat (')')) return true;
            if (! eat (',')) return fail ("expected , or )");
        }
    }

    double sampleIndex (double idx) const { return idx; }

    bool lookupIndexed (const juce::String& name, double idx, double& v)
    {
        const int n = (int) std::lround (idx);
        if (name == "x")
        {
            if (useScalar && env->x == nullptr) { v = scalarX; return true; }
            v = readBuf (env->x, env->channel, n, *env);
            return true;
        }
        if (name == "y")
        {
            v = env->yBuf != nullptr ? readBuf (env->yBuf, env->channel, n, *env) : readSeries (*env, "y", n);
            return true;
        }
        if (name == "z") { v = readBuf (env->z, env->channel, n, *env); return true; }
        if (name == "xL" || name == "L") { v = readBuf (env->x, 0, n, *env); return true; }
        if (name == "xR" || name == "R") { v = readBuf (env->x, 1, n, *env); return true; }
        if (name == "zL") { v = readBuf (env->z, 0, n, *env); return true; }
        if (name == "zR") { v = readBuf (env->z, 1, n, *env); return true; }
        if (env->series.count (name)) { v = readSeries (*env, name, n); return true; }
        return fail ("unknown series " + name);
    }

    bool callFn (const juce::String& name, const std::vector<double>& args, double& v)
    {
        auto need = [&] (size_t n) { return args.size() == n || fail (name + " arity"); };
        if (name == "abs" && need (1)) { v = std::abs (args[0]); return true; }
        if (name == "sin" && need (1)) { v = std::sin (args[0]); return true; }
        if (name == "cos" && need (1)) { v = std::cos (args[0]); return true; }
        if (name == "tan" && need (1)) { v = std::tan (args[0]); return true; }
        if (name == "tanh" && need (1)) { v = std::tanh (args[0]); return true; }
        if (name == "exp" && need (1)) { v = std::exp (args[0]); return true; }
        if (name == "log" && need (1)) { v = std::log (std::max (1.0e-20, args[0])); return true; }
        if (name == "log10" && need (1)) { v = std::log10 (std::max (1.0e-20, args[0])); return true; }
        if (name == "sqrt" && need (1)) { v = std::sqrt (std::max (0.0, args[0])); return true; }
        if (name == "floor" && need (1)) { v = std::floor (args[0]); return true; }
        if (name == "ceil" && need (1)) { v = std::ceil (args[0]); return true; }
        if (name == "round" && need (1)) { v = std::round (args[0]); return true; }
        if (name == "sign" && need (1)) { v = args[0] > 0 ? 1.0 : (args[0] < 0 ? -1.0 : 0.0); return true; }
        if (name == "min" && need (2)) { v = std::min (args[0], args[1]); return true; }
        if (name == "max" && need (2)) { v = std::max (args[0], args[1]); return true; }
        if (name == "pow" && need (2)) { v = std::pow (args[0], args[1]); return true; }
        if (name == "clamp" && need (3)) { v = juce::jlimit (args[1], args[2], args[0]); return true; }
        if (name == "between" && need (3)) { v = (args[0] >= args[1] && args[0] <= args[2]) ? 1.0 : 0.0; return true; }
        if (name == "if" && need (3)) { v = args[0] != 0.0 ? args[1] : args[2]; return true; }
        if ((name == "random" || name == "rand") && (args.size() == 0 || args.size() == 1 || args.size() == 2))
        {
            const int nn = args.empty() ? env->n : (int) std::lround (args[0]);
            const double u = (double) hashSeed (env->seed, nn) / 4294967295.0;
            if (args.size() == 2) v = args[0] + u * (args[1] - args[0]);
            else if (args.size() == 1) v = (u * 2.0 - 1.0) * args[0];
            else v = u * 2.0 - 1.0;
            return true;
        }
        if ((name == "permutation" || name == "perm") && need (1))
        {
            const int N = juce::jmax (1, env->N);
            const int n = (int) std::lround (args[0]);
            int p = (int) ((hashSeed (env->seed, n) % (uint32_t) N));
            v = (double) p;
            return true;
        }
        if (name == "interpolate" && (args.size() == 1 || args.size() == 2))
        {
            v = interpolatePoints (*env, args.back());
            return true;
        }
        auto bitsOf = [&] (double sample) { return sampleToBits ((float) sample, env->rep); };
        if ((name == "bitwise_and" || name == "bitand") && need (2))
        { v = bitsToSample (bitsOf (args[0]) & bitsOf (args[1]), env->rep); return true; }
        if ((name == "bitwise_or" || name == "bitor") && need (2))
        { v = bitsToSample (bitsOf (args[0]) | bitsOf (args[1]), env->rep); return true; }
        if ((name == "bitwise_xor" || name == "bitxor") && need (2))
        { v = bitsToSample (bitsOf (args[0]) ^ bitsOf (args[1]), env->rep); return true; }
        if ((name == "bitwise_not" || name == "bitnot") && need (1))
        { v = bitsToSample (~ bitsOf (args[0]), env->rep); return true; }
        if ((name == "bitwise_shift" || name == "bitshift") && need (2))
        {
            const int64_t b = bitsOf (args[0]);
            const int sh = (int) std::lround (args[1]);
            const int64_t r = sh >= 0 ? (b << sh) : (b >> -sh);
            v = bitsToSample (r, env->rep);
            return true;
        }
        if ((name == "bitwise_mask" || name == "bitmask") && need (2))
        { v = bitsToSample (bitsOf (args[0]) & (int64_t) std::llround (args[1]), env->rep); return true; }
        if ((name == "bitwise_rot" || name == "bitrot") && need (2))
        {
            uint32_t b = (uint32_t) bitsOf (args[0]);
            int sh = ((int) std::lround (args[1]) % 32 + 32) % 32;
            uint32_t r = (b << sh) | (b >> (32 - sh));
            v = bitsToSample ((int64_t) r, env->rep);
            return true;
        }
        if (name == "rms" || name == "peak" || name == "zcr" || name == "centroid" || name == "flux"
            || name == "corr" || name == "crest" || name == "entropy" || name == "periodicity")
        {
            // windowed analysis is applied by PixelOps; here approximate from neighbors of x
            const int win = args.size() >= 2 ? juce::jmax (1, (int) std::lround (args[1]))
                          : (args.size() == 1 ? juce::jmax (1, (int) std::lround (args[0])) : 64);
            const int center = env->n;
            double acc = 0, pk = 0; int zc = 0;
            float prev = 0;
            const int c = env->channel;
            for (int k = 0; k < win; ++k)
            {
                const float s = readBuf (env->x, c, center - win / 2 + k, *env);
                acc += (double) s * s;
                pk = std::max (pk, (double) std::abs (s));
                if (k > 0 && ((prev >= 0) != (s >= 0))) ++zc;
                prev = s;
            }
            if (name == "rms") v = std::sqrt (acc / win);
            else if (name == "peak") v = pk;
            else if (name == "crest") v = pk / juce::jmax (1.0e-12, std::sqrt (acc / win));
            else if (name == "zcr") v = (double) zc / win;
            else if (name == "entropy")
            {
                int bins[8] {};
                for (int k = 0; k < win; ++k)
                {
                    const float s = juce::jlimit (-1.0f, 0.999f, readBuf (env->x, c, center - win / 2 + k, *env));
                    bins[juce::jlimit (0, 7, (int) ((s + 1.0f) * 4.0f))]++;
                }
                double h = 0;
                for (int b : bins) if (b) { const double p = (double) b / win; h -= p * std::log2 (p); }
                v = h;
            }
            else if (name == "corr")
            {
                double num = 0, dl = 0, dr = 0;
                for (int k = 0; k < win; ++k)
                {
                    const double L = readBuf (env->x, 0, center - win / 2 + k, *env);
                    const double R = readBuf (env->x, 1, center - win / 2 + k, *env);
                    num += L * R; dl += L * L; dr += R * R;
                }
                v = num / juce::jmax (1.0e-12, std::sqrt (dl * dr));
            }
            else if (name == "periodicity")
            {
                double best = 0;
                for (int lag = 2; lag < win / 2; ++lag)
                {
                    double num = 0, d1 = 0, d2 = 0;
                    for (int k = 0; k < win - lag; ++k)
                    {
                        const double a0 = readBuf (env->x, c, center - win / 2 + k, *env);
                        const double b0 = readBuf (env->x, c, center - win / 2 + k + lag, *env);
                        num += a0 * b0; d1 += a0 * a0; d2 += b0 * b0;
                    }
                    best = std::max (best, num / juce::jmax (1.0e-12, std::sqrt (d1 * d2)));
                }
                v = best;
            }
            else
            {
                // centroid / flux crude proxies from first difference energy
                double e = 0, dsum = 0;
                for (int k = 1; k < win; ++k)
                {
                    const float s0 = readBuf (env->x, c, center - win / 2 + k - 1, *env);
                    const float s1 = readBuf (env->x, c, center - win / 2 + k, *env);
                    dsum += std::abs (s1 - s0);
                    e += (double) s1 * s1;
                }
                v = name == "flux" ? dsum / win : (dsum / juce::jmax (1.0e-9, e));
            }
            return true;
        }
        return fail ("unknown function " + name);
    }

    bool parsePrimary (double& v)
    {
        skip();
        if (eat ('('))
        {
            if (! parseOr (v)) return false;
            if (! eat (')')) return fail ("expected )");
            return true;
        }
        if (std::isdigit ((unsigned char) s[i]) || s[i] == '.')
        {
            char* end = nullptr;
            v = std::strtod (s + i, &end);
            if (end == s + i) return fail ("bad number");
            i = (size_t) (end - s);
            return true;
        }
        juce::String name;
        if (! parseName (name)) return fail ("unexpected character");
        skip();
        if (s[i] == '(')
        {
            std::vector<double> args;
            if (! parseArgs (args)) return false;
            return callFn (name, args, v);
        }
        if (s[i] == '[')
        {
            ++i;
            double idx = 0;
            if (! parseOr (idx)) return false;
            if (! eat (']')) return fail ("expected ]");
            return lookupIndexed (name, idx, v);
        }
        if (name == "x") { v = (useScalar && env->x == nullptr) ? scalarX : readBuf (env->x, env->channel, env->n, *env); return true; }
        if (name == "y") { v = env->yBuf != nullptr ? readBuf (env->yBuf, env->channel, env->n, *env) : env->prev; return true; }
        if (name == "z") { v = readBuf (env->z, env->channel, env->n, *env); return true; }
        if (name == "n") { v = (double) env->n; return true; }
        if (name == "N") { v = (double) env->N; return true; }
        if (name == "sr") { v = env->sr; return true; }
        if (name == "prev") { v = env->prev; return true; }
        if (name == "next") { v = readBuf (env->x, env->channel, env->n + 1, *env); return true; }
        if (name == "a") { v = env->a; return true; }
        if (name == "b") { v = env->b; return true; }
        if (name == "i") { v = useScalar ? scalarI : (double) env->channel; return true; }
        if (name == "seed") { v = (double) env->seed; return true; }
        if (name == "pi") { v = juce::MathConstants<double>::pi; return true; }
        if (env->series.count (name)) { v = readSeries (*env, name, env->n); return true; }
        return fail ("unknown name " + name);
    }
};

bool runParser (const juce::String& expr, Parser& p, double& out)
{
    const auto utf8 = expr.toStdString();
    p.s = utf8.c_str();
    if (! p.parse (out)) return false;
    p.skip();
    if (p.s[p.i] != 0) { p.error = "trailing characters"; return false; }
    if (! std::isfinite (out)) { p.error = "non-finite result"; return false; }
    return true;
}
} // namespace

bool evalFormula (const juce::String& expr, double x, double n, double a, double i, double& out, juce::String& error)
{
    FormulaEnv env;
    env.n = (int) std::lround (n);
    env.a = a;
    env.N = 1;
    Parser p;
    p.env = &env;
    p.useScalar = true;
    p.scalarX = x;
    p.scalarI = i;
    if (! runParser (expr, p, out)) { error = p.error; return false; }
    return true;
}

bool evalExpr (const juce::String& expr, FormulaEnv& env, double& out, juce::String& error)
{
    Parser p;
    p.env = &env;
    p.useScalar = false;
    if (! runParser (expr, p, out)) { error = p.error; return false; }
    return true;
}

bool validateExpr (const juce::String& expr, juce::String& error)
{
    FormulaEnv env;
    juce::AudioBuffer<float> dummy (1, 8);
    dummy.clear();
    env.x = &dummy;
    env.N = 8;
    double out = 0;
    return evalExpr (expr, env, out, error);
}
}
