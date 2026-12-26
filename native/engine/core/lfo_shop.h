// The workshop behind an LFO (25 Dec 2026): five more shapes, and ten tools that change a wave before it moves a knob. One set for
// the whole app: the modulators (mod_graph.h) and their pictures, Ballistic, the two-part synth. std only.
//
// Everything is counted in turns of the wave, not in seconds: a Spring wobbles four times a turn at any speed. So the result is a
// function of the place alone, and the same bar moves the same way wherever Play starts, in the picture and in an export.
//
//   shape()    one of the five shapes at a phase 0..1 of a turn, -1..1
//   Shop::at   asks for the wave after the tools at any place: a tool with a memory is worked out from a fixed distance before it
//   Run::step  the same tools on a wave that arrives sample by sample (a voice of a synth)
//
// Amounts are 0..1. A wave is -1..1; after a Spring it may go to -1.5..1.5.
#pragma once
#include <algorithm>
#include <cmath>
#include "chance.h"

namespace al {
namespace shop {

constexpr double kTau = 6.283185307179586;
struct Item { const char *id, *name, *tip, *amount; };   // amount: what its one dial does

// ---- the shapes ----
enum { RAMP, WANDER, ALTERNATING, EUCLID, PULSES, SHAPES };
inline const Item* shapes() {
    static const Item s[SHAPES] = {
        {"ramp", "Ramp", "Rises once and stays up. With \"On every note\" each note starts it again", "Bend: slow at first or fast at first"},
        {"wander", "Wander", "Drifts to a new place on every turn", "Rest: how long it stays there"},
        {"alternate", "Alternate", "One big swing, one small swing", "How big the small one is"},
        {"euclid", "Euclid", "Hits spread as evenly as they go over 16 steps", "How many hits"},
        {"pulses", "Pulses", "A burst of hits, then a rest", "How many hits"}};
    return s;
}
constexpr double kShape = .5;   // where the Shape dial starts
inline unsigned num(long long k) { return (unsigned)(unsigned long long)k; }
inline double toss(unsigned seed, long long k) { return chance(seed, num(k)) * 2 - 1; }
inline int hits(int kind, double a) { a = std::max(0.0, std::min(1.0, a)); return kind == EUCLID ? 1 + (int)std::lround(a * 15) : 2 + (int)std::lround(a * 10); }
inline double shape(int kind, double ph, long long turn, double a, unsigned seed) {
    a = std::max(0.0, std::min(1.0, a));
    switch (kind) {
        case RAMP: return turn < 0 ? -1 : turn > 0 ? 1 : 2 * std::pow(ph, std::exp2((.5 - a) * 5)) - 1;
        case WANDER: { const double go = 1 - .95 * a, u = std::min(1.0, ph / go), k = u * u * (3 - 2 * u), p = toss(seed, turn - 1); return p + (toss(seed, turn) - p) * k; }
        case ALTERNATING: return std::sin(kTau * ph) * (turn & 1 ? a : 1);
        case EUCLID: {
            const int n = 16, k = hits(EUCLID, a), i = std::min(n - 1, (int)(ph * n)); int g = 0;
            while (((i + n - g) % n * k) % n >= k) g++;   // steps since the last hit; the first step always is one
            return 2 * std::exp(-(g + ph * n - i) * 1.1) - 1;
        }
        default: { if (ph >= .5) return -1; const double u = ph * 2 * hits(PULSES, a); return 2 * std::exp(-(u - std::floor(u)) * 4) - 1; }
    }
}
inline double shapeAt(int kind, double x, double a, unsigned seed) { const double k = std::floor(x); return shape(kind, x - k, (long long)k, a, seed); }   // x: turns

// ---- the tools ----
enum { NONE, FOLD, STEPS, SMOOTH, PUSH, GATE, HOLD, RIPPLE, SPRING, DICE, MIRROR, TOOLS };
inline const Item* tools() {
    static const Item t[TOOLS] = {
        {"none", "None", "The wave goes through as it is", ""},
        {"fold", "Fold", "Makes the wave too big and folds it back at the edges", "How often it folds"},
        {"steps", "Steps", "Only a few heights are left", "Fewer heights"},
        {"smooth", "Smooth", "Rounds every corner and jump", "How round"},
        {"push", "Push", "Pushes the wave to the middle or to the edges", "Left: to the middle. Right: to the edges"},
        {"gate", "On or off", "Only up or down is left", "How high the wave has to be"},
        {"hold", "Hold", "Looks at the wave now and then and keeps what it saw", "Longer holds"},
        {"ripple", "Ripple", "A small quick wave on top", "How much"},
        {"spring", "Spring", "The wave pulls a weight on a spring: it swings past and settles", "How long it swings"},
        {"dice", "Dice", "Throws dice on every turn: some turns get smaller or stand on their head", "How many turns"},
        {"mirror", "Mirror", "The lower half is folded up", "How much"}};
    return t;
}
inline int toolOf(const char* id) { for (int i = 0; i < TOOLS; i++) { const char *a = tools()[i].id, *b = id; while (*a && *a == *b) { a++; b++; } if (*a == *b) return i; } return NONE; }

struct Par {
    int f[2] = {NONE, NONE}; double a[2] = {.5, .5};
    double round = 1;     // so many turns are one round for Hold and Ripple (a Random's or a Steps' turn is a single value: 4)
    unsigned seed = 1;
    bool on() const { return f[0] != NONE || f[1] != NONE; }
    double amt(int i) const { return std::max(0.0, std::min(1.0, a[i])); }
};
inline bool remembers(int f) { return f == SMOOTH || f == SPRING; }
inline int holds(double a) { return (int)std::lround(16 * std::exp2(-3 * a)); }   // in a round: 16 to 2
constexpr double kMost = 1.5;

// a tool without a memory; x: the place in turns
inline double map(int f, double v, double a, double x, double round, unsigned seed) {
    switch (f) {
        case FOLD: { const double t = v * (1 + 5 * a) + 1, u = t - 4 * std::floor(t / 4); return u < 2 ? u - 1 : 3 - u; }
        case STEPS: { const double n = (double)holds(a) - 1; return std::max(-1.0, std::min(1.0, std::floor((v * .5 + .5) * n + .5) / n * 2 - 1)); }
        case PUSH: { const double w = std::pow(std::fabs(v), std::exp2((.5 - a) * 6)); return v < 0 ? -w : w; }
        case GATE: return v > (a * 2 - 1) * .95 ? 1 : -1;
        case RIPPLE: return v * (1 - .4 * a) + .5 * a * std::sin(kTau * 8 * x / round);
        case DICE: { const long long k = (long long)std::floor(x); return chance(seed ^ 0x51ED27u, num(k)) < a ? v * toss(seed ^ 0xD1CEu, k) : v; }
        case MIRROR: return v + (std::fabs(v) * 2 - 1 - v) * a;
        default: return v;
    }
}
// a tool with a memory: exact for a wave that stands still over the step, so it is stable at any step
struct Mem {
    double y = 0, v = 0;
    struct Step { double e = 0, c = 0, s = 0, w = 0, z = 0; };   // for steps of one length
    static double slow(double a) { return .01 * std::pow(40.0, a); }   // Smooth: turns
    static constexpr double kSwing = kTau * 4;                         // Spring: four wobbles a turn
    static double damp(double a) { return .7 * std::pow(.08 / .7, a); }
    static double reach(int f, double a) { return f == SMOOTH ? 10 * slow(a) : f == SPRING ? 9 / (damp(a) * kSwing) : 0; }   // after so many turns nothing is left
    static Step step(int f, double a, double d) {
        Step q;
        if (f == SMOOTH) q.e = std::exp(-d / slow(a));
        else { const double k = damp(a); q.z = k * kSwing; q.w = kSwing * std::sqrt(1 - k * k); q.e = std::exp(-q.z * d); q.c = std::cos(q.w * d); q.s = std::sin(q.w * d) / q.w; }
        return q;
    }
    double go(int f, double in, const Step& q) {
        const double o = y - in;
        if (f == SMOOTH) return y = in + o * q.e;
        const double u = v + q.z * o; y = in + q.e * (o * q.c + u * q.s); v = q.e * (v * q.c - (q.z * u + q.w * q.w * o) * q.s);
        return y;
    }
};

// ---- the wave after the tools, at any place ----
class Shop {
public:
    // wave(x): the wave itself, any x in turns. key: changes whenever the wave's own settings do
    template <class F> double at(const F& wave, double x, const Par& p, double key = 0) {
        if (!p.on()) return wave(x);
        if (p.f[1] == HOLD) x = kept(x, p.amt(1), p.round);
        const bool m0 = remembers(p.f[0]), m1 = remembers(p.f[1]);
        auto first = [&](double t) { return map(p.f[0], wave(p.f[0] == HOLD ? kept(t, p.amt(0), p.round) : t), p.amt(0), t, p.round, p.seed); };
        if (!m0 && !m1) return edge(map(p.f[1], first(x), p.amt(1), x, p.round, p.seed + 1));
        const double back = (m0 ? Mem::reach(p.f[0], p.amt(0)) : 0) + (m1 ? Mem::reach(p.f[1], p.amt(1)) : 0);
        double h = 1 / 64.0;   // the steps lie on a grid of their own, so the way there is the same from everywhere
        for (int i = 0; i < 2; i++) if (p.f[i] == SMOOTH) while (h > Mem::slow(p.amt(i)) / 8) h *= .5;
        while (back / h > 512) h *= 2;
        const double g = std::floor(x / h), n = std::ceil(back / h);
        auto go = [&](Mem* m, const Mem::Step* q, double mid) { double v = first(mid); if (m0) v = m[0].go(p.f[0], v, q[0]); if (m1) m[1].go(p.f[1], v, q[1]); };
        const bool same = ok_ && h == h_ && key == key_ && g >= g_ && g - g_ <= n && p.f[0] == p_.f[0] && p.f[1] == p_.f[1] && p.a[0] == p_.a[0] && p.a[1] == p_.a[1] && p.round == p_.round && p.seed == p_.seed;
        if (!same) {
            const double v = first((g - n - .5) * h); m_[0] = {v, 0}; m_[1] = {v, 0}; g_ = g - n; h_ = h; key_ = key; p_ = p; ok_ = true;
            for (int i = 0; i < 2; i++) if (remembers(p.f[i])) s_[i] = Mem::step(p.f[i], p.amt(i), h);
        }
        for (; g_ < g; g_ += 1) go(m_, s_, (g_ + .5) * h);
        Mem m[2] = {m_[0], m_[1]}; const double d = x - g * h;
        if (d > 0) { Mem::Step q[2]; for (int i = 0; i < 2; i++) if (remembers(p.f[i])) q[i] = Mem::step(p.f[i], p.amt(i), d); go(m, q, g * h + d * .5); }
        return edge(m1 ? m[1].y : map(p.f[1], m[0].y, p.amt(1), x, p.round, p.seed + 1));
    }
private:
    static double kept(double x, double a, double round) { const double k = holds(a) / round; return (std::floor(x * k) + .5) / k; }
    static double edge(double v) { return std::max(-kMost, std::min(kMost, v)); }
    Mem m_[2]; Mem::Step s_[2]; Par p_; double g_ = 0, h_ = 0, key_ = 0; bool ok_ = false;
};

// ---- the tools on a wave that arrives step by step. No allocation, stable at any speed ----
struct Run {
    // v: the wave now; x: its place in turns; dx: how far it went since the last call. Hold keeps what the wave is at the middle of a hold
    double step(double v, double x, double dx, const Par& p) {
        dx = std::fabs(dx);
        for (int i = 0; i < 2; i++) {
            const int f = p.f[i]; if (f == NONE) continue;
            const double a = p.amt(i);
            if (remembers(f)) {
                if (fresh_ || f != f_[i]) m_[i] = {v, 0};
                if (dx != dx_[i] || a != a_[i] || f != f_[i]) { q_[i] = Mem::step(f, a, dx); dx_[i] = dx; a_[i] = a; }
                v = m_[i].go(f, v, q_[i]);
            } else if (f == HOLD) {
                const double k = std::floor(x * holds(a) / p.round + .5);
                if (fresh_ || f != f_[i] || k != k_[i]) { k_[i] = k; h_[i] = v; }
                v = h_[i];
            } else v = map(f, v, a, x, p.round, p.seed + (unsigned)i);
            f_[i] = f;
        }
        fresh_ = false;
        return std::max(-kMost, std::min(kMost, v));
    }
    void reset() { fresh_ = true; }
private:
    Mem m_[2]; Mem::Step q_[2]; double dx_[2] = {-1, -1}, a_[2] = {-1, -1}, k_[2] = {}, h_[2] = {}; int f_[2] = {NONE, NONE}; bool fresh_ = true;
};

}  // namespace shop
}  // namespace al
