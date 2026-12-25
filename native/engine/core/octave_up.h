// An octave up in the same time for chords and other sound of many tones (Punch Card, 25 Dec 2026), where turning back on a
// matching wave (dev_pcard.h) finds no place that fits all of the tones at once.
//
//   Each window of 64 ms is taken apart into its peaks. A peak and what belongs to it moves to twice its frequency, and is
//   turned by its own phase once more: twice the frequency has twice the phase. So every window is right by itself: nothing is
//   carried from one to the next, nothing drifts apart, and it can begin anywhere. Both sides turn alike, so the place of a
//   sound stays.
//   Compared on held chords (energy beside the true notes): matched slices -3 to -7 dB, this -4 to -16 dB; for one tone or a
//   bass the slices are far better (below -47 dB). So the device takes this one where the slices do not fit.
//
// Header only; nothing allocates after make().
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../../dsp/al_fft.h"
#include "tape_read.h"

namespace al {
namespace tape {

struct OctaveUp {
    int N = 0, M = 0, H = 0, mask = 0; dsp::ComplexFft<double> fft;
    std::vector<double> win, re, im, zr, zi, mag; std::vector<int> peak; std::vector<float> l, r, norm;   // l, r, norm: what the windows add up to, a ring over the output's time
    long long next = 0, clear = 0; bool on = false;
    static int size(double sr) { return 4 * (int)std::lround(.016 * sr); }
    void make(double sr) {
        N = size(sr); H = N / 4; M = 1024; while (M < N * 5 / 4) M *= 2; fft.init((size_t)M); win.resize((size_t)N);
        for (int i = 0; i < N; i++) win[(size_t)i] = .5 - .5 * std::cos(2 * M_PI * (i + .5) / N);
        for (auto* v : {&re, &im, &zr, &zi, &mag}) v->assign((size_t)M, 0); peak.assign((size_t)M / 2, 0);
        int q = 1024; while (q < 3 * N) q *= 2; mask = q - 1; for (auto* v : {&l, &r, &norm}) v->assign((size_t)q, 0.f);
    }
    // begins at the output's frame t: the windows that reach over t are still to be made, the first of them now
    void start(long long t) { for (auto* v : {&l, &r, &norm}) std::fill(v->begin(), v->end(), 0.f); next = t - N / 2 + H; clear = t - N; on = true; }
    // one window: its middle is the tape's frame c and the output's frame t; only the tape from `from` to `to` counts
    void frame(const Ring& mem, long long c, int dir, long long from, long long to, long long t) {
        std::fill(re.begin(), re.end(), 0.0); std::fill(im.begin(), im.end(), 0.0); const int edge = N / 64;
        auto part = [&](int i) { const long long q = c + dir * (i - N / 2); const double a = (double)(q - from) / edge, b = (double)(to - q) / edge; return win[(size_t)i] * clamp(std::min(a, b), 0, 1); };
        for (int i = 0; i < N; i++) { const double w = part(i); if (w <= 0) continue; const long long q = c + dir * (i - N / 2); const unsigned u = (unsigned)q & (unsigned)mem.mask; const size_t j = (size_t)((i - N / 2 + M) % M); re[j] = w * mem.l[u]; im[j] = w * mem.r[u]; }
        fft.run(re.data(), im.data(), false);
        const int K = M / 4;                                 // above a quarter of the rate twice the frequency is no more
        for (int k = 0; k <= K + 2; k++) { const size_t a = (size_t)k, b = (size_t)((M - k) % M); mag[a] = re[a] * re[a] + im[a] * im[a] + re[b] * re[b] + im[b] * im[b]; }
        int n = 0; for (int k = 2; k < K; k++) if (mag[(size_t)k] > 1e-14 && mag[(size_t)k] > mag[(size_t)k - 1] && mag[(size_t)k] > mag[(size_t)k - 2] && mag[(size_t)k] >= mag[(size_t)k + 1] && mag[(size_t)k] >= mag[(size_t)k + 2]) peak[(size_t)n++] = k;
        std::fill(zr.begin(), zr.end(), 0.0); std::fill(zi.begin(), zi.end(), 0.0); int lo = 0;
        for (int p = 0; p < n; p++) {
            const int k = peak[(size_t)p]; int hi = K; if (p + 1 < n) { hi = k; for (int q = k; q <= peak[(size_t)p + 1]; q++) if (mag[(size_t)q] < mag[(size_t)hi]) hi = q; }
            const double a0 = std::log(mag[(size_t)k - 1] + 1e-30), a1 = std::log(mag[(size_t)k] + 1e-30), a2 = std::log(mag[(size_t)k + 1] + 1e-30), d = clamp(.5 * (a0 - a2) / std::min(-1e-9, a0 - 2 * a1 + a2), -.5, .5);
            const int up = (int)std::lround(k + d); const size_t A = (size_t)k, B = (size_t)(M - k);
            const double lr = re[A] + re[B], li = im[A] - im[B], rr = im[A] + im[B], ri = re[B] - re[A];   // twice the left and the right side's peak
            double mr = lr + rr, mi = li + ri; if (mr * mr + mi * mi < .1 * (lr * lr + li * li + rr * rr + ri * ri)) { mr = lr - rr; mi = li - ri; }
            const double g = 1 / std::sqrt(mr * mr + mi * mi + 1e-30), c1 = mr * g, s1 = mi * g;
            for (int q = lo; q < hi; q++) {                  // both sides at once: the one half of the spectrum turns one way, the other the other way
                const int z = q + up; if (z >= M / 2) break; const size_t a = (size_t)q, b = (size_t)((M - q) % M), za = (size_t)z, zb = (size_t)(M - z);
                zr[za] += re[a] * c1 - im[a] * s1; zi[za] += re[a] * s1 + im[a] * c1; if (z) { zr[zb] += re[b] * c1 + im[b] * s1; zi[zb] += im[b] * c1 - re[b] * s1; }
            }
            lo = hi;
        }
        fft.run(zr.data(), zi.data(), true);
        while (clear < t + N) { clear++; const size_t j = (size_t)(clear & mask); l[j] = r[j] = norm[j] = 0; }
        for (int i = 0; i < N; i++) { const double w = win[(size_t)i], v = part(i); const size_t j = (size_t)((i - N / 2 + M) % M), o = (size_t)((t + i - N / 2) & mask); l[o] += (float)(w * zr[j]); r[o] += (float)(w * zi[j]); norm[o] += (float)(w * v); }
    }
    // how sure it is at the output's frame t: 1 = every window that should be there is
    double sure(long long t) const { return on ? norm[(size_t)(t & mask)] / 1.5 : 0; }
    void get(long long t, double& a, double& b) const { const size_t j = (size_t)(t & mask); const double g = 1 / std::max(.2f, norm[j]); a = l[j] * g; b = r[j] * g; }
};

}  // namespace tape
}  // namespace al
