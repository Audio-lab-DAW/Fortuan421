// The particles of the Vector Map modulator (Fortuan Native, 22 Dec 2026), after the web app's vfCore and vmAt.
//
// Up to 16 particles in a square from -1 to 1. Two kinds of motion: Forces (they pull each other by their mass, push or pull like
// magnets, and are pulled to the middle) or Flow (a slowly changing stream carries them). The X and Y range keeps them in a smaller
// box. The field is a pure function of the song's seconds, the settings and the seed: always stepped from the song's start in steps
// of 1/60 s, so playing, looping and exporting give the same movement.
//
// Track: those steps worked out ahead (on the thread that takes commands, never on an audio thread), then only read. The app's
// picture and the engine share one: they are in one program. After its end it runs backwards and forwards again, without a jump.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace al {
namespace vmap {

constexpr int NS = 16;
constexpr double DT = 1.0 / 60, PI = 3.14159265358979323846;

struct Par {
    int seed = 1, n = 4, mot = 0;   // mot: 0 Forces, 1 Flow
    double sc = 1, spd = 1, mass = 1, rm = .3, grav = .3, mag = 0, cen = .4, drag = 0, flow = .5, det = .3, dri = .3, kick = .5;
    double x0 = -1, x1 = 1, y0 = -1, y1 = 1;
    bool operator==(const Par& o) const {
        return seed == o.seed && n == o.n && mot == o.mot && sc == o.sc && moves(o);
    }
    bool moves(const Par& o) const {
        return spd == o.spd && mass == o.mass && rm == o.rm && grav == o.grav && mag == o.mag && cen == o.cen && drag == o.drag && flow == o.flow
            && det == o.det && dri == o.dri && kick == o.kick && x0 == o.x0 && x1 == o.x1 && y0 == o.y0 && y1 == o.y1;
    }
    bool sameTrack(const Par& o) const { return seed == o.seed && n == o.n && mot == o.mot && moves(o); }   // Scale only changes how it is read
    // as numbers in a list (the 'auto' command) and back; false: not usable
    static constexpr int COUNT = 19;
    void put(double* v) const { const double a[COUNT] = {(double)seed, (double)n, (double)mot, sc, spd, mass, rm, grav, mag, cen, drag, flow, det, dri, kick, x0, x1, y0, y1}; std::copy(a, a + COUNT, v); }
    bool take(const double* v) {
        for (int i = 0; i < COUNT; i++) if (!std::isfinite(v[i]) || std::fabs(v[i]) > 1e6) return false;
        seed = (int)v[0]; n = std::max(1, std::min(NS, (int)v[1])); mot = v[2] != 0; sc = v[3]; spd = std::max(0.0, std::min(4.0, v[4])); mass = std::max(.05, v[5]); rm = v[6]; grav = v[7]; mag = v[8];
        cen = v[9]; drag = v[10]; flow = v[11]; det = v[12]; dri = v[13]; kick = v[14]; x0 = v[15]; x1 = v[16]; y0 = v[17]; y1 = v[18];
        return x0 >= -1 && x0 < x1 && x1 <= 1 && y0 >= -1 && y0 < y1 && y1 <= 1;
    }
};

// one particle at one moment
struct Dot { double x = 0, y = 0, vx = 0, vy = 0; };

// what of a particle moves a knob: X, Y and Direction run from -1 to 1, Distance and Speed from 0 to 1
enum { AX = 0, AY = 1, DIST = 2, SPEED = 3, DIR = 4 };
inline double value(const Par& P, const Dot& d, int at) {
    const double x = d.x * P.sc, y = d.y * P.sc, v = std::min(1.0, std::sqrt(d.vx * d.vx + d.vy * d.vy) * P.spd * .5);
    switch (at) {
        case AY: return std::max(-1.0, std::min(1.0, y));
        case DIST: return std::min(1.0, std::sqrt(x * x + y * y));
        case SPEED: return v;
        case DIR: return v > 1e-4 ? std::atan2(d.vy, d.vx) / PI : 0;
        default: return std::max(-1.0, std::min(1.0, x));
    }
}

struct Field {
    struct Rng { uint32_t s = 1; void seed(uint32_t v) { s = v ? v : 1; } double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; } };
    double t = 0, x[NS] = {}, y[NS] = {}, vx[NS] = {}, vy[NS] = {}, m[NS] = {}, u[NS] = {}, q[NS] = {}, ph[3] = {};
    bool on[NS] = {};
    Rng r;
    explicit Field(int seedNo = 1) {
        const uint32_t s = ((uint32_t)seedNo * 7919u + 12345u) ^ 0x2545f491u;
        Rng r2; r2.seed(s ^ 0x3c6ef372u); r.seed(s);
        for (double& p : ph) p = r2() * 2 * PI;
    }
    Dot dot(int s) const { return {x[s], y[s], vx[s], vy[s]}; }
    void step(const Par& P, double dt) {
        for (int s = 0; s < NS; s++) {
            const bool want = s < P.n;
            if (want && !on[s]) {
                const double px = P.x0 + (P.x1 - P.x0) * r(), py = P.y0 + (P.y1 - P.y0) * r(), a = r() * 2 * PI, d = std::sqrt(px * px + py * py) + 1e-6;
                x[s] = px; y[s] = py; vx[s] = P.kick * (-py / d * .7 + std::cos(a) * .5); vy[s] = P.kick * (px / d * .7 + std::sin(a) * .5);
                u[s] = r(); q[s] = (s & 1) ? -1 : 1; on[s] = true;
            } else if (!want) on[s] = false;
            if (on[s]) m[s] = std::max(.05, P.mass * (1 + P.rm * (u[s] * 2 - 1) * .9));
        }
        dt *= P.spd;
        if (!(dt > 0)) return;
        const double cx = (P.x0 + P.x1) * .5, cy = (P.y0 + P.y1) * .5;
        double ax[NS], ay[NS];
        for (int s = 0; s < P.n; s++) {
            double fx = 0, fy = 0;
            if (P.mot) {
                const double f = 1 + P.det * 7, tt = t * P.dri * 2;
                const double a = PI * (std::sin(x[s] * f + ph[0] + tt) + std::sin(y[s] * f * 1.31 + ph[1] - tt * .8) + std::sin((x[s] - y[s]) * f * .77 + ph[2] + tt * .5));
                fx = P.flow * 4 * std::cos(a) / m[s]; fy = P.flow * 4 * std::sin(a) / m[s];
            } else {
                for (int j = 0; j < P.n; j++) {
                    if (j == s) continue;
                    const double dx = x[j] - x[s], dy = y[j] - y[s], d2 = dx * dx + dy * dy + .01, iv = 1 / (d2 * std::sqrt(d2));
                    const double k = P.grav * 1.2 * m[j] - P.mag * 1.2 * q[s] * q[j] / m[s];
                    fx += k * dx * iv; fy += k * dy * iv;
                }
                fx -= P.cen * 6 * (x[s] - cx); fy -= P.cen * 6 * (y[s] - cy);
            }
            ax[s] = fx; ay[s] = fy;
        }
        const double dk = std::exp(-P.drag * 3 * dt);
        auto wall = [](double& p, double& v, double lo, double hi) {
            if (p < lo) { p = 2 * lo - p; v = std::fabs(v); } else if (p > hi) { p = 2 * hi - p; v = -std::fabs(v); }
            p = std::max(lo, std::min(hi, p));
        };
        for (int s = 0; s < P.n; s++) {
            double wx = (vx[s] + ax[s] * dt) * dk, wy = (vy[s] + ay[s] * dt) * dk;
            const double v2 = wx * wx + wy * wy;
            if (v2 > 36) { const double c = 6 / std::sqrt(v2); wx *= c; wy *= c; }
            x[s] += wx * dt; y[s] += wy * dt;
            wall(x[s], wx, P.x0, P.x1); wall(y[s], wy, P.y0, P.y1);
            vx[s] = wx; vy[s] = wy;
        }
        t += dt;
    }
};

struct Track {
    Par P;
    int steps = 0;             // the last step
    std::vector<float> v;      // (steps + 1) x P.n x (x, y, vx, vy)
    double seconds() const { return steps * DT; }
    // a particle after T seconds of the song. Reads only: any thread
    Dot at(double T, int s) const {
        if (steps < 1 || !std::isfinite(T)) return {};
        s = std::max(0, std::min(P.n - 1, s));
        double k = std::fmod(std::max(0.0, T) / DT, 2.0 * steps); if (k > steps) k = 2.0 * steps - k;
        const int i = std::min(steps - 1, (int)k); const double f = k - i;
        const float *a = v.data() + ((size_t)i * P.n + s) * 4, *b = a + (size_t)P.n * 4;
        return {a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f, a[3] + (b[3] - a[3]) * f};
    }
    static std::shared_ptr<const Track> make(const Par& P, double seconds) {
        auto t = std::make_shared<Track>();
        t->P = P; t->steps = (int)std::ceil(std::max(1.0, std::min(1200.0, seconds)) / DT);
        t->v.resize((size_t)(t->steps + 1) * P.n * 4);
        Field F(P.seed); F.step(P, 0);
        float* o = t->v.data();
        for (int k = 0;; k++) {
            for (int s = 0; s < P.n; s++) { *o++ = (float)F.x[s]; *o++ = (float)F.y[s]; *o++ = (float)F.vx[s]; *o++ = (float)F.vy[s]; }
            if (k == t->steps) break;
            F.step(P, DT);
        }
        return t;
    }
};

// the tracks in use, the newest last: an edit elsewhere in the song works nothing out again
struct Cache { std::mutex m; std::vector<std::shared_ptr<const Track>> list; };
inline Cache& cache() { static Cache c; return c; }
inline std::shared_ptr<const Track> find(const Par& P, double seconds = 0) {   // null: nobody asked the engine for it yet
    Cache& C = cache(); std::lock_guard<std::mutex> l(C.m);
    for (size_t i = C.list.size(); i-- > 0;) if (C.list[i]->P.sameTrack(P) && C.list[i]->seconds() + 1e-6 >= std::min(1200.0, seconds)) return C.list[i];
    return nullptr;
}
inline std::shared_ptr<const Track> get(const Par& P, double seconds) {   // not on an audio thread
    if (auto t = find(P, seconds)) return t;
    auto t = Track::make(P, seconds);
    Cache& C = cache(); std::lock_guard<std::mutex> l(C.m);
    C.list.push_back(t); if (C.list.size() > 24) C.list.erase(C.list.begin());
    return t;
}

}  // namespace vmap
}  // namespace al
