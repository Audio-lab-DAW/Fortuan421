// task NP 19 (lane V, 5 Dec): script devices (task XT-EX6's "script" in a device file, the small language of
// docs/script-language.md) in 421Brain, device type "xs". The page plays such a device with a worklet that runs JavaScript
// its own compiler (xtScCompile) wrote. This engine runs no user text and no JavaScript: the page compiles the same script
// (xtScLex and xtScParser, then its block 'task NP 19', npXsGen) into a small list of NUMBERS for a stack machine, and this
// file checks that list and runs it.
//
// What the page sends: p = {
//   c:  the program as JSON text {"nv": variables, "np": knobs, "k": [constants], "i": [init ops], "b": [block ops], "s": [sample ops]},
//   v:  the knob values (clamped to their ranges by the page, in the order of the script's param lines),
//   rs: a counter the page raises when Reset safety is pressed }.
//
// The ops (an op code, then its operands, all whole numbers):
//   1 k CONST    2 i LDV   3 i STV   4 i LDP   5 IN0   6 IN1   7 LDO0   8 LDO1   9 STO0   10 STO1   11 SR
//   12 MEMLD (index popped, ToInt32 & mask)   13 MEMST (value, then index popped)   14 NEG   15 NOT (x == 0 ? 1 : 0)
//   16 + 17 - 18 * 19 / 20 % 21 < 22 > 23 <= 24 >= 25 == 26 != 27 && 28 || (all give 1 or 0 like the page's JavaScript)
//   30 f CALL (f: sin cos tan tanh atan abs sqrt exp log floor ceil round sign min max pow clamp blend db noise, by index)
//   40 a JZ (jump to a when the popped value is exactly 0)   41 a JMP   42 d n LOOP (counter d = n)   43 d a NEXT (--counter d > 0: jump to a)
// The check before anything runs: every op known, operands in range, the stack never below 0 nor above 64 and empty at every
// jump and at its target, jumps forward except NEXT, loops 1..64 and 3 deep at most, at most 4096 ops per section, and the
// steps a sample can take (loops multiplied out) at most 4000 (the page refuses above 2000). A program that fails the
// check is left out: the device passes its input untouched (still through the safety stage).
//
// How it runs, as the page's worklet (xtScHost): blocks of 128 frames; the knobs glide (20 ms) and then follow at 0.3 per
// block; the first block sets them and runs init:; every block runs block:, every frame sample: with in0/in1 and out0/out1
// (out = in until set); outputs above 8 are clamped, a broken number (NaN) gives silence for that frame and then clears the
// variables and the memory (Float32, 131072) and runs init: again; a block that takes more than 1.5 times its own duration
// counts a strike, 6 strikes and the script is bypassed until Reset safety. noise() is a seeded xorshift (bounces equal).
// Then the safety stage (dev_xu.h's Safety, XT_SG ported) ALWAYS runs on the output.
// Close in sound, not bit for bit (streamline N1). Written for Fortuan 4:2:1; no third-party code.
#pragma once
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "dev_shape.h"
#include "dev_xu.h"
#include "device.h"
#include "json_value.h"

namespace al {
namespace xs {

enum Op {
    CONST = 1, LDV, STV, LDP, IN0, IN1, LDO0, LDO1, STO0, STO1, SR, MEMLD, MEMST, NEG, NOT,
    ADD = 16, SUB, MUL, DIV, MOD, LT, GT, LE, GE, EQ, NE, AND, OR,
    CALL = 30, JZ = 40, JMP = 41, LOOP = 42, NEXT = 43
};
static constexpr int NFN = 20;   // sin cos tan tanh atan abs sqrt exp log floor ceil round sign min max pow clamp blend db noise
inline int fnArgs(int f) { static const int A[NFN] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 1, 0}; return f >= 0 && f < NFN ? A[f] : -1; }
static constexpr int MEM = 131072, STACK = 64, MAXOPS = 4096, MAXSTEPS = 4000;

// JavaScript's ToInt32 (for mem[x & mask])
inline int32_t toInt32(double x) {
    if (!std::isfinite(x)) return 0;
    double t = std::trunc(x);
    t = std::fmod(t, 4294967296.0); if (t < 0) t += 4294967296.0;
    return (int32_t)(uint32_t)t;
}
inline double jsRound(double x) { if (!std::isfinite(x)) return x; const double r = std::floor(x); return x - r >= .5 ? r + 1 : r; }
inline double jsPow(double a, double b) { if (std::isnan(b)) return NAN; if ((a == 1 || a == -1) && std::isinf(b)) return NAN; return std::pow(a, b); }
inline double jsMin(double a, double b) { return (std::isnan(a) || std::isnan(b)) ? NAN : (a < b ? a : b); }
inline double jsMax(double a, double b) { return (std::isnan(a) || std::isnan(b)) ? NAN : (a > b ? a : b); }
inline double jsSign(double x) { return x > 0 ? 1 : x < 0 ? -1 : x; }

struct Prog {
    int nv = 0, np = 0;
    std::vector<double> k;
    std::vector<int> sec[3];   // init, block, sample
    bool ok = false;
    long steps = 0;            // the most a sample: section can take

    // the check (see the top of the file); also counts the steps of a section, loops multiplied out
    bool verify(const std::vector<int>& c, long& steps) const {
        if (c.size() > (size_t)MAXOPS) return false;
        const int n = (int)c.size();
        std::vector<char> start(n + 1, 0), target(n + 1, 0);
        std::vector<int> depthAt(n + 1, -1);
        int d = 0, loopDepth = 0; std::vector<std::pair<int, long>> loops;   // (start of its body, steps before it)
        steps = 0; long mult = 1; std::vector<long> mults;
        for (int i = 0; i < n;) {
            start[i] = 1; depthAt[i] = d;
            const int op = c[i];
            auto arg = [&](int j) { return i + j < n ? c[i + j] : -999999; };
            int len = 1, pop = 0, push = 0;
            switch (op) {
                case CONST: len = 2; push = 1; if (arg(1) < 0 || arg(1) >= (int)k.size()) return false; break;
                case LDV: case STV: len = 2; if (arg(1) < 0 || arg(1) >= nv) return false; if (op == LDV) push = 1; else pop = 1; break;
                case LDP: len = 2; push = 1; if (arg(1) < 0 || arg(1) >= np) return false; break;
                case IN0: case IN1: case LDO0: case LDO1: case SR: push = 1; break;
                case STO0: case STO1: pop = 1; break;
                case MEMLD: pop = 1; push = 1; break;
                case MEMST: pop = 2; break;
                case NEG: case NOT: pop = 1; push = 1; break;
                case CALL: { len = 2; const int a = fnArgs(arg(1)); if (a < 0) return false; pop = a; push = 1; break; }
                case JZ: case JMP: {
                    len = 2; pop = op == JZ ? 1 : 0; const int t = arg(1);
                    if (t <= i || t > n) return false;
                    target[t] = 1; break;
                }
                case LOOP: {
                    len = 3; const int ld = arg(1), cnt = arg(2);
                    if (ld != loopDepth + 1 || ld > 3 || cnt < 1 || cnt > 64 || d != 0) return false;
                    loopDepth = ld; loops.push_back({i + 3, steps}); mults.push_back(mult); mult *= cnt; target[i + 3] = 1;
                    break;
                }
                default:
                    if (op >= ADD && op <= OR) { pop = 2; push = 1; break; }
                    if (op == NEXT) {
                        len = 3; const int ld = arg(1), t = arg(2);
                        if (ld != loopDepth || ld < 1 || loops.empty() || t != loops.back().first || d != 0) return false;
                        loops.pop_back(); mult = mults.back(); mults.pop_back(); loopDepth--;
                        break;
                    }
                    return false;
            }
            if (i + len > n) return false;
            d -= pop; if (d < 0) return false;
            d += push; if (d > STACK) return false;
            if ((op == JZ || op == JMP) && d != 0) return false;
            steps += mult;
            i += len;
        }
        if (loopDepth != 0 || d != 0) return false;
        start[n] = 1; depthAt[n] = 0;
        for (int i = 0; i <= n; i++) if (target[i] && (!start[i] || depthAt[i] != 0)) return false;
        return true;
    }
    bool parse(const std::string& s) {
        ok = false; JValue g; std::string err;
        if (!parseJson(s, g, err) || g.t != JValue::Object) return false;
        nv = (int)g["nv"].num(0); np = (int)g["np"].num(0);
        if (nv < 1 || nv > 256 || np < 0 || np > 16) return false;
        k.clear(); const JValue& kk = g["k"];
        if (kk.t == JValue::Array) { if (kk.a.size() > 4096) return false; for (const JValue& e : kk.a) k.push_back(e.num(0)); }
        static const char* S[3] = {"i", "b", "s"};
        long st[3] = {0, 0, 0};
        for (int j = 0; j < 3; j++) {
            sec[j].clear(); const JValue& a = g[S[j]];
            if (a.t == JValue::Array) { if (a.a.size() > (size_t)MAXOPS) return false; for (const JValue& e : a.a) { const double x = e.num(-1e9); if (x != std::floor(x) || std::fabs(x) > 1e6) return false; sec[j].push_back((int)x); } }
            if (!verify(sec[j], st[j])) return false;
        }
        steps = st[2] + (st[1] + 127) / 128;
        if (st[2] > MAXSTEPS) return false;
        ok = true; return true;
    }
};

struct XsDevice : shape::GridDevice {
    static constexpr int Q = 128;
    Prog P;
    std::string cs_;
    std::vector<double> v, pTgt, pGl, pCur;
    std::vector<float> m = std::vector<float>(MEM, 0.f);
    double stack[STACK + 4];
    int cnt[4] = {0, 0, 0, 0};
    double in0 = 0, in1 = 0, out0 = 0, out1 = 0;
    uint32_t rng = 0x9E3779B9u;
    bool first = true, byp = false;
    double strk = 0, rs_ = 0;
    long nan_ = 0, trips_ = 0;
    xu::Safety sg;

    explicit XsDevice(RenderContext& c) : GridDevice(c, (unsigned)Q) { sg.prepare(c.sampleRate); }
    bool keepsMono() const override { return false; }
    bool built = false;
    void ready() override { built = true; apply(); }
    void ensure() override { if (!built) { built = true; apply(); } }
    void set(const JValue& np) override { Processor::set(np); built = true; apply(); }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"gr", sg.grSeen}, {"nan", (double)(nan_ + sg.nan)}, {"trips", (double)sg.nTrips}, {"muted", (sg.mute > 0 || sg.held) ? 1.0 : 0.0},
                {"held", sg.held ? 1.0 : 0.0}, {"trip", byp ? 1.0 : 0.0}, {"ops", (double)(P.ok ? P.steps : 0)}, {"ok", P.ok ? 1.0 : 0.0}};
    }
    void apply() {
        const JValue& c = p.at("c");
        if (c.t == JValue::String && c.s != cs_) {
            cs_ = c.s; P.parse(c.s);
            v.assign(std::max(1, P.nv), 0.0); std::fill(m.begin(), m.end(), 0.f);
            pTgt.assign(std::max(1, P.np), 0.0); pGl.assign(pTgt.size(), 0.0); pCur.assign(pTgt.size(), 0.0);
            first = true; byp = false; strk = 0;
        }
        const JValue& vv = p.at("v");
        if (vv.t == JValue::Array) for (size_t j = 0; j < vv.a.size() && j < pTgt.size(); j++) { const double x = vv.a[j].num(0); if (std::isfinite(x)) pTgt[j] = x; }
        const double r = p.nnNum("rs", 0);
        if (r != rs_) { rs_ = r; sg.reset(); byp = false; strk = 0; nan_ = 0; }
    }
    double noise() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (double)rng / 2147483648.0 - 1; }
    double call(int f, double* a) {
        switch (f) {
            case 0: return std::sin(a[0]); case 1: return std::cos(a[0]); case 2: return std::tan(a[0]); case 3: return std::tanh(a[0]);
            case 4: return std::atan(a[0]); case 5: return std::fabs(a[0]); case 6: return std::sqrt(a[0]); case 7: return std::exp(a[0]);
            case 8: return std::log(a[0]); case 9: return std::floor(a[0]); case 10: return std::ceil(a[0]); case 11: return jsRound(a[0]);
            case 12: return jsSign(a[0]); case 13: return jsMin(a[0], a[1]); case 14: return jsMax(a[0], a[1]); case 15: return jsPow(a[0], a[1]);
            case 16: return a[0] < a[1] ? a[1] : a[0] > a[2] ? a[2] : a[0];   // f_clamp(x,a,b): x<a?a:x>b?b:x
            case 17: return a[0] + (a[1] - a[0]) * a[2];
            case 18: return std::pow(10, a[0] / 20); case 19: return noise();
        }
        return 0;
    }
    // one section, checked by Prog::verify
    void exec(const std::vector<int>& c) {
        const int* o = c.data(); const int n = (int)c.size(); int sp = 0; double* S = stack; const double* K = P.k.data();
        double* V = v.data(); const double* Pp = pCur.data(); float* M = m.data();
        for (int i = 0; i < n;) {
            switch (o[i]) {
                case CONST: S[sp++] = K[o[i + 1]]; i += 2; break;
                case LDV: S[sp++] = V[o[i + 1]]; i += 2; break;
                case STV: V[o[i + 1]] = S[--sp]; i += 2; break;
                case LDP: S[sp++] = Pp[o[i + 1]]; i += 2; break;
                case IN0: S[sp++] = in0; i++; break;
                case IN1: S[sp++] = in1; i++; break;
                case LDO0: S[sp++] = out0; i++; break;
                case LDO1: S[sp++] = out1; i++; break;
                case STO0: out0 = S[--sp]; i++; break;
                case STO1: out1 = S[--sp]; i++; break;
                case SR: S[sp++] = ctx.sampleRate; i++; break;
                case MEMLD: S[sp - 1] = M[toInt32(S[sp - 1]) & (MEM - 1)]; i++; break;
                case MEMST: { const double x = S[--sp]; const double a = S[--sp]; M[toInt32(a) & (MEM - 1)] = (float)x; i++; break; }
                case NEG: S[sp - 1] = -S[sp - 1]; i++; break;
                case NOT: S[sp - 1] = S[sp - 1] == 0 ? 1 : 0; i++; break;
                case CALL: { const int f = o[i + 1], a = fnArgs(f); sp -= a; const double r = call(f, S + sp); S[sp++] = r; i += 2; break; }
                case JZ: { const double x = S[--sp]; i = x == 0 ? o[i + 1] : i + 2; break; }
                case JMP: i = o[i + 1]; break;
                case LOOP: cnt[o[i + 1]] = o[i + 2]; i += 3; break;
                case NEXT: i = --cnt[o[i + 1]] > 0 ? o[i + 2] : i + 3; break;
                default: {
                    const double b = S[--sp], a = S[sp - 1]; double r;
                    switch (o[i]) {
                        case ADD: r = a + b; break; case SUB: r = a - b; break; case MUL: r = a * b; break; case DIV: r = a / b; break;
                        case MOD: r = std::fmod(a, b); break; case LT: r = a < b; break; case GT: r = a > b; break; case LE: r = a <= b; break;
                        case GE: r = a >= b; break; case EQ: r = a == b; break; case NE: r = a != b; break;
                        case AND: r = (a != 0 && b != 0); break; default: r = (a != 0 || b != 0);
                    }
                    S[sp - 1] = r; i++;
                }
            }
        }
    }
    void restart() { std::fill(v.begin(), v.end(), 0.0); std::fill(m.begin(), m.end(), 0.f); exec(P.sec[0]); }
    void block(float* L, float* R, double frame) override {
        (void)frame;
        if (P.ok && !byp) {
            const auto t0 = std::chrono::steady_clock::now();
            const double gl = std::exp(-(double)Q / (.02 * ctx.sampleRate));
            if (first) { pGl = pTgt; pCur = pTgt; restart(); first = false; }
            else for (size_t j = 0; j < pCur.size(); j++) { pGl[j] = pTgt[j] + (pGl[j] - pTgt[j]) * gl; pCur[j] += (pGl[j] - pCur[j]) * .3; }
            exec(P.sec[1]);
            long bad = 0;
            for (int i = 0; i < Q; i++) {
                in0 = L[i]; in1 = R[i]; out0 = in0; out1 = in1;
                exec(P.sec[2]);
                if (out0 == out0 && out1 == out1) { L[i] = (float)(out0 > 8 ? 8 : out0 < -8 ? -8 : out0); R[i] = (float)(out1 > 8 ? 8 : out1 < -8 ? -8 : out1); }
                else { bad++; L[i] = 0; R[i] = 0; }
            }
            if (bad) { nan_ += bad; restart(); }
            const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(), blk = Q / ctx.sampleRate;
            if (dt > blk * 1.5) { strk += 1; if (strk >= 6) { byp = true; trips_++; } }
            else if (strk > 0) strk -= .02;
        }
        sg.run(L, R, Q);
    }
};

}  // namespace xs
}  // namespace al
