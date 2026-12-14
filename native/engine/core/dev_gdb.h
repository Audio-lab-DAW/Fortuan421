// task GDB (Ilja, 14 Dec 2026): the Glue Compressor ('glue') and the Drum Bus ('dbus') in 421Thalamus.
//
// Written from the page's own processors (gdbGlueCore / gdbBusCore in index.html, block 'task GDB'): the same design, line for
// line, not bit for bit (streamline N1: std::tanh / std::exp against the browser's Math).
//   Glue: feed-forward, stereo linked, a 6 dB soft knee; ratio 2/4/10, attack 0.1-30 ms, release 0.1-1.2 s or Auto (a fast stage
//         after short peaks plus a slow one, 0.4 s up / 1.6 s down, after long squeezing; the deeper of the two wins); a 12 dB/oct
//         high-pass on what it listens to (Detector, 20 Hz = off), Range (the most it turns down), Make-up and Mix glide 20 ms,
//         soft clip on the output. No look-ahead: no latency.
//   Drum Bus: optional fixed compressor (-16 dB, 3:1, 3/120 ms, +3 dB) -> drive (soft / medium / hard, up to +24 dB into the
//         shape, level matched at -12 dBFS; medium is asymmetric and gets an 8 Hz DC blocker) -> crunch (the band above 1.5 kHz
//         driven harder) -> damp (12 dB/oct low-pass, 20 kHz = off) -> transients (fast/slow followers, +-12 dB) -> + boom (the
//         input's lows ringing a tuned band-pass, Q from Decay, soft-limited) -> output -> dry/wet.
// Display report (drRead): glue [gr dB <= 0, input peak, output peak]; dbus [input peak, output peak, boom peak, transient gain
// low dB, high dB, compressor gr dB <= 0], one per 1024 frames like the web worklet's posts.
// Real-time rules: fixed state, settings read only when a message arrived (pv), no allocation, lock or system call in process().
#pragma once
#include <cmath>
#include <cstring>
#include "device.h"

namespace al {
namespace gdb {

constexpr double LOG20 = 8.685889638065035, EXP20 = 0.11512925464970229, TAU = 6.283185307179586;
inline double cl(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
inline double red(double x, double T, double R, double W) {
    const double d = x - T, ir = 1.0 / R - 1.0;
    if (2 * d < -W) return 0;
    if (2 * d <= W) { const double t = d + W * 0.5; return -ir * t * t / (2 * W); }
    return -ir * d;
}
inline double sclip(double v) { const double a = std::fabs(v); if (a <= 0.7) return v; const double s = 0.7 + 0.3 * std::tanh((a - 0.7) / 0.3); return v < 0 ? -s : s; }
inline double shp(int s, double u) {
    if (s == 2) { const double u2 = u * u, u4 = u2 * u2; return u / std::sqrt(std::sqrt(std::sqrt(1 + u4 * u4))); }
    if (s == 1) return std::tanh(u + 0.25) - 0.24491866240370913;
    return std::tanh(u);
}
inline bool flag(const Params& p, const char* k) { const JValue& x = p.at(k); return (x.t == JValue::Bool && x.b) || (x.t == JValue::String && x.s == "true") || (x.t == JValue::Number && x.n == 1); }
inline double numv(const Params& p, const char* k, double d) { const double v = p.num(k); return std::isfinite(v) ? v : d; }

struct Glue : Processor {
    double sr;
    double T = -10, R = 4, W = 6, aA = 0, aR = 0, aSA = 0, aSR = 0, mk = 0, rg = 24, mix = 1;
    bool autoRel = true, hp = false, clip = false, first = true;
    double b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    double yF = 0, yS = 0, mkS = 0, mixS = 1, sm = 0;
    double mg = 0, mi = 0, mo = 0; long cnt = 0;
    float drV[3] = {0, 0, 0}; uint32_t drSeq = 0;
    int lastPv = -1;
    explicit Glue(RenderContext& c) : sr(c.sampleRate) { sm = 1 - std::exp(-1 / (0.02 * sr)); }
    void apply() {
        T = cl(numv(p, "thr", -10), -60, 0); R = cl(numv(p, "ratio", 4), 1, 20);
        aA = std::exp(-3 / (cl(numv(p, "att", 10), 0.05, 200) * 0.001 * sr));
        const double rl = p.num("rel"); autoRel = !(rl > 0);
        aR = std::exp(-3 / ((autoRel ? 0.1 : cl(rl, 0.02, 5)) * sr)); aSA = std::exp(-3 / (0.4 * sr)); aSR = std::exp(-3 / (1.6 * sr));
        mk = cl(numv(p, "makeup", 0), -24, 36); rg = cl(numv(p, "range", 24), 0, 60); mix = cl(numv(p, "mix", 100) / 100, 0, 1); clip = flag(p, "clip");
        const double hz = numv(p, "hpf", 20); hp = hz > 20.5;
        if (hp) { const double f = std::min(hz, sr * 0.45), w = TAU * f / sr, c = std::cos(w), al = std::sin(w) / (2 * 0.7071067811865476), a0 = 1 + al;
            b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0; }
        if (first) { first = false; mkS = mk; mixS = mix; }
    }
    void ready() override { apply(); lastPv = pv; }
    void process(const float* L, const float* R0, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        const float* Rr = (monoIn || !R0) ? L : R0;
        float pk = 0; for (int i = 0; i < n; i++) { const float a = std::fabs(L[i]), b = std::fabs(Rr[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
        if (pk == 0 && yF < 1e-6 && yS < 1e-6) {
            for (int i = 0; i < n; i++) { oL[i] = 0; oR[i] = 0; }
            yF = yS = 0; std::memset(z, 0, sizeof z); mkS = mk; mixS = mix;
        } else {
            for (int i = 0; i < n; i++) {
                const double xl = L[i], xr = Rr[i]; double sl = xl, sR = xr;
                if (hp) { sl = b0 * xl + b1 * z[0] + b2 * z[1] - a1 * z[2] - a2 * z[3]; z[1] = z[0]; z[0] = xl; z[3] = z[2]; z[2] = sl;
                          sR = b0 * xr + b1 * z[4] + b2 * z[5] - a1 * z[6] - a2 * z[7]; z[5] = z[4]; z[4] = xr; z[7] = z[6]; z[6] = sR; }
                const double a = std::max(std::fabs(sl), std::fabs(sR)), lv = a > 1e-9 ? LOG20 * std::log(a) : -180;
                double g = red(lv, T, R, W); if (g > rg) g = rg;
                yF = g > yF ? aA * yF + (1 - aA) * g : aR * yF + (1 - aR) * g; double y = yF;
                if (autoRel) { yS = yF > yS ? aSA * yS + (1 - aSA) * yF : aSR * yS + (1 - aSR) * yF; if (yS > y) y = yS; }
                if (y > mg) mg = y; mkS += sm * (mk - mkS); mixS += sm * (mix - mixS);
                const double gl = std::exp((mkS - y) * EXP20), k = 1 + mixS * (gl - 1); double l = xl * k, r = xr * k;
                if (clip) { l = sclip(l); r = sclip(r); }
                oL[i] = (float)l; oR[i] = (float)r; const double ol = std::fabs(l), orr = std::fabs(r); if (ol > mo) mo = ol; if (orr > mo) mo = orr;
            }
            for (double& v : z) z_(v); z_(yF); z_(yS);
        }
        if (pk > mi) mi = pk;
        monoOut = false;
        cnt += n; if (cnt >= 1024) { cnt = 0; drV[0] = (float)-mg; drV[1] = (float)mi; drV[2] = (float)mo; drSeq++; mg = mi = mo = 0; }
    }
    static void z_(double& v) { if (v < 1e-30 && v > -1e-30) v = 0; }
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = drV[0]; o[1] = drV[1]; o[2] = drV[2]; return 3; }
    void flushTiny() override {}
    std::vector<std::pair<std::string, double>> meters() const override { return {{"reduction", std::max(yF, yS)}}; }
};

struct Bus : Processor {
    double sr;
    double d = 0.2, c = 0, cA = 0, cg = 1, cn = 1, T = 0, fA = 0, fR = 0, sA = 0, sR = 0, gc = 0, b = 0, out = 1, mix = 1, dcR = 0;
    double lb0 = 0, lb1 = 0, lb2 = 0, la1 = 0, la2 = 0, bb0 = 0, bb2 = 0, ba1 = 0, ba2 = 0, bl = 0, bq = 1.5, cAt = 0, cRl = 0;
    int shape = 0; bool dOn = false, comp = false, first = true;
    double s[24]; double cy = 0, f = 0, sl = 0, tg = 0, dS = 0, outS = 1, mixS = 1, bS = 0, sm = 0;
    double mi = 0, mo = 0, mb = 0, tlo = 0, thi = 0, mg = 0; long cnt = 0;
    float drV[6] = {0, 0, 0, 0, 0, 0}; uint32_t drSeq = 0;
    int lastPv = -1;
    explicit Bus(RenderContext& cx) : sr(cx.sampleRate) { std::memset(s, 0, sizeof s); sm = 1 - std::exp(-1 / (0.02 * sr)); }
    void apply() {
        d = cl(numv(p, "drive", 20) / 100, 0, 1); shape = p.is("shape", "hard") ? 2 : (p.is("shape", "medium") ? 1 : 0);
        c = cl(numv(p, "crunch", 0) / 100, 0, 1); cA = 1 - std::exp(-TAU * 1500 / sr); cg = 1 + 30 * c; cn = std::pow(cg, -0.7);
        const double dh = numv(p, "damp", 20000); dOn = dh < 19900;
        if (dOn) { const double fq = std::min(cl(dh, 200, 20000), sr * 0.45), w = TAU * fq / sr, co = std::cos(w), al = std::sin(w) / (2 * 0.7071067811865476), a0 = 1 + al;
            lb0 = (1 - co) / 2 / a0; lb1 = (1 - co) / a0; lb2 = lb0; la1 = -2 * co / a0; la2 = (1 - al) / a0; }
        T = cl(numv(p, "trans", 0) / 100, -1, 1); fA = std::exp(-1 / (0.0005 * sr)); fR = std::exp(-1 / (0.02 * sr)); sA = std::exp(-1 / (0.015 * sr)); sR = std::exp(-1 / (0.15 * sr)); gc = 1 - std::exp(-1 / (0.001 * sr));
        b = cl(numv(p, "boom", 0) / 100, 0, 1);
        { const double f0 = cl(numv(p, "freq", 60), 30, 150), dc = cl(numv(p, "decay", 40) / 100, 0, 1), Q = 2 + dc * dc * 80, w = TAU * f0 / sr, al = std::sin(w) / (2 * Q), a0 = 1 + al; bq = 1.5 + 0.1 * Q;
          bb0 = al / a0; bb2 = -al / a0; ba1 = -2 * std::cos(w) / a0; ba2 = (1 - al) / a0; bl = 1 - std::exp(-TAU * 2 * f0 / sr); }
        comp = flag(p, "comp"); cAt = std::exp(-3 / (0.003 * sr)); cRl = std::exp(-3 / (0.12 * sr));
        out = std::exp(cl(numv(p, "out", 0), -24, 24) * EXP20); mix = cl(numv(p, "mix", 100) / 100, 0, 1); dcR = std::exp(-TAU * 8 / sr);
        if (first) { first = false; dS = d; outS = out; mixS = mix; bS = b; }
    }
    void ready() override { apply(); lastPv = pv; }
    void process(const float* L, const float* R0, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        monoOut = false;
        const float* Rr = (monoIn || !R0) ? L : R0;
        float pk = 0; for (int i = 0; i < n; i++) { const float a = std::fabs(L[i]), b2 = std::fabs(Rr[i]); if (a > pk) pk = a; if (b2 > pk) pk = b2; }
        double ring = 0; for (int j = 16; j < 20; j++) ring = std::max(ring, std::fabs(s[j]));
        if (pk == 0 && ring < 1e-7 && cy < 1e-6 && tg < 1e-6 && tg > -1e-6) {
            for (int i = 0; i < n; i++) { oL[i] = 0; oR[i] = 0; }
            std::memset(s, 0, sizeof s); cy = f = sl = tg = 0; dS = d; outS = out; mixS = mix; bS = b;
        } else {
            dS += (d - dS) * (1 - std::pow(1 - sm, n)); if (std::fabs(dS - d) < 1e-5) dS = d;
            const double dd = dS, xa = dd * 10 > 1 ? 1 : dd * 10, k = std::exp(dd * 24 * EXP20), nrm = 0.25 / shp(shape, k * 0.25);
            const bool dcOn = shape == 1 && xa > 0, bOn = b > 0 || bS > 1e-5;
            for (int i = 0; i < n; i++) {
                const double xl = L[i], xr = Rr[i]; double l = xl, r = xr;
                if (comp) { const double a = std::max(std::fabs(l), std::fabs(r)), lv = a > 1e-9 ? LOG20 * std::log(a) : -180, g = red(lv, -16, 3, 6);
                    cy = g > cy ? cAt * cy + (1 - cAt) * g : cRl * cy + (1 - cRl) * g; if (cy > mg) mg = cy; const double gg = std::exp((3 - cy) * EXP20); l *= gg; r *= gg; }
                if (xa > 0) { l += xa * (shp(shape, k * l) * nrm - l); r += xa * (shp(shape, k * r) * nrm - r);
                    if (dcOn) { const double yl = l - s[0] + dcR * s[1]; s[0] = l; s[1] = yl; l = yl; const double yr = r - s[2] + dcR * s[3]; s[2] = r; s[3] = yr; r = yr; } }
                if (c > 0) { s[4] += cA * (l - s[4]); const double hl = l - s[4]; l += c * (std::tanh(cg * hl) * cn - hl);
                             s[5] += cA * (r - s[5]); const double hr = r - s[5]; r += c * (std::tanh(cg * hr) * cn - hr); }
                if (dOn) { const double yl = lb0 * l + lb1 * s[6] + lb2 * s[7] - la1 * s[8] - la2 * s[9]; s[7] = s[6]; s[6] = l; s[9] = s[8]; s[8] = yl; l = yl;
                           const double yr = lb0 * r + lb1 * s[10] + lb2 * s[11] - la1 * s[12] - la2 * s[13]; s[11] = s[10]; s[10] = r; s[13] = s[12]; s[12] = yr; r = yr; }
                if (T != 0) { const double m = std::max(std::fabs(l), std::fabs(r));
                    f = m > f ? fA * f + (1 - fA) * m : fR * f + (1 - fR) * m; sl = m > sl ? sA * sl + (1 - sA) * m : sR * sl + (1 - sR) * m;
                    const double lf = f > 1e-9 ? LOG20 * std::log(f) : -180, ls = sl > 1e-9 ? LOG20 * std::log(sl) : -180;
                    double at = cl(lf - ls, 0, 20), q = cl(T * (0.8 * at - 3), -12, 12); const double fl = (ls + 70) / 10; if (fl < 1) q *= fl > 0 ? fl : 0;
                    tg += gc * (q - tg); const double gl = std::exp(tg * EXP20); l *= gl; r *= gl; if (tg < tlo) tlo = tg; if (tg > thi) thi = tg; }
                else if (tg != 0) { tg += gc * (0 - tg); if (tg < 1e-6 && tg > -1e-6) tg = 0; const double gl = std::exp(tg * EXP20); l *= gl; r *= gl; }
                if (bOn) { bS += sm * (b - bS); const double mono = (xl + xr) * 0.5; s[14] += bl * (mono - s[14]);
                    const double ex = s[14], y = bb0 * ex + bb2 * s[17] - ba1 * s[18] - ba2 * s[19]; s[17] = s[16]; s[16] = ex; s[19] = s[18]; s[18] = y;
                    const double bo = std::tanh(y * bq) * bS * 0.9; l += bo; r += bo; if (std::fabs(bo) > mb) mb = std::fabs(bo); }
                outS += sm * (out - outS); mixS += sm * (mix - mixS); l *= outS; r *= outS; l = xl + mixS * (l - xl); r = xr + mixS * (r - xr);
                oL[i] = (float)l; oR[i] = (float)r; const double ol = std::fabs(l), orr = std::fabs(r); if (ol > mo) mo = ol; if (orr > mo) mo = orr;
            }
            for (double& v : s) if (v < 1e-30 && v > -1e-30) v = 0;
            if (cy < 1e-30) cy = 0; if (f < 1e-30) f = 0; if (sl < 1e-30) sl = 0; if (bS < 1e-30) bS = 0;
        }
        if (pk > mi) mi = pk;
        cnt += n; if (cnt >= 1024) { cnt = 0; drV[0] = (float)mi; drV[1] = (float)mo; drV[2] = (float)mb; drV[3] = (float)tlo; drV[4] = (float)thi; drV[5] = (float)-mg; drSeq++; mi = mo = mb = tlo = thi = mg = 0; }
    }
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; for (int i = 0; i < 6; i++) o[i] = drV[i]; return 6; }
    void flushTiny() override {}
};

}  // namespace gdb
}  // namespace al
