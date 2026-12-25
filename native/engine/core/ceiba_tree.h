// The tree of Ceiba: which branches there are, how long each one is and where it stands. Pure numbers, std only: the engine
// (dev_ceiba.h) tunes its ringing tones by it and the picture (native/app/devices/fx_pics_ceiba.cpp) draws the same tree.
// Branch 0 is the trunk; branch i carries 2 i + 1 and 2 i + 2, so 63 of them are six levels.
#pragma once
#include <algorithm>
#include <cmath>
#include "chance.h"

namespace al {
namespace ceiba {

constexpr int kMax = 63, kLevels = 6;

inline int levelOf(int i) { int d = 0; for (int k = i + 1; k > 1; k >>= 1) d++; return d; }
inline int inLevel(int i) { return i + 1 - (1 << levelOf(i)); }   // its number in the level, from the left
inline double frac(double x) { return x - std::floor(x); }
// how high a branch rings between the trunk (0) and the top of the crown (1): the shorter, the higher
inline double height(int i) {
    const int d = levelOf(i); if (d == 0) return 0;
    return std::min(1.0, (d - 0.42 + 0.84 * frac(0.381966 * d + 0.6180339887 * inLevel(i))) / (kLevels - 0.7));
}
// where it stands in the crown, -1 left .. 1 right (at full Spread): in its level from left to right
inline double side(int i) {
    const int d = levelOf(i); if (d == 0) return 0;
    const int n = 1 << d;
    return (2.0 * (inLevel(i) + 0.5) / n - 1) * (0.55 + 0.45 * d / (kLevels - 1.0));
}
// the seasons, one dial from spring (0) over summer (1) and autumn (2) to winter (3), and all places between
struct Season { double ring, hard, grows, falls; };   // ring time x, more of the hard upper tones, how much of it sprouts / falls
inline Season season(double v) {
    static const double ring[4] = {0.6, 1.0, 0.28, 0.1}, hard[4] = {0.0, 0.0, 0.15, 0.6};
    v = v < 0 ? 0 : v > 3 ? 3 : v; const int a = std::min(2, (int)v); const double f = v - a;
    return {ring[a] * std::pow(ring[a + 1] / ring[a], f), hard[a] + (hard[a + 1] - hard[a]) * f, std::max(0.0, 1 - v), std::max(0.0, 1 - std::fabs(v - 2))};
}
// The note (a whole MIDI number) a branch rings at: the trunk's note, `reach` octaves up to the top, and of the notes in `bits`
// (bit i = pitch class i, 0 = C) the closest one; none allowed = every note
inline int nearestIn(double n, int bits) {
    int best = (int)std::floor(n + 0.5); if ((bits & 4095) == 0) return best;
    double d = 99;
    for (int k = (int)std::floor(n) - 6; k <= (int)std::floor(n) + 7; k++) {
        if (!((bits >> (((k % 12) + 12) % 12)) & 1)) continue;
        const double e = std::fabs(k - n); if (e < d - 1e-9) { d = e; best = k; }
    }
    return best;
}
inline int noteOf(int i, double trunk, double reach, int bits) { return nearestIn(trunk + 12 * reach * height(i), bits); }

}  // namespace ceiba
}  // namespace al
