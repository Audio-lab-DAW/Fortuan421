// Cortex's features from audio in (task CX-E2): the input resampled to 16 kHz, the Live and the Studio pitch tracker, loudness
// and brightness, one control frame every 64 samples (4 ms). Exactly docs/cortex-dsp.md section 2 (reference:
// tools/cortex-lab/features.py; checks against tools/cortex-lab/refs/tracker.cxref in tests/cortex_check.cpp).
// Nothing here allocates after make(); push() runs on the audio thread.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "cortex_dsp.h"

namespace al {
namespace crx {

constexpr int kFeatSr = 16000, kFeatHop = 64, kTauMin = 8, kTauMax = 320, kTauLowOff = 107;   // ceil(16000 / 150)
constexpr int kWMin = 48, kLWin = 160, kLFft = 256, kLag = 10, kHold = 8, kGuard = 3;
constexpr double kVoiced = 0.60, kPick = 0.90, kGateDb = -60.0;

// One frame of features, as the decoder wants them
struct Feat { double f0 = 0, loudDb = -100, per = 0, cen = 0; bool voiced = false; };

// The input at the engine's rate -> 16 kHz: a windowed-sinc interpolator (32 taps, cut-off 7.2 kHz, Blackman window, 512
// phases). Delay: 16 input samples. The lab resamples with scipy; the features tolerate the difference (docs/cortex-dsp.md 2).
struct Resampler16 {
    static constexpr int kTaps = 32, kPh = 512, kHist = 64;
    double step = 3; std::vector<float> tab; float hist[kHist * 2] = {}; int hw = 0; double pos = 0; long long inN = 0;
    void make(double sr) {
        step = sr / kFeatSr; tab.assign((size_t)(kPh + 1) * kTaps, 0.f);
        const double fc = std::min(7200.0, 0.45 * sr) / sr;   // cycles per input sample
        for (int p = 0; p <= kPh; p++) {
            const double fr = (double)p / kPh; double s = 0;
            for (int t = 0; t < kTaps; t++) {
                const double x = t - (kTaps / 2 - 1) - fr;                       // distance from the wanted position
                const double sinc = x == 0 ? 2 * fc : std::sin(kTwoPi * fc * x) / (M_PI * x);
                const double wn = (x + kTaps / 2) / kTaps; const double w = 0.42 - 0.5 * std::cos(kTwoPi * wn) + 0.08 * std::cos(2 * kTwoPi * wn);
                tab[(size_t)p * kTaps + t] = (float)(sinc * w); s += sinc * w;
            }
            for (int t = 0; t < kTaps; t++) tab[(size_t)p * kTaps + t] = (float)(tab[(size_t)p * kTaps + t] / s);   // unity at DC
        }
        reset();
    }
    void reset() { std::memset(hist, 0, sizeof hist); hw = 0; pos = 0; inN = 0; }   // output m = the input at m * step
    // one input sample; calls out(y) for every 16 kHz sample it completes
    template <class F> void push(float x, F&& out) {
        hist[hw] = hist[hw + kHist] = x; hw = (hw + 1) & (kHist - 1); inN++;
        while (std::floor(pos) + kTaps / 2 + 1 <= (double)inN) {   // every tap around pos is in
            const long long i0 = (long long)std::floor(pos); const double fr = pos - i0;
            const float* h = &tab[(size_t)std::lround(fr * kPh) * kTaps];
            const long long first = i0 - (kTaps / 2 - 1);                       // the oldest tap's input index
            const int start = (int)((hw - (inN - first)) & (kHist - 1));
            float y = 0; for (int t = 0; t < kTaps; t++) y += hist[start + t] * h[t];
            out(y); pos += step;
        }
    }
    double delayIn() const { return kTaps / 2 + 1; }   // input samples between an input sample and the 16 kHz sample at its time
};

// The tracker: push 16 kHz samples; every 64th completes a frame. Live is ready at once; Studio after kLag more frames.
struct Tracker {
    // input history (high-passed), ring of 1024 doubles indexed by the absolute sample count
    static constexpr int kRing = 1024;
    double x_[kRing] = {}; long long n_ = 0; double hpA = 0, hpX = 0, hpY = 0;
    int tauMaxLive = kTauMax; bool studioOn = true;   // studioOn false: Live only (the NSDF up to Live's range, no Viterbi)
    double nsdf_[kTauMax + 1] = {};
    // loudness
    Fft fft; std::vector<Cpx> fa, fb; double lw_[kLWin], lwSum = 0, a2_[kLFft / 2 + 1];
    // Live state
    double lastF = 0, lastTau = 0; long long gap = 1000000000LL; int pend = 0;
    // Studio state
    struct St { double f0, cost; };
    struct Frame { St s[6]; int n = 0; double loud = -100, cen = 0; int bp[6]; };
    Frame sf_[kLag + 2]; long long sfN_ = 0; double D_[6]; int Dn_ = 0; double stLast = 0;
    Feat live, studio; bool liveNew = false, studioNew = false;
    long long frames = 0;

    void make(bool lowNotes, bool studio = true) {
        studioOn = studio;
        hpA = std::exp(-kTwoPi * 40.0 / kFeatSr);
        tauMaxLive = lowNotes ? kTauMax : kTauLowOff;
        fft.make(kLFft); fa.assign(kLFft, {0, 0}); fb.assign(kLFft, {0, 0});
        lwSum = 0; for (int i = 0; i < kLWin; i++) { const double s = std::sin(M_PI * (i + 1) / (kLWin + 1)); lw_[i] = s * s; lwSum += lw_[i] * lw_[i]; }
        for (int j = 0; j <= kLFft / 2; j++) {
            const double f = j * (double)kFeatSr / kLFft, f2 = f * f;
            const double ra = (12194.0 * 12194.0 * f2 * f2) / ((f2 + 20.6 * 20.6) * std::sqrt((f2 + 107.7 * 107.7) * (f2 + 737.9 * 737.9)) * (f2 + 12194.0 * 12194.0));
            const double a = ra / 0.7943282347242815; a2_[j] = a * a;
        }
        reset();
    }
    void reset() {
        std::memset(x_, 0, sizeof x_); n_ = 0; hpX = hpY = 0; lastF = lastTau = 0; gap = 1000000000LL; pend = 0;
        sfN_ = 0; Dn_ = 0; stLast = 0; frames = 0; live = studio = Feat(); liveNew = studioNew = false;
    }
    double at(long long i) const { return x_[i & (kRing - 1)]; }
    // one 16 kHz sample; true when a frame is complete (frame k = the input up to sample k*64; frame 0 = nothing yet)
    bool push(float s) {
        const double y = hpA * (hpY + s - hpX); hpX = s; hpY = y;
        x_[n_ & (kRing - 1)] = y; n_++;
        if (n_ % kFeatHop) return false;
        frame(n_); return true;
    }
    void frame0() { frame(0); }   // the very first frame (end 0): empty

    // NSDF for tau = kTauMin..tmax at end n (exclusive)
    void nsdf(long long n, int tmax) {
        for (int tau = kTauMin; tau <= tmax; tau++) {
            const int W = std::max(tau, kWMin);
            if (n < W + tau) { nsdf_[tau] = 0; continue; }
            double r = 0, m = 0;
            for (int j = 1; j <= W; j++) { const double a = at(n - j), b = at(n - j - tau); r += a * b; m += a * a + b * b; }
            nsdf_[tau] = m > 1e-12 ? 2 * r / m : 0;
        }
    }
    // MPM key maxima over tau kTauMin..tmax, refined, shortest first: (tau, value)
    int candidates(int tmax, double* ct, double* cv, int maxN) const {
        const double* nv = nsdf_ + kTauMin; const int L = tmax - kTauMin + 1; int i = 0, c = 0;
        while (i < L && nv[i] > 0) i++;
        while (i < L) {
            while (i < L && nv[i] <= 0) i++;
            if (i >= L) break;
            int best = i;
            while (i < L && nv[i] > 0) { if (nv[i] > nv[best]) best = i; i++; }
            if (i < L || best < L - 1) {
                double ti, vi; parabolic(nv, L, best, ti, vi);
                if (c < maxN) { ct[c] = kTauMin + ti; cv[c] = std::min(vi, 1.0); c++; }
            }
        }
        return c;
    }
    static void parabolic(const double* nv, int L, int i, double& t, double& v) {
        if (i <= 0 || i >= L - 1) { t = i; v = nv[i]; return; }
        const double a = nv[i - 1], b = nv[i], c = nv[i + 1], d = a - 2 * b + c;
        if (std::fabs(d) < 1e-12) { t = i; v = b; return; }
        const double s = 0.5 * (a - c) / d; t = i + s; v = b - 0.25 * (a - c) * s;
    }
    void loudness(long long n, double& loud, double& cen) {
        for (int i = 0; i < kLFft; i++) fa[i] = {0, 0};
        for (int i = 0; i < kLWin; i++) { const long long k = n - kLWin + i; fa[i].r = (float)(k >= 0 ? at(k) * lw_[i] : 0.0); }
        fft.forward(fa.data(), fb.data());
        double ms = 0, sm = 0, sf = 0;
        for (int j = 0; j <= kLFft / 2; j++) {
            const double re = fb[j].r, im = fb[j].i, P = re * re + im * im, mag = std::sqrt(P), f = j * (double)kFeatSr / kLFft;
            ms += (j == 0 || j == kLFft / 2 ? 1.0 : 2.0) * a2_[j] * P; sm += mag; sf += mag * f;
        }
        ms = ms / kLFft / lwSum; loud = 10 * std::log10(ms + 1e-10); cen = sf / std::max(sm, 1e-9);
    }

    void frame(long long n) {
        frames++;
        double loud, cen; loudness(n, loud, cen);
        // ---- Live (2.1) ----
        nsdf(n, studioOn ? kTauMax : tauMaxLive);   // Studio needs the full range; Live reads only up to tauMaxLive
        double ct[64], cv[64]; int nc = candidates(tauMaxLive, ct, cv, 64);
        double best = 0; for (int i = 0; i < nc; i++) best = std::max(best, cv[i]);
        Feat f; f.loudDb = loud; f.cen = cen;
        int pk = -1;
        if (nc && best >= kVoiced && loud > kGateDb) for (int i = 0; i < nc; i++) if (cv[i] >= kPick * best) { pk = i; break; }
        if (pk >= 0) {
            double t = ct[pk], v = cv[pk];
            if (lastF > 0 && gap == 0) {
                const double cents = 1200 * std::log2((kFeatSr / t) / lastF);
                if (std::fabs(std::fabs(cents) - 1200) < 60 && pend < kGuard) {
                    const int j = (int)std::lround(lastTau - kTauMin), L = tauMaxLive - kTauMin + 1;
                    if (j >= 0 && j < L && nsdf_[kTauMin + j] >= v - 0.10) {
                        double t2, v2; parabolic(nsdf_ + kTauMin, L, j, t2, v2);
                        t = t2 + kTauMin; v = std::min(v2, 1.0); pend++;
                    }
                } else pend = 0;
            }
            f.f0 = kFeatSr / t; f.voiced = true; f.per = v; lastF = f.f0; lastTau = t; gap = 0;
        } else { f.per = std::max(0.0, best); gap++; f.f0 = lastF; }
        live = f; liveNew = true;
        // ---- Studio (2.2): states of this frame (full range), Viterbi with a fixed lag ----
        if (!studioOn) return;
        if (tauMaxLive != kTauMax) { nc = candidates(kTauMax, ct, cv, 64); best = 0; for (int i = 0; i < nc; i++) best = std::max(best, cv[i]); }
        Frame& F = sf_[sfN_ % (kLag + 2)]; F.n = 0; F.loud = loud; F.cen = cen;
        F.s[F.n++] = {0.0, (loud > kGateDb ? best : 0.0) + 0.05};
        if (loud > kGateDb) {
            int pi = -1; for (int i = 0; i < nc; i++) if (cv[i] >= kPick * best) { pi = i; break; }
            for (int i = 0; i < nc && F.n < 6; i++) if (cv[i] >= 0.5 * best)
                F.s[F.n++] = {kFeatSr / ct[i], 1.0 - cv[i] + (pi >= 0 && ct[i] == ct[pi] ? 0.0 : 0.25)};
        }
        if (sfN_ == 0) { for (int i = 0; i < F.n; i++) D_[i] = F.s[i].cost; Dn_ = F.n; }
        else {
            const Frame& P = sf_[(sfN_ - 1) % (kLag + 2)];
            double dk[6]; double mn = 1e300;
            for (int i = 0; i < F.n; i++) {
                const double fi = F.s[i].f0; int bj = 0; double bt = 1e300;
                for (int j = 0; j < P.n; j++) {
                    const double fj = P.s[j].f0; double tr = 0;
                    if (fi > 0 && fj > 0) tr = 4.0 * std::fabs(1200 * std::log2(fi / fj)) / 1200;
                    else if ((fi > 0) != (fj > 0)) tr = 0.3;
                    const double tot = D_[j] + tr;
                    if (tot < bt) { bt = tot; bj = j; }
                }
                F.bp[i] = bj; dk[i] = bt + F.s[i].cost; mn = std::min(mn, dk[i]);
            }
            for (int i = 0; i < F.n; i++) D_[i] = dk[i] - mn;
            Dn_ = F.n;
        }
        sfN_++;
        if (sfN_ > kLag) {   // decide frame sfN_-1-kLag from this frame's cheapest state
            int s = 0; for (int i = 1; i < Dn_; i++) if (D_[i] < D_[s]) s = i;
            const long long e = sfN_ - 1, k = e - kLag;
            for (long long q = e; q > k; q--) s = sf_[q % (kLag + 2)].bp[s];
            const Frame& K = sf_[k % (kLag + 2)]; const double fk = K.s[s].f0;
            Feat g; g.loudDb = K.loud; g.cen = K.cen; g.voiced = fk > 0;
            g.per = fk > 0 ? std::min(1.0, std::max(0.0, 1.0 - K.s[s].cost)) : 0.0;
            if (fk > 0) stLast = fk;
            g.f0 = stLast; studio = g; studioNew = true;
        }
    }
};

// 2.4: the five decoder inputs from a frame of features (audio in: has_timbre 1)
inline void featInputs(const Feat& f, double f0, double loudDb, float* x) {
    x[0] = f0 > 0 ? (float)((69 + 12 * std::log2(f0 / 440)) / 127) : 0.f;
    x[1] = (float)std::min(1.0, std::max(0.0, (loudDb + 100) / 100));
    x[2] = (float)std::min(1.0, std::max(0.0, 1 - f.per));
    x[3] = (float)std::min(1.0, std::max(0.0, std::log2(std::max(f.cen, 1.0) / 100) / 7));
    x[4] = 1.f;
}

}  // namespace crx
}  // namespace al
