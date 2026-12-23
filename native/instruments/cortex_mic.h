// Cortex on a live microphone: how much the input is turned up, when it counts as silence, and a guard against the loop from the
// speakers back into the microphone. A microphone's level is anything from -60 dB (a quiet USB microphone, spoken into) to -10 dB;
// the network was trained on loudness around -10 to -40 dB, so without this a quiet microphone plays nothing at all.
// frame() runs once per control frame (4 ms) on the audio thread; gain() is read per sample. No allocation.
#pragma once
#include <algorithm>
#include <cmath>

namespace al {
namespace crx {

class MicLevel {
public:
    static constexpr double kTarget = -18, kMost = 42, kStart = 20, kOver = 8, kDip = 8, kDt = 1.0 / 250;
    void reset() { *this = MicLevel(); }
    // now: the input's loudness as it came in (dBA); voiced: a pitch was found. Returns true when the input counts as sound
    bool frame(double now, bool voiced) {
        t_ += kDt;
        // the loudness window (10 ms) is shorter than a period of a low voice: hold its tops, 0.5 dB per frame down
        env_ = std::max(now, env_ - 0.5);
        const double rawDb = env_;
        // the room's own noise: falls at once, rises while nothing with a pitch sounds
        if (rawDb < floor_) floor_ = std::max(-90.0, floor_ + (rawDb - floor_) * 0.2);
        else floor_ += std::min(rawDb - floor_, (voiced ? 0.2 : t_ < 2 ? 25.0 : 6.0) * kDt);
        if (rawDb > floor_ + (hold_ > 0 ? kOver / 2 : kOver)) hold_ = 12; else if (hold_ > 0) hold_--;   // 50 ms, so a soft end is not chopped
        const bool open = hold_ > 0;
        if (open && voiced && probe_ == 0) {   // how loud this voice is: up at once, down slowly (soft notes stay soft)
            level_ = level_ < -150 ? rawDb : rawDb > level_ ? level_ + (rawDb - level_) * 0.05 : std::max(rawDb, level_ - 1.5 * kDt);
            want_ = std::clamp(kTarget - level_, -12.0, kMost);
        }
        cap_ = std::min(kMost, cap_ + 0.2 * kDt);
        const double w = std::min(want_, cap_);
        db_ += std::clamp(w - db_, -90 * kDt, 45 * kDt);
        to_ = (float)std::pow(10.0, db_ / 20);
        loop(rawDb, open);
        return open;
    }
    // the factor for the next input sample; the steps of 4 ms are smoothed over about 3 ms
    float gain() { g_ += (to_ - g_) * 0.007f; return g_; }
    double db() const { return db_; }
    double duckDb() const { return dip_; }
    double floorDb() const { return floor_; }
    int loops() const { return loops_; }

private:
    // the loop guard: after 3 s without a pause Cortex gets 8 dB quieter for 0.7 s. A voice does not care; a loop from the
    // speakers dies away with it. Then the input is turned down for good, until the loop cannot carry itself any more.
    void loop(double rawDb, bool open) {
        slow_ += (rawDb - slow_) * 0.03;
        if (probe_ == 0) {
            shut_ = open ? 0 : shut_ + 1;
            if (shut_ > 25) { run_ = 0; next_ = 750; }   // a breath of 0.1 s
            if (++run_ >= next_) { probe_ = 1; before_ = slow_; dip_ = -kDip; }
            return;
        }
        if (++probe_ < 170) return;
        dip_ = 0; probe_ = 0; run_ = 0;
        if (slow_ < before_ - 5) { cap_ = std::max(-24.0, std::min(cap_, db_) - 10); loops_++; next_ = 250; }
        else next_ = std::min(next_ * 3, 7500);
    }
    double t_ = 0, env_ = -100, floor_ = -85, level_ = -200, want_ = kStart, cap_ = kMost, db_ = kStart, slow_ = -100, before_ = 0, dip_ = 0;
    float g_ = 10, to_ = 10;   // kStart
    int probe_ = 0, run_ = 0, next_ = 750, shut_ = 0, loops_ = 0, hold_ = 0;
};

}  // namespace crx
}  // namespace al
