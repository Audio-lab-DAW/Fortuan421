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
#include <string>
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

// How a tape runs while it is reversed: the share of the way at x (0 to 1) and the speed there. All of them take the same time.
inline double way(int curve, double x) { return curve == 1 ? x * (.25 + .75 * x) : curve == 2 ? x * (1.75 - .75 * x) : curve == 3 ? x - .8 / (2 * M_PI) * std::sin(2 * M_PI * x) : x; }
inline double pace(int curve, double x) { return curve == 1 ? .25 + 1.5 * x : curve == 2 ? 1.75 - 1.5 * x : curve == 3 ? 1 - .8 * std::cos(2 * M_PI * x) : 1; }
inline int curveOf(const std::string& s) { return s == "up" ? 1 : s == "down" ? 2 : s == "pull" ? 3 : 0; }
// Reverse only from a hit of `db` on: the peak it needs, 0 at the dial's bottom (always)
inline float hitLevel(double db) { return db > -59.9 ? (float)std::pow(10., clamp(db, -60, 0) / 20) : 0.f; }

// The loudest frame of a stretch of sound, from the peaks of its pieces of 64 frames
struct Peaks {
    std::vector<float> pk; float now = 0; long long n = 0;   // n: frames so far
    void make(double frames) { pk.assign((size_t)(frames / 64) + 4, 0.f); now = 0; n = 0; }
    void push(float l, float r) {
        const float v = std::max(std::fabs(l), std::fabs(r)); if (v > now) now = v;
        if ((++n & 63) == 0) { pk[(size_t)((n / 64 - 1) % (long long)pk.size())] = now; now = 0; }
    }
    float last(double frames) const {   // the last `frames` frames, up to 63 more
        const long long to = n / 64, from = std::max<long long>({0, to - (long long)pk.size(), (long long)std::floor((n - frames) / 64)});
        float m = now; for (long long k = from; k < to; k++) m = std::max(m, pk[(size_t)(k % (long long)pk.size())]);
        return m;
    }
};

// Where hits start: the energy of the top of the sound in short hops, and in there the frame where it leaves the ground.
// Frames are counted like the ring's: `now` is the newest one.
struct Hits {
    std::vector<float> hop; int len = 32, n = 0; float e = 0, dl = 0, dr = 0; long long hops = 0;
    void make(const Ring& m, double sr) { len = sr > 70000 ? 64 : 32; hop.assign((size_t)(m.size() / len), 0.f); n = 0; e = dl = dr = 0; hops = 0; }
    void push(float l, float r, long long now) {
        const float a = l - dl, d = r - dr; dl = l; dr = r; e += a * a + d * d;
        if (++n >= len) { hop[(size_t)(now / len % (long long)hop.size())] = e; hops = now / len + 1; e = 0; n = (int)(now % len); }
    }
    float at(long long h) const { return h < 0 || h >= hops || hops - h >= (long long)hop.size() ? 0.f : hop[(size_t)(h % (long long)hop.size())]; }
    // the strongest hit from frame a to frame b, or -1. `over`: how much more energy than in all of the 13 ms before; 2.5 (4 dB)
    // is more than the swing of a deep tone, 8 more than most chords beat
    long long in(const Ring& mem, long long now, long long a, long long b, float over = 2.5f) const {
        long long best = -1; float most = over;
        auto before = [&](long long h) { float m = 1e-9f; for (int k = 1; k <= 20; k++) m = std::max(m, at(h - k)); return m; };
        float loud = 1e-9f; for (long long h = a / len; h <= b / len + 24; h++) loud = std::max(loud, at(h));
        for (long long h = a / len; h <= b / len; h++) {
            const float v = std::max(at(h), at(h + 1)), was = before(h);
            if (v > .06f * loud && v / was > most && at(h) > 1.6f * was) { most = std::min(v / was, 400.f) * 1.5f; best = h; }   // a later one only where it is clearly stronger
        }
        if (best < 0) return -1;
        auto rise = [&](long long i) { const unsigned u = (unsigned)i & (unsigned)mem.mask, w = (u - 1) & (unsigned)mem.mask; return std::fabs(mem.l[u] - mem.l[w]) + std::fabs(mem.r[u] - mem.r[w]); };
        const long long x0 = std::max<long long>(1, best * len - len), x1 = std::min(now, best * len + 2 * len);
        float m = 0; for (long long i = x0; i < x1; i++) m = std::max(m, rise(i));
        for (long long i = x0; i < x1; i++) if (rise(i) >= .2f * m) return i;
        return best * len;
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
