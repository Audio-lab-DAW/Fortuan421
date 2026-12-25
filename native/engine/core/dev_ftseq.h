// task NB N2 rest (4 Dec 2026): lane C's two song-locked effects in 421Brain, written fresh (streamline N5/N6: they only need
// to work and sound good, no sound matching with the web version).
//   'ftms' Multi Shaper (FT-F17, v0.594): four drawn curves (Filter cutoff, Pan, Width, Crush), each switched on or off,
//          run once per cycle (1/16 note to 4 bars) locked to the song's beat.
//   'ftsf' Step FX (FT-F19, v0.603): 16 steps of 1/16, 1/8 or 1/32 notes from a bar line; each step does nothing, Stutter,
//          Reverse, Gate or Crush with its own amount; a short crossfade in and out of every effected step. Reverse can
//          listen: only where the piece it would play has a peak over `hit` dB, and with a speed that changes on the way back
//          (`curve`, tape_read.h; its reads go through the 32-tap sinc, so the fast part does not fold back).
// Both read the page's own settings (f.p) as they are saved in the song; the song's beat comes from RenderContext (bpm,
// beat0) and the window position, as the Volume Shaper's port (dev_md.h, md::Vs) does.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "../../dsp/al_biquad.h"
#include "device.h"
#include "dev_md.h"
#include "tape_read.h"

namespace al {
namespace ftx {

inline double cl(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

struct MultiShaper : Processor {
    struct Pt { double x, y, c; };
    RenderContext& c; double sr;
    std::vector<Pt> P[4]; bool on[4] = {false, false, false, false};
    double cyc = 4, ph = 0, d = 1, k = 1, Q = .8; bool sm = false, u = false, any = false;
    double sv[4] = {1, .5, .5, 0}, st[4] = {0, 0, 0, 0}, co[5] = {1, 0, 0, 0, 0}, hl = 0, hr = 0; int hc = 0; unsigned cn = 0;
    explicit MultiShaper(RenderContext& cx) : c(cx), sr(cx.sampleRate) { lp(20000); }
    static constexpr const char* K[4] = {"flt", "pan", "wid", "crs"};
    static double base(int j) { return j == 0 ? 1 : j == 3 ? 0 : .5; }
    void lp(double f) { dsp::Biquad::lowpass(std::min(f, sr * .45), Q, sr).coefs(co); }   // the cutoff kept under 0.45 x the rate
    void read() {
        any = false;
        for (int j = 0; j < 4; j++) {
            P[j].clear();
            on[j] = p.truthy((std::string("on_") + K[j]).c_str());
            const JValue& a = p.at((std::string("pts_") + K[j]).c_str());
            if (a.t == JValue::Array) for (auto& q : a.a) { const double x = q["x"].num(NAN), y = q["y"].num(NAN), cc = q["c"].num(0);
                if (std::isfinite(x) && std::isfinite(y)) P[j].push_back({cl(x, 0, 1), cl(y, 0, 1), std::isfinite(cc) ? cl(cc, -1, 1) : 0}); }
            if (P[j].size() < 2) P[j] = {{0, base(j), 0}, {1, base(j), 0}};   // the page's default curve: flat at the neutral value
            any = any || on[j];
        }
        cyc = md::Vs::cycBeats(p.at("cyc"));
        const double pv = p.nnNum("phase", 0); ph = std::isfinite(pv) ? pv / 100 : 0;
        const double dv = p.nnNum("depth", 100); d = cl(std::isfinite(dv) ? dv / 100 : 1, 0, 1);
        sm = p.truthy("smooth");
        const double ms = p.orNum("soft", 0); k = std::isfinite(ms) && ms > 0 ? 1 - std::exp(-1 / (ms * sr / 1000)) : 1;
        const double rv = p.orNum("res", .7); Q = cl(std::isfinite(rv) ? rv : .7, .3, 12);
        cn = 0;
    }
    void set(const JValue& np) override { Processor::set(np); read(); }
    double ev(const std::vector<Pt>& A, double x) const {
        size_t i = 0; while (i + 2 < A.size() && A[i + 1].x <= x) i++;
        const Pt& a = A[i]; const Pt& b = A[std::min(A.size() - 1, i + 1)];
        double t = cl((x - a.x) / std::max(1e-6, b.x - a.x), 0, 1);
        if (sm) t = (1 - std::cos(M_PI * t)) / 2;
        t = a.c >= 0 ? std::pow(t, 1 + a.c * 3) : 1 - std::pow(1 - t, 1 - a.c * 3);
        return a.y + (b.y - a.y) * t;
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (!u) { read(); u = true; }
        if (!any) { for (int i = 0; i < n; i++) { oL[i] = L[i]; oR[i] = R[i]; } return; }
        const double bpm = double(c.bpm) > 1 ? double(c.bpm) : 120, bpf = bpm / 60 / sr, F0 = winStart + winOff;
        for (int i = 0; i < n; i++) {
            double q = (c.beat0 + (F0 + i) * bpf) / cyc + ph; q -= std::floor(q);
            double l = L[i], r = R[i];
            for (int j = 0; j < 4; j++) if (on[j]) { const double t = base(j) + (ev(P[j], q) - base(j)) * d; sv[j] = k >= 1 ? t : sv[j] + (t - sv[j]) * k; }
            if (on[0]) {
                if ((cn++ & 15) == 0) lp(80 * std::pow(250.0, cl(sv[0], 0, 1)));
                double y = co[0] * l + st[0]; st[0] = co[1] * l - co[3] * y + st[1]; st[1] = co[2] * l - co[4] * y; l = y;
                y = co[0] * r + st[2]; st[2] = co[1] * r - co[3] * y + st[3]; st[3] = co[2] * r - co[4] * y; r = y;
            }
            if (on[3]) {
                const double am = cl(sv[3], 0, 1);
                if (am > 1e-4) { const double step = std::pow(2.0, 15 - am * 13); const int hold = 1 + (int)std::floor(am * am * 24);
                    if (hc <= 0) { hl = std::round(l * step) / step; hr = std::round(r * step) / step; hc = hold; } hc--; l = hl; r = hr; }
                else hc = 0;
            }
            if (on[2]) { const double w = cl(sv[2] * 2, 0, 2), m = (l + r) * .5, s = (l - r) * .5 * w; l = m + s; r = m - s; }
            if (on[1]) { const double pn = cl((sv[1] - .5) * 2, -1, 1), z = (pn + 1) * M_PI / 4; l *= std::cos(z) * M_SQRT2; r *= std::sin(z) * M_SQRT2; }
            oL[i] = (float)l; oR[i] = (float)r;
            for (int j = 0; j < 4; j++) if (on[j]) { const double m = std::fabs(sv[j] - base(j)) * (j == 1 || j == 2 ? 2 : 1); if (m > drMove) drMove = m; }
        }
        if ((drCnt += n) >= 512) { drCnt = 0; drFar = drMove; drMove = 0; drSeq++; }
    }
    // the display report (the Mixer's live sign): how far the curve that is furthest from rest was from it in the last 512
    // frames, 0 to 1. None of the four turns the sound down.
    double drMove = 0, drFar = 0; int drCnt = 0; uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)drFar; return 1; }
    void flushTiny() override { for (double& v : st) z(v); z(hl); z(hr); }
};

struct StepFx : Processor {
    static constexpr int RN = 1 << 18, RM = RN - 1; static constexpr double XF = 48;
    RenderContext& c; double sr;
    tape::Ring m; tape::Peaks loud; float least = 0; int curve = 0;
    // one run backwards: from the frame before `from`, `len` frames in `c` steps; it goes on past its end while it fades out
    struct Run { unsigned from = 0; long c = 0, len = 1000; } run, was; int join = 0; static constexpr int JOIN = 96;
    void back(const Run& r, double& l, double& o) const {
        if (!curve) { const unsigned j = (r.from - 1 - (unsigned)r.c) & RM; l = m.l[j]; o = m.r[j]; return; }
        const double u = double(r.c) / r.len, v = std::min(u, 1.0), sp = tape::pace(curve, v);
        const double at = std::min(-1 - r.len * (tape::way(curve, v) + (u - v) * sp), double(r.c) - 17), f = std::floor(at);
        m.readAt(r.from + (unsigned)(int)f, at - f, sp, l, o);
    }
    void again(unsigned from, long len, bool heard) { if (heard) { was = run; join = JOIN; } else join = 0; run.from = from; run.c = 0; run.len = len; }
    int ty[16] = {0}; double amt[16] = {0}; double sl = .25, mix = 1; bool act = false, u = false;
    long long idx = -1; unsigned ws0 = 0; long c0 = 0; int cur = 0, tgt = 0; double w = 0, am = 0, ga = 1, hl = 0, hr = 0; int hc = 0; long ll = 1000;
    explicit StepFx(RenderContext& cx) : c(cx), sr(cx.sampleRate) { m.make(RN - 64); loud.make(sr); }
    void read() {
        const JValue& dv = p.at("div");
        const std::string ds = dv.t == JValue::String ? dv.s : dv.t == JValue::Number ? std::to_string((long long)dv.n) : "16";
        sl = ds == "8" ? .5 : ds == "32" ? .125 : .25;
        const double mv = p.nnNum("mix", 100); mix = cl(std::isfinite(mv) ? mv / 100 : 1, 0, 1);
        least = tape::hitLevel(p.nnNum("hit", -60)); curve = tape::curveOf(p.orStr("curve", "even"));
        const JValue& s = p.at("steps"); act = false;
        for (int i = 0; i < 16; i++) {
            ty[i] = 0; amt[i] = .6;
            if (s.t == JValue::Array && i < (int)s.a.size()) { const double t = s.a[i]["t"].num(0), a = s.a[i]["a"].num(.6);
                ty[i] = std::isfinite(t) ? (int)cl(std::floor(t), 0, 4) : 0; amt[i] = std::isfinite(a) ? cl(a, 0, 1) : 0; }
            act = act || ty[i] > 0;
        }
    }
    void set(const JValue& np) override { Processor::set(np); read(); }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (!u) { read(); u = true; }
        if (!act && !cur) { for (int i = 0; i < n; i++) { oL[i] = L[i]; oR[i] = R[i]; m.push(L[i], R[i]); loud.push(L[i], R[i]); } idx = -1; return; }
        const double bpm = double(c.bpm) > 1 ? double(c.bpm) : 120, bpf = bpm / 60 / sr, F0 = winStart + winOff, sps = sl * 60 / bpm * sr;
        for (int i = 0; i < n; i++) {
            const double beat = double(c.beat0) + (F0 + i) * bpf;
            const long long sa = (long long)std::floor(beat / sl + 1e-9); const int ix = (int)(((sa % 16) + 16) % 16);
            const double l0 = L[i], r0 = R[i]; m.push(L[i], R[i]);
            if (sa != idx) {   // a new step: start its effect (or fade the last one out)
                idx = sa; int t = ty[ix]; c0 = 0; ws0 = m.w;
                const double f = amt[ix] < .34 ? .25 : amt[ix] < .67 ? .5 : 1; const long back = std::max(96L, std::lround(sps * f));   // what Reverse plays: the last quarter, half or whole step
                if (t == 2 && least > 0 && loud.last(back) < least) t = 0;   // too quiet to turn round
                if (t == 2) again(ws0, back, cur == 2 && w > .01);
                if (t) { cur = t; tgt = 1; am = amt[ix]; ga = 1;
                    if (t == 1) { static const int rp[5] = {2, 3, 4, 6, 8}; ll = std::max(96L, std::lround(sps / rp[std::min(4, (int)std::floor(am * 5))])); }
                    else if (t == 2) ll = back;
                    else if (t == 4) hc = 0; }
                else tgt = 0;
            }
            double l = l0, r = r0;
            if (cur && (tgt || w > 0)) {
                double fl = l0, fr = r0; const int kind = cur;
                if (cur == 1) { if (c0 >= ll) { const unsigned j = ws0 + (unsigned)(c0 % ll); fl = m.l[j & RM]; fr = m.r[j & RM]; } }          // Stutter: repeat the step's start
                else if (cur == 2) {                                                                                                       // Reverse: what came just before, backwards
                    if (tgt && run.c >= run.len) again(ws0, run.len, true);
                    this->back(run, fl, fr); run.c++;
                    if (join) { double a, b; this->back(was, a, b); was.c++; double x = 1 - double(join--) / JOIN; x = x * x * (3 - 2 * x); fl = a + (fl - a) * x; fr = b + (fr - b) * x; } }
                else if (cur == 3) { const double op = std::max(.06, 1 - am * .94), pos = std::min(1.0, c0 / std::max(1.0, sps)), g = pos < op ? 1 : 0;
                    ga += (g - ga) * .004 * (g ? 4 : 2); fl = l0 * ga; fr = r0 * ga; }                                                 // Gate: cut the step short
                else if (cur == 4) { const double step = std::pow(2.0, 15 - am * 13); const int hold = 1 + (int)std::floor(am * am * 24);
                    if (hc <= 0) { hl = std::round(l0 * step) / step; hr = std::round(r0 * step) / step; hc = hold; } hc--; fl = hl; fr = hr; }   // Crush
                w += ((tgt ? 1.0 : 0.0) - w) * (1 / XF);
                if (!tgt && w < 1e-3) { w = 0; cur = 0; }
                const double wm = w * mix; l = l0 + (fl - l0) * wm; r = r0 + (fr - r0) * wm; c0++;
                if (kind == 3) { const double g = 1 + (ga - 1) * wm; if (g < drWin) drWin = g; }
                else if (wm > drMove) drMove = wm;
            }
            loud.push(L[i], R[i]); oL[i] = (float)l; oR[i] = (float)r;
        }
        if ((drCnt += n) >= 512) { drCnt = 0; drLow = drWin; drFar = drMove; drWin = 1; drMove = 0; drSeq++; }
    }
    // the display report (the Mixer's live sign), of the last 512 frames: the lowest gain of the Gate steps, and how much of a
    // Stutter, Reverse or Crush step was heard, 0 to 1
    double drWin = 1, drLow = 1, drMove = 0, drFar = 0; int drCnt = 0; uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)drLow; o[1] = (float)drFar; return 2; }
    void flushTiny() override { z(w); z(ga); z(hl); z(hr); }
};

}  // namespace ftx
}  // namespace al
