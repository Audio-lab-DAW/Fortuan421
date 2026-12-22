// Small building blocks for the native instruments (task NB2). NB's shared toolkit (native/dsp/) has no filters,
// oscillators or envelopes yet; until it does, the instruments use these. When native/dsp/ has them, the
// instruments switch over and this file shrinks (see docs/lanes/nb2-next.md). Written fresh for AudioLab; the
// methods are textbook ones: the TPT state-variable filter (Zavalishin, "The Art of VA Filter Design", and
// Simper's SVF notes), PolyBLEP (Valimaki and Huovilainen), xorshift32 (Marsaglia). No third-party code.
#pragma once
#include "../dsp/al_filters.h"
#include <cmath>
#include <algorithm>
#include <cstdint>

namespace al {
namespace inst {
namespace dsp {

constexpr double PI = 3.14159265358979323846;
constexpr double TAU = 2 * PI;

inline double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double mtof(double n) { return 440.0 * std::pow(2.0, (n - 69.0) / 12.0); }
inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
// a value that has fallen this far is zero: keeps denormals out of the filters' state
inline double flush(double v) { return (v > -1e-20 && v < 1e-20) ? 0.0 : v; }

// white noise in [-1, 1), the same numbers every time for one seed
struct Noise {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
    double next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double)s * (2.0 / 4294967296.0) - 1.0; }
};

// the shared TPT state-variable filter, its cutoff kept over 5 Hz
struct Svf : al::dsp::Svf {
    void set(double fc, double Q, double sr) { al::dsp::Svf::set(std::max(fc, 5.0), Q, sr); }
};

// a peaking (bell) band from the SVF: x + (A^2 - 1) * k * bp, gain in dB (an approximation of a bell, fine here)
struct Bell {
    Svf f; double amt = 0;
    void set(double fc, double Q, double db, double sr) { f.set(fc, Q, sr); amt = dbToGain(db) - 1.0; }
    void reset() { f.reset(); }
    double tick(double x) { f.tick(x); return x + amt * f.bandNorm(); }
};

// PolyBLEP: the correction around a jump, t = phase in [0,1), dt = phase step
inline double blep(double t, double dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}
// band-limited oscillator: saw, square (pulse with width), triangle (integrated square), sine
struct Osc {
    enum Wave { Saw, Square, Triangle, Sine };
    double ph = 0, dt = 0, tri = 0, width = 0.5;
    void setFreq(double f, double sr) { dt = clamp(f / sr, 0.0, 0.45); }
    double tick(Wave w) {
        double y;
        const double t = ph;
        switch (w) {
            case Saw: y = 2.0 * t - 1.0 - blep(t, dt); break;
            case Square: case Triangle: {
                double t2 = t + (1.0 - width); if (t2 >= 1.0) t2 -= 1.0;
                y = (t < width ? 1.0 : -1.0) + blep(t, dt) - blep(t2, dt);
                if (w == Triangle) { tri = flush(dt * y * 4.0 + (1.0 - 0.0025) * tri); y = tri; }
                break;
            }
            default: y = std::sin(TAU * t); break;
        }
        ph += dt; if (ph >= 1.0) ph -= 1.0;
        return y;
    }
};

// a gain that follows its target in about `ms` milliseconds (one pole): settings move without clicks
struct Smooth {
    double v = 0, t = 0, c = 0;
    void init(double ms, double sr) { c = std::exp(-1.0 / (ms * 0.001 * sr)); }
    void snap(double x) { v = t = x; }
    double tick() { v = t + (v - t) * c; return v; }
};

// envelope of the drum sounds: linear up to `peak` in `att` s, then exponential down to `floor` at `dec` s, then
// done. Extra stages (the clap's bursts) are made by restarting it.
struct ExpEnv {
    double v = 0, up = 0, mul = 1, peak = 0, floorV = 0.0008; long n = 0, nAtt = 1, nEnd = 0; bool on = false;
    void start(double pk, double att, double dec, double sr, double fl = 0.0008) {
        peak = pk; floorV = fl; nAtt = std::max(1L, (long)std::lround(att * sr)); nEnd = std::max(nAtt + 1, (long)std::lround(dec * sr));
        up = pk / (double)nAtt; v = 0; n = 0; on = true;
        mul = std::pow(fl / std::max(1e-9, pk), 1.0 / (double)(nEnd - nAtt));
    }
    // from where it is now, down to `to` in `sec`
    void fall(double from, double to, double sec, double sr) {
        v = from; peak = from; nAtt = 0; n = 0; nEnd = std::max(1L, (long)std::lround(sec * sr)); floorV = to;
        mul = std::pow(std::max(1e-9, to) / std::max(1e-9, from), 1.0 / (double)nEnd); on = true;
    }
    double tick() {
        if (!on) return 0;
        if (n < nAtt) v += up; else v *= mul;
        if (++n >= nEnd) { on = false; double e = v; v = 0; return e; }
        return v;
    }
};

// 2x down: a halfband low pass (Kaiser-windowed sinc, 79 taps, beta 10.2: flat to 0.4 of the output rate, about
// 100 dB down from 0.6) that takes two inner samples and gives one. Latency: 39 inner samples = 19.5 output frames.
struct Halfband2x {
    static constexpr int L = 79, M = 39;
    double h[L]; double buf[2 * L] = {0}; int pos = 0;
    static double bi0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; if (t < 1e-17 * s) break; } return s; }
    Halfband2x() {
        const double be = 10.2, d = bi0(be); double sm = 0;
        for (int n = 0; n < L; n++) {
            const int m = n - M; const double r = (double)m / M, w = bi0(be * std::sqrt(std::max(0.0, 1 - r * r))) / d;
            const double sn = m == 0 ? .5 : (m % 2 == 0 ? 0 : std::sin(PI * m / 2) / (PI * m));
            h[n] = sn * w; sm += h[n];
        }
        for (double& x : h) x /= sm;
    }
    void reset() { for (double& x : buf) x = 0; pos = 0; }
    void push(double x) { buf[pos] = buf[pos + L] = x; pos = pos + 1 == L ? 0 : pos + 1; }
    // after two pushes: one output sample (only the odd taps and the centre are not zero)
    double out() const {
        const double* w = buf + pos;   // w[0] oldest .. w[L-1] newest
        double y = h[M] * w[L - 1 - M];
        for (int k = 0; k < L; k += 2) y += h[k] * w[L - 1 - k];
        return y;
    }
};

// one envelope segment from a to b in n samples; curve c = 0 straight, more = faster at the start (a capacitor)
struct Seg {
    double a = 0, b = 0, E = 0, r = 0, x = 1, c = 0; long n = 1, i = 0;
    void set(double from, double to, double len, double curve) {
        a = from; b = to; n = std::max(1L, (long)std::lround(len)); i = 0; c = curve; x = 1;
        if (c > 1e-4) { E = std::exp(-c); r = std::exp(-c / (double)n); } else { E = 0; r = 0; }
    }
    bool done() const { return i >= n; }
    double tick() {
        if (++i >= n) return b;
        double w;
        if (c > 1e-4) { x *= r; w = (x - E) / (1 - E); } else w = 1 - (double)i / n;
        return b + (a - b) * w;
    }
};
// attack to 1, decay to sustain, hold, release to 0 (times in samples), the curve on every stage
struct Adsr {
    enum { Att, Dec, Sus, Rel, Done } st = Done;
    Seg s; double v = 0, S = 0, D = 1, c = 0;
    void start(double A, double Dn, double Sv, double curve) { S = Sv; D = Dn; c = curve; st = Att; v = 0; s.set(0, 1, A, c); }
    void release(double R) { if (st >= Rel) return; st = Rel; s.set(v, 0, R, c); }
    double tick() {
        if (st == Done) return 0;
        if (st == Sus) return v = S;
        double y = s.tick();
        if (s.done()) {
            if (st == Att) { st = Dec; s.set(1, S, D, c); y = 1; }
            else if (st == Dec) { st = Sus; y = S; }
            else { st = Done; y = 0; }
        }
        return v = y;
    }
};

// equal-power pan of a mono sound, p in [-1, 1]
inline void panGains(double p, double& gl, double& gr) {
    const double x = (clamp(p, -1, 1) + 1) * 0.5;
    gl = std::cos(x * PI * 0.5); gr = std::sin(x * PI * 0.5);
}

}  // namespace dsp
}  // namespace inst
}  // namespace al
