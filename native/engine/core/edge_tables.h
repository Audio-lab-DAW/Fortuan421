// SPDX-License-Identifier: GPL-3.0-or-later
// Band-limited edges and quick maths, shared by the instruments that draw their waves (Starlings, the two-part synth's engines).
// A wave is written plainly, sample by sample, HALF samples late; where it jumps or bends, a row of a table (a windowed sinc,
// added up once or twice) is laid over it. Fold-back stays under -100 dB at C8 for a wave's cost of a few edges a cycle.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <vector>

namespace al {
namespace edge {

constexpr int TAPS = 32, HALF = 16, PHASES = 512;

// ---- the band-limited step and slope, as what is missing between them and the naive ones
struct EdgeTables {
    alignas(16) float step[(PHASES + 1) * TAPS], slope[(PHASES + 1) * TAPS];
    static double bi0(double x) { double s = 1, t = 1; for (int k = 1; k < 50; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; }
    EdgeTables() {
        constexpr int OS = 64, N = 2 * HALF * OS;                // the step's shape, 64 points a sample
        std::vector<double> h(N + 1), I(N + 1), J(N + 1);
        const double beta = 9.5, cut = .46, d = bi0(beta);
        for (int i = 0; i <= N; i++) {
            const double t = (double)(i - HALF * OS) / OS, x = 2 * cut * t, u = t / HALF;
            h[i] = (std::fabs(x) < 1e-12 ? 1 : std::sin(3.14159265358979323846 * x) / (3.14159265358979323846 * x)) * bi0(beta * std::sqrt(std::max(0.0, 1 - u * u))) / d;
        }
        for (int i = 1; i <= N; i++) I[i] = I[i - 1] + .5 * (h[i] + h[i - 1]);
        for (int i = 0; i <= N; i++) I[i] /= I[N] > 0 && i < N ? I[N] : 1;
        I[N] = 1;
        for (int i = 1; i <= N; i++) J[i] = J[i - 1] + .5 * (I[i] + I[i - 1]) / OS;   // the slope: the step added up, in samples
        auto at = [&](const std::vector<double>& v, double pos) { const int k = std::min(N - 1, std::max(0, (int)pos)); return v[k] + (v[k + 1] - v[k]) * (pos - k); };
        const double end = J[N] - HALF;                          // 0 but for rounding: the kernel is even
        for (int p = 0; p <= PHASES; p++) for (int j = 0; j < TAPS; j++) {
            const double t = (j - (HALF - 1)) - (double)p / PHASES, pos = (t + HALF) * OS;
            const bool after = j >= HALF;                        // the edge lies between samples HALF-1 and HALF of the row
            const double s = pos <= 0 ? 0 : pos >= N ? 1 : at(I, pos), r = pos <= 0 ? 0 : pos >= N ? t : at(J, pos) - end * pos / N;
            step[p * TAPS + j] = (float)(s - (after ? 1 : 0)); slope[p * TAPS + j] = (float)(r - (after ? t : 0));
        }
    }
    static const EdgeTables& get() { static const EdgeTables t; return t; }
    static void add(const float* tab, double place, float height, float* o) {   // place 0..1 after sample 0 of o's row (its HALF-1)
        const double q = place * PHASES; const int p = std::min(PHASES - 1, (int)q); const float u = (float)(q - p);
        const float* a = tab + p * TAPS; const float* b = a + TAPS;
        for (int j = 0; j < TAPS; j++) o[j] += height * (a[j] + (b[j] - a[j]) * u);
    }
};

// quick maths for a value per voice and tick (the compiler takes several at once); errors: 2^x 3e-7, sine 2e-6, tangent 2e-4 at the top
inline float qexp2(float x) {
    x = x < -60.f ? -60.f : x > 60.f ? 60.f : x;
    const int32_t i = (int32_t)(x + 1000.f) - 1000; const float f = x - (float)i;
    const float m = 1.f + f * (.69314718f + f * (.24022651f + f * (.05550357f + f * (.00961541f + f * (.00133989f + f * .000154f)))));
    const int32_t e = (i + 127) << 23; float s; std::memcpy(&s, &e, 4);
    return m * s;
}
inline float qsin(float turns) {   // sin(2 pi turns), turns >= 0
    float t = turns - (float)(int32_t)turns; t = t - .5f;         // -0.5..0.5, sign turned
    const float s = t < 0 ? -1.f : 1.f, a = s * t, b = a > .25f ? .5f - a : a, x = 6.2831853f * b, x2 = x * x;
    return -s * x * (1.f - x2 * (.16666667f - x2 * (.0083333310f - x2 * (.00019840874f - x2 * 2.7525562e-6f))));
}
// the same for 0 <= turns < 1, without a choice in it, so a compiler does four or eight side by side
inline float qsin01(float turns) {
    const float t = turns - .5f, b = .25f - std::fabs(std::fabs(t) - .25f), x = 6.2831853f * b, x2 = x * x;
    return -std::copysign(x * (1.f - x2 * (.16666667f - x2 * (.0083333310f - x2 * (.00019840874f - x2 * 2.7525562e-6f)))), t);
}
inline float qtan(float x) { const float x2 = x * x; return x * (945.f - x2 * (105.f - x2)) / (945.f - x2 * (420.f - 15.f * x2)); }

}  // namespace edge
}  // namespace al
