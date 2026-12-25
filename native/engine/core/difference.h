// Hear only what an effect changes (alengine 1.77, Ilja, 24 Dec 2026): one device of the playing song is listened to, what comes out of
// it minus what went in. What went in waits as long as the device itself is late (its look-ahead, a plug-in's reported latency), or
// the difference would be an echo and not a difference. The chain fills it while it runs that device (graph.h); its sound is not
// touched. Made by the command thread; in() and out() run on the audio thread that owns the chain: no allocation, no lock.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <vector>
#include "delay_ring.h"

namespace al {

struct Difference {
    static constexpr int kRoom = 1 << 16;   // frames the dry sound can wait: a device that is later than this is heard 1.4 s off at 48 kHz
    static constexpr int kBlock = 4096;     // kMaxBlock (graph.h)
    DelayRing dry; std::vector<float> L, R; int node = -2, slot = -1, n = 0; uint64_t id = 0;   // node: its track in the graph (-2: the master); slot: its place in that chain; n: how many frames of the difference are in L and R; 0 = the device did not run
    int fade = 1;
    void make(double sr, int late) { dry.make(kRoom); dry.start(late); dry.held = 0; L.assign(kBlock, 0.f); R.assign(kBlock, 0.f); fade = std::max(64, (int)(sr * 0.02)); }
    void in(const float* a, const float* b, int m, int late) {
        n = 0; if (m > kBlock) return;
        std::memcpy(L.data(), a, sizeof(float) * (size_t)m); std::memcpy(R.data(), b, sizeof(float) * (size_t)m);
        dry.run(L.data(), R.data(), m, late, fade); n = m;
    }
    void out(const float* a, const float* b) {
        // until the line holds as much as the device is late there is no difference to hear
        const bool full = dry.held - n >= dry.cur;
        for (int i = 0; i < n; i++) { const float x = a[i] - L[i], y = b[i] - R[i]; L[i] = full && std::isfinite(x) ? x : 0.f; R[i] = full && std::isfinite(y) ? y : 0.f; }
    }
};

}  // namespace al
