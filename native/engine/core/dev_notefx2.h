// More note effects inside 421Thalamus (Ilja, 23 Dec 2026: a place before the instrument for every kind of note effect).
// Each is a small NoteFx (dev_midifx.h), so clips, live keys and Push go through them in the chain's order and the same
// rules hold: one voice per pitch, every random choice comes from the note and its beat, fixed-size state, no allocation.
//   ndelay  Note Delay      every note later, in ms or a note value
//   nlen    Note Length     every note as long as set, from the press or from the release
//   nlatch  Latch           notes go on until the next ones come (Hold) or until their key is pressed again (Toggle)
//   nstrum  Strum           a chord's notes one after the other: up, down, to and fro, by chance
//   nquant  Quantize        played notes wait for the next line of the grid (never earlier), with swing
//   nvel    Velocity        a curve for how hard notes are played, with a range in and a range out
//   nfilt   Note Filter     only the notes of a key range and a velocity range pass (or only the others)
//   nmono   Mono            one note at a time: the last, the lowest or the highest key
//   nrand   Randomize       by chance a note moves some steps, kept in a scale
//   nrep    Note Repeats    a held note is played again and again: a burst, or a Euclid rhythm
//   nacc    Accent          softer and harder notes by where they stand in the bar
#pragma once
#include "dev_midifx.h"

namespace al {
namespace midi {

// a time as the devices here take it: a note value (choice `syncKey`) or, when that is off, ms (dial `msKey`)
struct NoteTime {
    double beats = 0, msec = 0;
    long frames(const NoteFx::Ctx& c) const { return beats > 0 ? std::lround(beats / c.bpf) : std::lround(msec * c.sr / 1000.0); }
};

struct NoteDelay : NoteFx {
    explicit NoteDelay(RenderContext& c) : NoteFx(c) {}
    long memory(const Ctx& x) const override { return T.frames(x) + 1; }
 protected:
    NoteTime T;
    void parse() override { T.beats = noteBeats(text("sync", "off")); T.msec = num("ms", 120, 0, 2000); }
    void keyOn(long t, int k, double v, long len) override { const long d = T.frames(c); later(t + d, t, k, v, len, k, d, k); }
};

struct NoteLength : NoteFx {
    explicit NoteLength(RenderContext& c) : NoteFx(c) {}
    long memory(const Ctx& x) const override { return T.frames(x) + 1; }
 protected:
    NoteTime T; bool onRelease = false; double fix = 0, kv[128] = {};
    void parse() override { T.beats = noteBeats(text("sync", "off")); T.msec = num("ms", 200, 5, 5000); onRelease = text("trig", "press") == "release"; fix = num("vel", 0, 0, 127) / 127; }
    void keyOn(long t, int k, double v, long) override { kv[k] = fix > 0 ? fix : v; if (!onRelease) sound(t, k, kv[k], std::max(1L, T.frames(c)), -1); }
    void keyOff(long t, int k) override { if (onRelease) sound(t, k, kv[k] > 0 ? kv[k] : .8, std::max(1L, T.frames(c)), -1); }
};

struct Latch : NoteFx {
    explicit Latch(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); drop = false; }
    long memory(const Ctx& x) const override { return (long)(32 / x.bpf); }   // a held chord is found again up to 8 bars back
 protected:
    bool toggle = false, drop = false;
    void parse() override { const bool tg = text("mode", "hold") == "toggle"; if (tg != toggle) drop = true; toggle = tg; }
    void endAll(long t) { for (auto& s : snd) if (s.on) { s.src = -1; s.end = t; } }
    void blockStart() override { if (drop) { drop = false; endAll(clock); } }
    void keyOn(long t, int k, double v, long) override {
        if (toggle) { Snd& s = snd[k]; if (s.on && t - s.start > ms(1)) { s.src = -1; s.end = t; return; } }
        else if (nHeld == 1 && cnt[k] == 1) endAll(t);   // the first key of the next chord lets the last one go
        sound(t, k, v, -1, k, 0, k);
    }
    void keyOff(long, int) override {}
};

struct Strum : NoteFx {
    static constexpr int kMax = 24;
    explicit Strum(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); n = 0; flip = false; }
    long memory(const Ctx& x) const override { return (T.frames(x) + 1) * kMax + (long)(grace * x.sr / 1000); }
    bool busy() const override { return n > 0 || NoteFx::busy(); }
 protected:
    struct In { int k; double v; long len; };
    In in[kMax]; int n = 0; long t0 = 0; bool flip = false;
    NoteTime T; int dir = 0; double grace = 0, tilt = 0; long rel[128] = {};
    void parse() override {
        T.beats = noteBeats(text("sync", "off")); T.msec = num("ms", 30, 0, 300); grace = num("grace", 0, 0, 80); tilt = num("tilt", 0, -100, 100) / 100;
        const std::string d = text("dir", "up"); dir = d == "down" ? 1 : d == "alt" ? 2 : d == "rand" ? 3 : 0;
    }
    void keyOn(long t, int k, double v, long len) override {
        if (n == 0) t0 = t;
        if (n < kMax) { in[n].k = k; in[n].v = v; in[n].len = len; n++; } else sound(t, k, v, len, k, 0, k);
    }
    void keyOff(long t, int k) override { rel[k] = std::max(1L, t - onAt[k]); release(t, k); }
    long nextOwn() override { return n ? t0 + ms(grace) : kNever; }
    void own(long t) override {   // the chord is in: its notes go out one after the other
        std::sort(in, in + n, [](const In& a, const In& b) { return a.k < b.k; });
        bool down = dir == 1 || (dir == 2 && flip);
        if (dir == 3) { NoteRnd R(23, (uint32_t)in[0].k, tick(t0)); down = R.next() < .5; }
        if (n > 1) flip = !flip;
        const long step = T.frames(c);
        for (int i = 0; i < n; i++) {
            const In& e = in[down ? n - 1 - i : i]; const long d = i * step, late = t - onAt[e.k] + d;
            const double g = n > 1 ? 1 + tilt * ((double)i / (n - 1) - .5) * 1.2 : 1, v = std::max(.02, std::min(1.0, e.v * g));
            if (cnt[e.k] > 0) later(t + d, t, e.k, v, e.len, e.k, late, e.k);
            else later(t + d, t, e.k, v, std::max(frames(.02), rel[e.k]), -1, 0, -1);   // let go before the chord was in
        }
        n = 0;
    }
};

struct Quantize : NoteFx {
    explicit Quantize(RenderContext& c) : NoteFx(c) {}
    long memory(const Ctx& x) const override { return (long)(grid / x.bpf) + 1; }
 protected:
    double grid = .25, amount = 1, swing = 0, forgive = 0;
    void parse() override { const double g = noteBeats(text("grid", "1/16")); grid = g > 0 ? g : .25; amount = num("amt", 100, 0, 100) / 100; swing = num("swing", 0, 0, 75) / 100; forgive = num("forg", 10, 0, 50) / 100; }
    double lineAt(long long i) const { return (double)i * grid + ((i & 1) ? swing * grid * .5 : 0); }
    void keyOn(long t, int k, double v, long len) override {
        const double b = beatAt(t); long long i = (long long)std::floor(b / grid + 1e-9);
        while (lineAt(i) > b + 1e-9) i--;
        long d = 0;
        if (b - lineAt(i) > forgive * grid + 1e-9) d = std::max(0L, std::lround((lineAt(i + 1) - b) / c.bpf * amount));   // a hair late is left alone
        later(t + d, t, k, v, len, k, d, k);
    }
};

struct Velocity : NoteFx {
    explicit Velocity(RenderContext& c) : NoteFx(c) {}
    // the curve, for the device's picture too: 0..1 in, 0..1 out; below zero: the note is dropped
    static double shape(double v, double lo, double hi, double olo, double ohi, double drive, bool gate) {
        if (hi < lo) std::swap(lo, hi);
        if (gate && (v < lo - 1e-9 || v > hi + 1e-9)) return -1;
        double x = hi - lo < 1e-6 ? (v >= hi ? 1 : 0) : std::max(0.0, std::min(1.0, (v - lo) / (hi - lo)));
        x = std::pow(x, std::pow(4.0, -drive));
        return olo + x * (ohi - olo);
    }
 protected:
    double lo = 0, hi = 1, olo = 0, ohi = 1, drive = 0, rnd = 0; bool gate = false;
    void parse() override {
        lo = num("lo", 1, 1, 127) / 127; hi = num("hi", 127, 1, 127) / 127; olo = num("olo", 1, 1, 127) / 127; ohi = num("ohi", 127, 1, 127) / 127;
        drive = num("drive", 0, -100, 100) / 100; rnd = num("rnd", 0, 0, 64) / 127; gate = text("mode", "clip") == "gate";
    }
    void keyOn(long t, int k, double v0, long len) override {
        double v = shape(v0, lo, hi, olo, ohi, drive, gate); if (v < 0) return;
        if (rnd > 0) { NoteRnd R(41, (uint32_t)k, tick(t)); v += (R.next() * 2 - 1) * rnd; }
        sound(t, k, std::max(.02, std::min(1.0, v)), len, k, 0, k);
    }
};

struct NoteFilter : NoteFx {
    explicit NoteFilter(RenderContext& c) : NoteFx(c) {}
 protected:
    int lo = 0, hi = 127; double vlo = 0, vhi = 1; bool remove = false;
    void parse() override {
        lo = whole("lo", 0, 0, 127); hi = whole("hi", 127, 0, 127); if (hi < lo) std::swap(lo, hi);
        vlo = num("vlo", 1, 1, 127) / 127; vhi = num("vhi", 127, 1, 127) / 127; if (vhi < vlo) std::swap(vlo, vhi);
        remove = text("mode", "keep") == "remove";
    }
    void keyOn(long t, int k, double v, long len) override {
        const bool in = k >= lo && k <= hi && v >= vlo - 1e-9 && v <= vhi + 1e-9;
        if (in != remove) sound(t, k, v, len, k, 0, k);
    }
};

struct Mono : NoteFx {
    explicit Mono(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); cur = -1; }
 protected:
    int prio = 0, cur = -1; bool back = true; double kv[128] = {}; uint32_t ord[128] = {}, ordN = 0;
    void parse() override { const std::string pr = text("prio", "last"); prio = pr == "low" ? 1 : pr == "high" ? 2 : 0; back = p.at("back").t == JValue::Undefined ? true : flag("back"); }
    int best() const {
        int w = -1;
        for (int i = 0; i < 128; i++) if (cnt[i] > 0) { if (w < 0 || (prio == 0 ? ord[i] > ord[w] : prio == 1 ? i < w : i > w)) w = i; }
        return w;
    }
    void take(long t, int w) {
        if (w == cur && (w < 0 || snd[w].on)) return;   // -1: no key is held and nothing sounds
        if (cur >= 0 && cur != w && snd[cur].on) { snd[cur].src = -1; snd[cur].end = t; }
        cur = w; if (w >= 0) sound(t, w, kv[w], -1, w, 0, w);
    }
    void keyOn(long t, int k, double v, long) override { kv[k] = v; ord[k] = ++ordN; const int w = best(); if (w == k) { if (cur == k && snd[k].on) { snd[k].src = -1; snd[k].end = t; cur = -1; } take(t, k); } }
    void keyOff(long t, int k) override { release(t, k); if (k == cur) { cur = -1; if (back) take(t, best()); } }
};

struct Randomize : NoteFx {
    explicit Randomize(RenderContext& c) : NoteFx(c) {}
 protected:
    double chance = .5; int range = 12, dir = 0, root = 0, seed = 1; uint16_t scale = 0;
    void parse() override {
        chance = num("chance", 50, 0, 100) / 100; range = whole("range", 12, 1, 36); root = whole("root", 0, 0, 11); seed = whole("seed", 1, 1, 99); scale = scaleMask(text("scale", "off"));
        const std::string d = text("dir", "both"); dir = d == "up" ? 1 : d == "down" ? 2 : 0;
    }
    void keyOn(long t, int k, double v, long len) override {
        NoteRnd R((uint32_t)seed * 131u + 3u, (uint32_t)k, tick(t)); int p = k;
        if (R.next() < chance) {
            const int by = 1 + std::min(range - 1, (int)(R.next() * range)); const bool up = dir == 1 || (dir == 0 && R.next() < .5);
            p = k + (up ? by : -by);
        }
        if (scale) p = snapScale(p, scale, root);
        sound(t, std::max(0, std::min(127, p)), v, len, k, 0, k);
    }
};

struct Repeats : NoteFx {
    explicit Repeats(RenderContext& c) : NoteFx(c) {}
    // is step i of a Euclid rhythm of `fills` hits on `steps` places a hit? (for the picture too)
    static bool euclid(int i, int steps, int fills, int rot) {
        if (fills >= steps) return true; if (fills <= 0) return false;
        const int j = (((i - rot) % steps) + steps) % steps;
        return (j * fills) % steps < fills;
    }
 protected:
    double rate = .25, gate = .5, decay = 0, chance = 1, kv[128] = {}; int count = 0, steps = 8, fills = 8, rot = 0, at[128] = {}; bool eu = false;
    void parse() override {
        const double r = noteBeats(text("rate", "1/16")); rate = r > 0 ? r : .25; gate = num("gate", 50, 5, 100) / 100; decay = num("decay", 0, 0, 90) / 100; chance = num("chance", 100, 0, 100) / 100;
        count = whole("count", 0, 0, 32); eu = text("pat", "all") == "euclid"; steps = whole("steps", 8, 1, 16); fills = whole("fills", 5, 0, 16); rot = whole("rot", 0, 0, 15);
    }
    long hitAt(int k) const { return onAt[k] + std::lround(at[k] * rate / c.bpf); }
    void keyOn(long, int k, double v, long) override { kv[k] = v; at[k] = 0; }
    void keyOff(long, int k) override { at[k] = -1; }
    long nextOwn() override {
        long t = kNever; if (!nHeld) return t;
        for (int k = 0; k < 128; k++) if (cnt[k] > 0 && at[k] >= 0) t = std::min(t, hitAt(k));
        return t;
    }
    void own(long t) override {
        for (int k = 0; k < 128; k++) if (cnt[k] > 0 && at[k] >= 0 && hitAt(k) <= t) {
            const int i = at[k]++;
            if (count > 0 && i >= count) { at[k] = -1; return; }
            if (eu && !euclid(i, steps, fills, rot)) return;
            const double v = kv[k] * std::pow(1 - decay, i);
            if (v < .03) { at[k] = -1; return; }
            if (chance < 1 && i > 0) { NoteRnd R(57, (uint32_t)k * 64u + (uint32_t)i, tick(onAt[k])); if (R.next() >= chance) return; }
            sound(t, k, v, frames(rate * gate), -1);
            return;
        }
    }
};

struct Accent : NoteFx {
    explicit Accent(RenderContext& c) : NoteFx(c) {}
    // how much of its velocity a note at `phase` (0..1) of the cycle keeps, 0..1 (for the picture too)
    static double weight(int shape, double phase, double width) {
        switch (shape) {
            case 2: return phase;
            case 3: return 1 - phase;
            case 4: return .5 + .5 * std::cos(phase * 6.283185307179586);
            default: { double d = std::fabs(phase - (shape == 1 ? .5 : 0)); d = std::min(d, 1 - d); return d <= width * .5 ? 1.0 : 0.0; }
        }
    }
 protected:
    int shape = 0; double cycle = 1, depth = .5, width = .25, boost = 0;
    void parse() override {
        const std::string s = text("shape", "down"); shape = s == "off" ? 1 : s == "up" ? 2 : s == "fall" ? 3 : s == "wave" ? 4 : 0;
        const double cy = noteBeats(text("cycle", "1/4")); cycle = cy > 0 ? cy : 1; depth = num("depth", 50, 0, 100) / 100; width = num("width", 25, 5, 100) / 100; boost = num("boost", 0, 0, 100) / 100;
    }
    void keyOn(long t, int k, double v, long len) override {
        double ph = beatAt(t) / cycle + 1e-6; ph -= std::floor(ph);
        const double w = weight(shape, ph, width);
        sound(t, k, std::max(.02, std::min(1.0, v * (1 - depth * (1 - w)) + boost * w * (1 - v))), len, k, 0, k);
    }
};

}  // namespace midi
}  // namespace al
