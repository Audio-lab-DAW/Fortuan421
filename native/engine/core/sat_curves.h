// The ten curves of the Drive and of Saturate (dev_sat.h), their antiderivatives and their make-up. A file of its own because the
// app draws the wave that comes out of them with the very same functions (native/app/devices/fx_pics2.cpp).
#pragma once
#include <cmath>

namespace al {
namespace sat {

constexpr double PI = 3.141592653589793, LN2 = 0.6931471805599453, HP = PI / 2, TP = 2 / PI;
inline double T25() { static const double t = std::tanh(.25); return t; }
inline double lc(double x) { const double a = std::fabs(x); return a + std::log1p(std::exp(-2 * a)) - LN2; }

// the model's curve
inline double fN(int m, double x) {
    const double a = std::fabs(x);
    switch (m) {
        case 0: return std::tanh(x);
        case 1: return std::tanh(x + .25) - T25();
        case 2: return a >= 1 ? (x < 0 ? -1 : 1) : 1.5 * (x - x * x * x / 3);
        case 3: return x / (1 + a);
        case 4: { const double y = 1 - std::exp(-a); return x < 0 ? -y : y; }
        case 5: return x >= 0 ? 1 - std::exp(-x) : .5 * (std::exp(2 * x) - 1);
        case 6: return a >= 1 ? (x < 0 ? -1 : 1) : std::sin(HP * x);
        case 7: return x > 1 ? 1 : (x < -1 ? -1 : x);
        case 8: { const double p = x + 1, t = p - 4 * std::floor(p * .25); return t < 2 ? t - 1 : 3 - t; }
        case 9: return std::tanh(a);
    }
    return std::tanh(x);
}
// its antiderivative
inline double FN(int m, double x) {
    const double a = std::fabs(x);
    switch (m) {
        case 0: return lc(x);
        case 1: return lc(x + .25) - x * T25();
        case 2: return a <= 1 ? 1.5 * (.5 * x * x - x * x * x * x / 12) : .625 + a - 1;
        case 3: return a - std::log1p(a);
        case 4: return a + std::exp(-a) - 1;
        case 5: return x >= 0 ? x + std::exp(-x) - 1 : .25 * std::exp(2 * x) - .5 * x - .25;
        case 6: return a <= 1 ? -TP * std::cos(HP * x) : a - 1;
        case 7: return a <= 1 ? .5 * x * x : a - .5;
        case 8: { const double p = x + 1, t = p - 4 * std::floor(p * .25); if (t < 2) { const double u = t - 1; return .5 * u * u; } const double u = 3 - t; return 1 - .5 * u * u; }
        case 9: return x < 0 ? -lc(x) : lc(x);
    }
    return lc(x);
}
// 1 / the model's output at drive g: full scale in, full scale out
inline double norm(int m, double g) {
    double v;
    switch (m) {
        case 0: case 9: v = std::tanh(g); break;
        case 1: v = std::tanh(g + .25) - T25(); break;
        case 2: v = g < 1 ? 1.5 * (g - g * g * g / 3) : 1; break;
        case 3: v = g / (1 + g); break;
        case 4: case 5: v = 1 - std::exp(-g); break;
        case 6: v = g < 1 ? std::sin(HP * g) : 1; break;
        case 7: v = g < 1 ? g : 1; break;
        default: v = 1;
    }
    return v > 1e-6 ? 1 / v : 1;
}

}  // namespace sat
}  // namespace al
