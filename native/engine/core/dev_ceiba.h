// Ceiba ('ceiba'): a tree that rings when sound runs through it (25 Dec 2026). Built only in 421Thalamus.
//
// Every branch (up to 63, ceiba_tree.h) is a small wooden body of four tones (ring_bank.h): the note swings in two directions a
// little apart in pitch (Sway: they beat slowly and stand a little left and right of each other) and two hard upper tones, between
// a tuned wooden bar (1 : 3.98 : 9.7) and a free metal tube (1 : 2.756 : 5.404), by Wood. The ring time falls with the pitch as
// it does in the material: soft wood keeps the number of swings (time ~ 1 / f), glass and metal keep the time.
//   in -> rises level by level (Rise: each level hears the sound a little later) -> the branches -> their level -> wet
// The wet sound is not late: settings are worked out every 32 frames from what was heard so far, the sound goes straight through.
// Level. Each tone takes in what gives it the same power whatever its ring time (white noise in, the same noise out). Over it, for
// each branch: a slow evening out of what the input lacks (at most +-9 dB, so the crown does not thin out over a bass), and a
// hold on its own level read from the tone itself (|z|, ring_bank.h), so a held note right on a branch cannot run away and nothing
// is bent. The same hold on the sum of all of them. No clipping stage: there is nothing to fold back.
// Notes: the trunk's note and Reach octaves up, of the notes the song allows now (song_notes.h). When the chord changes, the old
// branches ring out by themselves (at most Let go seconds) and new ones take the sound: no tone slides.
// Season (0 spring .. 3 winter): in spring the tree sprouts while sound comes in, in autumn branches fall silent for a bar at a
// time, winter is short and hard. Leaves: while the crown rings its twigs knock on each other, new small hits in key, fewer and
// softer until it is still. Both draw their chances from the song's beat, so an export is the same as what was heard.
// Display report (drRead): a number per branch, its level; below 0: it is not there now (fallen, not grown yet, cut); [63] the input.
// Real-time rules: all memory in the object; settings read when a message arrived (pv); no allocation, lock or file in process().
#pragma once
#include <cmath>
#include <cstring>
#include "../../dsp/al_dsp_base.h"
#include "ceiba_tree.h"
#include "device.h"
#include "ring_bank.h"
#include "song_notes.h"

namespace al {
namespace ceiba {

inline double lim(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double numOf(const Params& p, const char* k, double d, double a, double b) { const double v = p.num(k); return std::isfinite(v) ? lim(v, a, b) : d; }

struct Ceiba : Processor {
    static constexpr int kStep = 32, kLine = 1 << 18;   // settings glide from step to step; 1.36 s at 192 kHz
    RenderContext& ctx; const double sr;
    // settings; the seven that shape the tones glide (15 ms) before the tones are tuned by them, so a jump is no click
    enum { Ring_, Wood_, Sway_, Crown_, Spread_, Season_, Count_, kGlide };
    double at[kGlide] = {}, goTo[kGlide] = {};
    double trunk = 33, reach = 4.5, rise = 0, leaves = 0, letGo = 1.2, mix = .5, out = 1;
    bool cut[kMax] = {};
    Season S{};
    SongNotes key; int notes = 4095;
    // one branch: two bodies, so that the old note can ring out while the new one takes the sound
    struct Body {
        ringb::Group g;
        double in[4][2] = {}, amp[4][2] = {};   // each tone's share of what comes in (left, right) and its level left and right
        double join = 0;                        // 0..1: how far it takes the sound in
        double even = 1, hold = 1;              // its level: slowly evened out, and held when it runs away
    };
    struct Branch { Body b[2]; int on = 0, note = -1; double slow = 0, open = 0, quit = 1; };
    Branch B[kMax];
    std::vector<float> lineL, lineR; int w = 0;
    struct Rise { int from = 0, to = 0; double x0 = 1, x = 1; } up[kLevels];   // how late a level hears the sound; it fades from one time to the next
    // a ringing tone lets everything below its pitch through a little, and 63 of them together a lot of it: each level is
    // heard without what lies under its lowest branch (12 dB an octave, from two thirds of its pitch)
    struct Under { double g = 0, by = 0, goal = 0; double a[2] = {}, b[2] = {}; } low[kLevels];
    double wind = 0;   // how strongly the crown swings, from what came in: it goes on for a second
    double inL[kLevels][kStep], inR[kLevels][kStep], wL[kStep], wR[kStep];
    int pos = 0; bool first = true, stale = true; int lastPv = -1;
    double busG = 1, busTo = 1, held = 1, matchAt = 1, eIn = 0, eWet = 0, pIn = 0, pWet = 0, mixAt = 0, dryAt = -1, outAt = 1;
    double grown = 0, peak = 0, seenIn = 0; long long step64 = -1;
    float rep[64] = {}; uint32_t reps = 0; int repAt = 0; double repIn = 0;
    static constexpr double kLoud = .115;

    explicit Ceiba(RenderContext& c) : ctx(c), sr(c.sampleRate), lineL((size_t)kLine), lineR((size_t)kLine) {}

    void apply() {
        const double to[kGlide] = {numOf(p, "ring", 3.5, .05, 30), numOf(p, "wood", 35, 0, 100) / 100, numOf(p, "sway", 35, 0, 100) / 100, numOf(p, "crown", 0, -100, 100) / 100,
                                   numOf(p, "spread", 70, 0, 100) / 100, numOf(p, "season", 1, 0, 3), numOf(p, "count", 31, 1, kMax)};
        for (int i = 0; i < kGlide; i++) { goTo[i] = to[i]; if (first) at[i] = to[i]; }
        S = season(at[Season_]);
        trunk = numOf(p, "trunk", 33, 12, 96); reach = numOf(p, "reach", 4.5, .5, 7); rise = numOf(p, "rise", 0, 0, 250) * .001; leaves = numOf(p, "leaves", 0, 0, 100) / 100;
        letGo = numOf(p, "letgo", 1.2, .05, 10); mix = numOf(p, "mix", 45, 0, 100) / 100; out = std::pow(10, numOf(p, "out", 0, -24, 24) / 20);
        key.read(p);
        for (bool& c : cut) c = false;
        const JValue& cl = p.at("cut");
        if (cl.t == JValue::Array) for (const JValue& v : cl.a) { const double q = Params::toNumber(v); if (q >= 0 && q < kMax) cut[(int)q] = true; }
        stale = true;
    }
    void ready() override { apply(); lastPv = pv; }

    // the four tones of a branch at a note; ringsOut: it only fades from here, within Let go
    void tune(int i, Body& b, int note, bool ringsOut) {
        const double hz = 440 * std::exp2((note - 69) / 12.), m = at[Wood_], hard = S.hard, spread = at[Spread_], sway = at[Sway_];
        const double two = 3.98 + (2.756 - 3.98) * m, three = 9.7 + (5.404 - 9.7) * m;
        const double ct = sway * (1.2 + 7 * chance((unsigned)i, 11)) * (i & 1 ? 1 : -1) * std::min(1.0, 330 / hz + .25);   // cents between the two swings: the beating stays slow up in the crown
        const double f[4] = {hz * std::exp2(-ct / 2400), hz * std::exp2(ct / 2400), hz * two, hz * three};
        const double amp[4] = {.72, .72, .16 + .42 * m + .3 * hard, .05 + .3 * m + .35 * hard};
        const double fall = 1.05 - .85 * m, thick = std::pow(.86, levelOf(i)), place = side(i) * spread, wide = .32 * sway * spread;
        for (int k = 0; k < 4; k++) {
            double t = at[Ring_] * S.ring * std::pow(110 / std::max(80.0, f[k]), fall) * (k == 0 ? 1.07 : k == 1 ? .94 : k == 2 ? .7 : .5);
            t = 1 / (1 / t + f[k] * f[k] * (1.4 - 1.2 * m) * 1e-7);    // what the air and the bark take from the top
            if (ringsOut) t = std::min(t, letGo);
            const bool there = b.g.set(k, f[k], t, sr);
            if (ringsOut) continue;   // it goes on taking what it took, and stands where it stood
            const double r2 = b.g.c1[k] * b.g.c1[k] + b.g.s1[k] * b.g.s1[k], take = there ? std::sqrt(std::max(0.0, 1 - r2) * 48000 / sr) : 0;   // noise in, the same power out, at every rate
            const double x = lim(place + (k == 0 ? -wide : k == 1 ? wide : 0), -1, 1), q = (x + 1) * .25 * dsp::kPi;
            b.in[k][0] = take * (1 - .8 * x) * .5; b.in[k][1] = take * (1 + .8 * x) * .5;
            // music has less and less of it towards the top: +3 dB an octave stands level, Crown turns that by 4.5 either way
            const double tilt = std::exp2(lim(std::log2(f[k] / 220), -3, 5.5) * (3 + 4.5 * at[Crown_]) / 6.0206), a = there ? amp[k] * thick * tilt * 1.4142 : 0;
            b.amp[k][0] = a * std::cos(q); b.amp[k][1] = a * std::sin(q);
        }
    }
    static constexpr double kKnock = 5;
    static double tapped(const Body& y) { return std::max(.2, y.amp[0][0] + y.amp[0][1]); }   // a twig that is loud by its Crown is tapped softer
    static double ease(double t) { return t * t * (3 - 2 * t); }

    // one step: where every setting stands at its end
    void step(double beat, bool rolling) {
        const double bs = kStep / sr;
        // ---- what was heard since the last step
        // the tree as a whole is as loud as what runs through it, slowly (2.5 s, at most +-12 dB, only while something comes in):
        // a chord it has no branch for is not lost, one that hits its branches does not shout; hits and falls stay as they are
        if (pIn > 1e-9 * kStep && pIn > .02 * eIn) { const double c = 1 - std::exp(-bs / 2.5); eIn += (pIn - eIn) * c; eWet += (pWet * held * held - eWet) * c; }
        const double match = eIn > 0 && eWet > 0 ? lim(std::pow((eIn + 1e-7) / (eWet * kLoud * kLoud + 1e-7), .35), .25, 4) : 1;
        matchAt += (match - matchAt) * (1 - std::exp(-bs / .4));
        seenIn = std::max(peak, seenIn * std::exp(-bs / .25)); repIn = std::max(repIn, peak);
        const double blown = std::sqrt(pIn / (2 * kStep)); pIn = pWet = peak = 0;
        // ---- the settings that glide
        const double gc = 1 - std::exp(-bs / .015); bool moves = false;
        for (int i = 0; i < kGlide; i++) { const double d = goTo[i] - at[i]; if (d == 0) continue; moves = true; at[i] = std::fabs(d) < 1e-4 * (std::fabs(goTo[i]) + .01) ? goTo[i] : at[i] + d * gc; }
        if (moves) { S = season(at[Season_]); stale = true; }
        if (rolling || first || stale) notes = key.at(beat);   // standing still it keeps the last chord
        // ---- the season: which branches are there in this bar (by chance, from the bar), how far the tree has grown
        const double count = at[Count_];
        const unsigned bar = (unsigned)(long long)std::floor(beat / 4 + 1e-6);
        grown += S.grows > 0 ? (seenIn > 1e-3 ? (1 - grown) * std::min(1.0, bs / 2.2) : -grown * std::min(1.0, bs / 9)) : 0;
        const double have = count > 7 ? std::max(1.0, count * (1 + S.grows * (7 / count + (1 - 7 / count) * grown - 1))) : count;
        double sum = 0; int m = 0;
        for (const Branch& b : B) if (b.open > .01) { sum += b.slow; m++; }
        const double mean = m ? sum / m : 0, slowC = 1 - std::exp(-bs / 1.1), openC = 1 - std::exp(-bs / .06), joinC = bs / .03;
        const double each = 1.25 / std::sqrt(std::max(3.0, std::min(count, have)));
        double bus = 0; int lowest[kLevels]; for (int& v : lowest) v = 999;
        for (int i = 0; i < kMax; i++) {
            Branch& b = B[i];
            const bool falls = S.falls > 0 && levelOf(i) >= 2 && chance((unsigned)i + 7, bar) < .5 * S.falls;
            const double want = cut[i] || falls ? 0 : lim(have - i, 0, 1);
            if (first) b.open = want; else b.open += (want - b.open) * openC;
            if (want == 0 && b.open < 1e-4) b.open = 0;
            if (b.open == 0 && b.b[0].g.asleep && b.b[1].g.asleep) { b.note = -1; continue; }
            const int note = noteOf(i, trunk, reach, notes);
            lowest[levelOf(i)] = std::min(lowest[levelOf(i)], note);
            bool turn = note != b.note;
            if (turn && b.note >= 0 && !b.b[b.on ^ 1].g.asleep) {   // the note before that still rings: it makes room in 12 ms
                b.quit = std::max(0.0, b.quit - bs / .012);
                if (b.quit > 0) turn = false; else b.b[b.on ^ 1].g.clear();
            }
            if (turn) {
                b.quit = 1;
                if (b.note >= 0 && !b.b[b.on].g.asleep) tune(i, b.b[b.on], b.note, true);
                b.on ^= 1; b.note = note;
                Body& y = b.b[b.on]; y.g = ringb::Group{}; y.join = first ? 1 : 0; y.even = b.b[b.on ^ 1].even;
                tune(i, y, note, false); y.g.c = y.g.c1; y.g.s = y.g.s1;
            } else if (stale) tune(i, b.b[b.on], note, false);
            const ringb::Group& g = b.b[b.on].g;
            const double e = g.power(0) + g.power(1);
            b.slow += (e - b.slow) * slowC;
            const double even = mean > 1e-12 ? lim(std::pow((mean + 1e-9) / (b.slow + .02 * mean + 1e-9), .4), .35, 3) : 1;
            b.b[b.on].even += (even - b.b[b.on].even) * slowC;
            for (int j = 0; j < 2; j++) {
                Body& y = b.b[j]; const bool now = j == b.on;
                y.join = lim(y.join + (now ? joinC : -joinC), 0, 1);   // it takes the sound up, or leaves it, within 30 ms and without a corner
                if (y.g.asleep && y.join == 0) continue;
                const double loud = (y.g.power(0) + y.g.power(1) + y.g.power(2) + y.g.power(3)) * y.even * y.even / 2.2;
                y.hold = 1 / std::sqrt(std::sqrt(1 + loud * loud));   // a branch bends over only when it runs away
                const double a = ease(y.join), v = each * y.even * y.hold * b.open * (now ? 1 : ease(b.quit));
                for (int k = 0; k < 4; k++) {
                    y.g.take(k, y.in[k][0] * a, y.in[k][1] * a); y.g.give(k, y.amp[k][0] * v, y.amp[k][1] * v);
                    bus += y.g.power(k) * (y.g.gL1[k] * y.g.gL1[k] + y.g.gR1[k] * y.g.gR1[k]) * .25;
                }
            }
        }
        stale = false;
        const double q = bus / .9; held = 1 / std::sqrt(std::sqrt(1 + q * q));   // the whole tree bends over above about -6 dB
        busTo = held * matchAt; if (first) busG = busTo;
        for (int d = 0; d < kLevels; d++) {
            Under& u = low[d]; if (lowest[d] < 999) u.goal = std::tan(dsp::kPi * std::min(.3, .66 * 440 * std::exp2((lowest[d] - 69) / 12.) / sr));
            u.g += u.by * kStep; if (first || u.g == 0) u.g = u.goal;
            u.by = std::fabs(u.goal - u.g) < 1e-6 * u.goal ? 0 : (u.goal - u.g) * gc * .4 / kStep; if (u.by == 0) u.g = u.goal;
            for (int c = 0; c < 2; c++) { if (std::fabs(u.a[c]) < 1e-20) u.a[c] = 0; if (std::fabs(u.b[c]) < 1e-20) u.b[c] = 0; }
        }
        // ---- the leaves: twigs that knock on each other while the crown swings
        wind = std::max(blown, wind * std::exp(-bs / .5));
        const long long now = (long long)std::floor(beat * 32 + 1e-6);
        if (now != step64) {
            step64 = now;
            if (leaves > 0 && wind > 1e-4) for (int i = 7; i < kMax; i++) {
                Branch& b = B[i]; if (b.open < .5) continue;
                if (chance((unsigned)i * 131 + 5, (unsigned)now) >= leaves * leaves * .03 * std::min(1.0, wind * 20)) continue;
                ringb::Group& g = b.b[b.on].g; const double c = chance((unsigned)i + 900, (unsigned)now), a = (.2 + 1.8 * c * c * c) * leaves * wind * kKnock / tapped(b.b[b.on]);
                for (int k = 0; k < 4; k++) if (g.c1[k] != 0) g.x[k] += a * (k < 2 ? .7 : .5);   // a push where the wave stands at 0: no step
                g.asleep = false;
            }
        }
        // ---- the sound on its way up
        for (int d = 0; d < kLevels; d++) {
            Rise& u = up[d]; const int to = (int)std::floor(rise * d * sr + .5);
            if (first) u.from = u.to = to;
            u.x0 = u.x;
            if (u.x >= 1 && u.to != to) { u.from = u.to; u.to = to; u.x0 = 0; u.x = 0; }
            if (u.x < 1) u.x = std::min(1.0, u.x + bs / .04);
        }
        // ---- what the picture shows, 50 times a second
        if (++repAt * kStep >= sr / 50) {
            repAt = 0;
            for (int i = 0; i < kMax; i++) { const Branch& b = B[i]; const ringb::Group& g = b.b[b.on].g; const double l = b.note < 0 ? 0 : std::sqrt(g.power(0) + g.power(1)) * b.b[b.on].hold * b.b[b.on].even; rep[i] = (float)(b.open > .5 ? l : -l - 1e-6); }
            rep[63] = (float)repIn; repIn = 0; reps++;
        }
        first = false;
    }

    // n frames of a step (or what a call holds of it); wL, wR: the tree
    void ringOn(const float* L, const float* R, int n) {
        for (int i = 0; i < n; i++) {
            const double l = L[i], r = R[i]; const int k = (w + i) & (kLine - 1);
            lineL[(size_t)k] = L[i]; lineR[(size_t)k] = R[i]; pIn += l * l + r * r; peak = std::max(peak, std::max(std::fabs(l), std::fabs(r)));
        }
        bool some = false;
        for (int d = 0; d < kLevels; d++) {
            const Rise& u = up[d]; const double dx = (u.x - u.x0) / kStep;
            for (int i = 0; i < n; i++) {
                const size_t a = (size_t)((w + i - u.to) & (kLine - 1));
                double l = lineL[a], r = lineR[a];
                if (dx != 0) { const size_t o = (size_t)((w + i - u.from) & (kLine - 1)); const double x = ease(u.x0 + dx * (pos + i)); l = lineL[o] + (l - lineL[o]) * x; r = lineR[o] + (r - lineR[o]) * x; }
                inL[d][i] = l; inR[d][i] = r; some = some || l != 0 || r != 0;
            }
        }
        w = (w + n) & (kLine - 1);
        std::memset(wL, 0, sizeof(double) * (size_t)n); std::memset(wR, 0, sizeof(double) * (size_t)n);
        for (int d = 0; d < kLevels; d++) {
            double l[kStep] = {}, r[kStep] = {};
            for (int i = (1 << d) - 1; i < (2 << d) - 1 && i < kMax; i++) if (B[i].note >= 0)
                for (Body& y : B[i].b) y.g.run(some ? inL[d] : nullptr, some ? inR[d] : nullptr, l, r, n, kStep - pos);
            Under& u = low[d]; const double g0 = u.g + u.by * pos, k = 1.4142135623730951, q0 = 1 / (1 + g0 * (g0 + k));
            for (int c = 0; c < 2; c++) {
                const double* x = c ? r : l; double* to = c ? wR : wL; double A = u.a[c], C = u.b[c];
                for (int i = 0; i < n; i++) {
                    const double g = g0 + u.by * i, q = u.by == 0 ? q0 : 1 / (1 + g * (g + k));
                    const double h = (x[i] - (g + k) * A - C) * q, bp = g * h + A, lp = g * bp + C; A = g * h + bp; C = g * bp + lp; to[i] += h;
                }
                u.a[c] = A; u.b[c] = C;
            }
        }
        for (int i = 0; i < n; i++) pWet += wL[i] * wL[i] + wR[i] * wR[i];
    }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        // equal power: the middle of Mix is as loud as both ends
        const double dryTo = 1 - std::cos(mix * .5 * dsp::kPi), wetTo = std::sin(mix * .5 * dsp::kPi), soft = 1 - std::exp(-1 / (.012 * sr));
        if (dryAt < 0) { dryAt = dryTo; mixAt = wetTo; outAt = out; }
        const double bps = (double(ctx.bpm) > 1 ? double(ctx.bpm) : 120) / (60 * sr), beat = double(ctx.beat0) + (winStart + winOff) * bps;
        const bool rolling = RenderContext::rolling(); const float* r_ = R ? R : L;
        for (int i = 0; i < n;) {
            if (pos == 0) step(beat + i * bps, rolling);
            const int m = std::min(n - i, kStep - pos); const double bg = (busTo - busG) / (kStep - pos);
            ringOn(L + i, r_ + i, m);
            for (int k = 0; k < m; k++) {
                busG += bg; mixAt += (wetTo - mixAt) * soft; dryAt += (dryTo - dryAt) * soft; outAt += (out - outAt) * soft;
                const double g = busG * kLoud * outAt * mixAt, l = L[i + k], r = r_[i + k];
                oL[i + k] = (float)(l - dryAt * l + wL[k] * g); oR[i + k] = (float)(r - dryAt * r + wR[k] * g);
            }
            if (std::fabs(wetTo - mixAt) < 1e-8) { mixAt = wetTo; dryAt = dryTo; }
            i += m; pos += m; if (pos == kStep) { pos = 0; busG = busTo; }
        }
    }
    int drRead(float* o, uint32_t& seq) const override { seq = reps; std::memcpy(o, rep, sizeof rep); return 64; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 3 + rise * kLevels; }
    void flushTiny() override {}
};

}  // namespace ceiba
}  // namespace al
