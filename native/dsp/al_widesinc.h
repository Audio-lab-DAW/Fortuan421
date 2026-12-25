// SPDX-License-Identifier: GPL-3.0-or-later
// A read between the samples for sound that changes its sample rate for good (Throat's tube has a clock of its own, 25 Dec 2026): 32 taps, 512
// phases with a straight line between them, Kaiser window (beta 8.5). Everything that isn't in the sound stays 88 dB down; flat within 0.1 dB up to
// 0.4 of the ring's rate. The 12 taps of al_fracdelay.h leave images at -56 dB, right for a chorus and not for this. Header only.
#pragma once
#include <cmath>
#include <cstring>

namespace al {
namespace dsp {

struct WideKernel {
    static constexpr int TAPS = 32, HALF = 16, PH = 512;
    alignas(16) float t[(PH + 1) * TAPS];
    WideKernel() {
        auto i0f = [](double x) { double s = 1, d = 1; for (int k = 1; k < 60; k++) { d *= (x / 2) / k; s += d * d; } return s; };
        auto sinq = [](double x) { double s = x, d = x; for (int k = 1; k < 14; k++) { d *= -x * x / ((2 * k) * (2 * k + 1)); s += d; } return s; };
        const double beta = 8.5, ib = 1 / i0f(beta), PI = 3.14159265358979323846;
        for (int p = 0; p <= PH; p++) {
            const double f = (double)p / PH, spf = sinq(PI * (f <= .5 ? f : 1 - f)); double h[TAPS], sum = 0;
            for (int j = 0; j < TAPS; j++) {
                const int n = j - (HALF - 1); const double d = n - f, u = d / HALF, w = std::fabs(u) >= 1 ? 0 : i0f(beta * std::sqrt(1 - u * u)) * ib;
                h[j] = (d == 0 ? 1 : (n & 1 ? spf : -spf) / (PI * d)) * w; sum += h[j];
            }
            for (int j = 0; j < TAPS; j++) t[p * TAPS + j] = (float)(h[j] / sum);
        }
    }
    static const WideKernel& get() { static const WideKernel k; return k; }   // ask for it off the audio thread first
    // the sample `d` before the newest (ring[w]; mask = size - 1), d >= 16
    float read(const float* ring, int mask, int w, double d) const {
        const double rp = (double)w - d + (mask + 1); const int i0 = (int)rp; const double pf = (rp - i0) * PH; const int p = (int)pf; const float u = (float)(pf - p);
        const float *a = &t[p * TAPS], *b = a + TAPS, *x; float tmp[TAPS]; const int s = (i0 - (HALF - 1)) & mask;
        if (s + TAPS <= mask + 1) x = ring + s; else { const int c = mask + 1 - s; std::memcpy(tmp, ring + s, sizeof(float) * (size_t)c); std::memcpy(tmp + c, ring, sizeof(float) * (size_t)(TAPS - c)); x = tmp; }
        typedef float F4 __attribute__((vector_size(16))); F4 acc{}; const F4 uu = {u, u, u, u};
        for (int j = 0; j < TAPS; j += 4) { F4 A, B, X; std::memcpy(&A, a + j, 16); std::memcpy(&B, b + j, 16); std::memcpy(&X, x + j, 16); acc += (A + (B - A) * uu) * X; }
        return acc[0] + acc[1] + acc[2] + acc[3];
    }
};

}  // namespace dsp
}  // namespace al
