// Weather: one small sky that moves several knobs together (Fortuan Native, 25 Dec 2026). The engine and the pictures use the same
// functions, so the forecast in the picture is what will sound.
//
//   sky      the equations of the general circulation that E. N. Lorenz gave in 1984: the west wind x feeds a train of highs and lows
//            (y, z: its two phases), which takes the strength from it again. Ours besides: two slow seasons, without them many skies
//            repeat after a while, and the moisture h, which rain uses up and calm weather brings back
//   Track    the sky worked out ahead, 64 places for each low that passes on average; read at any place, never on from the last one
//   read     what a place on the map gets of it: wind, warmth, pressure, rain, single drops, direction
//
// Only the number of the sky chooses the movement. Storm, Rain, Gusts and the place are ways to look at it, so all of them can be
// turned, automated and modulated without a jump: in a chaotic system the smallest change of a constant gives another future.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace al {
namespace weather {

constexpr double PI = 3.14159265358979323846;
constexpr int PER = 64;              // places in the track for one low
constexpr double UNIT = 1.6;         // the equations' time for one low, on average
constexpr int MOST = 4096;           // lows worked out ahead; then the sky runs backwards, and forwards again
constexpr int SKIES = 99;

struct Sky { double x = 0, y = 0, z = 0, h = 0; };

struct Track {
    int seed = 1, n = 0;             // n: the last place
    std::vector<float> v;            // (n + 1) x (x, y, z, h)
    // t: how many lows have passed. Any thread
    Sky at(double t) const {
        if (n < 4 || !std::isfinite(t)) return {};
        double k = std::fmod(std::fabs(t) * PER, 2.0 * n); if (k > n) k = 2.0 * n - k;
        const int i = std::min(n - 1, (int)k); const double f = k - i;
        const float *p0 = &v[(size_t)std::max(0, i - 1) * 4], *p1 = &v[(size_t)i * 4], *p2 = p1 + 4, *p3 = &v[(size_t)std::min(n, i + 2) * 4];
        auto c = [&](int q) { const double a = p0[q], b = p1[q], d = p2[q], e = p3[q]; return b + .5 * f * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a))); };
        return {c(0), c(1), c(2), c(3)};
    }
    static std::shared_ptr<const Track> make(int seed, int lows) {
        auto T = std::make_shared<Track>();
        T->seed = seed; T->n = std::max(1, std::min(MOST, lows)) * PER; T->v.resize((size_t)(T->n + 1) * 4);
        uint32_t r = (uint32_t)seed * 2654435761u ^ 0x5bd1e995u;
        auto rnd = [&] { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r / 4294967296.0; };
        for (int i = 0; i < 8; i++) rnd();
        double s[4] = {1 + rnd(), rnd() * 2 - 1, rnd() * 2 - 1, .6};
        const double p0 = 2 * PI * rnd(), p1 = 2 * PI * rnd(), dt = UNIT / PER;
        // Two computers may differ in the last digit of a result, and a chaotic sky makes a mountain of it. So every step is
        // rounded to a coarse grid (one in a million): the digits that can differ never reach the next step
        auto even = [](double q) { return std::nearbyint(q * 1048576.0) / 1048576.0; };
        for (int i = -40 * PER; i <= T->n; i++) {
            if (i >= 0) for (int q = 0; q < 4; q++) T->v[(size_t)i * 4 + (size_t)q] = (float)s[q];
            const double t = i * dt, F = even(8 * (1 + .13 * std::sin(2 * PI * t / 23.7 + p0) + .09 * std::sin(2 * PI * t / 9.1 + p1)));
            auto f = [F](const double* a, double* o) {
                const double e = a[1] * a[1] + a[2] * a[2];
                o[0] = .25 * (F - a[0]) - e; o[1] = a[0] * a[1] - 4 * a[0] * a[2] - a[1] + 1; o[2] = 4 * a[0] * a[1] + a[0] * a[2] - a[2];
                o[3] = .5 * (1 - a[3]) - .8 * std::max(0.0, a[3] - .35) * e;
            };
            double k1[4], k2[4], k3[4], k4[4], w[4];
            f(s, k1); for (int q = 0; q < 4; q++) w[q] = s[q] + dt / 2 * k1[q];
            f(w, k2); for (int q = 0; q < 4; q++) w[q] = s[q] + dt / 2 * k2[q];
            f(w, k3); for (int q = 0; q < 4; q++) w[q] = s[q] + dt * k3[q];
            f(w, k4); for (int q = 0; q < 4; q++) s[q] = even(s[q] + dt / 6 * (k1[q] + 2 * k2[q] + 2 * k3[q] + k4[q]));
        }
        return T;
    }
};
// the skies in use, the newest last. Not on an audio thread
inline std::shared_ptr<const Track> sky(int seed, double lows) {
    static std::mutex m; static std::vector<std::shared_ptr<const Track>> kept;
    seed = std::max(1, std::min(SKIES, seed));
    int n = 64; while (n < MOST && n < lows + 8) n *= 2;
    std::lock_guard<std::mutex> l(m);
    for (size_t i = kept.size(); i-- > 0;) if (kept[i]->seed == seed && kept[i]->n >= n * PER) return kept[i];
    auto t = Track::make(seed, n);
    kept.push_back(t); if (kept.size() > 16) kept.erase(kept.begin());
    return t;
}

// how it is looked at. px, py: the place on the map, 0..1 from the left and from the bottom
struct Look { double storm = .5, rain = .5, gust = .25, px = .5, py = .4; };
enum { WIND = 0, WARMTH, PRESSURE, RAIN, DROPS, DIRECTION, VALUES };
inline bool oneWay(int at) { return at == WIND || at == RAIN || at == DROPS; }   // 0..1; the others -1..1

inline double soft(double v) { return v / std::sqrt(1 + v * v); }
inline double power(const Look& L) { return .2 + .8 * std::max(0.0, std::min(1.0, L.storm)); }
inline uint32_t dice(uint32_t a, uint32_t b) { uint32_t x = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; return x ^ x >> 16; }
inline double noise(double c, uint32_t sd) {   // -1..1, smooth
    const double k = std::floor(c), f = c - k; const uint32_t i = (uint32_t)(int64_t)k;
    const double a = dice(i, sd) / 2147483648.0 - 1, b = dice(i + 1, sd) / 2147483648.0 - 1;
    return a + (b - a) * f * f * f * (f * (f * 6 - 15) + 10);
}
// the pressure at a place, about -1..1; the low that passes at any place of the map comes from the left
struct Air { double p, u, v, warm; };
inline Air air(const Sky& s, double px, double py) {
    const double a = 2 * PI * (px - .5) + .7 * (py - .5), c = std::cos(a), d = std::sin(a), l = (py - .56) / .36, A = std::exp(-l * l);
    const double e = (s.y * c + s.z * d) * A, q = (s.z * c - s.y * d) * A;   // q: a quarter of a wave on
    return {e * .8 - (py - .5) * s.x * .9, .42 * s.x + 1.1 * e * l, q, q * .75 - (py - .4) * 1.2};
}
inline double value(const Sky& s, const Look& L, double t, int seed, int at) {
    const double k = power(L); const Air a = air(s, L.px, L.py);
    switch (at) {
        case WARMTH: return soft(1.5 * k * a.warm);
        case PRESSURE: return soft(1.5 * k * a.p);
        case RAIN: {   // behind the low, as much as the air is moist
            const Air b = air(s, L.px + .17, L.py);
            const double w = (k * (-b.p) * (.55 + s.h) + (L.rain - .5) * 1.4) * 1.5; return L.rain <= 0 || w <= 0 ? 0 : soft(w * (1 + w)) * std::min(1.0, L.rain * 4);
        }
        case DIRECTION: return a.v / std::sqrt(a.v * a.v + (a.u + .2) * (a.u + .2) + .35);
        default: {
            const double w = k * std::sqrt(a.u * a.u + a.v * a.v), g = L.gust > 0 ? L.gust * .9 * (.65 * noise(t * 13.7, (uint32_t)seed) + .35 * noise(t * 34.1, (uint32_t)seed + 977)) : 0;
            const double q = std::max(0.0, w * (1 + g)); return soft(q * q * .62 + q * .25);
        }
    }
}
// Single drops: at every place of a grid (cell: its number) one may fall, the more it rains the more. 0: none, else its size
inline double drop(const Sky& s, const Look& L, double t, int seed, long long cell) {
    const double r = value(s, L, t, seed, RAIN), c = r * (.6 + .5 * r) - dice((uint32_t)cell, (uint32_t)seed * 31 + 7) / 4294967296.0;
    if (c <= 0) return 0;
    return std::min(1.0, c / .06) * (.45 + .55 * dice((uint32_t)cell, (uint32_t)seed * 31 + 8) / 4294967296.0);
}
// a drop's course: age and length in one measure of time
inline double ring(double age, double len) { return age < 0 ? 0 : std::exp(-4.6 * age / std::max(1e-6, len)); }

// what rings at beat b: the loudest of the drops on a grid of g beats, each len beats long. at(beat): how many lows have passed by then
template <class F> inline double drops(const Track& T, const Look& L, int seed, double b, double sec, double g, double len, bool loose, F&& at) {
    double v = 0; const long long c0 = (long long)std::floor(b / g + 1e-9);
    len = std::max(.01, len);
    for (long long c = c0; c >= 0 && c > c0 - 48; c--) {
        const double on = ((double)c + (loose ? dice((uint32_t)c, (uint32_t)seed + 5000) / 4294967296.0 * .8 : 0)) * g, age = b - on;
        if (b - (double)c * g > len * 1.2 + g) break;
        if (age < 0 || age > len * 1.2) continue;
        const double t = at(on);
        v = std::max(v, drop(T.at(t), L, t, seed, c) * ring(age, len) * std::min(1.0, age * sec / .003));   // sec: a beat in seconds
    }
    return v;
}

}  // namespace weather
}  // namespace al
