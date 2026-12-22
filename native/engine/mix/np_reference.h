// The reference track (native/app/rest/references.cpp): a finished song the app plays in place of the mix, wired as in the web
// app: mix -> gain 1 or 0, reference -> gain 0 or 1, both -> the listening stage (stereo, mono, side, sub, small speaker). The
// mix keeps running underneath and every meter still reads it. A change of side or level is a 4 ms one-pole ramp (no click).
// The app hands over shared samples (nothing is copied); the device's thread never frees memory (pv_preview.h).
#pragma once
#include <atomic>
#include <cmath>

#include "pv_preview.h"

namespace al { namespace ref {

struct Reference {
    pv::Preview pv;
    std::atomic<bool> on{false};       // the reference is heard, not the mix
    std::atomic<float> gain{1.f};
    // the device thread only
    float mixG = 1.f, refG = 0.f;

    bool idle() const { return !on.load(std::memory_order_relaxed) && mixG == 1.f && !pv.playing(); }
    void process(float* L, float* R, int frames, double rate) {
        if (idle() || !(rate > 0)) return;
        const bool o = on.load(std::memory_order_relaxed);
        const float a = (float)(1 - std::exp(-1 / (.004 * rate))), mt = o ? 0.f : 1.f, rt = o ? gain.load(std::memory_order_relaxed) : 0.f;
        for (int at = 0; at < frames;) {
            const int n = std::min(256, frames - at); float l[256] = {}, r[256] = {};
            pv.mix(l, r, n, rate);
            for (int i = 0; i < n; i++) {
                mixG += (mt - mixG) * a; refG += (rt - refG) * a;
                L[at + i] = std::max(-1.f, std::min(1.f, L[at + i] * mixG + l[i] * refG)); R[at + i] = std::max(-1.f, std::min(1.f, R[at + i] * mixG + r[i] * refG));
            }
            at += n;
        }
        if (std::fabs(mixG - mt) < 1e-5f) mixG = mt;
        if (std::fabs(refG - rt) < 1e-5f) refG = rt;
    }
};

}}  // namespace al::ref
