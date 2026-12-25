// What stands in Carousel's ring (25 Dec 2026): a string, the tongue of a steel comb, a bell, a wooden bar, a skin or a glass.
//
// Each is a set of ringing tones (native/engine/core/ring_bank.h says why in this form): pitch, ring time and loudness of every
// tone come from the thing itself, the place where it is touched says how much of each tone wakes up. The same tones take a pin
// (a short push, or a pull that lets go), a second pin while they still ring, and a rosined edge that rubs them: the friction is
// solved for every sample together with what the thing gives way (Friedlander's way: it sticks until the edge pulls too hard, then
// slips), so a rubbed string really sticks and slips. A string as a delay line was the other candidate; compared in tools (PR text).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include "../engine/core/chance.h"
#include "../dsp/al_dsp.h"

namespace al {
namespace inst {
namespace carou {

typedef double D4 __attribute__((vector_size(32)));
inline D4 all(double v) { return D4{v, v, v, v}; }
inline double sum(const D4& v) { return (v[0] + v[1]) + (v[2] + v[3]); }
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
constexpr double kTau = 6.283185307179586;
constexpr int CT = 32;          // the dials and the pitch move on in pieces of so many samples
constexpr int kTones = 48;

// sine and cosine of four angles 0 to pi: the quarter angle's series, doubled twice (exact to 1e-13)
inline void sincos4(const D4& w, D4& s, D4& c) {
    const D4 t = w * all(.25), q = t * t;
    D4 a = t * (all(1) + q * (all(-1. / 6) + q * (all(1. / 120) + q * (all(-1. / 5040) + q * (all(1. / 362880) + q * all(-1. / 39916800))))));
    D4 b = all(1) + q * (all(-.5) + q * (all(1. / 24) + q * (all(-1. / 720) + q * (all(1. / 40320) + q * (all(-1. / 3628800) + q * all(1. / 479001600))))));
    for (int i = 0; i < 2; i++) { const D4 a2 = all(2) * a * b; b = b * b - a * a; a = a2; }
    s = a; c = b;
}

enum Stuff { STRING, COMB, BELL, WOOD, SKIN, GLASS, STUFFS };

struct Make {               // how a thing is made and touched
    int stuff = STRING;
    double hz = 220, ring = 2, bright = .5, place = .2, stiff = 0, pull = 1;   // ring: seconds to -60 dB at middle C; pull: 1 a pluck (it lets go), 0 a blow
    unsigned id = 0;        // which place in the ring: no two are quite alike
};

// one tone: times the lowest, how loud the place wakes it, its ring against the lowest's, which side it leans to
struct Tone { double f, w, t, side; };

// the tones of a thing, ascending enough for a run to stop early; returns how many
inline int tones(const Make& m, double sr, Tone* o) {
    const double top = std::min(16000.0, .42 * sr) / m.hz, b = 1 - m.bright; int n = 0;
    auto lean = [&](int k) { return 2 * chance(m.id * 31 + 7, (unsigned)k) - 1; };
    int heard = 0;                                            // a tone too high keeps its place in the list, silent: tuning never shifts the others
    auto add = [&](double f, double w, double t, double side) { if (n >= kTones) return; const bool is = f < top; o[n++] = {is ? f : top, is ? w : 0, is ? t : 0, side}; if (is) heard = n; };
    const double x = clampd(m.place, .02, .5);
    if (m.stuff == STRING) {
        // stiff wire: every tone a little sharp; the high ones lose their force to the wood and the air first
        const double B = 2e-5 + .006 * m.stiff * m.stiff, d = .0012 + .5 * std::pow(b, 3.2), f1 = std::sqrt(1 + B);
        for (int k = 1; k <= 32; k++) {
            const double f = k * std::sqrt(1 + B * k * k) / f1, w = std::sin(kTau / 2 * k * x) / std::pow(k, m.pull), t = 1 / (1 + d * (k * k - 1));
            add(f * .9997, w, t, .35 * lean(k));
            if (k <= 10) add(f * (1 + .00035 + .0005 * chance(m.id, (unsigned)(100 + k))), .42 * w, 1.9 * t, -.8 * (lean(k) > 0 ? 1 : -1));   // it swings the other way across as well: slower to die, a hair off
        }
        return heard;
    }
    struct Row { double f, w, t; };
    // comb: a tongue held at one end. bell: hum, prime, tierce, quint, nominal ... of a tuned church bell. wood: a bar cut hollow below
    // (1 : 4 : 9.2, then the uncut ones). skin: a round skin with the air under it. glass: a bowl, its rim swings in 2, 3, 4 ... waves
    static const Row comb[] = {{1, 1, 1}, {6.267, .34, .22}, {17.55, .17, .07}, {34.39, .1, .035}, {56.84, .06, .02}};
    static const Row bell[] = {{.5, .55, 1.7}, {1, .8, 1}, {1.189, .75, .8}, {1.506, .3, .5}, {2, 1, .55}, {2.514, .38, .32}, {2.662, .35, .3}, {3.011, .62, .3}, {4.166, .5, .2}, {5.433, .4, .14}, {6.796, .3, .1}, {8.215, .24, .08}, {9.7, .18, .06}, {11.3, .13, .05}};
    static const Row wood[] = {{1, 1, 1}, {4, .42, .34}, {9.2, .26, .14}, {16.2, .15, .07}, {24.6, .1, .045}, {34.1, .06, .03}, {2.76, .1, .3}, {6.9, .08, .16}};
    static const Row skin[] = {{1, 1, 1}, {1.504, .8, .9}, {1.742, .35, .28}, {2, .62, .75}, {2.245, .4, .3}, {2.494, .5, .6}, {2.8, .33, .25}, {2.979, .38, .5}, {3.31, .28, .2}, {3.462, .28, .4}, {3.94, .22, .3}, {4.35, .18, .16}, {4.9, .15, .14}, {5.6, .12, .12}, {6.4, .09, .1}, {7.3, .07, .08}};
    static const Row glass[] = {{1, 1, 1}, {2.32, .6, .62}, {4.25, .42, .4}, {6.63, .3, .26}, {9.38, .2, .17}, {12.6, .13, .11}, {16.2, .08, .08}};
    const Row* r = comb; int c = 5; double p = 1;            // p: how fast the high tones die with Bright
    if (m.stuff == BELL) { r = bell; c = 14; p = .8; } else if (m.stuff == WOOD) { r = wood; c = 8; p = .7; } else if (m.stuff == SKIN) { r = skin; c = 16; p = .7; } else if (m.stuff == GLASS) { r = glass; c = 7; p = .8; }
    for (int k = 0; k < c; k++) {
        const double f = std::pow(r[k].f, 1 + .35 * m.stiff);
        // where it is touched: in the middle the low tones, at the rim the high ones, and each tone has places where it stands still
        const double at = r[k].f <= 1 ? 1 : .45 + .55 * std::cos(kTau * (k * .5 * x + .11 * k)), tilt = std::pow(std::max(1.0, r[k].f), 1.6 * (.22 - x) - .35 * (m.pull - .5));
        const double w = r[k].w * at * tilt, t = r[k].t * std::pow(std::max(1.0, r[k].f), p * (.5 - 1.6 * b));
        const double two = m.stuff == BELL ? .0011 : m.stuff == GLASS ? .0007 : m.stuff == SKIN ? .004 : 0;
        if (two > 0) {                                        // nothing cast is quite round: every tone is two that beat slowly, one on each side
            const double e = two * (.5 + chance(m.id, (unsigned)k)) / std::sqrt(std::max(1.0, r[k].f));
            add(f * (1 - e), .62 * w, t, .75 * (lean(k) > 0 ? 1 : -1)); add(f * (1 + e), .5 * w, t * .93, -.75 * (lean(k) > 0 ? 1 : -1));
        } else add(f, w, t, .45 * lean(k));
    }
    return heard;
}

// one of them, ringing
struct Thing {
    static constexpr int G = kTones / 4;
    D4 X[G], Y[G], W[G], B[G], R[G], F[G], C[G], S[G], gl[G], gr[G], gl1[G], gr1[G], A[G];   // state, turn a sample, shrink a sample, way in for a push and for an edge, turn now, ways out, how loud the place wakes it
    int groups = 0, used = 0, n = 0;   // used: the groups that still sound
    Make m; double sr = 48000, give = 1, hz = 0; bool on = false, slip = false;
    double lvl = 0, bend = 0, sPan = 9, sWide = 0, sG = 0;
    // pushes under way: two pins may touch it within a moment
    struct Push { double g = 0, at = 0, len = 0; } push[3];

    void clear() { for (int i = 0; i < G; i++) X[i] = Y[i] = D4{}; on = false; lvl = 0; slip = false; for (Push& p : push) p.len = 0; used = 0; }
    // makes it. The tones it had go on where they are if it is only touched elsewhere
    void make(const Make& q, double rate) {
        m = q; sr = rate; hz = q.hz; Tone t[kTones]; n = tones(q, rate, t); groups = (n + 3) / 4; sPan = 9;
        const double T = std::max(.01, q.ring * std::pow(261.63 / q.hz, .45)); double w2 = 0;
        for (int i = 0; i < groups * 4; i++) {
            const int g = i >> 2, j = i & 3; const bool is = i < n;
            const double f = is ? t[i].f * q.hz : 0;
            F[g][j] = kTau * f / sr; R[g][j] = is ? std::exp(-6.907755278982137 / (std::max(.004, T * t[i].t) * sr)) : 0; W[g][j] = is ? t[i].w : 0;
            // an edge brings out the tone a thing sings best; a string's tones pull together, those of the others do not
            const double b = is ? t[i].w * (q.stuff == STRING || (t[i].f > .9 && t[i].f < 1.1) ? 1 : .1) : 0; B[g][j] = b; w2 += b * b; A[g][j] = is ? t[i].side : 0;
        }
        give = n ? 1 / std::max(1e-9, w2) : 0;
    }
    // how it stands: pan -1..1 of the whole, how wide its tones lean, level
    void stand(double pan, double wide, double g, bool now) {
        if (!now && pan == sPan && wide == sWide && g == sG) return;
        sPan = pan; sWide = wide; sG = g; const D4 k = all(g * 1.4142135623730951);
        for (int i = 0; i < groups; i++) {
            D4 p = all(pan) + all(wide) * A[i], s, c; for (int j = 0; j < 4; j++) p[j] = clampd(p[j], -1, 1);
            sincos4((p + all(1)) * all(kTau / 8), s, c); gl1[i] = k * c; gr1[i] = k * s;
            if (now) { gl[i] = gl1[i]; gr[i] = gr1[i]; }
        }
    }
    void strike(double g, double seconds) { Push* p = &push[0]; for (Push& q : push) if (q.len <= 0) { p = &q; break; } p->g = g / std::max(1.0, seconds * sr); p->at = 0; p->len = std::max(2.0, seconds * sr); on = true; used = groups; }
    bool pushed() const { for (const Push& p : push) if (p.len > 0) return true; return false; }

    // n samples (CT at most). pm: pitch factor; damp: seconds to -60 dB of a hand on it (0: none), the high tones first; rub: how hard the
    // edge presses, v: how fast it goes, grit: its roughness, noise: a number a sample. Adds to L and R; the push alone goes to K as well
    void run(double pm, double damp, double rub, double v, const double* noise, double* L, double* Rr, int cnt) {
        const bool rubs = rub > 1e-6, in = rubs || pushed(); if (in) { used = groups; on = true; }
        if (!on) return;
        const D4 vpm = all(pm); const double dr = damp > 0 ? 6.907755278982137 / (damp * sr) : 0;
        for (int i = 0; i < used; i++) {
            D4 w = F[i] * vpm; for (int j = 0; j < 4; j++) if (w[j] > 2.9) w[j] = 2.9;
            sincos4(w, S[i], C[i]);
            D4 r = R[i]; if (dr > 0) r = r / (all(1) + all(dr) * (all(1) + w * all(3)));
            S[i] *= r; C[i] *= r;
        }
        const D4 k = all(1.0 / cnt); D4 dl[G], dg[G]; bool moves = false;
        for (int i = 0; i < used; i++) { dl[i] = (gl1[i] - gl[i]) * k; dg[i] = (gr1[i] - gr[i]) * k; for (int j = 0; j < 4; j++) moves |= dl[i][j] != 0 || dg[i][j] != 0; }
        if (!in) {
            for (int i = 0; i < used; i++) {
                D4 x = X[i], y = Y[i], a = gl[i], b = gr[i]; const D4 c = C[i], s = S[i], da = dl[i], db = dg[i];
                for (int q = 0; q < cnt; q++) { a += da; b += db; const D4 nx = c * x - s * y; y = s * x + c * y; x = nx; L[q] += sum(y * a); Rr[q] += sum(y * b); }
                X[i] = x; Y[i] = y;
            }
        } else {
            double f[CT];
            for (int q = 0; q < cnt; q++) f[q] = 0;
            for (Push& p : push) if (p.len > 0) for (int q = 0; q < cnt && p.len > 0; q++) { const double u = (p.at + .5) / p.len; if (u >= 1) { p.len = 0; break; } const double h = 1 - std::cos(kTau * u); f[q] += p.g * h; p.at += 1; }
            const double feed = 350 / sr;
            if (rubs && m.stuff == STRING) bow(vpm, dr, rub, v, noise, f, dl, dg, L, Rr, cnt);
            else for (int q = 0; q < cnt; q++) {
                D4 v4 = D4{}; double rf = 0;
                if (rubs) {
                    for (int i = 0; i < used; i++) { const D4 nx = C[i] * X[i] - S[i] * Y[i]; Y[i] = S[i] * X[i] + C[i] * Y[i]; X[i] = nx; v4 += B[i] * nx; }
                    // a bell, a bar, a glass: a wet finger more than a bow. It feeds what already swings, up to a height, and moves no pitch
                    const double w = sum(v4), u = w / (3.2 * v); rf = give * rub * feed * (w * (1 - std::min(4.0, u * u)) + 2.5 * v * noise[q]);
                } else for (int i = 0; i < used; i++) { const D4 nx = C[i] * X[i] - S[i] * Y[i]; Y[i] = S[i] * X[i] + C[i] * Y[i]; X[i] = nx; }
                const D4 vf = all(f[q]), vr = all(rf); double l = 0, r = 0; D4 sl = D4{}, sr4 = D4{};
                if (moves) for (int i = 0; i < used; i++) { gl[i] += dl[i]; gr[i] += dg[i]; }
                if (f[q] != 0) for (int i = 0; i < used; i++) X[i] += W[i] * vf;
                if (rubs) for (int i = 0; i < used; i++) X[i] += B[i] * vr;
                for (int i = 0; i < used; i++) { sl += Y[i] * gl[i]; sr4 += Y[i] * gr[i]; }
                l = sum(sl); r = sum(sr4); L[q] += l; Rr[q] += r;
            }
        }
        for (int i = 0; i < groups; i++) { gl[i] = gl1[i]; gr[i] = gr1[i]; }
        double e = 0; int last = 0;
        for (int i = 0; i < used; i++) { const D4 p = X[i] * X[i] + Y[i] * Y[i]; const double s = sum(p); e += s; if (s > 1e-20) last = i + 1; else X[i] = Y[i] = D4{}; }
        lvl = std::sqrt(e); if (!in) { used = last; if (!last) on = false; }
    }
    // how much it gives way to an even force at the place, against a whole string's 1: fewer tones, stiffer
    double Yb() const { return clampd(n * hz / (.5 * sr), .02, 1.0); }

    // a bowed string: the friction is worked out twice a sample below 80 kHz, because slipping has corners and their overtones must find
    // room. In single numbers, eight tones at once: it takes a third of the time, and what is lost lies 130 dB under the bow
    typedef float F8 __attribute__((vector_size(32)));
    static F8 all8(float v) { return F8{v, v, v, v, v, v, v, v}; }
    static float sum8(const F8& v) { return ((v[0] + v[1]) + (v[2] + v[3])) + ((v[4] + v[5]) + (v[6] + v[7])); }
    void bow(const D4& vpm, double dr, double rub, double v, const double* noise, const double* f, const D4* dl, const D4* dg, double* L, double* Rr, int cnt) {
        const int os = sr < 80000 ? 2 : 1, H = (used + 1) / 2; const double yb = Yb() / os;
        F8 x[G / 2], y[G / 2], c[G / 2], s[G / 2], w8[G / 2], b[G / 2], l[G / 2], r[G / 2], el[G / 2], er[G / 2];
        for (int i = 0; i < H * 2; i++) {
            const bool is = i < used; D4 sn = D4{}, cs = D4{};
            if (is) { const D4 w = F[i] * vpm / all(os); D4 q = R[i]; sincos4(w, sn, cs); if (dr > 0) q = q / (all(1) + all(dr) * (all(1) + w * all(3 * os))); if (os == 2) for (int j = 0; j < 4; j++) q[j] = std::sqrt(q[j]); sn *= q; cs *= q; }
            const int o = (i & 1) * 4, g = i >> 1;
            for (int j = 0; j < 4; j++) {
                x[g][o + j] = is ? (float)X[i][j] : 0.f; y[g][o + j] = is ? (float)Y[i][j] : 0.f; c[g][o + j] = (float)cs[j]; s[g][o + j] = (float)sn[j]; w8[g][o + j] = is ? (float)W[i][j] : 0.f; b[g][o + j] = is ? (float)B[i][j] : 0.f;
                l[g][o + j] = is ? (float)gl[i][j] : 0.f; r[g][o + j] = is ? (float)gr[i][j] : 0.f; el[g][o + j] = is ? (float)dl[i][j] : 0.f; er[g][o + j] = is ? (float)dg[i][j] : 0.f;
            }
        }
        for (int q = 0; q < cnt; q++) {
            float rf = 0;
            for (int o = 0; o < os; o++) {
                F8 v8 = F8{}; const F8 k = all8(rf);
                for (int i = 0; i < H; i++) { const F8 a = x[i] + b[i] * k, nx = c[i] * a - s[i] * y[i]; y[i] = s[i] * a + c[i] * y[i]; x[i] = nx; v8 += b[i] * nx; }
                rf = (float)(friction(v - sum8(v8), rub * 10 * v * (1 + .25 * noise[q]) * yb, v) * give);
            }
            F8 sl = F8{}, sr8 = F8{}; const F8 k = all8(rf), p = all8((float)f[q]);
            for (int i = 0; i < H; i++) { x[i] += b[i] * k + w8[i] * p; l[i] += el[i]; r[i] += er[i]; sl += y[i] * l[i]; sr8 += y[i] * r[i]; }
            L[q] += sum8(sl); Rr[q] += sum8(sr8);
        }
        for (int i = 0; i < used; i++) for (int j = 0; j < 4; j++) { X[i][j] = x[i >> 1][(i & 1) * 4 + j]; Y[i][j] = y[i >> 1][(i & 1) * 4 + j]; }
    }

private:
    // the change of speed d K-times friction makes: d = edge minus thing before the force; K: press times give. Sticks while it can
    double friction(double d, double K, double kV) {
        constexpr double kS = .8, kD = .25;                       // sticking, sliding, and how fast one becomes the other
        const double sgn = d < 0 ? -1 : 1, a = std::fabs(d);
        if (!slip) { if (a <= kS * K) return d; slip = true; }
        // slipping: u + K (kD + (kS - kD) / (1 + u / kV)) = a, u > 0
        const double b = kV + K * kD - a, c = (K * kS - a) * kV, q = b * b - 4 * c;
        if (q >= 0) { const double u = .5 * (-b + std::sqrt(q)); if (u > 1e-9) return sgn * (a - u); }
        slip = false; return sgn * std::min(a, kS * K);
    }
};

}  // namespace carou
}  // namespace inst
}  // namespace al
