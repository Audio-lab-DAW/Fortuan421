// Saturation (task NB, N1): curves for drive and clipping, and a first-order antiderivative anti-aliasing (ADAA)
// wrapper (Parker, Zavalishin, Le Bivic, "Reducing the aliasing of nonlinear waveshaping using continuous-time
// convolution", DAFx 2016), which cuts aliasing without oversampling. Written fresh for AudioLab.
#pragma once
#include "al_dsp_base.h"
#include <vector>

namespace al {
namespace dsp {
namespace sat {

inline double tanhS(double x) { return std::tanh(x); }
// cubic soft clip: linear near 0, flat at +-1 from |x| = 1.5
inline double soft(double x) { if (x > 1.5) return 1; if (x < -1.5) return -1; return x - (4.0 / 27.0) * x * x * x; }
inline double hard(double x) { return clampd(x, -1, 1); }
// asymmetric (tube-like even harmonics): a bias into tanh, its DC taken out
inline double asym(double x, double bias = 0.3) { return std::tanh(x + bias) - std::tanh(bias); }
// sine fold: folds back past +-1 (wavefolder)
inline double fold(double x) { return std::sin(x * kPi * 0.5); }

// antiderivatives of the curves above (for ADAA)
inline double tanhAD(double x) { const double a = std::fabs(x); return a > 20 ? a - 0.6931471805599453 : std::log(std::cosh(x)); }
inline double softAD(double x) {
    if (x > 1.5) return x - 1.5 + (1.5 * 1.5 / 2 - (1.0 / 27.0) * 1.5 * 1.5 * 1.5 * 1.5);
    if (x < -1.5) return -x - 1.5 + (1.5 * 1.5 / 2 - (1.0 / 27.0) * 1.5 * 1.5 * 1.5 * 1.5);
    return x * x / 2 - (1.0 / 27.0) * x * x * x * x;
}
inline double hardAD(double x) { const double a = std::fabs(x); return a <= 1 ? x * x / 2 : a - 0.5; }

}  // namespace sat

// first-order ADAA: y = (F(x) - F(x1)) / (x - x1), the curve itself when the step is tiny. Adds half a sample of delay.
struct Adaa {
    enum Curve { Tanh, Soft, Hard };
    double x1 = 0, F1 = 0; Curve c = Tanh;
    void setCurve(Curve cv) { c = cv; reset(); }
    void reset() { x1 = 0; F1 = AD(0); }
    double f(double x) const { return c == Tanh ? std::tanh(x) : c == Soft ? sat::soft(x) : sat::hard(x); }
    double AD(double x) const { return c == Tanh ? sat::tanhAD(x) : c == Soft ? sat::softAD(x) : sat::hardAD(x); }
    double tick(double x) {
        const double F = AD(x), dx = x - x1;
        const double y = std::fabs(dx) < 1e-6 ? f(0.5 * (x + x1)) : (F - F1) / dx;
        x1 = x; F1 = F;
        return y;
    }
};

// A curve with its antiderivative on a table (task SE3, 24 Dec 2026): ADAA for curves that have no closed antiderivative
// (the Drum Bus's hard shape u / (1 + u^8)^(1/8)), and without a log and an exp per sample for those that have one.
// F is the integral of the curve from 0 (five-point Gauss-Legendre per cell), kept with the curve's own value at 256
// points per unit over +-8 and read by a cubic Hermite through both (so F is smooth and its slope at every point is
// the curve itself; error under 1e-10 for the curves in use, sat_check measures it). Past +-8 the curve is taken as flat
// at its value there (tanh(8) is 1 - 2e-7). Build it off the audio thread (a device's constructor); reading is lock-free.
struct AdState { double x = 0, F = 0; };
struct AdCurve {
    static constexpr int kPer = 256, kX = 8, kN = 2 * kX * kPer + 1;
    std::vector<double> t;   // pairs: F, curve / kPer
    double (*fn)(double);
    explicit AdCurve(double (*g)(double)) : t(2 * (size_t)kN), fn(g) {
        static const double gx[5] = {-0.9061798459386640, -0.5384693101056831, 0.0, 0.5384693101056831, 0.9061798459386640};
        static const double gw[5] = {0.2369268850561891, 0.4786286704993665, 0.5688888888888889, 0.4786286704993665, 0.2369268850561891};
        const double h = 1.0 / kPer; const int c = kX * kPer;
        auto cell = [&](int i) { const double a = -kX + i * h; double q = 0; for (int j = 0; j < 5; j++) q += gw[j] * g(a + 0.5 * h * (1 + gx[j])); return 0.5 * h * q; };
        t[2 * (size_t)c] = 0;
        for (int i = c; i < kN - 1; i++) t[2 * (size_t)(i + 1)] = t[2 * (size_t)i] + cell(i);
        for (int i = c; i > 0; i--) t[2 * (size_t)(i - 1)] = t[2 * (size_t)i] - cell(i - 1);
        for (int i = 0; i < kN; i++) t[2 * (size_t)i + 1] = g(-kX + i * h) * h;
    }
    double ad(double u) const {
        if (u >= kX) return t[2 * (size_t)(kN - 1)] + t[2 * (size_t)(kN - 1) + 1] * kPer * (u - kX);
        if (u <= -kX) return t[0] + t[1] * kPer * (u + kX);
        const double q = (u + kX) * kPer; int i = (int)q; if (i > kN - 2) i = kN - 2;
        const double a = q - i; const double* e = &t[2 * (size_t)i];
        const double p0 = e[0], m0 = e[1], p1 = e[2], m1 = e[3];
        return p0 + a * (m0 + a * ((3 * (p1 - p0) - 2 * m0 - m1) + a * (2 * (p0 - p1) + m0 + m1)));
    }
    // one first-order ADAA step (the curve itself, at the middle, when the input has hardly moved)
    double tick(AdState& s, double u) const {
        const double Fu = ad(u), d = u - s.x;
        const double y = (d > 1e-4 || d < -1e-4) ? (Fu - s.F) / d : fn(0.5 * (u + s.x));
        s.x = u; s.F = Fu; return y;
    }
};

// What first-order ADAA costs, and its cure (task SE3, 24 Dec 2026). The step above gives the curve's output averaged
// over one sample step, so on its own it also lowers the top like a two-point average: -1.1 dB at 15 kHz when it runs at
// 96 kHz, -5 dB at 48 kHz (measured through the Drive: a quiet 15 kHz tone came out 1.06 dB lower than a 1 kHz one).
// AdaaFlat is the one-pole that takes this back: y = (1 + b) x - b y1 with b = 0.9, the inverse of the average with its
// pole moved in from -1 to -0.9. Average and cure together: gain 1 at 0 Hz, within 0.01 dB of 1 up to 0.23 of the rate
// (0.16 dB down at 0.42 of it), never above 1 anywhere, and the half sample of delay is gone as well. Run it right after
// the ADAA step, at the same rate, on the shaped sound (or on a sum of shaped sounds: it is linear). Use it only where
// the curve runs at 2x the sample rate or more: what has folded back to just under half of the running rate is lifted
// with the rest (by up to 25 dB), which is harmless when a decimation filter removes that region and harmful when not.
// (The overtones a curve makes are averaged a little less than the sound that passes straight through, so the cure
// leaves those between 12 and 19 kHz up to 1 dB above exact at 2x, 0.3 dB at 4x.)
struct AdaaFlat {
    double y = 0;
    double tick(double x) { y = 1.9 * x - 0.9 * y; return y; }
    void reset() { y = 0; }
    void flushAll() { y = flush(y); }
};

}  // namespace dsp
}  // namespace al
