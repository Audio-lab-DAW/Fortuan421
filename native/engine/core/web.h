// Web: knots on elastic threads, each knot moves a knob (Fortuan Native, 25 Dec 2026). Pull one and the others follow, let go and
// all of them swing back. The engine and the pictures use the same functions.
//
//   Net    the resting places of up to 16 knots, the threads between them, and the movements the net has by itself (its modes)
//   State  how far every movement is out and how fast it goes. A step is the exact solution of the springs for any length of time,
//          so nothing can blow up however tight the threads are, also while the tightness moves
//   Cells  the song's own part: plucks on the beat, wind and a recorded hand. It goes in cells of its own (a power of two of a beat),
//          worked out from the ringing time before the place asked for, so a start in the middle of the song, any buffer size and an
//          export give the same movement
//
// The net is linear: what the song does and what comes from outside (the hand now, the hits of a sound, played notes) simply add up.
// Unit of place: the picture's width. Time: beats, or seconds when it runs free.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace al {
namespace web {

constexpr double PI = 3.14159265358979323846;
constexpr int MOST = 16;
enum Kind { ORB, ROPE, MESH, STAR, RING, KINDS };
struct Edge { int a, b; };

struct Net {
    int kind = 0, n = 0;
    float x[MOST] = {}, y[MOST] = {};       // where the knots rest, 0..1, y upwards
    float ux[MOST] = {}, uy[MOST] = {};     // where a pluck throws them: away from the middle
    std::vector<Edge> e;
    float phi[MOST][MOST] = {}, mu[MOST] = {};   // phi[mode][knot], orthonormal; mu: how much the threads hold a mode, rising from 0
    static std::shared_ptr<const Net> make(int kind, int n) {
        auto N = std::make_shared<Net>(); Net& w = *N;
        w.kind = kind; w.n = n;
        auto at = [&](int i, double x, double y) { w.x[i] = (float)x; w.y[i] = (float)y; };
        auto tie = [&](int a, int b) { if (a == b) return; for (auto& q : w.e) if ((q.a == a && q.b == b) || (q.a == b && q.b == a)) return; w.e.push_back({a, b}); };
        auto ring = [&](int from, int m, double r, double turn) { for (int i = 0; i < m; i++) { const double a = 2 * PI * (i + turn) / m; at(from + i, .5 + r * std::sin(a) * (1 + .06 * std::sin(a * 3 + r * 9)), .5 + r * std::cos(a)); if (m > 2 || i) tie(from + i, from + (i + 1) % m); } };
        if (kind == ROPE) for (int i = 0; i < n; i++) { const double t = (i + .5) / n; at(i, .06 + .88 * t, .5 + .2 * std::sin(t * 2 * PI)); if (i) tie(i - 1, i); }
        else if (kind == MESH) {
            const int c = (int)std::ceil(std::sqrt((double)n)), rows = (n + c - 1) / c;
            for (int i = 0; i < n; i++) { const int r = i / c, q = i % c, m = r == rows - 1 ? n - r * c : c; at(i, .5 + (q - (m - 1) / 2.0) * .76 / std::max(1, c - 1), rows > 1 ? .86 - .72 * r / (rows - 1) : .5); if (q) tie(i - 1, i); if (r) tie((r - 1) * c + std::min(c - 1, q + (c - m) / 2), i); }
        } else if (kind == STAR) {
            const int arms = std::max(3, (n - 1 + 2) / 3); at(0, .5, .5);
            for (int i = 1; i < n; i++) { const int arm = (i - 1) % arms, k = (i - 1) / arms; const double a = 2 * PI * arm / arms + k * .16, r = .17 + .14 * k; at(i, .5 + r * std::sin(a), .5 + r * std::cos(a)); tie(k ? i - arms : 0, i); }
        } else if (kind == RING) ring(0, n, .38, 0);
        else {   // the spider's: a middle, an inner and an outer ring, spokes between them
            const int in = n < 7 ? 0 : (int)std::lround((n - 1) * .36), out = n - 1 - in; at(0, .5, .5);
            if (in) { ring(1, in, .19, .5); for (int i = 0; i < in; i++) tie(0, 1 + i); }
            ring(1 + in, out, .39, 0);
            for (int i = 0; i < out; i++) { int best = 0; double d = 9; for (int k = in ? 1 : 0; k <= in; k++) { const double q = std::hypot(w.x[1 + in + i] - w.x[k], w.y[1 + in + i] - w.y[k]); if (q < d) { d = q; best = k; } } tie(best, 1 + in + i); }
        }
        for (int i = 0; i < n; i++) { const double dx = w.x[i] - .5, dy = w.y[i] - .5, l = std::sqrt(dx * dx + dy * dy); w.ux[i] = (float)(l < .02 ? 0 : dx / l); w.uy[i] = (float)(l < .02 ? 1 : dy / l); }
        // the modes: the threads' matrix turned until only its diagonal is left (Jacobi)
        double A[MOST][MOST] = {}, V[MOST][MOST] = {};
        for (int i = 0; i < n; i++) V[i][i] = 1;
        for (auto& q : w.e) { A[q.a][q.a] += 1; A[q.b][q.b] += 1; A[q.a][q.b] -= 1; A[q.b][q.a] -= 1; }
        for (int sweep = 0; sweep < 40; sweep++) for (int p = 0; p < n; p++) for (int q = p + 1; q < n; q++) {
            if (std::fabs(A[p][q]) < 1e-14) continue;
            const double th = (A[q][q] - A[p][p]) / (2 * A[p][q]), t = (th < 0 ? -1 : 1) / (std::fabs(th) + std::sqrt(th * th + 1)), c = 1 / std::sqrt(t * t + 1), s = t * c;
            for (int k = 0; k < n; k++) { const double a = A[k][p], b = A[k][q]; A[k][p] = c * a - s * b; A[k][q] = s * a + c * b; }
            for (int k = 0; k < n; k++) { const double a = A[p][k], b = A[q][k]; A[p][k] = c * a - s * b; A[q][k] = s * a + c * b; }
            for (int k = 0; k < n; k++) { const double a = V[k][p], b = V[k][q]; V[k][p] = c * a - s * b; V[k][q] = s * a + c * b; }
        }
        int o[MOST]; for (int i = 0; i < n; i++) o[i] = i;
        std::sort(o, o + n, [&](int a, int b) { return A[a][a] < A[b][b]; });
        for (int m = 0; m < n; m++) { w.mu[m] = (float)std::max(0.0, A[o[m]][o[m]]); for (int k = 0; k < n; k++) w.phi[m][k] = (float)V[k][o[m]]; }
        return N;
    }
};
inline std::shared_ptr<const Net> net(int kind, int n) {   // worked out once each. Not on an audio thread
    static std::mutex m; static std::shared_ptr<const Net> all[KINDS][MOST + 1];
    kind = std::max(0, std::min((int)KINDS - 1, kind)); n = std::max(3, std::min(MOST, n));
    std::lock_guard<std::mutex> l(m); auto& q = all[kind][n]; if (!q) q = Net::make(kind, n); return q;
}

// per: the length of one swing of the whole net; swings: how many until almost nothing is left (-40 dB); hold 0..1: how much the
// threads pull their neighbours along; wind 0..1
struct Look { double per = 4, swings = 4, hold = .5, wind = 0, pluck = .5; };
struct Hand { int knot = -1; double x = 0, y = 0; };   // which knot is held, and how far from its rest

struct State { float px[MOST] = {}, py[MOST] = {}, vx[MOST] = {}, vy[MOST] = {}; };

// the exact step of all modes over dt
struct Step {
    float c[MOST], s[MOST], z[MOST], w2[MOST], b[MOST];   // z: velocity from place, b: place from velocity
    double per = -1, swings = -1, hold = -1, dt = -1; int n = 0;
    void set(const Net& N, const Look& L, double d) {
        if (per == L.per && swings == L.swings && hold == L.hold && dt == d && n == N.n) return;
        per = L.per; swings = L.swings; hold = L.hold; dt = d; n = N.n;
        const double w0 = 2 * PI / std::max(1e-3, L.per), s0 = 4.6 / std::max(.25, L.swings) / std::max(1e-3, L.per), h = std::max(0.0, std::min(1.0, L.hold)), k = 5 * h * h / std::max(1.f, N.mu[N.n - 1]) * 3;
        for (int m = 0; m < N.n; m++) {
            const double r = std::sqrt(1 + k * N.mu[m]), w = w0 * r, sg = s0 * (.8 + .2 * r), wd = w, e = std::exp(-sg * d), C = std::cos(wd * d), S = std::sin(wd * d);
            c[m] = (float)(e * (C + sg / wd * S)); b[m] = (float)(e * S / wd); s[m] = (float)(e * (C - sg / wd * S)); z[m] = (float)(-e * S * (wd * wd + sg * sg) / wd); w2[m] = (float)(1 / (wd * wd + sg * sg));
        }
    }
    // a steady force on the modes while it goes (null: none)
    void go(State& q, const float* fx, const float* fy) const {
        if (fx) for (int m = 0; m < n; m++) {
            const float rx = fx[m] * w2[m], ry = fy[m] * w2[m], x = q.px[m] - rx, y = q.py[m] - ry, u = q.vx[m], v = q.vy[m];
            q.px[m] = c[m] * x + b[m] * u + rx; q.vx[m] = z[m] * x + s[m] * u; q.py[m] = c[m] * y + b[m] * v + ry; q.vy[m] = z[m] * y + s[m] * v;
        } else for (int m = 0; m < n; m++) {
            const float x = q.px[m], y = q.py[m], u = q.vx[m], v = q.vy[m];
            q.px[m] = c[m] * x + b[m] * u; q.vx[m] = z[m] * x + s[m] * u; q.py[m] = c[m] * y + b[m] * v; q.vy[m] = z[m] * y + s[m] * v;
        }
    }
    // the hand holds a knot: the steady pull that brings it to (hx, hy) at the end of this step, already taken by `q` after go();
    // then its speed is the hand's (ux, uy)
    void hold_(const Net& N, State& q, int k, double hx, double hy, double ux, double uy) const {
        float x = 0, y = 0, r = 0;
        for (int m = 0; m < n; m++) { const float p = N.phi[m][k]; x += p * q.px[m]; y += p * q.py[m]; r += p * p * (1 - c[m]) * w2[m]; }
        const float jx = ((float)hx - x) / std::max(1e-9f, r), jy = ((float)hy - y) / std::max(1e-9f, r);
        for (int m = 0; m < n; m++) { const float p = N.phi[m][k], a = p * (1 - c[m]) * w2[m], d = -p * z[m] * w2[m]; q.px[m] += a * jx; q.py[m] += a * jy; q.vx[m] += d * jx; q.vy[m] += d * jy; }
        float u = 0, v = 0; for (int m = 0; m < n; m++) { u += N.phi[m][k] * q.vx[m]; v += N.phi[m][k] * q.vy[m]; }
        for (int m = 0; m < n; m++) { q.vx[m] += N.phi[m][k] * ((float)ux - u); q.vy[m] += N.phi[m][k] * ((float)uy - v); }
    }
};
inline void throwKnot(const Net& N, State& q, int k, double vx, double vy) { for (int m = 0; m < N.n; m++) { q.vx[m] += N.phi[m][k] * (float)vx; q.vy[m] += N.phi[m][k] * (float)vy; } }
struct Place { double x = 0, y = 0, vx = 0, vy = 0; };
inline Place place(const Net& N, const State& q, int k) { Place p; for (int m = 0; m < N.n; m++) { const float f = N.phi[m][k]; p.x += f * q.px[m]; p.y += f * q.py[m]; p.vx += f * q.vx[m]; p.vy += f * q.vy[m]; } return p; }

enum { PULL = 0, SIDE = 1, UP = 2, VALUES = 3 };
inline bool oneWay(int at) { return at == PULL; }
inline double value(double x, double y, int at) {
    auto soft = [](double v) { return v / std::pow(1 + v * v * v * v, .25); };   // straight for long, 1 at most
    return at == SIDE ? (x < 0 ? -1 : 1) * soft(std::fabs(x) * 3) : at == UP ? (y < 0 ? -1 : 1) * soft(std::fabs(y) * 3) : soft(std::sqrt(x * x + y * y) * 3);
}
// how fast a full pluck throws a knot: it gets about a third of the picture away
inline double plucked(const Net& N, const Look& L) { return L.pluck * .42 * 2 * PI / std::max(1e-3, L.per) * std::sqrt((double)N.n / 4); }

inline uint32_t dice(uint32_t a, uint32_t b) { uint32_t x = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; return x ^ x >> 16; }
inline double gust(double c, uint32_t sd) { const double k = std::floor(c), f = c - k; const uint32_t i = (uint32_t)(int64_t)k; const double a = dice(i, sd) / 2147483648.0 - 1, b = dice(i + 1, sd) / 2147483648.0 - 1; return a + (b - a) * f * f * (3 - 2 * f); }

// the song's own part
struct Cells {
    State a, z;                 // at the start and the end of the cell it is in
    double at = -1e18, h = 0;   // the cell: from at to at + h
    Hand was;                   // the hand at its end
    Step st;
    static double cell(double per) { return std::exp2(std::floor(std::log2(std::max(.03125, std::min(256.0, per)) / 32))); }
    // look(t, Look&, Hand&): the settings at a time; grid: a pluck every so many beats (0: none), where: which knot (-1: each in turn)
    template <class F> void go(const Net& N, F&& look, double grid, int where) {
        Look L; Hand H; look(at, L, H);
        double d = cell(L.per); while (std::fabs(at / d - std::nearbyint(at / d)) > 1e-9 && d > 1e-3) d /= 2;
        h = d; a = z; st.set(N, L, h);
        if (grid > 0 && L.pluck > 0) {
            const double k = std::ceil(at / grid - 1e-9);
            if (k * grid < at + h - 1e-9 && k >= 0) { const int i = where >= 0 ? std::min(where, N.n - 1) : (int)((long long)k * 5 % N.n); const double v = plucked(N, L); throwKnot(N, a, i, N.ux[i] * v, N.uy[i] * v); }
        }
        z = a;
        if (L.wind > 0) {
            float fx[MOST] = {}, fy[MOST] = {}; const double w0 = 2 * PI / L.per, push = L.wind * .55 * w0 * w0, t = at / L.per * 1.4;
            for (int k = 0; k < N.n; k++) {   // it comes from the left, stronger and weaker, and carries whirls along
                const double u = t - N.x[k] * 1.2, g = .5 + .5 * gust(u * .37, 5), wx = push * (.25 + .9 * gust(u, 11 + (uint32_t)(N.y[k] * 3)) ) * g, wy = push * .8 * gust(u * 1.17 + N.y[k] * 2, 23) * g;
                for (int m = 0; m < N.n; m++) { fx[m] += N.phi[m][k] * (float)wx; fy[m] += N.phi[m][k] * (float)wy; }
            }
            st.go(z, fx, fy);
        } else st.go(z, nullptr, nullptr);
        Look L2; Hand E; look(at + h, L2, E);
        if (E.knot >= 0 && E.knot < N.n && H.knot == E.knot) st.hold_(N, z, E.knot, E.x, E.y, (E.x - H.x) / h, (E.y - H.y) / h);
        was = E;
    }
    template <class F> Place read(const Net& N, F&& look, double grid, int where, double t, int k) {
        if (!(t >= at && t < at + h)) {
            if (!(t >= at && t < at + h * 64 + 1e-9) || h <= 0) {   // somewhere else: from rest, as long before as it rings
                Look L; Hand H; look(t, L, H); const double d = cell(L.per), back = std::min(700.0, std::ceil(1.6 * L.swings * L.per / d));
                a = z = State(); at = (std::floor(t / d) - back) * d; h = 0;
                if (at < 0) at = std::min(0.0, std::floor(t / d) * d);
            } else at += h;
            for (int guard = 0; guard < 4096; guard++) { go(N, look, grid, where); if (t < at + h) break; at += h; }
        }
        return inside(N, t, k);
    }
    Place inside(const Net& N, double t, int k) const {   // between the cell's two ends: the curve with their places and speeds
        if (h <= 0) return {};
        const Place p = place(N, a, k), q = place(N, z, k); const double f = std::max(0.0, std::min(1.0, (t - at) / h)), f2 = f * f, f3 = f2 * f;
        const double A = 2 * f3 - 3 * f2 + 1, B = (f3 - 2 * f2 + f) * h, C = 3 * f2 - 2 * f3, D = (f3 - f2) * h;
        return {A * p.x + B * p.vx + C * q.x + D * q.vx, A * p.y + B * p.vy + C * q.y + D * q.vy, 0, 0};
    }
};

// what comes from outside the song: the hand now, hits, played notes. dt in the net's own time
struct Loose {
    State q; Step st; int held = -1; double hx = 0, hy = 0;
    bool still() const { double e = 0; for (int m = 0; m < MOST; m++) e += std::fabs(q.px[m]) + std::fabs(q.py[m]) + (std::fabs(q.vx[m]) + std::fabs(q.vy[m])) * .02; return e < 1e-5; }
    void go(const Net& N, const Look& L, double dt, const Hand& H) {
        if (dt <= 0) return;
        if (H.knot < 0 && held < 0 && still()) { q = State(); return; }
        st.set(N, L, dt); st.go(q, nullptr, nullptr);
        const bool on = H.knot >= 0 && H.knot < N.n;
        if (on) { const bool same = held == H.knot; st.hold_(N, q, H.knot, H.x, H.y, same ? (H.x - hx) / dt : 0, same ? (H.y - hy) / dt : 0); }
        held = on ? H.knot : -1; hx = H.x; hy = H.y;
    }
};

// The desk between a Web's picture and the engine (both are in one program): the picture leaves the hand here, the engine the places
// of the knots. The hand counts only while the picture goes on telling it.
struct Desk {
    std::atomic<int> knot{-1}, n{0}; std::atomic<float> hx{0}, hy{0}, x[MOST] = {}, y[MOST] = {};
    std::atomic<long long> hand{-1}, shown{-1};
    static long long clock() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    bool fresh() const { const long long t = shown.load(std::memory_order_acquire); return t >= 0 && clock() - t < 250; }
    void hold(int k, double a, double b) { hx.store((float)a); hy.store((float)b); knot.store(k); hand.store(clock(), std::memory_order_release); }
    Hand held(long long now) const { Hand h; if (const long long t = hand.load(std::memory_order_acquire); t >= 0 && now - t < 250) { h.knot = knot.load(); h.x = hx.load(); h.y = hy.load(); } return h; }
};
inline std::shared_ptr<Desk> desk(const std::string& mod) {   // not on an audio thread
    static std::mutex m; static std::map<std::string, std::weak_ptr<Desk>> list;
    std::lock_guard<std::mutex> l(m); auto& w = list[mod]; auto s = w.lock();
    if (!s) { if (list.size() > 512) for (auto i = list.begin(); i != list.end();) i = i->first != mod && i->second.expired() ? list.erase(i) : std::next(i); s = std::make_shared<Desk>(); list[mod] = s; }
    return s;
}

// One Web while it runs: its outputs on one audio thread share it, and it goes on from one graph to the next
struct Run {
    std::shared_ptr<const Net> net; std::shared_ptr<Desk> desk;
    Cells song; Loose out; double fs = -1, trig = -1, slow = 0, wait = 0; int turn = 0; long long told = 0; bool on = false;   // on: the song's part moves
    void use(const std::shared_ptr<const Net>& N) {   // another net: every knot stays where it is
        if (net == N) return;
        if (net) for (State* q : {&song.a, &song.z, &out.q}) {
            State o;
            for (int k = 0; k < std::min(N->n, net->n); k++) { const Place p = place(*net, *q, k); for (int m = 0; m < N->n; m++) { const float f = N->phi[m][k]; o.px[m] += f * (float)p.x; o.py[m] += f * (float)p.y; o.vx[m] += f * (float)p.vx; o.vy[m] += f * (float)p.vy; } }
            *q = o;
        }
        net = N; out.held = -1;
    }
    void rest() {   // the song stopped: what it moved swings out by itself
        if (on) for (int m = 0; m < MOST; m++) { out.q.px[m] += song.a.px[m]; out.q.py[m] += song.a.py[m]; out.q.vx[m] += song.a.vx[m]; out.q.vy[m] += song.a.vy[m]; }
        on = false; song = Cells();
    }
    void throwOne(const Look& L, int where, double by) {
        const int i = where >= 0 ? std::min(where, net->n - 1) : (turn++ * 5) % net->n; const double v = plucked(*net, L) * by;
        throwKnot(*net, out.q, i, net->ux[i] * v, net->uy[i] * v);
    }
};

}  // namespace web
}  // namespace al
