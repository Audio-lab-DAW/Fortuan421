// The note effects inside 421Thalamus: Arpeggiator ('arp'), MIDI Toolkit ('mutil') and Bouncy Notes ('bnotes'), and the
// Chord when it stands in a chain with one of them. (Before Fortuan Native the web page worked these out per clip and sent
// the finished notes; the engine only passed the sound through.)
//   - Every note a track's instrument gets (clips, live keys, Push, the Sing device) goes through the on note devices in
//     the order of the chain, each block (BusNode::noteFxRun, mix/bus_graph.h). The sound is never touched.
//   - While the song plays the patterns sit on the song's own beat and every random choice comes from the note's pitch and
//     beat, so playback, an export and a start in the middle give the same notes. While it stands, the beat starts at the
//     first key pressed.
//   - One voice per pitch and device: a note that comes again ends the sounding one first and lasts at least as long.
//   - A start in the middle runs the notes before it through the devices silently (BusNode::noteFxWarm): a held chord goes
//     on being arpeggiated, a dropped ball goes on bouncing.
// Everything runs on the thread that renders the track; fixed-size state, no allocation.
#pragma once
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "device.h"

namespace al {
namespace midi {

struct Pass : Processor {
    explicit Pass(RenderContext&) {}
    bool worklet() const override { return false; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (oL != L) std::memcpy(oL, L, sizeof(float) * (size_t)n);
        if (oR != R) std::memcpy(oR, R, sizeof(float) * (size_t)n);
    }
    void flushTiny() override {}
};

struct NoteEvt { long at = 0; int p = 60; double v = .8; long len = -1; bool on = true; int ctl = 0; };   // at: frames from the block's start; len -1: not known (a live key)
// ctl (below): not a note but a controller a note device sends to the instrument (Bend, Note LFO): kind 1 a MIDI controller
// (p its number, 1 the mod wheel), 3 pressure, 4 pitch in semitones; v the value. It holds for one block: a device says it
// again each block for as long as it means it, and the engine sets it back to 0 when no device does (BusNode::noteFxRun).
struct NoteList {
    static constexpr int kCap = 512;
    NoteEvt e[kCap]; int n = 0;
    void add(const NoteEvt& x) { if (n < (x.on ? kCap - 160 : kCap)) e[n++] = x; }   // the last places are kept for note ends
};

// beats of a note value; 0: not one of them
inline double noteBeats(const std::string& s) {
    static const struct { const char* k; double b; } T[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1.0 / 3}, {"1/8", .5}, {"1/8 dotted", .75},
        {"1/4 triplet", 2.0 / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}};
    for (auto& t : T) if (s == t.k) return t.b;
    return 0;
}
// a scale as a 12-bit mask from its root; 0: no scale. The Toolkit's short names and the song key's long ones
inline uint16_t scaleMask(const std::string& s) {
    static const struct { const char* k; uint16_t m; } T[] = {
        {"major", 0xAB5}, {"minor", 0x5AD}, {"dorian", 0x6AD}, {"phrygian", 0x5AB}, {"lydian", 0xAD5}, {"mixolydian", 0x6B5}, {"locrian", 0x56B},
        {"harmonic", 0x9AD}, {"harmonic minor", 0x9AD}, {"melodic", 0xAAD}, {"melodic minor", 0xAAD}, {"pentmaj", 0x295}, {"major pentatonic", 0x295},
        {"pentmin", 0x4A9}, {"minor pentatonic", 0x4A9}, {"blues", 0x4E9}, {"whole", 0x555}, {"whole tone", 0x555},
        {"dim", 0xB6D}, {"phrygdom", 0x5B3}, {"hungarian", 0x9CD}};
    for (auto& t : T) if (s == t.k) return t.m;
    return 0;
}
inline bool inScale(int q, uint16_t m, int root) { return (m >> ((((q - root) % 12) + 12) % 12)) & 1; }
inline int snapScale(int q, uint16_t m, int root) {   // the nearest scale note, the lower one when two are as near
    if (!m) return q;
    for (int d = 0; d < 7; d++) { if (inScale(q - d, m, root)) return q - d; if (inScale(q + d, m, root)) return q + d; }
    return q;
}
// a small random generator, seeded from what the note is and where it stands
struct NoteRnd {
    uint32_t s;
    NoteRnd(uint32_t a, uint32_t b, uint32_t c) : s(a * 2654435761u ^ (b + 0x9E3779B9u) * 2246822519u ^ (c + 0x85EBCA6Bu) * 3266489917u) { next(); next(); }
    double next() { s += 0x6D2B79F5u; uint32_t t = s; t = (t ^ (t >> 15)) * (t | 1u); t ^= t + (t ^ (t >> 7)) * (t | 61u); return (t ^ (t >> 14)) / 4294967296.0; }
};

struct NoteFx : Pass {
    static constexpr long kNever = LONG_MAX;
    static constexpr int kQ = 256;
    struct Ctx { double sr = 48000; long Q = 128; double beat = 0, bpf = 1; bool rolling = true; };   // beat: the song's, at the block's start; bpf: beats per frame

    explicit NoteFx(RenderContext& c) : Pass(c) {}
    // forgets every key and note (the caller silences the instrument)
    virtual void reset() {
        nq = 0; nHeld = 0; free0 = clock;
        for (auto& s : snd) s = Snd();
        for (int k = 0; k < 128; k++) cnt[k] = 0;
    }
    // how far back (frames) a note that has ended can still be heard through this device
    virtual long memory(const Ctx&) const { return 0; }
    virtual bool busy() const { if (nq) return true; for (auto& s : snd) if (s.on) return true; return false; }

    // one block: in (sorted by time, ends before starts) through the device into out
    void run(const NoteList& in, NoteList& out, const Ctx& cc) {
        c = cc; O = &out; blockStart();
        int i = 0;
        for (int guard = 0; guard < 8192; guard++) {
            long t = kNever; int what = 0, x = 0;
            for (int p = 0; p < 128; p++) if (snd[p].on && snd[p].src < 0 && snd[p].end < t) { t = snd[p].end; what = 1; x = p; }
            if (i < in.n && clock + in.e[i].at < t) { t = clock + in.e[i].at; what = 2; }
            for (int k = 0; k < nq; k++) if (q[k].at < t) { t = q[k].at; what = 3; x = k; }
            const long w = nextOwn(); if (w < t) { t = w; what = 4; }
            if (t >= clock + c.Q) break;
            t = std::max(t, clock);
            if (what == 1) { put(t, x, 0, -1, false); snd[x].on = false; }
            else if (what == 2) {
                const NoteEvt& e = in.e[i++]; const int k = e.p & 127;
                if (e.ctl) { NoteEvt x = e; x.at = t - clock; O->add(x); }   // another device's controller passes
                else if (e.on) {
                    if (cnt[k]++ > 0) keyOff(t, k); else if (nHeld++ == 0 && !c.rolling && startsOver()) { free0 = t; freeStart(); }
                    onAt[k] = t; onLen[k] = e.len; keyOn(t, k, e.v, e.len);
                } else if (cnt[k] > 0 && --cnt[k] == 0) { nHeld--; keyOff(t, k); }
            }
            else if (what == 3) { const Pend e = q[x]; q[x] = q[--nq]; sound(t, e.p, e.v, e.len, e.echo ? -1 : e.src, e.shift, e.own); }
            else own(t);
        }
        clock += c.Q; O = nullptr;
    }

 protected:
    struct Snd { bool on = false; long start = 0, end = 0, shift = 0; int src = -1, own = -1; };   // src: sounds until that key is let go, then to end
    struct Pend { long at = 0; int p = 0; double v = 0; long len = 0, shift = 0; int src = -1, own = -1; bool echo = false; };
    Snd snd[128]; Pend q[kQ]; int nq = 0;
    int cnt[128] = {}; long onAt[128] = {}, onLen[128] = {}; int nHeld = 0;
    long clock = 0, free0 = 0; Ctx c; NoteList* O = nullptr;

    virtual void keyOn(long t, int k, double v, long len) = 0;
    virtual void keyOff(long t, int k) { release(t, k); }
    virtual long nextOwn() { return kNever; }   // the next moment the device plays by itself
    virtual void own(long) {}
    virtual void blockStart() {}
    virtual void freeStart() {}                 // the first key while the song stands: the pattern starts here

    virtual bool startsOver() const { return true; }   // false: a key after a gap goes on in the running pattern

    double beatAt(long t) const { return c.rolling ? c.beat + (double)(t - clock) * c.bpf : (double)(t - free0) * c.bpf; }
    double timeOf(double beat) const { return c.rolling ? (double)clock + (beat - c.beat) / c.bpf : (double)free0 + beat / c.bpf; }
    long frames(double beats) const { return std::max(1L, std::lround(beats / c.bpf)); }
    long ms(double x) const { return std::lround(x * c.sr / 1000.0); }
    uint32_t tick(long t) const { return (uint32_t)(int64_t)std::llround(beatAt(t) * 960); }

    void ctlOut(long t, int kind, int num, double v) { NoteEvt e; e.at = t - clock; e.p = num; e.v = v; e.ctl = kind; O->add(e); }
    void put(long t, int p, double v, long len, bool on) { NoteEvt e; e.at = t - clock; e.p = p; e.v = v; e.len = len; e.on = on; O->add(e); }
    // a note out: len frames, or (src >= 0) until key src is let go
    void sound(long t, int p, double v, long len, int src, long shift = 0, int ownKey = -1) {
        if (p < 0 || p > 127) return;
        if (O->n >= NoteList::kCap - 161) return;   // full: no new notes (their ends always fit)
        Snd& s = snd[p]; long end = src >= 0 ? t : t + std::max(1L, len);
        if (s.on) {
            end = std::max(end, s.end); if (src < 0) { src = s.src; shift = s.shift; }
            if (t - s.start < (long)(c.sr / 1000)) { s.end = end; s.src = src; s.shift = shift; return; }   // the same note twice at once
            put(t, p, 0, -1, false);
        }
        s.on = true; s.start = t; s.end = end; s.src = src; s.shift = shift; s.own = ownKey;
        put(t, p, std::max(.01, std::min(1.0, v)), src >= 0 ? -1 : len, true);
    }
    void later(long at, long now, int p, double v, long len, int src, long shift, int ownKey, bool echo = false) {
        if (at <= now && !echo) { sound(now, p, v, len, src, shift, ownKey); return; }
        if (nq < kQ) { Pend e; e.at = at; e.p = p; e.v = v; e.len = len; e.src = src; e.shift = shift; e.own = ownKey; e.echo = echo; q[nq++] = e; }
    }
    // the key is up: its notes end (as much later as they started), its waiting ones get its length
    void release(long t, int k) {
        const long L = std::max(1L, t - onAt[k]); const bool early = onLen[k] > 0 && L < onLen[k] - 2;
        for (auto& s : snd) if (s.on) {
            if (s.src == k) { s.src = -1; s.end = std::max(s.end, t + s.shift); }
            else if (early && s.own == k) s.end = std::min(s.end, t);   // the clip changed under the note
        }
        for (int i = 0; i < nq; i++) if (q[i].src == k) { q[i].src = -1; q[i].len = q[i].echo ? std::max(frames(.02), (long)(L * .8)) : L; }
    }

    // ---- settings
    double num(const char* k, double def, double lo, double hi) const {
        const JValue& v = p.at(k); const double x = Params::toNumber(v);
        return (v.t == JValue::Undefined || v.t == JValue::Null || !std::isfinite(x)) ? def : std::max(lo, std::min(hi, x));
    }
    int whole(const char* k, int def, int lo, int hi) const { return (int)std::lround(num(k, def, lo, hi)); }
    std::string text(const char* k, const char* def) const { const JValue& v = p.at(k); return v.t == JValue::String ? v.s : std::string(def); }
    bool flag(const char* k) const { const JValue& v = p.at(k); return v.t == JValue::String ? !(v.s.empty() || v.s == "0" || v.s == "false" || v.s == "off") : Params::truthy(v); }
    virtual void parse() = 0;

 public:
    void ready() override { parse(); }
    void set(const JValue& np) override { Processor::set(np); parse(); }
};

struct Chord : NoteFx {
    static constexpr int kMax = 16;
    int n = 1; int iv[kMax] = {0};   // the intervals in semitones, in the device's order (the strum order)
    double strumMs = 0, vel = .85;
    explicit Chord(RenderContext& c) : NoteFx(c) {}
    void parse() override {
        const JValue& a = p.at("notes");
        if (a.t == JValue::Array && !a.a.empty()) {
            n = 0;
            for (auto& x : a.a) { if (n >= kMax) break; const double v = Params::toNumber(x); if (std::isfinite(v)) iv[n++] = (int)std::lround(std::max(-96.0, std::min(96.0, v))); }
            if (n == 0) { n = 1; iv[0] = 0; }
        } else if (a.t == JValue::Undefined || a.t == JValue::Null || a.t == JValue::Array) { n = 1; iv[0] = 0; }
        const double s = Params::toNumber(p.at("strum")); strumMs = std::isfinite(s) ? std::max(0.0, std::min(500.0, s)) : 0;
        const JValue& vv = p.at("vel");
        const double v = Params::toNumber(vv); vel = (vv.t == JValue::Undefined || !std::isfinite(v)) ? .85 : std::max(0.0, std::min(1.0, v / 100));
    }
 protected:
    void keyOn(long t, int k, double v, long len) override {   // only with another note device in the chain (else BusNode::rawOn does it)
        for (int i = 0; i < n; i++) { const double x = iv[i] == 0 ? v : v * vel; const long d = ms(i * strumMs); if (x > 0) later(t + d, t, k + iv[i], x, len, k, d, k); }
    }
};

struct Arp : NoteFx {
    enum Style { Up, Down, UpDown, DownUp, UpDownX, Conv, Div, Rand, Order, All, Thumb, Pinky };
    explicit Arp(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); next = LLONG_MIN; sig[0] = sig[1] = 0; count = 0; }
 protected:
    Style style = Up; double rate = .25, gate = .8, swing = 0; int oct = 1, len = 16; double sv[16]; int st[16];
    double vel[128] = {}; uint32_t ord[128] = {}, ordN = 0;
    long long next = LLONG_MIN; uint64_t sig[2] = {0, 0}; uint32_t count = 0;

    void parse() override {
        static const char* N[] = {"up", "down", "updown", "downup", "updownx", "conv", "div", "rand", "order", "chord", "thumb", "pinky"};
        const std::string s = text("style", "up"); style = Up; for (int i = 0; i < 12; i++) if (s == N[i]) style = (Style)i;
        const double r = noteBeats(text("rate", "1/16")), r1 = r > 0 ? r : .25; if (r1 != rate) { rate = r1; next = LLONG_MIN; }
        gate = num("gate", 80, 5, 200) / 100; swing = num("swing", 0, 0, 100) / 100; oct = whole("oct", 1, 1, 4); len = whole("len", 16, 1, 16);
        const JValue& a = p.at("steps");
        for (int i = 0; i < 16; i++) {
            sv[i] = .8; st[i] = 0;
            if (a.t != JValue::Array || (size_t)i >= a.a.size() || a.a[(size_t)i].t != JValue::Object) continue;
            const double v = Params::toNumber(a.a[(size_t)i]["v"]), tr = Params::toNumber(a.a[(size_t)i]["tr"]);
            if (std::isfinite(v)) sv[i] = std::max(0.0, std::min(1.0, v));
            if (std::isfinite(tr)) st[i] = (int)std::max(-48.0, std::min(48.0, tr));
        }
    }
    void keyOn(long t, int k, double v, long) override {
        vel[k] = v; ord[k] = ++ordN;
        if (nHeld == 1) while (stepAt(next) < t) next++;   // the first key: from the next step on
    }
    void keyOff(long, int) override {}
    void freeStart() override { next = 0; sig[0] = sig[1] = 0; count = 0; }
    // step k's moment: a hair after the grid, so keys that start or end exactly on it are counted right
    long stepAt(long long k) const { return (long)std::ceil(timeOf((double)k * rate + ((k & 1) ? swing * rate * .5 : 0)) - 1e-3) + 1; }
    void blockStart() override {   // the step the song stands in (after a start, a jump or a new rate)
        const long long now = (long long)std::floor(beatAt(clock) / rate + 1e-7);
        if (next < now || next > now + 2) { next = now; if (stepAt(next) < clock - 4) next++; }
    }
    long nextOwn() override { return nHeld || sig[0] || sig[1] ? stepAt(next) : kNever; }
    void own(long t) override {
        const long long k = next++;
        int ps[128], n = 0; uint64_t g[2] = {0, 0}; double hv = 0;
        for (int i = 0; i < 128; i++) if (cnt[i] > 0) { ps[n++] = i; g[i >> 6] |= 1ull << (i & 63); hv = std::max(hv, vel[i]); }
        if (!n) { sig[0] = sig[1] = 0; return; }
        if (g[0] != sig[0] || g[1] != sig[1]) { sig[0] = g[0]; sig[1] = g[1]; count = 0; }
        const int s = (int)(((k % len) + len) % len); const uint32_t at = count++;
        if (!(sv[s] > .01)) return;
        const double v = std::max(.05, std::min(1.0, hv * (.35 + .65 * sv[s]) * (sv[s] > .9 ? 1.05 : 1)));
        const long L = frames(std::max(.02, rate * gate));
        if (style == All) { for (int i = 0; i < n; i++) sound(t, clampP(ps[i] + st[s]), v, L, -1); return; }
        if (style == Order) std::sort(ps, ps + n, [&](int a, int b) { return ord[a] < ord[b]; });
        sound(t, clampP(pick(ps, n, at, k) + st[s]), v, L, -1);
    }
    static int clampP(int x) { return std::max(0, std::min(127, x)); }
    // the at-th note of the pattern over the held notes and their octaves
    int pick(const int* ps, int n, uint32_t at, long long k) const {
        int a[512]; int N = 0;
        for (int o = 0; o < oct; o++) for (int i = 0; i < n; i++) a[N++] = ps[i] + 12 * o;
        if (style != Order) std::sort(a, a + N);
        if (N == 1) return a[0];
        const uint32_t M = (uint32_t)N;
        switch (style) {
            case Down: return a[M - 1 - at % M];
            case UpDown: { const uint32_t i = at % (2 * M); return a[i < M ? i : 2 * M - 1 - i]; }
            case DownUp: { const uint32_t i = at % (2 * M); return a[i < M ? M - 1 - i : i - M]; }
            case UpDownX: { const uint32_t i = at % (2 * M - 2); return a[i < M ? i : 2 * M - 2 - i]; }
            case Conv: { const uint32_t i = at % M; return a[i & 1 ? M - 1 - i / 2 : i / 2]; }
            case Div: { const uint32_t i = M - 1 - at % M; return a[i & 1 ? M - 1 - i / 2 : i / 2]; }
            case Rand: { NoteRnd r((uint32_t)k, 99, 0); return a[std::min(M - 1, (uint32_t)(r.next() * M))]; }
            case Thumb: { const uint32_t i = at % (2 * (M - 1)); return i & 1 ? a[1 + i / 2] : a[0]; }
            case Pinky: { const uint32_t i = at % (2 * (M - 1)); return i & 1 ? a[M - 1] : a[i / 2]; }
            default: return a[at % M];
        }
    }
};

struct Toolkit : NoteFx {
    explicit Toolkit(RenderContext& c) : NoteFx(c) {}
    long memory(const Ctx& x) const override { return echo > 0 ? (long)(echo * edel / x.bpf) + 1 : 0; }
 protected:
    int trans = 0, root = 0, lo = 0, hi = 127, h[2] = {0, 0}, echo = 0, etr = 0, rmode = 0; uint16_t scale = 0;
    double vcomp = 0, voff = 0, vfix = 0, vrnd = 0, hum = 0, humlen = 0, chance = 100, strum = 0, edel = .5, efb = .6;
    void parse() override {
        trans = whole("trans", 0, -48, 48); root = whole("root", 0, 0, 11); scale = scaleMask(text("scale", "off"));
        lo = whole("lo", 0, 0, 127); hi = whole("hi", 127, 0, 127); if (hi < lo) std::swap(lo, hi);
        const std::string r = text("rmode", "fold"); rmode = r == "drop" ? 2 : r == "clip" ? 1 : 0;
        vcomp = num("vcomp", 0, -100, 100) / 100; voff = num("voff", 0, -127, 127) / 127; vfix = num("vfix", 0, 0, 127) / 127; vrnd = num("vrnd", 0, 0, 127) / 127;
        hum = num("hum", 0, 0, 500); humlen = num("humlen", 0, 0, 100) / 100; chance = num("chance", 100, 0, 100) / 100;
        h[0] = whole("h1", 0, -48, 48); h[1] = whole("h2", 0, -48, 48); strum = num("strum", 0, 0, 500);
        echo = whole("echo", 0, 0, 16); efb = num("efb", 60, 0, 100) / 100; etr = whole("etr", 0, -24, 24);
        const double e = noteBeats(text("edel", "1/8")); edel = e > 0 ? e : .5;
    }
    void keyOn(long t, int k, double v0, long len) override {
        NoteRnd R(7, (uint32_t)k, tick(t));
        if (chance < 1 && R.next() >= chance) return;
        const int base = snapScale(k + trans, scale, root); int idx = 0;
        for (int i = 0; i < 3; i++) {
            if (i && !h[i - 1]) continue;
            int x = i ? snapScale(base + h[i - 1], scale, root) : base; const int at = idx++;
            if (x < lo || x > hi) {
                if (rmode == 2) continue;
                if (rmode == 1) x = std::max(lo, std::min(hi, x));
                else { for (int g = 0; x < lo && g < 10; g++) x += 12; for (int g = 0; x > hi && g < 10; g++) x -= 12; if (x < lo || x > hi) continue; }
            }
            x = std::max(0, std::min(127, x));
            double v = vfix > 0 ? vfix : .6 + (v0 - .6) * (1 - vcomp);
            v = std::max(.02, std::min(1.0, v + voff + (vrnd > 0 ? (R.next() * 2 - 1) * vrnd : 0)));
            const long d = ms(at * strum + (hum > 0 ? R.next() * hum : 0));   // a played note can only come later, never earlier
            if (humlen > 0 && len > 0) later(t + d, t, x, v, std::max(frames(.02), std::lround(len * (1 + (R.next() * 2 - 1) * humlen))), -1, d, k);
            else later(t + d, t, x, v, len, k, d, k);
            double ev = v; int ex = x; const long eL = std::max(frames(.02), (long)((len > 0 ? len : (long)(edel / c.bpf)) * .8));
            for (int e = 1; e <= echo; e++) { ev *= efb; if (ev < .04) break; ex = std::max(0, std::min(127, ex + etr)); later(t + d + std::lround(e * edel / c.bpf), t, ex, ev, eL, len > 0 ? -1 : k, 0, -1, true); }
        }
    }
};

// Every key drops a ball onto the keyboard; each bounce plays a note, softer and sooner as the ball comes to rest. A ball's
// bounces are worked out from formulas one after the other, there are no simulation steps.
struct Bouncy : NoteFx {
    static constexpr double kG = 20;
    static constexpr int kBalls = 32;
    explicit Bouncy(RenderContext& c) : NoteFx(c) {}
    void reset() override { NoteFx::reset(); nb = 0; for (auto& a : autoN) a = 0; }
    long memory(const Ctx& x) const override { return (long)(life / speed * x.sr) + 1; }
    bool busy() const override { return nb > 0 || NoteFx::busy(); }
 protected:
    struct Ball { double t0 = 0, t = 0, v = 0, v0 = 1, g = kG, e = .8, vx = 0, vel = .8; int p = 60, k = 0; long at = 0; };   // t: seconds since the drop (at speed 1); at: when the next bounce plays
    Ball b[kBalls]; int nb = 0; double kv[128] = {}; int autoN[128] = {};
    double grav = 1, mass = 1, fric = .2, speed = 1, life = 8, vh = .5, vfade = .7, nlen = 120, rlen = 0, rdir = 0, range = 24, quant = 0, ivl = 0, prate = 4;
    int voices = 8, tonic = 0, seed = 1, walk = 0, mode = 0; uint16_t scale = 0; bool thru = false, sync = false;
    int harm[3] = {0, 0, 0}, nHarm = 0, prog[8] = {}, nProg = 0; double rows[4] = {0, 0, 0, 0}; int nRows = 0;

    void parse() override {
        grav = num("grav", 1, .05, 8); mass = num("mass", 1, .25, 4); fric = num("fric", 20, 0, 100) / 100; speed = num("speed", 1, .1, 8); life = num("life", 8, .2, 60);
        voices = whole("voices", 8, 1, kBalls); vh = num("vh", 50, 0, 100) / 100; vfade = num("vfade", 70, 0, 100) / 100; nlen = num("len", 120, 5, 5000); rlen = num("rlen", 0, 0, 100) / 100;
        rdir = num("rdir", 0, 0, 100) / 100; range = num("range", 24, 0, 127); seed = whole("seed", 1, 0, 100000);
        scale = scaleMask(text("scale", "chromatic")); tonic = whole("tonic", 0, 0, 11); quant = noteBeats(text("quant", "off")); thru = flag("thru");
        ivl = 0; if (flag("auto")) { ivl = noteBeats(text("ivl", "1/4")); if (!(ivl > 0)) ivl = 1; }
        rows[0] = noteBeats(text("sync", "off")); sync = rows[0] > 0; nRows = 1;
        if (sync) for (const char* k : {"r2", "r3", "r4"}) { const double r = noteBeats(text(k, "")); if (r > 0) rows[nRows++] = r; }
        const std::string m = text("bmode", "free"), w = text("walk", "off"), h = text("harm", "off");
        mode = m == "steady" ? 1 : m == "half" ? 2 : m == "third" ? 3 : m == "round" ? 4 : 0;
        walk = w == "up" ? 1 : w == "down" ? 2 : w == "updown" ? 3 : w == "skip" ? 4 : 0;
        auto H = [&](int n, int a, int y, int z) { nHarm = n; harm[0] = a; harm[1] = y; harm[2] = z; };
        if (h == "3") H(1, 2, 0, 0); else if (h == "5") H(1, 4, 0, 0); else if (h == "8") H(1, 7, 0, 0); else if (h == "power") H(2, 4, 7, 0); else if (h == "triad") H(2, 2, 4, 0); else if (h == "7th") H(3, 2, 4, 6); else H(0, 0, 0, 0);
        nProg = 0; for (int i = 0; i < 8; i++) { const char k[4] = {'p', 'g', (char)('0' + i), 0}; const int v = whole(k, 0, 0, 7); if (v >= 1) prog[nProg++] = v - 1; }
        const double pr = noteBeats(text("prate", "1 bar")); prate = pr > 0 ? pr : 4;
        if (nb > voices) { std::memmove(b, b + (nb - voices), sizeof(Ball) * (size_t)voices); nb = voices; }
    }
    int degree(int q, int steps) const {   // steps up the scale (no scale: the major one), keeping what q lies above its scale note
        if (!steps) return q;
        const uint16_t m = scale ? scale : 0xAB5; int sc[12], L = 0; for (int i = 0; i < 12; i++) if ((m >> i) & 1) sc[L++] = i;
        const int rel = q - tonic, oc = (int)std::floor(rel / 12.0), pc = rel - oc * 12; int i = 0; for (int k = 0; k < L; k++) if (sc[k] <= pc) i = k;
        const int j = i + steps, o2 = (int)std::floor((double)j / L);
        return tonic + (oc + o2) * 12 + sc[j - o2 * L] + pc - sc[i];
    }
    int walkStep(int k) const {
        static const int ud[12] = {0, 1, 2, 3, 2, 1, 0, -1, -2, -3, -2, -1}, sk[8] = {0, 2, 1, 3, 2, 4, 3, 5};
        return walk == 1 ? k : walk == 2 ? -k : walk == 3 ? ud[k % 12] : walk == 4 ? sk[k % 8] + k / 8 * 4 : 0;
    }
    void when(Ball& x, long now) const {   // the frame of the ball's next bounce
        double at = x.t0 + x.t / speed * c.sr;
        if (quant > 0) at = timeOf(std::round(beatAt((long)std::lround(at)) / quant) * quant);
        x.at = std::max(now, (long)std::lround(at));
    }
    void drop(long t, int k, double v, int j) {
        if (nb >= voices) { std::memmove(b, b + 1, sizeof(Ball) * (size_t)(nb - 1)); nb--; }
        NoteRnd R((uint32_t)seed, (uint32_t)k, tick(t));
        Ball x; x.t0 = (double)t; x.p = k; x.vel = v; x.e = std::max(.04, std::min(.975, 1 - fric / std::sqrt(mass))); x.g = kG * grav;
        const double h0 = std::max(.06, std::min(1.0, 1 - vh * (1 - v)));
        x.vx = (R.next() * 2 - 1) * rdir * 16 / mass;
        if (sync) {   // tied to the rhythm: the ball starts on the keys and gravity brings it down after exactly the chosen time
            if (mode) x.e = mode == 1 || mode == 4 ? (mode == 1 ? 1 : x.e) : mode == 2 ? .5 : 2.0 / 3;
            const double Ts = rows[j % nRows] / c.bpf / c.sr * speed, d0 = mode == 4 && x.e < .999 ? Ts * (1 - x.e) : Ts;
            x.g = 8 * h0 / (d0 * d0); x.t = 0; x.v = x.g * d0 / 2 / x.e;
        } else { x.v = std::sqrt(2 * x.g * h0); x.t = x.v / x.g; }
        x.v0 = x.v; if (x.t > life) return;
        b[nb] = x; when(b[nb], t); nb++;
    }
    void bounce(long t, Ball& x) {
        if (!(sync && thru && x.k == 0)) {
            const double w = range, u0 = x.p + x.vx * x.t - (x.p - w / 2); double u = std::fmod(u0, 2 * w); if (u < 0) u += 2 * w;
            const double pos = w > 0 ? x.p - w / 2 + (u > w ? 2 * w - u : u) : x.p;
            auto lim = [](int q) { return std::max(0, std::min(127, q)); };
            int q = lim(snapScale((int)std::floor(pos + .5), scale, tonic));
            if (walk) q = lim(degree(q, walkStep(x.k)));
            if (nProg) { const long long s = (long long)std::floor((beatAt(t) + 1e-4) / prate); q = lim(degree(q, prog[((s % nProg) + nProg) % nProg])); }
            NoteRnd R((uint32_t)seed * 31u + 5u, (uint32_t)x.p * 256u + (uint32_t)x.k, tick((long)x.t0));
            const long L = std::max(1L, ms(nlen * (1 + (R.next() * 2 - 1) * rlen * .9)));
            const double v = std::max(.02, std::min(1.0, x.vel * (1 - vfade * (1 - x.v / x.v0))));
            sound(t, q, v, L, -1);
            for (int i = 0; i < nHarm; i++) sound(t, degree(q, harm[i]), v * .82, L, -1);
        }
    }
    bool advance(Ball& x, long now) {   // on to the next bounce; false: the ball is at rest
        x.v *= x.e; const double dt = 2 * x.v / x.g; x.k++;
        if (dt < .03 || x.k >= 240) return false;
        x.t += dt; if (x.t > life) return false;
        when(x, now); return true;
    }
    void keyOn(long t, int k, double v, long len) override {
        kv[k] = v; autoN[k] = 1; if (thru) sound(t, k, v, len, k, 0, k); drop(t, k, v, 0);
    }
    long autoAt(int k) const { return onAt[k] + std::lround(autoN[k] * ivl / c.bpf); }
    long nextOwn() override {
        long t = kNever; for (int i = 0; i < nb; i++) t = std::min(t, b[i].at);
        if (ivl > 0 && nHeld) for (int k = 0; k < 128; k++) if (cnt[k] > 0) t = std::min(t, autoAt(k));
        return t;
    }
    void own(long t) override {
        if (ivl > 0 && nHeld) for (int k = 0; k < 128; k++) if (cnt[k] > 0 && autoAt(k) <= t) { const int j = autoN[k]++; drop(t, k, kv[k], j); return; }
        for (int i = 0; i < nb; i++) if (b[i].at <= t) {
            bounce(t, b[i]);
            if (!advance(b[i], t)) { std::memmove(b + i, b + i + 1, sizeof(Ball) * (size_t)(nb - 1 - i)); nb--; }
            return;
        }
    }
};

inline bool isNoteDevice(const std::string& t) {   // the list is also in model/scene.h (noteFxType)
    static const char* T[] = {"arp", "mutil", "bnotes", "ndelay", "nlen", "nlatch", "nstrum", "nquant", "nvel", "nfilt", "nmono", "nrand", "nrep", "nacc", "nharm", "nseq", "nbend", "nlfo", "ncan", "colny", "nmet", "nhab", "nffl", "nans"};
    for (auto* k : T) if (t == k) return true;
    return false;
}

}  // namespace midi
}  // namespace al
