// A held value that jumps between two samples, without the fold-back of a naive jump (25 Dec 2026: the crusher in Ballistic's
// filter). The naive staircase plus what is missing between it and a band-limited step, 16 samples long; 8 samples late.
#pragma once
#include <algorithm>
#include <cmath>

namespace al {
namespace dsp {

struct SoftEdge {
    static constexpr int kTaps = 16, kHalf = 8, kPhases = 256;
    float t[(kPhases + 1) * kTaps];
    static const SoftEdge& get() { static const SoftEdge e; return e; }   // made off the audio thread by whoever holds a SoftHold
private:
    static double bi0(double x) { double s = 1, q = 1; for (int k = 1; k < 40; k++) { q *= (x / (2 * k)) * (x / (2 * k)); s += q; } return s; }
    SoftEdge() {
        constexpr int OS = 256, N = 2 * kHalf * OS;
        static double I[N + 1];
        const double beta = 8.5, cut = .43, d = bi0(beta), pi = 3.14159265358979323846;
        auto h = [&](int i) { const double x = 2 * cut * (i - N / 2) / OS, u = (i - N / 2) / (double)(N / 2); return (std::fabs(x) < 1e-12 ? 1 : std::sin(pi * x) / (pi * x)) * bi0(beta * std::sqrt(std::max(0.0, 1 - u * u))) / d; };
        I[0] = 0; for (int i = 1; i <= N; i++) I[i] = I[i - 1] + .5 * (h(i) + h(i - 1));
        for (int p = 0; p <= kPhases; p++) for (int j = 0; j < kTaps; j++) {   // the jump lies p / kPhases after sample kHalf - 1 of the row
            const double x = (j - (kHalf - 1) + kHalf) * OS - (double)p / kPhases * OS; const int i = (int)std::floor(x);
            const double s = i < 0 ? 0 : i >= N ? 1 : (I[i] + (I[i + 1] - I[i]) * (x - i)) / I[N];
            t[p * kTaps + j] = (float)(s - (j >= kHalf ? 1 : 0));
        }
    }
};
// one channel of it. put(): the value jumps to v, `ago` samples (0..1) before the sample that comes next; next(): that sample
struct SoftHold {
    float r[SoftEdge::kTaps], old[SoftEdge::kHalf]; float now; int at;
    void reset() { std::fill(r, r + SoftEdge::kTaps, 0.f); std::fill(old, old + SoftEdge::kHalf, 0.f); now = 0; at = 0; }
    void put(float v, double ago) {
        const double q = (1 - ago) * SoftEdge::kPhases; const int p = std::max(0, std::min(SoftEdge::kPhases - 1, (int)q)); const float f = (float)(q - p), h = v - now;
        const float* a = SoftEdge::get().t + p * SoftEdge::kTaps; const float* b = a + SoftEdge::kTaps;
        for (int j = 0; j < SoftEdge::kTaps; j++) r[(at + 1 + j) & (SoftEdge::kTaps - 1)] += h * (a[j] + (b[j] - a[j]) * f);
        now = v;
    }
    float next() {
        at = (at + 1) & (SoftEdge::kTaps - 1);
        float& late = old[at & (SoftEdge::kHalf - 1)]; const float y = late + r[at]; late = now; r[at] = 0; return y;
    }
};

}  // namespace dsp
}  // namespace al
