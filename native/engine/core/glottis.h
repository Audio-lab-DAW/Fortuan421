// SPDX-License-Identifier: GPL-3.0-or-later
// The vocal folds (25 Dec 2026), for the instrument Throat (native/instruments/thrt.cpp): the air's push at the bottom of the throat in
// one cycle, after G. Fant, J. Liljencrants and Q. Lin ("A four-parameter model of glottal flow", 1985) with Fant's one number Rd from
// pressed (0.3) to breathy (2.7) ("The LF-model revisited", 1995).
// Computed sample by sample its sharp corner folds back; so every shape is taken apart into its harmonics once and kept as tables with
// as many as fit under the top of the band, two tables an octave. All start at the moment the folds clap shut, so one shape turns
// into the next without holes. Built once, off the audio thread (get()).
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

namespace al {
namespace glottis {

constexpr int SHAPES = 13, MIPS = 17, FLOW = 256;
struct Tables {
    std::vector<float> t[SHAPES][MIPS]; int len[MIPS] = {}; double top[MIPS] = {};   // top: harmonics in it
    float flow[SHAPES][FLOW + 1] = {};                                               // how far the folds stand open, 0..1
    static double rdOf(double s) { return .3 * std::pow(9.0, s / (SHAPES - 1)); }
    // the model itself: E at time x (0..1 of the cycle, 0 = the folds begin to open), te: when they clap shut
    struct Lf {
        double te, tp, ta, wg, al, ep, e0;
        explicit Lf(double rd) {
            const double ra = (-1 + 4.8 * rd) / 100, rk = (22.4 + 11.8 * rd) / 100, rg = 1 / (4 * ((.11 * rd / (.5 + 1.2 * rk)) - ra) / rk);
            tp = 1 / (2 * rg); te = std::min(.985, tp * (1 + rk)); ta = std::min(std::max(ra, .0008), (1 - te) * .6); wg = 3.14159265358979 / tp;
            ep = 1 / ta; for (int i = 0; i < 60; i++) ep = (1 - std::exp(-ep * (1 - te))) / ta;
            double lo = -60, hi = 200;                               // al: so that the whole cycle adds up to nothing
            for (int i = 0; i < 80; i++) { al = .5 * (lo + hi); (sum() > 0 ? hi : lo) = al; }
            e0 = -1 / (std::exp(al * te) * std::sin(wg * te));
        }
        double sum() const {
            const double e = -1 / (std::exp(al * te) * std::sin(wg * te));
            const double open = e * (std::exp(al * te) * (al * std::sin(wg * te) - wg * std::cos(wg * te)) + wg) / (al * al + wg * wg);
            const double b = 1 - te, shut = -(1 / (ep * ta)) * ((1 - std::exp(-ep * b)) / ep - b * std::exp(-ep * b));
            return -(open + shut);
        }
        double at(double x) const { return x <= te ? e0 * std::exp(al * x) * std::sin(wg * x) : -(std::exp(-ep * (x - te)) - std::exp(-ep * (1 - te))) / (ep * ta); }
    };
    static void fft(std::vector<std::complex<double>>& a) {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; i++) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap(a[i], a[j]); }
        for (size_t l = 2; l <= n; l <<= 1) for (size_t q = 0; q < l / 2; q++) { const auto w = std::polar(1.0, -6.283185307179586 * (double)q / (double)l); for (size_t i = 0; i < n; i += l) { const auto u = a[i + q], v = a[i + q + l / 2] * w; a[i + q] = u + v; a[i + q + l / 2] = u - v; } }
    }
    Tables() {
        for (int m = 0; m < MIPS; m++) { top[m] = std::floor(std::pow(2.0, m * .5 + 1.5)); int l = 64; while (l < top[m] * 5) l *= 2; len[m] = l; }   // 2 .. 724 harmonics
        const int N = 16384;
        for (int s = 0; s < SHAPES; s++) {
            const Lf f(rdOf(s)); std::vector<std::complex<double>> a(N);
            // around the corner the mean over a sample in place of the point: the corner stands between two of them
            for (int i = 0; i < N; i++) { double y = 0; for (int o = 0; o < 4; o++) { double x = f.te + (i + (o + .5) / 4 - .5) / N; x -= std::floor(x); y += f.at(x); } a[i] = y / 4; }
            fft(a);
            for (int m = 0; m < MIPS; m++) {
                const int l = len[m]; std::vector<std::complex<double>> b(l); const int h = (int)std::min(top[m], l / 2 - 1.0);
                for (int q = 1; q <= h; q++) { const double c = q > .8 * h ? .5 + .5 * std::cos(3.14159265 * (q - .8 * h) / (.2 * h + 1)) : 1; b[q] = std::conj(a[q]) * (2.0 * c / N); }   // conj and a forward transform: the inverse
                fft(b); t[s][m].resize(l + 4); for (int i = 0; i < l + 4; i++) t[s][m][i] = (float)b[(size_t)((i + l - 1) % l)].real();   // [0] is the one before
            }
            double u = 0, most = 0; std::vector<double> U(FLOW); const int st = N / FLOW; std::vector<double> e(N); for (int i = 0; i < N; i++) { double x = f.te + (double)i / N; x -= std::floor(x); e[i] = f.at(x); }
            double lowest = 0; for (int i = 0; i < N; i++) { if (i % st == 0) { U[i / st] = u; } u += e[i]; lowest = std::min(lowest, u); }
            for (double& x : U) { x -= lowest; most = std::max(most, x); }
            for (int i = 0; i <= FLOW; i++) flow[s][i] = (float)(U[i % FLOW] / most);
        }
    }
    static const Tables& get() { static const Tables T; return T; }
    // which two tables and how much of the second, for a pitch of f with the top of the band at `band` Hz
    void pick(double f, double band, int& m) const { const double h = band / std::max(1.0, f); m = (int)std::floor((std::log2(std::max(2.9, h)) - 1.5) * 2 + 1e-9); m = std::max(0, std::min(MIPS - 1, m)); }
    static float cub(const float* y, float f) { const float c1 = .5f * (y[2] - y[0]), c2 = y[0] - 2.5f * y[1] + 2.f * y[2] - .5f * y[3], c3 = .5f * (y[3] - y[0]) + 1.5f * (y[1] - y[2]); return ((c3 * f + c2) * f + c1) * f + y[1]; }
    float read(int s, float su, int m, double ph) const { const double x = ph * len[m]; const int i = (int)x; const float f = (float)(x - i), a = cub(&t[s][m][(size_t)i], f); return a + (cub(&t[s + 1][m][(size_t)i], f) - a) * su; }
    float open(int s, float su, double ph) const { const double x = ph * FLOW; const int i = (int)x; const float f = (float)(x - i), a = flow[s][i] + (flow[s][i + 1] - flow[s][i]) * f, b = flow[s + 1][i] + (flow[s + 1][i + 1] - flow[s + 1][i]) * f; return a + (b - a) * su; }
};

}  // namespace glottis
}  // namespace al
