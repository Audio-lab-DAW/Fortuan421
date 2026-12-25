// The melody two waters play: what Tide Notes (dev_notefx4.h) does on every step, without the notes' keeping. Std only, so its
// picture (native/app/devices/fx_pics10.cpp) asks the same function and shows the notes that will sound.
#pragma once
#include <string>
#include "water.h"

namespace al {
namespace midi {

// the length of a wave or of a step, in beats
inline double waveBeats(const std::string& s) {
    static const struct { const char* k; double b; } T[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1.0 / 3}, {"1/8", .5}, {"1/8 dotted", .75}, {"1/4 triplet", 2.0 / 3},
        {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}, {"8 bars", 32}, {"16 bars", 64}};
    for (auto& t : T) if (s == t.k) return t.b;
    return 4;
}

struct TidePlan {
    static constexpr int kFloats = 16;
    water::Swell hit, tune;             // the water the floats lie on, the one that sets the pitch
    double cyc = 4, tcyc = 16, grid = .25, level = 0, range = 12, fan = .4, v1 = .4, v2 = 1, l1 = .5, l2 = 1.5, start = 0;
    int floats = 8, most = 3; bool hold = false, left = false;
    struct Hit { int p = 0; double v = 0, len = 0; int at = 0; };   // len in steps, at: which float

    // the settings by name, from anything that answers num(key, default) and text(key, default) (the picture has its own)
    template <class S> void read(const S& s) {
        auto lim = [&](const char* k, double d, double lo, double hi) { return water::clamp(s.num(k, d), lo, hi); };
        cyc = waveBeats(s.text("sync", "1 bar")); tcyc = waveBeats(s.text("psync", "4 bars"));
        const double g = waveBeats(s.text("rate", "1/16")); grid = g <= 4 ? g : .25;
        floats = (int)std::lround(lim("floats", 8, 1, kFloats)); most = (int)std::lround(lim("most", 3, 1, 8));
        level = lim("level", 0, -100, 100) / 100; start = lim("start", 0, 0, 360) / 360;
        range = lim("range", 12, 0, 36); fan = lim("fan", 40, -100, 100) / 100;
        v1 = lim("v1", 40, 1, 100) / 100; v2 = lim("v2", 100, 1, 100) / 100; l1 = lim("l1", 50, 5, 800) / 100; l2 = lim("l2", 150, 5, 800) / 100;
        hold = s.text("when", "rise") == "up"; left = s.text("dir", "right") == "left";
        for (water::Swell* w : {&hit, &tune}) {
            w->ripple = lim("ripple", 30, 0, 100) / 100; w->deep = lim("deep", 50, 0, 100) / 100; w->reflect = lim("refl", 0, 0, 100) / 100;
            w->most = std::max(2., floats / 2.);
        }
        hit.waves = lim("waves", 1.5, .25, 8); tune.waves = lim("pwaves", .7, .25, 8);
        hit.ready(); tune.ready();
    }

    double place(int i) const { return (i + .5) / floats; }
    double height(double u, double beat) const { const double t = beat / cyc; return hit.at(u, (left ? -t : t) + start); }
    double pitchAt(double u, double beat) const { return tune.at(u, beat / tcyc); }   // -1 to 1
    // the water line: at Water level 100 every float is up nearly always, at -100 hardly ever
    double line() const { return -level * 1.05; }
    static int snap(double q, int mask) {
        const int r = (int)std::lround(q);
        if (!(mask & 4095)) return r;
        auto in = [&](int x) { return (mask >> (((x % 12) + 12) % 12)) & 1; };
        for (int d = 0; d < 12; d++) {
            const bool dn = in(r - d), up = in(r + d);
            if (dn && up) return q < r ? r - d : r + d;
            if (dn) return r - d;
            if (up) return r + d;
        }
        return r;
    }
    // the notes of the step at this beat. extra(u, beat): what the stones add there
    template <class F> int step(double beat, double mid, int mask, Hit* out, F&& extra) const {
        struct Up { double h, loud; int i; } up[kFloats]; int n = 0;
        const double steep = 1.3 * water::kTau * std::min(grid / cyc, .2);   // the fastest the main wave can come up in a step
        for (int i = 0; i < floats; i++) {
            const double u = place(i), h = height(u, beat) + extra(u, beat) - line();
            if (!(h > 0)) continue;
            double loud = water::clamp(h / 1.2, 0, 1);
            if (!hold) {
                const double was = height(u, beat - grid) + extra(u, beat - grid) - line();
                if (was > 0) continue;   // it was up already
                loud = .6 * water::clamp((h - was) / steep, 0, 1) + .2 * (pitchAt(u, beat) + 1);   // how fast it came up, and a little how high it plays
            }
            up[n++] = {h, water::clamp(loud, 0, 1), i};
        }
        for (int i = 1; i < n; i++) { const Up x = up[i]; int j = i; for (; j > 0 && up[j - 1].h < x.h; j--) up[j] = up[j - 1]; up[j] = x; }   // the highest first
        int m = 0;
        for (int k = 0; k < n && m < most; k++) {
            const double u = place(up[k].i), loud = up[k].loud;
            const int p = snap(mid + range * (pitchAt(u, beat) + fan * (2 * u - 1)), mask);
            if (p < 0 || p > 127) continue;
            bool twice = false; for (int j = 0; j < m; j++) twice |= out[j].p == p;
            if (twice) continue;
            out[m++] = {p, v1 + (v2 - v1) * loud, l1 + (l2 - l1) * loud, up[k].i};
        }
        return m;
    }
};

}  // namespace midi
}  // namespace al
