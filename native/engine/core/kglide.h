// task NB knob glides (7 Dec 2026, API-43/44's 'NB needs': the user's native 'no clicks' rule; the web need not match).
// A level, mix or gain knob that jumps (a knob move, a stepped automation lane: the engine applies settings once per
// quantum) steps the output and clicks. KGlide follows its target with a one-pole glide of about 10 ms per sample; the
// first value is taken as it is (a device made with a setting starts there, no fade-in). Snaps to the target once it is
// within 1e-9, so a settled knob costs one compare and leaves no tiny values for flushTiny.
#pragma once
#include <cmath>

namespace al {

struct KGlide {
    double v = 0, k = 0;
    bool on = false;
    // the coefficient for a sample rate (once, or each block: cheap)
    void rate(double sr, double ms = 10) { k = 1 - std::exp(-1000.0 / (ms * sr)); }
    // one sample towards t (a NaN target keeps the glide where it is)
    inline double step(double t) {
        if (!on) { if (t == t) { v = t; on = true; } return v; }
        const double d = t - v;
        if (d > 1e-9 || d < -1e-9) v += k * d; else if (d == d) v = t;
        return v;
    }
    // the target reached already (a block can skip the per-sample work)
    bool settled(double t) const { return on && v == t; }
    void jump(double t) { v = t; on = true; }
};

}  // namespace al
