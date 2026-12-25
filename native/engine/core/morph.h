// Morph: up to five settings of a device as dots on a pad, one finger between them (Fortuan Native, 25 Dec 2026). The engine and
// the picture use the same functions.
//
// How much each dot counts: natural neighbours. The pad is divided so that every place belongs to its closest dot; the finger, put in
// as one more dot, takes land from its neighbours, and each counts by the land it lost. Dots further behind have no say. The pad's own
// edges close the areas, so it works at every place, from one dot to five. At a dot only that one counts.
#pragma once
#include <algorithm>
#include <cmath>

namespace al {
namespace morph {

constexpr int MOST = 5;
struct Pad { int n = 0; double x[MOST] = {}, y[MOST] = {}; };

struct Land {   // a convex area
    int n = 0; double x[16], y[16];
    static Land pad() { Land l; l.n = 4; const double a[] = {0, 1, 1, 0}, b[] = {0, 0, 1, 1}; for (int i = 0; i < 4; i++) { l.x[i] = a[i]; l.y[i] = b[i]; } return l; }
    // what is closer to (px, py) than to (qx, qy) stays
    void cut(double px, double py, double qx, double qy) {
        const double a = 2 * (qx - px), b = 2 * (qy - py), c = qx * qx + qy * qy - px * px - py * py; Land o;
        for (int i = 0; i < n; i++) {
            const int j = (i + 1) % n; const double d = a * x[i] + b * y[i] - c, e = a * x[j] + b * y[j] - c;
            if (d <= 0 && o.n < 16) { o.x[o.n] = x[i]; o.y[o.n++] = y[i]; }
            if ((d < 0) != (e < 0) && d != e && o.n < 16) { const double t = d / (d - e); o.x[o.n] = x[i] + (x[j] - x[i]) * t; o.y[o.n++] = y[i] + (y[j] - y[i]) * t; }
        }
        *this = o;
    }
    double area() const { double s = 0; for (int i = 0; i < n; i++) { const int j = (i + 1) % n; s += x[i] * y[j] - x[j] * y[i]; } return std::fabs(s) / 2; }
};

inline int closest(const Pad& p, double fx, double fy) {
    int b = 0; double d = 1e9; for (int i = 0; i < p.n; i++) { const double q = (p.x[i] - fx) * (p.x[i] - fx) + (p.y[i] - fy) * (p.y[i] - fy); if (q < d - 1e-12) { d = q; b = i; } } return b;
}
// w[0..n): together 1
inline void weights(const Pad& p, double fx, double fy, double* w) {
    for (int i = 0; i < MOST; i++) w[i] = 0;
    if (p.n < 1) return;
    fx = std::isfinite(fx) ? std::max(0.0, std::min(1.0, fx)) : .5; fy = std::isfinite(fy) ? std::max(0.0, std::min(1.0, fy)) : .5;
    const int c = closest(p, fx, fy);
    if (p.n == 1 || (p.x[c] - fx) * (p.x[c] - fx) + (p.y[c] - fy) * (p.y[c] - fy) < 1e-10) { w[c] = 1; return; }
    Land f = Land::pad(); for (int i = 0; i < p.n; i++) f.cut(fx, fy, p.x[i], p.y[i]);
    double all = 0;
    for (int i = 0; i < p.n; i++) {
        Land l = f; for (int j = 0; j < p.n && l.n > 2; j++) if (j != i) l.cut(p.x[i], p.y[i], p.x[j], p.y[j]);
        all += w[i] = l.n > 2 ? l.area() : 0;
    }
    if (all < 1e-14) { for (int i = 0; i < p.n; i++) w[i] = i == c; return; }
    for (int i = 0; i < p.n; i++) w[i] /= all;
}

}  // namespace morph
}  // namespace al
