// Waveform levels (task ONE, 22 Dec 2026): the lowest and highest sample of every 64, 256, 1024, 4096 ... frames of a
// recording (left and right mixed), so a waveform of any length is drawn from about one pair per pixel at any zoom.
// About 4 kB per second of audio. Built once from the decoded audio, never changed after that.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace al {
namespace dsp {

// the lowest and highest of n samples, in eight lanes so the compiler uses SIMD without fast-math; 0 always counts
inline void minMax(const float* x, size_t n, float& lo, float& hi) {
    float a[8] = {}, b[8] = {}; size_t i = 0;
    for (; i + 8 <= n; i += 8) for (int j = 0; j < 8; j++) { const float v = x[i + j]; a[j] = v < a[j] ? v : a[j]; b[j] = v > b[j] ? v : b[j]; }
    lo = hi = 0;
    for (int j = 0; j < 8; j++) { lo = std::min(lo, a[j]); hi = std::max(hi, b[j]); }
    for (; i < n; i++) { lo = x[i] < lo ? x[i] : lo; hi = x[i] > hi ? x[i] : hi; }
}
inline int16_t peak16(float v) { return (int16_t)std::lround(std::clamp(v, -1.f, 1.f) * 32767); }

struct PeakLevels {
    static constexpr int kFirst = 64, kStep = 4;
    struct Level {
        std::vector<int16_t> mm;  // min, max pairs (sample * 32767)
        double frames = 0;        // frames one pair covers
        int n() const { return (int)(mm.size() / 2); }
    };
    std::vector<Level> levels;  // finest first

    // R may be null (mono)
    void build(const float* L, const float* R, size_t n) {
        levels.clear();
        if (!n) return;
        Level f;
        f.frames = kFirst;
        f.mm.resize((n + kFirst - 1) / kFirst * 2);
        float m[kFirst];
        for (size_t i = 0, q = 0; i < n; i += kFirst, q += 2) {
            const size_t c = std::min<size_t>(kFirst, n - i);
            const float* x = L + i;
            if (R) { for (size_t j = 0; j < c; j++) m[j] = 0.5f * (L[i + j] + R[i + j]); x = m; }
            float lo, hi;
            minMax(x, c, lo, hi);
            f.mm[q] = peak16(lo); f.mm[q + 1] = peak16(hi);
        }
        levels.push_back(std::move(f));
        while (levels.back().n() > kStep) {
            const Level& a = levels.back();
            Level b;
            b.frames = a.frames * kStep;
            b.mm.assign((size_t)((a.n() + kStep - 1) / kStep) * 2, 0);
            for (int i = 0; i < a.n(); i++) {
                int16_t* o = &b.mm[(size_t)(i / kStep) * 2];
                o[0] = std::min(o[0], a.mm[2 * i]); o[1] = std::max(o[1], a.mm[2 * i + 1]);
            }
            levels.push_back(std::move(b));
        }
    }
    // the coarsest level whose pairs are at most 1.5 pixels wide (else the finest); null when nothing was built
    const Level* pick(double framesPerPixel) const {
        const Level* r = levels.empty() ? nullptr : &levels[0];
        for (const Level& l : levels) if (l.frames <= 1.5 * framesPerPixel) r = &l;
        return r;
    }
};

}  // namespace dsp
}  // namespace al
