// Tide Notes ('ntide'), 25 Dec 2026: two waters play an instrument. Up to 16 floats lie on the first one, from bank to bank; on every
// step of the grid each float whose water has just come up plays a note (or every step for as long as it is up). The second water
// says how high: the notes wander around the held key, or around Middle when the device plays by itself, and always land on the
// notes that are allowed: the song's key, the chord lane, a MIDI track's notes, or the notes held (in every octave).
// The faster the water comes up under a float (or the higher it stands), the louder and the longer its note. And every key that is played throws a stone in at its own
// place, so the playing itself stirs the water (water.h, the same law as Tide the effect).
// Everything is worked out from the song's beat and the keys held: the same bar plays the same notes, also in an export. A step's
// notes come from one function (TidePlan::step), which the picture calls too.
#pragma once
#include "dev_notefx2.h"
#include "key_line.h"
#include "water.h"

namespace al {
namespace midi {

// the length of a wave, in beats; the note values and the long ones
inline double waveBeats(const std::string& s) {
    if (s == "8 bars") return 32;
    if (s == "16 bars") return 64;
    const double b = noteBeats(s); return b > 0 ? b : 4;
}

struct TidePlan {
    static constexpr int kFloats = 16;
    water::Swell hit, tune;             // the water the floats lie on, the one that sets the pitch
    double cyc = 4, tcyc = 16, grid = .25, level = 0, range = 12, fan = .4, v1 = .4, v2 = 1, l1 = .5, l2 = 1.5, start = 0;
    int floats = 8, most = 3; bool hold = false, left = false;
    struct Hit { int p = 0; double v = 0, len = 0; int at = 0; };   // len in steps, at: which float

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

struct TideNotes : NoteFx {
    explicit TideNotes(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); next = 0; falls = 0; }
    long memory(const Ctx& x) const override { return stones > 0 ? (long)(calm * x.sr) : 0; }   // a key's ring still runs
    // the settings by name, from anything that answers num(key, default) and text(key, default) (the picture has its own)
    template <class S> static void plan(const S& s, TidePlan& P) {
        auto lim = [&](const char* k, double d, double lo, double hi) { return water::clamp(s.num(k, d), lo, hi); };
        P.cyc = waveBeats(s.text("sync", "1 bar")); P.tcyc = waveBeats(s.text("psync", "4 bars"));
        const double g = noteBeats(s.text("rate", "1/16")); P.grid = g > 0 ? g : .25;
        P.floats = (int)std::lround(lim("floats", 8, 1, TidePlan::kFloats)); P.most = (int)std::lround(lim("most", 3, 1, 8));
        P.level = lim("level", 0, -100, 100) / 100; P.start = lim("start", 0, 0, 360) / 360;
        P.range = lim("range", 12, 0, 36); P.fan = lim("fan", 40, -100, 100) / 100;
        P.v1 = lim("v1", 40, 1, 100) / 100; P.v2 = lim("v2", 100, 1, 100) / 100; P.l1 = lim("l1", 50, 5, 800) / 100; P.l2 = lim("l2", 150, 5, 800) / 100;
        P.hold = s.text("when", "rise") == "up"; P.left = s.text("dir", "right") == "left";
        for (water::Swell* w : {&P.hit, &P.tune}) {
            w->ripple = lim("ripple", 30, 0, 100) / 100; w->deep = lim("deep", 50, 0, 100) / 100; w->reflect = lim("refl", 0, 0, 100) / 100;
            w->most = std::max(2., P.floats / 2.);
        }
        P.hit.waves = lim("waves", 1.5, .25, 8); P.tune.waves = lim("pwaves", .7, .25, 8);
        P.hit.ready(); P.tune.ready();
    }

 protected:
    TidePlan P; KeyLine keys; double swing = 0, mid = 60, stones = 0, speed = .8, calm = 1.2; bool alone = false; int src = 0;
    double kv[128] = {}; long long next = 0;
    struct Fall { long at = 0; double u = 0, amp = 0; } fall[8]; int falls = 0;   // the keys' stones; closed form, so no state to run

    struct Own { const TideNotes& d; double num(const char* k, double v) const { return d.num(k, v, -1e9, 1e9); } std::string text(const char* k, const char* v) const { return d.NoteFx::text(k, v); } };
    void parse() override {
        plan(Own{*this}, P);
        swing = num("swing", 0, 0, 75) / 100; mid = num("mid", 60, 24, 96); alone = flag("alone");
        stones = num("stones", 0, 0, 100) / 100; speed = num("speed", .8, .05, 4); calm = num("calm", 1.2, .1, 10);
        const std::string s = text("src", "key"); src = s == "held" ? 1 : s == "off" ? 2 : 0;
        keys.read(p);
    }
    bool plays() const { return nHeld > 0 || (alone && c.rolling); }
    long stepAt(long long k) const { return (long)std::ceil(timeOf((double)k * P.grid + ((k & 1) ? swing * P.grid * .5 : 0)) - 1e-3) + 1; }
    void keyOn(long t, int k, double v, long) override {
        kv[k] = v; if (nHeld == 1 && !alone) while (stepAt(next) < t) next++;
        if (stones > 0) {   // at the key's own place: from two octaves under Middle to two over it
            Fall& f = fall[falls % 8]; falls++;
            f.at = t; f.u = water::clamp(.5 + (k - mid) / 48, 0, 1); f.amp = stones * (.6 + .8 * v);
        }
    }
    void keyOff(long, int) override {}
    void freeStart() override { next = 0; }
    void blockStart() override {
        const long long now = (long long)std::floor(beatAt(clock) / P.grid + 1e-7);
        if (next < now || next > now + 2) { next = now; if (stepAt(next) < clock - 4) next++; }
    }
    long nextOwn() override { return plays() ? stepAt(next) : kNever; }
    double rings(double u, double t) const {   // t: the frame it is read at
        double y = 0;
        for (int i = 0; i < std::min(falls, 8); i++) {
            const double sec = (t - (double)fall[i].at) / c.sr; if (sec < 0) continue;
            const double a = fall[i].amp * std::exp(-6.9 * sec / calm); if (a < 1e-3) continue;
            y += 2 * water::Stones::at({fall[i].u, sec * speed, a}, u, P.hit.reflect);
        }
        return y;
    }
    void own(long t) override {
        const long long k = next++; const double beat = (double)k * P.grid;
        double at = mid; int low = 128, mask = 0; double loud = 0;
        for (int i = 0; i < 128; i++) if (cnt[i] > 0) { low = std::min(low, i); mask |= 1 << (i % 12); loud = std::max(loud, kv[i]); }
        if (low < 128) at = low; else loud = .8;
        if (src == 0 || !mask) mask = src == 2 ? 4095 : keys.at(c.rolling ? beat + 1e-6 : 0);
        if (src == 2) mask = 4095;
        TidePlan::Hit h[8];
        const int n = P.step(beat, at, mask, h, [&](double u, double b) { return stones > 0 ? rings(u, (double)t + (b - beat) / c.bpf) : 0.; });
        for (int i = 0; i < n; i++) sound(t, h[i].p, std::max(.05, h[i].v * (.35 + .65 * loud)), frames(std::max(.02, P.grid * h[i].len)), -1);
    }
};

}  // namespace midi
}  // namespace al
