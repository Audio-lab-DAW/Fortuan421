// SPDX-License-Identifier: GPL-3.0-or-later
// Rosetta, the two-part synth ('meldo', 25 Dec 2026, Ilja's picks on the page "Two sounds in one"): two whole sounds, A and B, in one note, and
// one dial, Melt, that turns one into the other. Each half has one of sixteen engines (engine/core/macro_osc.h) with two dials, one of
// nine filters (engine/core/voice_filt.h) and its own envelope that can loop.
//
//   Melt     four ways: a fade; low tones from A and high ones from B; A begins and B goes on; A opens B
//            how hard and how long a key is held may move it (Harder, Longer), so may an LFO or anything in the table
//   A into B A bends B's pitch, multiplies it, starts it anew or folds together with it
//   Keys     low keys play A and high keys B, with a soft border
//   Movement two LFOs up to 200 Hz with a workshop (engine/core/lfo_shop.h) behind each, the second may copy the first with one
//            difference; an envelope that loops; a table of 16 connections. Spread is a source: each copy of a note gets its own amount
//   In key   pitch movement, glide, the copies of a note and the strings of a filter can stand on the song's notes (song_notes.h)
//
// The sound: both halves run at twice the rate, so what one does to the other has room; Drive bends by x / sqrt(1 + x^2), whose
// anti-aliased form is exact. A voice renders in pieces of 32 samples from its own first sample, or of 16 while an LFO runs faster than
// 25 Hz: the same bits for every block size, and an LFO of 200 Hz is still smooth.
#include <array>
#include <cstring>
#include "../dsp/al_dsp.h"
#include "../dsp/al_halfband.h"
#include "../engine/core/lfo_shop.h"
#include "../engine/core/macro_osc.h"
#include "../engine/core/song_notes.h"
#include "../engine/core/voice_filt.h"
#include "space.h"
#include "inst_dsp.h"
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr int CT = 32, NV = 10, VOICES = 8, COPIES = 4, SLOTS = 16;

// the dials of a half, twice; then what both share
enum H { X, Y, OCT, SEMI, FINE, CUT, RES, THIRD, LEV, PAN, ATT, DEC, SUS, REL, nH };
enum K { A0 = 0, B0 = nH, MELT = 2 * nH, HARDER, LONGER, AFTER, INTO, ZKEY, ZSOFT, UNI, DET, WIDTH, GLIDE, L1R, L1A, L1P, L1Q, L2R, L2A, L2P, L2Q, MATT, MDEC, MSUS, MREL, DRIVE, TONE, SPACE, VSENS, TUNE, GAIN, MA, kN = MA + SLOTS };
enum Src { sNone, sLfo1, sLfo2, sEnv, sVel, sKey, sTime, sSpread, sRandom, sWheel, sPress, sSlide, sEnvA, sEnvB, kSrc };
enum Tgt { tNone, tPitch, tPitchA, tPitchB, tAx, tAy, tBx, tBy, tMelt, tInto, tCutA, tCutB, tResA, tResB, tThirdA, tThirdB, tLevA, tLevB, tPan, tRate1, tRate2, tDrive, kTgt };
enum Wave { wSine, wTri, wSaw, wSquare, wShop };                  // wShop and up: the shapes of the workshop

struct Glide { double v = 0, t = 0; void go(double c) { v = t + (v - t) * c; if (std::fabs(v - t) < 1e-9) v = t; } };
struct Switches {
    int eng[2] = {MacroOsc::Shape, MacroOsc::Bend}, filt[2] = {VoiceFilt::Clean, VoiceFilt::Clean}, loop[3] = {0, 0, 0};
    int way = 0, into = 0, wave[2] = {wSine, wTri}, tool[2][2] = {}, copy = 0; double sync[2] = {0, 0}; bool free_[2] = {false, false};
    int from[SLOTS] = {}, to[SLOTS] = {}; bool zone = false, stackKey = false, glideKey = false, pitchKey = false, mono = false, notes = true;
};
struct Now { double v[kN]; Switches w; double pmSt = 0, sr = 48000, bpm = 120, beat = 0, wheel = 0, press = 0, slide = 0; bool rolling = false; uint16_t mask = 0xFFF; };

inline double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
inline double soft01(double u) { u = clamp01(u); return u * u * (3 - 2 * u); }

// attack, decay, sustain, release; or round and round while the key is down
struct Env {
    double L = 0, t = 0, from = 0; int st = 0;                    // 0 attack, 1 decay, 2 release
    void start(double at = 0) { L = from = at; t = 0; st = 0; }
    void off() { if (st != 2) { st = 2; from = L; t = 0; } }
    // loop 1: attack and decay again and again; 2: the same, down to nothing each time, whatever Sustain says
    double step(double dt, double a, double d, double s, double r, int loop) {
        t += dt;
        if (st == 2) { L = from * std::exp(-6.9 * t / std::max(.003, r)); return L; }
        const double low = loop == 2 ? 0 : s;
        if (st == 0) { if (t < a) { const double u = t / a; L = from + (1 - from) * u * (1.6 - .6 * u); return L; } t -= a; st = 1; }
        const double q = std::max(.003, d);
        if (loop && t >= q) { t = std::fmod(t, a + q); const double e = low + (1 - low) * std::exp(-5.0); from = e; if (t < a) { st = 0; const double u = t / a; L = from + (1 - from) * u * (1.6 - .6 * u); return L; } t -= a; }
        L = low + (1 - low) * std::exp(-5 * t / q); return L;
    }
};

double waveAt(int w, double x, double a, unsigned seed) {
    const double k = std::floor(x), p = x - k;
    switch (w) {
        case wSine: return std::sin(dsp::TAU * p);
        case wTri: return p < .25 ? 4 * p : p < .75 ? 2 - 4 * p : 4 * p - 4;
        case wSaw: return 1 - 2 * p;
        case wSquare: return p < .5 ? 1 : -1;
        default: return shop::shape(w - wShop, p, (long long)k, a, seed);
    }
}

struct Lfo {
    double x = 0, v = 0; shop::Run run;
    void start(double at) { x = at; v = 0; run.reset(); }
};

struct Copy {
    MacroOsc osc[2]; VoiceFilt filt[2]; float cross[8] = {}; float lev[2][2] = {}, into = 0; float open = 0, cg = 0; double keySt = 0, keyB = 0; bool fresh = true;
};

struct Voice {
    bool on = false, rel = false, kill = false; int key = 60; double vel = .8; unsigned long born = 0;
    double t = 0, killG = 1, note = 60, noteT = 60, rnd = 0, keyed = 60; uint32_t seed = 1;
    Env amp[2], mod; Lfo lfo[2]; std::array<Copy, COPIES> c; int copies = 1, len = CT, pos = CT; bool fresh = true;
    double x1[2] = {}, tg = 0, drv = 1; float tz[2][2] = {}; double tl = 1, th = 0;
    float oL[CT * 2] = {}, oR[CT * 2] = {}; double loud = 0, meltNow = 0, seenX[4] = {}, seenC[2] = {}, seenInto = 0;

    void prepare(double sr) { for (Copy& q : c) for (int h = 0; h < 2; h++) { q.filt[h].prepare(sr * 2); q.osc[h].start(sr * 2, 1); } }
    void begin(const Now& N, int k, double vl, unsigned long b, double fromNote) {
        on = true; rel = kill = false; key = k; vel = vl; born = b; t = 0; killG = 1; noteT = k; note = keyed = fromNote; pos = len = CT; fresh = true;
        seed = shop::num((long long)b * 7919 + k * 31); rnd = shop::toss(seed, 5);
        for (Env& e : amp) e.start(); mod.start();
        for (int i = 0; i < 2; i++) lfo[i].start(free(N, i));
        copies = std::max(1, std::min(COPIES, (int)std::lround(N.v[UNI])));
        for (int i = 0; i < COPIES; i++) { Copy& q = c[(size_t)i]; for (int h = 0; h < 2; h++) { q.osc[h].start(N.sr * 2, seed * 13u + (uint32_t)(i * 2 + h) * 101u + 1u); q.filt[h].start(); } std::memset(q.cross, 0, sizeof q.cross); q.open = 0; q.cg = 0; q.keySt = 0; q.fresh = true; }
        toneOn = false; std::fill(last, last + kSrc, 0.0); x1[0] = x1[1] = 0; std::memset(tz, 0, sizeof tz); tg = 0; loud = 0;
    }
    // where an LFO that runs on with the song stands now, in turns
    double free(const Now& N, int i) const {
        if (!N.w.free_[i] || N.w.wave[i] == wShop + shop::RAMP) return 0;
        const double beats = N.w.sync[i] > 0 ? N.beat / N.w.sync[i] : N.beat * 60 / N.bpm * N.v[i ? L2R : L1R]; return beats;
    }

    void tick(const Now& N) {                                     // the next `len` samples, at twice the rate, into oL and oR
        const Switches& W = N.w; const double* V = N.v; pos = 0;
        bool fast = false; double rate[2]; for (int i = 0; i < 2; i++) { rate[i] = W.sync[i] > 0 ? N.bpm / 60 / W.sync[i] : V[i ? L2R : L1R]; }
        double src[kSrc] = {}; bool wants[kTgt] = {}; for (int s = 0; s < SLOTS; s++) if (V[MA + s] != 0 && W.from[s]) wants[W.to[s]] = true;
        // the movement that belongs to the note
        for (int i = 0; i < 2; i++) { const double o = extra(N, i ? tRate2 : tRate1); if (o != 0) rate[i] = std::min(200.0, std::max(.01, rate[i] * std::exp2(4 * o))); fast |= rate[i] > 25; }
        len = fast ? CT / 2 : CT; const int n = len, m = n * 2; const double dt = n / N.sr;
        t += dt;
        const double envA = amp[0].step(dt, V[A0 + ATT], V[A0 + DEC], V[A0 + SUS] / 100, V[A0 + REL], W.loop[0]), envB = amp[1].step(dt, V[B0 + ATT], V[B0 + DEC], V[B0 + SUS] / 100, V[B0 + REL], W.loop[1]);
        const double env = mod.step(dt, V[MATT], V[MDEC], V[MSUS] / 100, V[MREL], W.loop[2]);
        for (int i = 0; i < 2; i++) {
            Lfo& l = lfo[i]; const double dx = rate[i] * dt; l.x += dx; const bool cp = i == 1 && W.copy > 0; const int j = cp ? 0 : i;
            if (cp) l.x = W.copy == 1 ? lfo[0].x - .25 : W.copy == 3 ? lfo[0].x * 2 : lfo[0].x;      // the first one again: a quarter later, upside down or twice as fast
            shop::Par p; p.f[0] = W.tool[j][0]; p.f[1] = W.tool[j][1]; p.a[0] = V[j ? L2P : L1P] / 100; p.a[1] = V[j ? L2Q : L1Q] / 100; p.seed = 11u + (unsigned)j; if (W.wave[j] == wShop + shop::WANDER) p.round = 4;
            l.v = waveAt(W.wave[j], l.x, V[j ? L2A : L1A] / 100, 3u + (unsigned)j); if (p.on()) l.v = l.run.step(l.v, l.x, cp ? dx * (W.copy == 3 ? 2 : 1) * rate[0] / std::max(1e-6, rate[1]) : dx, p);
            if (cp && W.copy == 2) l.v = -l.v;
        }
        src[sLfo1] = lfo[0].v; src[sLfo2] = lfo[1].v; src[sEnv] = env; src[sVel] = vel; src[sKey] = (key - 60) / 36.0; src[sTime] = 1 - std::exp(-t / 1.2); src[sRandom] = rnd;
        src[sWheel] = N.wheel; src[sPress] = N.press; src[sSlide] = N.slide; src[sEnvA] = envA; src[sEnvB] = envB; for (int i = 0; i < kSrc; i++) last[i] = src[i];
        // the note: glide, in steps of the key when asked for
        const double gl = V[GLIDE]; note = gl < .002 ? noteT : noteT + (note - noteT) * std::exp(-dt * 4.6 / gl); if (std::fabs(note - noteT) < 1e-4) note = noteT;
        double base = note; if (W.glideKey && note != noteT) base = SongNotes::snap((int)std::lround(note), scale(N, noteT)); keyed = base + (keyed - base) * std::exp(-dt / .004); if (fresh || !W.glideKey) keyed = base;
        if (kill) killG = std::max(0.0, killG - dt / .006);
        const bool dead = killG <= 0 || (rel && envA < 2e-5 && envB < 2e-5);
        const double vs = V[VSENS] / 100, vg = 1 - vs * .9 * (1 - vel), all = dead ? 0 : killG * vg / std::sqrt((double)copies);
        std::memset(oL, 0, sizeof(float) * (size_t)m); std::memset(oR, 0, sizeof(float) * (size_t)m);
        double drvX = 0;
        for (int i = 0; i < copies; i++) {
            Copy& C = c[(size_t)i]; const double own = copies == 1 ? 0 : 2.0 * i / (copies - 1) - 1; src[sSpread] = own;
            double d[kTgt] = {}; for (int s = 0; s < SLOTS; s++) { const double am = V[MA + s]; if (am == 0) continue; d[W.to[s]] += src[W.from[s]] * am / 100; }
            // the copies of a note: beside it, or on other notes of the key
            double st = 0; if (copies > 1) { if (W.stackKey) { static const int F[COPIES] = {0, 1, -1, 2}; const int q = (int)std::lround(keyed); st = SongNotes::walk(q, F[i] * (1 + (int)std::lround(V[DET] / 100 * 6)), scale(N, noteT)) - q + .03 * own; } else st = V[DET] / 100 * own * (1 + .11 * (i & 1)); }
            const double meltD = V[MELT] / 100 + V[HARDER] / 100 * (vel - .5) + V[LONGER] / 100 * soft01(t / std::max(.01, V[AFTER])) + d[tMelt], melt = clamp01(meltD);
            double into = clamp01(V[INTO] / 100 + d[tInto]);
            // how loud each half is
            double g[2]; float split = 0;
            if (W.way == 2) { const double T = melt <= .001 ? 1e9 : melt >= .999 ? 0 : .02 * std::pow(200.0, 1 - melt), u = T >= 1e9 ? 0 : T <= 0 ? 1 : soft01((t - T * .5) / T); g[0] = std::cos(u * dsp::PI / 2); g[1] = std::sin(u * dsp::PI / 2); }
            else if (W.way == 1) { g[0] = melt >= 1 ? 0 : 1; g[1] = melt <= 0 ? 0 : 1; split = (float)(24 * std::pow(900.0, 1 - melt)); }
            else { g[0] = std::cos(melt * dsp::PI / 2); g[1] = std::sin(melt * dsp::PI / 2); }
            if (W.zone) { const double u = clamp01((noteT - V[ZKEY]) / std::max(.5, V[ZSOFT]) + .5); g[0] *= std::cos(u * dsp::PI / 2); g[1] *= std::sin(u * dsp::PI / 2); }
            float buf[2][CT * 2]; const bool hear[2] = {g[0] > 0 || C.lev[0][0] != 0 || C.lev[0][1] != 0, g[1] > 0 || C.lev[1][0] != 0 || C.lev[1][1] != 0};
            const bool needA = into > 0 || C.into > 0 || W.way == 3;
            for (int h = 0; h < 2; h++) {
                const int o = h ? B0 : A0; float* b = buf[h];
                if (!hear[h] && !(h == 0 && needA && hear[1])) { std::memset(b, 0, sizeof(float) * (size_t)m); continue; }
                double q = keyed + st + V[TUNE] + 12 * std::lround(V[o + OCT]) + V[o + SEMI] + V[o + FINE] / 100 + N.pmSt;
                const double pd = 12 * (d[tPitch] + d[h ? tPitchB : tPitchA]);
                if (pd != 0 || (wants[tPitch] || wants[h ? tPitchB : tPitchA])) {
                    if (W.pitchKey) { const int r = (int)std::lround(q); const double to = SongNotes::snap((int)std::lround(q + pd), scale(N, noteT)) - SongNotes::snap(r, scale(N, noteT)); double& k = h ? C.keyB : C.keySt; k = C.fresh ? to : to + (k - to) * std::exp(-dt / .003); q += k; }
                    else q += pd;
                }
                const double hz = std::min(N.sr * .42, SongNotes::hz(std::max(-20.0, q)));
                MacroOsc::In in; in.engine = W.eng[h]; in.x = (float)clamp01(V[o + X] / 100 + d[h ? tBx : tAx]); in.y = (float)clamp01(V[o + Y] / 100 + d[h ? tBy : tAy]); in.hz = hz; in.note = q; in.mask = N.mask;
                if (h == 1 && into > 0) { if (W.into == 0) { in.bend = buf[0]; in.bendAmt = (float)(into * into * 12); } else if (W.into == 2) in.sync = buf[0]; }
                C.osc[h].render(in, b, m);
                seenX[h * 2] = in.x; seenX[h * 2 + 1] = in.y;
            }
            // what A does to B, before the filters
            const float i0 = C.fresh ? (float)into : C.into, di = ((float)into - i0) / (float)m;
            if ((W.into == 1 || W.into == 3) && (i0 > 0 || into > 0)) for (int k = 0; k < m; k++) {
                const float a = i0 + di * (float)(k + 1), u = buf[0][k], v = buf[1][k];
                if (W.into == 1) buf[1][k] = v + a * (2.6f * u * v - v);
                else { const float z = (v + u * a) * (1 + 5 * a), f = z - 2.f * std::floor(.5f * z + .5f); buf[1][k] = v + std::min(1.f, a * 3) * ((((int)std::floor(.5f * z + .5f) & 1) ? -f : f) * .42f - v); }
            }
            C.into = (float)into;
            for (int h = 0; h < 2; h++) if (hear[h] || (h == 0 && W.way == 3)) {
                const int o = h ? B0 : A0; VoiceFilt::Set s; s.type = W.filt[h]; s.hz = (float)std::min(20000.0, std::max(20.0, V[o + CUT] * std::exp2(6 * d[h ? tCutB : tCutA]))); s.res = (float)clamp01(V[o + RES] / 100 + d[h ? tResB : tResA]);
                s.third = (float)clamp01(V[o + THIRD] / 100 + d[h ? tThirdB : tThirdA]); s.note = noteT; s.mask = N.mask; C.filt[h].process(buf[h], m, s); seenC[h] = s.hz;
            }
            // low tones from A, high ones from B
            if (W.way == 1) {
                const float g1 = edge::qtan((float)(dsp::PI * std::min(.42, split / (N.sr * 2)))), k = 1.41421356f; if (C.cg == 0) C.cg = g1; const float dg = (g1 - C.cg) / (float)m; float q = C.cg; float* z = C.cross;
                auto sv = [&](float* s, float x, float& lo, float& hi) { const float a1 = 1.f / (1.f + q * (q + k)), v3 = x - s[1], v1 = a1 * (s[0] + q * v3), v2 = s[1] + q * v1; s[0] = 2.f * v1 - s[0]; s[1] = 2.f * v2 - s[1]; lo = v2; hi = x - k * v1 - v2; };
                for (int j = 0; j < m; j++) { q += dg; float a, b; sv(z, buf[0][j], a, b); sv(z + 2, a, buf[0][j], b); sv(z + 4, buf[1][j], a, b); sv(z + 6, b, a, buf[1][j]); }
                C.cg = g1; for (float& s : C.cross) if (std::fabs(s) < 1e-18f) s = 0;
            }
            if (W.way == 3) {                                     // A opens B: B is as loud as A is right now
                const float up = (float)(1 - std::exp(-1 / (.0015 * N.sr * 2))), dn = (float)(1 - std::exp(-1 / (.045 * N.sr * 2))), ea = (float)envA; float e = C.open;
                for (int j = 0; j < m; j++) { const float a = std::fabs(buf[0][j]) * ea; e += (a - e) * (a > e ? up : dn); buf[1][j] *= std::min(1.6f, e * 4.5f); } C.open = e < 1e-9f ? 0 : e;
            }
            // each half's loudness and place, then together
            const double wd = V[WIDTH] / 100 * own * .9;
            for (int h = 0; h < 2; h++) if (hear[h]) {
                const int o = h ? B0 : A0; const double p = std::max(-1.0, std::min(1.0, V[o + PAN] / 100 + d[tPan] + wd)), e = W.way == 3 && h ? 1 : h ? envB : envA;
                const double gg = all * e * g[h] * std::max(0.0, std::min(2.0, std::pow(V[o + LEV] / 100, 1.5) * (1 + d[h ? tLevB : tLevA])));
                const float l1 = (float)(gg * std::sqrt(1 - p)), r1 = (float)(gg * std::sqrt(1 + p)); float l = C.lev[h][0], r = C.lev[h][1]; const float dl = (l1 - l) / (float)m, dr = (r1 - r) / (float)m;
                for (int j = 0; j < m; j++) { l += dl; r += dr; oL[j] += buf[h][j] * l; oR[j] += buf[h][j] * r; } C.lev[h][0] = l1; C.lev[h][1] = r1;
            }
            C.fresh = false; drvX += d[tDrive] / copies; if (i == 0) { meltNow = melt; seenInto = into; }
        }
        // Drive and Tone belong to the note, so a chord stays clean
        const double dv = clamp01(V[DRIVE] / 100 + drvX), d1 = 1 + 30 * dv * dv, d0 = fresh ? d1 : drv; float* o[2] = {oL, oR};
        if (d0 > 1.0001 || d1 > 1.0001) for (int ch = 0; ch < 2; ch++) {
            double x = x1[ch], F = std::sqrt(1 + x * x); const double wet = std::min(1.0, (std::max(d0, d1) - 1) * 4);
            for (int j = 0; j < m; j++) { const double k = d0 + (d1 - d0) * (j + 1) / m, y = o[ch][j] * k * 1.6, G = std::sqrt(1 + y * y), s = (y + x) / (G + F); o[ch][j] = (float)(o[ch][j] + wet * (s / (1.6 * std::pow(k, .62)) - o[ch][j])); x = y; F = G; }
            x1[ch] = x;
        }
        drv = d1;
        const double tn = V[TONE] / 100, f = tn < 0 ? 20000 * std::pow(.008, -tn) : 16 * std::pow(180.0, tn), gT = std::tan(dsp::PI * std::min(.4, f / (N.sr * 2))); const double lT = tn < 0 ? 1 : 0;
        if (tg == 0) { tg = gT; tl = lT; }
        if (std::fabs(tn) > .004 || std::fabs(tl - lT) > 1e-3 || toneOn) {
            const double tw = std::fabs(tn) > .004 ? 1 : 0, w0 = fresh ? tw : th, dg = (gT - tg) / m, dl = (lT - tl) / m, dw = (tw - w0) / m;
            for (int ch = 0; ch < 2; ch++) { float* z = tz[ch]; double g_ = tg, l_ = tl, w_ = w0; for (int j = 0; j < m; j++) { g_ += dg; l_ += dl; w_ += dw; const float x = o[ch][j], q = (float)g_, a1 = 1.f / (1.f + q * (q + 1.3f)), v3 = x - z[1], v1 = a1 * (z[0] + q * v3), v2 = z[1] + q * v1; z[0] = 2.f * v1 - z[0]; z[1] = 2.f * v2 - z[1]; const float hi = x - 1.3f * v1 - v2; o[ch][j] = x + (float)w_ * ((float)l_ * v2 + (1 - (float)l_) * hi - x); } for (int j = 0; j < 2; j++) if (std::fabs(z[j]) < 1e-18f) z[j] = 0; }
            th = tw; toneOn = tw > 0;
        }
        tg = gT; tl = lT; fresh = false; loud = std::max(envA * (1 - meltNow), envB * meltNow) * vg; if (dead) on = false;
    }
    double last[kSrc] = {}; bool toneOn = false;
    // what the table adds to an LFO's own speed: from the piece before, so that an LFO can move itself
    double extra(const Now& N, int target) const { double o = 0; for (int s = 0; s < SLOTS; s++) if (N.w.to[s] == target) o += last[N.w.from[s]] * N.v[MA + s] / 100; return o; }
    static uint16_t scale(const Now& N, double root) { if (N.mask != 0xFFF) return N.mask; const int r = (((int)std::lround(root)) % 12 + 12) % 12, m = 0x5AD; return (uint16_t)(((m << r) | (m >> (12 - r))) & 0xFFF); }
};

class TwoPart : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = [] {
            std::vector<ParamInfo> q;
            for (int h = 0; h < 2; h++) {
                const std::string a = h ? "b" : "a", n = h ? "B " : "A "; auto add = [&](const char* k, const char* l, const char* u, double lo, double hi, double d) { q.push_back({a + k, n + l, u, lo, hi, d}); };
                add("x", "first", "%", 0, 100, h ? 25 : 60); add("y", "second", "%", 0, 100, h ? 12 : 30); add("oct", "octave", "", -3, 3, 0); add("semi", "semitones", "st", -12, 12, 0); add("fin", "fine", "ct", -100, 100, 0);
                add("cut", "cutoff", "Hz", 20, 20000, h ? 9000 : 4000); add("res", "resonance", "%", 0, 100, 10); add("m", "third", "%", 0, 100, 0); add("lev", "level", "%", 0, 100, 80); add("pan", "pan", "%", -100, 100, 0);
                add("att", "attack", "s", .001, 10, .004); add("dec", "decay", "s", .003, 10, .8); add("sus", "sustain", "%", 0, 100, 70); add("rel", "release", "s", .003, 15, .3);
            }
            const std::vector<ParamInfo> c = {{"melt", "Melt", "%", 0, 100, 50}, {"hard", "Harder", "%", -100, 100, 0}, {"long", "Longer", "%", -100, 100, 0}, {"after", "Takes", "s", .01, 20, 1}, {"into", "A into B", "%", 0, 100, 0},
                {"zkey", "Border", "st", 24, 96, 60}, {"zsoft", "Soft border", "st", 0, 24, 5}, {"uni", "Copies", "", 1, 4, 1}, {"det", "Detune", "ct", 0, 100, 14}, {"width", "Width", "%", 0, 100, 60}, {"glide", "Glide", "s", 0, 4, 0},
                {"l1r", "LFO 1 speed", "Hz", .02, 200, 1}, {"l1a", "LFO 1 shape", "%", 0, 100, 50}, {"l1p", "LFO 1 tool 1", "%", 0, 100, 50}, {"l1q", "LFO 1 tool 2", "%", 0, 100, 50},
                {"l2r", "LFO 2 speed", "Hz", .02, 200, .3}, {"l2a", "LFO 2 shape", "%", 0, 100, 50}, {"l2p", "LFO 2 tool 1", "%", 0, 100, 50}, {"l2q", "LFO 2 tool 2", "%", 0, 100, 50},
                {"matt", "Env attack", "s", .001, 10, .001}, {"mdec", "Env decay", "s", .003, 10, .4}, {"msus", "Env sustain", "%", 0, 100, 0}, {"mrel", "Env release", "s", .003, 15, .3},
                {"drive", "Drive", "%", 0, 100, 0}, {"tone", "Tone", "%", -100, 100, 0}, {"space", "Space", "%", 0, 100, 15}, {"vsens", "Velocity", "%", 0, 100, 50}, {"tune", "Tune", "st", -24, 24, 0}, {"gain", "Volume", "dB", -24, 12, 0}};
            q.insert(q.end(), c.begin(), c.end());
            for (int i = 0; i < SLOTS; i++) q.push_back({"ma" + std::to_string(i), "Amount " + std::to_string(i + 1), "%", -100, 100, 50, false});
            return q;
        }();
        return P;
    }
    TwoPart() { for (const ParamInfo& q : params()) vals_[q.key] = q.def; }
    void setText(const std::string& key, const std::string& v) override {
        static const struct { const char* k; double b; } B[] = {{"1/32", .125}, {"1/16", .25}, {"1/8t", 1.0 / 3}, {"1/8", .5}, {"1/8d", .75}, {"1/4", 1}, {"1/4d", 1.5}, {"1/2", 2}, {"1", 4}, {"2", 8}, {"4", 16}, {"8", 32}};
        auto pick = [&](std::initializer_list<const char*> l) { int i = 0; for (const char* q : l) { if (v == q) return i; i++; } return 0; };
        const char *k = key.c_str(); const bool l2 = key.size() == 3 && k[0] == 'l' && k[1] == '2';
        if (key == "aeng" || key == "beng") w_.eng[k[0] == 'b'] = MacroOsc::byKey(v);
        else if (key == "aft" || key == "bft") w_.filt[k[0] == 'b'] = VoiceFilt::byKey(v.c_str());
        else if (key == "alp" || key == "blp" || key == "mlp") w_.loop[k[0] == 'a' ? 0 : k[0] == 'b' ? 1 : 2] = pick({"once", "loop", "pulse"});
        else if (key.size() > 2 && k[0] == 'm' && (k[1] == 's' || k[1] == 't') && k[2] >= '0' && k[2] <= '9') {       // the table: from, to
            const int i = std::atoi(k + 2); if (i < 0 || i >= SLOTS) return;
            if (k[1] == 's') w_.from[i] = pick({"none", "lfo1", "lfo2", "env", "vel", "key", "time", "spread", "random", "wheel", "press", "slide", "enva", "envb"});
            else w_.to[i] = pick({"none", "pitch", "pitcha", "pitchb", "ax", "ay", "bx", "by", "melt", "into", "cuta", "cutb", "resa", "resb", "ma", "mb", "leva", "levb", "pan", "rate1", "rate2", "drive"});
        }
        else if (key == "way") w_.way = pick({"fade", "split", "start", "open"});
        else if (key == "how") w_.into = pick({"bend", "ring", "sync", "break"});
        else if (key == "zone") w_.zone = v == "on";
        else if (key == "stk") w_.stackKey = v == "key";
        else if (key == "gst") w_.glideKey = v == "key";
        else if (key == "pst") w_.pitchKey = v == "key";
        else if (key == "play") w_.mono = v == "mono";
        else if (key == "copy") w_.copy = pick({"off", "later", "flip", "twice"});
        else if (key == "src") w_.notes = !(v.empty() || v == "off");
        else if (key == "l1w" || key == "l2w") { int w = pick({"sine", "tri", "saw", "square"}); for (int i = 0; i < shop::SHAPES; i++) if (v == shop::shapes()[i].id) w = wShop + i; w_.wave[l2] = w; }
        else if (key == "l1s" || key == "l2s") { w_.sync[l2] = 0; for (auto& q : B) if (v == q.k) w_.sync[l2] = q.b; }
        else if (key == "l1f" || key == "l2f") w_.tool[l2][0] = shop::toolOf(v.c_str());
        else if (key == "l1g" || key == "l2g") w_.tool[l2][1] = shop::toolOf(v.c_str());
        else if (key == "l1k" || key == "l2k") w_.free_[l2] = v == "song";
    }
    bool liveText(const std::string& key, const std::string&) const override { return key != "src" && key != "root" && key != "scale" && key != "srcT"; }
    void setJson(const JValue& o) override { Params q; q.v = o; notes_.read(q); Instrument::setJson(o); }
    void songBeat(double beat, double bpf, bool rolling) override { beat_ = beat; bpf_ = bpf; rolling_ = rolling; at_ = 0; }
    int drRead(float* o, uint32_t& seq) const override { if (!seq_) return 0; seq = seq_; std::memcpy(o, dr_, sizeof dr_); return kSay; }
    int latency() const override { return edge::HALF / 2; }
    bool control(int kind, int num, double v) override {
        if (kind == 1 && num == 74) { slide_ = clamp01(v); return true; }
        if (kind == 1 && num == 1) { wheel_ = clamp01(v); if (uses(sWheel)) return Instrument::control(kind, num, 0); }
        if (kind == 3) { press_ = clamp01(v); if (uses(sPress)) return Instrument::control(kind, num, 0); }
        return Instrument::control(kind, num, v);
    }

protected:
    void reset() override {
        (void)edge::EdgeTables::get();
        for (Voice& v : v_) { v.on = false; v.pos = v.len = CT; v.prepare(sr_); }
        room_.prepare(sr_); pitchModReset(); age_ = 0; seq_ = 0; pmSt_ = 0; left_ = 0; nh_ = 0; lastNote_ = -1; still_ = true; pk_ = 0; say_ = 0; wheel_ = press_ = slide_ = 0; dc_[0] = dc_[1] = dcx_[0] = dcx_[1] = 0;
        for (auto& h : d2_) h.reset();
        settle();
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < kN; i++) g_[(size_t)i].v = g_[(size_t)i].t = p(P[(size_t)i].key); gain_ = gainT(); space_ = p("space") / 100; wet_ = space_ > 0; }
    void changed(const std::string& key) override { const auto& P = params(); for (int i = 0; i < kN; i++) if (P[(size_t)i].key == key) { g_[(size_t)i].t = p(key); return; } }

    void onNoteOn(int pitch, double vel) override {
        lift(pitch); if (nh_ < 32) held_[nh_++] = pitch;
        fill();
        const double was = lastNote_ >= 0 && g_[GLIDE].t > .001 ? lastNote_ : pitch; lastNote_ = pitch;
        if (w_.mono) for (Voice& v : v_) if (v.on && !v.rel && !v.kill) { v.noteT = pitch; v.key = pitch; return; }          // legato: the sound goes on
        int busy = 0; Voice* old = nullptr;
        for (Voice& v : v_) if (v.on && !v.kill) { if (v.key == pitch || w_.mono) { v.kill = true; continue; } busy++; if (!old || (v.rel && !old->rel) || (v.rel == old->rel && v.born < old->born)) old = &v; }
        if (busy >= VOICES && old) old->kill = true;
        Voice* b = nullptr; for (Voice& v : v_) if (!v.on && v.pos >= v.len) { b = &v; break; }
        if (!b) { b = &v_[0]; for (Voice& v : v_) if (v.killG < b->killG) b = &v; }
        b->begin(now_, pitch, vel, ++age_, was); still_ = false;
    }
    void onNoteOff(int pitch) override {
        lift(pitch);
        if (w_.mono && nh_) { for (Voice& v : v_) if (v.on && !v.rel && !v.kill && v.key == pitch) { v.key = held_[nh_ - 1]; v.noteT = v.key; lastNote_ = v.key; } return; }
        for (Voice& v : v_) if (v.on && !v.rel && v.key == pitch) { v.rel = true; for (Env& e : v.amp) e.off(); v.mod.off(); }
    }
    void onAllOff() override { nh_ = 0; for (Voice& v : v_) if (v.on) v.rel = v.kill = true; }

    void renderSpan(float* L, float* R, int n) override {
        double send[CT], ret[CT];
        for (int i = 0; i < n;) {
            bool any = false; for (Voice& v : v_) any |= v.on || v.pos < v.len;
            if (!any && !room_.ringing() && still_) { for (int q = i; q < n; q++) { L[q] = R[q] = 0; pitchMod(sr_); } at_ += n - i; left_ = 0; pmSt_ = 0; for (Glide& g : g_) g.v = g.t; return; }
            if (left_ <= 0) { look(); left_ = CT; }
            int m = std::min(n - i, left_);
            for (Voice& v : v_) if (v.on || v.pos < v.len) m = std::min(m, v.pos < v.len ? v.len - v.pos : CT / 2);
            for (int q = 0; q < m * 2; q++) w2_[0][q] = w2_[1][q] = 0;
            for (Voice& v : v_) {
                if (v.pos >= v.len) { if (!v.on) continue; fill(); v.tick(now_); }
                const float *sl = v.oL + v.pos * 2, *sr = v.oR + v.pos * 2; for (int q = 0; q < m * 2; q++) { w2_[0][q] += sl[q]; w2_[1][q] += sr[q]; }
                v.pos += m;
            }
            double pm = 1; for (int q = 0; q < m; q++) pm = pitchMod(sr_);
            pmSt_ = pm == 1 ? 0 : 12 * std::log2(pm);
            const double hp = 1 - dsp::TAU * 6 / sr_;
            for (int c = 0; c < 2; c++) { float* o = (c ? R : L) + i; for (int q = 0; q < m; q++) { const double y = d2_[c].down(w2_[c][q * 2], w2_[c][q * 2 + 1]); dc_[c] = y - dcx_[c] + hp * dc_[c]; dcx_[c] = y; pk_ = std::max(pk_, std::fabs(dc_[c])); o[q] = (float)dc_[c]; } }
            if (left_ <= m) { if (!any && pk_ < 1e-7) { still_ = true; for (auto& h : d2_) h.reset(); dc_[0] = dc_[1] = dcx_[0] = dcx_[1] = 0; } pk_ = 0; }          // asked on the same grid whatever the block size
            for (int q = 0; q < m; q++) { wet_ += ((g_[SPACE].t > 0) - wet_) * kc_; send[q] = .7 * wet_ * wet_ * (L[i + q] + R[i + q]); space_ += (g_[SPACE].t / 100 - space_) * kc_; ret[q] = space_ < 1e-5 ? 0 : space_ * 1.2; }
            room_.process(send, ret, L + i, R + i, m);
            const double gt = gainT(); for (int q = 0; q < m; q++) { gain_ += (gt - gain_) * kc_; L[i + q] *= (float)gain_; R[i + q] *= (float)gain_; }
            i += m; at_ += m; left_ -= m; tell(m);
        }
    }

private:
    double gainT() const { return std::pow(10.0, p("gain") / 20); }
    bool uses(int s) const { for (int i = 0; i < SLOTS; i++) if (g_[(size_t)(MA + i)].t != 0 && w_.to[i] && w_.from[i] == s) return true; return false; }
    void lift(int pitch) { for (int i = 0; i < nh_; i++) if (held_[i] == pitch) { for (int j = i + 1; j < nh_; j++) held_[j - 1] = held_[j]; nh_--; break; } }
    void look() { const double c = std::exp(-CT / (.012 * sr_)); kc_ = 1 - std::exp(-1 / (.01 * sr_)); for (Glide& g : g_) g.go(c); }
    void fill() {
        for (int i = 0; i < kN; i++) now_.v[i] = g_[(size_t)i].v;
        for (int i : {(int)UNI, A0 + OCT, B0 + OCT}) now_.v[i] = g_[(size_t)i].t;
        now_.w = w_; now_.pmSt = pmSt_; now_.sr = sr_; now_.bpm = bpm_; now_.beat = beat_ + (rolling_ ? at_ * bpf_ : 0); now_.rolling = rolling_; now_.wheel = wheel_; now_.press = press_; now_.slide = slide_;
        now_.mask = w_.notes ? notes_.at(now_.beat) : 0xFFF;
    }
    // for the picture: how loud, where Melt stands, the four dials, the cutoffs, the LFOs, the envelopes, what A does to B
    void tell(int m) {
        if ((say_ -= m) > 0) return;
        say_ = (long)(sr_ / 40); const Voice* b = nullptr; for (const Voice& v : v_) if (v.on && (!b || v.born > b->born)) b = &v; if (!b) return;
        const float o[kSay] = {(float)b->loud, (float)b->meltNow, (float)b->seenX[0], (float)b->seenX[1], (float)b->seenX[2], (float)b->seenX[3], (float)b->seenC[0], (float)b->seenC[1], (float)b->lfo[0].v, (float)b->lfo[1].v, (float)b->amp[0].L, (float)b->amp[1].L, (float)b->mod.L, (float)b->seenInto, (float)(b->lfo[0].x - std::floor(b->lfo[0].x)), (float)(b->lfo[1].x - std::floor(b->lfo[1].x))};
        std::memcpy(dr_, o, sizeof o); seq_++;
    }

    std::array<Voice, NV> v_; std::array<Glide, kN> g_; Now now_{}; Switches w_; SongNotes notes_; SpaceRoom room_; al::dsp::Half d2_[2];
    float w2_[2][CT * 2] = {}; double pk_ = 0, dc_[2] = {}, dcx_[2] = {}, gain_ = 1, space_ = 0, wet_ = 0, kc_ = .01, pmSt_ = 0, lastNote_ = -1, beat_ = 0, bpf_ = 0, wheel_ = 0, press_ = 0, slide_ = 0;
    long say_ = 0, at_ = 0; int left_ = 0, nh_ = 0, held_[32] = {}; bool still_ = true, rolling_ = false; unsigned long age_ = 0; static constexpr int kSay = 16; float dr_[kSay] = {}; uint32_t seq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("meldo", TwoPart);

}  // namespace inst
}  // namespace al
