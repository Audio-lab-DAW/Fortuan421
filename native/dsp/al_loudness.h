// The one loudness and true peak meter (task ONE, 22 Dec 2026), after ITU-R BS.1770-5 and EBU Tech 3341 / 3342: the master's
// meter, the Loudness and Meter devices, the export report and its normalising and limiter, the mix check. The same audio
// reads the same number in all of them.
//   LoudnessMeter   K-weighting at any rate, blocks of 100 ms; momentary (400 ms), short-term (3 s), gated integrated, range
//   TruePeak        one channel, four points between the samples, with the standard's own 48 taps
//   integratedLufs  a whole buffer at once
// Coefficients: the published BS.1770 filter (the analogue prototype worked out again for each rate). Nothing allocates after
// construction, so it may run anywhere; the histogram makes it 18 KB, so keep it, do not make one per block.
#pragma once
#include <array>
#include <cstddef>
#include "al_biquad.h"

namespace al {
namespace dsp {

constexpr double kNoLoudness = -120;   // nothing measured yet, or silence

inline double energyToLufs(double e) { return e > 1e-12 ? -0.691 + 10 * std::log10(e) : kNoLoudness; }

// a high shelf (+4 dB above about 1.7 kHz), then a high pass (about 38 Hz)
inline void kWeighting(double fs, Biquad& shelf, Biquad& hp) {
    {
        const double Q = 0.7071752369554196, K = std::tan(kPi * 1681.974450955533 / fs), Vh = std::pow(10.0, 3.999843853973347 / 20), Vb = std::pow(Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2 * (K * K - 1) / a0; shelf.a2 = (1 - K / Q + K * K) / a0;
    }
    {
        const double Q = 0.5003270373238773, K = std::tan(kPi * 38.13547087602444 / fs), a0 = 1 + K / Q + K * K;
        hp.b0 = 1; hp.b1 = -2; hp.b2 = 1; hp.a1 = 2 * (K * K - 1) / a0; hp.a2 = (1 - K / Q + K * K) / a0;
    }
    shelf.reset(); hp.reset();
}

class LoudnessMeter {
public:
    explicit LoudnessMeter(double fs = 48000) { setRate(fs); }
    void setRate(double fs) {
        for (int c = 0; c < 2; c++) kWeighting(fs, sh_[c], hp_[c]);
        blockN_ = std::max(1L, std::lround(fs * 0.1)); reset();
    }
    void reset() { ring_.fill(0); n_ = 0; pos_ = 0; acc_ = 0; accN_ = 0; resetProgramme(); }
    void resetProgramme() { hN_.fill(0); hE_.fill(0); hS_.fill(0); nS_ = 0; }   // integrated and range start over; momentary and short-term go on
    // one frame; true when it ends a 100 ms block (the readings moved). A mono signal: r = 0 (one channel, as the standard counts)
    inline bool push(double l, double r) {
        const double a = hp_[0].run(sh_[0].run(l)), b = hp_[1].run(sh_[1].run(r));
        acc_ += a * a + b * b;
        if (++accN_ < blockN_) return false;
        ring_[pos_] = acc_ / (double)accN_; pos_ = (pos_ + 1) % RING; if (n_ < RING) n_++;
        acc_ = 0; accN_ = 0;
        for (int c = 0; c < 2; c++) { sh_[c].flushState(); hp_[c].flushState(); }
        if (n_ >= 4) { const double e = mean(4), v = energyToLufs(e); if (v > GATE) { const int k = bin(v); hN_[k]++; hE_[k] += e; } }
        if (n_ >= 30) { const double v = energyToLufs(mean(30)); if (v > GATE) { hS_[bin(v)]++; nS_++; } }
        return true;
    }
    int blocks() const { return n_; }                        // finished blocks kept (at most 32)
    double momentary() const { return over(4); }
    double shortTerm() const { return over(30); }
    double over(int k) const { k = std::min(k, n_); return k ? energyToLufs(mean(k)) : kNoLoudness; }   // fewer blocks so far: what there is
    double integrated() const {                              // 400 ms windows, 75 % overlap, gates at -70 LUFS and 10 LU under the first mean
        double c = 0, e = 0; for (int k = 0; k < BINS; k++) { c += hN_[k]; e += hE_[k]; }
        if (!(c > 0)) return kNoLoudness;
        const int k0 = bin(energyToLufs(e / c) - 10); c = e = 0;
        for (int k = k0; k < BINS; k++) { c += hN_[k]; e += hE_[k]; }
        return c > 0 ? energyToLufs(e / c) : kNoLoudness;
    }
    double range() const {                                   // LRA: 10 % to 95 % of the short-term values above the -20 LU gate
        if (!(nS_ > 10)) return 0;
        double w = 0; for (int k = 0; k < BINS; k++) w += hS_[k] * std::pow(10.0, (k / 10.0 + GATE) / 10);
        const int k0 = bin(10 * std::log10(w / nS_) - 20); double g = 0; for (int k = k0; k < BINS; k++) g += hS_[k];
        if (!(g > 2)) return 0;
        double c = 0; int lo = -1;
        for (int k = k0; k < BINS; k++) { c += hS_[k]; if (lo < 0 && c > g * .1) lo = k; if (c > g * .95) return (k - lo) / 10.0; }
        return 0;
    }

private:
    static constexpr int RING = 32, BINS = 760;              // bins of 0.1 LU from -70 to +6; each keeps its exact energy
    static constexpr double GATE = -70;
    static int bin(double v) { return std::min(BINS - 1, std::max(0, (int)std::lround((v - GATE) * 10))); }
    double mean(int k) const { double s = 0; for (int i = 1; i <= k; i++) s += ring_[(pos_ + RING - i) % RING]; return s / k; }
    Biquad sh_[2], hp_[2];
    std::array<double, RING> ring_{}; int n_ = 0, pos_ = 0; double acc_ = 0; long accN_ = 0, blockN_ = 4800;
    std::array<double, BINS> hN_{}, hE_{}, hS_{}; double nS_ = 0;
};

// Annex 2's interpolator. push() returns the largest of the sample 6 frames ago, the one after it and the four points between.
struct TruePeak {
    static constexpr int TAPS = 12, DELAY = 6;
    double q[2 * TAPS] = {}; int w = 0;
    void reset() { *this = TruePeak(); }
    inline double push(double x) {
        static constexpr double H[4][TAPS] = {
            {0.001708984375, 0.010986328125, -0.0196533203125, 0.033203125, -0.0594482421875, 0.1373291015625, 0.97216796875, -0.102294921875, 0.047607421875, -0.026611328125, 0.014892578125, -0.00830078125},
            {-0.0291748046875, 0.029296875, -0.0517578125, 0.089111328125, -0.16650390625, 0.465087890625, 0.77978515625, -0.2003173828125, 0.1015625, -0.0582275390625, 0.0330810546875, -0.0189208984375},
            {-0.0189208984375, 0.0330810546875, -0.0582275390625, 0.1015625, -0.2003173828125, 0.77978515625, 0.465087890625, -0.16650390625, 0.089111328125, -0.0517578125, 0.029296875, -0.0291748046875},
            {-0.00830078125, 0.014892578125, -0.026611328125, 0.047607421875, -0.102294921875, 0.97216796875, 0.1373291015625, -0.0594482421875, 0.033203125, -0.0196533203125, 0.010986328125, 0.001708984375}};
        q[w] = q[w + TAPS] = x; w = w == TAPS - 1 ? 0 : w + 1;
        const double* o = q + w;                             // o[0] the oldest .. o[11] the newest
        double m = std::max(std::fabs(o[5]), std::fabs(o[6]));
        for (const auto& h : H) { double s = 0; for (int k = 0; k < TAPS; k++) s += h[k] * o[TAPS - 1 - k]; m = std::max(m, std::fabs(s)); }
        return m;
    }
};

// a whole buffer; R = nullptr for one channel. Under 400 ms: the plain K-weighted level of all of it
inline double integratedLufs(const float* L, const float* R, size_t n, double fs) {
    LoudnessMeter m(fs);
    if ((double)n >= 4 * std::round(fs * 0.1)) { for (size_t i = 0; i < n; i++) m.push(L[i], R ? R[i] : 0); return m.integrated(); }
    if (!n) return kNoLoudness;
    Biquad s[2], h[2]; double e = 0;
    for (int c = 0; c < 2; c++) kWeighting(fs, s[c], h[c]);
    for (size_t i = 0; i < n; i++) { const double a = h[0].run(s[0].run(L[i])), b = R ? h[1].run(s[1].run(R[i])) : 0; e += a * a + b * b; }
    return energyToLufs(e / (double)n);
}

// the true peak around every sample: env[i] covers sample i, sample i + 1 and the points between, the larger of what is there and env[i]
inline void truePeakEnvelope(const float* x, size_t n, float* env) {
    TruePeak t;
    for (size_t i = 0; i < n + TruePeak::DELAY; i++) {
        const float p = (float)t.push(i < n ? x[i] : 0);
        if (i >= (size_t)TruePeak::DELAY && p > env[i - TruePeak::DELAY]) env[i - TruePeak::DELAY] = p;
    }
}

}  // namespace dsp
}  // namespace al
