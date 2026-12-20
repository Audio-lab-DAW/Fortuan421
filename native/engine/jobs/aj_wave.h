// task CPP stage 1 (Ilja, 20 Dec 2026: "translate it to C++ and implement it seamlessly"): the page's waveform analysis in
// 421Thalamus. Two ports of index.html, operation for operation, so the numbers are the page's to the bit:
//   ajPeaks  = peaks(buf)          2000 bins of min/max of the channels' mean (every 3rd frame) and of each channel
//   ajBands  = dsBandJob(buf,N,e)  per bin and channel the peak of three 2-pole bands (low 200 Hz, mid, high 2.5 kHz),
//                                  the loudest 30 ms mean square per band (task LQW), then e.mono, e.rch, e.rmono
// JavaScript numbers are doubles and Float32Array stores round to float: every sum, filter state and comparison here is
// a double, every stored value a float. Build with -ffp-contract=off (no fused multiply-add) and al::js::exp (V8's Math.exp).
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include "../core/jsmath.h"

namespace al {
namespace aj {

struct Peaks { std::vector<float> P; std::vector<std::vector<float>> C; };
// chs: the first min(2, channels) channels, len frames each
inline Peaks peaks(const std::vector<const float*>& chs, size_t len, int N = 2000) {
    const int nc = (int)std::min<size_t>(2, chs.size());
    Peaks r; r.P.assign((size_t)N * 2, 0.f); r.C.assign((size_t)nc, std::vector<float>((size_t)N * 2, 0.f));
    const double step = (double)len / N;
    for (int i = 0; i < N; i++) {
        double mn = 1, mx = -1, lo[2] = {1, 1}, hi[2] = {-1, -1};
        const double a = std::floor(i * step), b = std::min((double)len, std::floor((i + 1) * step));
        for (double j = a; j < b; j += 3) {
            double s = 0; const size_t J = (size_t)j;
            for (int c = 0; c < nc; c++) { const double v = chs[c][J]; s += v; if (v < lo[c]) lo[c] = v; if (v > hi[c]) hi[c] = v; }
            s /= nc; if (s < mn) mn = s; if (s > mx) mx = s;
        }
        r.P[2 * i] = (float)(mn > mx ? 0 : mn); r.P[2 * i + 1] = (float)(mn > mx ? 0 : mx);
        for (int c = 0; c < nc; c++) { r.C[c][2 * i] = (float)(lo[c] > hi[c] ? 0 : lo[c]); r.C[c][2 * i + 1] = (float)(lo[c] > hi[c] ? 0 : hi[c]); }
    }
    return r;
}

struct Bands { std::vector<std::vector<float>> ch, rch; std::vector<float> mono, rmono; };
inline Bands bands(const std::vector<const float*>& chs, size_t len, double sr, int N, double fc0 = 200, double fc1 = 2500) {
    const int nc = (int)std::min<size_t>(2, chs.size());
    const double aL = 1 - js::exp(-2 * js::PI * fc0 / sr), aH = 1 - js::exp(-2 * js::PI * fc1 / sr), aR = 1 - js::exp(-1 / (.03 * sr)), per = N / (double)len;
    Bands r; r.ch.assign((size_t)nc, std::vector<float>((size_t)N * 3, 0.f));
    std::vector<std::vector<float>> sq((size_t)nc, std::vector<float>((size_t)N * 3, 0.f));
    for (int k = 0; k < nc; k++) {
        const float* d = chs[k]; float* o = r.ch[k].data(); float* Q = sq[k].data();
        double l1 = 0, l2 = 0, q1 = 0, m1 = 0, m2 = 0, h1 = 0, h2 = 0, E0 = 0, E1 = 0, E2 = 0;
        for (size_t i = 0; i < len; i++) {
            const double x = d[i]; l1 += aL * (x - l1); l2 += aL * (l1 - l2); const double p1 = x - l1; q1 += aL * (p1 - q1); const double p2 = p1 - q1; m1 += aH * (p2 - m1); m2 += aH * (m1 - m2);
            h1 += aH * (x - h1); const double r1 = x - h1; h2 += aH * (r1 - h2);
            const double ip = (double)i * per; const int32_t bi = (int32_t)ip;   // (i*per)|0 : below N, so a plain truncation
            const size_t b = (size_t)std::min(N - 1, bi) * 3; const double lo = std::fabs(l2), mi = std::fabs(m2), hi = std::fabs(r1 - h2);
            if (lo > o[b]) o[b] = (float)lo; if (mi > o[b + 1]) o[b + 1] = (float)mi; if (hi > o[b + 2]) o[b + 2] = (float)hi;
            E0 += aR * (lo * lo - E0); E1 += aR * (mi * mi - E1); E2 += aR * (hi * hi - E2);
            if (E0 > Q[b]) Q[b] = (float)E0; if (E1 > Q[b + 1]) Q[b + 1] = (float)E1; if (E2 > Q[b + 2]) Q[b + 2] = (float)E2;
        }
    }
    const size_t M = (size_t)N * 3;
    r.rch.assign((size_t)nc, std::vector<float>(M, 0.f));
    for (int k = 0; k < nc; k++) for (size_t i = 0; i < M; i++) r.rch[k][i] = (float)js::min((double)r.ch[k][i], std::sqrt((double)sq[k][i]) * 1.4142135623730951);
    if (nc == 1) { r.mono = r.ch[0]; r.rmono = r.rch[0]; }
    else { r.mono.resize(M); r.rmono.resize(M); for (size_t i = 0; i < M; i++) { r.mono[i] = (float)js::max((double)r.ch[0][i], (double)r.ch[1][i]); r.rmono[i] = (float)js::max((double)r.rch[0][i], (double)r.rch[1][i]); } }
    return r;
}

}  // namespace aj
}  // namespace al
