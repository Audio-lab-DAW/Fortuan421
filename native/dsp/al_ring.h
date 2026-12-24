// SPDX-License-Identifier: GPL-3.0-or-later
// The ring of a room, for the reverb devices (task: the Stage's algorithm in Reverb and Hall, Ilja 24 Dec 2026).
// It is the feedback delay network of the Mixer's Stage (al_stage.h, Tail; docs/stage-space.md says why it is built
// this way) as a part any device can use: 16 or 32 delay lines mixed by a Hadamard matrix, each line losing exactly
// what is asked per second at low, mid and high frequencies, behind a lossless many-channel diffuser so the ring is
// dense from its first moment. What a device needs on top of the Stage's ring is here too:
//   - new line lengths (a Size knob) without losing what rings: every line is read at its old and its new length
//     and faded from one to the other, so nothing swoops in pitch and nothing clicks;
//   - lines whose length swings slowly (Modulation), read between the samples through twelve of them (Lagrange's
//     interpolation, order 11): nothing lost below 10 kHz, and never louder than what went in at any frequency or
//     position, which a ring that loses nothing (Hold) needs to stay as it is (a windowed sinc is up to 0.04 dB too
//     loud in places: held for a minute, that grows by 2 dB);
//   - Hold (freeze): nothing is lost and nothing is let in;
//   - Shimmer: a share of what goes round is moved up an octave on each trip: two read heads a half window apart,
//     faded into each other so their sum is never louder than what they read; band-limited first so nothing folds
//     back; the lows (under 120 Hz) pass it by and the heads get none of them (18 dB an octave), because an octave
//     above nearly nothing is nearly the same thing again, which would add up trip after trip in a held ring.
//   - another number of lines (a quality switch) while it sounds: the ring fades out in 64 ms and the new one starts
//     empty, the sound that is still playing let in softly;
//   - its own clock: it sleeps once it has rung out, wakes on the very sample that brings sound and counts knots of
//     64 samples from there, where the swinging lines and the shimmer's share turn, so the sound is exactly the same
//     for every block size it is called with.
// Float in and out, no allocation and no locks after prepare(): it may run on the audio thread.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "al_stage.h"

namespace al { namespace ring {

using stage::LineMem;
using stage::Mirror;
using stage::Rng;
using stage::Shelf1;

// The read between the samples for a line whose length swings: row p holds the twelve weights for a read p / kPh after
// sample i0 (weight j goes with sample i0 + j - 5); between two rows a straight line (still never louder than its input).
struct SwingKernel {
    static constexpr int kTaps = 12, kHalf = 6, kPh = 256;
    float t[(kPh + 1) * kTaps];
    SwingKernel() {
        for (int p = 0; p <= kPh; p++) {
            const double x = (kHalf - 1) + (double)p / kPh;
            for (int j = 0; j < kTaps; j++) { double h = 1; for (int m = 0; m < kTaps; m++) if (m != j) h *= (x - m) / (double)(j - m); t[p * kTaps + j] = (float)h; }
        }
    }
    static const SwingKernel& get() { static const SwingKernel k; return k; }     // built once: ask for it off the audio thread
    // the twelve weights for a read `frac` (0 to 1) after sample i0
    void at(double frac, float* out) const {
        const double pf = frac * kPh; const int p = std::min((int)pf, kPh - 1); const float u = (float)(pf - p);
        const float* a = &t[p * kTaps]; const float* b = a + kTaps;
        for (int j = 0; j < kTaps; j++) out[j] = a[j] + (b[j] - a[j]) * u;
    }
};

// in-place Hadamard mix of N rows of n samples (N: 16 or 32), scaled so energy is kept: the same sums as
// stage::hadamardRows, two of its steps in one pass over the rows and the scale in the last one
inline void mixRows(float* const* row, int N, int n) {
    const float k = 1.f / std::sqrt((float)N);
    int h = 1;
    for (; h * 4 <= N; h <<= 2) {
        const bool last = h * 4 == N;
        for (int i = 0; i < N; i += h << 2) for (int j = i; j < i + h; j++) {
            float* a = row[j]; float* b = row[j + h]; float* c = row[j + 2 * h]; float* d = row[j + 3 * h];
            if (last) for (int t = 0; t < n; t++) {
                const float s0 = a[t] + b[t], d0 = a[t] - b[t], s1 = c[t] + d[t], d1 = c[t] - d[t];
                a[t] = (s0 + s1) * k; b[t] = (d0 + d1) * k; c[t] = (s0 - s1) * k; d[t] = (d0 - d1) * k;
            } else for (int t = 0; t < n; t++) {
                const float s0 = a[t] + b[t], d0 = a[t] - b[t], s1 = c[t] + d[t], d1 = c[t] - d[t];
                a[t] = s0 + s1; b[t] = d0 + d1; c[t] = s0 - s1; d[t] = d0 - d1;
            }
        }
    }
    if (h < N) for (int j = 0; j < h; j++) {      // one step of two is left (32 rows)
        float* a = row[j]; float* b = row[j + h];
        for (int t = 0; t < n; t++) { const float x = a[t], y = b[t]; a[t] = (x + y) * k; b[t] = (x - y) * k; }
    }
}

// the one-pole low pass y += k (x - y) that keeps `want` of the power at the angle w (radians per sample): its k
inline double poleFor(double want, double w) {
    double lo = 1e-4, hi = 1;
    for (int it = 0; it < 40; it++) { const double k = 0.5 * (lo + hi), p = k * k / (1 + (1 - k) * (1 - k) - 2 * (1 - k) * std::cos(w)); if (p < want) lo = k; else hi = k; }
    return 0.5 * (lo + hi);
}

struct Set {
    int lines = 32;                      // 16 or 32
    double tMin = 0.015, tMax = 0.09;    // the shortest and the longest line, seconds
    double dif = 0.012;                  // how long the diffuser in front smears, seconds (0: none)
    uint32_t seed = 1;                   // which lengths and signs
    double rt[3] = {2, 2, 2};            // seconds to fall 60 dB at low, mid, high
    double f1 = 400, f2 = 3200;          // where the three meet, Hz
    double air = 0;                      // the air's own loss on top (1 = a real room's, as on the Stage)
    double top8 = 0;                     // more loss at the very top: dB per second at 8 kHz, through a gentle low pass per line
    double pole = 0, poleT = 0.07;       // pole > 0: in place of the high shelf (rt[2], f2), every line loses the highs as a one-pole low
                                         // pass at `pole` Hz would on a trip of poleT seconds, in proportion to its own length
    bool hold = false;                   // freeze
    double mod = 0, rate = 0.6;          // how far the swinging lines' lengths go (seconds, peak) and how fast (Hz)
    double shim = 0;                     // 0..1: the share of the shimmer lines that goes up an octave per trip
    bool rawOut = false;                 // the output hears the lines before their losses, not after: the first sound keeps
                                         // all its top however fast the highs die (set once; not a thing to change while it rings)
    bool sameLengths(const Set& o) const { return lines == o.lines && tMin == o.tMin && tMax == o.tMax && dif == o.dif && seed == o.seed; }
    bool sameLoss(const Set& o) const { return rt[0] == o.rt[0] && rt[1] == o.rt[1] && rt[2] == o.rt[2] && f1 == o.f1 && f2 == o.f2 && air == o.air && top8 == o.top8 && pole == o.pole && poleT == o.poleT && hold == o.hold; }
};

// The lengths and signs a Set gives at one sample rate. Lengths: between even and logarithmic spacing from the shortest
// to the longest, each a prime of its own (no two lines ever line up); the sorted lengths go left, right, left ... so both
// sides are alike. Every fourth line may swing (those are never shorter than a chunk and the widest swing).
struct Plan {
    static constexpr int kMax = 32, kCh = 4, kSteps = 4, kChunk = 64;
    int n = 32, len[kMax] = {}, outSign[kMax] = {}, inSign[kMax] = {}; bool swing[kMax] = {};
    int dlen[2][kSteps][kCh] = {}, dsign[2][kSteps][kCh] = {};
    void lay(const Set& s, double sr, int maxSwing, int most, int mostD) {
        n = s.lines >= 32 ? 32 : 16; const int side = n / 2;
        Rng rng(0x5747u + s.seed * 977u);
        const double tMin = std::max(1e-4, s.tMin), tMax = std::max(tMin * 1.2, s.tMax);
        int used[kMax]; int nUsed = 0;
        for (int i = 0; i < n; i++) {
            const double u = (i + 0.15 + 0.7 * rng.uni()) / n, lin = tMin + (tMax - tMin) * u, lg = tMin * std::pow(tMax / tMin, u);
            const bool sw = (i & 3) == 1;
            int v = (int)std::lround((0.5 * lin + 0.5 * lg) * sr);
            v = std::max(v, sw ? kChunk + maxSwing + SwingKernel::kHalf + 6 : kChunk + 1);
            for (;; v++) { if (!stage::isPrime(v)) continue; bool dup = false; for (int k = 0; k < nUsed; k++) if (used[k] == v) dup = true; if (!dup) break; }
            used[nUsed++] = v;
            const int at = (i & 1) * side + (i >> 1);
            len[at] = std::min(v, most); outSign[at] = rng.sign(); inSign[at] = rng.sign(); swing[at] = sw;
        }
        for (int a = 0; a < 2; a++) for (int st = 0; st < kSteps; st++) {
            const double stepSpan = std::max(0.0, s.dif) * (double)(1 << st) / (double)((1 << kSteps) - 1);
            for (int c = 0; c < kCh; c++) {
                dlen[a][st][c] = std::min(mostD, std::max(0, (int)std::lround(stepSpan * sr * (c + rng.uni() * 0.9) / kCh)));
                dsign[a][st][c] = rng.sign();
            }
        }
    }
    // out over in, as energy, of the ring's whole answer at low, mid or high: what a device sets its loudness by.
    // A line keeps exp(-13.8 length / T) of its energy on a trip, the mix spreads it evenly, and each side hears
    // its half of the lines.
    double energy(const Set& s, double sr, int b) const { return s.hold ? 1e9 : energyFor(sr, s.rt[b], s.rawOut); }
    // the same for any ring length T (seconds to fall 60 dB); raw: heard before the losses (Set::rawOut)
    double energyFor(double sr, double T, bool raw = false) const {
        double keep = 0; for (int i = 0; i < n; i++) keep += std::exp(-13.815510557964274 * len[i] / sr / std::max(1e-3, T)); keep /= n;
        return (raw ? 1.0 : keep) / std::max(1e-9, 1 - keep) / (n / 2);
    }
    double firstSec(double sr) const { int a = 1 << 30; for (int i = 0; i < n; i++) a = std::min(a, len[i]); return a / sr; }
    double lastSec(double sr) const { int a = 0; for (int i = 0; i < n; i++) a = std::max(a, len[i]); return a / sr; }
};

struct Ring {
    static constexpr int kMax = Plan::kMax, kCh = Plan::kCh, kSteps = Plan::kSteps, kChunk = Plan::kChunk, kShim = 4;
    static constexpr int kFadeLoss = 16 * kChunk, kFadeLen = 32 * kChunk;      // samples a change takes: new losses (21 ms at 48 kHz), new lengths (43 ms)
    static constexpr int kSwingStep = 16;      // samples between two exact sets of a swinging read's weights
    static constexpr int kSwap = 48 * kChunk;      // samples the ring takes to fade out before it becomes one with another number of lines (64 ms)
    double sr = 48000;
    int N = 32, side = 16;
    Set cur, goal; bool made = false;
    // lo, hi, air, ka: what the line loses on one trip. The same with 0: what it lost before the change that is fading.
    struct Line {
        LineMem m; int len = 0, len0 = 0, outSign = 1, inSign = 1; bool swing = false; double ph = 0, rateMul = 1, dA = 0, dB = 0;      // dA, dB: how far its length is off at this knot and at the next
        Shelf1 lo, hi; float air = 0, ka = 1; Shelf1 lo0, hi0; float air0 = 0, ka0 = 1;
    };
    Line line[kMax];
    struct DLine { LineMem m; int len = 0, len0 = 0; float sign = 1; };
    DLine dif[2][kSteps][kCh];
    int fadeLeft = 0, fadeLen = 1;
    int swapLeft = 0; Set swapTo;        // the ring is fading out to become swapTo
    bool useAir = false, useLo = false;  // which of a line's filters do anything (losses() says)
    float inGain = 1, inG1 = 1, inTo = 1, gK = 0; bool softStart = false;      // the input's gain: two gentle steps behind inTo, so it starts and ends without a kink
    double depth = 0, depthTo = 0, rate = 0.6; int pad = 8, maxSwing = 0;
    int swPos = 0;                       // where the ring is between two knots of its own clock (0 to kChunk - 1)
    // shimmer: per shimmer line a band limit (two second-order low passes), a memory, and two read heads
    struct Shim { Mirror m; float z[4] = {}, lo = 0, h1 = 0, h2 = 0; int pos = 0; };
    Shim shim[kShim]; int nShim = 4, W = 4096; std::vector<float> win; float lpB[3] = {1, 0, 0}, lpA[2] = {0, 0}, lpB2[3] = {1, 0, 0}, lpA2[2] = {0, 0};
    float th = 0, thTo = 0, loK = 0; bool shimOn = false;
    float thC0 = 1, thS0 = 0, thC1 = 1, thS1 = 0;      // the shimmer's share (cosine and sine of th) at this knot and at the next
    long quiet = 0; bool asleep = true; long ringLen = 48000;
    float scr[kMax][kChunk]; float dscr[2][kCh][kChunk];

    // maxLine, maxDif, maxMod: the longest line, diffuser span and swing a Set will ever ask for (seconds)
    void prepare(double sampleRate, double maxLine, double maxDif, double maxMod) {
        sr = sampleRate;
        maxSwing = (int)std::ceil(maxMod * sr) + 1; pad = maxSwing + SwingKernel::kHalf + 1;
        const int nl = (int)(maxLine * sr) + kChunk + pad + 16;
        // the longest run a line is read in: a chunk, and round it as far as a swinging read reaches to both sides (pad each
        // way, and its sixteen weights side by side)
        for (auto& l : line) l.m.init(nl, std::min(nl, kChunk + 2 * pad + 16));
        const int nd = (int)(maxDif * sr) + kChunk + 16;
        for (auto& s : dif) for (auto& st : s) for (auto& d : st) d.m.init(nd, std::min(nd, (int)kChunk));
        W = std::max(256, (int)(0.085 * sr) / 2 * 2);
        for (auto& s : shim) s.m.init(W + kChunk + 16);
        win.resize((size_t)W / 2 + 1); for (int k = 0; k <= W / 2; k++) win[(size_t)k] = (float)(0.5 - 0.5 * std::cos(2 * stage::kPi * k / W));   // a head's level k samples after it jumped; the other head has the rest
        loK = (float)(1 - std::exp(-2 * stage::kPi * 120.0 / sr));
        gK = (float)(1 - std::exp(-1 / (0.0025 * sr)));
        // the shimmer's band limit: fourth-order Butterworth at a fifth of the sample rate (an octave up then stays under half of it)
        auto lp = [&](double q, float* b, float* a) {
            const double w = std::tan(stage::kPi * 0.2), n = 1 / (1 + w / q + w * w);
            b[0] = (float)(w * w * n); b[1] = 2 * b[0]; b[2] = b[0]; a[0] = (float)(2 * (w * w - 1) * n); a[1] = (float)((1 - w / q + w * w) * n);
        };
        lp(0.54119610, lpB, lpA); lp(1.30656296, lpB2, lpA2);
        (void)SwingKernel::get();
        made = false; asleep = true; clear();
    }
    void clear() {
        for (auto& l : line) { l.m.clear(); l.lo.z = l.hi.z = l.air = 0; l.lo0.z = l.hi0.z = l.air0 = 0; l.dA = l.dB = 0; }
        for (auto& s : dif) for (auto& st : s) for (auto& d : st) d.m.clear();
        for (auto& s : shim) { s.m.clear(); s.z[0] = s.z[1] = s.z[2] = s.z[3] = s.lo = s.h1 = s.h2 = 0; }
        fadeLeft = 0; swapLeft = 0; quiet = 0; swPos = 0;
    }
    bool sleeping() const { return asleep; }
    // forget what rings and sleep until sound comes in (a device that has decided nothing can be heard any more)
    void rest() { clear(); asleep = true; }
    bool busy() const { return fadeLeft > 0; }

    // The first call sets everything at once. Later calls move there without a step: what is asked while a change
    // is fading waits its turn, so a knob that is dragged is a row of short fades. Another number of lines is another
    // ring: what rings fades out in 64 ms, then the new ring starts empty.
    void set(const Set& s) {
        if (!made) { made = true; cur = goal = s; N = s.lines >= 32 ? 32 : 16; side = N / 2; lay(false); losses(); snapRest(); return; }
        if ((s.lines >= 32 ? 32 : 16) != N) {
            if (asleep) { clear(); made = false; set(s); return; }
            swapTo = s; if (swapLeft == 0) swapLeft = kSwap;
            return;
        }
        swapLeft = 0;      // (asked back to this number of lines while fading out: it stays)
        goal = s;
        depthTo = std::min((double)maxSwing - 1, std::max(0.0, s.mod * sr)); rate = s.rate; thTo = (float)(std::min(1.0, std::max(0.0, s.shim)) * 1.5707963267948966);
        inTo = s.hold ? 0.f : 1.f;
        if (asleep) { cur = s; lay(false); losses(); snapRest(); return; }
        if (fadeLeft == 0) step();
    }

    // the plan a Set would give here (what a device works its loudness and timing out from, before the ring has moved there)
    Plan planOf(const Set& s) const { Plan p; p.lay(s, sr, maxSwing, line[0].m.size - kChunk - pad - 8, dif[0][0][0].m.size - kChunk - 8); return p; }

    // in: what goes to the ring (stereo). out: the ring alone. May work in place. The sound does not depend on how the
    // calls cut the time up: a sleeping ring wakes on the very sample that brings sound and counts its own time from
    // there in knots of 64 samples (where its swinging lines and its shimmer turn), a piece ends where a knot or a fade ends.
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        for (int at = 0; at < n;) {
            if (asleep || !made) {      // nothing rings: silence, until sound comes in (never while held)
                int k = n;
                if (made && inTo > 0) for (k = at; k < n; k++) if (std::fabs(inL[k]) > 1e-7f || std::fabs(inR[k]) > 1e-7f) break;
                if (made && !(cur.sameLengths(goal) && cur.sameLoss(goal))) { cur = goal; lay(false); losses(); }
                if (made) snapRest();
                // (the ring that has just taken another's place lets the sound that is still playing in softly)
                if (softStart && k == at && k < n) inGain = inG1 = 0;
                softStart = false;
                for (int t = at; t < k; t++) outL[t] = outR[t] = 0;
                if (k >= n) return;
                asleep = false; quiet = 0; at = k;
            }
            int m = std::min((int)kChunk - swPos, n - at);
            if (fadeLeft > 0) m = std::min(m, fadeLeft);
            if (swapLeft > 0) m = std::min(m, swapLeft);
            chunk(inL + at, inR + at, outL + at, outR + at, m);
            if (swapLeft > 0) {      // fading out to become another ring
                const float g0 = (float)swapLeft / (float)kSwap, dg = 1.f / (float)kSwap;
                for (int t = 0; t < m; t++) { const float g = g0 - dg * (float)(t + 1); outL[at + t] *= g; outR[at + t] *= g; }
                if ((swapLeft -= m) <= 0) { clear(); made = false; asleep = true; set(swapTo); softStart = true; }      // the new ring: empty
            }
            at += m;
        }
    }

  private:
    void snapRest() {
        depth = depthTo = std::min((double)maxSwing - 1, std::max(0.0, cur.mod * sr)); rate = cur.rate;
        th = thTo = (float)(std::min(1.0, std::max(0.0, cur.shim)) * 1.5707963267948966); thC0 = thC1 = std::cos(th); thS0 = thS1 = std::sin(th);
        inGain = inG1 = inTo = cur.hold ? 0.f : 1.f;
    }
    // A knot of the ring's own clock, every 64 samples: where the swinging lines and the shimmer's share are at the next
    // one (they go there in a straight line), so nothing depends on the size of the blocks the ring is called with.
    void knot() {
        depth += 0.2 * (depthTo - depth); if (std::fabs(depthTo - depth) < 1e-3) depth = depthTo;
        for (int i = 0; i < N; i++) {
            Line& l = line[i]; if (!l.swing) continue;
            l.dA = l.dB;
            if (depth > 0) { l.ph += rate * l.rateMul * kChunk / sr; l.ph -= std::floor(l.ph); l.dB = depth * std::sin(2 * stage::kPi * l.ph); } else l.dB = 0;
        }
        thC0 = thC1; thS0 = thS1;
        th += 0.2f * (thTo - th); if (std::fabs(thTo - th) < 1e-4f) th = thTo;
        thC1 = std::cos(th); thS1 = std::sin(th);
        if (std::fabs(inTo - inGain) < 1e-5f && std::fabs(inTo - inG1) < 1e-5f) inGain = inG1 = inTo;
    }
    // the next change on the way to the goal
    void step() {
        if (cur.sameLengths(goal) && cur.sameLoss(goal)) { cur = goal; return; }
        const bool lengths = !cur.sameLengths(goal);
        for (int i = 0; i < N; i++) { Line& l = line[i]; l.lo0 = l.lo; l.hi0 = l.hi; l.air0 = l.air; l.ka0 = l.ka; l.len0 = l.len; }
        for (auto& s : dif) for (auto& st : s) for (auto& d : st) d.len0 = d.len;
        cur = goal;
        if (lengths) lay(true);
        losses();
        fadeLen = lengths ? kFadeLen : kFadeLoss; fadeLeft = fadeLen;
    }
    // the lines' lengths for cur; keepSigns: a change on the way (signs, swinging lines and their phases stay)
    void lay(bool keepSigns) {
        const Plan p = planOf(cur);
        for (int i = 0; i < N; i++) {
            Line& l = line[i]; l.len = p.len[i];
            if (!keepSigns) { l.outSign = p.outSign[i]; l.inSign = p.inSign[i]; l.len0 = l.len; l.swing = p.swing[i]; l.ph = 0.618034 * i; l.ph -= std::floor(l.ph); l.rateMul = 1 + 0.06 * (i % 8); l.dA = l.dB = 0; }
        }
        for (int a = 0; a < 2; a++) for (int st = 0; st < kSteps; st++) for (int c = 0; c < kCh; c++) {
            DLine& d = dif[a][st][c]; d.len = p.dlen[a][st][c];
            if (!keepSigns) { d.sign = (float)p.dsign[a][st][c]; d.len0 = d.len; }
        }
    }
    // what each line loses on one trip: at low, mid and high (two shelves, or a shelf and a low pass), and to the air
    // (one gentle low pass)
    void losses() {
        const double ln1000 = 6.907755278982137, f8 = std::min(8000.0, 0.4 * sr), w8 = 2 * stage::kPi * f8 / sr;
        // the one-pole a device names (Set::pole): what it keeps of the power at its own frequency, on a trip of poleT
        const double fp = std::min(cur.pole, 0.45 * sr), wp = 2 * stage::kPi * fp / sr, cd = std::exp(-wp);
        const double keepP = cur.pole > 0 ? (1 - cd) * (1 - cd) / (1 - 2 * cd * std::cos(wp) + cd * cd) : 1;
        double longest = 0;
        for (int i = 0; i < N; i++) {
            Line& l = line[i];
            if (cur.hold) { l.lo.b0 = 1; l.lo.b1 = 0; l.lo.a1 = 0; l.hi.b0 = 1; l.hi.b1 = 0; l.hi.a1 = 0; l.ka = 1; continue; }
            const double secs = l.len / sr;
            double g[3]; for (int b = 0; b < 3; b++) g[b] = std::exp(-ln1000 * secs / std::max(1e-3, cur.rt[b]));
            if (cur.rt[0] == cur.rt[1]) { l.lo.b0 = (float)g[1]; l.lo.b1 = 0; l.lo.a1 = 0; }      // lows as mids: a plain gain
            else l.lo.low(g[0] / g[1], cur.f1, sr, g[1]);
            if (cur.pole > 0) { const double k = poleFor(std::pow(keepP, secs / std::max(1e-4, cur.poleT)), wp); l.hi.b0 = (float)k; l.hi.b1 = 0; l.hi.a1 = (float)(k - 1); }
            else l.hi.high(g[2] / g[1], std::min(cur.f2, 0.45 * sr), sr);
            l.ka = 1;
            if (cur.air > 0 || cur.top8 > 0) {
                const double want = std::exp(-2 * ln1000 * secs * stage::Room::airRate(f8) * cur.air) * std::pow(10.0, -0.1 * cur.top8 * secs);   // power kept at 8 kHz
                l.ka = (float)poleFor(want, w8);
            }
        }
        useAir = !cur.hold && (cur.air > 0 || cur.top8 > 0); useLo = !cur.hold && cur.rt[0] != cur.rt[1];
        for (int b = 0; b < 3; b++) longest = std::max(longest, cur.rt[b]);
        ringLen = (long)((std::min(60.0, longest) * 1.6 + 0.3) * sr);
    }

    // one line's sound for this piece, read `len` back: plain, or between the samples where its length swings
    inline void readLine(const Line& l, int len, float* y, int n) const {
        if (!l.swing || (l.dA == 0 && l.dB == 0)) { std::memcpy(y, l.m.past(len), (size_t)n * sizeof(float)); return; }
        const SwingKernel& K = SwingKernel::get();
        const float* q = l.m.past(len + pad);            // q[pad + t - d] is this piece's sample t at a length of len + d
        const double dd = (l.dB - l.dA) / kChunk, speed = std::fabs(dd);      // the length goes from dA to dB between the knots
        // In steps on the ring's clock: the read's twelve weights are worked out where a step begins and where it ends
        // and go in a straight line between, which again is never louder than what is read. A step is as long as the
        // read moves less than a twelfth of a sample in it (16 samples for every usual swing), so the top is not dulled
        // on the way. Sixteen weights side by side (the twelve, one more where the read passes a sample within the
        // step, the rest nothing): plain runs for vector code.
        const int step = speed <= 0.005 ? kSwingStep : speed <= 0.01 ? kSwingStep / 2 : speed <= 0.02 ? kSwingStep / 4 : 0;
        if (!step) {      // a fast move (the depth jumped): every sample gets its own weights
            for (int t = 0; t < n; t++) {
                const double u = pad - (l.dA + dd * (swPos + t)); const int i = (int)u; float w[SwingKernel::kTaps]; K.at(u - i, w);
                const float* x = q + t + i - (SwingKernel::kHalf - 1); float a = 0;
                for (int j = 0; j < SwingKernel::kTaps; j++) a += w[j] * x[j];
                y[t] = a;
            }
            return;
        }
        for (int s0 = swPos / step * step; s0 < swPos + n; s0 += step) {
            const double ua = pad - (l.dA + dd * s0), ub = pad - (l.dA + dd * (s0 + step));
            const int ia = (int)ua, ib = (int)ub, lo = std::min(ia, ib);      // ia and ib differ by one at most
            float wa[16] = {}, wb[16] = {}, dw[16];
            K.at(ua - ia, wa + (ia - lo)); K.at(ub - ib, wb + (ib - lo));
            const float inv = 1.f / (float)step;
            for (int j = 0; j < 16; j++) dw[j] = (wb[j] - wa[j]) * inv;
            const int ta = std::max(s0, swPos), tb = std::min(s0 + step, swPos + n);
            const float* x = q + (ta - swPos) + lo - (SwingKernel::kHalf - 1); float* out = y + (ta - swPos);
            for (int t = 0; t < tb - ta; t++) {
                const float sf = (float)(ta - s0 + t); float pr[16], a4[4];
                for (int j = 0; j < 16; j++) pr[j] = (wa[j] + dw[j] * sf) * x[t + j];
                for (int k = 0; k < 4; k++) a4[k] = (pr[k] + pr[k + 4]) + (pr[k + 8] + pr[k + 12]);
                out[t] = (a4[0] + a4[1]) + (a4[2] + a4[3]);
            }
        }
    }

    // What eight lines lose on a trip, side by side: each line's small filters wait on their own last sample, so one line
    // alone leaves the processor idle most of the time; several keep it busy. Two vectors of four (gcc, clang and clang-cl
    // know the type; every sum is a plain one per line, so not a bit depends on it). AIR: the gentle low pass is in use;
    // LO: lows and mids differ (else the low shelf is a plain gain, which the next filter takes along).
    static constexpr int kWide = 8;
    typedef float V4 __attribute__((vector_size(16)));
    struct Losses {      // one set of filters for each of the lines
        V4 ka[2], kb[2], e[2], lb0[2], lb1[2], la1[2], lz[2], hb0[2], hb1[2], ha1[2], hz[2];
        void get(int k, const Shelf1& lo, const Shelf1& hi, float air, float ka_, float more = 1) {      // more: a plain gain on the high filter
            const int j = k >> 2, m = k & 3;
            ka[j][m] = ka_; kb[j][m] = 1 - ka_; e[j][m] = air; lb0[j][m] = lo.b0; lb1[j][m] = lo.b1; la1[j][m] = lo.a1; lz[j][m] = lo.z; hb0[j][m] = hi.b0 * more; hb1[j][m] = hi.b1 * more; ha1[j][m] = hi.a1; hz[j][m] = hi.z;
        }
        template <bool AIR, bool LO> inline V4 tick(int j, V4 u) {
            if (AIR) { e[j] = ka[j] * u + kb[j] * e[j]; u = e[j]; }
            if (LO) { const V4 w = lb0[j] * u + lz[j]; lz[j] = lb1[j] * u - la1[j] * w; u = w; }
            const V4 v = hb0[j] * u + hz[j]; hz[j] = hb1[j] * u - ha1[j] * v;
            return v;
        }
    };
    template <bool AIR, bool LO> void lose(int i, float* const* row, int n) {
        float* const* y = row + i; Losses a = {};
        for (int k = 0; k < kWide; k++) { const Line& l = line[i + k]; a.get(k, l.lo, l.hi, l.air, l.ka, LO ? 1.f : l.lo.b0); }
        for (int t = 0; t < n; t++) for (int j = 0; j < 2; j++) {
            float* const* o = y + 4 * j;
            const V4 v = a.template tick<AIR, LO>(j, V4{o[0][t], o[1][t], o[2][t], o[3][t]});
            o[0][t] = v[0]; o[1][t] = v[1]; o[2][t] = v[2]; o[3][t] = v[3];
        }
        for (int k = 0; k < kWide; k++) { Line& l = line[i + k]; if (AIR) l.air = a.e[k >> 2][k & 3]; if (LO) l.lo.z = a.lz[k >> 2][k & 3]; l.hi.z = a.hz[k >> 2][k & 3]; }
    }
    // The same while a change is on the way: the new losses fade in over the old ones (f0: how far, df: more per sample).
    // was: what each line was read as at its old length, where that is another one (else the same as row)
    void loseFading(int i, float* const* row, float* const* was, int n, float f0, float df) {
        float* const* y = row + i; float* const* w = was + i; Losses a = {}, b = {};
        for (int k = 0; k < kWide; k++) { const Line& l = line[i + k]; a.get(k, l.lo, l.hi, l.air, l.ka); b.get(k, l.lo0, l.hi0, l.air0, l.ka0); }
        for (int t = 0; t < n; t++) {
            const V4 f = V4{} + (f0 + df * (float)(t + 1));
            for (int j = 0; j < 2; j++) {
                float* const* o = y + 4 * j; float* const* q = w + 4 * j;
                const V4 v0 = b.tick<true, true>(j, V4{q[0][t], q[1][t], q[2][t], q[3][t]}), v1 = a.tick<true, true>(j, V4{o[0][t], o[1][t], o[2][t], o[3][t]}), v = v0 + (v1 - v0) * f;
                o[0][t] = v[0]; o[1][t] = v[1]; o[2][t] = v[2]; o[3][t] = v[3];
            }
        }
        for (int k = 0; k < kWide; k++) {
            Line& l = line[i + k]; const int j = k >> 2, m = k & 3;
            l.air0 = b.e[j][m]; l.lo0.z = b.lz[j][m]; l.hi0.z = b.hz[j][m]; l.air = a.e[j][m]; l.lo.z = a.lz[j][m]; l.hi.z = a.hz[j][m];
        }
    }

    void chunk(const float* inL, const float* inR, float* outL, float* outR, int n) {
        float peak = 0; for (int t = 0; t < n; t++) peak = std::max(peak, std::max(std::fabs(inL[t]), std::fabs(inR[t])));
        if (peak > 1e-7f && inTo > 0) quiet = 0;
        if (swPos == 0) knot();
        const bool fading = fadeLeft > 0;
        const float f0 = fading ? (float)(fadeLen - fadeLeft) / (float)fadeLen : 1.f, df = fading ? 1.f / (float)fadeLen : 0.f;
        // the input: let in softly, shut while held
        float x[2][kChunk];
        if (inGain == inTo && inG1 == inTo) for (int t = 0; t < n; t++) { x[0][t] = inL[t] * inGain; x[1][t] = inR[t] * inGain; }
        else for (int t = 0; t < n; t++) { inG1 += gK * (inTo - inG1); inGain += gK * (inG1 - inGain); x[0][t] = inL[t] * inGain; x[1][t] = inR[t] * inGain; }
        // the diffuser, each side on its own: four channels through four steps of delays and mixes
        for (int s = 0; s < 2; s++) {
            float* row[kCh];
            for (int c = 0; c < kCh; c++) { row[c] = dscr[s][c]; for (int t = 0; t < n; t++) row[c][t] = x[s][t] * 0.5f; }
            for (int st = 0; st < kSteps; st++) {
                for (int c = 0; c < kCh; c++) {
                    DLine& d = dif[s][st][c];
                    d.m.write(row[c], n);
                    const float* r = d.m.past(n + d.len); const float sg = d.sign;
                    if (fading && d.len0 != d.len) {
                        const float* r0 = d.m.past(n + d.len0);
                        for (int t = 0; t < n; t++) { const float f = f0 + df * (float)(t + 1); row[c][t] = (r0[t] + (r[t] - r0[t]) * f) * sg; }
                    } else for (int t = 0; t < n; t++) row[c][t] = r[t] * sg;
                }
                stage::hadamardRows(row, kCh, n);
            }
        }
        // the lines: read, lose what the room loses, sound, mix, take the new sound in, write
        float* row[kMax]; float* was[kMax]; float old[kWide][kChunk];
        float oL[kChunk], oR[kChunk];
        for (int t = 0; t < n; t++) oL[t] = oR[t] = 0;
        const float og = 1.f / std::sqrt((float)side); const bool raw = cur.rawOut;
        for (int i = 0; i < N; i++) {
            const Line& l = line[i]; row[i] = was[i] = scr[i]; float* y = row[i];
            readLine(l, l.len, y, n);
            const bool two = fading && l.len0 != l.len;
            if (two) { was[i] = old[i % kWide]; readLine(l, l.len0, was[i], n); }
            if (raw) {      // heard before the losses
                const float sg = (float)l.outSign * og; float* o = i < side ? oL : oR;
                if (two) { const float* y0 = was[i]; for (int t = 0; t < n; t++) o[t] += sg * (y0[t] + (y[t] - y0[t]) * (f0 + df * (float)(t + 1))); }
                else for (int t = 0; t < n; t++) o[t] += sg * y[t];
            }
            if (fading && i % kWide == kWide - 1) loseFading(i + 1 - kWide, row, was, n, f0, df);
        }
        // (no change on the way) the losses, eight lines side by side
        if (!fading) for (int i = 0; i < N; i += kWide) {
            if (useAir && useLo) lose<true, true>(i, row, n);
            else if (useAir) lose<true, false>(i, row, n);
            else if (useLo) lose<false, true>(i, row, n);
            else lose<false, false>(i, row, n);
        }
        if (fading && (fadeLeft -= n) <= 0) { fadeLeft = 0; step(); }
        if (!raw) for (int i = 0; i < side; i++) {
            const float sl = (float)line[i].outSign * og, sr_ = (float)line[i + side].outSign * og; const float* a = row[i]; const float* b = row[i + side];
            for (int t = 0; t < n; t++) { oL[t] += sl * a[t]; oR[t] += sr_ * b[t]; }
        }
        mixRows(row, N, n);
        // shimmer: on a few lines a share of what goes round is swapped for its octave-up copy (the power stays)
        if (th > 1e-4f || thTo > 1e-4f || thS0 > 1e-4f) {
            if (!shimOn) { for (auto& s : shim) { s.m.clear(); s.z[0] = s.z[1] = s.z[2] = s.z[3] = s.lo = s.h1 = s.h2 = 0; s.pos = 0; } shimOn = true; }
            nShim = N / 8;
            const float dc = (thC1 - thC0) / (float)kChunk, ds = (thS1 - thS0) / (float)kChunk, c0 = thC0 + dc * (float)swPos, s0 = thS0 + ds * (float)swPos;
            for (int k = 0; k < nShim; k++) {
                Shim& s = shim[k]; float* y = row[(N / (2 * nShim)) * (2 * k + 1)];
                float lim[kChunk], low[kChunk]; float z0 = s.z[0], z1 = s.z[1], z2 = s.z[2], z3 = s.z[3], lo = s.lo, h1 = s.h1, h2 = s.h2;
                for (int t = 0; t < n; t++) {
                    lo += loK * (y[t] - lo); low[t] = lo; y[t] -= lo;      // the lows pass by
                    h1 += loK * (y[t] - h1); float v = y[t] - h1; h2 += loK * (v - h2); v -= h2;      // and the heads hear none of them
                    const float a = lpB[0] * v + z0; z0 = lpB[1] * v - lpA[0] * a + z1; z1 = lpB[2] * v - lpA[1] * a;
                    const float b = lpB2[0] * a + z2; z2 = lpB2[1] * a - lpA2[0] * b + z3; z3 = lpB2[2] * a - lpA2[1] * b;
                    lim[t] = b;
                }
                s.z[0] = z0; s.z[1] = z1; s.z[2] = z2; s.z[3] = z3; s.lo = lo; s.h1 = h1; s.h2 = h2;
                s.m.write(lim, n);
                // a head that is `pos` into its window reads W - pos behind the sample it sounds with: q[t] is the sound W
                // before this chunk's sample t, so that read is q[t + pos]
                const float* q = s.m.past(n + W); int pos = s.pos; const int H = W / 2;
                for (int t = 0; t < n; t++) {
                    const int p2 = pos >= H ? pos - H : pos + H, kw = pos <= H ? pos : W - pos;      // kw: 0 where head one jumps, H half way
                    const float g = win[(size_t)kw], up = g * q[t + pos] + (1 - g) * q[t + p2];
                    y[t] = low[t] + (c0 + dc * (float)(t + 1)) * y[t] + (s0 + ds * (float)(t + 1)) * up;
                    if (++pos >= W) pos = 0;
                }
                s.pos = pos;
            }
        } else shimOn = false;
        const float ig = std::sqrt(4.f / (float)side);
        for (int i = 0; i < N; i++) {
            const float* src = dscr[i / side][i & 3]; const float g = ig * (float)line[i].inSign;
            float* y = row[i];
            for (int t = 0; t < n; t++) y[t] += g * src[t];
            line[i].m.write(y, n);
        }
        float outPeak = 0;
        for (int t = 0; t < n; t++) { outL[t] = oL[t]; outR[t] = oR[t]; outPeak = std::max(outPeak, std::max(std::fabs(oL[t]), std::fabs(oR[t]))); }
        swPos = (swPos + n) & (kChunk - 1);
        if (peak <= 1e-7f && outPeak < 1e-7f) { if (quiet <= ringLen) quiet += n; if (quiet > ringLen && !asleep) { clear(); asleep = true; } } else quiet = 0;
    }
};

}}  // namespace al::ring
