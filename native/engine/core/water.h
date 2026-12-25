// Water: the moving surface behind Tide (the effect), Tide Notes and the Tide modulator (25 Dec 2026). One law for all of them and
// for their pictures, so what is drawn is what is heard. Header only, std only, no allocation, no state the song's position does not
// give (Swell) or that a thrown stone does not (Stones).
//
// The surface lies between two banks, u = 0 (left) to 1 (right). Its height is Swell + Stones, about -1 to 1.
//
// Swell: waves that never stop. A free water wave of wave number k runs at w = sqrt(g k tanh(k d)): in shallow water every wave runs
// at the same speed and the shape is kept, in deep water the long ones overtake the short ones and the shape keeps changing. Here
// the main wave turns once per cycle and its ripples 2 and 3 times, and the law is solved the other way round, for their wave
// numbers. So the water is real AND it is back at its start after every cycle: the same bar always sounds the same, in an export too.
// Banks: they throw the waves back. All of it thrown back is a standing wave, rising and falling on the spot.
//
// Stones: a stone thrown in at u0 makes a ring that runs both ways, gets wider and lower, and comes back from the banks.
#pragma once
#include <algorithm>
#include <cmath>

namespace al {
namespace water {

constexpr double kTau = 6.283185307179586;
inline double clamp(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

struct Swell {
    double waves = 1.5;    // how many crests lie between the banks, 0.25 to 8
    double ripple = 0.3;   // the short waves on top, 0 to 1
    double deep = 0.5;     // 0 shallow, 1 deep
    double reflect = 0;    // how much the banks throw back, 0 to 1
    double most = 1e9;     // waves shorter than this many crests fade out (half as many as there are places that read the water)

    double k2 = 2, k3 = 3, a1 = 1, a2 = 0, a3 = 0, was = -1;   // was: the depth k2 and k3 are for
    // the wave number, in main waves, of the ripple that turns m times per cycle: m^2 tanh(h) = k tanh(k h)
    static double number(int m, double h) {
        const double want = m * m * std::tanh(h);
        double lo = m, hi = m * m;   // shallow and deep water
        for (int i = 0; i < 24; i++) { const double k = (lo + hi) / 2; (k * std::tanh(k * h) < want ? lo : hi) = k; }
        return (lo + hi) / 2;
    }
    void ready() {
        const double h = 0.05 * std::pow(80.0, clamp(deep, 0, 1));   // the depth in main waves (times 2 pi): 0.05 to 4
        if (h != was) { k2 = number(2, h); k3 = number(3, h); was = h; }
        auto seen = [&](double k) { const double x = waves * k / most; return clamp(2 - 2 * x, 0, 1); };
        a1 = 1; a2 = 0.6 * ripple * seen(k2); a3 = 0.45 * ripple * seen(k3);
        const double all = 1 / (1 + 0.6 * (a2 + a3));
        a1 *= all; a2 *= all; a3 *= all;
    }
    // t: cycles since the start; runs to the right for t > 0
    double at(double u, double t) const {
        const double x = kTau * waves * u, p = kTau * (t - std::floor(t)), r = reflect, one = 1 / (1 + r);
        double y = a1 * (std::cos(x - p) + r * std::cos(x + p));
        if (a2 > 1e-4) y += a2 * (std::cos(k2 * x - 2 * p) + r * std::cos(k2 * x + 2 * p));
        if (a3 > 1e-4) y += a3 * (std::cos(k3 * x - 3 * p) + r * std::cos(k3 * x + 3 * p));
        return y * one;
    }
};

struct Stones {
    static constexpr int kN = 8;
    static constexpr double kDrop = 0.06;   // how wide the hole of a stone is, of the way from bank to bank
    struct Stone { double u = 0, gone = 0, amp = 0; };   // where it fell, how far its ring has run (1 = from bank to bank), how high it is
    Stone s[kN];
    int next = 0;

    void clear() { for (Stone& x : s) x = Stone{}; next = 0; }
    void fall(double u, double amp) {
        int at = next;   // the lowest ring makes room
        for (int i = 0; i < kN; i++) if (std::fabs(s[i].amp) < std::fabs(s[at].amp)) at = i;
        s[at] = {clamp(u, 0, 1), 0, amp};
        next = (at + 1) % kN;
    }
    // dt in seconds, speed in widths per second, calm: seconds until a ring is gone (-60 dB)
    void run(double dt, double speed, double calm) {
        const double f = std::exp(-6.9 * dt / std::max(0.02, calm));
        for (Stone& x : s) if (x.amp != 0) { x.gone += speed * dt; x.amp *= f; if (std::fabs(x.amp) < 1e-3) x = Stone{}; }
    }
    bool any() const { for (const Stone& x : s) if (x.amp != 0) return true; return false; }
    static double width(double gone) { return kDrop + 0.045 * std::sqrt(std::max(0.0, gone)); }
    // the ring's shape across its front: a crest with a trough on both sides, no water made or lost
    static double front(double q) { const double z = q * q; if (z > 9) return 0; const double b = 1 - z / 9; return (1 - 2 * z) * b * b * b * b * b * b * b * b; }
    static double at(const Stone& x, double u, double reflect) {
        if (x.amp == 0) return 0;
        const double w = width(x.gone), h = x.amp * std::sqrt(kDrop / w);
        double y = 0;
        for (int way = -1; way <= 1; way += 2) {
            double p = x.u + way * x.gone, back = 1;
            while (p < 0 || p > 1) { p = p < 0 ? -p : 2 - p; back *= reflect; if (back < 1e-3) break; }
            if (back >= 1e-3) y += back * front((u - p) / w);
        }
        return 0.5 * h * y;
    }
    double at(double u, double reflect) const { double y = 0; for (const Stone& x : s) y += at(x, u, reflect); return y; }
};

// how far a place is open, 0 to 1, from the height of the water there: level (-1 to 1) lifts all of it, at the ends out of the
// waves' reach; edge 0 follows the wave softly, 1 cuts it into islands
inline double open(double height, double level, double edge) {
    const double e = 0.8 * std::pow(12.0, clamp(edge, 0, 1));
    return clamp(0.5 + 0.5 * std::tanh(e * (height + 2.2 * level)) / std::tanh(e), 0, 1);
}

}  // namespace water
}  // namespace al
