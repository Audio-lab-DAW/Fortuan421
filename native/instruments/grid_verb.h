// SPDX-License-Identifier: GPL-3.0-or-later
// The Grid's Reverb module on the ring the Mixer's Stage taught (dsp/al_ring.h, docs/reverb-ring.md; Ilja, 24 Dec 2026:
// "use what you learned here to implement it into other devices like Reverb and other appropriate devices").
//
// Before, the module was eight delay lines mixed by a Householder matrix: for its first tenth of a second one heard
// single echoes (a tenth of a real room's density at 30 ms, never more than six tenths), and a held note could fall
// 20 to 40 dB into a hole between its few resonances. Now it is the ring: 32 lines behind the lossless diffuser where
// the module runs once for the whole instrument, 16 where a patch runs it in every voice. Dense from its first moment,
// no holes between the resonances, and the resonances themselves stand out less at the long Sizes.
// Kept from the old module, so every patch and every song stays what it was:
//   - how long it rings at every frequency: half the Size in seconds in the lows (never under 0.15 s), and the highs
//     dying as the old lines' low pass made them die, once per trip, turned into loss per second;
//   - its tone: the 4.2 kHz low pass in front, the output heard after the lines' losses;
//   - its loudness: the wet sound holds the energy the old eight lines gave for the same Size;
//   - when it begins: the first sound arrives 21.5 ms after the dry one, as before.
// New: the longest line is half as long again as the old one (81 ms): half as many resonances again per line.
//
// One sample in, one sample out, like every Grid module, so it sits wherever a patch puts it: once behind all voices,
// once in every voice, or inside a loop of cables. The ring itself works on knots of 64 samples, so the module hands
// it 64 samples at a time and gives out what the ring made of the 64 before; the lines are laid 64 samples shorter
// than the old ones, which puts the first sound back where it was. A knot starts where the module's sound starts
// (reset() and the silence before a note), never at the engine's block edge: the sound is the same at any block size.
// Size is read at the knots; a new Size fades in over 21 ms (the ring's own fade), its loudness with it.
// Cost (docs/reverb-ring.md has the table): 32 lines once per instrument, 16 lines per sounding voice.
#pragma once
#include <algorithm>
#include <cmath>
#include "../dsp/al_dsp.h"
#include "../dsp/al_ring.h"

namespace al {
namespace inst {

// What a Size asks of the ring, and how loud the ring must be for the old module's level
struct GridVerbPlan {
    static constexpr int kChunk = ring::Plan::kChunk;
    // the old module's eight lines, in samples at 48 kHz: the span, the loudness and the damping come from them
    static constexpr int kOld[8] = {1031, 1229, 1427, 1627, 1831, 2053, 2311, 2579};
    static constexpr double kOldMean = 14088 / 8.0 / 48000.0;      // their mean, seconds
    static constexpr double kDif = 0.010;                          // the diffuser's smear, seconds
    // kSpan: the longest line against the old one. kPole, kTop8: the highs' loss (ring::Set pole and top8), fitted so that
    // the ring times from 1 to 16 kHz are the old module's within 3 % at Sizes 0.9 to 6
    static constexpr double kSpan = 1.5, kPole = 5600, kTop8 = 20;
    static constexpr unsigned kSeed = 30, kSeedLight = 33;      // the evenest of forty layouts each
    static double ringTime(double size) { return std::max(.15, .5 * size); }      // seconds to fall 60 dB in the lows
    ring::Set set; double keepOld = .5, rt = .9;
    void make(double size, double sr, bool light) {
        rt = ringTime(size);
        keepOld = 0; for (int i = 0; i < 8; i++) keepOld += std::exp(-13.815510557964274 * (kOld[i] / 48000.0) / rt) / 8;
        ring::Set& s = set;
        s.lines = light ? 16 : 32; s.seed = light ? kSeedLight : kSeed;
        s.dif = kDif;
        s.rt[0] = s.rt[1] = s.rt[2] = rt; s.f1 = 400;
        s.pole = kPole; s.poleT = kOldMean;      // the old low pass, once per trip of the old lines' mean length
        s.air = 0; s.top8 = kTop8; s.hold = false; s.rawOut = false; s.mod = 0; s.shim = 0;
        // The first sound comes when the old one came (after the shortest old line): the ring answers one knot late
        // and its diffuser's quickest way takes a moment, so its shortest line is that much shorter. The longest line
        // is half as long again as the old one: more resonances for the long Sizes, and nothing costs more for it.
        s.tMin = kOld[0] / 48000.0; s.tMax = kSpan * kOld[7] / 48000.0;
        ring::Plan p; p.lay(s, sr, 0, 1 << 30, 1 << 30);
        int lead = 1 << 30, first = 1 << 30;
        for (int a = 0; a < 2; a++) { int q = 0; for (int st = 0; st < ring::Plan::kSteps; st++) { int m = 1 << 30; for (int c = 0; c < ring::Plan::kCh; c++) m = std::min(m, p.dlen[a][st][c]); q += m; } lead = std::min(lead, q); }
        for (int i = 0; i < p.n; i++) first = std::min(first, p.len[i]);
        s.tMin = std::max(.004, 2 * s.tMin - (first + kChunk + lead) / sr);      // (first: the shortest line the plan laid for that tMin)
    }
    // the gain on the ring's output: the old lines' energy (heard after their losses, times the old wet gain of
    // 0.62 over the root of the ring time) over this ring's
    double gain(const ring::Plan& p, double sr) const {
        const double eOld = .62 * .62 / rt * keepOld / std::max(1e-9, 1 - keepOld);
        return std::sqrt(eOld / std::max(1e-12, p.energyFor(sr, rt)));
    }
};

class GridVerb {
public:
    static constexpr int kChunk = GridVerbPlan::kChunk;
    // light: 16 lines in place of 32 (a Reverb that runs in every voice)
    void prepare(double sr, bool light = false) {
        sr_ = sr > 0 ? sr : 48000; sr = sr_; light_ = light;
        rg_.prepare(sr, GridVerbPlan::kSpan * GridVerbPlan::kOld[7] / 48000.0 + .002, GridVerbPlan::kDif + .001, 0);
        // What this module never asks of the ring needs no memory: the shimmer's, and in the light form the upper 16
        // lines' (a note that starts in a voice clears its ring: half the memory is half the work). The ring touches
        // neither as long as Shimmer is 0 and the lines stay 16; grid_verb_check runs this under the sanitizers.
        for (auto& sh : rg_.shim) sh.m.init(1);
        if (light) for (int i = 16; i < ring::Ring::kMax; i++) rg_.line[i].m.init(1, 1);
        inL_.set(4200, sr); inR_.set(4200, sr);
        gk_ = 1 - std::exp(-1 / (.008 * sr));
        size_ = -1; used_ = true; reset();
    }
    // silence, and the next sample starts a knot
    void reset() {
        if (used_) { rg_.rest(); for (int c = 0; c < 2; c++) for (int t = 0; t < kChunk; t++) in_[c][t] = out_[c][t] = 0; inL_.reset(); inR_.reset(); used_ = false; }
        pos_ = 0; snap_ = true; g_ = gTo_;
    }
    void tick(double xl, double xr, double size, double& ol, double& orr) {
        if (pos_ == 0 && size != size_) aim(size);      // the knob, at the knots
        g_ += gk_ * (gTo_ - g_);
        ol = out_[0][pos_] * g_; orr = out_[1][pos_] * g_;
        const double a = inL_.tick(xl), b = inR_.tick(xr);
        if (a != 0 || b != 0) used_ = true;
        in_[0][pos_] = (float)a; in_[1][pos_] = (float)b;
        if (++pos_ == kChunk) { pos_ = 0; rg_.process(in_[0], in_[1], out_[0], out_[1], kChunk); }
    }

private:
    void aim(double size) {
        size_ = size;
        GridVerbPlan pl; pl.make(size, sr_, light_);
        rg_.set(pl.set);
        gTo_ = pl.gain(rg_.planOf(pl.set), sr_);
        if (snap_ || rg_.sleeping()) g_ = gTo_;      // nothing rings: the level is where it is asked
        snap_ = false;
    }
    double sr_ = 48000, size_ = -1, g_ = 1, gTo_ = 1, gk_ = 1;
    int pos_ = 0; bool used_ = true, snap_ = true, light_ = false;
    ring::Ring rg_;
    dsp::OnePole inL_, inR_;
    float in_[2][kChunk] = {}, out_[2][kChunk] = {};
};

}  // namespace inst
}  // namespace al
