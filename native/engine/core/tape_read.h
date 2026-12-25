// What the time effects of the creative set share (Abacus, Colibri, Bad Signal, Punch Card, Echo Tape's heads; 25 Dec 2026):
// a stereo memory of the last seconds, reads from it at any place and speed, and a splice between two reads that fits the
// two sounds it joins.
//
//   Reads   at whole samples: the sample itself. Between samples: the 12-tap sinc of dsp/al_fracdelay.h. Faster than the song:
//           the 32-tap sinc of dsp/al_sincread.h with its cut-off lowered to the speed, so nothing folds back.
//   Splice  two sounds that have nothing to do with each other keep their loudness when their powers add up to one, two alike
//           ones when their gains do. Which it is, is measured where the two meet (likeness()), and the gains follow it.
//
// Header only, std only; nothing allocates after make().
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../../dsp/al_fracdelay.h"
#include "../../dsp/al_sincread.h"

namespace al {
namespace tape {

inline double clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

// The last 2^k frames of a stereo sound. at(0) is the newest one.
struct Ring {
    std::vector<float> l, r;
    int mask = 0; unsigned w = 0;   // w: the place of the newest frame
    void make(double frames) { int n = 1024; while (n < frames + 64) n <<= 1; l.assign((size_t)n, 0.f); r.assign((size_t)n, 0.f); mask = n - 1; w = 0; }
    int size() const { return mask + 1; }
    double most() const { return mask - 40; }   // how far back a read may go
    void push(float a, float b) { w++; l[w & (unsigned)mask] = a; r[w & (unsigned)mask] = b; }
    float backL(int d) const { return l[(w - (unsigned)d) & (unsigned)mask]; }
    float backR(int d) const { return r[(w - (unsigned)d) & (unsigned)mask]; }
    // the sound d frames ago, d >= 0 and any fraction
    void read(double d, double& a, double& b) const {
        const double f = std::floor(d);
        if (d - f < 1e-9) { const int i = (int)f; a = backL(i); b = backR(i); return; }
        const dsp::FracKernel& K = dsp::FracKernel::get();
        const int at = (int)(w & (unsigned)mask);
        a = dsp::fracRead(K, l.data(), mask, at, d); b = dsp::fracRead(K, r.data(), mask, at, d);
    }
    // the sound at the place `pos` (counted like w, whole part) + `frac`, read at `speed` (its size decides how much of the top
    // has to go before the read, so an octave up does not fold back)
    void readAt(unsigned pos, double frac, double speed, double& a, double& b) const {
        const dsp::SincBank& S = dsp::sincBank();
        const int band = dsp::SincBank::band(std::fabs(speed));
        if (!band && frac < 1e-9) { a = l[pos & (unsigned)mask]; b = r[pos & (unsigned)mask]; return; }
        const float* h = S.taps(band, frac);
        const unsigned s = (pos - (unsigned)(dsp::SincBank::ZC - 1)) & (unsigned)mask;
        float x = 0, y = 0;
        if (s + dsp::SincBank::TAPS <= (unsigned)mask + 1) {
            const float* p = &l[s]; const float* q = &r[s];
            for (int k = 0; k < dsp::SincBank::TAPS; k++) { x += h[k] * p[k]; y += h[k] * q[k]; }
        } else for (int k = 0; k < dsp::SincBank::TAPS; k++) { const unsigned j = (s + (unsigned)k) & (unsigned)mask; x += h[k] * l[j]; y += h[k] * r[j]; }
        a = x; b = y;
    }
};

// How alike the sound is around the places d0 and d1 frames ago: -1 to 1, from `len` frames before them in 96 looks at most.
inline double likeness(const Ring& m, double d0, double d1, int len) {
    const int step = std::max(1, len / 96), a = (int)std::lround(d0), b = (int)std::lround(d1);
    double xy = 0, xx = 1e-12, yy = 1e-12;
    for (int k = 0; k < len; k += step) {
        const double p = m.backL(a + k), q = m.backL(b + k), s = m.backR(a + k), t = m.backR(b + k);
        xy += p * q + s * t; xx += p * p + s * s; yy += q * q + t * t;
    }
    return xy / std::sqrt(xx * yy);
}

// The two gains at x (0 to 1) of the way from the old sound to the new one, for sounds that are `like` alike
inline void spliceGains(double x, double like, double& g0, double& g1) {
    x = x * x * (3 - 2 * x);   // no corner at either end
    const double a = std::cos(x * 1.5707963267948966), b = std::sin(x * 1.5707963267948966);
    const double k = 1 / std::sqrt(1 + 2 * clamp(like, -.4, 1) * a * b);
    g0 = a * k; g1 = b * k;
}

}  // namespace tape
}  // namespace al
