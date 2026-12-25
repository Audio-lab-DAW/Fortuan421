// Punch Card ('pcard', 25 Dec 2026): a card of 16 columns and eight rows tells the tape head what to do. Each column is one
// note value; its holes add up.
//
//   Back 1, 2, 4   the head reads that many columns earlier, one to seven together
//   Reverse        it runs back from where the column begins: what was just heard comes backwards
//   Half speed     a tape at half speed, an octave down
//   Octave up      an octave up in the same time. With Half speed: half the time at the same pitch
//   Roll           the first part of the column again and again, 2 to 8 times
//   Silence        nothing; with Roll every second part
//   A column without a hole is the input itself, bit for bit.
//
//   In a row       the same holes side by side are one long hole (`row` = long): a tape that goes on running back or slow over
//                  all of them, a roll that keeps its part. Or every column begins by itself.
//   A move         ends exactly on the beat, so the hit there is whole: the new place comes in with the sound just before it.
//                  Where no hit is close the new place moves up to 6 ms to where the wave goes on best (tape_read.h).
//   Octave up      the memory read at double speed by a 32-tap sinc in slices of 15 to 40 ms; after each the head turns back to
//                  where the time is, at the place where the wave fits. No slice runs through a hit: the head waits before it
//                  and starts on it, so a drum is heard once and in time.
//                  Where no place fits, in a chord of many tones, octave_up.h takes over between the hits.
//   Late           not at all, but for a card with an Octave up on the sound that plays now (no Back, not backwards): it needs
//                  what comes next, 65 ms, which is reported. `mode` = live: never late, that octave comes some 25 ms behind.
//   Only on hits   Reverse works only where the column it would play has a peak over `hit` dB.
//   By chance      `skip` leaves out single holes, by the song's place and `seed`: an export is what was heard.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "../../dsp/al_halfband.h"
#include "../../dsp/al_smooth.h"
#include "device.h"
#include "octave_up.h"
#include "tape_read.h"

namespace al {
namespace pcard {

constexpr int kCols = 16;
enum Hole { Back1 = 1, Back2 = 2, Back4 = 4, Reverse = 8, Half = 16, Up = 32, Roll = 64, Mute = 128 };
inline double chance(uint32_t a, uint32_t b, uint32_t c) {   // 0 to 1 for a place
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return (h >> 8) * (1.0 / 16777216);
}

// How a tape runs while it is reversed: the share of the way at x (0 to 1) and the speed there. All of them take the same time.
inline double way(int curve, double x) { return curve == 1 ? x * (.25 + .75 * x) : curve == 2 ? x * (1.75 - .75 * x) : curve == 3 ? x - .8 / (2 * M_PI) * std::sin(2 * M_PI * x) : x; }
inline double pace(int curve, double x) { return curve == 1 ? .25 + 1.5 * x : curve == 2 ? 1.75 - 1.5 * x : curve == 3 ? 1 - .8 * std::cos(2 * M_PI * x) : 1; }

struct PunchCard : Processor {
    RenderContext& c; double sr;
    tape::Ring mem; tape::Hits hits; long long now = 0;      // now: frames written, the newest one's number
    struct Edge { double at = -1; float peak = 0; } edge[64]; int edges = 0; long long inCol = INT64_MIN;   // where the last columns began on the tape
    struct Head {                                            // one way to read the tape
        enum Kind { Live, Tape, Octave, None } kind = Live;
        double src = 0, u = 0, rate = 1, span = 0; int curve = 0;   // at the column's beginning (u = 0) it stands at src
        double pos = 0, old = 0, x = 1, dx = 1, like = 0, turn = 0, floor = -1, hit = -1; bool onHit = false; int look = 0;
        long long t0 = 0; int slot = 0, rest = 0; bool spec = false, want = false; double sp = 0, stop = -1;   // Octave for chords: which of the two windows' sums, how much of it
          // Octave: the slice, and the one before it
        double place(double v) const { if (!curve || span <= 0) return src + rate * v; if (v < 0) return src + rate * pace(curve, 0) * v; const double k = std::floor(v / span); return src + rate * span * (k + way(curve, v / span - k)); }
        double speed(double v) const { if (!curve || span <= 0) return rate; if (v < 0) return rate * pace(curve, 0); const double k = v / span; return rate * pace(curve, k - std::floor(k)); }
    } a, b;                                                  // a goes out while b comes in
    double x = 1, dx = 1, like = 0, hold = 0; tape::OctaveUp oct[2];
    dsp::Smoother mix, tear; dsp::Os24 os[2]; double loud = 0; bool dirty = false;
    int card[kCols], rolls = 4, curve = 0, holes = 0; double step = .5, slack = .005, skip = 0, least = 0; uint32_t seed = 1; bool longRow = true, live = false, first = true;
    double next = -1e300, lastBeat = -1e300, begun = -1, jumpTo = 0; long long jumpAt = -1; int wasBits = -1; long long wasCol = INT64_MIN;   // begun: where the run of equal columns began on the tape
    static constexpr float kHit = 8; static constexpr double kFade = .005, kFit = .006;

    explicit PunchCard(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        mem.make(19.6 * sr); hits.make(mem, sr); mix.setTime(12, sr); tear.setTime(20, sr); for (auto& o : oct) o.make(sr); for (int& q : card) q = 0;
        dsp::FracKernel::get(); dsp::sincBank();
    }
    int A = 0, wantA = 0; double duck = 1;                   // how late it is, and what it shall be: changed while it is quiet for a moment
    int lookAhead() const override {                         // only an octave up on the sound that plays now needs the future
        const JValue& q = p.at("card"); if (p.is("mode", "live") || q.t != JValue::Array) return 0;
        for (auto& v : q.a) { const int h = (int)tape::clamp(v.num(0), 0, 255); if (h & Up && !(h & (7 | Reverse))) return oct[0].N + 64; }
        return 0;
    }
    double bpm() const { return double(c.bpm) > 1 ? double(c.bpm) : 120; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return std::min(20.0, 24 * step * 60 / bpm()); }
    void read() {
        auto num = [&](const char* k, double d) { const double v = p.nnNum(k, d); return std::isfinite(v) ? v : d; };
        const JValue& q = p.at("card"); bool other = false; holes = 0;
        for (int i = 0; i < kCols; i++) { const double v = q.t == JValue::Array && i < (int)q.a.size() ? q.a[(size_t)i].num(0) : 0; const int h = std::isfinite(v) ? (int)tape::clamp(v, 0, 255) : 0; other |= h != card[i]; card[i] = h; holes |= h; }
        const std::string s = p.orStr("step", "1/8"); const double st = s == "1/16" ? .25 : s == "1/4" ? 1 : s == "1/8T" ? 1.0 / 3 : .5;
        const int r = (int)tape::clamp(std::atof(p.orStr("roll", "4").c_str()), 2, 8), cv = p.is("curve", "up") ? 1 : p.is("curve", "down") ? 2 : p.is("curve", "pull") ? 3 : 0;
        const bool lr = !p.is("row", "each"), lv = p.is("mode", "live");
        if (other || st != step || r != rolls || cv != curve || lr != longRow || lv != live) { next = -1e300; wasBits = -1; if (st != step) inCol = INT64_MIN; }
        wantA = lookAhead();
        step = st; rolls = r; curve = cv; longRow = lr; live = lv;
        slack = tape::clamp(num("slack", 5), 1, 30) * .001; skip = tape::clamp(num("skip", 0) / 100, 0, 1); seed = (uint32_t)std::lround(tape::clamp(num("seed", 1), 1, 99));
        const double h = tape::clamp(num("hit", -60), -60, 0); least = h <= -59.9 ? 0 : std::pow(10, h / 20);
        mix.set(tape::clamp(num("mix", 100) / 100, 0, 1)); tear.set(tape::clamp(num("tears", 0) / 100, 0, 1));
        if (first) { mix.snap(mix.target); tear.snap(tear.target); A = wantA; }
    }
    void set(const JValue& np) override { Processor::set(np); read(); }

    // the holes that work in a column of the song
    int holesAt(long long col) const {
        int h = card[((col % kCols) + kCols) % kCols]; if (skip > 0) for (int r = 0; r < 8; r++) if (h >> r & 1 && chance(seed, (uint32_t)col, (uint32_t)r) < skip) h &= ~(1 << r);
        return h;
    }
    // the column that began `n` before the one beginning at `at` on the tape; its peak
    double before(double at, int n, double len, float* peak = nullptr) const {
        if (!n) return at;
        int k = edges - 1; while (k >= 0 && k > edges - 60 && edge[k & 63].at > at - len * .5) k--;
        k -= n - 1; if (k < 0 || k <= edges - 60) { if (peak) *peak = 0; return at - n * len; }
        if (peak) *peak = edge[k & 63].peak;
        return edge[k & 63].at;
    }
    double mono(double q) const { const double f = std::floor(q), t = q - f; const unsigned i = (unsigned)(long long)f & (unsigned)mem.mask, j = (i + 1) & (unsigned)mem.mask; return (mem.l[i] + mem.r[i]) * (1 - t) + (mem.l[j] + mem.r[j]) * t; }
    // how alike two reads are over `len` frames: from p at speed v, from q at speed w. What is not on the tape yet cannot be
    // compared: then it is the time just before
    double fit(double p0, double v, double q0, double w, double len) const {
        double xy = 0, xx = 1e-12, yy = 1e-12; const double s = len / 72, end = now - 2;
        const double t = std::max({0.0, v > 0 ? (p0 + v * len - end) / v : 0, w > 0 ? (q0 + w * len - end) / w : 0}); p0 -= v * t; q0 -= w * t;
        for (int i = 0; i < 72; i++) { const double s0 = mono(p0 + v * s * i), s1 = mono(q0 + w * s * i); xy += s0 * s1; xx += s0 * s0; yy += s1 * s1; }
        return xy / std::sqrt(xx * yy);
    }
    double best(double p0, double v, double q0, double w, double len, double from, double to, double& how) const {   // the shift of q0 that fits best
        double at = tape::clamp(0, from, to), most = fit(p0, v, q0 + at, w, len); const double edge0 = std::max(-from, to) + 1, s = 6 * sr / 48000;
        for (double d = from; d <= to; d += s) { const double f = fit(p0, v, q0 + d, w, len) - .03 * (d / edge0) * (d / edge0); if (f > most) { most = f; at = d; } }   // of two that fit alike the closer one
        how = fit(p0, v, q0 + at, w, len);
        for (double k = s / 2; k >= .9; k /= 2) for (double d : {at - k, at + k}) if (d >= from && d <= to) { const double f = fit(p0, v, q0 + d, w, len); if (f > how) { how = f; at = d; } }
        // and between two frames: the top of the curve through the best and its neighbours
        if (at - 1 >= from && at + 1 <= to) { const double f0 = fit(p0, v, q0 + at - 1, w, len), f2 = fit(p0, v, q0 + at + 1, w, len), d = f0 - 2 * how + f2; if (d < -1e-12) at += tape::clamp(.5 * (f0 - f2) / d, -.5, .5); }
        return at;
    }

    // ---- Octave up: the slices
    static constexpr double kPre = .0015, kQuick = .002;     // seconds: what is played before a hit; the splice where a hit is close
    double ahead(double I, double dir) const { return dir < 0 ? .04 * sr : tape::clamp(now - I - .010 * sr, .008 * sr, .04 * sr); }   // how far the head may run ahead of the time: a hit that comes in must be seen before it is there
    void plan(Head& h) const {                               // how long the slice that begins now may be
        const double I = h.place(h.u), r = std::fabs(h.speed(h.u)), dir = h.rate < 0 ? -1 : 1;
        h.turn = std::max(kFade * sr * 1.2, (ahead(I, dir) - (h.pos - I) * dir) / std::max(.1, r)); h.onHit = false; h.hit = -1; watch(h);
    }
    void watch(Head& h) const {                              // a hit on the way: the slice ends before it, and the next one starts on it
        h.look = (int)(.002 * sr); if (h.rate < 0 || h.onHit) return;
        const double I = h.place(h.u), r = h.rate, V = 2 * r, from = std::max(I + .002 * sr, h.floor), to = std::max(h.pos + V * (h.turn + kFade * sr), I + r * h.turn);
        const long long H = hits.in(mem, now, (long long)from, (long long)std::min(to, (double)now), kHit); if (H < 0 || H < from) return;
        const double t2 = (H - I) / r - kPre * sr, t1 = std::max(0.0, (H - kPre * sr - V * kQuick * sr - h.pos) / V); h.hit = H;
        if (t2 <= std::min(h.turn, std::max(t1, kQuick * sr))) { h.turn = t2; h.onHit = true; h.floor = H; } else h.turn = std::min(h.turn, t1);
    }
    void slice(Head& h) const {                              // the head turns back
        const double I = h.place(h.u), s = h.speed(h.u), V = 2 * s, dir = h.rate < 0 ? -1 : 1, q = kQuick * sr;
        h.old = h.pos; h.x = 0;
        if (h.onHit) { h.pos = h.floor - kPre * sr * V; h.dx = 1 / (kPre * sr); h.like = 0; h.floor += .003 * sr; plan(h); return; }
        double lo = -.012 * sr, hi = .012 * sr; const bool soon = h.hit >= 0;
        if (dir > 0) {
            hi = std::min({hi, ahead(I, dir) - 1.3 * kFade * sr * s, h.pos - .005 * sr - I}); lo = std::max(lo, h.floor - I);
            if (soon) { hi = std::min(hi, h.hit - kPre * sr - V * 3 * q - I); if (lo > hi) lo = std::max(hi - .004 * sr, h.floor - I); }
        } else lo = std::max(lo, h.pos + .005 * sr - I);
        if (lo > hi) lo = hi = dir > 0 ? std::min(lo, h.pos - I) : hi;
        const double d = best(h.pos, V, I, V, .009 * sr, lo, hi, h.like);
        h.want = h.like > .45 && h.like < (h.want ? .97 : .93);   // many tones: no place fits all of them. Noise is left to the slices
        h.pos = I + d; h.dx = 1 / (soon ? q : kFade * sr); plan(h);
    }
    void get(Head& h, double& l, double& r) {
        if (h.kind == Head::None) { l = r = 0; return; }
        if (h.kind == Head::Tape) { const double q = h.place(h.u), f = std::floor(q); mem.readAt((unsigned)(long long)f, q - f, h.speed(h.u), l, r); h.u += 1; return; }
        if (h.turn <= 0 && h.x >= 1) slice(h); else if (--h.look <= 0) watch(h);
        const double V = 2 * h.speed(h.u); double f = std::floor(h.pos); mem.readAt((unsigned)(long long)f, h.pos - f, V, l, r); h.pos += V;
        if (h.x < 1) {
            double g0, g1, l0, r0; h.x = std::min(1.0, h.x + h.dx); tape::spliceGains(h.x, h.like, g0, g1);
            f = std::floor(h.old); mem.readAt((unsigned)(long long)f, h.old - f, V, l0, r0); h.old += V; l = l * g1 + l0 * g0; r = r * g1 + r0 * g0;
        }
        if (h.spec) chord(h, l, r);
        h.u += 1; h.turn -= 1;
    }
    void chord(Head& h, double& l, double& r) {
        tape::OctaveUp& o = oct[h.slot]; const long long t = h.t0 + (long long)h.u;
        if (o.next <= t + o.N / 2 && --h.rest <= 0) {        // the next window, cut off where a hit is
            const long long c0 = (long long)std::lround(h.place((double)(o.next - h.t0))), half = o.N / 2; const int dir = h.rate < 0 ? -1 : 1; long long from = 0, to = now - 1; const long long pre = (long long)(.0007 * sr);
            if (c0 < now) {
                const long long a = hits.in(mem, now, std::max<long long>(0, c0 - half), c0, kHit), e = hits.in(mem, now, c0 + 1, std::min(now, c0 + half), kHit);
                if (a >= 0) from = a - pre;
                if (e >= 0) { to = std::min(to, e - pre); h.stop = (double)e; }
                if (std::min(to, c0 + half) - std::max(from, c0 - half) > half / 2 && c0 > from && c0 < to) o.frame(mem, c0, dir, from, to, o.next);
            }
            o.next += o.H; h.rest = 48;
        }
        const double here = h.place(h.u); const bool soon = h.rate > 0 && h.stop > here && h.stop - here < .012 * sr;
        const double to = h.want && !soon && o.sure(t) > (h.sp > 0 ? .5 : .75) ? 1 : 0, st = 1 / (.008 * sr);
        if (h.sp != to) h.sp = to > h.sp ? std::min(1.0, h.sp + st) : std::max(0.0, h.sp - st);
        if (h.sp <= 0) return;
        double a, b0, g0, g1; o.get(t, a, b0); tape::spliceGains(h.sp, 0, g0, g1); l = l * g0 + a * g1; r = r * g0 + b0 * g1;
    }

    // the head for part k of column col, which begins `ahead` frames from the frame heard now (`out`)
    void move(long long col, int k, double ahead, double out, double len) {
        const double E = std::round(out + ahead); int bits = holesAt(col); float peak = 0;
        const int back = bits & 7;
        if (bits & Reverse && least > 0) { before(E, back + 1, len, &peak); if (peak < least) bits &= ~Reverse; }
        const bool on = longRow && bits == wasBits && col == wasCol + 1 && ((col % kCols) + kCols) % kCols != 0;
        const bool more = k == 0 && on; if (k == 0 && !more) begun = E;
        wasBits = bits; wasCol = col;
        if (more && !(bits & Roll) && ((b.kind == Head::Live && !bits) || b.kind == Head::None || (b.kind != Head::Live && out - b.place(b.u) < mem.most() - 9 * len && b.place(b.u) > 64))) return;
        if (more && !(bits & Roll)) begun = E;
        Head n; n.u = std::round(out) - E;
        const bool gap = bits & Mute && (!(bits & Roll) || k & 1);
        if (gap) n.kind = Head::None;
        else if (bits & (Reverse | Half | Up) || back || (bits & Roll && (k > 0 || more))) {
            n.kind = bits & Up ? Head::Octave : Head::Tape; n.rate = (bits & Half ? .5 : 1) * (bits & Reverse ? -1 : 1);
            n.src = before(begun, back, len); n.span = bits & Roll ? len / rolls : len; n.curve = bits & Reverse ? curve : 0;
        }
        const bool turns = n.rate < 0 && (n.kind == Head::Tape || n.kind == Head::Octave);   // the tape turns round on the beat, not before it
        const double pre = std::max(0.0, -n.u); double fade = std::max(8.0, pre); like = n.kind == Head::None || b.kind == Head::None ? 0 : -2;
        if (turns && n.u < 0) n.u = 0;
        if (n.kind == Head::Tape || n.kind == Head::Octave) {
            const double q = n.place(n.u), most = now + (turns ? pre : 0) - (n.kind == Head::Tape && std::fabs(n.rate) == 1 && !n.curve ? 0 : 20); if (q > most) n.src -= std::ceil(q - most);      // nothing is read before it is there
            if (std::min(n.src, n.rate < 0 ? n.src - n.span : n.src) < -.25 * n.span || out - n.src > mem.most() - 2 * len) n = Head();   // the tape has nothing there yet
        }
        const double v = b.kind == Head::Live ? 1 : b.kind == Head::None ? 0 : b.speed(b.u) * (b.kind == Head::Octave ? 2 : 1), p0 = (b.kind == Head::Live ? out : b.kind == Head::Octave ? b.pos : b.place(b.u)) + (turns ? pre * v : 0);
        if (n.kind == Head::Tape || n.kind == Head::Octave) {
            auto hit = [&](double at) { return hits.in(mem, now, (long long)(at - .004 * sr), (long long)(at + .010 * sr)) >= 0; };
            const bool whole = n.rate > 0 ? hit(n.src) : hit(n.src - n.span);
            if (!whole && b.kind != Head::None) {
                fade = std::max(fade, .008 * sr); const double q = n.place(n.u), room = std::min(kFit * sr, now - 20 - q), over = std::min(fade, .012 * sr), w = n.speed(n.u) * (n.kind == Head::Octave ? 2 : 1);
                if (!turns || (p0 + v * over < now && q < now)) { const double d = best(p0, v, q, w, over, -kFit * sr, std::max(0.0, room), like); n.src += std::fabs(w) == 1 ? std::round(d) : d; } else like = 0;
            }
            if (n.kind == Head::Octave) {
                if (n.rate > 0) { const double room = now - n.place(n.u), need = .02 * sr; if (room < need) n.src -= std::ceil(need - room); }
                if (std::fabs(n.rate) == 1 && !n.curve) { n.src = std::round(n.src); n.spec = true; n.slot = b.slot ^ 1; n.t0 = (long long)E; oct[n.slot].start(n.t0 + (long long)n.u); }
                n.pos = n.place(n.u); n.floor = n.pos; plan(n);
            }
        }
        if (n.kind == Head::Live && b.kind == Head::Live) { like = 1; return; }
        if (like < -1) like = turns && p0 + v * fade >= now ? 0 : fit(p0, v, n.kind == Head::Live ? out : n.place(n.u), n.kind == Head::Live ? 1 : n.speed(n.u) * (n.kind == Head::Octave ? 2 : 1), fade);
        a = b; b = n; x = 0; hold = turns ? pre : 0; dx = 1 / std::min(fade, .8 * (bits & Roll ? len / rolls : len));
    }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (first) { read(); first = false; }
        const double bpf = bpm() / 60 / sr, at = double(c.beat0) + (winStart + winOff) * bpf;
        const double colLen = step / bpf, avg = 1 - std::exp(-1 / (.4 * sr)), rise = 1 - std::exp(-1 / (.005 * sr)); const int osn = p.is("_sq", "eco") || p.is("_sq", "classic") ? 2 : 4;
        if (std::fabs(at - lastBeat) > .02) { jumpAt = now + A; jumpTo = at; inCol = INT64_MIN; if (lastBeat < -1e299) jumpAt = now; heard = lastBeat < -1e299 ? at - A * bpf : heard; }   // the song went elsewhere: what is heard follows when it comes out
        lastBeat = at + n * bpf;
        for (int i = 0; i < n; i++) {
            const float il = L[i], ir = R[i]; mem.push(il, ir); now++; hits.push(il, ir, now);
            const double in = at + i * bpf; const long long ic = (long long)std::floor(in / step + 1e-7);
            if (ic != inCol) { inCol = ic; Edge& e = edge[edges & 63]; e.at = (double)now; e.peak = 0; edges++; }
            { Edge& e = edge[(edges - 1) & 63]; const float v = std::max(std::fabs(il), std::fabs(ir)); if (v > e.peak) e.peak = v; loud += (v > loud ? rise : avg) * (v - loud); }
            if (jumpAt >= 0 && now > jumpAt) { heard = jumpTo + (now - 1 - jumpAt) * bpf; jumpAt = -1; next = -1e300; wasBits = -1; } else if (jumpAt < 0) heard = in - A * bpf; else heard += bpf;
            if (A != wantA) { duck -= 1 / (.004 * sr); if (duck <= 0) { duck = 0; A = wantA; next = -1e300; wasBits = -1; x = 1; b = Head(); } } else if (duck < 1) duck = std::min(1.0, duck + 1 / (.004 * sr));
            const double out = (double)(now - A);
            if (x >= 1) {
                if (next < -1e299 || next - heard > step * 1.5) {                // from the middle: where is the head now?
                    const long long col = (long long)std::floor(heard / step + 1e-7); const bool r = holesAt(col) & Roll; const int k = r ? std::min(rolls - 1, (int)std::floor((heard / step - col) * rolls + 1e-6)) : 0;
                    if (k > 0) begun = std::round(out - (heard - col * step) / bpf);
                    move(col, k, ((r ? col + (double)k / rolls : (double)col) * step - heard) / bpf, out, colLen); after(col, k);
                } else {
                    const double part = (wasBits & Roll ? colLen / rolls : colLen), pre = std::round(std::min(slack * sr, .4 * std::min(part, colLen / (holes & Roll ? rolls : 1))));
                    if (heard + pre * bpf >= next - 1e-9) { const long long col = nextCol; const int k = nextPart; move(col, k, (next - heard) / bpf, out, colLen); after(col, k); }
                }
            }
            const float dl = mem.backL(A), dr = mem.backR(A);
            double wl = 0, wr = 0, lg = 0, l = 0, r = 0;
            if (hold > 0) { hold -= 1; if (a.kind == Head::Live) lg = 1; else get(a, wl, wr); }
            else if (x < 1) {
                double g0, g1; x = std::min(1.0, x + dx); tape::spliceGains(x, like, g0, g1);
                if (a.kind == Head::Live) lg += g0; else { get(a, l, r); wl += g0 * l; wr += g0 * r; }
                if (b.kind == Head::Live) lg += g1; else { get(b, l, r); wl += g1 * l; wr += g1 * r; }
            } else if (b.kind == Head::Live) lg = 1; else get(b, wl, wr);
            const double t = tear.tick(), m = mix.tick();
            if (t > 0) {                                                          // torn: a soft edge that gets hard, at the level it came with
                const double top = std::max(loud, .004), k = 1 + 9 * t * t + 2 * t, back = 1.16 * top / std::pow(k, .27), s0 = std::min(1.0, t * 6), on = s0 * s0 * (3 - 2 * s0); double* W[2] = {&wl, &wr}; dirty = true;
                for (int q = 0; q < 2; q++) { double o[4]; const double v = *W[q]; os[q].up(osn, v, o); for (int j = 0; j < osn; j++) o[j] = std::tanh(o[j] * k / top) * back; *W[q] = v + on * (os[q].down(osn, o) - v); }
            } else if (dirty) { dirty = false; os[0].reset(); os[1].reset(); }
            if (m <= 0 || (lg == 1 && t <= 0)) { oL[i] = dl; oR[i] = dr; lg = 1; }
            else { const double dry = lg + (1 - lg) * (m <= .5 ? 1 : 2 - 2 * m), wet = m <= .5 ? 2 * m : 1; oL[i] = (float)(dl * dry + wl * wet); oR[i] = (float)(dr * dry + wr * wet); }
            if (duck < 1) { const float g = (float)(duck * duck * (3 - 2 * duck)); oL[i] *= g; oR[i] *= g; }
            const float pk = (float)std::max(std::fabs(wl), std::fabs(wr)); if (pk > peakW) peakW = pk;
        }
        if ((w0 += n) >= 512) { w0 = 0; drSeq++; shown = peakW; peakW = 0; }
    }
    void after(long long col, int k) {                       // what comes next
        if (wasBits & Roll && k + 1 < rolls) { nextCol = col; nextPart = k + 1; next = (col + (double)nextPart / rolls) * step; } else { nextCol = col + 1; nextPart = 0; next = (col + 1) * step; }
    }
    double heard = 0; long long nextCol = 0; int nextPart = 0, w0 = 0; float peakW = 0, shown = 0;
    // the display report: the place on the card in columns, the holes that work there, how many columns back the head reads, its
    // speed (minus: backwards), how loud the worked sound is, the input's level
    uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override {
        seq = drSeq; const double col = heard / step; o[0] = (float)(col - kCols * std::floor(col / kCols)); o[1] = (float)std::max(0, wasBits);
        const double len = step * 60 / bpm() * sr; o[2] = b.kind == Head::Tape || b.kind == Head::Octave ? (float)((now - A - b.place(b.u)) / len) : 0.f;
        o[3] = b.kind == Head::None ? 0.f : b.kind == Head::Live ? 1.f : (float)b.speed(b.u); o[4] = shown; o[5] = (float)loud; return 6;
    }
    void flushTiny() override { if (loud < 1e-25) loud = 0; os[0].flushAll(); os[1].flushAll(); }
};

}  // namespace pcard
}  // namespace al
