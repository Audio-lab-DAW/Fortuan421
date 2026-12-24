// Waveform levels (task ONE, 22 Dec 2026): the lowest and highest sample of every 64, 256, 1024, 4096 ... frames of a
// recording (left and right mixed), so a waveform of any length is drawn from about one pair per pixel at any zoom.
// Beside each pair: how loud the sound is there (30 ms around it), for the solid part of a waveform.
// And for the whole sound, every 10 ms: how hard a hit lands there (`impact`), for the light in the faint part.
// About 6 kB per second of audio. Built once from the decoded audio, never changed after that.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "al_level.h"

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
        std::vector<uint16_t> loud;  // per pair: the loudest 30 ms RMS in it x 1.41 (a steady tone = its peak), * 32767
        double frames = 0;        // frames one pair covers
        int n() const { return (int)(mm.size() / 2); }
    };
    std::vector<Level> levels;  // finest first
    std::vector<uint8_t> hits;  // per hitFrames (about 10 ms): 0 = no hit, 255 = the hardest; comes in over 20 ms, a third left after 170 ms
    double hitFrames = 0;

    // R may be null (mono)
    void build(const float* L, const float* R, size_t n, double sr = 48000) {
        levels.clear();
        hits.clear();
        if (!n) return;
        Level f;
        f.frames = kFirst;
        f.mm.resize((n + kFirst - 1) / kFirst * 2);
        std::vector<double> sq(f.mm.size() / 2);  // sum of squares per pair
        float m[kFirst];
        for (size_t i = 0, q = 0; i < n; i += kFirst, q += 2) {
            const size_t c = std::min<size_t>(kFirst, n - i);
            const float* x = L + i;
            if (R) { for (size_t j = 0; j < c; j++) m[j] = 0.5f * (L[i + j] + R[i + j]); x = m; }
            float lo, hi;
            minMax(x, c, lo, hi);
            f.mm[q] = peak16(lo); f.mm[q + 1] = peak16(hi);
            sq[q / 2] = sumSquares(x, c);
        }
        {   // the window lies around each pair, so a hit is loud where it is and not after it
            const long N = (long)sq.size(), w = std::max(0L, std::lround(0.015 * sr / kFirst - 0.5));
            f.loud.resize((size_t)N);
            double sum = 0;
            for (long i = 0; i < std::min(w, N); i++) sum += sq[(size_t)i];
            for (long i = 0; i < N; i++) {
                if (i + w < N) sum += sq[(size_t)(i + w)];
                if (i - w > 0) sum -= sq[(size_t)(i - w - 1)];
                const double fr = std::min((double)n, (double)(i + w + 1) * kFirst) - (double)std::max(0L, i - w) * kFirst;
                f.loud[(size_t)i] = (uint16_t)std::lround(std::min(1.0, std::sqrt(std::max(0.0, sum) * 2 / fr)) * 32767);
            }
        }
        findHits(f, sr);
        levels.push_back(std::move(f));
        while (levels.back().n() > kStep) {
            const Level& a = levels.back();
            Level b;
            b.frames = a.frames * kStep;
            b.mm.assign((size_t)((a.n() + kStep - 1) / kStep) * 2, 0);
            b.loud.assign(b.mm.size() / 2, 0);
            for (int i = 0; i < a.n(); i++) {
                b.loud[(size_t)(i / kStep)] = std::max(b.loud[(size_t)(i / kStep)], a.loud[(size_t)i]);
                int16_t* o = &b.mm[(size_t)(i / kStep) * 2];
                o[0] = std::min(o[0], a.mm[2 * i]); o[1] = std::max(o[1], a.mm[2 * i + 1]);
            }
            levels.push_back(std::move(b));
        }
    }
    // How hard the sound hits between two frames, 0 to 1: the highest there, or between two entries when both frames lie in one
    float impact(double f0, double f1) const {
        if (hits.empty()) return 0;
        const long N = (long)hits.size();
        if (f1 - f0 < hitFrames) {
            const double at = std::clamp((f0 + f1) / 2 / hitFrames - 0.5, 0.0, (double)(N - 1));
            const long i = (long)at, j = std::min(i + 1, N - 1);
            return float((hits[(size_t)i] + (hits[(size_t)j] - hits[(size_t)i]) * (at - (double)i)) / 255);
        }
        uint8_t m = 0;
        for (long i = std::max(0L, (long)(f0 / hitFrames)), e = std::min(N, (long)std::ceil(f1 / hitFrames)); i < e; i++) m = std::max(m, hits[(size_t)i]);
        return m / 255.f;
    }
    // the coarsest level whose pairs are at most 1.5 pixels wide (else the finest); null when nothing was built
    const Level* pick(double framesPerPixel) const {
        const Level* r = levels.empty() ? nullptr : &levels[0];
        for (const Level& l : levels) if (l.frames <= 1.5 * framesPerPixel) r = &l;
        return r;
    }

private:
    // A hit is a peak that stands out of the 120 ms before it, measured against the sound's highest peak. Both the loudness and the
    // usual peak before it count, so neither a steady tone nor steady noise is a row of hits.
    void findHits(const Level& f, double sr) {
        const long per = std::max(1L, std::lround(0.01 * sr / kFirst)), N = (f.n() + per - 1) / per, kBack = 12;
        hitFrames = (double)(per * kFirst);
        std::vector<float> p((size_t)N), l((size_t)N), o((size_t)N), e((size_t)N);
        float top = 0;
        for (long i = 0; i < f.n(); i++) {
            const size_t b = (size_t)(i / per), k = (size_t)i;
            p[b] = std::max(p[b], (float)std::max(-(int)f.mm[2 * k], (int)f.mm[2 * k + 1]) / 32767.f);
            l[b] = std::max(l[b], f.loud[k] / 32767.f);
            top = std::max(top, p[b]);
        }
        top = std::max(top, 0.05f);
        // before the sound starts: as after its first 120 ms, so a loop that starts on a drum has its hit and a steady tone has none
        double ps = 0, ls = 0;
        for (long i = kBack; i < std::min(N, 2 * kBack); i++) { ps += p[(size_t)i]; ls += l[(size_t)i]; }
        const float p0 = (float)(ps / kBack), l0 = (float)(ls / kBack);
        for (long i = 0; i < N; i++) {
            o[(size_t)i] = std::max(0.f, p[(size_t)i] - (float)std::max(1.25 * ls, 1.1 * ps) / kBack) / top;
            ps += p[(size_t)i] - (i >= kBack ? p[(size_t)(i - kBack)] : p0);
            ls += l[(size_t)i] - (i >= kBack ? l[(size_t)(i - kBack)] : l0);
        }
        const float keep = (float)std::pow(0.939, hitFrames / (0.01 * sr));
        for (long i = 0; i < N; i++) {
            const float a = o[(size_t)i], b = i ? o[(size_t)(i - 1)] : 0;
            e[(size_t)i] = std::min(1.f, std::max(i ? e[(size_t)(i - 1)] * keep : 0.f, a < 0.08f || a < b ? 0.f : a * 1.6f));
        }
        for (long i = 0; i < N; i++)  // the light comes in over 20 ms
            for (long k = 1; k <= std::min(2L, i); k++) e[(size_t)(i - k)] = std::max(e[(size_t)(i - k)], e[(size_t)i] * (1 - k / 3.f));
        hits.resize((size_t)N);
        for (long i = 0; i < N; i++) hits[(size_t)i] = (uint8_t)std::lround(e[(size_t)i] * 255);
    }
};

}  // namespace dsp
}  // namespace al
