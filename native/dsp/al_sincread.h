// task NB (8 Dec 2026, lane N's 'NB still needs SQRD'): a band-limited read of a sample at a pitched-up speed, after the
// page's SQRD (task SQ3b part b): a Kaiser-windowed sinc (beta 7; 16 zero crossings = 32 taps, twice the page's 8, so the
// cut-off is sharper and less of the top is dulled), 1024 phases (nearest phase), the cut-off lowered in quarter-octave
// bands for faster reads (speed 1 to 4: cut-off 1/speed rounded down a band, 9 bands). Each phase's taps sum to 1 (no level change). A read at speed 1 or slower keeps the instrument's 4-point cubic (nothing folds back there).
// The table (1.2 MB) is built once, off the audio thread: every instrument that uses it calls sincBank() in its constructor.
#pragma once
#include <cmath>
#include <vector>

namespace al {
namespace dsp {

struct SincBank {
    static constexpr int ZC = 16, TAPS = 2 * ZC, PH = 1024, BANDS = 9;
    std::vector<float> t;   // [band][phase 0..PH][tap]
    SincBank() : t((size_t)BANDS * (PH + 1) * TAPS) {
        auto i0 = [](double x) { double s = 1, d = 1; for (int k = 1; k < 40; k++) { d *= (x / 2) / k; s += d * d; } return s; };
        const double beta = 7, ib = 1 / i0(beta), PI = 3.141592653589793;
        for (int b = 0; b < BANDS; b++) {
            const double fc = std::exp2(-b / 4.0);
            for (int p = 0; p <= PH; p++) {
                const double f = (double)p / PH;
                float* row = &t[((size_t)b * (PH + 1) + p) * TAPS];
                double sum = 0, h[TAPS];
                for (int k = 0; k < TAPS; k++) {
                    const double d = (k - (ZC - 1)) - f;   // tap k reads sample i - (ZC - 1) + k; x = i + f
                    const double u = d / ZC, w = std::fabs(u) >= 1 ? 0 : i0(beta * std::sqrt(1 - u * u)) * ib;
                    const double a = PI * fc * d, s = std::fabs(a) < 1e-12 ? 1 : std::sin(a) / a;
                    h[k] = fc * s * w; sum += h[k];
                }
                for (int k = 0; k < TAPS; k++) row[k] = (float)(h[k] / sum);
            }
        }
    }
    // the band for a read speed: 0 up to speed 1, then one band per quarter octave (rounded up), at most 4x
    static int band(double speed) {
        if (!(speed > 1)) return 0;
        const int b = (int)std::ceil(4 * std::log2(speed) - 1e-6);
        return b < 0 ? 0 : b >= BANDS ? BANDS - 1 : b;
    }
    const float* taps(int b, double frac) const {
        int p = (int)(frac * PH + .5); if (p < 0) p = 0; if (p > PH) p = PH;
        return &t[((size_t)b * (PH + 1) + p) * TAPS];
    }
};

inline const SincBank& sincBank() { static const SincBank b; return b; }

// read at x with the band for |speed|; at(k) returns sample k (the caller's edges: zero, loop or reverse)
template <class At> inline double sincRead(const SincBank& sb, At&& at, double x, double speed) {
    const double fl = std::floor(x); const long i = (long)fl;
    const float* h = sb.taps(SincBank::band(std::fabs(speed)), x - fl);
    double y = 0;
    for (int k = 0; k < SincBank::TAPS; k++) y += h[k] * at(i - (SincBank::ZC - 1) + k);
    return y;
}

}  // namespace dsp
}  // namespace al
