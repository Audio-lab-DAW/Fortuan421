// SPDX-License-Identifier: GPL-3.0-or-later
// Three chaotic paths (25 Dec 2026), for the instrument Butterfly (native/instruments/bfly.cpp) and its picture:
//   0 Butterfly   the two wings of Edward Lorenz' weather model ("Deterministic Nonperiodic Flow", 1963)
//   1 Spiral      Otto Roessler's folded band ("An equation for continuous chaos", 1976)
//   2 Pendulum    a pendulum hanging from a pendulum
// Each is a state of up to four numbers and how it changes; rk4() moves it on. T is float, double or a pack of floats (Pack), so
// the sound (eight at a time) and the picture (one) fly the same path. std only, no memory, the same numbers everywhere.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace al {
namespace chaos {

enum Path { Butterfly = 0, Spiral, Pendulum, kPaths };

#define AL_PK inline __attribute__((always_inline))
template <int N> struct PackOf;                                    // the compiler's own vectors, no intrinsics (dsp/al_v2.h does the same)
template <> struct PackOf<4> { typedef float F __attribute__((vector_size(16))); typedef int I __attribute__((vector_size(16))); };
template <> struct PackOf<8> { typedef float F __attribute__((vector_size(32))); typedef int I __attribute__((vector_size(32))); };
template <int N>
struct Pack {   // N floats side by side
    typedef typename PackOf<N>::F F; typedef typename PackOf<N>::I I;
    F v;
    Pack() = default;
    AL_PK Pack(float x) : v(F{} + x) {}
    AL_PK Pack(const float* p) { std::memcpy(&v, p, sizeof v); }
    AL_PK void to(float* p) const { std::memcpy(p, &v, sizeof v); }
    static AL_PK Pack of(const F& f) { Pack o; o.v = f; return o; }
    friend AL_PK Pack operator+(const Pack& a, const Pack& b) { return of(a.v + b.v); }
    friend AL_PK Pack operator-(const Pack& a, const Pack& b) { return of(a.v - b.v); }
    friend AL_PK Pack operator*(const Pack& a, const Pack& b) { return of(a.v * b.v); }
    friend AL_PK Pack operator/(const Pack& a, const Pack& b) { return of(a.v / b.v); }
    friend AL_PK Pack fabs(const Pack& a) { return of((F)((I)a.v & 0x7fffffff)); }
    friend AL_PK Pack copysign(const Pack& a, const Pack& b) { return of((F)(((I)a.v & 0x7fffffff) | ((I)b.v & (int)0x80000000))); }
    friend AL_PK Pack whole(const Pack& a) { return of(__builtin_convertvector(__builtin_convertvector(a.v, I), F)); }
    friend AL_PK Pack less(const Pack& a, const Pack& b) { return of((F)((I)(a.v < b.v) & (I)a.v) + (F)(~(I)(a.v < b.v) & (I)b.v)); }     // the smaller of the two
    friend AL_PK bool anyAbove(const Pack& a, const Pack& b) { const I m = (I)(a.v >= b.v); unsigned long long q[N / 2]; std::memcpy(q, &m, sizeof m); unsigned long long o = 0; for (int i = 0; i < N / 2; i++) o |= q[i]; return o != 0; }
    AL_PK float sum() const { float o = 0; for (int i = 0; i < N; i++) o += v[i]; return o; }
};
AL_PK float whole(float a) { return (float)(int)a; }

// sine and cosine of an angle in radians up to a few thousand, error 1e-6
template <class T> AL_PK T sinFold(const T& q) {                   // q in quarter turns either way (-0.25 .. 0.25 of a turn)
    const T y = T(6.2831853f) * q, y2 = y * y;
    return y * (T(1.f) - y2 * (T(.16666667f) - y2 * (T(.0083333310f) - y2 * (T(.00019840874f) - y2 * T(2.7525562e-6f)))));
}
template <class T> AL_PK void sinCos(const T& x, T& s, T& c) {
    using std::copysign; using std::fabs;
    T t = x * T(.15915494f); t = t - whole(t + copysign(T(.5f), t)); const T r = fabs(t);
    s = sinFold<T>(copysign(T(.25f) - fabs(r - T(.25f)), t)); c = sinFold<T>(T(.25f) - r);
}
AL_PK void sinCos(double x, double& s, double& c) { s = std::sin(x); c = std::cos(x); }

template <class T> struct State { T a, b, c, d; };

// how the state changes; k: the path's own number (what "Heat" turns): rho, c, nothing for the pendulum (its heat is its swing)
template <int P, class T>
AL_PK State<T> slope(const State<T>& s, const T& k) {
    if constexpr (P == Butterfly) return {T(10.f) * (s.b - s.a), s.a * (k - s.c) - s.b, s.a * s.b - T(2.6666667f) * s.c, T(0.f)};
    else if constexpr (P == Spiral) return {T(0.f) - s.b - s.c, s.a + T(.2f) * s.b, T(.2f) + s.c * (s.a - k), T(0.f)};
    else {
        T sa, ca, sb, cb; sinCos(s.a, sa, ca); sinCos(s.b, sb, cb);
        const T sd = sa * cb - ca * sb, cd = ca * cb + sa * sb, m = T(2.f) * sd, w1 = s.c * s.c, w2 = s.d * s.d;   // of the angle between them
        const T in = T(1.f) / (T(4.f) - T(2.f) * cd * cd);        // 3 - cos of twice that angle
        return {s.c, s.d, in * (T(-3.f) * sa - (sd * cb - cd * sb) - m * (w2 + w1 * cd)), in * m * (T(2.f) * w1 + T(2.f) * ca + w2 * cd)};
    }
}
template <int P, class T>
AL_PK State<T> rk4(const State<T>& s, const T& h, const T& k) {
    const T g = h * T(.5f), u = h * T(.16666667f), two(2.f);
    auto at = [](const State<T>& x, const State<T>& v, const T& q) __attribute__((always_inline)) {
        State<T> o{x.a + q * v.a, x.b + q * v.b, x.c + q * v.c, x.d};
        if constexpr (P == Pendulum) o.d = x.d + q * v.d;
        return o;
    };
    const State<T> k1 = slope<P, T>(s, k), k2 = slope<P, T>(at(s, k1, g), k), k3 = slope<P, T>(at(s, k2, g), k), k4 = slope<P, T>(at(s, k3, h), k);
    State<T> o{s.a + u * (k1.a + two * (k2.a + k3.a) + k4.a), s.b + u * (k1.b + two * (k2.b + k3.b) + k4.b), s.c + u * (k1.c + two * (k2.c + k3.c) + k4.c), s.d};
    if constexpr (P == Pendulum) o.d = s.d + u * (k1.d + two * (k2.d + k3.d) + k4.d);
    return o;
}
// the same with two looks in place of four: enough where a step is a small part of kStep (long notes), at half the price
template <int P, class T>
AL_PK State<T> rk2(const State<T>& s, const T& h, const T& k) {
    const T g = h * T(.5f); const State<T> a = slope<P, T>(s, k);
    State<T> m{s.a + g * a.a, s.b + g * a.b, s.c + g * a.c, s.d}; if constexpr (P == Pendulum) m.d = s.d + g * a.d;
    const State<T> b = slope<P, T>(m, k);
    State<T> o{s.a + h * b.a, s.b + h * b.b, s.c + h * b.c, s.d}; if constexpr (P == Pendulum) o.d = s.d + h * b.d;
    return o;
}
// the two directions it is seen from, about -1 .. 1: across and up
template <int P, class T>
AL_PK void seen(const State<T>& s, const T& k, const T& scale, T& u, T& v) {
    if constexpr (P == Butterfly) { u = s.a * scale; v = (s.c - k + T(4.f)) * scale * T(.8f); }
    else if constexpr (P == Spiral) { u = s.a * scale; v = (s.b + T(.35f) * s.c) * scale; }
    else { T sa, ca, sb, cb; sinCos(s.a, sa, ca); sinCos(s.b, sb, cb); u = T(.5f) * (sa + sb); v = T(.5f) * (ca + cb); }
    (void)k;
}

// what Heat (0..1) sets: the path's number, the size to divide by, how long one turn takes
struct Climate { float k, scale, turn, swing; };
inline Climate climate(int path, double heat) {
    heat = std::min(1.0, std::max(0.0, heat));
    if (path == Butterfly) { const double r = heat < .4 ? 25 + 3 * heat / .4 : 28 + 62 * std::pow((heat - .4) / .6, 1.4); return {(float)r, (float)(.055 * std::pow(28 / r, .75)), (float)(.76 * std::pow(28 / r, .62)), (float)((r - 1) / 27)}; }
    if (path == Spiral) { const double c = heat < .4 ? 4.2 + 1.5 * heat / .4 : 5.7 + 9 * (heat - .4) / .6; return {(float)c, (float)(.1 * 5.7 / c), 5.9f, (float)(c / 5.7)}; }
    return {0.f, 1.f, 4.4f, (float)(.6 + heat)};
}
// the longest step that still follows the path (Runge-Kutta runs away beyond about twice this)
constexpr float kStep[kPaths] = {.02f, .07f, .11f};

// Where a cycle can begin: places along one long flight, `kPlaces` of them, so that turning Place walks along the path and the
// wave changes without a step. Worked out once.
constexpr int kPlaces = 384, kPerTurn = 32;
struct Places {
    State<float> at[kPaths][kPlaces];
    template <int P> void fly(State<double> s) {
        const Climate c = climate(P, .4); const double h = c.turn / kPerTurn / 16; const double k = c.k;
        for (int i = 0; i < 40000; i++) s = rk4<P, double>(s, h, k);                    // onto the attractor
        for (int i = 0; i < kPlaces; i++) { at[P][i] = {(float)s.a, (float)s.b, (float)s.c, (float)s.d}; for (int j = 0; j < 16; j++) s = rk4<P, double>(s, h, k); }
    }
    Places() {
        fly<Butterfly>({1, 1, 20, 0}); fly<Spiral>({1, 1, 0, 0});
        // the pendulum doesn't settle on anything: it never loses its swing, so how far it is pulled out at the start decides
        State<double> s{1.0, 1.5, 0, 0}; const double h = climate(Pendulum, 0).turn / kPerTurn / 16;
        for (int i = 0; i < kPlaces; i++) { at[Pendulum][i] = {(float)s.a, (float)s.b, (float)s.c, (float)s.d}; for (int j = 0; j < 16; j++) s = rk4<Pendulum, double>(s, h, 0); }
    }
    static const Places& get() { static const Places p; return p; }
    // place 0..1 walks along the flight; swing: the size of the start (Climate)
    State<float> start(int path, double place, const Climate& c) const {
        const double q = std::min(1.0, std::max(0.0, place)) * (kPlaces - 2); const int i = (int)q; const float u = (float)(q - i);
        const State<float>&A = at[path][i], &B = at[path][i + 1];
        State<float> s{A.a + (B.a - A.a) * u, A.b + (B.b - A.b) * u, A.c + (B.c - A.c) * u, A.d + (B.d - A.d) * u};
        if (path == Butterfly) { const float r = std::sqrt(c.swing); s.a *= r; s.b *= r; s.c *= c.swing; }
        else if (path == Spiral) { s.a *= c.swing; s.b *= c.swing; }
        else { s.a *= c.swing; s.b *= c.swing; s.c *= c.swing; s.d *= c.swing; }
        return s;
    }
};

}  // namespace chaos
}  // namespace al
