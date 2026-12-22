// task NB, meters from the native engine (the user, 30 Nov 17:51: "with the native engine on, all level and analysis
// displays are empty"). The engine measures; the page draws with its own meter code (page-nb.js swaps the data source).
//
// The device's thread only adds into plain per-node accumulators (BusNode::mt*) and copies the master's samples into a
// ring (Eng::mr*); it never waits or allocates. Everything here runs on the meter thread (engine_main.cpp, ~60 times
// a second): the master's true peak (4x oversampled), momentary and short-term loudness (ITU-R BS.1770 K-weighting,
// 400 ms and 3 s windows), and the 16-bit sample block the page's master views (spectrum, stereo field, LUFS, scopes)
// read. The K-weighting coefficients follow the published BS.1770 filter (the analogue prototype re-derived for each
// sample rate, as libebur128 does, MIT licence; written here from the formulas, no code copied).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace al {

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
};

// BS.1770 K-weighting: a high shelf (+4 dB above ~1.7 kHz) then the RLB high-pass (~38 Hz)
inline void kWeighting(double fs, Biquad& shelf, Biquad& hp) {
    const double pi = 3.14159265358979323846;
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan(pi * f0 / fs), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan(pi * f0 / fs), a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1; hp.b1 = -2; hp.b2 = 1; hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

// 4x oversampled peak (inter-sample peaks), a 48-tap windowed-sinc interpolator in 4 phases
struct TruePeak {
    static constexpr int TAPS = 12, PH = 4;
    double h[PH][TAPS]; double hist[2][TAPS] = {}; int pos = 0;
    TruePeak() {
        const double pi = 3.14159265358979323846; const int N = TAPS * PH;
        for (int p = 0; p < PH; p++) for (int k = 0; k < TAPS; k++) {
            const int n = k * PH + p; const double x = (n - (N - 1) / 2.0) / PH;
            const double s = std::fabs(x) < 1e-9 ? 1.0 : std::sin(pi * x) / (pi * x);
            const double w = 0.42 - 0.5 * std::cos(2 * pi * n / (N - 1)) + 0.08 * std::cos(4 * pi * n / (N - 1));   // Blackman
            h[p][k] = s * w;
        }
        for (int p = 0; p < PH; p++) { double sum = 0; for (int k = 0; k < TAPS; k++) sum += h[p][k]; if (sum != 0) for (int k = 0; k < TAPS; k++) h[p][k] /= sum; }
    }
    void reset() { for (auto& c : hist) std::fill(c, c + TAPS, 0.0); pos = 0; }
    // one stereo frame in; the largest |value| of its 4 interpolated points per channel out
    inline void push(float l, float r, float& tl, float& tr) {
        hist[0][pos] = l; hist[1][pos] = r;
        for (int c = 0; c < 2; c++) {
            float m = 0;
            for (int p = 0; p < PH; p++) { double acc = 0; int j = pos; for (int k = 0; k < TAPS; k++) { acc += h[p][k] * hist[c][j]; j = j ? j - 1 : TAPS - 1; } m = std::max(m, (float)std::fabs(acc)); }
            if (c == 0) tl = std::max(tl, m); else tr = std::max(tr, m);
        }
        pos = (pos + 1) % TAPS;
    }
};

// gated integrated loudness (BS.1770-5: 400 ms blocks every 100 ms, gates at -70 LUFS and 10 LU under the ungated mean)
// and loudness range (EBU Tech 3342: 3 s values, gates at -70 LUFS and 20 LU under, 10th to 95th percentile), from
// histograms of 0.1 LU, so a song of any length costs the same
struct Programme {
    static constexpr int N = 760;   // -70 .. +6 LUFS
    std::vector<double> bH = std::vector<double>(N), bE = std::vector<double>(N), sH = std::vector<double>(N);
    double I = -70, range = 0; int since = 0;
    static double lufs(double e) { return e > 1e-12 ? -0.691 + 10.0 * std::log10(e) : -120; }
    static int bin(double l) { return std::min(N - 1, std::max(0, (int)std::lround((l + 70) * 10))); }
    void reset() { std::fill(bH.begin(), bH.end(), 0.0); std::fill(bE.begin(), bE.end(), 0.0); std::fill(sH.begin(), sH.end(), 0.0); I = -70; range = 0; since = 0; }
    // one hop: the energy of the last 400 ms and of the last 3 s (< 0: not that long yet)
    void add(double e4, double e30) {
        const double m = e4 < 0 ? -120 : lufs(e4), s = e30 < 0 ? -120 : lufs(e30);
        if (m > -70) { const int k = bin(m); bH[k] += 1; bE[k] += e4; }
        if (s > -70) sH[bin(s)] += 1;
        if (++since >= 5) { since = 0; read(); }
    }
    void read() {
        double c = 0, e = 0;
        for (int k = 0; k < N; k++) { c += bH[k]; e += bE[k]; }
        I = -70;
        if (c > 0) { double c2 = 0, e2 = 0; for (int k = bin(lufs(e / c) - 10); k < N; k++) { c2 += bH[k]; e2 += bE[k]; } if (c2 > 0) I = lufs(e2 / c2); }
        double n = 0, w = 0; range = 0;
        for (int k = 0; k < N; k++) { n += sH[k]; w += sH[k] * std::pow(10.0, (k / 10.0 - 70) / 10); }
        if (n < 10) return;
        const int k0 = bin(10.0 * std::log10(w / n) - 20); double g = 0, at = 0; int lo = -1, hi = -1;
        for (int k = k0; k < N; k++) g += sH[k];
        for (int k = k0; k < N && hi < 0; k++) { at += sH[k]; if (lo < 0 && at > g * 0.1) lo = k; if (at >= g * 0.95) hi = k; }
        if (lo >= 0 && hi > lo) range = (hi - lo) / 10.0;
    }
};

// momentary (400 ms) and short-term (3 s) loudness from 100 ms blocks of K-weighted energy
struct Loudness {
    Programme prog;
    Biquad sh[2], hp[2]; double fs = 48000; std::vector<double> blocks; size_t bi = 0, filled = 0; double acc = 0; long accN = 0, blockN = 4800;
    void setRate(double r) { fs = r; for (int c = 0; c < 2; c++) { kWeighting(r, sh[c], hp[c]); sh[c].reset(); hp[c].reset(); } blockN = std::max(1L, (long)std::lround(r * 0.1)); blocks.assign(30, 0.0); bi = filled = 0; acc = 0; accN = 0; }
    inline void push(float l, float r) {
        const double a = hp[0].run(sh[0].run(l)), b = hp[1].run(sh[1].run(r));
        acc += a * a + b * b;
        if (++accN >= blockN) { blocks[bi] = acc / (double)accN; bi = (bi + 1) % blocks.size(); filled = std::min(filled + 1, blocks.size()); acc = 0; accN = 0;
            prog.add(filled >= 4 ? energy(4) : -1, filled >= 30 ? energy(30) : -1); }
    }
    double energy(size_t n) const {   // the mean over the last n blocks (n <= filled)
        double s = 0; for (size_t k = 0; k < n; k++) s += blocks[(bi + blocks.size() - 1 - k) % blocks.size()];
        return s / (double)n;
    }
    double over(size_t n) const {   // LUFS over the last n blocks (-inf as -120)
        if (!filled) return -120;
        return Programme::lufs(energy(std::min(n, filled)));
    }
};

inline std::string base64(const uint8_t* d, size_t n) {
    static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o; o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        const uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += T[v >> 18 & 63]; o += T[v >> 12 & 63]; o += i + 1 < n ? T[v >> 6 & 63] : '='; o += i + 2 < n ? T[v & 63] : '=';
    }
    return o;
}

}  // namespace al
