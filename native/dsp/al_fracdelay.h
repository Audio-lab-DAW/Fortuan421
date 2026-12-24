// A read between the samples of a delay line whose delay moves (chorus, flanger, vibrato, tape): task SE1, 23 Dec 2026.
// A straight line between two samples (the old read) is a low pass that opens and closes as the read point slides: up to
// 5 dB down at 15 kHz and 12 dB at 20 kHz half way between two samples, nothing on a sample. A sweeping delay therefore
// dulled the treble and wobbled its level. This read is a Kaiser-windowed sinc, 12 taps (beta 5), 256 phases with a
// straight line between neighbouring phases: flat within 0.1 dB up to 18 kHz at 48 kHz for every position, 1.4 dB down
// at 20 kHz. It needs 6 samples after the read point, so a delay under 8 samples goes over to the 4-point cubic and
// under 3 samples to the straight line, each crossfaded over one or two samples of delay (a flanger near zero keeps its
// place in time: nothing is made late). Header only, no allocation, written fresh for Fortuan.
#pragma once
#include <cmath>

namespace al {
namespace dsp {

struct FracKernel {
    static constexpr int TAPS = 12, HALF = 6, PH = 256;
    float t[(PH + 1) * TAPS];   // row p: the taps for a read p / PH after sample i0; tap j reads sample i0 + j - (HALF - 1)
    FracKernel() {
        auto i0f = [](double x) { double s = 1, d = 1; for (int k = 1; k < 40; k++) { d *= (x / 2) / k; s += d * d; } return s; };
        // the sine by its series (0 to a quarter turn), so the table is the same bits on every machine and maths library
        auto sinq = [](double x) { double s = x, d = x; for (int k = 1; k < 14; k++) { d *= -x * x / ((2 * k) * (2 * k + 1)); s += d; } return s; };
        const double beta = 5, ib = 1 / i0f(beta), PI = 3.14159265358979323846;
        for (int p = 0; p <= PH; p++) {
            const double f = (double)p / PH, spf = sinq(PI * (f <= .5 ? f : 1 - f)); double h[TAPS], sum = 0;   // sin(pi f)
            for (int j = 0; j < TAPS; j++) {
                const int n = j - (HALF - 1); const double d = n - f, u = d / HALF;
                const double w = std::fabs(u) >= 1 ? 0 : i0f(beta * std::sqrt(1 - u * u)) * ib;
                const double a = PI * d, s = d == 0 ? 1 : (n & 1 ? spf : -spf) / a;   // sin(pi (n - f)) = -(-1)^n sin(pi f)
                h[j] = s * w; sum += h[j];
            }
            for (int j = 0; j < TAPS; j++) t[p * TAPS + j] = (float)(h[j] / sum);   // no level change at any position
        }
    }
    static const FracKernel& get() { static const FracKernel k; return k; }   // built once; ask for it off the audio thread
};

// The sample d samples before the newest one of a ring (ring[w] is the newest, mask = size - 1, size a power of two).
// d >= 0; a caller keeps d under size - 8.
inline double fracRead(const FracKernel& K, const float* ring, int mask, int w, double d) {
    if (!(d > 0)) return ring[w & mask];
    const double rp = (double)w - d, fl = std::floor(rp), f = rp - fl;
    const int i0 = (int)fl;
    double ys = 0, yh = 0;
    const double ws = d >= 8 ? 1 : d <= 6 ? 0 : (d - 6) * .5;
    if (ws > 0) {
        const double pf = f * FracKernel::PH; const int p = (int)pf; const float u = (float)(pf - p);
        const float* a = &K.t[p * FracKernel::TAPS]; const float* b = a + FracKernel::TAPS;
        const int s = i0 - (FracKernel::HALF - 1);
        float acc = 0;
        if (s >= 0 && s + FracKernel::TAPS - 1 <= mask) {
            const float* x = ring + s;
            for (int j = 0; j < FracKernel::TAPS; j++) acc += (a[j] + (b[j] - a[j]) * u) * x[j];
        } else {
            for (int j = 0; j < FracKernel::TAPS; j++) acc += (a[j] + (b[j] - a[j]) * u) * ring[(s + j) & mask];
        }
        ys = acc;
        if (ws >= 1) return ys;
    }
    const double x0 = ring[i0 & mask], x1 = ring[(i0 + 1) & mask];
    const double wh = d >= 3 ? 1 : d <= 2 ? 0 : d - 2;
    double y = x0 + (x1 - x0) * f;
    if (wh > 0) {
        const double xm = ring[(i0 - 1) & mask], x2 = ring[(i0 + 2) & mask];
        const double c1 = .5 * (x1 - xm), c2 = xm - 2.5 * x0 + 2 * x1 - .5 * x2, c3 = .5 * (x2 - xm) + 1.5 * (x0 - x1);
        yh = ((c3 * f + c2) * f + c1) * f + x0;
        y += (yh - y) * wh;
    }
    return ws > 0 ? y + (ys - y) * ws : y;
}

}  // namespace dsp
}  // namespace al
