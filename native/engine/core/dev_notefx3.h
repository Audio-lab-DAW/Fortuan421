// Note effects, part 2 (Ilja, 23 Dec 2026): the ones that need more than the notes themselves.
//   nharm   Harmonize       every note moves to the nearest note of the chord the chord lane holds there, and can bring more
//                           chord notes with it; held notes move on when the chord changes
//   nseq    Step Sequencer  a held key plays a row of up to 16 steps (a pitch and a level each) on the song's grid
//   nbend   Bend            every note starts bent and slides to its pitch, or slides in from the note before it
//   nlfo    Note LFO        a wave that starts with the note and moves the pitch, the mod wheel or the pressure
// Bend and Note LFO send controllers (NoteEvt::ctl, dev_midifx.h): the instrument has one pitch bend, one wheel and one
// pressure for all its notes, so they suit a single line best, and of two devices that move the same one the later in the
// chain wins. The same rules as in dev_notefx2.h hold: fixed-size state, no allocation, chance only from the note and its beat.
#pragma once
#include <cstdlib>
#include "dev_notefx2.h"

namespace al {
namespace midi {

struct Harmonize : NoteFx {
    struct Seg { double b = 0, e = 0; uint16_t m = 0; };
    static constexpr int kSeg = 256, kOut = 4;
    explicit Harmonize(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); for (auto& n : on) n = 0; done = -1; }
    // the chord note for q: the nearest (the lower one when two are as near), the next one up or the next one down
    static int snap(int q, uint16_t m, int dir) {
        if (!(m & 0xFFF)) return q;
        auto in = [&](int x) { return (m >> (((x % 12) + 12) % 12)) & 1; };
        for (int d = 0; d < 12; d++) {
            if (dir <= 0 && in(q - d)) return q - d;
            if (dir >= 0 && in(q + d)) return q + d;
        }
        return q;
    }
    // "beat,length,mask;..." (bit i of mask: pitch class i sounds in the chord), sorted by beat. For the picture too
    static int readLane(const std::string& L, Seg* out, int cap) {
        int n = 0; const char* s = L.c_str();
        while (*s && n < cap) {
            char* e = nullptr; const double b = std::strtod(s, &e); if (e == s || *e != ',') break;
            s = e + 1; const double l = std::strtod(s, &e); if (e == s || *e != ',') break;
            s = e + 1; const long m = std::strtol(s, &e, 10); if (e == s) break;
            s = e; if (*s == ';') s++;
            if (l > 0 && (m & 0xFFF)) { out[n].b = b; out[n].e = b + l; out[n].m = (uint16_t)(m & 0xFFF); n++; }
        }
        return n;
    }
 protected:
    Seg seg[kSeg]; int nseg = 0; int dir = 0, add = 0; bool follow = true; double addVel = .8;
    int on[128] = {}; uint8_t outP[128][kOut] = {}; double kv[128] = {}; long done = -1;
    void parse() override {
        nseg = readLane(text("hcl", ""), seg, kSeg);
        const std::string d = text("snap", "near"); dir = d == "up" ? 1 : d == "down" ? -1 : 0;
        add = whole("add", 0, 0, 3); addVel = num("vel", 80, 0, 100) / 100; follow = p.at("follow").t == JValue::Undefined ? true : flag("follow");
    }
    double songBeat(long t) const { return c.beat + (double)(t - clock) * c.bpf; }
    long frameOf(double beat) const { return clock + (long)std::ceil((beat - c.beat) / c.bpf - 1e-6); }
    uint16_t maskAt(double beat) const { for (int i = 0; i < nseg; i++) if (beat >= seg[i].b - 1e-6 && beat < seg[i].e - 1e-6) return seg[i].m; return 0; }
    int notesFor(int k, uint16_t m, uint8_t* out) const {
        int n = 0; const int p0 = std::max(0, std::min(127, snap(k, m, dir))); out[n++] = (uint8_t)p0;
        if (m) for (int x = p0 + 1; x <= 127 && n <= add && n < kOut; x++) if ((m >> (x % 12)) & 1) out[n++] = (uint8_t)x;
        return n;
    }
    void keyOn(long t, int k, double v, long len) override {
        kv[k] = v; on[k] = notesFor(k, maskAt(songBeat(t)), outP[k]);
        for (int i = 0; i < on[k]; i++) sound(t, outP[k][i], i ? v * addVel : v, len, k, 0, k);
    }
    void keyOff(long t, int k) override { on[k] = 0; release(t, k); }
    void blockStart() override { if (done >= clock + c.Q || done < clock - 1) done = clock - 1; }
    // the next moment a chord starts or ends, while keys are held
    long nextOwn() override {
        if (!follow || !nHeld || !nseg) return kNever;
        long t = kNever;
        for (int i = 0; i < nseg; i++) {
            const long a = frameOf(seg[i].b), b = frameOf(seg[i].e);
            if (a > done && a < t) t = a;
            if (b > done && b < t) t = b;
        }
        return t;
    }
    void own(long t) override {
        done = t; const uint16_t m = maskAt(songBeat(t));
        for (int k = 0; k < 128; k++) if (cnt[k] > 0 && on[k] > 0) {
            uint8_t nw[kOut]; const int n = notesFor(k, m, nw);
            bool same = n == on[k]; for (int i = 0; same && i < n; i++) same = nw[i] == outP[k][i];
            if (same) continue;
            for (int i = 0; i < on[k]; i++) {   // the notes that are no longer in the chord end
                bool keep = false; for (int j = 0; j < n; j++) keep |= nw[j] == outP[k][i];
                Snd& s = snd[outP[k][i]]; if (!keep && s.on && s.src == k) { s.src = -1; s.end = t; put(t, outP[k][i], 0, -1, false); s.on = false; }
            }
            for (int j = 0; j < n; j++) {
                bool had = false; for (int i = 0; i < on[k]; i++) had |= nw[j] == outP[k][i];
                if (!had || !snd[nw[j]].on) sound(t, nw[j], j ? kv[k] * addVel : kv[k], -1, k, 0, k);
            }
            on[k] = n; for (int j = 0; j < n; j++) outP[k][j] = nw[j];
        }
    }
};

struct StepSeq : NoteFx {
    static constexpr int kSteps = 16;
    static constexpr int kFirst[8] = {0, 3, 7, 12, 15, 12, 7, 3};   // the row a new device has (the catalog says the same)
    explicit StepSeq(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); next = 0; }
    // the step the k-th hit plays (for the picture too): forward, backward, to and fro, by chance
    static int stepOf(long long k, int len, int dir) {
        if (len <= 1) return 0;
        const int j = (int)(((k % len) + len) % len);
        if (dir == 1) return len - 1 - j;
        if (dir == 2) { const int per = 2 * len - 2; const int x = (int)(((k % per) + per) % per); return x < len ? x : per - x; }
        if (dir == 3) { NoteRnd R(61, (uint32_t)(k & 0xFFFFFFFF), 7); return std::min(len - 1, (int)(R.next() * len)); }
        return j;
    }
 protected:
    double rate = .25, gate = .6, swing = 0, lv[kSteps] = {}, kv[128] = {}; int st[kSteps] = {}, len = 8, dir = 0, root = 0; uint16_t scale = 0; long long next = 0;
    void parse() override {
        const double r = noteBeats(text("rate", "1/16")); rate = r > 0 ? r : .25;
        gate = num("gate", 60, 5, 200) / 100; swing = num("swing", 0, 0, 75) / 100; len = whole("steps", 8, 1, kSteps);
        const std::string d = text("dir", "fwd"); dir = d == "back" ? 1 : d == "pend" ? 2 : d == "rand" ? 3 : 0;
        scale = scaleMask(text("scale", "off")); root = whole("root", 0, 0, 11);
        for (int i = 0; i < kSteps; i++) {
            char kn[8], kl[8]; std::snprintf(kn, sizeof kn, "n%d", i + 1); std::snprintf(kl, sizeof kl, "v%d", i + 1);
            st[i] = whole(kn, i < 8 ? kFirst[i] : 0, -24, 24); lv[i] = num(kl, 100, 0, 100) / 100;
        }
    }
    long stepAt(long long k) const { return (long)std::ceil(timeOf((double)k * rate + ((k & 1) ? swing * rate * .5 : 0)) - 1e-3) + 1; }
    void keyOn(long t, int k, double v, long) override { kv[k] = v; if (nHeld == 1) while (stepAt(next) < t) next++; }
    void keyOff(long, int) override {}
    void freeStart() override { next = 0; }
    void blockStart() override {
        const long long now = (long long)std::floor(beatAt(clock) / rate + 1e-7);
        if (next < now || next > now + 2) { next = now; if (stepAt(next) < clock - 4) next++; }
    }
    long nextOwn() override { return nHeld ? stepAt(next) : kNever; }
    void own(long t) override {
        const long long k = next++; const int s = stepOf(k, len, dir);
        if (!(lv[s] > .01)) return;
        const long L = frames(std::max(.02, rate * gate));
        for (int i = 0; i < 128; i++) if (cnt[i] > 0) {
            int q = i + st[s]; if (scale) q = snapScale(q, scale, root);
            sound(t, std::max(0, std::min(127, q)), std::max(.05, kv[i] * (.3 + .7 * lv[s])), L, -1);
        }
    }
};

struct Bend : NoteFx {
    explicit Bend(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); active = false; last = -1; }
    long memory(const Ctx& x) const override { return T.frames(x) + 1; }
    // how much of the bend is left after the part x (0..1) of its time (for the picture too)
    static double left(double x, bool ease) { x = std::max(0.0, std::min(1.0, x)); return ease ? std::pow(1 - x, 2.6) : 1 - x; }
 protected:
    NoteTime T; double from = -2, f = 0; bool glide = false, legato = false, ease = true, active = false; int last = -1; long t0 = 0;
    void parse() override {
        T.beats = noteBeats(text("sync", "off")); T.msec = num("ms", 80, 1, 4000); from = num("from", -2, -24, 24);
        glide = text("mode", "fixed") == "glide"; legato = text("when", "all") == "legato"; ease = text("curve", "ease") != "line";
    }
    void keyOn(long t, int k, double v, long len) override {
        double x = glide ? (last >= 0 ? (double)(last - k) : 0.0) : from;
        if (legato && nHeld < 2) x = 0;
        last = k; x = std::max(-48.0, std::min(48.0, x));
        active = x != 0 && T.frames(c) > 0;
        if (active) { f = x; t0 = t; ctlOut(t, 4, 0, f); }
        sound(t, k, v, len, k, 0, k);
    }
    void blockStart() override {
        if (!active) return;
        const double x = (double)(clock - t0) / (double)std::max(1L, T.frames(c));
        if (x >= 1 || x < 0) { active = false; return; }   // done: nobody says it again and the engine sets the pitch back
        ctlOut(clock, 4, 0, f * left(x, ease));
    }
};

struct NoteLfo : NoteFx {
    explicit NoteLfo(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); until = 0; }
    // the wave at `cycles`, -1..1 (for the picture too): sine, triangle, saw up, saw down, square, steps by chance
    static double wave(int shape, double cycles) {
        const double ph = cycles - std::floor(cycles);
        switch (shape) {
            case 1: return ph < .25 ? 4 * ph : ph < .75 ? 2 - 4 * ph : 4 * ph - 4;
            case 2: return 2 * ph - 1;
            case 3: return 1 - 2 * ph;
            case 4: return ph < .5 ? 1 : -1;
            case 5: { NoteRnd R(71, (uint32_t)(long long)std::floor(cycles), 3); return 2 * R.next() - 1; }
            default: return std::sin(6.283185307179586 * ph);
        }
    }
    // how far the wave has come in after `sec` seconds, 0..1
    static double rise(double sec, double delay, double fade) { return sec < delay ? 0 : fade <= 0 ? 1 : std::min(1.0, (sec - delay) / fade); }
 protected:
    int target = 0, shape = 0; double hz = 5.5, beats = 0, depth = .5, delay = 0, fade = 0; bool free_ = false; long t0 = 0, until = 0;
    void parse() override {
        const std::string tg = text("to", "pitch"); target = tg == "wheel" ? 1 : tg == "press" ? 2 : 0;
        const std::string sh = text("shape", "sine"); shape = sh == "tri" ? 1 : sh == "up" ? 2 : sh == "down" ? 3 : sh == "square" ? 4 : sh == "rand" ? 5 : 0;
        hz = num("hz", 5.5, .05, 30); beats = noteBeats(text("sync", "off")); depth = num("depth", 50, 0, 100) / 100;
        delay = num("delay", 0, 0, 3000) / 1000; fade = num("fade", 0, 0, 5000) / 1000; free_ = text("start", "note") == "free";
    }
    void keyOn(long t, int k, double v, long len) override { if (nHeld == 1) t0 = t; sound(t, k, v, len, k, 0, k); }
    void keyOff(long t, int k) override { release(t, k); if (!nHeld) until = t + (long)(1.5 * c.sr); }   // the wave stays for the note's tail
    void blockStart() override {
        if (!nHeld && clock >= until) return;
        const double sec = (double)std::max(0L, clock - t0) / c.sr;
        double cyc;
        if (free_) cyc = beats > 0 ? (c.rolling ? c.beat : (double)clock * c.bpf) / beats : (c.rolling ? c.beat / c.bpf / c.sr : (double)clock / c.sr) * hz;
        else cyc = beats > 0 ? sec * c.sr * c.bpf / beats : sec * hz;
        const double w = wave(shape, cyc), e = rise(sec, delay, fade) * depth;
        if (target == 0) ctlOut(clock, 4, 0, w * e * 2);            // up to two semitones each way
        else if (target == 1) ctlOut(clock, 1, 1, (.5 + .5 * w) * e);
        else ctlOut(clock, 3, 0, (.5 + .5 * w) * e);
    }
};

}  // namespace midi
}  // namespace al
