// The Look-ahead of a device that works without one too (Compressor, OTT, Multiband Dynamics): how many frames its sound waits
// behind its detector (`look` in ms, 0 to 10). A new device is saved with 0, so it adds no latency. One without the setting is
// from a song made before 24 Dec 2026, when the wait was fixed: it keeps that (kCompMs, kMbandMs), so old songs sound as they did.
// A changed value fades from the old place to the new one over 10 ms, so it never clicks.
#pragma once
#include <algorithm>
#include <cmath>

namespace al {

struct LookAhead {
    static constexpr double kMostMs = 10, kCompMs = 6, kMbandMs = 6.2;   // the most, and the fixed waits of older songs (OTT: kCompMs)
    int cap = 1;              // how many frames the device's delay lines must hold
    int d = 0, was = 0;       // the wait now, and the one it fades from
    // whole frames, rounded down (Multiband Dynamics: to the nearest), as the fixed waits were
    static int frames(double ms, double sr, bool roundOff = false) {
        if (!std::isfinite(ms)) return 0;
        const double f = std::min(kMostMs, std::max(0.0, ms)) * .001 * sr;
        return roundOff ? (int)std::lround(f) : (int)std::floor(f + 1e-6);
    }
    void init(double sr) { cap = (int)std::ceil(kMostMs * .001 * sr) + 2; len_ = std::max(1, (int)std::lround(.01 * sr)); }
    // once a block, with frames() of the setting; a fade that runs is finished first
    void to(int f) {
        if (!set_) { set_ = true; d = was = f; }
        else if (f != d && !left_) { was = d; d = f; left_ = len_; }
    }
    // once a frame: true while it fades, k = the share of the new place
    bool fading(double& k) { if (!left_) return false; left_--; k = 1 - (double)left_ / len_; return true; }

private:
    int left_ = 0, len_ = 1; bool set_ = false;
};

}  // namespace al
