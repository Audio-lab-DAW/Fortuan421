// The built-in "Space" of the Plant and FX instruments: the small room every Plant and FX sound sends into, and a slow
// stereo chorus doubling beside it (12 and 17 ms taps, a 0.35 Hz drift of 3 ms, at half level).
//
// The room is the ring the Mixer's Stage taught (dsp/al_ring.h, docs/reverb-ring.md) in its light form: 16 delay lines
// behind the lossless diffuser, mixed by a Hadamard matrix. Before, it was eight lines with a Householder mix: its
// first tenth of a second was single echoes, and each line fed three quarters of itself back to itself, so a short
// sound rang on eight notes of its own (a flutter on drums and zaps). Now it is a dense cloud from its first moment.
// Kept from the old room, so every preset and every song stays what it was (docs/space-room.md has the numbers):
//   - one fixed room: it rings 1.5 s at the bottom and the highs die as the old one made them die (its one-pole low
//     pass at 6500 Hz once per trip, as loss per second), the lines span what the old eight spanned (24 to 53 ms),
//     so the room begins when it did;
//   - what goes in: both sides summed, from 120 Hz up. The top is 7 kHz now, not 9: a ring whose long lines lose
//     more keeps more of its highest octave than the old eight lines did, and this brings the room's tone back;
//   - how loud it is: the old lines' energy over this ring's (ring::Plan::energy), times kTrim (+1.2 dB): the old
//     Householder room was that much louder than its lines' energy says, because the path from line i to line j and
//     the one from j to i arrived together. Measured on noise and on every preset, not guessed;
//   - the chorus doubling, sample for sample.
// The instrument hands over up to kChunk samples at a time: its sound for the room and its Space knob per sample (a
// glide on the RETURN, so a turned knob changes the room that already rings at once, H20).
// Rest: after 100 ms of exact silence going in, the doubling is empty and starts again from its first position with
// the next sound; half a second after the ring's sound fell under -140 dB it is put to rest. Both moments are counted
// in samples, and the ring wakes on the very sample that brings sound, so the sound is the same bits for every block
// size and whether or not the instrument slept in between (Instrument::restsExact). At rest it costs nothing.
// Float ring, no allocation and no locks after prepare().
#pragma once
#include <algorithm>
#include <cmath>
#include "../dsp/al_dsp.h"
#include "../dsp/al_ring.h"

namespace al {
namespace inst {

class SpaceRoom {
public:
    static constexpr int kChunk = ring::Ring::kChunk;      // the most samples one process() call takes
    // the old room's eight lines (samples at 48 kHz): the ring's span, its loudness and its damping come from them
    static constexpr int kOld[8] = {1153, 1327, 1499, 1693, 1879, 2083, 2297, 2539};
    static constexpr double kRt60 = 1.5, kDampHz = 6500, kIn = .35, kOut = .55, kInTop = 7000, kTrim = 1.148;

    // what is asked of the ring, and (gain) how loud it must be for the old room's level
    static ring::Set plan(double* tOld = nullptr, double* keepOld = nullptr) {
        double t = 0, keep = 0;
        for (int i = 0; i < 8; i++) { const double s = kOld[i] / 48000.0; t += s / 8; keep += std::exp(-13.815510557964274 * s / kRt60) / 8; }
        ring::Set s;
        s.lines = 16; s.seed = 27;
        s.tMin = kOld[0] / 48000.0; s.tMax = kOld[7] / 48000.0;
        s.dif = 0.008;
        s.rt[0] = s.rt[1] = s.rt[2] = kRt60; s.pole = kDampHz; s.poleT = t;
        if (tOld) *tOld = t;
        if (keepOld) *keepOld = keep;
        return s;
    }

    void prepare(double sr) {
        sr_ = sr;
        double keepOld = 0; const ring::Set s = plan(nullptr, &keepOld);
        rg_.prepare(sr, s.tMax + 0.004, s.dif + 0.004, 0);
        rg_.set(s);
        // the old room: an impulse went into all eight lines at kIn, each side heard four of them after their losses
        // at kOut. The ring gives Plan::energy for the same sound on both of its sides.
        gRing_ = kTrim * std::sqrt(kOut * kOut * 4 * kIn * kIn * keepOld / std::max(1e-9, 1 - keepOld) / std::max(1e-9, rg_.planOf(s).energy(s, sr, 1)));
        chL_.allocate((size_t)(.03 * sr) + 8); chR_.allocate((size_t)(.03 * sr) + 8);
        lfo_.setRate(.35, sr);
        inLp_.set(kInTop, sr); inHp_.set(120, sr);
        restIn_ = (long)(.1 * sr); restRing_ = (long)(.5 * sr); doorStep_ = 1 / (.02 * sr);
        reset();
    }
    void reset() {
        rg_.rest(); calm_ = 0;
        chL_.reset(); chR_.reset(); lfo_.reset(0); inLp_.reset(); inHp_.reset(); idle_ = restIn_; door_ = 1;
    }
    // true while the doubling or the ring still holds sound
    bool ringing() const { return idle_ < restIn_ || !rg_.sleeping(); }

    // send: the instrument's sound for the room, both sides summed (n samples, n <= kChunk). ret: its Space knob per
    // sample (0 to 1). Adds the room's answer times ret to L and R.
    void process(const double* send, const double* ret, float* L, float* R, int n) {
        if (idle_ >= restIn_ && rg_.sleeping()) {      // at rest: stays there until sound comes with the knob open
            int k = 0; while (k < n && (send[k] == 0 || ret[k] <= 1e-7)) { if (send[k] != 0) door_ = 0; k++; }   // a note held while Space is at 0: the door is shut, or opening it clicks
            if (k == n) return;
        }
        double cl[kChunk], cr[kChunk]; float x[kChunk], wl[kChunk], wr[kChunk];
        // the chorus doubling (two drifting taps, one each side) and the band that goes into the ring
        for (int t = 0; t < n; t++) {
            // Space at 0: nothing goes in. Opened again, the sound is let in over 20 ms (a held note would click otherwise)
            if (ret[t] > 1e-7) { if (door_ < 1) door_ = std::min(1.0, door_ + doorStep_); } else door_ = 0;
            const double m = send[t] * door_;
            if (m != 0) idle_ = 0;
            else if (idle_ >= restIn_) { cl[t] = cr[t] = 0; x[t] = 0; continue; }
            else if (++idle_ >= restIn_) { lfo_.reset(0); inLp_.reset(); inHp_.reset(); cl[t] = cr[t] = 0; x[t] = 0; continue; }
            chL_.push(m); chR_.push(m);
            const double lf = lfo_.tick(dsp::Lfo::Sine) * .003 * sr_;
            cl[t] = chL_.read(.012 * sr_ + lf); cr[t] = chR_.read(.017 * sr_ - lf);
            inHp_.tick(inLp_.tick(m)); x[t] = (float)inHp_.hp;
        }
        // the ring. Put to rest by the sample: restRing_ samples after the last one that was over -140 dB going in or
        // coming out (the ring's own, later sleep would depend on how the calls cut the time up).
        for (int at = 0; at < n;) {
            if (rg_.sleeping()) {
                int k = at; while (k < n && std::fabs(x[k]) <= kQuiet) { wl[k] = wr[k] = 0; k++; }
                if (k == n) break;
                at = k; calm_ = 0;
            }
            const int m = (int)std::min<long>(n - at, restRing_ - calm_);
            rg_.process(x + at, x + at, wl + at, wr + at, m);
            int last = -1;
            for (int t = 0; t < m; t++) if (std::fabs(x[at + t]) > kQuiet || std::fabs(wl[at + t]) >= kQuiet || std::fabs(wr[at + t]) >= kQuiet) last = t;
            calm_ = last < 0 ? calm_ + m : m - 1 - last;
            at += m;
            if (calm_ >= restRing_) { rg_.rest(); calm_ = 0; }
        }
        for (int t = 0; t < n; t++) {
            L[t] += (float)(ret[t] * (.5 * cl[t] + gRing_ * wl[t]));
            R[t] += (float)(ret[t] * (.5 * cr[t] + gRing_ * wr[t]));
        }
    }

private:
    static constexpr float kQuiet = 1e-7f;
    double sr_ = 48000, gRing_ = 1, door_ = 1, doorStep_ = 1;
    long idle_ = 0, restIn_ = 4800, calm_ = 0, restRing_ = 24000;
    ring::Ring rg_;
    dsp::DelayLine chL_, chR_;
    dsp::OnePole inLp_, inHp_;
    dsp::Lfo lfo_;
};

}  // namespace inst
}  // namespace al
