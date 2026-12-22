// A whole-sample stereo delay that can change its length without a click: the delay compensation's lines (mix/bus_graph.h) and
// the Rack's (core/dev_rack.h). run() plays the frames `want` frames late; when `want` changes, the two places in the line are
// crossfaded over 20 ms, as soon as the line holds that much sound. No allocation in run(): make() and grow() (the loading or command thread) set the longest delay.
#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>

namespace al {

struct DelayRing {
    std::vector<float> L, R; size_t pos = 0;
    int cur = 0, next = 0, fade = 0;         // the delay heard now, the one faded to, and how far the fade is (0: none)
    int held = 0;                            // how many of its newest frames are real sound: a longer delay waits until the line holds it
    int cap() const { return (int)L.size(); }
    void make(int longest) { L.assign((size_t)std::max(0, longest), 0.f); R.assign(L.size(), 0.f); pos = 0; cur = next = fade = 0; held = cap(); }
    void start(int d) { cur = next = std::max(0, std::min(d, cap())); fade = 0; }   // a clean start: no fade
    void clear() { std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); pos = 0; held = cap(); }
    // a longer line that keeps what it held; the delay heard now stays, run() fades to the new one
    void grow(int longest) {
        const size_t D = L.size(), n = (size_t)std::max(0, longest);
        if (n <= D) return;
        std::vector<float> a(n, 0.f), b(n, 0.f);
        for (size_t j = 1; j <= D; j++) { const size_t k = (pos + D - j) % D; a[n - j] = L[k]; b[n - j] = R[k]; }
        L.swap(a); R.swap(b); pos = 0;
    }
    // l, r: n frames in place; F: the fade's length in frames
    void run(float* l, float* r, int n, int want, int F) {
        const int D = cap(); if (!D) return;
        want = std::max(0, std::min(want, D));
        if (!fade && want != cur && held >= want) { next = want; fade = 1; }
        if (held < D) held = std::min(D, held + n);
        if (!fade && cur == D) {
            for (int i = 0; i < n; i++) {
                const float xl = l[i], xr = r[i];
                l[i] = L[pos]; r[i] = R[pos]; L[pos] = xl; R[pos] = xr;
                if (++pos == (size_t)D) pos = 0;
            }
            return;
        }
        auto at = [&](int d) { return pos >= (size_t)d ? pos - (size_t)d : pos + (size_t)(D - d); };
        for (int i = 0; i < n; i++) {
            const float xl = l[i], xr = r[i];
            const size_t ka = at(cur);
            float yl = cur ? L[ka] : xl, yr = cur ? R[ka] : xr;
            if (fade) {
                const size_t kb = at(next);
                const float bl = next ? L[kb] : xl, br = next ? R[kb] : xr, k = (float)fade / F;
                yl += (bl - yl) * k; yr += (br - yr) * k;
                if (++fade > F) { cur = next; fade = 0; }
            }
            l[i] = yl; r[i] = yr; L[pos] = xl; R[pos] = xr;
            if (++pos == (size_t)D) pos = 0;
        }
    }
};

}  // namespace al
