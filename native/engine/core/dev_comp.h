// The Compressor ('comp') in the native engine: Compressor v2 (task NB, 7 Dec 2026; before that the browser's
// DynamicsCompressorNode, task NB-N3f, which left the v2 knobs Knee, Detector (rms), Sidechain high-pass and Mix silent).
//
// Written from lane L's web version (sndCompCore, ==SND2-js== in index.html, task SND-2): the same design, not bit for bit
// (streamline N1 N5: it only has to work and sound good).
//   - the soft-knee gain computer in dB (Giannoulis, Massberg, Reiss, JAES 2012; knee 0 = hard corner, up to 24 dB);
//   - the detector: peak, RMS (Detector 100 %) or a blend, after a one-pole high-pass (Sidechain high-pass, 20 to 500 Hz)
//     that only the detector hears; stereo linked; a key (sidechain, lane K's row) replaces the input as what it hears;
//   - the decoupled peak smoother (release first, then attack), attack and release = the time to 95 %;
//   - make-up plus the automatic one (0.6 of the reduction a full-scale signal gets), threshold, make-up and Mix glide 20 ms;
//   - Look-ahead (`look`, 0 to 10 ms, 0 in a new one; 6 when it is not there, as in songs from before 24 Dec 2026): the sound waits that long, the
//     detector does not, and lookAhead() tells delay compensation; Mix (parallel) against the dry delayed alike.
// The output always has two channels (a mono input is read as both). The meter and display: the deepest reduction (dB, <= 0).
#pragma once
#include <cmath>
#include <vector>
#include "device.h"
#include "look_ahead.h"

namespace al {
namespace comp {

// reduction in dB (>= 0) for a level x dB against threshold T, ratio R, knee width W
inline double reduce(double x, double T, double R, double W) {
    const double d = x - T, ir = 1.0 / R - 1.0;
    if (W > 0) { if (2 * d < -W) return 0; if (2 * d <= W) { const double t = d + W * 0.5; return -ir * t * t / (2 * W); } }
    else if (d <= 0) return 0;
    return -ir * d;
}

struct Glide {   // one pole, 20 ms (sndKit Smooth)
    double y = 0, t = 0, a = 1;
    void time(double ms, double sr) { a = ms > 0 ? 1 - std::exp(-1000.0 / (ms * sr)) : 1; }
    void jump(double v) { y = t = v; }
    double next() { const double d = t - y; if (d < 1e-9 && d > -1e-9) { y = t; return y; } y += a * d; return y; }
};

struct Comp : Processor {
    static constexpr double LOG20 = 8.685889638065035, EXP20 = 0.11512925464970229, TAU = 6.283185307179586, FLOOR = -180;
    double sr;
    LookAhead la; int sz, w = 0;
    std::vector<double> b0, b1;
    Glide T, M, X;
    double R = 4, W = 6, rms = 0, aA = 0, aR = 0, hc = 0, cm;
    double y1 = 0, ys = 0, ms = 0, lp0 = 0, lp1 = 0, mx = 0, cur = 0;
    bool first = true, sleeping = false; long quiet = 0;
    explicit Comp(RenderContext& ctx) : sr((double)ctx.sampleRate) {
        la.init(sr); sz = la.cap; b0.assign(sz, 0.0); b1.assign(sz, 0.0);
        T.time(20, sr); M.time(20, sr); X.time(20, sr); T.jump(-18); M.jump(0); X.jump(1);
        cm = 1 - std::exp(-1 / (0.01 * sr));
    }
    bool worklet() const override { return false; }
    int lookAhead() const override { return LookAhead::frames(p.nnNum("look", LookAhead::kCompMs), sr); }

    double val(const char* k, double d) const { const double v = p.nnNum(k, d); return std::isfinite(v) ? v : d; }
    void apply() {
        const double th = val("threshold", -18), ra = val("ratio", 4), at = val("attack", 10), rl = val("release", 200),
                     mk = val("makeup", 3), kn = val("knee", 6), mi = val("mix", 100) / 100, rm = val("rms", 0) / 100, hp = val("hpf", 20);
        R = ra < 1 ? 1 : ra; W = kn < 0 ? 0 : (kn > 48 ? 48 : kn); rms = rm < 0 ? 0 : (rm > 1 ? 1 : rm);
        const double m = mk + 0.6 * reduce(0, th, R, W), x = mi < 0 ? 0 : (mi > 1 ? 1 : mi);
        if (first || sleeping) { T.jump(th); M.jump(m); X.jump(x); } else { T.t = th; M.t = m; X.t = x; }
        aA = std::exp(-3 / ((at < 0.1 ? 0.1 : at) * 0.001 * sr));
        aR = std::exp(-3 / ((rl < 1 ? 1 : rl) * 0.001 * sr));
        const double f = hp < 5 ? 5 : (hp > sr * 0.45 ? sr * 0.45 : hp); hc = 1 - std::exp(-TAU * f / sr);
        first = false;
    }
    bool built = false;
    void ensure() { if (!built) { built = true; apply(); } }
    void set(const JValue& np) override { Processor::set(np); built = true; apply(); }

    void process(const float* L, const float* R0, float* oL, float* oR, int n) override {
        NodeFloatState fz;
        ensure();
        la.to(lookAhead());
        const float* inR = (monoIn || !R0) ? L : R0;
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : kL;   // task NB FX run 53: sidechain
        monoOut = false;
        float pk = 0;
        for (int i = 0; i < n; i++) { const float a = std::fabs(L[i]), b = std::fabs(inR[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
        {   // task PW 3: the input's peak per 1024 frames for the page's display (its analyser's live point); the sound is untouched
            float m = drPk; if (pk > m) m = pk; drPk = m; drC += n; if (drC >= 1024) { drC = 0; drLast = drPk; drPk = 0; drSeq++; drRed = (float)-mx; mx = 0; }
        }
        if (kL) for (int i = 0; i < n; i++) { const float a = std::fabs(kL[i]), b = std::fabs(kR[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
        if (sleeping) {
            if (pk == 0) { for (int i = 0; i < n; i++) { oL[i] = 0; oR[i] = 0; } return; }
            sleeping = false; quiet = 0;
        }
        double* B0 = b0.data(); double* B1 = b1.data();
        for (int i = 0; i < n; i++) {
            const double xl = L[i], xr = inR[i], sl = kL ? (double)kL[i] : xl, sR = kL ? (double)kR[i] : xr;
            lp0 += hc * (sl - lp0); lp1 += hc * (sR - lp1);
            const double dL = sl - lp0, dR = sR - lp1, al = dL < 0 ? -dL : dL, ar = dR < 0 ? -dR : dR, pp = al > ar ? al : ar;
            double d = pp; if (rms > 0) { ms += cm * (pp * pp - ms); d = pp + rms * (std::sqrt(ms + ms) - pp); }
            const double lv = d > 1e-9 ? LOG20 * std::log(d) : FLOOR, g = reduce(lv, T.next(), R, W), q = aR * y1 + (1 - aR) * g;
            y1 = g > q ? g : q; ys = aA * ys + (1 - aA) * y1; if (ys > mx) mx = ys;
            B0[w] = xl; B1[w] = xr; const int r = w >= la.d ? w - la.d : w - la.d + sz;
            const double gl = std::exp((M.next() - ys) * EXP20), k = X.next(), g2 = 1 + k * (gl - 1);
            double yl = B0[r], yr = B1[r], f;
            if (la.fading(f)) { const int q = w >= la.was ? w - la.was : w - la.was + sz; yl = B0[q] + f * (yl - B0[q]); yr = B1[q] + f * (yr - B1[q]); }
            w = w + 1 == sz ? 0 : w + 1;
            oL[i] = (float)(yl * g2); oR[i] = (float)(yr * g2);
        }
        if (y1 < 1e-30) y1 = 0; if (ys < 1e-30) ys = 0; if (ms < 1e-30) ms = 0;
        if (lp0 < 1e-30 && lp0 > -1e-30) lp0 = 0; if (lp1 < 1e-30 && lp1 > -1e-30) lp1 = 0;
        cur = ys;
        if (pk == 0 && ys < 1e-4) {
            quiet += n;
            if (quiet >= (long)sr) { sleeping = true; std::fill(b0.begin(), b0.end(), 0.0); std::fill(b1.begin(), b1.end(), 0.0); y1 = ys = ms = lp0 = lp1 = cur = 0; w = 0; }
        } else quiet = 0;
    }
    float drPk = 0, drLast = 0, drRed = 0; int drC = 0; uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = drRed; o[1] = drLast; return 2; }
    bool runsOnSilence() const override { return keyL != nullptr; }   // a key reads on while this track is silent
    void flushTiny() override {}
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"reduction", -cur}, {"latency", (double)lookAhead()}};
    }
};

}  // namespace comp
}  // namespace al
