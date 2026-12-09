// The physical family's shared kit (task PHY2; contract docs/physical-devices.md section 0, exact DSP docs/physical-dsp.md).
// Used by Prism (engine/core/dev_prism.h), Resonant Matter (rmat.cpp) and Filament (fila.cpp); the Cortex engine lane later
// reuses this file as it is (add to it, never rewrite it). Header only, std only: no allocation, lock or file access in any
// per-sample function here.
//
// Part 1 (with Prism): the dispersion chain (2nd-order all-pass sections placed by density, physical-dsp.md 1), the LR4
// band split, a one-pole, a DC blocker, a soft state limiter and a linear smoother.
// Part 2 (with Resonant Matter): exciters (Mallet, Pluck, Bow), a repeatable random generator, note names.
// Part 3 (with Filament): first-order all-pass and loop low pass phase helpers, the tuning all-pass solver, fold, Filament's
// pluck burst, the STK bow table.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>

namespace al {
namespace phy {

constexpr double kPi = 3.14159265358979323846;
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
inline double gainToDb(double g) { return g > 1e-10 ? 20.0 * std::log10(g) : -200.0; }
// flush a recursive state value that has fallen far below audibility (physical-dsp.md 1: a 1e-25 offset flush)
inline void flush(double& v) { v = (v + 1e-25) - 1e-25; }

// ---- the dispersion chain (physical-dsp.md 1, "Structure") ----
// One 2nd-order all-pass section, transposed direct form II, double state:
// H(z) = (a2 + a1 z^-1 + z^-2) / (1 + a1 z^-1 + a2 z^-2); y = a2 x + s1; s1' = a1 (x - y) + s2; s2' = x - a2 y.
struct Ap2 {
    double a1 = 0, a2 = 0, s1 = 0, s2 = 0;
    inline double tick(double x) { const double y = a2 * x + s1; s1 = a1 * (x - y) + s2; s2 = x - a2 * y; return y; }
    void reset() { s1 = s2 = 0; }
};

// The placement of K sections over a band (Pitch, Spread, Direction), with a frequency multiplier for the sweep.
// Writes the pole radius r[k] and angle th[k] (k = 0..K-1). Returns the band f1, f2 actually used.
struct DispBand { double f1, f2; };
inline DispBand dispPlace(int K, double pitch, double spreadPct, bool up, double fs, double mul, double* r, double* th) {
    const double w = std::max(0.25, 8.0 * spreadPct / 100.0);
    double f1 = pitch * std::pow(2.0, -w / 2) * mul, f2 = pitch * std::pow(2.0, w / 2) * mul;
    if (f2 > 0.45 * fs) { f1 = f1 * 0.45 * fs / f2; f2 = 0.45 * fs; }
    f1 = std::max(f1, 20.0);
    if (f2 < 1.19 * f1) f2 = 1.19 * f1;
    for (int k = 0; k < K; k++) {
        const double u = (k + 0.5) / K;
        double f, df;
        if (!up) { f = f1 * std::pow(f2 / f1, u); df = f * std::log(f2 / f1) / K; }
        else { f = std::sqrt(f1 * f1 + u * (f2 * f2 - f1 * f1)); df = (f2 * f2 - f1 * f1) / (2.0 * K * f); }
        r[k] = 1.0 - clampd(2 * kPi * df / fs, 2e-4, 0.9);
        th[k] = 2 * kPi * std::min(f, 0.49 * fs) / fs;
    }
    return {f1, f2};
}
inline void ap2Coef(double r, double th, Ap2& s) { s.a1 = -2.0 * r * std::cos(th); s.a2 = r * r; }
// the chain's group delay in seconds at f (analytic, physical-dsp.md 1)
inline double dispDelay(int K, const double* r, const double* th, double f, double fs) {
    const double w = 2 * kPi * f / fs; double t = 0;
    for (int k = 0; k < K; k++) {
        const double rr = r[k], q = 1 - rr * rr;
        t += q / (1 + rr * rr - 2 * rr * std::cos(w - th[k])) + q / (1 + rr * rr - 2 * rr * std::cos(w + th[k]));
    }
    return t / fs;
}

// ---- small filters ----
// 2nd-order Butterworth low or high pass (RBJ, Q = 1/sqrt 2), transposed direct form II; LR4 = two in series
struct Bw2 {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void make(double f, double fs, bool hp) {
        const double w = 2 * kPi * clampd(f, 5.0, fs * 0.45) / fs, cs = std::cos(w), al = std::sin(w) / (2 * 0.70710678118654752), a0 = 1 + al;
        if (hp) { b0 = (1 + cs) / 2 / a0; b1 = -(1 + cs) / a0; } else { b0 = (1 - cs) / 2 / a0; b1 = (1 - cs) / a0; }
        b2 = b0; a1 = -2 * cs / a0; a2 = (1 - al) / a0;
    }
    inline double tick(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};
struct Lr4 {
    Bw2 a, b;
    void make(double f, double fs, bool hp) { a.make(f, fs, hp); b.make(f, fs, hp); }
    inline double tick(double x) { return b.tick(a.tick(x)); }
    void reset() { a.reset(); b.reset(); }
};
// one-pole low pass, coefficient 1 - exp(-2 pi f / fs)
struct OnePole {
    double c = 1, y = 0;
    void make(double f, double fs) { c = 1 - std::exp(-2 * kPi * f / fs); }
    inline double tick(double x) { y += c * (x - y); return y; }
    void reset() { y = 0; }
};
// DC blocker (the kit's output stage): y = x - x1 + R y1, R from a 10 Hz corner
struct DcBlock {
    double R = 0.9987, x1 = 0, y1 = 0;
    void make(double fs) { R = std::exp(-2 * kPi * 10.0 / fs); }
    inline double tick(double x) { const double y = x - x1 + R * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};
// the kit's safety on an internal state: transparent under 'knee', bends smoothly towards 'ceil' above it; never blows up
inline double softLimit(double x, double knee, double ceil) {
    const double a = std::fabs(x);
    if (a <= knee) return x;
    const double room = ceil - knee, over = a - knee;
    return std::copysign(knee + room * over / (over + room), x);
}
// a linear ramp to a target over n samples (knob changes without zipper)
struct Ramp {
    double v = 0, step = 0; int left = 0;
    void to(double t, int n) { if (n <= 0) { v = t; left = 0; step = 0; return; } step = (t - v) / n; left = n; }
    void snap(double t) { v = t; left = 0; step = 0; }
    inline double next() { if (left > 0) { v += step; left--; } return v; }
};

// ==== Part 2 (with Resonant Matter): exciters and helpers (physical-dsp.md 2, "Exciters") ====
// a small fixed random generator (xorshift64*), seeded per instance or per note: renders are repeatable
struct Rng {
    uint64_t s = 0x9E3779B97F4A7C15ull;
    void seed(uint64_t v) { s = v ? v : 0x9E3779B97F4A7C15ull; }
    inline double uni() { s ^= s >> 12; s ^= s << 25; s ^= s >> 27; return ((s * 2685821657736338717ull) >> 11) * (1.0 / 9007199254740992.0); }
    inline double white() { return 2 * uni() - 1; }
    inline double gauss() { double u = uni(); if (u < 1e-300) u = 1e-300; return std::sqrt(-2 * std::log(u)) * std::cos(2 * kPi * uni()); }
};
// Mallet: a raised cosine of W = round(8 ms x 0.02^(Hardness/100) x fs) samples (at least 2), unit energy (a soft one is
// darker, not quieter). Started on a note, read one sample per tick.
struct Mallet {
    int W = 0, k = 0; double norm = 0, amp = 0;
    void start(double hardPct, double vel, double fs) {
        W = std::max(2, (int)std::lround(8e-3 * std::pow(0.02, hardPct / 100.0) * fs));
        double e2 = 0; for (int i = 0; i < W; i++) { const double e = 1 - std::cos(2 * kPi * i / W); e2 += e * e; }
        norm = 1 / std::sqrt(e2); amp = vel; k = 0;
    }
    inline double tick() { if (k >= W) return 0; const double e = (1 - std::cos(2 * kPi * k / W)) * norm * amp; k++; return e; }
    bool done() const { return k >= W; }
};
// Pluck: 4 ms of Hann-windowed noise, a one-pole low pass at 2000 x 6^(Hardness/100) Hz, the position comb e[n] - e[n - D]
// (D = round(Strike/100 x fs / f0)), unit energy. Made into a fixed buffer at note-on (fs up to 192 kHz: 768 samples).
struct Pluck {
    static constexpr int kMax = 1024;
    float b[kMax]; int n = 0, k = 0;
    void start(double hardPct, double strikePct, double f0, double vel, double fs, Rng& rng) {
        n = std::min(kMax, (int)(fs * 0.004)); k = 0;
        double e[kMax]; const double a = 1 - std::exp(-2 * kPi * 2000 * std::pow(6.0, hardPct / 100) / fs); double z = 0;
        for (int i = 0; i < n; i++) { const double h = n > 1 ? 0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1)) : 1; z += a * (rng.gauss() * h - z); e[i] = z; }
        const int D = std::max(1, (int)std::lround(strikePct / 100 * fs / std::max(1.0, f0)));
        double e2 = 0, o[kMax];
        for (int i = 0; i < n; i++) { o[i] = e[i] - (i >= D ? e[i - D] : 0); e2 += o[i] * o[i]; }
        const double g = vel / (std::sqrt(e2) + 1e-9);
        for (int i = 0; i < n; i++) b[i] = (float)(o[i] * g);
    }
    inline double tick() { return k < n ? (double)b[k++] : 0.0; }
    bool done() const { return k >= n; }
};
// Bow: the friction force for a relative speed dv (sticking when slow, sliding when fast, smooth and odd), times the bow gain
// 0.3; P = 0.02 + 0.5 Pressure/100 (modal.py friction(), BOWG). The bow's own speed: 0.02 + 0.3 Speed/100.
inline double bowForce(double dv, double P) { return 0.3 * P * (0.3 + 0.5 * std::exp(-std::fabs(dv) / 0.08)) * std::tanh(dv / 0.01); }
inline double bowPress(double pct) { return 0.02 + 0.5 * pct / 100; }
inline double bowSpeed(double pct) { return 0.02 + 0.3 * pct / 100; }
// a note name ('C3', 'F#2', 'Bb-1') or a number -> MIDI note (C3 = 60, as the app's piano roll); -1 when unreadable
inline int noteOfName(const char* s) {
    if (!s || !*s) return -1;
    static const int base[7] = {9, 11, 0, 2, 4, 5, 7};   // A B C D E F G
    const char c0 = (char)(*s >= 'a' && *s <= 'g' ? *s - 32 : *s);
    if (c0 < 'A' || c0 > 'G') { char* e = nullptr; const long v = std::strtol(s, &e, 10); return (e && *e == 0) ? (int)clampd((double)v, 0, 127) : -1; }
    int n = base[c0 - 'A']; s++;
    if (*s == '#') { n++; s++; } else if (*s == 'b') { n--; s++; }
    char* e = nullptr; const long oct = std::strtol(s, &e, 10); if (e == s) return -1;
    return (int)clampd((double)(n + (oct + 2) * 12), 0, 127);
}

// ==== Part 3 (with Filament): waveguide helpers (physical-dsp.md 3) ====
// phase (radians, <= 0) and phase delay (samples) of the first-order all-pass (a + z^-1) / (1 + a z^-1), |a| < 1
inline double ap1Phase(double a, double w) { return -w + 2 * std::atan(a * std::sin(w) / (1 + a * std::cos(w))); }
inline double ap1Delay(double a, double w) { return -ap1Phase(a, w) / w; }
inline double ap1Group(double a, double w) { return (1 - a * a) / (1 + 2 * a * std::cos(w) + a * a); }
// the one-pole loop low pass (1 - c) / (1 - c z^-1): phase, phase delay, group delay, magnitude
inline double lp1Phase(double c, double w) { return -std::atan(c * std::sin(w) / (1 - c * std::cos(w))); }
inline double lp1Delay(double c, double w) { return -lp1Phase(c, w) / w; }
inline double lp1Group(double c, double w) { return (c * std::cos(w) - c * c) / (1 - 2 * c * std::cos(w) + c * c); }
inline double lp1Mag(double c, double w) { return (1 - c) / std::sqrt(1 - 2 * c * std::cos(w) + c * c); }
// the tuning all-pass coefficient whose phase delay at w0 is d samples (d in 0.5..1.5), by bisection on [-0.45, 0.6]
inline double ap1ForDelay(double d, double w0) {
    double lo = -0.45, hi = 0.6;   // the delay falls as the coefficient rises
    for (int i = 0; i < 52; i++) { const double m = 0.5 * (lo + hi); if (ap1Delay(m, w0) > d) lo = m; else hi = m; }
    return 0.5 * (lo + hi);
}
// a position folded back into 0..1 (Filament's Length: x mod 2, mirrored above 1)
inline double fold01(double x) { x = std::fmod(x, 2.0); if (x < 0) x += 2; return x > 1 ? 2 - x : x; }
// Filament's pluck: 3 ms of Hann-windowed noise (numpy's symmetric window), a one-pole low pass at 1500 x 8^(Hardness/100) Hz,
// unit energy, no comb (the junction position is the comb). A fixed buffer made at note-on.
struct PluckBurst {
    static constexpr int kMax = 1024;
    float b[kMax]; int n = 0, k = 0;
    void start(double hardPct, double vel, double fs, Rng& rng) {
        n = std::min(kMax, (int)(fs * 0.003)); k = 0;
        double e[kMax], e2 = 0, z = 0; const double a = 1 - std::exp(-2 * kPi * 1500 * std::pow(8.0, hardPct / 100) / fs);
        for (int i = 0; i < n; i++) { const double h = n > 1 ? 0.5 - 0.5 * std::cos(2 * kPi * i / (n - 1)) : 1; z += a * (rng.gauss() * h - z); e[i] = z; e2 += z * z; }
        const double g = vel / (std::sqrt(e2) + 1e-9);
        for (int i = 0; i < n; i++) b[i] = (float)(e[i] * g);
    }
    inline double tick() { return k < n ? (double)b[k++] : 0.0; }
    bool done() const { return k >= n; }
};
// the STK bow table: T = min(1, (|dv slope| + 0.75)^-4), slope = 5 - 4 P, P = 0.1 + 0.8 Pressure/100; the string bow's
// own speed 0.05 + 0.4 Speed/100 (physical-dsp.md 3, step 2)
inline double stkBow(double dv, double P) { const double s = std::fabs(dv * (5.0 - 4.0 * P)) + 0.75; const double s2 = s * s; return std::min(1.0, 1.0 / (s2 * s2)); }
inline double stkBowPress(double pct) { return 0.1 + 0.8 * pct / 100; }
inline double stkBowSpeed(double pct) { return 0.05 + 0.4 * pct / 100; }

}  // namespace phy
}  // namespace al
