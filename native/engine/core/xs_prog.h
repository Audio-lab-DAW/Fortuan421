// task NP 20 (lane V, 5 Dec): the program of a script (the small language of docs/script-language.md), shared by the
// script EFFECT device "xs" (dev_xs.h, task NP 19) and the script INSTRUMENT "xsi" (native/instruments/xs_inst.cpp,
// task NP 20). Moved here from dev_xs.h unchanged, plus:
//   - op 44 i LDI: an instrument's note value i (0 freq, 1 pitch, 2 vel, 3 gate, 4 age, 5 rel), only in a program marked
//     "inst":1 (an effect's program with op 44 is refused, an instrument's with IN0/IN1 too);
//   - Vm: the stack machine itself (was XsDevice::exec/call/noise), with its memory mask (131072 for an effect, 16384 for an
//     instrument's voice, as the page's XT_SC.MEM and MEMI).
// Depends on json_value.h only (the instruments' object library includes it). Written for Fortuan 4:2:1; no third-party code.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "json_value.h"

namespace al {
namespace xs {

enum Op {
    CONST = 1, LDV, STV, LDP, IN0, IN1, LDO0, LDO1, STO0, STO1, SR, MEMLD, MEMST, NEG, NOT,
    ADD = 16, SUB, MUL, DIV, MOD, LT, GT, LE, GE, EQ, NE, AND, OR,
    CALL = 30, JZ = 40, JMP = 41, LOOP = 42, NEXT = 43, LDI = 44
};
static constexpr int NFN = 20;   // sin cos tan tanh atan abs sqrt exp log floor ceil round sign min max pow clamp blend db noise
inline int fnArgs(int f) { static const int A[NFN] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 1, 0}; return f >= 0 && f < NFN ? A[f] : -1; }
static constexpr int MEM = 131072, MEMI = 16384, STACK = 64, MAXOPS = 4096, MAXSTEPS = 4000;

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
    bool inst = false, mono = false;   // task NP 20: an instrument's program (sections note, block, sample) and whether it sets out1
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
                case IN0: case IN1: if (inst) return false; push = 1; break;
                case LDO0: case LDO1: case SR: push = 1; break;
                case LDI: len = 2; push = 1; if (!inst || arg(1) < 0 || arg(1) > 5) return false; break;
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
        inst = g["inst"].num(0) == 1; mono = g["mono"].num(0) == 1;
        if (nv < 1 || nv > 256 || np < 0 || np > 16) return false;
        k.clear(); const JValue& kk = g["k"];
        if (kk.t == JValue::Array) { if (kk.a.size() > 4096) return false; for (const JValue& e : kk.a) k.push_back(e.num(0)); }
        static const char* S[3] = {"i", "b", "s"};   // an instrument's note: section comes as "i" too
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

// the stack machine (task NP 19's XsDevice::exec, call and noise, moved here unchanged; LDI added)
struct Vm {
    double* V = nullptr; const double* Pp = nullptr; float* M = nullptr; int mask = MEM - 1;
    double in0 = 0, in1 = 0, out0 = 0, out1 = 0, sr = 48000;
    const double* iv = nullptr;   // an instrument's note values: freq pitch vel gate age rel
    uint32_t rng = 0x9E3779B9u;
    int cnt[4] = {0, 0, 0, 0};
    double stack[STACK + 4];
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
    void exec(const std::vector<int>& c, const double* K) {
        const int* o = c.data(); const int n = (int)c.size(); int sp = 0; double* S = stack;
        double* V_ = V; const double* Pp_ = Pp; float* M_ = M; const int mk = mask;
        for (int i = 0; i < n;) {
            switch (o[i]) {
                case CONST: S[sp++] = K[o[i + 1]]; i += 2; break;
                case LDV: S[sp++] = V_[o[i + 1]]; i += 2; break;
                case STV: V_[o[i + 1]] = S[--sp]; i += 2; break;
                case LDP: S[sp++] = Pp_[o[i + 1]]; i += 2; break;
                case IN0: S[sp++] = in0; i++; break;
                case IN1: S[sp++] = in1; i++; break;
                case LDO0: S[sp++] = out0; i++; break;
                case LDO1: S[sp++] = out1; i++; break;
                case STO0: out0 = S[--sp]; i++; break;
                case STO1: out1 = S[--sp]; i++; break;
                case SR: S[sp++] = sr; i++; break;
                case LDI: S[sp++] = iv ? iv[o[i + 1]] : 0; i += 2; break;
                case MEMLD: S[sp - 1] = M_[toInt32(S[sp - 1]) & mk]; i++; break;
                case MEMST: { const double x = S[--sp]; const double a = S[--sp]; M_[toInt32(a) & mk] = (float)x; i++; break; }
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
};

}  // namespace xs
}  // namespace al
