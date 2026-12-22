// The one plain biquad (task ONE, 22 Dec 2026): two poles, two zeros, transposed form, state in double, the RBJ cookbook
// shapes. For fixed filters in analysis, meters, exports and clip renders. A cutoff that moves while it plays: Svf
// (al_filters.h). A device that keeps its state its own way (two channels side by side, glided coefficients) takes the
// shape from here with coefs(). Chromium's ported nodes keep Chromium's (engine/core/biquad.h).
#pragma once
#include "al_dsp_base.h"

namespace al {
namespace dsp {

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    void flushState() { z1 = flush(z1); z2 = flush(z2); }   // now and then, so a silent tail never runs on denormals
    void shape(const Biquad& s) { b0 = s.b0; b1 = s.b1; b2 = s.b2; a1 = s.a1; a2 = s.a2; }   // a new setting while it sounds: the state stays
    void coefs(double* o) const { o[0] = b0; o[1] = b1; o[2] = b2; o[3] = a1; o[4] = a2; }
    // a whole buffer in place; rev = from the end to the start (forwards then backwards = zero phase)
    void run(float* x, size_t n, bool rev = false) {
        if (rev) for (size_t i = n; i-- > 0;) x[i] = (float)run(x[i]);
        else for (size_t i = 0; i < n; i++) x[i] = (float)run(x[i]);
    }

    static Biquad lowpass(double f, double q, double sr) { const W w(f, q, sr); return make((1 - w.c) / 2, 1 - w.c, (1 - w.c) / 2, 1 + w.al, -2 * w.c, 1 - w.al); }
    static Biquad highpass(double f, double q, double sr) { const W w(f, q, sr); return make((1 + w.c) / 2, -(1 + w.c), (1 + w.c) / 2, 1 + w.al, -2 * w.c, 1 - w.al); }
    static Biquad bandpass(double f, double q, double sr) { const W w(f, q, sr); return make(w.al, 0, -w.al, 1 + w.al, -2 * w.c, 1 - w.al); }   // 0 dB at the centre
    static Biquad allpass(double f, double q, double sr) { const W w(f, q, sr); return make(1 - w.al, -2 * w.c, 1 + w.al, 1 + w.al, -2 * w.c, 1 - w.al); }
    static Biquad bell(double f, double q, double db, double sr) {
        const W w(f, q, sr); const double A = std::pow(10.0, db / 40);
        return make(1 + w.al * A, -2 * w.c, 1 - w.al * A, 1 + w.al / A, -2 * w.c, 1 - w.al / A);
    }
    static Biquad lowShelf(double f, double q, double db, double sr) {
        const W w(f, q, sr); const double A = std::pow(10.0, db / 40), s = 2 * std::sqrt(A) * w.al, p = A + 1, m = A - 1;
        return make(A * (p - m * w.c + s), 2 * A * (m - p * w.c), A * (p - m * w.c - s), p + m * w.c + s, -2 * (m + p * w.c), p + m * w.c - s);
    }
    static Biquad highShelf(double f, double q, double db, double sr) {
        const W w(f, q, sr); const double A = std::pow(10.0, db / 40), s = 2 * std::sqrt(A) * w.al, p = A + 1, m = A - 1;
        return make(A * (p + m * w.c + s), -2 * A * (m + p * w.c), A * (p + m * w.c - s), p - m * w.c + s, 2 * (m - p * w.c), p - m * w.c - s);
    }

private:
    struct W { double c, al; W(double f, double q, double sr) { const double w = kTau * f / sr; c = std::cos(w); al = std::sin(w) / (2 * q); } };
    static Biquad make(double B0, double B1, double B2, double A0, double A1, double A2) { Biquad b; b.b0 = B0 / A0; b.b1 = B1 / A0; b.b2 = B2 / A0; b.a1 = A1 / A0; b.a2 = A2 / A0; return b; }
};

}  // namespace dsp
}  // namespace al
