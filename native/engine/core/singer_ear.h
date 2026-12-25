// SPDX-License-Identifier: GPL-3.0-or-later
// Reads a mouth off a voice (25 Dec 2026), for Throat's "Copy": 125 times a second it asks which mouth would make the sound it hears.
//
// The textbook way takes the widths straight from a linear prediction (H. Wakita, 1973). In the lab that gave mouths whose sound is 7.5 dB off the
// voice's, no better than a mouth that never moves (7.9 dB): the prediction describes the folds and the room too, and its tube has no lips. So the
// prediction (16 numbers, 32 ms) only draws the outline of the spectrum here, and that is held against the outlines of 968 mouths of our own
// tube, worked out once with the same prediction: 3.1 dB off. The mouth it takes is a mouth that can be reached from the last one, and the size of
// the singer's throat is found on the way: a longer one is the same outline further down.
//
// push() one sample at a time, no allocation; get() the tables off the audio thread first.
#pragma once
#include <vector>
#include "tract.h"

namespace al {
namespace tract {

struct Outlines {
    static constexpr int M = 16, BINS = 56, FRONTS = 11, OPENS = 11, LIPSN = 4, SQ = 2, N = FRONTS * OPENS * LIPSN * SQ, EXTRA = 12; static constexpr double kLow = 170, kStep = 1.06, kRate = 16000;   // BINS from 170 Hz to 4.2 kHz
    std::vector<float> e; std::vector<Mouth> m;       // N outlines of BINS + 2 EXTRA steps: they are read shifted for a longer or shorter throat
    static double hz(int b) { return kLow * std::pow(kStep, b); }

    // the prediction and its outline, from a correlation of M + 2 places; false: nothing there
    static bool outline(const double* r, double rate, float* out, int first, int n) {
        // pushed up towards the top first, as much as the sound itself falls
        if (!(r[0] > 1e-12)) return false;
        const double p = std::min(.98, std::max(-.5, r[1] / r[0])); double q[M + 1];
        for (int l = 0; l <= M; l++) q[l] = (1 + p * p) * r[l] - p * (r[l + 1] + r[l ? l - 1 : 1]);
        if (!(q[0] > 0)) return false;
        q[0] *= 1.0003; double A[M + 1] = {1}, B[M + 1], E = q[0];
        for (int m = 1; m <= M; m++) { double s = q[m]; for (int i = 1; i < m; i++) s += A[i] * q[m - i]; const double k = -s / E; std::memcpy(B, A, sizeof A); for (int i = 1; i < m; i++) A[i] = B[i] + k * B[m - i]; A[m] = k; E *= 1 - k * k; if (!(E > 0)) return false; }
        double mean = 0;
        for (int b = 0; b < n; b++) {
            const double c = 2 * std::cos(6.283185307179586 * std::min(.49 * rate, hz(b + first)) / rate); double x = 0, y = 0;   // the polynomial on the circle, by Goertzel
            for (int i = 0; i <= M; i++) { const double t = A[i] + c * x - y; y = x; x = t; }
            out[b] = (float)(-10 * std::log10(std::max(1e-9, x * x + y * y - c * x * y))); mean += out[b];
        }
        mean /= n; for (int b = 0; b < n; b++) out[b] -= (float)mean;
        return true;
    }
    Outlines() {
        constexpr int F = 100, W = BINS + 2 * EXTRA; double hz_[F], h[F]; std::vector<double> co((size_t)F * (M + 2));
        for (int i = 0; i < F; i++) { hz_[i] = (i + .5) * kRate / 2 / F; for (int l = 0; l < M + 2; l++) co[(size_t)(i * (M + 2) + l)] = std::cos(6.283185307179586 * hz_[i] / kRate * l); }
        e.resize((size_t)N * W); m.resize(N); int k = 0;
        for (int q = 0; q < SQ; q++) for (int l = 0; l < LIPSN; l++) for (int o = 0; o < OPENS; o++) for (int f = 0; f < FRONTS; f++, k++) {
            static const double lips[LIPSN] = {.18, .38, .56, .82}; Mouth& x = m[(size_t)k]; x.front = f / double(FRONTS - 1); x.open = o / double(OPENS - 1); x.lips = lips[l]; x.squeeze = q * .5;
            double w[NS / 2], r[M + 2] = {}; const double len = widths(x, w, NS / 2); response(w, NS / 2, kCm * len, .1, hz_, h, F);
            for (int i = 0; i < F; i++) for (int j = 0; j < M + 2; j++) r[j] += h[i] * h[i] * co[(size_t)(i * (M + 2) + j)];
            outline(r, kRate, &e[(size_t)k * W], -EXTRA, W);
        }
    }
    static const Outlines& get() { static const Outlines o; return o; }
};

struct SingerEar {
    static constexpr int RINGN = 1024;
    int win = 512, hop = 128, w = 0, left = 128; double rate = Outlines::kRate, step = 1. / 3, due = 0; float ring[RINGN] = {}; std::vector<float> wind;
    double was[4] = {};
    double lp[3][2] = {}, g[3] = {}, kk[3] = {}, G = 0;
    // what it hears: the mouth, how loud, how much of it is hiss (0..1), the length of the throat against a man's; heard counts the readings
    Mouth at; double loud = 0, hiss = 0, longer = 1; bool speaks = false; long heard = 0;
    double shift = 0; float env[Outlines::BINS] = {};

    void make(double sr) {
        step = rate / sr; win = std::min(RINGN, (int)std::lround(.032 * rate)); hop = std::max(1, (int)std::lround(.008 * rate)); left = hop;
        wind.resize((size_t)win); for (int i = 0; i < win; i++) { const double u = (i + .5) / win, h = std::sin(1.5707963267948966 * (u < .75 ? u / .75 : (1 - u) / .25)); wind[(size_t)i] = (float)(h * h); }   // most of it from 8 ms ago: the mouth follows as closely as it can
        static const double Q[3] = {.5176, .7071, 1.9319};   // sixth order, before 16 000 samples a second are taken
        G = std::tan(3.14159265358979 * std::min(.45, 6600 / sr)); for (int i = 0; i < 3; i++) kk[i] = 1 / Q[i];
        reset(); (void)Outlines::get();
    }
    void reset() { std::memset(ring, 0, sizeof ring); std::memset(lp, 0, sizeof lp); w = 0; due = 0; for (double& q : was) q = 0; left = hop; at = Mouth(); at.lips = .55; loud = hiss = 0; longer = 1; shift = 0; speaks = false; heard = 0; }
    bool push(double x) {   // true: a new reading
        for (int i = 0; i < 3; i++) { const double d = 1 / (1 + G * (G + kk[i])), v3 = x - lp[i][1], v1 = d * (lp[i][0] + G * v3), v2 = lp[i][1] + G * v1; lp[i][0] = 2 * v1 - lp[i][0]; lp[i][1] = 2 * v2 - lp[i][1]; x = v2; }
        // 16 000 of them a second at every sample rate, between the samples (a cubic: nothing is left above 7 kHz), so that the same voice gives the same mouth
        was[0] = was[1]; was[1] = was[2]; was[2] = was[3]; was[3] = x;
        due += step; if (due < 1) return false;
        due -= 1; const double u = 1 - due / step, a = was[1], b = was[2], p = .5 * (b - was[0]), q = .5 * (was[3] - a);
        w = (w + 1) & (RINGN - 1); ring[w] = (float)(a + u * (p + u * (3 * (b - a) - 2 * p - q + u * (2 * (a - b) + p + q))));
        if (--left > 0) return false;
        left = hop; read(); return true;
    }
    void flushTiny() { for (auto& q : lp) for (double& v : q) if (std::fabs(v) < 1e-30) v = 0; }

private:
    void read() {
        constexpr int M = Outlines::M, B = Outlines::BINS, X = Outlines::EXTRA, W = B + 2 * X; heard++;
        float s[RINGN]; double r[M + 2]; for (int i = 0; i < win; i++) s[i] = ring[(w - win + 1 + i) & (RINGN - 1)] * wind[(size_t)i];
        for (int l = 0; l < M + 2; l++) { float a[8] = {}; int i = l; for (; i + 8 <= win; i += 8) for (int j = 0; j < 8; j++) a[j] += s[i + j] * s[i + j - l]; double t = 0; for (float v : a) t += v; for (; i < win; i++) t += (double)s[i] * s[i - l]; r[l] = t; }
        loud = std::sqrt(r[0] / win * 2.667); speaks = loud > 6e-4;
        if (!speaks) { hiss *= .8; return; }
        // hiss: neighbours that have little to do with one another
        const double h = std::min(1., std::max(0., (.45 - r[1] / r[0]) / .5)); hiss += (h - hiss) * .6;
        if (hiss > .5) return;                          // an s has no vowel: the tongue stays where it was
        if (!Outlines::outline(r, rate, env, 0, B)) return;
        const Outlines& O = Outlines::get();
        auto offBy = [&](int k, int sh) { const float* e = &O.e[(size_t)k * W + (size_t)(X + sh)]; float a[8] = {}, m[8] = {}; for (int i = 0; i < B; i += 8) for (int j = 0; j < 8; j++) { const float d = env[i + j] - e[i + j]; a[j] += d * d; m[j] += d; } float A = 0, D = 0; for (int j = 0; j < 8; j++) { A += a[j]; D += m[j]; } return A / B - D * D / (B * B); };
        const int sh = (int)std::lround(shift); int best = 0; float bv = 1e30f, cost[Outlines::N];
        for (int k = 0; k < Outlines::N; k++) {
            const Mouth& m = O.m[(size_t)k]; const double a = m.front - at.front, b = m.open - at.open, l = m.lips - at.lips, q = m.squeeze - at.squeeze;
            cost[k] = offBy(k, sh) + (float)(5 * (a * a + b * b) + 4 * l * l + 3 * q * q + 1.5 * m.squeeze); if (cost[k] < bv) { bv = cost[k]; best = k; }
        }
        // between the mouths on the grid: the ones around the best, by how well they fit
        const Mouth& z = O.m[(size_t)best]; double S = 0, a = 0, b = 0, l = 0, q = 0;
        for (int k = 0; k < Outlines::N; k++) { const Mouth& m = O.m[(size_t)k]; if (std::fabs(m.front - z.front) > .16 || std::fabs(m.open - z.open) > .16) continue; const double g = std::exp((bv - cost[k]) / 2.5); S += g; a += g * m.front; b += g * m.open; l += g * m.lips; q += g * m.squeeze; }
        at.front = a / S; at.open = b / S; at.lips = l / S; at.squeeze = q / S;
        // the length: does the same mouth fit better a little longer or shorter? found slowly, it doesn't change while one sings
        const int up = std::min(X, sh + 1), dn = std::max(-X, sh - 1); const float c0 = offBy(best, sh), cu = offBy(best, up), cd = offBy(best, dn);
        shift += (cu < c0 && cu <= cd ? .05 : cd < c0 ? -.05 : 0) - shift * .002; shift = std::min(4., std::max(-4., shift)); longer = std::pow(Outlines::kStep, shift);
    }
};

}  // namespace tract
}  // namespace al
