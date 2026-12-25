// The tones of a plate and of a skin (25 Dec 2026): for the Filter's Ring in key (filter_models.h) and its picture in the app.
#pragma once
#include <algorithm>

namespace al {
namespace plate {

constexpr int kTones = 32;

// the pitches of a round skin over its lowest (zeros of the Bessel functions) and of a plate that rests on its edges, 1 : 1.32
inline const double* ratios(bool skin) {
    static const double kSkin[kTones] = {1, 1.5933, 2.1355, 2.2954, 2.6531, 2.9173, 3.1555, 3.5001, 3.5985, 3.6475, 4.0589, 4.1317, 4.2304, 4.601, 4.6101, 4.8319,
                                         4.9033, 5.0836, 5.1308, 5.4121, 5.5404, 5.5531, 5.6508, 5.9765, 6.0194, 6.1526, 6.1631, 6.2087, 6.4827, 6.5286, 6.669, 6.7462};
    static const struct Plate { double r[kTones]; Plate() {
        double a[144]; int n = 0; for (int i = 1; i <= 12; i++) for (int j = 1; j <= 12; j++) a[n++] = i * i / (1.32 * 1.32) + j * j;
        std::sort(a, a + n); for (int i = 0; i < kTones; i++) r[i] = a[i] / a[0]; } } flat;
    return skin ? kSkin : flat.r;
}

}  // namespace plate
}  // namespace al
