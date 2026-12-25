// Tide Notes ('ntide'), 25 Dec 2026: two waters play an instrument. Up to 16 floats lie on the first one, from bank to bank; on every
// step of the grid each float whose water has just come up plays a note (or every step for as long as it is up). The second water
// says how high: the notes wander around the held key, or around Middle when the device plays by itself, and always land on the
// notes that are allowed: the song's key, the chord lane, a MIDI track's notes, or the notes held (in every octave).
// The faster the water comes up under a float (or the higher it stands), the louder and the longer its note. And every key that is
// played throws a stone in at its own place, so the playing itself stirs the water (water.h, the same law as Tide the effect).
// Everything is worked out from the song's beat and the keys held: the same bar plays the same notes, also in an export. A step's
// notes come from one function (TidePlan::step), which the picture calls too.
#pragma once
#include "dev_notefx2.h"
#include "key_line.h"
#include "water_plan.h"

namespace al {
namespace midi {

struct TideNotes : NoteFx {
    explicit TideNotes(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); next = 0; falls = 0; }
    long memory(const Ctx& x) const override { return stones > 0 ? (long)(calm * x.sr) : 0; }   // a key's ring still runs
 protected:
    TidePlan P; KeyLine keys; double swing = 0, mid = 60, stones = 0, speed = .8, calm = 1.2; bool alone = false; int src = 0;
    double kv[128] = {}; long long next = 0;
    struct Fall { long at = 0; double u = 0, amp = 0; } fall[8]; int falls = 0;   // the keys' stones; closed form, so no state to run

    struct Own { const TideNotes& d; double num(const char* k, double v) const { return d.num(k, v, -1e9, 1e9); } std::string text(const char* k, const char* v) const { return d.NoteFx::text(k, v); } };
    void parse() override {
        P.read(Own{*this});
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
