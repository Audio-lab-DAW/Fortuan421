// task NP 15b (lane V, alengine 0.62): the listening stage on what 421Brain plays.
//
// In the web engine every sound passes two listening stages after the master: the monitor section (mkMon/monSet: DC blocker,
// Mono check, Swap, balance, Dim) and the Reference panel's modes (ftr2Stage: Stereo, Mono, Side, Sub only, Small speaker).
// With 421Brain playing, the mix never reaches them, so the master strip's Mono, Swap and Dim and the panel's modes did nothing.
// This stage does the same on the device's thread, at the very end of what the project plays (after the master's meter
// samples, as the web engine's meters read the mix before MON). Exports, stems and bounces never pass it (they render
// elsewhere). The page sets it with {"cmd":"listen","mode":"stereo|mono|side|sub|small","mono":b,"swap":b,"bal":-100..100,
// "dim":b,"dc":b}. Stereo with nothing else on returns at once and touches no sample (bit for bit as before).
// A change dips the sound out and back in over 5 ms each way (no click; filters start fresh at the bottom of the dip).
// Written fresh (streamline N5/N6): RBJ biquads in double, the web's corner frequencies.
//
// task NP 18 (alengine 0.65): the safety limiter's ceiling (Settings > Audio: UI.limiter, UI.ceil; the web's limSet curve) runs
// first, as in the web engine (limiter, then MON): "ceil":dB in -24..0 with 'listen'; absent or null = off. A soft curve per
// sample: |x| up to k = 0.82 * ceiling passes untouched (the very same float), above it k + (c - k) * tanh((|x| - k) / (c - k)),
// so a peak bends smoothly towards the ceiling and never passes it. Unlike the web's table (which spans twice the input range and
// so also plays 6 dB louder), unity below the knee: the engine's level is not changed. A new ceiling, on or off, glides there
// (5 ms time constant; off = a ceiling of +12 dB that nothing reaches, then the stage stops), so a change never clicks.
#pragma once
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <string>

namespace al {
namespace np {

struct LBq {   // one RBJ biquad, direct form I in double
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void reset() { x1 = x2 = y1 = y2 = 0; }
    void set(int type, double f, double q, double gainDb, double sr) {   // 0 lowpass, 1 highpass, 2 peaking
        const double w = 2 * 3.141592653589793 * f / sr, c = std::cos(w), s = std::sin(w), al = s / (2 * q), A = std::pow(10.0, gainDb / 40);
        double B0, B1, B2, A0, A1, A2;
        if (type == 0) { B0 = (1 - c) / 2; B1 = 1 - c; B2 = (1 - c) / 2; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; }
        else if (type == 1) { B0 = (1 + c) / 2; B1 = -(1 + c); B2 = (1 + c) / 2; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al; }
        else { B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A; }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    inline double run(double x) {
        double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        if (std::fabs(y) < 1e-25) y = 0;   // no denormal stalls
        x2 = x1; x1 = x; y2 = y1; y1 = y; return y;
    }
};

// the settings packed in one word: bits 0-2 mode, 3 mono, 4 swap, 5 dim, 6 dc, 8-15 balance + 100
enum { LM_STEREO = 0, LM_MONO, LM_SIDE, LM_SUB, LM_SMALL };
inline int listenMode(const std::string& s) {
    static const char* N[] = {"stereo", "mono", "side", "sub", "small"};
    for (int i = 0; i < 5; i++) if (s == N[i]) return i;
    return -1;
}
inline uint32_t listenPack(int mode, bool mono, bool swap, bool dim, bool dc, int bal) {
    if (bal < -100) bal = -100; if (bal > 100) bal = 100;
    return (uint32_t)(mode & 7) | (mono ? 8u : 0u) | (swap ? 16u : 0u) | (dim ? 32u : 0u) | (dc ? 64u : 0u) | ((uint32_t)(bal + 100) << 8);
}
constexpr uint32_t kListenPlain = 100u << 8;   // stereo, nothing on, balance centre

// task NP 18: "ceil" of 'listen' as text (minijson keeps numbers as text): absent, null or false = off (NaN); else -24..0 dB
inline bool ceilParse(bool has, const std::string& t, double& out) {
    out = NAN; if (!has || t == "null" || t == "false") return true;
    char* e = nullptr; const double v = std::strtod(t.c_str(), &e);
    if (e == t.c_str() || *e || !(v >= -24 && v <= 0)) return false;
    out = v; return true;
}
constexpr int kCeilOff = 1;   // ceilWant: 1 = off, else the ceiling in hundredths of a dB (-2400..0)

struct Listen {
    std::atomic<uint32_t> want{kListenPlain};
    std::atomic<int> ceilWant{kCeilOff};
    static constexpr double kOffLvl = 4;               // "off" while gliding: +12 dB, far above anything that reaches the output
    int ceilCur = kCeilOff; bool lim = false;           // the device's thread only; lim: shaping (on, or gliding to off)
    double cc = kOffLvl, ccT = kOffLvl, ck = .82 * kOffLvl, rc = 0;   // the ceiling, its target and the knee, as linear levels
    inline void glide() { if (cc != ccT) { cc += (ccT - cc) * rc; if (std::fabs(cc - ccT) < 1e-7) cc = ccT; ck = .82 * cc; } }
    inline double shape(double x) const {
        const double a = std::fabs(x); if (a <= ck) return x;
        const double y = ck + (cc - ck) * std::tanh((a - ck) / (cc - ck)); return x < 0 ? -y : y;
    }
    std::atomic<uint64_t> changes{0};
    uint32_t cur = kListenPlain, next = kListenPlain;   // the device's thread only
    double env = 1; int phase = 0;                      // 0 steady, 1 dipping out, 2 coming back
    double sr = 0;
    LBq dcL, dcR, sub1, sub2, sm1, sm2, sm3, sm4, sm5;
    void setup(double rate) {
        sr = rate;
        dcL.set(1, 4, .6, 0, rate); dcR.set(1, 4, .6, 0, rate);
        sub1.set(0, 100, .7071, 0, rate); sub2.set(0, 100, .7071, 0, rate);
        sm1.set(1, 300, .7071, 0, rate); sm2.set(1, 300, .7071, 0, rate);
        sm3.set(0, 4500, .7071, 0, rate); sm4.set(0, 4500, .7071, 0, rate);
        sm5.set(2, 1800, .9, 4, rate);
        resetAll();
    }
    void resetAll() { dcL.reset(); dcR.reset(); sub1.reset(); sub2.reset(); sm1.reset(); sm2.reset(); sm3.reset(); sm4.reset(); sm5.reset(); }
    // the device's thread, right after the project's block: L and R in place
    void process(float* L, float* R, int n, double rate) {
        const uint32_t w = want.load(std::memory_order_relaxed);
        if (w != next) { next = w; if (phase == 0 && w != cur) phase = 1; else if (phase == 2) phase = 1; }
        const int cw = ceilWant.load(std::memory_order_relaxed);
        if (cw != ceilCur) { ceilCur = cw; ccT = cw == kCeilOff ? kOffLvl : std::pow(10.0, cw / 2000.0); lim = true; }
        rc = 1 - std::exp(-1 / (0.005 * rate));
        if (phase == 0 && cur == kListenPlain) {   // nothing on: not one sample touched (with the ceiling: only the peaks above its knee)
            if (lim) {
                for (int i = 0; i < n; i++) {
                    glide();
                    if (std::fabs(L[i]) > ck) L[i] = (float)shape(L[i]);
                    if (std::fabs(R[i]) > ck) R[i] = (float)shape(R[i]);
                }
                if (ceilCur == kCeilOff && cc == ccT) lim = false;
            }
            return;
        }
        if (rate != sr) setup(rate);
        const double step = 1.0 / (0.005 * rate);
        for (int i = 0; i < n; i++) {
            if (phase == 1) { env -= step; if (env <= 0) { env = 0; cur = next; resetAll(); phase = 2; } }
            else if (phase == 2) { if (next != cur) phase = 1; else { env += step; if (env >= 1) { env = 1; phase = 0; } } }
            double l = L[i], r = R[i];
            if (lim) { glide(); l = shape(l); r = shape(r); }   // task NP 18: the safety ceiling first, as the web engine's limiter before MON
            const uint32_t c = cur; const int mode = (int)(c & 7);
            if (c & 64) { l = dcL.run(l); r = dcR.run(r); }
            const double bal = ((int)((c >> 8) & 255) - 100) / 100.0, gl = std::fmin(1.0, 1 - bal), gr = std::fmin(1.0, 1 + bal);
            if (c & 8) { const double m = .5 * (l + r); l = gl * m; r = gr * m; }
            else if (c & 16) { const double t = l; l = gl * r; r = gr * t; }
            else { l *= gl; r *= gr; }
            if (c & 32) { l *= .178; r *= .178; }
            if (mode == LM_MONO) { l = r = .5 * (l + r); }
            else if (mode == LM_SIDE) { l = r = .5 * (l - r); }
            else if (mode == LM_SUB) { l = r = sub2.run(sub1.run(.5 * (l + r))); }
            else if (mode == LM_SMALL) { l = r = sm5.run(sm4.run(sm3.run(sm2.run(sm1.run(.5 * (l + r)))))); }
            if (phase) { l *= env; r *= env; }
            L[i] = (float)(l > 1 ? 1 : l < -1 ? -1 : l); R[i] = (float)(r > 1 ? 1 : r < -1 ? -1 : r);   // the small speaker's +4 dB may pass full scale
        }
        if (lim && ceilCur == kCeilOff && cc == ccT) lim = false;
    }
};

}  // namespace np
}  // namespace al
