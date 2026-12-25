// A step in a sound that stays inside the band (25 Dec 2026; Obsidian). A value that jumps between two samples has overtones
// without end, and those above half the rate fold back as wrong notes. Here the jump is the running sum of a Kaiser-windowed
// sinc, 16 samples to either side: what is left of the folded tones lies 85 dB and more under the wave.
// step() adds what the band-limited jump has more than a plain one, so the caller writes its plain steps kLate samples late.
#pragma once
#include <cmath>
#include <vector>

namespace al {

struct BandStep {
    static constexpr int kSide = 16, kPer = 128, kN = 2 * kSide * kPer + 1, kLate = kSide;
    std::vector<float> t;
    BandStep() : t((size_t)kN + 1) {
        auto i0 = [](double x) { double s = 1, d = 1; for (int k = 1; k < 50; k++) { d *= (x / (2 * k)) * (x / (2 * k)); s += d; } return s; };
        const double pi = 3.141592653589793, fc = .455, beta = 8, ib = 1 / i0(beta); std::vector<double> h((size_t)kN), a((size_t)kN);
        for (int i = 0; i < kN; i++) { const double d = (double)i / kPer - kSide, r = d / kSide; h[(size_t)i] = (std::fabs(d) < 1e-12 ? 2 * fc : std::sin(2 * pi * fc * d) / (pi * d)) * i0(beta * std::sqrt(std::fmax(0, 1 - r * r))) * ib; }
        for (int i = 1; i < kN; i++) a[(size_t)i] = a[(size_t)i - 1] + .5 * (h[(size_t)i - 1] + h[(size_t)i]) / kPer;
        for (int i = 0; i < kN; i++) t[(size_t)i] = (float)(a[(size_t)i] / a[(size_t)kN - 1]);
        t[(size_t)kN] = 1;
    }
    static const BandStep& get() { static const BandStep b; return b; }   // built once; ask for it off the audio thread
    // ring[w] is the sample being written now, mask = its size - 1 (64 or more). A jump of `by` happened `ago` samples before now
    // (0 up to 1): it is added around the sample kLate ago; ring holds only the difference, add it to the plain steps kLate late
    void step(double* ring, int mask, int w, double ago, double by) const {
        for (int j = 0; j < 2 * kSide; j++) {   // j: samples after the one kLate + kSide - 1 before now
            const double d = j - (kSide - 1) - 1 + ago, x = (d + kSide) * kPer; if (x < 0) continue;
            const int i = (int)x; const double v = t[(size_t)i] + (t[(size_t)i + 1] - t[(size_t)i]) * (x - i);
            ring[(w + j) & mask] += by * (v - (d >= 0 ? 1 : 0));
        }
    }
};

}  // namespace al
