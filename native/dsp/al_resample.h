// The one offline sample rate converter (task ONE, 22 Dec 2026): whole buffers, off the audio thread. Play-time reads use
// al_sincread.h. A Kaiser-windowed sinc (48 zero crossings a side, beta 9), cut just under the lower of the two rates' top
// frequencies: flat to about 0.9 of it (19.8 kHz at 44.1 kHz), everything that would fold back about 90 dB down. The usual
// rates are whole-number ratios (44.1 to 48 kHz = 160 : 147), so each phase that occurs has its own exact row of taps; an
// odd ratio reads between the rows of a 1024-phase table.
//   resample(in, n, stride, from, to, out, m)   m samples; output i is the input at i * from / to; silence outside the input
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace al {
namespace dsp {

class Resampler {
public:
    static constexpr int ZC = 48;
    Resampler(double from, double to) : step_(from / to) {
        const double cut = std::min(1.0, to / from) * 0.95;
        half_ = (int)std::ceil(ZC / std::min(1.0, to / from)); taps_ = 2 * half_;
        taps_ = (taps_ + 7) & ~7;                            // the sum below runs in eights
        const double f = std::round(from), t = std::round(to);
        if (std::fabs(from - f) < 1e-9 && std::fabs(to - t) < 1e-9 && f > 0 && t > 0) {
            const int64_t g = std::gcd((int64_t)f, (int64_t)t);
            num_ = (int64_t)f / g; den_ = (int64_t)t / g;
            if (den_ > MAXROWS) num_ = den_ = 0;
        }
        const int rows = den_ ? (int)den_ : PH + 1;
        tab_.resize((size_t)rows * taps_);
        std::vector<double> h((size_t)taps_);
        const double ib = 1 / bessel0(BETA);
        for (int p = 0; p < rows; p++) {
            const double fr = den_ ? (double)p / (double)den_ : (double)p / PH;
            double sum = 0;
            for (int k = 0; k < taps_; k++) {
                const double d = (k - (half_ - 1)) - fr, u = d / half_, a = PI * cut * d;
                h[k] = std::fabs(u) >= 1 ? 0 : (std::fabs(a) < 1e-12 ? 1 : std::sin(a) / a) * bessel0(BETA * std::sqrt(1 - u * u)) * ib;
                sum += h[k];
            }
            for (int k = 0; k < taps_; k++) tab_[(size_t)p * taps_ + k] = (float)(h[k] / sum);   // no level change
        }
    }
    void run(const float* in, size_t n, size_t stride, float* out, size_t m) const {
        std::vector<float> x(n + 2 * (size_t)taps_, 0.f);    // silence on both sides: no edge tests in the loop
        for (size_t i = 0; i < n; i++) x[i + taps_] = in[i * stride];
        const float* b = x.data() + taps_ - (half_ - 1);
        for (size_t i = 0; i < m; i++) {
            int64_t at; float y;
            if (den_) {
                const int64_t q = (int64_t)i * num_; at = q / den_;
                y = at < (int64_t)n + half_ ? dot(b + at, &tab_[(size_t)(q % den_) * taps_]) : 0.f;
            } else {
                const double t = (double)i * step_, fl = std::floor(t), p = (t - fl) * PH; const int r = std::min((int)p, PH - 1); const float w = (float)(p - r);
                at = (int64_t)fl;
                y = 0;
                if (at < (int64_t)n + half_) { const float a = dot(b + at, &tab_[(size_t)r * taps_]); y = a + w * (dot(b + at, &tab_[(size_t)(r + 1) * taps_]) - a); }
            }
            out[i] = y;
        }
    }

private:
    static constexpr int PH = 1024, MAXROWS = 2048;
    static constexpr double BETA = 9, PI = 3.14159265358979323846;
    static double bessel0(double x) { double s = 1, d = 1; for (int k = 1; k < 50; k++) { d *= (x / 2) / k; s += d * d; } return s; }
    float dot(const float* x, const float* h) const {        // eight running sums: the compiler can use SIMD without fast-math
        float a[8] = {};
        for (int k = 0; k < taps_; k += 8) for (int j = 0; j < 8; j++) a[j] += x[k + j] * h[k + j];
        return ((a[0] + a[4]) + (a[1] + a[5])) + ((a[2] + a[6]) + (a[3] + a[7]));
    }
    double step_;
    int half_ = 0, taps_ = 0;
    int64_t num_ = 0, den_ = 0;                              // step as a fraction; 0 = use the 1024-phase table
    std::vector<float> tab_;
};

inline void resample(const float* in, size_t n, size_t stride, double from, double to, float* out, size_t m) {
    if (from == to) { for (size_t i = 0; i < m; i++) out[i] = i < n ? in[i * stride] : 0.f; return; }
    Resampler(from, to).run(in, n, stride, out, m);
}

}  // namespace dsp
}  // namespace al
