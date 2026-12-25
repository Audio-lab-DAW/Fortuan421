// Sigil: a dot that travels along a closed shape (Fortuan Native, 25 Dec 2026). Where it stands moves knobs: left and right, up and
// down, how far from the middle. The engine and the pictures use the same functions, so a picture shows what sounds.
//
//   path      a shape: 256 places at equal distances along its line, a rounded version of the same, and where its corners are
//   place     the dot after `laps` rounds: which place (direction, waiting at the corners), between two shapes, shaken, sized,
//             stretched and turned
//   value     what of the place moves a knob, -1..1 (the distance 0..1)
//
// Everything here is a pure function of the laps, so the same bar gives the same movement in playing and in an export.
#pragma once
#include <algorithm>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

namespace al {
namespace sigil {

constexpr double PI = 3.14159265358979323846;
struct Pos { double x = 0, y = 0; };

// ---- the shapes: ours, most of them from the top and clockwise ----
enum Kind { CIRCLE, TRIANGLE, SQUARE, DIAMOND, STAR, HEXAGON, INFINITY_, FLOWER, SPIRAL, SERPENT, EYE, ANKH, PYRAMID, CARTOUCHE, HEART, CRESCENT, KINDS };
struct Corner { double x, y; bool sharp; };
constexpr int MAXPTS = 64;   // an own drawing has at most so many points

inline std::vector<Corner> outline(int kind) {
    std::vector<Corner> o;
    auto pt = [&](double x, double y) { o.push_back({x, y, true}); };
    auto poly = [&](int n) { for (int i = 0; i < n; i++) { const double a = 2 * PI * i / n; pt(std::sin(a), std::cos(a)); } };
    // an arc from angle a to b (0 = up, clockwise), without its last point; its first is a corner when asked
    auto arc = [&](double cx, double cy, double rx, double ry, double a, double b, int n, bool first) {
        for (int i = 0; i < n; i++) { const double t = a + (b - a) * i / n; o.push_back({cx + rx * std::sin(t), cy + ry * std::cos(t), first && i == 0}); }
    };
    switch (kind) {
        case TRIANGLE: poly(3); break;
        case SQUARE: pt(-.8, .8); pt(.8, .8); pt(.8, -.8); pt(-.8, -.8); break;
        case DIAMOND: poly(4); break;
        case STAR: for (int i = 0; i < 10; i++) { const double a = PI * i / 5, r = i & 1 ? .42 : 1; pt(r * std::sin(a), r * std::cos(a)); } break;
        case HEXAGON: poly(6); break;
        case INFINITY_: for (int i = 0; i < 96; i++) { const double t = 2 * PI * i / 96; o.push_back({std::sin(t), .55 * std::sin(2 * t), false}); } break;
        case FLOWER: for (int i = 0; i < 180; i++) { const double t = 2 * PI * i / 180, r = .62 + .38 * std::cos(5 * t); o.push_back({r * std::sin(t), r * std::cos(t), i % 36 == 18}); } break;
        case SPIRAL:   // out in three turns, and back between its own lines
            for (int i = 0; i < 120; i++) { const double t = i / 120.0, a = 3 * 2 * PI * t, r = .08 + .92 * t; o.push_back({r * std::sin(a), r * std::cos(a), i == 0}); }
            for (int i = 0; i < 120; i++) { const double t = 1 - i / 120.0, a = -3 * 2 * PI * t, r = .08 + .92 * t; o.push_back({r * std::sin(a), r * std::cos(a), i == 0}); }
            break;
        case SERPENT:   // a wave to the right, its mirror image back
            for (int i = 0; i < 90; i++) { const double t = i / 90.0; o.push_back({-1 + 2 * t, .6 * std::sin(3 * PI * t), i == 0}); }
            for (int i = 0; i < 90; i++) { const double t = i / 90.0; o.push_back({1 - 2 * t, -.6 * std::sin(3 * PI * t), i == 0}); }
            break;
        case EYE:   // the lids, then once round the iris
            for (int i = 0; i < 40; i++) { const double t = i / 40.0; o.push_back({-1 + 2 * t, .62 * std::sin(PI * t), i == 0}); }
            for (int i = 0; i < 20; i++) { const double t = i / 40.0; o.push_back({1 - 2 * t, -.62 * std::sin(PI * t), i == 0}); }
            arc(0, 0, .3, .3, PI, 3 * PI, 40, true);
            for (int i = 20; i < 40; i++) { const double t = i / 40.0; o.push_back({1 - 2 * t, -.62 * std::sin(PI * t), i == 20}); }
            break;
        case ANKH:
            arc(0, .52, .34, .46, -PI + .5, PI - .5, 60, true);
            pt(.16, .1); pt(.7, .1); pt(.7, -.14); pt(.14, -.14); pt(.14, -1); pt(-.14, -1); pt(-.14, -.14); pt(-.7, -.14); pt(-.7, .1); pt(-.16, .1);
            break;
        case PYRAMID: pt(-.2, .8); pt(.2, .8); pt(.2, .4); pt(.5, .4); pt(.5, 0); pt(.8, 0); pt(.8, -.4); pt(1, -.4); pt(1, -.8); pt(-1, -.8); pt(-1, -.4); pt(-.8, -.4); pt(-.8, 0); pt(-.5, 0); pt(-.5, .4); pt(-.2, .4); break;
        case CARTOUCHE:
            o.push_back({-.6, .4, true});
            arc(.6, 0, .4, .4, 0, PI, 30, true); arc(-.6, 0, .4, .4, PI, 2 * PI, 30, true);
            break;
        case HEART: for (int i = 0; i < 120; i++) { const double t = 2 * PI * i / 120, s = std::sin(t); o.push_back({.95 * s * s * s, (13 * std::cos(t) - 5 * std::cos(2 * t) - 2 * std::cos(3 * t) - std::cos(4 * t)) / 17 + .12, i == 0 || i == 60}); } break;
        case CRESCENT: {   // from the upper tip along the hollow side down, then round the outside
            const double t0 = PI * .2, cx = -.05, tx = cx + .95 * std::sin(t0), ty = .95 * std::cos(t0);
            for (int i = 0; i < 50; i++) { const double t = -1 + 2 * i / 50.0; o.push_back({tx - .8 * (1 - t * t), -ty * t, i == 0}); }
            arc(cx, 0, .95, .95, PI - t0, 2 * PI + t0, 80, true);
            break;
        }
        default: arc(0, 0, 1, 1, 0, 2 * PI, 96, false);
    }
    return o;
}

struct Path {
    static constexpr int N = 256;
    float raw[N + 1][2] = {}, smo[N + 1][2] = {};
    std::vector<double> stops;   // the places of its corners, 0..1, rising (a shape without any: its quarters)
    // equal distances along the line through the points and back to the first one
    static std::shared_ptr<const Path> make(const std::vector<Corner>& c) {
        auto P = std::make_shared<Path>();
        const size_t n = c.size();
        std::vector<double> at(n + 1, 0);
        for (size_t i = 0; i < n; i++) { const Corner &a = c[i], &b = c[(i + 1) % n]; at[i + 1] = at[i] + std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }
        const double len = n ? at[n] : 0;
        if (len < 1e-6) { P->stops = {0, .25, .5, .75}; if (n) for (int k = 0; k <= N; k++) { P->raw[k][0] = P->smo[k][0] = (float)c[0].x; P->raw[k][1] = P->smo[k][1] = (float)c[0].y; } return P; }
        size_t j = 0;
        for (int k = 0; k <= N; k++) {
            const double d = len * (k % N) / N; if (k == N) j = 0;
            while (j + 1 < n && at[j + 1] <= d) j++;
            const Corner &a = c[j], &b = c[(j + 1) % n]; const double t = (d - at[j]) / std::max(1e-12, at[j + 1] - at[j]);
            P->raw[k][0] = (float)(a.x + (b.x - a.x) * t); P->raw[k][1] = (float)(a.y + (b.y - a.y) * t);
        }
        for (size_t i = 0; i < n; i++) if (c[i].sharp) { const double u = at[i] / len; if (u < 1 && (P->stops.empty() || u - P->stops.back() > 1e-6)) P->stops.push_back(u); }
        if (P->stops.empty()) P->stops = {0, .25, .5, .75};
        // rounded: three soft averages round the loop, as large as before
        double a[N][2], b[N][2], big = 1e-9, now = 1e-9;
        for (int k = 0; k < N; k++) for (int q = 0; q < 2; q++) { a[k][q] = P->raw[k][q]; big = std::max(big, std::fabs(a[k][q])); }
        constexpr int W = 12;
        for (int pass = 0; pass < 3; pass++) {
            for (int k = 0; k < N; k++) for (int q = 0; q < 2; q++) { double s = 0; for (int w = -W; w <= W; w++) s += a[(k + w + N) % N][q]; b[k][q] = s / (2 * W + 1); }
            for (int k = 0; k < N; k++) for (int q = 0; q < 2; q++) a[k][q] = b[k][q];
        }
        for (int k = 0; k < N; k++) for (int q = 0; q < 2; q++) now = std::max(now, std::fabs(a[k][q]));
        for (int k = 0; k <= N; k++) for (int q = 0; q < 2; q++) P->smo[k][q] = (float)(a[k % N][q] * big / now);
        return P;
    }
    Pos at(double u, double round) const {
        const double k = std::max(0.0, std::min(1.0, u)) * N; const int i = std::min(N - 1, (int)k); const double f = k - i;
        auto one = [&](const float (*t)[2], int q) { return t[i][q] + ((double)t[i + 1][q] - t[i][q]) * f; };
        Pos p{one(raw, 0), one(raw, 1)};
        if (round > 0) { p.x += (one(smo, 0) - p.x) * round; p.y += (one(smo, 1) - p.y) * round; }
        return p;
    }
    // the time along a lap -> the place: it waits at every corner for `wait` of the way to the next one, then hurries on
    double waiting(double u, double wait) const {
        if (wait <= 0) return u;
        size_t k = stops.size(); while (k > 0 && stops[k - 1] > u) k--;
        const double a = k ? stops[k - 1] : stops.back() - 1, b = k < stops.size() ? stops[k] : stops[0] + 1;
        const double t = (u - a) / std::max(1e-9, b - a), h = std::min(.97, wait);
        double s = t <= h ? 0 : (t - h) / (1 - h);
        s += (s * s * (3 - 2 * s) - s) * std::min(1.0, wait * 2);
        const double r = a + (b - a) * s; return r - std::floor(r);
    }
};

// a drawing's points x, y, x, y ... (-1..1) -> its corners: where the line turns by more than 35 degrees
inline std::vector<Corner> drawn(const std::vector<double>& xy) {
    const size_t n = std::min<size_t>(MAXPTS, xy.size() / 2);
    std::vector<Corner> o;
    for (size_t i = 0; i < n; i++) {
        auto c = [&](size_t k, int q) { return std::max(-1.0, std::min(1.0, xy[(k % n) * 2 + (size_t)q])); };
        const double ax = c(i, 0) - c(i + n - 1, 0), ay = c(i, 1) - c(i + n - 1, 1), bx = c(i + 1, 0) - c(i, 0), by = c(i + 1, 1) - c(i, 1);
        const double l = std::sqrt((ax * ax + ay * ay) * (bx * bx + by * by));
        o.push_back({c(i, 0), c(i, 1), l < 1e-12 || (ax * bx + ay * by) / l < .819});
    }
    return o;
}
// a shape, worked out once: kind 0.. one of ours; an own drawing by its points
inline std::shared_ptr<const Path> shape(int kind) {
    static const std::vector<std::shared_ptr<const Path>> all = [] { std::vector<std::shared_ptr<const Path>> v; for (int k = 0; k < KINDS; k++) v.push_back(Path::make(outline(k))); return v; }();
    return all[(size_t)std::max(0, std::min((int)KINDS - 1, kind))];
}
inline std::shared_ptr<const Path> shape(const std::vector<double>& xy) {   // not on an audio thread
    if (xy.size() < 4) return shape(CIRCLE);
    static std::mutex m; static std::vector<std::pair<std::vector<double>, std::shared_ptr<const Path>>> kept;
    std::lock_guard<std::mutex> l(m);
    for (auto& k : kept) if (k.first == xy) return k.second;
    auto p = Path::make(drawn(xy)); kept.push_back({xy, p}); if (kept.size() > 32) kept.erase(kept.begin());
    return p;
}

// how the shape is looked at. ang, turned: in whole turns, clockwise
struct Look { double ang = 0, size = 1, str = 0, ro = 0, re = 0, mo = 0, sk = 0; };
enum { FORWARD = 0, BACKWARD = 1, BOTH = 2 };
enum { AX = 0, AY = 1, DIST = 2, DIAG = 3, VALUES = 4 };

inline double hsh(double k, double sd) { const double x = std::sin(k * 12.9898 + sd * 78.233) * 43758.5453; return (x - std::floor(x)) * 2 - 1; }
inline double drift(double c, double sd) { const double k = std::floor(c), a = hsh(k - 1, sd), z = hsh(k, sd); return a + (z - a) * (.5 - .5 * std::cos((c - k) * PI)); }

inline Pos place(const Path& A, const Path* B, const Look& L, double laps, double turned, int dir) {
    double u;
    if (dir == BOTH) { u = laps - 2 * std::floor(laps / 2); if (u > 1) u = 2 - u; }
    else { const double s = dir == BACKWARD ? -laps : laps; u = s - std::floor(s); }
    Pos p = A.at(A.waiting(u, L.re), L.ro);
    if (B && L.mo > 0) { const Pos q = B->at(B->waiting(u, L.re), L.ro); p.x += (q.x - p.x) * L.mo; p.y += (q.y - p.y) * L.mo; }
    if (L.sk > 0) { p.x += L.sk * .5 * drift(laps * 5.3, 11); p.y += L.sk * .5 * drift(laps * 4.7 + .5, 29); }
    const double w = std::exp2(L.str); p.x *= L.size * w; p.y *= L.size / w;
    const double a = 2 * PI * (L.ang + turned - std::floor(L.ang + turned)), c = std::cos(a), s = std::sin(a);
    return {p.x * c + p.y * s, p.y * c - p.x * s};
}
inline double value(const Pos& p, int at) {
    auto c1 = [](double v) { return std::max(-1.0, std::min(1.0, v)); };
    switch (at) {
        case AY: return c1(p.y);
        case DIST: return std::min(1.0, std::sqrt(p.x * p.x + p.y * p.y));
        case DIAG: return c1((p.x + p.y) * .70710678118654752);
        default: return c1(p.x);
    }
}

}  // namespace sigil
}  // namespace al
