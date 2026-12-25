// What the note devices that make their own notes reckon with (dev_notefx5.h), apart from the sound: the app's pictures use the
// same functions, so they show what will be heard. Standard library and song_notes.h only.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "song_notes.h"

namespace al {
namespace midi {

// a small random generator, seeded from what the note is and where it stands
struct NoteRnd {
    uint32_t s;
    NoteRnd(uint32_t a, uint32_t b, uint32_t c) : s(a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u ^ (c + 0x85EBCA6Bu) * 3266489917u) { next(); next(); }
    double next() { s += 0x6D2B79F5u; uint32_t t = s; t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u); return (t ^ (t >> 14)) / 4294967296.0; }
};

namespace play {

// ---- Colony
constexpr int W = 16, H = 12;
using Cells = std::array<uint16_t, H>;   // a row a number, bit x: the cell in column x lives; row 0 is the lowest
// one generation on a world without edges (for the picture too)
inline Cells life(const Cells& a) {
    Cells o{};
    for (int y = 0; y < H; y++) {
        uint16_t s0 = 0, s1 = 0, s2 = 0;   // how many neighbours, bit by bit; from four on s2 stays set
        for (int d = -1; d <= 1; d++) {
            const uint16_t r = a[(size_t)((y + d + H) % H)], l = (uint16_t)(r << 1 | r >> 15), g = (uint16_t)(r >> 1 | r << 15);
            for (uint16_t n : {l, g, d ? r : (uint16_t)0}) { const uint16_t c0 = s0 & n; s0 ^= n; const uint16_t c1 = s1 & c0; s1 ^= c0; s2 |= c1; }
        }
        o[(size_t)y] = (uint16_t)(~s2 & s1 & (s0 | a[(size_t)y]));
    }
    return o;
}
inline int count(const Cells& a) { int n = 0; for (uint16_t r : a) for (; r; r &= (uint16_t)(r - 1)) n++; return n; }

// ---- Habit
// what the dice of step k say: the note (0..1 of the range), whether it rests, how hard, how long
struct Dice { double u, rest, v, l, chord; };
inline Dice dice(int seed, long long k) { NoteRnd R((uint32_t)seed * 7919u, (uint32_t)k, 17); const double a = R.next(), b = R.next(); Dice d; d.u = (a + b) / 2; d.rest = R.next(); d.v = R.next(); d.l = R.next(); d.chord = R.next(); return d; }
inline bool fresh(int seed, long long k, double keep) { NoteRnd R((uint32_t)seed * 7919u, (uint32_t)k, 23); return R.next() >= keep; }
// the height of a slot in steps of the scale; every fourth one likes the chord's notes
inline int degOf(const Dice& d, int slot, int range) {
    int g = (int)std::lround((d.u - .5) * 2 * range);
    if (slot % 4 == 0 && d.chord < .75) { const int o = (int)std::floor(g / 7.0), r = g - o * 7; g = o * 7 + (r < 2 ? 0 : r < 3 ? 2 : r < 6 ? 4 : 7); }
    return g;
}

// ---- Metro
// how many steps a line takes; the picture is twice as wide as it is high (for the picture too)
inline int ways(double x0, double y0, double x1, double y1) { return std::max(1, (int)std::lround(std::hypot((x1 - x0) * 2, y1 - y0) * 5.5)); }

// ---- Answer
constexpr int kAnswer = 64;
struct Note { double s = 0, l = .25; int p = 60; double v = .8; };
// The answer to a phrase of P beats: free 0..1 (0: the same again), more -1..1 (fewer or more notes). `mask`: the notes it may
// use where it is played. Nothing here is learned from anyone's music: turn the melody round, move it, shift its rhythm,
// leave notes out or fill in the steps between, and end on a note that rests. a has room for kAnswer. (For the tests too.)
template <class M> int compose(const Note* q, int nq, double P, double freedom, double more, int up, uint32_t seed, uint32_t turnNo, M&& mask, Note* a) {
    if (!nq) return 0;
    NoteRnd R(seed * 101u, turnNo, 67); const double f = std::max(0.0, std::min(1.0, freedom)); int n = 0; double mid = 0; for (int i = 0; i < nq; i++) mid += q[i].p; mid /= nq;
    const double how = R.next(), much = R.next(), late = R.next(); const bool turnRound = much < f * .9 && how < .4, backward = much < f * .9 && how >= .4 && how < .65;
    const int move = f > .15 ? (int)std::lround((R.next() * 6 - 3) * f) : 0; const double shift = late < f * .5 ? (R.next() < .5 ? .5 : -.5) : 0;
    for (int i = 0; i < nq && n < kAnswer; i++) {
        const double strong = std::fabs(q[i].s - std::round(q[i].s)) < .07 ? 1 : 0, r1 = R.next(), r2 = R.next(), r3 = R.next(), r4 = R.next();
        if (more < 0 && i && r1 < -more * (strong > 0 ? .45 : .95)) continue;
        Note x = q[i]; int from = backward ? q[nq - 1 - i].p : q[i].p; if (turnRound) from = (int)std::lround(2 * mid - from);
        x.s += shift; if (x.s < 0) x.s += P; if (x.s >= P - 1e-6) x.s -= P; x.l = std::min(x.l, P - x.s);
        const uint16_t m = mask(x.s); x.p = SongNotes::walk(from, move + (r2 < f * .45 ? (r3 < .5 ? -1 : 1) * (r4 < .3 ? 2 : 1) : 0), m) + up; x.v = std::max(.2, std::min(1.0, x.v * (.92 + .16 * r4)));
        if (f < .02 && !up) x.p = q[i].p;
        a[n++] = x;
        if (more > 0 && r1 < more * .8 && x.l > .2 && n < kAnswer) {   // a long note becomes two: a step beside it, on the half
            Note y = x; const double half = std::max(.125, std::round(x.l * 2) / 4); if (half < x.l - .06) { a[n - 1].l = half; y.s += half; y.l = x.l - half; y.p = SongNotes::walk(x.p, r3 < .5 ? 1 : -1, mask(y.s)); y.v *= .85; a[n++] = y; }
        }
    }
    std::sort(a, a + n, [](const Note& x, const Note& y) { return x.s != y.s ? x.s < y.s : x.p < y.p; });
    for (int i = 0; i + 1 < n;) { if (std::fabs(a[i].s - a[i + 1].s) < 1e-6 && a[i].p == a[i + 1].p) { a[i].l = std::max(a[i].l, a[i + 1].l); for (int j = i + 1; j + 1 < n; j++) a[j] = a[j + 1]; n--; } else i++; }
    if (n && f > .05) {   // it ends on a note that rests: the root or the fifth of the key or the chord, held a little
        Note& e = a[n - 1]; const uint16_t m = mask(e.s); const int r = mask.root(e.s); int best = e.p, off = 99;
        for (int d = -7; d <= 7; d++) { const int t = e.p + d, pc = ((t - r) % 12 + 12) % 12; if (SongNotes::in(m, t) && (pc == 0 || pc == 7) && std::abs(d) + (pc == 7) < off) { off = std::abs(d) + (pc == 7); best = t; } }
        e.p = best; e.l = std::min(P - e.s, e.l + .5 * f);
    }
    for (int i = 0; i < n; i++) { while (a[i].p > 120) a[i].p -= 12; while (a[i].p < 12) a[i].p += 12; }
    return n;
}

}  // namespace play
}  // namespace midi
}  // namespace al
