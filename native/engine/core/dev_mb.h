// OTT ('ott') and Multiband Dynamics ('mband') in the native engine (task NB FX, 2 Dec, run 37).
//
// Written fresh on the shared toolkit (native/dsp, streamline N1 N6) from lane L's web version (sndMbCore, ==SND3-js==
// in index.html, task SND-3): the same sound design, not bit for bit (N5: 'does it work' checks only).
//   - split: three bands with Linkwitz-Riley 4th-order crossovers (a TPT state-variable filter at Q 0.7071 gives the
//     Butterworth low and high pass of the first stage at once; a second one per side makes them LR4); the low band also
//     goes through the upper crossover's allpass (an SVF allpass at Q 0.7071 = LR4 low + high), so the bands add back
//     flat. Mid/side mode: two bands (mid, side), no split.
//   - per band: peak detector held 12 ms; the soft-knee downward gain computer (Giannoulis, Massberg, Reiss) and the
//     mirrored upward one (lifts quiet parts by (1 - 1/ratio) of the distance, capped at mu dB, faded out under
//     -80 dBFS so the noise floor is never lifted); the net gain smoothed by a branching one-pole (attack falling,
//     release rising, both the time to 95 %); band gain plus the automatic make-up (0.6 of the reduction at 0 dBFS).
//   - Look-ahead (`look`, 0 to 10 ms, 0 in a new one; when it is not there, as in songs from before 24 Dec 2026, OTT 6, Multiband 6.2): the audio waits that long behind
//     the detectors, and lookAhead() tells delay compensation.
//   - mix (OTT depth) against the dry sound delayed alike, output gain, Listen (solo) of one band (faded over 8 ms).
//   - a key (sidechain, p.sc.src, lane K's row) is split like the sound and read by the detectors.
// Every knob glides on sounding audio: gains, mix, thresholds, ratios and the upward ceiling over 8 ms, the crossovers
// over 8 ms (coefficients refreshed every 16 frames while they move). Automation and bounce go through the same set().
#pragma once
#include <cmath>
#include <string>
#include "../../dsp/al_dsp.h"
#include "device.h"
#include "look_ahead.h"

namespace al {
namespace mb {

using namespace al::dsp;

// the gain computer: reduction (dB, >= 0) of level x (dB) against threshold T, ratio R, knee width W
inline double reduce(double x, double T, double R, double W) {
    const double d = x - T, ir = 1.0 / R - 1.0;
    if (W > 0) { if (2 * d < -W) return 0; if (2 * d <= W) { const double t = d + W * 0.5; return -ir * t * t / (2 * W); } }
    else if (d <= 0) return 0;
    return -ir * d;
}
// the upward side: the same curve mirrored, capped at mu dB, faded out from -80 to -95 dBFS
inline double lift(double x, double TU, double RU, double W, double mu) {
    if (!(mu > 0)) return 0;
    double u = reduce(-x, -TU, RU, W);
    if (u > mu) u = mu;
    if (x < -80) u = x > -95 ? u * (x + 95) / 15 : 0;
    return u;
}

// one channel's three-band split (LR4 at f1 and f2, the low band through the upper crossover's allpass)
struct Split {
    Svf a1, l1, h1, a2, l2, h2, ap;
    void set(double f1, double f2, double sr) {
        a1.set(f1, 0.70710678, sr); l1.set(f1, 0.70710678, sr); h1.set(f1, 0.70710678, sr);
        a2.set(f2, 0.70710678, sr); l2.set(f2, 0.70710678, sr); h2.set(f2, 0.70710678, sr); ap.set(f2, 0.70710678, sr);
    }
    void reset() { for (Svf* s : {&a1, &l1, &h1, &a2, &l2, &h2, &ap}) s->reset(); }
    // out: [0] low (as heard, through the allpass), [1] mid, [2] high, [3] low before the allpass (what a detector reads)
    void run(double x, double* o) {
        a1.tick(x); const double lo = l1.tickMode(a1.lp, Svf::LP), up = h1.tickMode(a1.hp, Svf::HP);
        a2.tick(up); const double mid = l2.tickMode(a2.lp, Svf::LP), hi = h2.tickMode(a2.hp, Svf::HP);
        o[0] = ap.tickMode(lo, Svf::AllPass); o[1] = mid; o[2] = hi; o[3] = lo;
    }
};

struct Dyn : Processor {
    RenderContext& c;
    const bool ott;
    LookAhead la;
    const double sr;
    Split sa[2], sk[2];
    DelayLine dry[2], band[3][2];
    Smoother x1s, x2s, mixS, outS, soS[3], gS[3], tS[3], rS[3], tuS[3], ruS[3], muS[3];
    double env[3] = {0, 0, 0}, y[3] = {0, 0, 0}, aA[3] = {0, 0, 0}, aR[3] = {0, 0, 0}, W[3] = {6, 6, 6};
    double pa[3] = {-1, -1, -1}, pl[3] = {-1, -1, -1};
    double rc;                  // the 12 ms peak hold's fall
    bool ms = false, first = true, autoMk = true; int solo = 0, cnt = 0, xcnt = 0;
    double sumG[3] = {0, 0, 0}, pk[3] = {0, 0, 0}, mG[3] = {0, 0, 0}, mL[3] = {0, 0, 0};
    double lastX1 = -1, lastX2 = -1;

    Dyn(RenderContext& cx, bool isOtt)
        : c(cx), ott(isOtt), sr(cx.sampleRate) {
        la.init(sr);
        for (int ch = 0; ch < 2; ch++) { dry[ch].allocate(la.cap + 4); for (int b = 0; b < 3; b++) band[b][ch].allocate(la.cap + 4); }
        rc = std::exp(-1.0 / (0.012 * sr));
        for (Smoother* s : {&x1s, &x2s, &mixS, &outS}) s->setTime(8, sr);
        for (int b = 0; b < 3; b++) for (Smoother* s : {&soS[b], &gS[b], &tS[b], &rS[b], &tuS[b], &ruS[b], &muS[b]}) s->setTime(8, sr);
    }
    int lookAhead() const override { return LookAhead::frames(p.nnNum("look", ott ? LookAhead::kCompMs : LookAhead::kMbandMs), sr, !ott); }
    bool runsOnSilence() const override { return keyL != nullptr; }   // a key reads on while this track is silent

    // the device's knobs as the gain computer's targets (sndMbMap in the app)
    void targets() {
        double x1, x2, mix, out; double T[3], R[3], A[3], L[3], G[3], TU[3], RU[3], MU[3];
        if (ott) {
            const double D = clampd(p.nnNum("depth", 100), 0, 100) / 100, U = clampd(p.nnNum("up", 70), 0, 100) / 100, N = clampd(p.nnNum("down", 75), 0, 100) / 100;
            const double g[3] = {p.nnNum("lo", 0), p.nnNum("mid", 0), p.nnNum("hi", 0)};
            x1 = 120; x2 = 2500; ms = false; solo = 0; mix = D; out = p.nnNum("out", 0); autoMk = true;
            for (int b = 0; b < 3; b++) {
                T[b] = -10 - N * 38; R[b] = 2 + N * 14; A[b] = 3; L[b] = clampd(p.nnNum("time", 120), 1, 1000); G[b] = clampd(g[b], -24, 24);
                TU[b] = -28; RU[b] = 1 + U * 5; MU[b] = U * 18;
            }
        } else {
            x1 = clampd(p.nnNum("x1", 200), 20, 1000); x2 = clampd(p.nnNum("x2", 2500), 200, 16000);
            if (x2 < x1 * 1.5) x2 = x1 * 1.5;
            const JValue& md = p.at("mode"); ms = md.t == JValue::String && md.s == "ms";
            solo = (int)clampd(p.nnNum("solo", 0), 0, 3); mix = 1; out = p.nnNum("out", 0); autoMk = true;
            static const double dA[3] = {20, 15, 8}, dL[3] = {200, 160, 120};
            for (int b = 0; b < 3; b++) {
                char k[4] = {'t', (char)('1' + b), 0, 0};
                T[b] = clampd(p.nnNum(k, -24), -80, 0); k[0] = 'r'; R[b] = clampd(p.nnNum(k, 2), 1, 20);
                k[0] = 'a'; A[b] = clampd(p.nnNum(k, dA[b]), 0.1, 200); k[0] = 'l'; L[b] = clampd(p.nnNum(k, dL[b]), 1, 1000);
                k[0] = 'g'; G[b] = clampd(p.nnNum(k, 0), -24, 24); TU[b] = -100; RU[b] = 1; MU[b] = 0;
            }
        }
        if (!std::isfinite(out)) out = 0;
        out = clampd(out, -48, 24); mix = clampd(mix, 0, 1);
        auto to = [&](Smoother& s, double v) { if (first) s.snap(v); else s.set(v); };
        to(x1s, x1); to(x2s, x2); to(mixS, mix); to(outS, out);
        for (int b = 0; b < 3; b++) {
            const double mk = autoMk ? 0.6 * reduce(0, T[b], R[b], W[b]) : 0;
            to(gS[b], G[b] + mk); to(soS[b], (solo && solo != b + 1) ? 0.0 : 1.0); to(tS[b], T[b]); to(rS[b], R[b]); to(tuS[b], TU[b]); to(ruS[b], RU[b]); to(muS[b], MU[b]);
            if (A[b] != pa[b]) { pa[b] = A[b]; aA[b] = std::exp(-3.0 / (A[b] * 0.001 * sr)); }
            if (L[b] != pl[b]) { pl[b] = L[b]; aR[b] = std::exp(-3.0 / (L[b] * 0.001 * sr)); }
        }
        if (first) { refreshSplit(); first = false; }
    }
    void refreshSplit() {
        const double f1 = x1s.v, f2 = x2s.v;
        if (f1 == lastX1 && f2 == lastX2) return;
        lastX1 = f1; lastX2 = f2;
        for (Split* s : {&sa[0], &sa[1], &sk[0], &sk[1]}) s->set(f1, f2, sr);
    }
    bool dirty = true;
    void set(const JValue& np) override { Processor::set(np); dirty = true; }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty || first) { targets(); dirty = false; }
        la.to(lookAhead());
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : nullptr;
        const int nb = ms ? 2 : 3;
        double a[4], b4[4], u[4], v[4];
        for (int i = 0; i < n; i++) {
            if (x1s.moving() || x2s.moving()) { x1s.tick(); x2s.tick(); if (++xcnt >= 16 || (!x1s.moving() && !x2s.moving())) { xcnt = 0; refreshSplit(); } }
            const double xl = L[i], xr = R ? R[i] : xl;
            double bl[3], br[3], d[3];
            if (ms) {
                bl[0] = br[0] = (xl + xr) * 0.5; bl[1] = (xl - xr) * 0.5; br[1] = -bl[1]; bl[2] = br[2] = 0;
                if (kL) { const double kl = kL[i], kr = kR ? kR[i] : kl; d[0] = std::fabs((kl + kr) * 0.5); d[1] = std::fabs((kl - kr) * 0.5); }
                else { d[0] = std::fabs(bl[0]); d[1] = std::fabs(bl[1]); }
                d[2] = 0;
            } else {
                sa[0].run(xl, a); sa[1].run(xr, b4);
                bl[0] = a[0]; bl[1] = a[1]; bl[2] = a[2]; br[0] = b4[0]; br[1] = b4[1]; br[2] = b4[2];
                const double* U = a; const double* V = b4;
                if (kL) { const double kl = kL[i], kr = kR ? kR[i] : kl; sk[0].run(kl, u); sk[1].run(kr, v); U = u; V = v; }
                d[0] = std::max(std::fabs(U[3]), std::fabs(V[3])); d[1] = std::max(std::fabs(U[1]), std::fabs(V[1])); d[2] = std::max(std::fabs(U[2]), std::fabs(V[2]));
            }
            double gl[3] = {0, 0, 0};
            for (int b = 0; b < 3; b++) {
                const double T = tS[b].tick(), Rr = std::max(1.0, rS[b].tick()), TU = tuS[b].tick(), RU = std::max(1.0, ruS[b].tick()), MU = muS[b].tick(), G = gS[b].tick();
                if (b >= nb) continue;
                const double eb = env[b] * rc, en = d[b] > eb ? d[b] : eb; env[b] = en;
                const double x = en > 1e-9 ? 20.0 * std::log10(en) : -180.0;
                const double net = lift(x, TU, RU, W[b], MU) - reduce(x, T, Rr, W[b]);
                double yy = y[b]; yy = net < yy ? aA[b] * yy + (1 - aA[b]) * net : aR[b] * yy + (1 - aR[b]) * net;
                // without look-ahead a hit arrives together with its detector: what lifts the quiet moment before it lets go at once, so
                // the hit is not lifted too. OTT, whose attack is no setting, also holds back its bands' own gain (up to 10 dB) then: a hit
                // never leaves it louder than it came in. In Multiband Dynamics the front of a hit passes until its attack has turned it down.
                if (la.d == 0) yy = std::min(yy, std::max(net, ott ? std::min(0.0, -G) : 0.0));
                y[b] = yy;
                sumG[b] += yy; if (d[b] > pk[b]) pk[b] = d[b];
                gl[b] = std::pow(10.0, (yy + G) * 0.05);
            }
            dry[0].push(xl); dry[1].push(xr);
            for (int b = 0; b < 3; b++) { band[b][0].push(bl[b]); band[b][1].push(br[b]); }
            const size_t D = (size_t)la.d + 1, W = (size_t)la.was + 1;
            double f = 1; const bool fade = la.fading(f);
            auto at = [&](const DelayLine& l) { const double v = l.at(D); return fade ? l.at(W) + f * (v - l.at(W)) : v; };
            double wl = 0, wr = 0;
            if (ms) { const double M = at(band[0][0]) * gl[0], S = at(band[1][0]) * gl[1]; wl = M + S; wr = M - S; }
            else for (int b = 0; b < 3; b++) { const double g = soS[b].tick() * gl[b]; wl += at(band[b][0]) * g; wr += at(band[b][1]) * g; }
            const double X = mixS.tick(), O = std::pow(10.0, outS.tick() * 0.05), dL = at(dry[0]), dR = at(dry[1]);
            oL[i] = (float)((dL + X * (wl - dL)) * O); oR[i] = (float)((dR + X * (wr - dR)) * O);
        }
        cnt += n;
        if (cnt >= 2048) { for (int b = 0; b < 3; b++) { mG[b] = sumG[b] / cnt; mL[b] = pk[b]; sumG[b] = 0; pk[b] = 0; } cnt = 0; drSeq++; }
    }
    uint32_t drSeq = 0;   // task PW 3: OTT / Multiband: the worklet's report {g:[3] mean gain dB, lv:[3] band peaks}, every 2048 frames here
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; for (int b = 0; b < 3; b++) { o[b] = (float)mG[b]; o[3 + b] = (float)mL[b]; } return 6; }
    void flushTiny() override { for (int b = 0; b < 3; b++) { z(env[b]); z(y[b]); } }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"g1", mG[0]}, {"g2", mG[1]}, {"g3", mG[2]}, {"lv1", mL[0]}, {"lv2", mL[1]}, {"lv3", mL[2]}, {"latency", (double)lookAhead()}};
    }
};

struct Ott : Dyn { explicit Ott(RenderContext& cx) : Dyn(cx, true) {} };
struct Multiband : Dyn { explicit Multiband(RenderContext& cx) : Dyn(cx, false) {} };

}  // namespace mb
}  // namespace al
