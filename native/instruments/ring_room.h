// The light ring as an instrument's own small reverb (Ilja, 24 Dec 2026: what the Mixer's Stage taught, in every reverb
// it fits). ring::Ring (dsp/al_ring.h, docs/reverb-ring.md) with 16 lines and nothing it does not need here (no swing,
// no shimmer), fed with the sound's middle, as the small room it replaces was. Used by Ballistic (venom.cpp). The
// instrument hands it blocks, not samples, and mixes what comes back itself.
//
// It rests by itself: 0.15 s after the last sample over -140 dB went in or came out it is emptied and costs nothing until
// sound comes in again. That is longer than any gap between two echoes here, and it is counted in samples, so the sound is
// the same whatever block size the engine calls with.
#pragma once
#include <algorithm>
#include <cmath>
#include "../dsp/al_ring.h"

namespace al {
namespace inst {

class RingRoom {
public:
    // off the audio thread. maxLine, maxDif: the longest line and the longest smear a Set will ask for (seconds)
    void prepare(double sr, double maxLine, double maxDif) {
        rg_.prepare(sr, maxLine, maxDif, 0); limit_ = (long)(.15 * sr); gK_ = (float)(1 - std::exp(-1 / (.010 * sr))); quiet_ = 0; first_ = true;
    }
    // what the room is, and its loudness: `gain` is on the ring's output. While it rings a new one fades in, no step.
    void set(const ring::Set& s, double gain) {
        rg_.set(s); gTo_ = (float)gain;
        if (first_ || rg_.sleeping()) g_ = gTo_;
        first_ = false;
    }
    ring::Plan planOf(const ring::Set& s) const { return rg_.planOf(s); }
    // a change is on its way: the ring takes the next one when this one is done, so there is no use in asking before
    bool busy() const { return !rg_.sleeping() && rg_.busy(); }
    bool sleeping() const { return rg_.sleeping(); }
    void rest() { if (!rg_.sleeping()) rg_.rest(); quiet_ = 0; g_ = gTo_; }
    // in: the sound's middle. outL, outR: the room alone. Not in place.
    void process(const float* in, float* outL, float* outR, int n) {
        for (int at = 0; at < n;) {
            const int m = (int)std::min<long>(n - at, limit_ - quiet_);
            rg_.process(in + at, in + at, outL + at, outR + at, m);
            if (rg_.sleeping()) { quiet_ = 0; g_ = gTo_; at += m; continue; }
            int last = at + m - 1;      // the last sample anything was heard in (nearly always the last one there is)
            while (last >= at && std::fabs(in[last]) <= kFloor && std::fabs(outL[last]) <= kFloor && std::fabs(outR[last]) <= kFloor) last--;
            quiet_ = last < at ? quiet_ + m : at + m - 1 - last;
            if (g_ == gTo_) for (int t = at; t < at + m; t++) { outL[t] *= g_; outR[t] *= g_; }
            else for (int t = at; t < at + m; t++) { g_ += gK_ * (gTo_ - g_); if (std::fabs(gTo_ - g_) < 1e-6f * gTo_) g_ = gTo_; outL[t] *= g_; outR[t] *= g_; }
            at += m;
            if (quiet_ >= limit_) rest();
        }
    }

private:
    static constexpr float kFloor = 1e-7f;
    ring::Ring rg_;
    long quiet_ = 0, limit_ = 7200; float g_ = 1, gTo_ = 1, gK_ = .002f; bool first_ = true;
};

// The one-pole low pass y += (1 - keep) (x - y) at 48 kHz, as the frequency ring::Set::pole asks for: the old rooms' loss
// of highs on each trip, which now is the same at every sample rate.
inline double poleOfKeep(double keep) { return -std::log(keep) * 48000 / (2 * stage::kPi); }

}  // namespace inst
}  // namespace al
