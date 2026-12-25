// SPDX-License-Identifier: GPL-3.0-or-later
// A mouth and a throat (25 Dec 2026), for the instrument and the effect Throat (native/instruments/thrt.cpp, dev_thrt.h) and their
// pictures. std only, no memory of its own beyond the structs, nothing random.
//
//   Mouth      where the tongue, the lips, the jaw and the soft palate stand
//   areas()    how wide the tube then is, 44 places from the vocal folds to the lips. The numbers were fitted so that the tongue's
//              two directions reach the vowels of measured speakers (Peterson and Barney, 1952): ee, oo, ah and what lies between
//   resonances() the first formants of such a tube, for the picture and the tests
//   Tube       the wave in it: J. L. Kelly and C. C. Lochbaum's lines ("Speech Synthesis", 1962; J. O. Smith, "Physical Audio Signal
//              Processing"), one section a sample, a branch for the nose, loss at the walls, J. L. Flanagan's load at the lips
//
// The tube runs at a rate of its own: a section is as long as the sound travels in one step, so a longer throat is a slower clock.
// That gives every length exactly (0 cents off the exact solution up to the 6th formant), where a fixed rate with a part of a
// section at the lips is 20 to 96 cents off, and finite differences 5 to 84 (the lab's numbers, in the pull request).
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>

namespace al {
namespace tract {

constexpr int NS = 44, NN = 28, VEL = 21, MAXS = 88;   // sections: throat and mouth, nose, where the nose branches off; the most of them
constexpr double kC = 350, kCm = 16.9;                 // metres a second in warm wet air; the length of a man's

struct Mouth { double front = .5, open = .5, lips = .5, tip = 0, nose = 0, squeeze = 0; };   // all 0..1; lips .5: as the vowel has them, 0: closed

inline double ease(double a, double b, double x) { x = std::min(1., std::max(0., (x - a) / (b - a))); return x * x * (3 - 2 * x); }
// the widths in cm at n places, and by how much rounded lips make it longer
inline double widths(const Mouth& m, double* d, int n) {
    static const double V[7][4] = {   // back and high (oo), front and high (ee), back and low (ah), front and low (a as in hat)
        {.593, .771, .180, .571}, {.710, .633, .630, .000}, {.100, .204, .320, .320}, {-.200, -.193, .368, .211}, {-.446, .329, -.443, -.124}, {.320, .751, 1.237, 2.400}, {.080, -.030, .080, -.005}};
    double q[7]; for (int i = 0; i < 7; i++) q[i] = (V[i][0] * (1 - m.front) + V[i][1] * m.front) * (1 - m.open) + (V[i][2] * (1 - m.front) + V[i][3] * m.front) * m.open;
    const double lip = m.lips < .5 ? q[5] * std::pow(std::max(0., m.lips * 2), .7) : q[5] + (m.lips - .5) * 2.4;
    for (int i = 0; i < n; i++) {
        const double x = (i + .5) / n, g = (x - q[0]) / q[2]; double w = 1.62;
        w += q[4] * ease(.13, .22, x) * (1 - ease(.42, .6, x)) + q[3] * ease(.5, .72, x);
        w *= 1 - q[1] * std::exp(-g * g);
        if (m.squeeze > 0) { const double s = (x - .24) / .1; w *= 1 - .78 * m.squeeze * std::exp(-s * s); }
        w += (.72 - w) * (1 - ease(.09, .17, x));
        if (m.tip > 0) { const double s = (x - .86) / .05; w *= 1 - m.tip * std::exp(-s * s); }
        const double e = ease(.90, .965, x); w += (lip - w) * e;
        d[i] = std::max(e > .5 ? .03 : .045, w);
    }
    return 1 + q[6] - (m.lips > .5 ? (m.lips - .5) * .06 : 0);
}
inline double areaOf(double w) { return .7853981634 * w * w; }

// the load of the open air at the lips: what comes back of a wave that arrives there (a first-order filter), for an opening of A cm2 of a tube
// whose sections are one step long
struct Lips {
    double b0 = -1, b1 = 0, a1 = 0;
    static Lips of(double A, double rate) {
        const double pi = 3.14159265358979, s = A * 1e-4, a = std::sqrt(s / pi), R = 128 / (9 * pi * pi), L = 8 * a / (3 * pi * kC), k = 2 * rate;   // in units of the tube's own resistance
        const double n1 = L * R - L, n0 = -R, d1 = L * R + L, d0 = R, D = d1 * k + d0;
        return {(n1 * k + n0) / D, (n0 - n1 * k) / D, (d0 - d1 * k) / D};
    }
};
constexpr double rateOf(int n) { return n * kC / (kCm * .01); }   // steps a second of a man's tube of n sections

// the first formants in Hz of a throat of `cm` centimetres; how many were found
inline int resonances(const Mouth& m, double cm, double* F, int most) {
    using C = std::complex<double>;
    double w[NS]; const double len = widths(m, w, NS) * kCm; double pa = 0, pb = 0; int n = 0; const double pi = 3.14159265358979;
    for (double f = 140; f < 4200 && n < most; f += 15) {
        const double al = areaOf(w[NS - 1]), a = std::sqrt(al * 1e-4 / pi), k = 2 * pi * f / kC * len * .01 / NS, co = std::cos(k), si = std::sin(k);
        const C jw(0, 2 * pi * f), R = 128 / (9 * pi * pi), L = 8 * a / (3 * pi * kC), Z = jw * L * R / (R + jw * L); C p = 1, u = al / Z;
        for (int i = NS - 1; i >= 0; i--) { const double A = areaOf(w[i]); const C np(p.real() * co - u.imag() / A * si, p.imag() * co + u.real() / A * si), nu(u.real() * co - p.imag() * A * si, u.imag() * co + p.real() * A * si); p = np; u = nu; }
        const double A = areaOf(w[0]); const double h = 1 / std::abs((p + u / A) * .5 - .94 * (p - u / A) * .5);
        if (pb > pa && pb >= h) { const double x = .5 * (std::log(pa) - std::log(h)) / (std::log(pa) - 2 * std::log(pb) + std::log(h)); F[n++] = (f - 15 + x * 15) * kCm / cm; }
        pa = pb; pb = h;
    }
    return n;
}

// what the tube makes of a wave that goes in at the folds: how loud each of the frequencies `hz` comes out at the lips. n sections of the widths w, `cm` long
inline void response(const double* w, int n, double cm, double walls, const double* hz, double* out, int count) {
    using C = std::complex<double>; const double pi = 3.14159265358979, al = areaOf(w[n - 1]), a = std::sqrt(al * 1e-4 / pi), R = 128 / (9 * pi * pi), L = 8 * a / (3 * pi * kC), loss = .0022 * std::pow(.04, walls) * NS / n;
    double k[MAXS], g[MAXS]; for (int i = 0; i < n; i++) g[i] = 1 / (1 - std::min(.2, loss / w[i]));
    for (int i = 0; i + 1 < n; i++) { const double p = areaOf(w[i]), q = areaOf(w[i + 1]); k[i] = (p - q) / (p + q); }
    for (int f = 0; f < count; f++) {
        const C jw(0, 2 * pi * hz[f]), Z = jw * L * R / (R + jw * L); C on = (1. + 1. / Z) * .5, back = (1. - 1. / Z) * .5;   // the wave out and the wave back at the lips, where the pressure is 1
        const double x = 2 * pi * hz[f] / kC * cm * .01 / n, co = std::cos(x), si = std::sin(x);
        for (int i = n - 1;; i--) {
            on = C(on.real() * co - on.imag() * si, on.imag() * co + on.real() * si) * g[i]; back = C(back.real() * co + back.imag() * si, back.imag() * co - back.real() * si) / g[i];
            if (!i) break;
            const double h = k[i - 1], d = 1 / (1 + h); const C p = (on + back * h) * d, q = (back + on * h) * d; on = p; back = q;   // the step from one width to the next
        }
        out[f] = al * std::abs(1. / Z) / std::abs(on - .95 * back);
    }
}

typedef float F4 __attribute__((vector_size(16)));
inline __attribute__((always_inline)) F4 ld(const float* p) { F4 v; std::memcpy(&v, p, 16); return v; }
inline __attribute__((always_inline)) void sto(float* p, const F4& v) { std::memcpy(p, &v, 16); }

// four numbers from the end of a and the start of b. The loops below read and write whole blocks at the same places in every step: a read that
// lay across two writes of the step before would wait for both
inline __attribute__((always_inline)) F4 last1first3(const F4& a, const F4& b) {
#if defined(__clang__)
    return __builtin_shufflevector(a, b, 3, 4, 5, 6);
#else
    typedef int I4 __attribute__((vector_size(16))); return __builtin_shuffle(a, b, I4{3, 4, 5, 6});
#endif
}
inline __attribute__((always_inline)) F4 last3first1(const F4& a, const F4& b) {
#if defined(__clang__)
    return __builtin_shufflevector(a, b, 1, 2, 3, 4);
#else
    typedef int I4 __attribute__((vector_size(16))); return __builtin_shuffle(a, b, I4{1, 2, 3, 4});
#endif
}

struct Tube {
    int n = NS; double rate = rateOf(NS); bool nose = false;
    alignas(16) float P[2][MAXS + 8] = {}, Q[2][MAXS + 8] = {}, k[MAXS + 8] = {}, dk[MAXS + 8] = {}, g[MAXS + 8] = {}, NP[2][NN * 2 + 8] = {}, NQ[2][NN * 2 + 8] = {}, nk[NN * 2 + 8] = {};
    double A[MAXS] = {}; Lips lip, dl; double lx = 0, ly = 0, nx = 0, ny = 0; Lips nostril;
    float s1 = 1, s2 = 1, s3 = 0, ds1 = 0, ds2 = 0, ds3 = 0, aL = 1, dA = 0; int at = 0, still = 0, nn = NN, vel = VEL, narrow = 0; double narrowA = 1; bool moving = false, first = true;

    void begin(int sections) {
        n = sections; rate = rateOf(n); nn = NN * n / NS; vel = VEL * n / NS; first = true; at = 0; nose = false; lx = ly = nx = ny = 0;
        std::memset(P, 0, sizeof P); std::memset(Q, 0, sizeof Q); std::memset(NP, 0, sizeof NP); std::memset(NQ, 0, sizeof NQ); std::memset(dk, 0, sizeof dk); std::memset(k, 0, sizeof k);
        double a[NN * 2]; for (int i = 0; i < nn; i++) { const double x = (i + .5) / nn; a[i] = x < .3 ? .8 + 3.0 * ease(0, .3, x) : 3.8 - 2.7 * ease(.45, .95, x); }   // about what is measured: narrow at the palate, wide, narrow at the nostrils
        for (int i = 0; i + 1 < nn; i++) nk[i] = (float)((a[i] - a[i + 1]) / (a[i] + a[i + 1]));
        nostril = Lips::of(a[nn - 1], rate);
    }
    // the shape to reach after `steps` steps; walls 0 (soft, as in a body) .. 1 (glass)
    void shape(const double* w, double noseOpen, double walls, int steps) {
        double a[MAXS]; narrow = n * 5 / NS; narrowA = 9;
        const double is = 1.0 / std::max(1, steps), loss = .0022 * std::pow(.04, walls) * NS / n;
        for (int i = 0; i < n; i++) { a[i] = areaOf(w[i]); if (i > n / 4 && a[i] < narrowA) { narrowA = a[i]; narrow = i; } g[i] = (float)(1 - std::min(.2, loss / w[i])); }
        moving = false;
        for (int i = 0; i + 1 < n; i++) { const float t = (float)((a[i] - a[i + 1]) / (a[i] + a[i + 1])); if (first) k[i] = t; dk[i] = (t - k[i]) * (float)is; moving |= dk[i] != 0; }
        const Lips t = Lips::of(a[n - 1], rate); if (first) lip = t; dl = {(t.b0 - lip.b0) * is, (t.b1 - lip.b1) * is, (t.a1 - lip.a1) * is};
        const float A0 = (float)a[n - 1], t1 = (float)a[vel - 1], t2 = (float)a[vel], t3 = (float)(noseOpen < 1e-3 ? 0 : 1.0 * noseOpen);
        if (first) { aL = A0; s1 = t1; s2 = t2; s3 = t3; }
        dA = (A0 - aL) * (float)is; ds1 = (t1 - s1) * (float)is; ds2 = (t2 - s2) * (float)is; ds3 = (t3 - s3) * (float)is;
        if (t3 > 0) { nose = true; still = 0; } else if (nose && (still += steps) > rate * .25) { nose = false; std::memset(NP, 0, sizeof NP); std::memset(NQ, 0, sizeof NQ); nx = ny = 0; }
        first = false;
    }
    void hold() { if (moving) std::memset(dk, 0, sizeof dk); moving = false; dl = {0, 0, 0}; dA = ds1 = ds2 = ds3 = 0; }   // it is as it should be
    // one step: `in` goes in at the vocal folds, `back` is how much they throw back (about .95 closed, less open), `hiss` is what the air does at the
    // narrowest place. What comes out is the flow at the lips and the nostrils
    inline __attribute__((always_inline)) float step(float in, float back, float hiss) {
        const float *p = P[at], *q = Q[at]; float *p2 = P[at ^ 1], *q2 = Q[at ^ 1];
        const float a = p[vel - 1], b = q[vel], end = p[n - 1], glot = q[0];
        F4 was{}, qa = ld(q);
        for (int i = 0; i < n; i += 4) {
            const F4 kk = ld(k + i), qb = ld(q + i + 4), x = ld(p + i), y = last3first1(qa, qb), w = kk * (x - y), gg = ld(g + i), on = (x + w) * gg;
            sto(p2 + i, last1first3(was, on)); sto(q2 + i, (y + w) * gg); was = on; qa = qb;
            if (moving) sto(k + i, kk + ld(dk + i));
        }
        p2[0] = in + back * glot;
        lip.b0 += dl.b0; lip.b1 += dl.b1; lip.a1 += dl.a1; aL += dA;
        const double r = lip.b0 * end + lip.b1 * lx - lip.a1 * ly; lx = end; ly = r + 1e-24; q2[n - 1] = (float)r;
        float out = aL * (end - (float)r);
        if (nose) {
            const float *np = NP[at], *nq = NQ[at]; float *np2 = NP[at ^ 1], *nq2 = NQ[at ^ 1]; const float c = nq[0], e = np[nn - 1]; const F4 gl = {.992f, .992f, .992f, .992f};
            F4 nw{}, na = ld(nq);
            for (int i = 0; i < nn; i += 4) { const F4 nb = ld(nq + i + 4), x = ld(np + i), y = last3first1(na, nb), w = ld(nk + i) * (x - y), on = (x + w) * gl; sto(np2 + i, last1first3(nw, on)); sto(nq2 + i, (y + w) * gl); nw = on; na = nb; }
            s1 += ds1; s2 += ds2; s3 += ds3; if (s3 < 0) s3 = 0;
            const float pj = 2 * (s1 * a + s2 * b + s3 * c) / (s1 + s2 + s3);
            q2[vel - 1] = pj - a; p2[vel] = pj - b; np2[0] = pj - c;
            const double rn = nostril.b0 * e + nostril.b1 * nx - nostril.a1 * ny; nx = e; ny = rn + 1e-24; nq2[nn - 1] = (float)rn;
            out += 1.1f * (e - (float)rn);
        } else { s1 += ds1; s2 += ds2; }
        if (hiss != 0) { const int i = std::min(n - 2, narrow + 1); p2[i] += hiss; q2[i] += hiss; }
        at ^= 1;
        return out;
    }
};

}  // namespace tract
}  // namespace al
