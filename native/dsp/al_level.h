// Peak and power of a run of samples (task ONE, 22 Dec 2026), in eight lanes so the compiler uses SIMD without fast-math.
// A NaN never becomes the peak.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace al {
namespace dsp {

inline float peak(const float* x, size_t n) {
    float a[8] = {}; size_t i = 0;
    for (; i + 8 <= n; i += 8) for (int j = 0; j < 8; j++) { const float v = std::fabs(x[i + j]); a[j] = v > a[j] ? v : a[j]; }
    float m = 0; for (float v : a) m = std::max(m, v);
    for (; i < n; i++) m = std::max(m, std::fabs(x[i]));
    return m;
}
inline float peak(const float* L, const float* R, size_t n) { return std::max(peak(L, n), peak(R, n)); }

inline double sumSquares(const float* x, size_t n) {
    double a[8] = {}; size_t i = 0;
    for (; i + 8 <= n; i += 8) for (int j = 0; j < 8; j++) { const double v = x[i + j]; a[j] += v * v; }
    double s = 0; for (double v : a) s += v;
    for (; i < n; i++) s += (double)x[i] * x[i];
    return s;
}

}  // namespace dsp
}  // namespace al
