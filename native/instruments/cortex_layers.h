// Cortex v2 sound layers (task CX-E3): the wavetable and the shaper of docs/cortex-dsp.md 7.3 and 7.4 (reference:
// tools/cortex-lab/refsynth.py, controls2 / wave_tables / wavetable / shaper), the control frame of one model (Ctl), and the
// blend of up to four models' frames (contract docs/cortex-device.md 2.6). Shared by cortex.cpp and tests/cortex_check.cpp.
// make() allocates (control side); everything else runs on the audio thread without allocating.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include "cortex_model.h"
#include "cortex_dsp.h"

namespace al {
namespace crx {

constexpr int kWtLen = 2048, kMaxModels = 4, kMaxCurves = kCurves * kMaxModels, kDcPoints = 64;

// one model's control frame (all absolute values, before the Layers trims)
struct Ctl {
    float harm[kHarm], noise[kNoise];
    float wt[kWtHarm][2];          // mixed wave coefficients [sin, cos], cut at the top, times the wavetable amplitude
    float drive[kCurves], gain[kCurves], cs[kCurves][kOrder], dc[kCurves];
    bool v2 = false;
};

inline float sigmf(float v) { return 1.f / (1.f + std::exp(-v)); }

// the shaper's DC per frame (7.4): mean over 64 points of sum_j cs_j T_j(d cos(2 pi (m + 0.5) / 64)); u clipped to [-1, 1]
// (only matters when the Shaper drive knob pushes d above 1; the model's own d is a sigmoid)
inline float shaperDc(float d, const float* cs) {
    struct T { float th[kDcPoints]; T() { for (int m = 0; m < kDcPoints; m++) th[m] = (float)std::cos(kTwoPi * (m + 0.5) / kDcPoints); } };
    static const T t; const float* th = t.th;   // made once, whatever thread asks first
    double acc = 0;
    for (int m = 0; m < kDcPoints; m++) {
        double u = (double)d * th[m]; u = u > 1 ? 1 : u < -1 ? -1 : u;
        double t0 = 1, t1 = u, s = cs[0] * u;
        for (int j = 1; j < kOrder; j++) { const double t2 = 2 * u * t1 - t0; t0 = t1; t1 = t2; s += cs[j] * t1; }
        acc += s;
    }
    return (float)(acc / kDcPoints);
}

// 7.2 to 7.4: raw (150) -> c. wshift = Wave offset in wave positions (0: as the model says; the weights turn round the 16
// waves, fractional positions interpolated); drv = Shaper drive factor (1: as the model says).
inline void controls2(const float* raw, double f0, const Model& M, double sr, Ctl& c, double wshift = 0, double drv = 1) {
    controls(raw, f0, M.bandHz, sr, M.noiseBias, c.harm, c.noise);
    c.v2 = M.v2;
    if (!M.v2) { std::memset(c.wt, 0, sizeof c.wt); for (int q = 0; q < kCurves; q++) { c.drive[q] = c.gain[q] = c.dc[q] = 0; std::memset(c.cs[q], 0, sizeof c.cs[q]); } return; }
    const double top = std::min(M.bandHz, sr / 2);
    const float wta = expSig(raw[129] - 2.f);
    float w[kWaves]; float mx = raw[130];
    for (int i = 1; i < kWaves; i++) mx = std::max(mx, raw[130 + i]);
    float sum = 0; for (int i = 0; i < kWaves; i++) { w[i] = std::exp(raw[130 + i] - mx); sum += w[i]; }
    for (int i = 0; i < kWaves; i++) w[i] /= sum;
    if (wshift != 0) {
        float r[kWaves]; double s = std::fmod(wshift, (double)kWaves); if (s < 0) s += kWaves;
        const int i0 = (int)s; const float f = (float)(s - i0);
        for (int i = 0; i < kWaves; i++) r[(i + i0) % kWaves] = w[i];
        for (int i = 0; i < kWaves; i++) w[i] = r[i] * (1 - f) + r[(i + kWaves - 1) % kWaves] * f;
    }
    const float* W = M.waves.data();
    for (int k = 0; k < kWtHarm; k++) {
        if ((k + 1) * f0 >= top) { c.wt[k][0] = c.wt[k][1] = 0; continue; }
        float a = 0, b = 0;
        for (int i = 0; i < kWaves; i++) { const float* p = W + ((size_t)i * kWtHarm + k) * 2; a += w[i] * p[0]; b += w[i] * p[1]; }
        c.wt[k][0] = a * wta; c.wt[k][1] = b * wta;
    }
    for (int s = 0; s < kCurves; s++) {
        c.drive[s] = (float)(sigmf(raw[146 + s]) * drv);
        c.gain[s] = expSig(raw[148 + s] - 3.f);
        for (int j = 0; j < kOrder; j++) c.cs[s][j] = ((j + 1) * f0 < top) ? M.shape[s][j] : 0.f;
        c.dc[s] = shaperDc(c.drive[s], c.cs[s]);
    }
}

// The wavetable of one frame: table[m] = sum_k a_k sin(2 pi k m / 2048) + b_k cos(2 pi k m / 2048), by one complex FFT of
// 1024 (the real inverse FFT of 2048 by the half-size method). out: 2049 values (the last = the first, for the linear read).
struct WaveIfft {
    Fft fft; std::vector<Cpx> Z, z, wk;
    void make() {
        const int H = kWtLen / 2; fft.make(H); Z.resize(H); z.resize(H); wk.resize(H);
        for (int k = 0; k < H; k++) { const double a = kTwoPi * k / kWtLen; wk[k] = {(float)std::cos(a), (float)std::sin(a)}; }
    }
    void build(const float (*coef)[2], float* out) {
        const int H = kWtLen / 2;
        // X[k] = (b_k - i a_k) / 2 for k = 1..128 (0 elsewhere); E = X[k] + conj(X[H-k]), O = (X[k] - conj(X[H-k])) e^{+i 2 pi k / N};
        // z = IDFT_H(E + i O) (unscaled): table[2m] = Re z[m], table[2m+1] = Im z[m]. IDFT by conj(DFT(conj(.))).
        auto X = [coef](int k) -> Cpx { if (k < 1 || k > kWtHarm) return {0.f, 0.f}; return {0.5f * coef[k - 1][1], -0.5f * coef[k - 1][0]}; };
        for (int k = 0; k < H; k++) {
            const Cpx a = X(k), bc = X(H - k); const Cpx b = {bc.r, -bc.i};
            const Cpx e = {a.r + b.r, a.i + b.i}, d = {a.r - b.r, a.i - b.i};
            const Cpx o = {d.r * wk[k].r - d.i * wk[k].i, d.r * wk[k].i + d.i * wk[k].r};
            const Cpx s = {e.r - o.i, e.i + o.r};          // E + i O
            Z[k] = {s.r, -s.i};                           // conj for the inverse
        }
        fft.forward(Z.data(), z.data());
        for (int m = 0; m < H; m++) { out[2 * m] = z[m].r; out[2 * m + 1] = -z[m].i; }
        out[kWtLen] = out[0];
    }
};

// Blend of up to 4 positive vectors (harmonic amplitudes, noise gains, wavetable magnitudes): the SHAPE on a log scale (each
// normalised by its sum; geometric mean with the weights, linear where a value is zero), the LEVEL linearly (the CX-E1 rule).
inline void blendPos(float* out, const float* const* in, const double* w, int nm, int n) {
    double s[kMaxModels], sm = 0, lv = 0;
    for (int i = 0; i < nm; i++) { s[i] = 0; for (int k = 0; k < n; k++) s[i] += in[i][k]; lv += w[i] * s[i]; }
    for (int k = 0; k < n; k++) {
        bool zero = false; double lg = 0, li = 0;
        for (int i = 0; i < nm; i++) {
            const double x = s[i] > 1e-12 ? in[i][k] / s[i] : 0;
            li += w[i] * x; if (x <= 0) zero = true; else lg += w[i] * std::log(x);
        }
        out[k] = (float)(zero ? li : std::exp(lg)); sm += out[k];
    }
    const double r = sm > 1e-12 ? lv / sm : 0;
    for (int k = 0; k < n; k++) out[k] = (float)(out[k] * r);
}

// The shaper and wavetable over n samples of one segment (7.3, 7.4): phi[i] = the harmonic layer's phase at sample i (double,
// [0, 2 pi)), n <= 64, t[i] = position between frame k (0) and k+1 (1). Tables ta/tb (2049 values each, may be null = silent); curves
// nc, with d/g/dc/cs of frames k and k+1.
struct ShaperFrame { int nc = 0; float d[kMaxCurves], g[kMaxCurves], dc[kMaxCurves], cs[kMaxCurves][kOrder]; };

inline void wtShaper(const double* phi, const double* t, int n, const float* ta, const float* tb, const ShaperFrame& sa,
                     const ShaperFrame& sb, float* out) {
    if (ta || tb) {
        constexpr double kp = kWtLen / kTwoPi;
        for (int i = 0; i < n; i++) {
            const double p = phi[i] * kp; const int i0 = std::min((int)p, kWtLen - 1); const float f = (float)(p - i0);
            const float a = ta ? ta[i0] + (ta[i0 + 1] - ta[i0]) * f : 0.f;
            const float b = tb ? tb[i0] + (tb[i0 + 1] - tb[i0]) * f : 0.f;
            out[i] += a + (b - a) * (float)t[i];
        }
    }
    const int nc = std::max(sa.nc, sb.nc);
    float cph[64];
    if (nc > 0) for (int i = 0; i < n; i++) cph[i] = (float)std::cos(phi[i]);
    for (int c = 0; c < nc; c++) {
        const bool ia = c < sa.nc, ib = c < sb.nc;
        const float d0 = ia ? sa.d[c] : 0.f, d1 = ib ? sb.d[c] : 0.f, g0 = ia ? sa.g[c] : 0.f, g1 = ib ? sb.g[c] : 0.f;
        const float c0 = ia ? sa.dc[c] : 0.f, c1 = ib ? sb.dc[c] : 0.f;
        if (g0 == 0.f && g1 == 0.f) continue;
        float ka[kOrder], kd[kOrder];
        for (int j = 0; j < kOrder; j++) { ka[j] = ia ? sa.cs[c][j] : 0.f; kd[j] = (ib ? sb.cs[c][j] : 0.f) - ka[j]; }
        for (int i = 0; i < n; i++) {
            const float tt = (float)t[i];
            float u = (d0 + (d1 - d0) * tt) * cph[i]; u = u > 1.f ? 1.f : u < -1.f ? -1.f : u;
            float t0 = 1.f, t1 = u, s = (ka[0] + kd[0] * tt) * u;
            for (int j = 1; j < kOrder; j++) { const float t2 = 2.f * u * t1 - t0; t0 = t1; t1 = t2; s += (ka[j] + kd[j] * tt) * t1; }
            out[i] += (g0 + (g1 - g0) * tt) * (s - (c0 + (c1 - c0) * tt));
        }
    }
}

// The performer's note inputs (docs/cortex-dsp.md 7.6; tools/cortex-lab/performer.py note_inputs): one monophonic note stream,
// times in seconds on the stream's own clock, frame k at k / 250 s. The instrument keeps one per voice; legato and the step
// from the previous note come from the instrument's whole note stream (the newest note wins).
struct PerfNotes {
    int pitch = 0, prev = -1; float vel = 0, leg = 0, dp = 0; double onS = 0, lenS = 1e30; bool any = false;
    void reset() { prev = -1; any = false; lenS = 1e30; }
    // a note at time onS (s); prevPitch < 0: the first note; legato: it began within 30 ms of the previous note's end
    void noteOn(double on, int p, double v, int prevPitch, bool legato) {
        leg = (legato && prevPitch >= 0) ? 1.f : 0.f;
        dp = prevPitch >= 0 ? (float)std::max(-1.0, std::min(1.0, (p - prevPitch) / 24.0)) : 0.f;
        pitch = p; vel = (float)v; onS = on; lenS = 1e30; prev = p; any = true;
    }
    void noteOff(double off) { if (lenS > 1e29) lenS = off - onS; }
    void inputs(long long k, float* x) const {
        if (!any) { for (int j = 0; j < 9; j++) x[j] = 0; return; }
        const double ton = (double)k / kFrameRate - onS; const bool held = ton < lenS; const double toff = held ? 0 : ton - lenS;
        x[0] = (float)(pitch / 127.0); x[1] = held ? 1.f : 0.f; x[2] = vel;
        x[3] = (float)std::exp(-ton / 0.05); x[4] = (float)std::exp(-ton / 0.5);
        x[5] = held ? 0.f : (float)std::exp(-toff / 0.05); x[6] = held ? 0.f : (float)std::exp(-toff / 0.5);
        x[7] = leg; x[8] = dp;
    }
};

}  // namespace crx
}  // namespace al
