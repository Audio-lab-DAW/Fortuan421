// SPDX-License-Identifier: GPL-3.0-or-later
// Butterfly ('bfly', 25 Dec 2026, Ilja's pick I2): chaos as an oscillator, on a leash. A point flies along a chaotic path (the
// wings of the weather model, a folded spiral, a double pendulum; engine/core/chaos.h). Left alone it never comes back to the
// same place, so it has no pitch. Here every cycle of the note pulls it back to where it began: the wave repeats, and the
// note is exactly in tune whatever the path does. Turns says how often it flies round in a cycle, Place where on the path it
// begins, Chaos how long the leash is: short, a clean tone; longer, the cycles differ, growl, and at last fly free.
//
// The sound, and why it is made this way (the lab numbers stand in the pull request):
//   - the flight is worked out by 4th order Runge-Kutta at twice the rate (four times for high notes with many turns), one step
//     a sample, with the exact fraction of a step where a cycle begins;
//   - the pull-back at the end of a cycle would be a corner that folds back (-28 to -57 dB). Two ways to take it out were
//     compared: a band-limited step and slope from a table, and letting the old flight go on for a moment while the new one
//     fades in. Eight samples of that are as clean as the table (both at the limit of the measurement, -88 dB) with no delay,
//     and longer it is a sound of its own: the dial Seam;
//   - left and right see the path from two sides (Width), so the stereo is the path's own and not an effect;
//   - what a cycle holds of steady offset and how big it is are measured cycle by cycle and taken out, so the bass stays whole;
//   - Drive bends by x / sqrt(1 + x^2), whose anti-aliased form is exact and needs no special case, still at the high rate;
//   - Ground is a pure sine beside all of it, past drive and filter.
// A voice renders in pieces of 32 samples from its own first sample: the same bits for every block size.
#include <array>
#include <cstring>
#include "../dsp/al_dsp.h"
#include "../dsp/al_halfband.h"
#include "../dsp/al_v2.h"
#include "../engine/core/chaos.h"
#include "space.h"
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr int CT = 32, NV = 10, VOICES = 8, LN = 8, MOS = 4;
using P8 = chaos::Pack<LN>;
using S8 = chaos::State<P8>;
using al::dsp::V2; using al::dsp::v2;

enum K { CHAOS, PLACE, HEAT, SEAM, VIEW, WIDTH, UNI, DET, SPREAD, DRIVE, CUT, RES, KEY, FENV, FDEC, PENV, FLYR, FLYA, ATT, DEC, SUS, REL, SUB, GLIDE, SPACE, VSENS, TUNE, FINE, GAIN, kN };
struct Glide { double v = 0, t = 0; void go(double c) { v = t + (v - t) * c; if (std::fabs(v - t) < 1e-9) v = t; } };
struct Now { double v[kN]; int path = 0, turns = 1, ft = 0, subo = 1; double pmSt = 0, sr = 48000, bpm = 120; const KeyGlide* kg = nullptr; };

template <class F> inline void byPath(int p, F&& f) {
    if (p == 0) f(std::integral_constant<int, 0>()); else if (p == 1) f(std::integral_constant<int, 1>()); else f(std::integral_constant<int, 2>());
}
inline float smooth5(float u) { return u <= 0.f ? 0.f : u >= 1.f ? 1.f : u * u * u * (u * (u * 6.f - 15.f) + 10.f); }

struct Voice {
    bool on = false, rel = false, kill = false; int key = 60; double vel = .8; unsigned long born = 0;
    KeyPath kp{}; double t = 0, L = 0, killG = 1, note = 60, noteT = 60;
    int os = 2, path = 0, turns = 1, want = 1, lanes = 1; bool fresh = true, change = false; double chG = 1;
    // the flights: A flies now, B is the one before, which goes on until the seam is over
    alignas(16) float A[4][LN] = {}, B[4][LN] = {};
    alignas(16) float ph[LN] = {}, inc[LN] = {}; bool two[LN] = {};
    alignas(16) float mU[LN] = {}, mV[LN] = {}, gn[LN] = {}, tU[LN] = {}, tV[LN] = {}, tG[LN] = {}, sU[LN] = {}, sV[LN] = {}, sE[LN] = {}, cnt[LN] = {}, lU[LN] = {}, lV[LN] = {};
    float own[LN] = {}, from[LN] = {};
    double subPh = 0, subInc = 0, subG = 0, amp = 0, g = 0, k = 1, drv = 0, cth = 1, sth = 0; float x1[2] = {}, dx[2] = {}, dy[2] = {};
    double f1[2][2] = {}, f2[2][2] = {};
    int pos = CT; float o2L[CT * MOS] = {}, o2R[CT * MOS] = {}, sub[CT] = {}; float send = 0;
    float cyc[4] = {};                                            // where the first flight's cycle began, for the picture

    void place(const Now& N, int l, float out[4], double p) const {
        const chaos::Climate c = chaos::climate(path, N.v[HEAT] / 100);
        const double sp = N.v[SPREAD] / 100 * .5; p += sp * own[l]; p = p < 0 ? -p : p > 1 ? 2 - p : p;
        const chaos::State<float> s = chaos::Places::get().start(path, p, c); out[0] = s.a; out[1] = s.b; out[2] = s.c; out[3] = s.d;
    }
    double placeNow(const Now& N, double tt) const {
        const double lf = N.v[FLYA] / 100 * .5 * std::sin(dsp::TAU * N.v[FLYR] * tt), e = N.v[PENV] / 100 * std::exp(-tt / std::max(.004, N.v[FDEC] / 2.5));
        return dsp::clamp(N.v[PLACE] / 100 + lf + e, 0, 1);
    }
    void begin(const Now& N, int ky, double vl, unsigned long b, double fromNote) {
        on = true; rel = kill = change = false; key = ky; vel = vl; born = b; t = 0; killG = chG = L = 1; noteT = ky; note = fromNote; pos = CT; fresh = true;
        amp = subPh = subInc = subG = 0; std::memset(f1, 0, sizeof f1); std::memset(f2, 0, sizeof f2);
        flights(N);
    }
    // sends every flight off, at the place its phase says
    void flights(const Now& N) {
        path = N.path; lanes = std::max(1, std::min(7, (int)std::lround(N.v[UNI])));
        for (int c = 0; c < 2; c++) x1[c] = dx[c] = dy[c] = 0;
        const double f = 440 * std::pow(2.0, (std::max(note, noteT) + N.v[TUNE] - 69) / 12), top = 6500;   // more turns a second than this only cost: their waves are past hearing
        want = N.turns; turns = std::max(1, std::min(N.turns, (int)(top / f)));
        os = f * turns * 48000 / N.sr > 3000 ? 4 : 2;
        for (int l = 0; l < LN; l++) {
            own[l] = l < lanes ? (lanes == 1 ? 0.f : 2.f * l / (lanes - 1) - 1) : 0.f;
            from[l] = l == 0 ? 0.f : (float)(((l * 2654435761u) >> 8) & 0xffff) / 65536.f;
            ph[l] = lanes == 1 ? 0.f : from[l]; two[l] = false; inc[l] = 0; sU[l] = sV[l] = sE[l] = cnt[l] = lU[l] = lV[l] = 0;
        }
        // one cycle flown ahead: how big it is and where its middle lies, and each flight where its phase says
        const double p0 = placeNow(N, 0); const chaos::Climate c = chaos::climate(path, N.v[HEAT] / 100);
        float st[4][LN]; for (int l = 0; l < LN; l++) { float q[4]; place(N, l < lanes ? l : 0, q, p0); for (int i = 0; i < 4; i++) st[i][l] = q[i]; }
        S8 s{P8(st[0]), P8(st[1]), P8(st[2]), P8(st[3])}; std::memcpy(A, st, sizeof A); std::memcpy(B, st, sizeof B); for (int i = 0; i < 4; i++) cyc[i] = st[i][0];
        const int n = (int)std::ceil(1.3f * c.turn / chaos::kStep[path]) * turns; const P8 h((float)(turns * (double)c.turn / n)), kk(c.k), sc(c.scale);
        double u[LN] = {}, v[LN] = {}, e[LN] = {};
        byPath(path, [&](auto pc) {
            constexpr int P = decltype(pc)::value;
            for (int i = 0; i < n; i++) {
                for (int l = 0; l < lanes; l++) if ((float)i / n <= ph[l]) { A[0][l] = s.a.v[l]; A[1][l] = s.b.v[l]; A[2][l] = s.c.v[l]; A[3][l] = s.d.v[l]; }
                P8 x, y; chaos::seen<P, P8>(s, kk, sc, x, y);
                for (int l = 0; l < LN; l++) { u[l] += x.v[l]; v[l] += y.v[l]; e[l] += x.v[l] * x.v[l] + y.v[l] * y.v[l]; }
                s = chaos::rk4<P, P8>(s, h, kk);
            }
        });
        for (int l = 0; l < LN; l++) {
            ph[l] = std::floor(ph[l] * n) / n;                      // the flight stands on a step
            const double a = u[l] / n, b2 = v[l] / n; mU[l] = tU[l] = (float)a; mV[l] = tV[l] = (float)b2; gn[l] = tG[l] = size(e[l] / n - a * a - b2 * b2);
        }
    }
    static float size(double e) { return (float)(1 / std::sqrt(std::max(.004, std::min(e, 1e3)))); }

    template <int P, int W> void fly(const Now& N, int n) {        // n steps at the high rate into o2L, o2R; W flights side by side: 4 or 8
        using Q = chaos::Pack<W>; using S = chaos::State<Q>;
        const chaos::Climate c = chaos::climate(P, N.v[HEAT] / 100); const float T = (float)turns * c.turn;
        const Q kk(c.k), sc(c.scale), one(1.f), half(.5f);
        const float lo = (float)std::pow(N.v[CHAOS] / 100, 1.6), osr = (float)(N.sr * os); const double bal = 1 / std::sqrt(lanes * .5);
        // what holds still for these 32 samples: each flight's pitch, start, place in the picture from left and right
        float most = 0; alignas(16) float di[W], cl[W], sl[W], cr[W], sr[W], seam[W], is[W], st[4][W];
        const double pl = placeNow(N, t), base = note + N.v[TUNE] + N.v[FINE] / 100 + N.pmSt;
        for (int l = 0; l < W; l++) {
            const double dt = N.v[DET] / 100 * own[l] * (1 + .13 * (l & 1)), f = 440 * std::pow(2.0, (base + dt - 69) / 12), i1 = std::min(.12, f / osr);
            if (inc[l] == 0) inc[l] = (float)i1;
            di[l] = ((float)i1 - inc[l]) / n; most = std::max({most, inc[l], (float)i1});
            const double vw = (N.v[VIEW] / 100 + .5 * own[l] * N.v[WIDTH] / 100 * (lanes > 1)) * dsp::PI, d = N.v[WIDTH] / 100 * (lanes > 1 ? .5 : .85);
            const double pan = lanes > 1 ? own[l] * N.v[WIDTH] / 100 * .8 : 0, gl = std::sqrt(1 - pan) * bal, gr = std::sqrt(1 + pan) * bal;
            const bool here = l < lanes;
            cl[l] = here ? (float)(gl * std::cos(vw - d)) : 0; sl[l] = here ? (float)(gl * std::sin(vw - d)) : 0; cr[l] = here ? (float)(gr * std::cos(vw + d)) : 0; sr[l] = here ? (float)(gr * std::sin(vw + d)) : 0;
            seam[l] = std::min(.6f, std::max((float)(N.v[SEAM] / 100 * .6), 8.f * (float)i1)); is[l] = 1 / seam[l];
            float q[4]; place(N, here ? l : 0, q, pl); for (int i = 0; i < 4; i++) st[i][l] = q[i];
        }
        const float step = T * most / chaos::kStep[P]; const int sub = std::max(1, (int)std::ceil(step)); const Q hOf(T / sub); const bool fine = step < .3f;   // (-0.1 dB in the measurements at worst)   // a high note takes its path in several steps a sample
        const Q gc((float)(1 - std::exp(-1 / (.006 * osr)))), dI(di), qcl(cl), qsl(sl), qcr(cr), qsr(sr), iseam(is), m6(6.f), m15(15.f), m10(10.f);
        S a{Q(A[0]), Q(A[1]), Q(A[2]), Q(A[3])}, b{Q(B[0]), Q(B[1]), Q(B[2]), Q(B[3])};
        Q qi(inc), qp(ph), qmU(mU), qmV(mV), qg(gn), qtU(tU), qtV(tV), qtG(tG), qsU(sU), qsV(sV), qsE(sE), qc(cnt), qlU(lU), qlV(lV);
        bool any = false; for (int l = 0; l < W; l++) any |= two[l];
        for (int k_ = 0; k_ < n; k_++) {
            qi = qi + dI; qp = qp + qi;
            const Q h = hOf * qi;
            if (fine) a = chaos::rk2<P, Q>(a, h, kk); else for (int i = 0; i < sub; i++) a = chaos::rk4<P, Q>(a, h, kk);
            if (any) { if (fine) b = chaos::rk2<P, Q>(b, h, kk); else for (int i = 0; i < sub; i++) b = chaos::rk4<P, Q>(b, h, kk); }
            const bool wrap = anyAbove(qp, one);
            alignas(16) float wt[W];
            if (wrap) {
                // the flights whose cycle is over: the old one goes on as b, the new one starts at its place, a part of a step old
                alignas(16) float hb[W]; S s = a; any = true;
                for (int l = 0; l < W; l++) {
                    wt[l] = 1.f; hb[l] = 0; if (!(qp.v[l] >= 1.f)) continue;
                    qp.v[l] -= 1.f; two[l] = true; hb[l] = qp.v[l]; wt[l] = qp.v[l] / qi.v[l];
                    const float e[4] = {a.a.v[l], a.b.v[l], a.c.v[l], a.d.v[l]}; b.a.v[l] = e[0]; b.b.v[l] = e[1]; b.c.v[l] = e[2]; b.d.v[l] = e[3];
                    float z[4]; for (int i = 0; i < 4; i++) {
                        float d = (e[i] - st[i][l]) * lo; if (!(std::fabs(d) < 1e3f)) d = 0;
                        if (P == chaos::Pendulum && i < 2) d -= 6.2831853f * std::floor(d / 6.2831853f + .5f);
                        z[i] = st[i][l] + d;
                    }
                    s.a.v[l] = z[0]; s.b.v[l] = z[1]; s.c.v[l] = z[2]; s.d.v[l] = z[3];
                    if (l == 0) std::memcpy(cyc, z, sizeof cyc);
                }
                const Q h2 = hOf * Q(hb); for (int i = 0; i < sub; i++) s = chaos::rk4<P, Q>(s, h2, kk);
                a = s;                                              // the others took a step of nothing
            }
            Q u, v; chaos::seen<P, Q>(a, kk, sc, u, v);
            if (any) {                                              // the fade is a function of the phase, so it repeats exactly
                Q u2, v2_; chaos::seen<P, Q>(b, kk, sc, u2, v2_);
                Q w = less(qp * iseam, one); alignas(16) float now[W]; w.to(now); any = false;
                for (int l = 0; l < W; l++) { if (!two[l]) w.v[l] = 1.f; else if (now[l] >= 1.f) two[l] = false; else any = true; }
                w = w * w * w * (w * (w * m6 - m15) + m10);
                u = u2 + (u - u2) * w; v = v2_ + (v - v2_) * w;
            }
            const Q xm = half * (u + qlU), ym = half * (v + qlV), em = xm * xm + ym * ym; qlU = u; qlV = v;
            if (wrap) {
                for (int l = 0; l < W; l++) if (wt[l] < 1.f) {      // a cycle is over, a part of a sample ago: it tells its middle and its size
                    const float rest = 1 - wt[l], ic = qi.v[l], ma = (qsU.v[l] + rest * xm.v[l]) * ic, mb = (qsV.v[l] + rest * ym.v[l]) * ic, e = (qsE.v[l] + rest * em.v[l]) * ic;
                    if ((qc.v[l] + rest) * ic > .98f) {             // the very first one may be cut short
                        const float q = 1 - .8f * lo, z = size(e - ma * ma - mb * mb);
                        qtU.v[l] += (ma - qtU.v[l]) * q; qtV.v[l] += (mb - qtV.v[l]) * q; qtG.v[l] += (z - qtG.v[l]) * std::min(q, .35f);
                    }
                    qsU.v[l] = qsV.v[l] = qsE.v[l] = qc.v[l] = 0;
                }
                const Q w(wt); qsU = qsU + w * xm; qsV = qsV + w * ym; qsE = qsE + w * em; qc = qc + w;
            } else { qsU = qsU + xm; qsV = qsV + ym; qsE = qsE + em; qc = qc + one; }
            qmU = qmU + (qtU - qmU) * gc; qmV = qmV + (qtV - qmV) * gc; qg = qg + (qtG - qg) * gc;
            const Q x = (u - qmU) * qg, y = (v - qmV) * qg;
            o2L[k_] = (x * qcl + y * qsl).sum(); o2R[k_] = (x * qcr + y * qsr).sum();
        }
        a.a.to(A[0]); a.b.to(A[1]); a.c.to(A[2]); a.d.to(A[3]); b.a.to(B[0]); b.b.to(B[1]); b.c.to(B[2]); b.d.to(B[3]);
        qi.to(inc); qp.to(ph); qmU.to(mU); qmV.to(mV); qg.to(gn); qtU.to(tU); qtV.to(tV); qtG.to(tG); qsU.to(sU); qsV.to(sV); qsE.to(sE); qc.to(cnt); qlU.to(lU); qlV.to(lV);
    }

    void tick(const Now& N) {
        pos = 0; const double dt = CT / N.sr; const int n = CT * os;
        if (N.kg) N.kg->go(kp, note, noteT, 1 - std::exp(-dt * 5 / std::max(.0005, N.v[GLIDE])));
        else note += (noteT - note) * (1 - std::exp(-dt * 5 / std::max(.0005, N.v[GLIDE]))); if (std::fabs(noteT - note) < 1e-4) note = noteT;
        // another path or number of turns while a note sounds: the flights start anew at a quiet moment, 5 ms down and 5 ms up
        if (N.path != path || N.turns != want) change = true;
        if (change && chG <= 0) { flights(N); change = false; }
        chG = dsp::clamp(chG + (change ? -dt : dt) / .005, 0, 1);
        // the level
        const double sus = N.v[SUS] / 100, att = N.v[ATT];
        if (rel) L *= std::exp(-6.9 * dt / std::max(.004, N.v[REL]));
        else if (t > att || L < sus) L = sus + (L - sus) * std::exp(-dt / (L < sus ? .03 : std::max(.003, N.v[DEC] / 3)));
        if (kill) killG = std::max(0.0, killG - dt / .006);
        const double up = dsp::clamp((t + dt) / std::max(.0014, att), 0, 1);
        const bool last = (rel && L < 2e-5) || killG <= 0;
        const double vs = N.v[VSENS] / 100, lev = last ? 0 : L * killG * smooth5((float)chG) * up * up * (3 - 2 * up) * (1 - vs * .85 * (1 - vel));
        byPath(path, [&](auto pc) { constexpr int P = decltype(pc)::value; if (lanes <= 4) fly<P, 4>(N, n); else fly<P, 8>(N, n); });
        t += dt;
        // drive, at the high rate
        const double dT = std::pow(N.v[DRIVE] / 100, 1.5) * 14; if (fresh) drv = dT;
        if (dT > 1e-4 || drv > 1e-4) {
            const float d0 = (float)drv, dd = (float)((dT - drv) / n);
            for (int c = 0; c < 2; c++) {
                float* o = c ? o2R : o2L; float w = x1[c], d = d0;
                for (int i = 0; i < n; i++) {
                    d += dd; const float m = std::min(1.f, d * 2.f), x = o[i] * (1.f + d) * .7f, y = (x + w) / (std::sqrt(1.f + x * x) + std::sqrt(1.f + w * w)); w = x;
                    o[i] += m * (y * 1.55f / (1.f + .12f * std::min(d, 3.f)) - o[i]);
                }
                x1[c] = w;
            }
        } else { x1[0] = o2L[n - 1] * .7f; x1[1] = o2R[n - 1] * .7f; }
        // what is left of a steady offset (the drive makes one from a lopsided wave), far below the note
        const float dcp = (float)std::exp(-dsp::TAU * std::max(1.0, .03 * 440 * std::pow(2.0, (note - 69) / 12)) / (N.sr * os));
        for (int c = 0; c < 2; c++) { float *o = c ? o2R : o2L, a = dx[c], b = dy[c]; for (int i = 0; i < n; i++) { const float x = o[i]; b = x - a + dcp * b; a = x; o[i] = b; } dx[c] = a; dy[c] = (float)dsp::flush(b); }
        drv = dT;
        // the filter and the level
        const double fe = std::exp(-t / std::max(.004, N.v[FDEC] / 2.5)), oc = N.v[FENV] / 100 * 6 * fe - vs * 1.2 * (1 - vel) + (note + N.pmSt - 60) / 12 * N.v[KEY] / 100;
        const double fc = dsp::clamp(N.v[CUT] * std::exp2(oc), 16, std::min(20000.0, .42 * N.sr * 1.04)), gT = std::tan(dsp::PI * fc / (N.sr * os)), r = N.v[RES] / 100;
        const int ft = N.ft; const double kT = 1 / (.62 + 13 * std::pow(r, 2.4)), kA = ft == 0 ? 1.8478 : kT;   // 24 dB: a calm stage, then one that rings
        if (fresh) { g = gT; k = kT; }
        const double dg = (gT - g) / n, dk = (kT - k) / n, da = (lev - amp) / n, comp = 1 / (1 + .5 * r);
        {
            double G = g, Q = k, A_ = amp; V2 a1 = al::dsp::ld2(f1[0]), a2 = al::dsp::ld2(f1[1]), b1 = al::dsp::ld2(f2[0]), b2 = al::dsp::ld2(f2[1]); const V2 two2 = v2(2.0);
            for (int i = 0; i < n; i++) {
                G += dg; Q += dk; A_ += da; V2 x = v2(o2L[i], o2R[i]); const V2 vg = v2(G);
                if (ft == 0) { const V2 d = v2(1 / (1 + G * (G + kA))), v3 = x - a2, v1 = d * (a1 + vg * v3), w = a2 + vg * v1; a1 = two2 * v1 - a1; a2 = two2 * w - a2; x = w; }
                const V2 d = v2(1 / (1 + G * (G + Q))), v3 = x - b2, v1 = d * (b1 + vg * v3), w = b2 + vg * v1; b1 = two2 * v1 - b1; b2 = two2 * w - b2;
                const V2 y = (ft <= 1 ? w : ft == 2 ? v1 * v2(Q * 1.3) : x - v2(Q) * v1 - w) * v2(A_ * comp);
                o2L[i] = (float)y[0]; o2R[i] = (float)y[1];
            }
            al::dsp::st2(f1[0], a1); al::dsp::st2(f1[1], a2); al::dsp::st2(f2[0], b1); al::dsp::st2(f2[1], b2);
            for (int c = 0; c < 2; c++) for (int i = 0; i < 2; i++) { f1[c][i] = dsp::flush(f1[c][i]); f2[c][i] = dsp::flush(f2[c][i]); }
        }
        g = gT; k = kT; amp = lev;
        // the ground: one pure sine
        const double sT = last ? 0 : lev * N.v[SUB] / 100 * .75;
        if (sT > 1e-7 || subG > 1e-7) {
            const double si = 440 * std::pow(2.0, (note + N.v[TUNE] + N.v[FINE] / 100 + N.pmSt - 12 * N.subo - 69) / 12) / N.sr; if (subInc <= 0) subInc = si;
            const double di = (si - subInc) / CT, ds = (sT - subG) / CT;
            for (int i = 0; i < CT; i++) { subInc += di; subPh += subInc; if (subPh >= 1) subPh -= 1; subG += ds; sub[i] = (float)(subG * std::sin(dsp::TAU * subPh)); }
            subG = sT;
        } else std::memset(sub, 0, sizeof sub);
        fresh = false; if (last) on = false;
    }
};

const char* kDiv[] = {"off", "8", "4", "2", "1", "1/2", "1/4", "1/8", "1/16"};
const double kDivB[] = {0, 32, 16, 8, 4, 2, 1, .5, .25};

class ButterflyInst : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"chaos", "Chaos", "%", 0, 100, 0}, {"place", "Place", "%", 0, 100, 20}, {"heat", "Heat", "%", 0, 100, 40}, {"seam", "Seam", "%", 0, 100, 15}, {"view", "View", "%", 0, 100, 0},
            {"width", "Width", "%", 0, 100, 40}, {"uni", "Unison", "", 1, 7, 1}, {"det", "Detune", "ct", 0, 60, 12}, {"spread", "Spread", "%", 0, 100, 10},
            {"drive", "Drive", "%", 0, 100, 0}, {"cut", "Bright", "Hz", 30, 20000, 6000}, {"res", "Resonance", "%", 0, 100, 10}, {"ktrk", "Key track", "%", 0, 100, 40},
            {"fenv", "Sweep", "%", -100, 100, 0}, {"fdec", "Sweep time", "s", .01, 10, .5}, {"penv", "Place sweep", "%", -100, 100, 0}, {"flyr", "Fly rate", "Hz", .02, 12, .2}, {"flya", "Fly", "%", 0, 100, 0},
            {"att", "Attack", "s", .001, 10, .005}, {"dec", "Decay", "s", .01, 10, .6}, {"sus", "Sustain", "%", 0, 100, 80}, {"rel", "Release", "s", .01, 15, .3},
            {"sub", "Ground", "%", 0, 100, 0}, {"glide", "Glide", "s", 0, 4, 0}, {"space", "Space", "%", 0, 100, 15}, {"vsens", "Velocity", "%", 0, 100, 50},
            {"tune", "Tune", "st", -24, 24, 0}, {"fine", "Fine", "ct", -100, 100, 0}, {"gain", "Volume", "dB", -24, 12, 0}};
        return P;
    }
    ButterflyInst() { for (const ParamInfo& q : params()) vals_[q.key] = q.def; }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "path") path_ = v == "spiral" ? 1 : v == "pend" ? 2 : 0;
        else if (key == "turns") { const int n = std::atoi(v.c_str()); turns_ = n >= 1 && n <= 12 ? n : 1; }
        else if (key == "ft") ft_ = v == "lp12" ? 1 : v == "bp" ? 2 : v == "hp" ? 3 : 0;
        else if (key == "subo") subo_ = v == "0" ? 0 : v == "2" ? 2 : 1;
        else if (key == "play") mono_ = v == "mono";
        else if (key == "flys") { flyB_ = 0; for (int i = 0; i < 9; i++) if (v == kDiv[i]) flyB_ = kDivB[i]; }
    }
    bool liveText(const std::string& key, const std::string&) const override { return key == "path" || key == "turns" || key == "ft" || key == "subo" || key == "play" || key == "flys"; }
    int drRead(float* o, uint32_t& seq) const override { if (!seq_) return 0; seq = seq_; std::memcpy(o, dr_, sizeof dr_); return kSay; }

protected:
    void reset() override {
        (void)chaos::Places::get();
        for (Voice& v : v_) { v.on = false; v.pos = CT; }
        room_.prepare(sr_); pitchModReset(); settle(); age_ = 0; seq_ = 0; nh_ = 0; left_ = 0; pmSt_ = 0; say_ = 0; lastNote_ = -1;
        for (auto& h : d4_) h.reset();
        for (auto& h : d2_) h.reset();
        still_ = true;
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < kN; i++) g_[i].v = g_[i].t = p(P[i].key); gain_ = gainT(); space_ = p("space") / 100; wet_ = space_ > 0; }
    void changed(const std::string& key) override { const auto& P = params(); for (int i = 0; i < kN; i++) if (P[i].key == key) { g_[i].t = p(key); return; } }

    void onNoteOn(int pitch, double vel) override {
        for (int i = 0; i < nh_; i++) if (held_[i] == pitch) { for (int j = i + 1; j < nh_; j++) held_[j - 1] = held_[j]; nh_--; break; }
        if (nh_ < 32) held_[nh_++] = pitch;
        fill();
        const double was = lastNote_ >= 0 && g_[GLIDE].t > .001 ? lastNote_ : pitch; lastNote_ = pitch;
        if (mono_) for (Voice& v : v_) if (v.on && !v.rel && !v.kill) { v.noteT = pitch; v.key = pitch; if (g_[GLIDE].t < .001) v.note = pitch; return; }   // legato: the flight goes on
        int busy = 0; Voice* old = nullptr;
        for (Voice& v : v_) if (v.on && !v.kill) { if (v.key == pitch || mono_) { v.kill = true; continue; } busy++; if (!old || (v.rel && !old->rel) || (v.rel == old->rel && v.born < old->born)) old = &v; }
        if (busy >= VOICES && old) old->kill = true;
        Voice* b = nullptr; for (Voice& v : v_) if (!v.on && v.pos >= CT) { b = &v; break; }
        if (!b) { b = &v_[0]; for (Voice& v : v_) if (v.killG < b->killG) b = &v; }
        b->begin(now_, pitch, vel, ++age_, was); still_ = false;
    }
    void onNoteOff(int pitch) override {
        for (int i = 0; i < nh_; i++) if (held_[i] == pitch) { for (int j = i + 1; j < nh_; j++) held_[j - 1] = held_[j]; nh_--; break; }
        if (mono_ && nh_) { for (Voice& v : v_) if (v.on && !v.rel && !v.kill && v.key == pitch) { v.key = held_[nh_ - 1]; v.noteT = v.key; lastNote_ = v.key; if (g_[GLIDE].t < .001) v.note = v.key; } return; }
        for (Voice& v : v_) if (v.on && v.key == pitch) v.rel = true;
    }
    void onAllOff() override { nh_ = 0; for (Voice& v : v_) if (v.on) v.rel = v.kill = true; }

    void renderSpan(float* L, float* R, int n) override {
        double send[CT], ret[CT];
        for (int i = 0; i < n;) {
            bool any = false; for (Voice& v : v_) any |= v.on || v.pos < CT;
            if (!any && !room_.ringing() && still_) { for (int q = i; q < n; q++) { L[q] = R[q] = 0; pitchMod(sr_); } left_ = 0; pmSt_ = 0; for (Glide& g : g_) g.v = g.t; return; }
            if (left_ <= 0) { look(); left_ = CT; }
            int m = std::min(n - i, left_);
            for (Voice& v : v_) if (v.on || v.pos < CT) m = std::min(m, v.pos < CT ? CT - v.pos : CT);
            for (int q = 0; q < m * 4; q++) w4_[0][q] = w4_[1][q] = 0;
            for (int q = 0; q < m * 2; q++) w2_[0][q] = w2_[1][q] = 0;
            for (int q = 0; q < m; q++) sb_[q] = 0;
            for (Voice& v : v_) {
                if (v.pos >= CT) { if (!v.on) continue; fill(); v.tick(now_); }
                float *dl = v.os == 4 ? w4_[0] : w2_[0], *dr = v.os == 4 ? w4_[1] : w2_[1]; const float *sl = v.o2L + v.pos * v.os, *sr = v.o2R + v.pos * v.os;
                for (int q = 0; q < m * v.os; q++) { dl[q] += sl[q]; dr[q] += sr[q]; }
                for (int q = 0; q < m; q++) sb_[q] += v.sub[v.pos + q];
                v.pos += m; if (v.os == 4) four_ = (long)(.05 * sr_);
            }
            double pm = 1; for (int q = 0; q < m; q++) pm = pitchMod(sr_);
            pmSt_ = pm == 1 ? 0 : 12 * std::log2(pm);
            double pk = 0;
            for (int c = 0; c < 2; c++) {
                float* o = (c ? R : L) + i;
                if (four_ > 0) for (int q = 0; q < m * 2; q++) w2_[c][q] += (float)d4_[c].down(w4_[c][q * 2], w4_[c][q * 2 + 1]);
                for (int q = 0; q < m; q++) { const double y = d2_[c].down(w2_[c][q * 2], w2_[c][q * 2 + 1]); pk = std::max(pk, std::fabs(y)); o[q] = (float)(y + sb_[q]); }
            }
            if (four_ > 0) { four_ -= m; if (four_ <= 0) for (auto& h : d4_) h.reset(); }
            if (!any && pk < 1e-9) { still_ = true; for (auto& h : d2_) h.reset(); for (auto& h : d4_) h.reset(); four_ = 0; }
            for (int q = 0; q < m; q++) { wet_ += ((g_[SPACE].t > 0) - wet_) * kc_; send[q] = .7 * wet_ * wet_ * (L[i + q] + R[i + q]); space_ += (g_[SPACE].t / 100 - space_) * kc_; ret[q] = space_ < 1e-5 ? 0 : space_ * 1.2; }
            room_.process(send, ret, L + i, R + i, m);
            const double gt = gainT();
            for (int q = 0; q < m; q++) { gain_ += (gt - gain_) * kc_; L[i + q] *= (float)gain_; R[i + q] *= (float)gain_; }
            i += m; left_ -= m; tell(m);
        }
    }

private:
    double gainT() const { return std::pow(10.0, p("gain") / 20) * .22; }
    void look() { const double c = std::exp(-CT / (.012 * sr_)); kc_ = 1 - std::exp(-1 / (.01 * sr_)); for (Glide& g : g_) g.go(c); }
    void fill() {
        for (int i = 0; i < kN; i++) now_.v[i] = g_[i].v;
        now_.v[UNI] = g_[UNI].t; if (flyB_ > 0) now_.v[FLYR] = bpm_ / 60 / flyB_;
        now_.kg = keyGlide(); now_.path = path_; now_.turns = turns_; now_.ft = ft_; now_.subo = subo_; now_.pmSt = pmSt_; now_.sr = sr_; now_.bpm = bpm_;
    }
    // for the picture, which flies the same path from there (chaos.h): the newest note's loudness, path, turns, heat, place and where its cycle began
    void tell(int m) {
        if ((say_ -= m) > 0) return;
        say_ = (long)(sr_ / 40);
        const Voice* b = nullptr; for (const Voice& v : v_) if (v.on && (!b || v.born > b->born)) b = &v;
        if (!b) return;
        const float o[kSay] = {(float)b->amp, (float)b->path, (float)b->turns, (float)(now_.v[HEAT] / 100), (float)b->placeNow(now_, b->t), b->cyc[0], b->cyc[1], b->cyc[2], b->cyc[3]};
        std::memcpy(dr_, o, sizeof o); seq_++;
    }

    Voice v_[NV]; std::array<Glide, kN> g_; Now now_{}; SpaceRoom room_; al::dsp::HalfLite d4_[2]; al::dsp::Half d2_[2];
    float w4_[2][CT * 4] = {}, w2_[2][CT * 2] = {}, sb_[CT] = {}; long four_ = 0; bool still_ = true;
    double gain_ = 1, space_ = 0, wet_ = 0, kc_ = .01, pmSt_ = 0, lastNote_ = -1, flyB_ = 0; long say_ = 0; int left_ = 0, nh_ = 0, held_[32] = {};
    int path_ = 0, turns_ = 1, ft_ = 0, subo_ = 1; bool mono_ = false;
    unsigned long age_ = 0; static constexpr int kSay = 9; float dr_[kSay] = {}; uint32_t seq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("bfly", ButterflyInst);

}  // namespace inst
}  // namespace al
