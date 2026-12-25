// Tide, the modulator (25 Dec 2026): the water of water.h moves up to eight knobs. Each knob is a float at its own place between the
// banks, so one wave reaches them one after the other. The engine (mod_graph.h) and the app's pictures use the same functions.
//
//   HEIGHT   how high the float is, -1..1      RISE   how fast it goes up or down, -1..1      OVER   how far it is over the line, 0..1
//
// Without stones all of it is a pure function of the song, so the same bar is the same movement, also in an export.
#pragma once
#include <cmath>
#include "water.h"

namespace al {
namespace tidemod {

enum { HEIGHT, RISE, OVER, VALUES };

struct Sea {
    water::Swell w; double level = 0;   // level: lifts the water, -1..1
    double steps = 0;                   // 2 and more: the float only stands on so many heights
    double stones = 0, where = .5, speed = .8, calm = 1.2;   // how high a stone's ring is, where it falls, widths a second, seconds
};
// t: cycles. rings: the stones' water at u
inline double value(const Sea& s, double u, double t, double rings, int what) {
    double v;
    if (what == RISE) { const double e = 1 / 256.0; v = water::clamp((s.w.at(u, t + e) - s.w.at(u, t - e)) / (2 * e * water::kTau), -1, 1); }
    else {
        v = s.w.at(u, t) + rings + s.level;
        v = water::clamp(v, what == OVER ? 0 : -1, 1);
    }
    const double n = std::floor(s.steps + .5) - 1;
    if (n >= 1) v = what == OVER ? std::floor(v * n + .5) / n : std::floor((v * .5 + .5) * n + .5) / n * 2 - 1;
    return v;
}
// In key: what moves a pitch or a frequency goes in steps of a scale, counted from where the knob stands. move: -1..1 of the knob's
// range, span: that range in semitones, scale: its notes from its first (bit 0)
inline double inKey(double move, double span, int scale) {
    if (!(span > 0) || !(scale & 4095)) return move;
    const double q = move * span; const int r = (int)std::lround(q);
    auto in = [&](int x) { return (scale >> (((x % 12) + 12) % 12)) & 1; };
    for (int d = 0; d < 12; d++) {
        const bool dn = in(r - d), up = in(r + d);
        if (dn && up) return (q < r ? r - d : r + d) / span;
        if (dn) return (r - d) / span;
        if (up) return (r + d) / span;
    }
    return r / span;
}

}  // namespace tidemod
}  // namespace al
