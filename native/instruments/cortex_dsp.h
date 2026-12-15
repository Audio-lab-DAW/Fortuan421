// Cortex's sound parts (task CX-E1): decoder outputs -> controls, the harmonic bank and the filtered-noise layer, exactly as
// docs/cortex-dsp.md section 4 (reference: tools/cortex-lab/refsynth.py). Shared by cortex.cpp and tests/cortex_check.cpp.
// Nothing here allocates after make(); everything runs on the audio thread.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace al {
namespace crx {

constexpr double kTwoPi = 6.283185307179586;
constexpr int kFrameRate = 250;

// S(v) = 2 sigmoid(v)^ln(10) + 1e-7
inline float expSig(float v) { return 2.f * std::pow(1.f / (1.f + std::exp(-v)), 2.302585093f) + 1e-7f; }

// 4.1: raw (129) -> harm (64 absolute amplitudes), noise (64 band gains); harmonic k (1..64) exists while k f0 < min(band, sr/2)
inline void controls(const float* raw, double f0, double bandHz, double sr, double noiseBias, float* harm, float* noise) {
    const float amp = expSig(raw[0]);
    const double top = std::min(bandHz, sr / 2);
    float sum = 0;
    for (int k = 1; k <= 64; k++) { const float d = (k * f0 < top) ? expSig(raw[k]) : 0.f; harm[k - 1] = d; sum += d; }
    const float inv = 1.f / (sum + 1e-7f);
    for (int k = 0; k < 64; k++) harm[k] = amp * (harm[k] * inv);
    for (int b = 0; b < 64; b++) noise[b] = expSig(raw[65 + b] + (float)noiseBias);
}

// the noise generator (4.4): xorshift32, value = (x >> 8) * 2^-23 - 1
inline float xorshift(uint32_t& x) {
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return (float)((double)(x >> 8) * (1.0 / 8388608.0) - 1.0);
}

// ---- a small mixed-radix complex FFT (factors 4, 2, 3, 5, 7, 11), decimation in time, after KISS FFT's plan (BSD-3;
// written here, not copied). Sizes: 2 x the frame hop, rounded to such a number (384 at 48 kHz, 352 at 44.1 kHz). ----
struct Cpx { float r, i; };
struct Fft {
    int n = 0; std::vector<int> fac; std::vector<Cpx> tw; std::vector<Cpx> tmp;
    static bool smooth(int v) { for (int p : {2, 3, 5, 7, 11}) while (v % p == 0) v /= p; return v == 1; }
    // the even size nearest to want that has only the factors above
    static int pick(int want) { if (want < 4) want = 4; if (want & 1) want++; for (int d = 0; ; d += 2) { if (smooth(want + d)) return want + d; if (want - d >= 4 && smooth(want - d)) return want - d; } }
    void make(int N) {
        n = N; fac.clear(); int v = N, p = 4;
        while (v > 1) { while (v % p) { p = p == 4 ? 2 : p == 2 ? 3 : p + 2; } v /= p; fac.push_back(p); fac.push_back(v); }
        tw.resize(N); for (int i = 0; i < N; i++) { const double a = -kTwoPi * i / N; tw[i] = {(float)std::cos(a), (float)std::sin(a)}; }
        tmp.resize(N);
    }
    void work(Cpx* out, const Cpx* f, int fstride, const int* fc) const {
        const int p = fc[0], m = fc[1];
        Cpx* beg = out; Cpx* end = out + p * m;
        if (m == 1) { do { *out = *f; f += fstride; } while (++out != end); }
        else { do { work(out, f, fstride * p, fc + 2); f += fstride; } while ((out += m) != end); }
        out = beg;
        if (p == 2) {
            for (int k = 0; k < m; k++) {
                const Cpx t = tw[k * fstride]; Cpx& a = out[k]; Cpx& b = out[k + m];
                const Cpx bt = {b.r * t.r - b.i * t.i, b.r * t.i + b.i * t.r};
                b = {a.r - bt.r, a.i - bt.i}; a = {a.r + bt.r, a.i + bt.i};
            }
            return;
        }
        if (p == 4) {
            for (int k = 0; k < m; k++) {
                const Cpx t1 = tw[k * fstride], t2 = tw[2 * k * fstride], t3 = tw[3 * k * fstride];
                Cpx* o = out + k;
                const Cpx a0 = o[0];
                const Cpx a1 = {o[m].r * t1.r - o[m].i * t1.i, o[m].r * t1.i + o[m].i * t1.r};
                const Cpx a2 = {o[2 * m].r * t2.r - o[2 * m].i * t2.i, o[2 * m].r * t2.i + o[2 * m].i * t2.r};
                const Cpx a3 = {o[3 * m].r * t3.r - o[3 * m].i * t3.i, o[3 * m].r * t3.i + o[3 * m].i * t3.r};
                const Cpx s0 = {a0.r + a2.r, a0.i + a2.i}, s1 = {a0.r - a2.r, a0.i - a2.i};
                const Cpx s2 = {a1.r + a3.r, a1.i + a3.i}, s3 = {a1.r - a3.r, a1.i - a3.i};
                o[0] = {s0.r + s2.r, s0.i + s2.i};
                o[2 * m] = {s0.r - s2.r, s0.i - s2.i};
                o[m] = {s1.r + s3.i, s1.i - s3.r};       // forward: s1 - i s3
                o[3 * m] = {s1.r - s3.i, s1.i + s3.r};   // s1 + i s3
            }
            return;
        }
        Cpx sc[16];
        for (int u = 0; u < m; u++) {
            for (int q = 0, k = u; q < p; q++, k += m) sc[q] = out[k];
            for (int q1 = 0, k = u; q1 < p; q1++, k += m) {
                int ti = 0; Cpx acc = sc[0];
                for (int q = 1; q < p; q++) {
                    ti += fstride * k; if (ti >= n) ti -= n;
                    const Cpx t = tw[ti];
                    acc.r += sc[q].r * t.r - sc[q].i * t.i; acc.i += sc[q].r * t.i + sc[q].i * t.r;
                }
                out[k] = acc;
            }
        }
    }
    // forward DFT (e^-i); in and out may not alias
    void forward(const Cpx* in, Cpx* out) const { work(out, in, 1, fac.data()); }
};

// The noise layer of one voice: each frame a grain of N = 2 hop filtered white noise (Hann windowed), overlap-added into a
// ring that the voice reads as it plays. The FFT and the window are the instrument's (one size per rate).
struct NoiseShared {
    int N = 0; Fft fft; std::vector<float> win; std::vector<Cpx> a, b;
    void make(double sr) {
        N = Fft::pick(2 * (int)std::lround(sr / kFrameRate)); fft.make(N);
        win.resize(N); for (int i = 0; i < N; i++) win[i] = (float)(0.5 - 0.5 * std::cos(kTwoPi * i / N));
        a.resize(N); b.resize(N);
    }
    // grain into g (N values): u from rng -> FFT -> x band gain(f) -> inverse -> x Hann x scale
    void grain(const float* gains, double bandHz, double sr, double scale, uint32_t& rng, float* g) {
        for (int i = 0; i < N; i++) a[i] = {xorshift(rng), 0.f};
        fft.forward(a.data(), b.data());
        const double d = bandHz / 64.0, df = sr / N;
        for (int j = 0; j <= N / 2; j++) {
            const double f = j * df; float G;
            if (f >= bandHz) G = 0;
            else {
                const double p = f / d - 0.5;
                if (p <= 0) G = gains[0];
                else if (p >= 63) G = gains[63];
                else { const int i = (int)std::floor(p); const float t = (float)(p - i); G = gains[i] * (1 - t) + gains[i + 1] * t; }
            }
            // inverse by conjugation: ifft(X) = conj(fft(conj(X))) / N; the output is real, so only its real part is used
            b[j] = {b[j].r * G, -b[j].i * G};
            if (j > 0 && j < N - j) b[N - j] = {b[N - j].r * G, -b[N - j].i * G};
        }
        fft.forward(b.data(), a.data());
        const float sc = (float)(scale / N);
        for (int i = 0; i < N; i++) g[i] = a[i].r * sc * win[i];
    }
};

// The harmonic bank over n samples (n <= 64) of one segment between two control frames (4.2, 4.3): f0 and the 64 amplitudes
// move linearly from frame k (fa, Ha) to frame k+1 (fb, Hb) with t = t0 + i dt; phi[n] = phi[n-1] + 2 pi f0(n) / sr (double,
// kept in [0, 2 pi)); y += sum_k A_k sin(k phi), by the Chebyshev recurrence s_k = 2 cos(phi) s_{k-1} - s_{k-2} in double, the
// samples side by side so the compiler can use vector lanes. K = the highest harmonic that is not zero in either frame.
inline void harmonics(double& phi, double fa, double fb, const float* Ha, const float* Hb, int K, double t0, double dt, int n,
                      double sr, float* out, double* phiOut = nullptr, double* tOut = nullptr) {
    double t[64], c2[64], sp[64], sc[64], y[64];
    const double w = kTwoPi / sr;
    for (int i = 0; i < n; i++) {
        t[i] = t0 + i * dt;
        phi += w * (fa + (fb - fa) * t[i]);
        if (phi >= kTwoPi) phi -= kTwoPi; else if (phi < 0) phi += kTwoPi;
        if (phiOut) phiOut[i] = phi;
        sc[i] = std::sin(phi); c2[i] = 2 * std::cos(phi); sp[i] = 0; y[i] = 0;
    }
    if (tOut) for (int i = 0; i < n; i++) tOut[i] = t[i];
    for (int k = 0; k < K; k++) {
        const double a = Ha[k], da = (double)Hb[k] - Ha[k];
        for (int i = 0; i < n; i++) {
            const double s = sc[i];
            y[i] += (a + da * t[i]) * s;
            sc[i] = c2[i] * s - sp[i]; sp[i] = s;
        }
    }
    for (int i = 0; i < n; i++) out[i] += (float)y[i];
}

inline int topHarm(const float* Ha, const float* Hb) {
    for (int k = 63; k >= 0; k--) if (Ha[k] != 0.f || Hb[k] != 0.f) return k + 1;
    return 0;
}

}  // namespace crx
}  // namespace al
