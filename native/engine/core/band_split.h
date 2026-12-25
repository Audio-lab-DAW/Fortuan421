// Eight bands that are the sound again when they are added (Abacus, 25 Dec 2026), made in two ways:
//
//   Even    no band is turned in phase and the eight add up to the input bit for bit (the last one is what the others leave).
//           Each low pass is the symmetrical answer 1 / (1 + (f / cut)^4 or ^8), the slope of a 4th or 8th order
//           Linkwitz-Riley crossover without its turn of phase, and what it leaves is as steep. A symmetrical answer needs
//           sound that has not come yet, so everything is `late` frames late (about 23 ms; the graph makes up for it).
//           The answer is a sum of damped swings, forward and backward in time. The forward half runs as one-pole filters with
//           complex numbers. The backward half over a window runs too, but upwards: its rounding errors grow, so every swing
//           has a second copy that starts from nothing and takes over as soon as its window is full. In doubles the errors
//           stay 200 dB down. One frame costs the same whatever the length; the same filters as a sum of taps are up to 2,200
//           multiplications each.
//   Quick   Linkwitz-Riley filters of 4th order in a row, every band also passed through the turns of phase of the cuts above
//           it. Not late at all, for playing live; the bands add up to the input's loudness at every frequency, turned in phase.
#pragma once
#include <cmath>
#include <vector>
#include "../../dsp/al_v2.h"

namespace al {
namespace split8 {

using dsp::V2; using dsp::v2;
constexpr int B = 8;
constexpr double kCut[B - 1] = {90, 190, 390, 780, 1560, 3150, 6300};
constexpr double kEvenMs = 23;

struct Even {
    // one swing: z per frame and its share r; M frames of the backward half
    struct Mode { double zr, zi, ir, ii, er, ei, rr, ri; int M; };   // z, 1 / z, z^M, share
    struct State { V2 cr, ci, ar, ai, br, bi; int left; };
    Mode m[2 * (B - 1)]; State s[2 * (B - 1)]; int nm = 0, first[B], late = 0;
    std::vector<double> x;   // the input, left and right side by side
    int mask = 0; unsigned w = 0;

    void make(double sr) {
        late = (int)std::lround(kEvenMs * .001 * sr); nm = 0;
        for (int b = 0; b < B - 1; b++) {
            const int N = b == 0 ? 2 : 4;   // the lowest cut is gentler: an 8th order one would need twice the time
            const double wc = 2 * M_PI * kCut[b] / sr;
            first[b] = nm;
            double sum = 0; const int from = nm;
            for (int k = 0; k < N / 2; k++) {
                const double th = M_PI * (2 * k + N + 1) / (2 * N), pr = wc * std::cos(th), pi = wc * std::sin(th);   // a pole on the left
                Mode q{};
                const double e = std::exp(pr);
                q.zr = e * std::cos(pi); q.zi = e * std::sin(pi);
                q.ir = std::cos(pi) / e; q.ii = -std::sin(pi) / e;
                q.M = std::min(late, (int)std::ceil(10.6 / -pr));   // 92 dB down
                const double t = std::exp(pr * q.M); q.er = t * std::cos(pi * q.M); q.ei = t * std::sin(pi * q.M);
                q.rr = -pr / N; q.ri = -pi / N;                     // twice the real part is taken: share = -pole / 2N, twice
                // what the swing passes of a constant: r (1 + z (1 - z^M)) / (1 - z)
                const double ar = 1 - q.zr, ai = -q.zi, d = ar * ar + ai * ai;
                const double ur = q.zr * (1 - q.er) + q.zi * q.ei, ui = q.zi * (1 - q.er) - q.zr * q.ei;
                const double nr = q.rr * (1 + ur) - q.ri * ui, ni = q.rr * ui + q.ri * (1 + ur);
                sum += (nr * ar + ni * ai) / d;
                m[nm++] = q;
            }
            for (int k = from; k < nm; k++) { m[k].rr /= sum; m[k].ri /= sum; }   // the low end passes at exactly one
        }
        first[B - 1] = nm;
        int n = 256; while (n < late + 8) n <<= 1;
        x.assign((size_t)n * 2, 0.0); mask = n - 1; w = 0;
        for (int k = 0; k < nm; k++) { s[k] = State{}; s[k].left = m[k].M; }
    }
    // one frame in; out: the input `late` frames ago in dry, the eight bands of it in out
    inline void tick(V2 in, V2& dry, V2* out) {
        w = (w + 1) & (unsigned)mask; dsp::st2(&x[2 * w], in);
        const unsigned c = w - (unsigned)late;
        const V2 xc = dsp::ld2(&x[2 * (c & (unsigned)mask)]);
        V2 before = v2(0.0);
        for (int b = 0; b < B - 1; b++) {
            V2 y = v2(0.0);
            for (int k = first[b]; k < first[b + 1]; k++) {
                const Mode& q = m[k]; State& t = s[k];
                const V2 xn = dsp::ld2(&x[2 * ((c + (unsigned)q.M) & (unsigned)mask)]);
                V2 a = t.cr * q.zr - t.ci * q.zi + xc; t.ci = t.cr * q.zi + t.ci * q.zr; t.cr = a;
                const V2 nr = xn * q.er, ni = xn * q.ei;
                a = t.ar * q.ir - t.ai * q.ii - xc + nr; t.ai = t.ar * q.ii + t.ai * q.ir + ni; t.ar = a;
                a = t.br * q.ir - t.bi * q.ii + nr; t.bi = t.br * q.ii + t.bi * q.ir + ni; t.br = a;
                if (--t.left <= 0) { t.ar = t.br; t.ai = t.bi; t.br = t.bi = v2(0.0); t.left = q.M; }
                y += (t.cr + t.ar) * q.rr - (t.ci + t.ai) * q.ri;
            }
            out[b] = y - before; before = y;
        }
        out[B - 1] = xc - before;
        dry = xc;
    }
    void flushTiny() {
        auto z = [](V2& v) { for (int i = 0; i < 2; i++) if (std::fabs(v[i]) < 1e-30) v[i] = 0; };
        for (int k = 0; k < nm; k++) { z(s[k].cr); z(s[k].ci); z(s[k].ar); z(s[k].ai); z(s[k].br); z(s[k].bi); }
    }
};

struct Quick {
    struct Svf { V2 a = {0, 0}, b = {0, 0}; };
    struct Coef { double a1, a2, a3; } c[B - 1];
    static constexpr double K = 1.4142135623730951;
    Svf lo1[B - 1], lo2[B - 1], hi2[B - 1], turn[B - 1][B - 1];
    static constexpr int late = 0;
    void make(double sr) {
        for (int k = 0; k < B - 1; k++) { const double g = std::tan(M_PI * std::min(kCut[k], sr * .45) / sr); c[k].a1 = 1 / (1 + g * (g + K)); c[k].a2 = g * c[k].a1; c[k].a3 = g * c[k].a2; }
        for (int k = 0; k < B - 1; k++) { lo1[k] = lo2[k] = hi2[k] = Svf{}; for (auto& t : turn[k]) t = Svf{}; }
    }
    static inline void run(Svf& s, const Coef& c, V2 x, V2& band, V2& low) {
        const V2 v3 = x - s.b; band = s.a * c.a1 + v3 * c.a2; low = s.b + s.a * c.a2 + v3 * c.a3;
        s.a = 2 * band - s.a; s.b = 2 * low - s.b;
    }
    inline void tick(V2 in, V2& dry, V2* out) {
        dry = in;
        V2 x = in, b, l;
        for (int k = 0; k < B - 1; k++) {
            run(lo1[k], c[k], x, b, l); const V2 h = x - K * b - l;
            V2 l2, h2; run(lo2[k], c[k], l, b, l2); run(hi2[k], c[k], h, b, h2); h2 = h - K * b - h2;
            out[k] = l2; x = h2;
            for (int j = 0; j < k; j++) { run(turn[k][j], c[k], out[j], b, l); out[j] = out[j] - 2 * K * b; }   // the turn of phase of this cut
        }
        out[B - 1] = x;
    }
    void flushTiny() {
        auto z = [](Svf& s) { for (int i = 0; i < 2; i++) { if (std::fabs(s.a[i]) < 1e-30) s.a[i] = 0; if (std::fabs(s.b[i]) < 1e-30) s.b[i] = 0; } };
        for (int k = 0; k < B - 1; k++) { z(lo1[k]); z(lo2[k]); z(hi2[k]); for (auto& t : turn[k]) z(t); }
    }
};

}  // namespace split8
}  // namespace al
