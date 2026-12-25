// SPDX-License-Identifier: GPL-3.0-or-later
// A flock of birds (25 Dec 2026): the motion of the instrument Starlings (native/instruments/starl.cpp) and of its picture, and
// the motion "Flock" of the Vector devices. Written for Fortuan; std only, no allocation, no locks, the same numbers for the
// same seed and the same steps.
//
// Every bird does three things (Craig Reynolds, "Flocks, herds and schools", 1987): it keeps away from the ones that are too
// close, it flies the way its neighbours fly, it stays near them. Its neighbours are the SEVEN NEAREST ones, however far away
// they are, as real starlings do it (Ballerini and others, "Interaction ruling animal collective behavior depends on
// topological rather than metric distance", PNAS 2008): a flock that a hawk has torn apart then finds itself again.
// On top of that each bird has a height it is called to (a note) and a grip: 0 = it flies free around its own place in the
// cloud, 1 = it sits on that height. The way there is a critically damped spring solved exactly, so any step and any
// strength is stable and nothing swings past the note.
//
// The space: x -1..1 left to right, y the height (free unit, Starlings: 1 = 24 semitones, 0 = the middle of the sky),
// z 0..1 near to away. The hawk is a place in x, y with a strength; birds near it lose their grip and burst away.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace al {
namespace flock {

constexpr int kMax = 64, kNb = 7;
constexpr double kStep = 0.005;          // seconds a step stands for: 200 a second at any sample rate

inline double hash01(uint32_t s) {       // 0..1, the same on every machine
    s = (s + 1) * 2654435761u; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; s *= 3266489917u; s ^= s >> 16;
    return s / 4294967296.0;
}

struct Set {
    double restless = .35;               // 0..1 how fast and how far they wander
    double middle = 0, range = .75;      // the cloud: its middle height and how far it reaches up and down
    double flat = 0;                     // 1: a flat sky (the Vector devices): the height is as free as left and right
    double hawk = 0, hx = 0, hy = 0;     // the hawk
    double hawkReach = .45;
    double cohere = 1, align = 1, apart = 1;
};

struct Flock {
    int n = 0;
    double t = 0;
    double x[kMax] = {}, y[kMax] = {}, z[kMax] = {}, vx[kMax] = {}, vy[kMax] = {}, vz[kMax] = {};
    double call[kMax] = {}, grip[kMax] = {};     // the height a bird is called to, and how firmly (0..1); the owner sets them
    double hold[kMax] = {};                      // how fast it goes there: the spring's speed, 1/s
    double fear[kMax] = {};                      // the hawk was here: 1 falling back to 0
    double u[kMax] = {}, ph[kMax][3] = {};       // what makes a bird itself: its place in the cloud, its phases
    uint32_t seed = 1;

    void begin(uint32_t sd, int count, const Set& s) {
        seed = sd; n = 0; t = 0;
        grow(count, s);
    }
    // more birds join from their own places in the cloud, fewer simply are not there any more
    void grow(int count, const Set& s) {
        count = std::max(0, std::min(kMax, count));
        for (int i = n; i < count; i++) {
            for (int k = 0; k < 3; k++) ph[i][k] = 6.283185307179586 * hash01(seed * 131u + (uint32_t)i * 7u + (uint32_t)k + 11u);
            u[i] = 2 * std::fmod((i + .5) * .6180339887498949 + hash01(seed * 17u + 3u), 1.0) - 1;     // evenly spread in any number
            x[i] = 1.6 * (hash01(seed * 57u + (uint32_t)i * 3u) - .5); z[i] = hash01(seed * 91u + (uint32_t)i * 5u);
            y[i] = home(i, s); call[i] = y[i]; grip[i] = 0; hold[i] = 12; fear[i] = 0;
            vx[i] = vy[i] = vz[i] = 0;
        }
        n = count;
    }
    // a bird's own place in the cloud now: the cloud leans and folds as a whole, and each bird drifts in it
    double home(int i, const Set& s) const {
        const double w = .3 + 1.7 * s.restless;
        const double lean = .22 * std::sin(.37 * w * t + ph[0][0]) + .13 * std::sin(.83 * w * t + ph[0][1]);
        return s.middle + s.range * (u[i] * (1 + .25 * std::sin(.29 * w * t + ph[0][2])) + lean + (.1 + .5 * s.restless) * .6 * std::sin((.7 + .5 * u[i]) * w * t + ph[i][0]));
    }

    void step(const Set& s) { step(s, kStep); }
    void step(const Set& s, double dt) {
        t += dt;
        const double w = .3 + 1.7 * s.restless;
        bool any = s.flat > 0;                                    // somebody flies free: the neighbours count
        for (int i = 0; i < n && !any; i++) any = grip[i] * (1 - fear[i]) < .999;
        double nx[kMax], ny[kMax];
        for (int i = 0; i < n; i++) nx[i] = ny[i] = 0;
        const double sy = 1 / std::max(.15, s.range);             // heights as the eye sees them: a cloud is about as high as wide
        if (any || s.hawk > 0) for (int i = 0; i < n; i++) {
            // the seven nearest: a small sorted list
            double bd[kNb]; int bi[kNb], m = 0;
            for (int j = 0; j < n; j++) {
                if (j == i) continue;
                const double dx = x[j] - x[i], dy = (y[j] - y[i]) * sy, dz = .6 * (z[j] - z[i]), d = dx * dx + dy * dy + dz * dz;
                if (m == kNb && d >= bd[kNb - 1]) continue;
                int k = m < kNb ? m++ : kNb - 1;
                while (k > 0 && bd[k - 1] > d) { bd[k] = bd[k - 1]; bi[k] = bi[k - 1]; k--; }
                bd[k] = d; bi[k] = j;
            }
            if (!m) continue;
            double cx = 0, cy = 0, ax = 0, ay = 0, px = 0, py = 0;
            for (int k = 0; k < m; k++) {
                const int j = bi[k];
                cx += x[j]; cy += y[j]; ax += vx[j]; ay += vy[j];
                const double q = .012 / (bd[k] + .004);            // too close: away, stronger the closer
                px += (x[i] - x[j]) * q; py += (y[i] - y[j]) * q;
            }
            const double im = 1.0 / m;
            nx[i] = s.cohere * 1.2 * (cx * im - x[i]) + s.align * 1.1 * (ax * im - vx[i]) + s.apart * 6 * px;
            ny[i] = s.cohere * 1.2 * (cy * im - y[i]) + s.align * 1.1 * (ay * im - vy[i]) + s.apart * 6 * py;
        }
        for (int i = 0; i < n; i++) {
            // left and right, near and away: every bird has a place it circles, wide when restless
            const double hx = .72 * std::sin(.21 * w * t + ph[i][1]) * std::cos(.13 * w * t + ph[i][2]) + .18 * std::sin(.5 * w * t + ph[0][0]);
            double fx = 1.4 * w * (hx - x[i]) + nx[i] + s.restless * 1.6 * std::sin(1.9 * w * t + ph[i][2]);
            double fy = ny[i] + s.restless * s.range * 2.2 * std::sin(1.7 * w * t + ph[i][1]);
            double push = 0;
            if (s.hawk > 0) {
                const double dx = x[i] - s.hx, dy = (y[i] - s.hy) * (s.flat > 0 ? 1 : 1.0), d = std::sqrt(dx * dx + dy * dy) + 1e-6;
                if (d < s.hawkReach) {
                    push = s.hawk * (1 - d / s.hawkReach); push *= push * 1.6; if (push > 1) push = 1;
                    fx += 34 * push * dx / d; fy += 60 * push * (dy / d + .5 * std::sin(ph[i][0] + 5 * t));
                }
            }
            fear[i] = std::max(push, fear[i] - dt * 1.4 * (.35 + fear[i]));      // about a second to forget
            // left and right, near and away: a slowed flight
            const double dk = std::exp(-dt * (1.6 + 1.5 * w));
            vx[i] = (vx[i] + fx * dt) * dk; x[i] += vx[i] * dt;
            if (x[i] < -1) { x[i] = -1; vx[i] = std::fabs(vx[i]) * .5; } else if (x[i] > 1) { x[i] = 1; vx[i] = -std::fabs(vx[i]) * .5; }
            vz[i] = (vz[i] + (.5 + .45 * std::sin(.17 * w * t + ph[i][0]) - z[i]) * 1.1 * dt) * dk; z[i] = std::min(1.0, std::max(0.0, z[i] + vz[i] * dt));
            // the height: a spring to where it is called, looser the freer it flies
            const double g = std::max(0.0, grip[i] * (1 - fear[i])), free = 1 - g;
            const double om = s.flat > 0 ? .9 : 1.6 + (hold[i] - 1.6) * g * g;
            const double to = s.flat > 0 ? home(i, s) : home(i, s) * free + call[i] * g;
            const double f = fy * free, c = to + f / (om * om);
            const double d0 = y[i] - c, tmp = (vy[i] + om * d0) * dt, e = std::exp(-om * dt);
            vy[i] = (vy[i] - om * tmp) * e; y[i] = c + (d0 + tmp) * e;
        }
    }
    double speed(int i) const { return std::sqrt(vx[i] * vx[i] + vy[i] * vy[i]); }

    // Gives the birds of a flock that is already in the air new heights: the lowest bird the lowest height and so on, so all of
    // them together fly the shortest way. heights: count of them per target in `share` (they add up to n), sorted upwards.
    void turnTo(const double* heights, const int* share, int m) {
        int order[kMax];
        for (int i = 0; i < n; i++) order[i] = i;
        std::stable_sort(order, order + n, [&](int a, int b) { return call[a] * grip[a] + y[a] * (1 - grip[a]) < call[b] * grip[b] + y[b] * (1 - grip[b]); });
        int k = 0;
        for (int j = 0; j < m; j++) for (int c = 0; c < share[j] && k < n; c++) call[order[k++]] = heights[j];
    }
};

// The motion "Flock" of the Vector devices (Vector Grain, Vector FM, Vector Delay): what pushes each particle now. The same three
// wishes, on a flat field and with a speed of their own to keep, so the flock goes on travelling. A few particles only (up to
// kMax), no memory: the device moves them itself, with its own walls and speed limit. All numbers 0..1 (close: -1..1).
struct Steer {
    double close = .3, apart = .3, alike = .5, restless = .3, speed = .5, middle = .4;   // middle: how firmly it circles round the middle
};
inline void steer(int n, const uint8_t* on, const double* x, const double* y, const double* vx, const double* vy, double t, double x0, double x1, double y0, double y1,
                  uint32_t seed, const Steer& s, double* ax, double* ay) {
    const double p0 = 6.283185307179586 * hash01(seed * 3u + 1u), p1 = 6.283185307179586 * hash01(seed * 5u + 2u);
    const double hw = std::max(.05, (x1 - x0) / 2), hh = std::max(.05, (y1 - y0) / 2), size = std::sqrt(hw * hh);
    const double gx = x0 + hw * (1 + .6 * std::sin(.61 * t + p0)), gy = y0 + hh * (1 + .6 * std::sin(.47 * t + p1)), want = (.2 + 1.5 * s.speed) * size;   // the place the whole flock is drawn to wanders
    for (int i = 0; i < n; i++) {
        if (!on[i]) continue;
        double bd[kNb]; int bi[kNb], m = 0;                       // the seven nearest
        for (int j = 0; j < n; j++) {
            if (j == i || !on[j]) continue;
            const double dx = x[j] - x[i], dy = y[j] - y[i], d = dx * dx + dy * dy;
            if (m == kNb && d >= bd[kNb - 1]) continue;
            int k = m < kNb ? m++ : kNb - 1;
            while (k > 0 && bd[k - 1] > d) { bd[k] = bd[k - 1]; bi[k] = bi[k - 1]; k--; }
            bd[k] = d; bi[k] = j;
        }
        double fx = 0, fy = 0;
        if (m) {
            double mx = 0, my = 0, ux = 0, uy = 0;
            for (int k = 0; k < m; k++) {
                const int j = bi[k]; const double q = s.apart * .22 * size / (bd[k] + .02);
                mx += x[j]; my += y[j]; ux += vx[j]; uy += vy[j]; fx += (x[i] - x[j]) * q; fy += (y[i] - y[j]) * q;
            }
            fx += 5 * s.close * (mx / m - x[i]) + 5 * s.alike * (ux / m - vx[i]);
            fy += 5 * s.close * (my / m - y[i]) + 5 * s.alike * (uy / m - vy[i]);
        }
        const double ph = 6.283185307179586 * hash01(seed * 11u + (uint32_t)i), v = std::sqrt(vx[i] * vx[i] + vy[i] * vy[i]);
        const double hx = v > 1e-3 ? vx[i] / v : std::cos(ph), hy = v > 1e-3 ? vy[i] / v : std::sin(ph);
        const double turn = s.restless * 7 * (std::sin(1.9 * t + ph) + .6 * std::sin(4.3 * t + 2.3 * ph));   // restless: it veers left and right
        ax[i] = fx + 3 * (want - v) * hx - turn * hy + 4 * s.middle * (gx - x[i]);
        ay[i] = fy + 3 * (want - v) * hy + turn * hx + 4 * s.middle * (gy - y[i]);
    }
}
// the dials every Vector device has, as the flock reads them
inline Steer steerOf(double gravity, double magnet, double detail, double drift, double flow, double center) {
    return {gravity, magnet, detail, drift, flow, center};
}

}  // namespace flock
}  // namespace al
