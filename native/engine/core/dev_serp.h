// Serpent (type "serp", 25 Dec 2026): a loop that bites its own tail. The sound goes round, and on every lap it is treated once
// more: by the effects that stand inside the loop (any device a Rack can hold: p.ch = [{fx: [{id, type, on, p}]}], dev_rack.h),
// by a climb in Hz (every tone moves by the same number of Hz), by steps (every tone moves by the same interval), by Venom (a
// soft bite of the wave) and by Shade (darker).
// What keeps it alive and in bounds: Bite is what is left after one lap, whatever stands inside. The energy of the last whole lap
// is known on both sides of the treatment (Laps), so a treatment that adds level is taken back by just that much, and the loop
// as a whole is held at the level of what was sung into it (Hold). Both are sums over exactly one lap: a loop that repeats gives
// a number that stands still, so nothing pumps. Only what jumps over four times that level meets a soft ceiling.
// A lap is free, a note length of the song, or one swing of a note (the loop rings on that note, 41 Hz and up; it follows the
// key, the chords or a track). The effects inside may be late: that is taken off the lap.
// Display report: [in, lap in ms, how much Hold takes, the loop's level, 1 while a note plays it, 48 pieces of the lap (0 = the head)].
#pragma once
#include <cmath>
#include <cstring>
#include <memory>
#include "../../dsp/al_dsp_base.h"
#include "../../dsp/al_fracdelay.h"
#include "../../dsp/al_halfband.h"
#include "../../dsp/al_sat.h"
#include "dev_rack.h"
#include "device.h"
#include "song_notes.h"

namespace al {
namespace serp {

inline double lim(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double ease(double t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }

// Two chains of all-passes whose outputs stand a quarter turn apart: an elliptic half-band pair (Valenzuela and Constantinides
// 1983) moved to 0 Hz. Sixteen of them, 90 degrees within .001 from 12 Hz up at 48 kHz: the other sideband stays 100 dB down, also after many laps.
struct Quarter {
    static constexpr int kN = 16;
    double c[kN] = {};
    void design(double sr, double low) {
        const double pi = 3.141592653589793, tb = 2 * low / sr; double k = std::tan((1 - tb * 2) * pi / 4); k *= k;
        const double kk = std::pow(1 - k * k, .25), e = .5 * (1 - kk) / (1 + kk), e4 = e * e * e * e, q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4))); const int order = 2 * kN + 1;
        for (int i = 0; i < kN; i++) {
            double num = 0, den = .5; int s = 1;
            for (int j = 0; j < 12; j++, s = -s) num += s * std::pow(q, j * (j + 1)) * std::sin((2 * j + 1) * (i + 1) * pi / order);
            s = -1; for (int j = 1; j < 12; j++, s = -s) den += s * std::pow(q, j * j) * std::cos(2 * j * (i + 1) * pi / order);
            double w = num * std::pow(q, .25) / den; w *= w; const double x = std::sqrt((1 - w * k) * (1 - w / k)) / (1 + w); c[i] = (1 - x) / (1 + x);
        }
    }
    struct State { double x1[kN] = {}, x2[kN] = {}, y1[kN] = {}, y2[kN] = {}, last = 0; };
    void tick(State& s, double v, double& re, double& im) const {
        double a = v, b = s.last; s.last = v;
        for (int i = 0; i < kN; i++) { double& u = i & 1 ? b : a; const double o = c[i] * (u + s.y2[i]) - s.x2[i]; s.x2[i] = s.x1[i]; s.x1[i] = u; s.y2[i] = s.y1[i]; s.y1[i] = o; u = o; }
        re = a; im = b;
    }
};

struct Serpent : Processor {
    static constexpr int kLine = 1 << 19, kCell = 32, kCells = kLine / kCell, kMost = 64;
    RenderContext& ctx; const double sr;
    // ---- settings
    double len = .18, noteAt = 45, glide = .08, bite = .7, climb = 0, step = 1, venom = .3, shade = .4, thin = 30, wide = .2, duck = 0, mix = .4, out = 1, lapBeats = 0; bool tuned = false, gated = false, hold = false, light = false;
    SongNotes key; int notes = 4095; bool plays = true;
    // ---- the line, and how much energy every 32 samples of it hold (both sides of the treatment, and of Venom)
    std::vector<float> line[2]; long long now = 0;
    struct Laps {   // the energy of the last lap: the sum over whole pieces, kept up as they come and go
        std::vector<double> e; double open = 0, sum = 0; long long at = 0; int n = 1;
        void make() { e.assign((size_t)kCells, 0.0); }
        void add(double v) { open += v; }
        void turn(int want) {   // a piece is full
            e[(size_t)(at & (kCells - 1))] = open; sum += open; open = 0; at++;
            sum -= e[(size_t)((at - 1 - n) & (kCells - 1))]; want = std::max(1, std::min(kCells - 2, want));
            for (int k = 0; k < 64 && n > want; k++) { n--; sum -= e[(size_t)((at - 1 - n) & (kCells - 1))]; }
            for (int k = 0; k < 64 && n < want; k++) { sum += e[(size_t)((at - 1 - n) & (kCells - 1))]; n++; }
            if ((at & 1023) == 0) { sum = 0; for (int k = 0; k < n; k++) sum += e[(size_t)((at - 1 - k) & (kCells - 1))]; }   // no rounding stays for good
            if (sum < 0) sum = 0;
        }
        double mean() const { return sum / ((double)n * kCell); }
    };
    Laps lap, before, after, vIn, vOut; int cellPos = 0;
    // ---- reading
    double dNow = 0, dTo = 0, wideNow = 0; double xf = 1, dOld = 0;   // xf: how much of the new place is heard
    double drift = 0, driftOld = 0, xs = 1;   // the step's own drift inside the lap, and its crossfade
    // ---- the treatment
    Quarter Q; Quarter::State qs[2]; double turn = 0, climbNow = 0, climbOn = 0;
    dsp::Os24 os[2];
    double shadeS[2][2] = {}, shadeG = 1, thinS[2] = {}, topS[2][4] = {}, topOn = 0;
    double venomNow = 0, keepV = 1, keepAll = 1, held = 1, ceiling = .05, biteNow = 0, sung = 0, inGate = 1, duckNow = 1;
    std::unique_ptr<rack::Rack> inside; int late = 0; bool has = false;
    const dsp::FracKernel& K;
    // ----
    int lastPv = -1; bool first = true; double mixD = 1, mixW = 0, outAt = 1; float said[53] = {}; uint32_t reps = 0; double repT = 0, repIn = 0;

    explicit Serpent(RenderContext& c) : ctx(c), sr(c.sampleRate), K(dsp::FracKernel::get()) {
        for (auto& l : line) l.assign((size_t)kLine, 0.f);
        for (Laps* l : {&lap, &before, &after, &vIn, &vOut}) l->make();
        Q.design(sr, 12); inside.reset(new rack::Rack(c));
    }
    static JValue chOf(const JValue& p) { JValue v; v.t = JValue::Object; if (p["ch"].t == JValue::Array) v.o.emplace_back("ch", p["ch"]); JValue z; z.t = JValue::Number; z.n = 0; v.o.emplace_back("out", z); return v; }
    double val(const char* k, double d, double a, double b) const { const double v = p.num(k); return std::isfinite(v) ? lim(v, a, b) : d; }
    static double beatsOf(const std::string& s) {
        if (s == "1/64") return .0625; if (s == "1/32") return .125; if (s == "1/16") return .25; if (s == "1/8 triplet") return 1 / 3.; if (s == "1/8") return .5; if (s == "1/8 dotted") return .75;
        if (s == "1/4 triplet") return 2 / 3.; if (s == "1/4") return 1; if (s == "1/4 dotted") return 1.5; if (s == "1/2") return 2; if (s == "1/1") return 4; return 0;
    }
    void apply() {
        len = val("len", 180, 1, 2000) * .001; noteAt = val("note", 45, 28, 96); glide = val("glide", 80, 0, 4000) * .001; bite = val("bite", 70, 0, 110) / 100; climb = val("climb", 0, -200, 200); step = std::exp2(val("step", 0, -12, 12) / 12);
        venom = val("venom", 30, 0, 100) / 100; shade = val("shade", 40, 0, 100) / 100; thin = val("thin", 30, 10, 3000); wide = val("wide", 20, 0, 100) / 100; duck = val("duck", 0, 0, 100) / 100;
        mix = val("mix", 40, 0, 100) / 100; out = std::pow(10, val("out", 0, -24, 24) / 20);
        const JValue& l = p.at("lap"); const std::string s = l.t == JValue::String ? l.s : "free"; tuned = s == "note"; lapBeats = beatsOf(s);
        gated = p.truthy("gate"); hold = p.truthy("hold");
        const JValue& q = p.at("_sq"); light = q.t == JValue::String && (q.s == "classic" || q.s == "eco");
        key.read(p);
        {   // what Venom does to the level of a sound that is as loud as the loop: taken back at once, the rest is measured
            const double drive = 1 + 13 * venom * venom, bias = .5 * venom; double a = 0, b = 0, m = 0, w = 0;
            for (int i = -24; i <= 24; i++) { const double z = i / 8.0, g = std::exp(-.5 * z * z), u = .25 * z, t = std::tanh(drive * u + bias) - std::tanh(bias); a += g * u * u; b += g * t * t; m += g * t; w += g; }
            venomTo = std::sqrt(a / std::max(1e-12, b - m * m / w));
        }
        shadeTo = 1 - std::exp(-2 * dsp::kPi * std::min(.49 * sr, 20000 * std::exp2(-5.6 * shade)) / sr); thinC = 1 - std::exp(-2 * dsp::kPi * thin / sr);
    }
    double stepNow = 1, keepVTo = 1, keepAllTo = 1, heldTo = 1, duckTo = 1, thinNow = 0, topG2 = 1, rest = 0;
    double shadeTo = 1, thinC = 0, venomTo = 1, venomGain = 1;
    void set(const JValue& np) override {
        Processor::set(np);
        if (np.t == JValue::Object && np.o.size() == 1 && np.o[0].first != "ch") return;
        if (inside && p.at("ch").t == JValue::Array) { inside->set(chOf(p.v)); late = inside->lookAhead(); }
    }
    void ready() override {
        apply(); lastPv = pv; inside->init(chOf(p.v)); inside->ready(); late = inside->lookAhead(); has = inside->chains() > 0 && inside->devicesIn(0) > 0;
    }
    int lookAhead() const override { return 0; }

    double tgOf() const { return 1 - std::exp(-2 * dsp::kPi * std::min(.45 * sr, 1.9 * (step > 1 ? 18000 / step : 18000)) / sr); }

    // how long a lap is now, in samples, all in all
    double wants(double beat, bool rolling) {
        if (tuned) {
            if (rolling || first) { const int i = key.stepAt(beat); notes = key.at(beat); plays = !gated || key.n == 0 || (i >= 0 && key.m[i] != 0); }
            return sr / SongNotes::hz(SongNotes::snap((int)std::lround(noteAt), (uint16_t)notes));
        }
        if (gated && key.n) { if (rolling || first) { const int i = key.stepAt(beat); plays = i >= 0 && key.m[i] != 0; } } else plays = true;
        if (lapBeats > 0) { double t = lapBeats * 60 / (double(ctx.bpm) > 1 ? double(ctx.bpm) : 120); while (t > 4) t *= .5; return std::round(t * sr); }
        return len > .02 ? std::round(len * sr) : len * sr;   // on whole samples a lap takes nothing off the top
    }
    // the delay the filters add at the lap's own pitch: a tuned loop is played shorter by it
    double phaseOf(double f) const {
        const double w = 2 * dsp::kPi * f / sr; double a = 0;
        auto ap = [&](double c, double th, double k) { return 2 * std::atan2((1 - c) * std::sin(th * .5), (1 + c) * std::cos(th * .5)) * k; };   // phase of (c + z^-1) / (1 + c z^-1), taken as a delay
        dsp::Half h; { double u = 0; for (int i = 0; i < h.a0.n; i++) u += ap(h.a0.c[i], w, 1) + ap(h.a1.c[i], w, 1); a += u; }   // up and down again: both chains once
        { const double c = 1 - shadeG; a += std::atan2(c * std::sin(w), 1 - c * std::cos(w)) * 2; }
        { const double c = 1 - thinC; a -= std::atan2(c * std::sin(w), 1 - c * std::cos(w)) * 0 + (dsp::kPi / 2 - w / 2 - std::atan2(c * std::sin(w), 1 - c * std::cos(w))); }
        return a / w;
    }
    double readAt(int c, double d) const { return dsp::fracRead(K, line[c].data(), kLine - 1, (int)((now - 1) & (kLine - 1)), d - 1); }

    // the place in the lap where the wave looks most like the one the head stands on: there it can jump
    double alike(double from, double to, int span) const {
        const int M = 48, st = 4; double a[48]; const double c0 = from; auto m = [&](double d) { const size_t i = (size_t)((now - (long long)std::llround(d)) & (kLine - 1)); return (double)line[0][i] + line[1][i]; };
        for (int i = 0; i < M; i++) a[i] = m(c0 + (i - M / 2) * st * 1.0);
        double best = -1e30, at = to;
        for (int k = -span; k <= span; k += 2) { double xy = 0, yy = 1e-12; for (int i = 0; i < M; i++) { const double y = m(to + k + (i - M / 2) * st * 1.0); xy += a[i] * y; yy += y * y; } const double q = xy / std::sqrt(yy); if (q > best) { best = q; at = to + k; } }
        return at;
    }

    void block(const float* L, const float* R, float* oL, float* oR, int n, double beat, bool rolling) {
        const double want = std::max(8.0, wants(beat, rolling)); const double wantAt = tuned && !has ? want - phaseOf(sr / want) : want;
        if (first) { dNow = dOld = dTo = wantAt; mixD = mix <= .5 ? 1 : 2 * (1 - mix); mixW = mix >= .5 ? 1 : 2 * mix; outAt = out; venomNow = venom; venomGain = venomTo; shadeG = shadeTo; wideNow = wide; biteNow = bite; climbNow = climb; stepNow = step; thinNow = thinC; topG2 = tgOf(); }
        if (wantAt != dTo) {
            if (glide < .004 || first || std::fabs(wantAt - dNow) > .75 * glide * sr) { if (xf >= 1)   // so far in so short a time would only squeal
                { dOld = dNow; dNow = wantAt; xf = 0; dTo = wantAt; } }   // a jump: the old place fades into the new one
            else dTo = wantAt;
        }
        const double gc = 1 - std::exp(-1 / (.02 * sr)), slow = 1 - std::exp(-1 / (.15 * sr)), gl = glide < .004 ? 1 : 1 - std::exp(-1 / (glide * .33 * sr));
        const double least = late + n + 9;
        float wL[kMost], wR[kMost]; double duckOf[kMost];
        const double swing = std::min(.018 * sr, .3 * dNow);   // how much the step may drift before it jumps back
        for (int i = 0; i < n; i++) {
            if (xf >= 1) { dNow += lim((dTo - dNow) * gl, -.75, .75); if (std::fabs(dTo - dNow) < .001) dNow = dTo; } else xf = std::min(1.0, xf + 1 / (.012 * sr));
            wideNow += (wide - wideNow) * slow; stepNow += (step - stepNow) * gc; if (std::fabs(step - stepNow) < 1e-7) stepNow = step; const double dr = stepNow - 1;
            if (dr != 0 || drift != 0 || xs < 1) {
                drift -= dr; driftOld -= dr; if (dr == 0) drift *= .9995;
                if (xs < 1) xs = std::min(1.0, xs + 1 / std::max(.0015 * sr, std::min(.008 * sr, .5 * swing / std::max(1e-4, std::fabs(dr)))));
                else if (std::fabs(drift) > swing * .5 && dr != 0) { driftOld = drift; const double base = std::max(least, dNow - i - 0.0); drift = alike(base + drift, base - drift, (int)std::min(.006 * sr, swing * .4)) - base; xs = 0; }
            }
            const double sp = tuned ? wideNow * .004 * dNow : wideNow * std::min(.013 * sr, .12 * dNow);
            const double a = ease(xf), b = ease(xs);
            for (int c = 0; c < 2; c++) {
                const double off = c ? sp : 0;
                auto rd = [&](double d) { return readAt(c, std::max(least, d + off - late) - i); };
                auto rs = [&](double d) { if (drift == 0 && xs >= 1) return rd(d); const double v = rd(d + drift); return b >= 1 ? v : v * b + rd(d + driftOld) * (1 - b); };
                (c ? wR : wL)[i] = (float)(a >= 1 ? rs(dNow) : rs(dNow) * a + rs(dOld) * (1 - a));
            }
        }
        for (int i = 0; i < n; i++) before.add((double)wL[i] * wL[i] + (double)wR[i] * wR[i]);
        if (has) { float tL[kMost], tR[kMost]; inside->process(wL, wR, tL, tR, n); std::memcpy(wL, tL, sizeof(float) * (size_t)n); std::memcpy(wR, tR, sizeof(float) * (size_t)n); }
        // the treatment, sample by sample
        const int O = light ? 2 : 4; const double lev = std::max(2e-3, ceiling), unit = 1 / (4 * lev);
        const double topTo = tgOf(), ease30 = 1 - std::exp(-1 / (.03 * sr)), duckC = 1 - std::exp(-1 / ((duckTo < duckNow ? .02 : .12) * sr));   // four one-poles: what climbs leaves at the top and does not come back from below
        const double biteTo = (hold ? 1.0 : bite) * (plays ? 1 : 0), inTo = hold ? 0 : 1;
        for (int i = 0; i < n; i++) {
            climbNow += (climb - climbNow) * slow; climbOn += ((std::fabs(climb) > .01 ? 1 : 0) - climbOn) * gc; if (std::fabs(climb) <= .01 && climbOn < 1e-5) { climbOn = 0; climbNow = 0; }
            venomNow += (venom - venomNow) * gc; venomGain += (venomTo - venomGain) * gc; shadeG += (shadeTo - shadeG) * gc; thinNow += (thinC - thinNow) * gc; topG2 += (topTo - topG2) * gc;
            keepV += (keepVTo - keepV) * ease30; keepAll += (keepAllTo - keepAll) * ease30; held += (heldTo - held) * ease30; duckNow += (duckTo - duckNow) * duckC; duckOf[i] = duckNow; topOn += ((climb > 0 || step > 1 ? 1 : 0) - topOn) * gc;
            biteNow += (biteTo - biteNow) * gc; inGate += (inTo - inGate) * gc;
            if (climbOn > 0) { turn += climbNow / sr; turn -= std::floor(turn); }
            const double co = std::cos(2 * dsp::kPi * turn), si = std::sin(2 * dsp::kPi * turn);
            const double x[2] = {L[i], R[i]}; double y[2];
            for (int c = 0; c < 2; c++) {
                double v = c ? wR[i] : wL[i];
                if (topOn > 1e-6) { double t = v; for (double& s : topS[c]) { s += (t - s) * topG2; t = s; } v += (t - v) * topOn; }
                if (climbOn > 0) { double re, im; Q.tick(qs[c], v, re, im); v += (re * co - im * si - v) * climbOn; }
                y[c] = v;
            }
            vIn.add(y[0] * y[0] + y[1] * y[1]);
            for (int c = 0; c < 2; c++) {
                double q[4]; const double drive = 1 + 13 * venomNow * venomNow, bias = .5 * venomNow; double u = y[c] * unit;
                os[c].up(O, u, q); for (int j = 0; j < O; j++) q[j] = bent(q[j], drive, bias); y[c] = os[c].down(O, q) / unit;
            }
            vOut.add(y[0] * y[0] + y[1] * y[1]);
            for (int c = 0; c < 2; c++) {
                double v = y[c] * keepV;
                shadeS[c][0] += (v - shadeS[c][0]) * shadeG; shadeS[c][1] += (shadeS[c][0] - shadeS[c][1]) * shadeG; v = shadeS[c][1];
                thinS[c] += (v - thinS[c]) * thinNow; v -= thinS[c]; y[c] = v;
            }
            after.add(y[0] * y[0] + y[1] * y[1]);
            const double g = keepAll, b = biteNow * held;
            const size_t at = (size_t)((now + i) & (kLine - 1)); double e = 0;
            for (int c = 0; c < 2; c++) { y[c] *= g; const double f = x[c] * inGate + y[c] * b; line[c][at] = (float)f; e += f * f; }
            lap.add(e);
            sung += (.5 * (x[0] * x[0] + x[1] * x[1]) - sung) * slow; repIn = std::max(repIn, std::max(std::fabs(x[0]), std::fabs(x[1])));
            wL[i] = (float)y[0]; wR[i] = (float)y[1];
            if (++cellPos == kCell) { cellPos = 0; cell(); }
        }
        const double dD = mix <= .5 ? 1 : 2 * (1 - mix), dW = mix >= .5 ? 1 : 2 * mix;
        for (int i = 0; i < n; i++) {
            mixD += (dD - mixD) * gc; mixW += (dW - mixW) * gc; outAt += (out - outAt) * gc; if (std::fabs(dD - mixD) < 1e-6) mixD = dD; if (std::fabs(dW - mixW) < 1e-6) mixW = dW;
            const double w = mixW * outAt * duckOf[i]; oL[i] = (float)(L[i] * mixD + (w > 0 ? wL[i] * w : 0)); oR[i] = (float)(R[i] * mixD + (w > 0 ? wR[i] * w : 0));
        }
        now += n;
    }
    // Venom: from a wave that only its peaks touch to one that is bitten flat and lopsided. At 0 it is a straight line up to 4 times the
    // loop's level and rounds off over that.
    double bent(double u, double drive, double bias) {
        const double a = std::fabs(u); double soft = a <= 1 ? u : std::copysign(1 + std::tanh(a - 1), u);
        if (venomNow <= 1e-6) return soft;
        const double t = (std::tanh(drive * u + bias) - std::tanh(bias)) * venomGain; const double m = std::min(1.0, venomNow * 4);
        return soft + (t - soft) * m;
    }
    // every 32 samples: what the last lap says
    void cell() {
        const int want = (int)std::ceil(std::max(dNow, .06 * sr) / kCell); for (Laps* l : {&lap, &before, &after, &vIn, &vOut}) l->turn(want);
        const double dt = kCell / sr, quiet = 1e-9;
        const double v = vIn.mean() > quiet && vOut.mean() > 1e-14 ? lim(std::sqrt(vIn.mean() / vOut.mean()), .05, 4) : 1; keepVTo = v;
        const double a = before.mean() > quiet && after.mean() > quiet ? std::min(1.0, std::sqrt(before.mean() / after.mean())) : 1; keepAllTo = a;
        // the level of what is sung in, kept while nothing is
        const double s = std::sqrt(sung); if (s > ceiling) ceiling += (s - ceiling) * (1 - std::exp(-dt / .05)); else if (s > .1 * ceiling) ceiling *= std::exp(-dt / 6);
        ceiling = lim(ceiling, .003, .5);
        const double is = std::sqrt(.5 * lap.mean()), top = ceiling * 1.4, h = is > top ? std::pow(top / is, 1.0) : 1; heldTo = h;
        // the song stands and nothing is sung: what is inside fades, a loop does not go on for ever by itself (Hold: it does)
        rest = RenderContext::rolling() || hold || s > .02 * ceiling ? 0 : rest + dt; if (rest > .5) heldTo *= std::exp(-1.5 * dNow / sr);
        const double d = 1 - duck * lim(s / std::max(1e-4, ceiling), 0, 1); duckTo = d;
    }

    void process(const float* L, const float* R_, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        const float* R = R_ ? R_ : L; if (inside) { inside->monoIn = false; inside->winStart = winStart; }
        const double bps = (double(ctx.bpm) > 1 ? double(ctx.bpm) : 120) / (60 * sr), beat = double(ctx.beat0) + (winStart + winOff) * bps; const bool rolling = RenderContext::rolling(); const double f0 = ctx.currentFrame;
        for (int i = 0; i < n;) {
            int m = std::min(n - i, kMost); const double room = std::min(dNow > 0 ? dNow : 1e9, std::max(8.0, wants(beat + i * bps, rolling))) - late - 10 - std::min(.018 * sr, .3 * dNow) * (step != 1 ? .8 : 0);
            m = std::max(1, std::min(m, room > 64 ? 64 : room > 32 ? 32 : room > 16 ? 16 : 8));
            if (inside) { inside->winOff = winOff + i; ctx.currentFrame = f0 + i; }
            block(L + i, R + i, oL + i, oR + i, m, beat + i * bps, rolling); first = false; i += m;
        }
        ctx.currentFrame = f0;
        repT += n; if (repT >= sr / 40) { repT = 0; report(); }
    }
    void report() {
        said[0] = (float)repIn; repIn = 0; said[1] = (float)(dNow / sr * 1000); said[2] = (float)(1 - held); said[3] = (float)std::sqrt(.5 * lap.mean()); said[4] = plays ? 1 : 0;
        for (int k = 0; k < 48; k++) {   // the peak of a few samples in every 48th of the lap
            float m = 0; const double w = dNow / 48; const int s = std::max(1, (int)(w / 24)); for (int j = 0; j < 24; j++) { const long long at = now - 1 - (long long)(k * w) - (long long)j * s; m = std::max(m, std::fabs(line[0][(size_t)(at & (kLine - 1))])); } said[5 + k] = m;
        }
        reps++;
    }
    int drRead(float* o, uint32_t& seq) const override { seq = reps; std::memcpy(o, said, sizeof said); return 53; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 8; }
    void flushTiny() override {}
};

}  // namespace serp
}  // namespace al
