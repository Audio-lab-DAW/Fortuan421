// The Voice device in the native engine (task NB FX run 46, 3 Dec): pitch correction from natural to hard tune, the
// characters (man, woman, child, deeper, brighter, giant, small creature, robot), the choir and harmonies, the doubler.
//
// Written fresh in C++ (streamline N1 N5 N6) from the web version (vxCore and the al-voice worklet, vxWLF): the same
// design, not bit for bit.
//   Pitch: YIN on a copy at about 12 kHz (a 4th order Butterworth low-pass at 4 kHz, two biquads), every 5.3 ms, with
//     parabolic refinement, voicing by aperiodicity and level, octave-jump repair, and the voice class (low, high,
//     child) from the middle pitch of the voiced seconds (reset after 4 s of silence).
//   Voices: TD-PSOLA. Pitch marks one period apart; each voice lays Hann grains of two periods one (changed) period
//     apart, each grain read faster or slower for the formant, and reads them D samples late (D = 2 periods of the
//     lowest pitch of the You range: 65, 85 or 140 Hz), so every grain is complete when it plays. The sum is divided
//     by the window sum and multiplied by the square root of its slow average (level kept when the pitch moves).
// The output, dry and wet alike, is exactly D frames late: the page's fxLat already sends D (vxLat) to delay
// compensation for 'voice', so addedLatency stays 0 here (reporting it too would hold the other tracks twice).
// Glides: Mix, Pitch and Formant glide per sample (8 ms); the other knobs act per grain and are crossfaded by the
// overlapping windows; switching between 'nothing to change' (the delayed dry signal) and the voices crossfades in
// 10 ms (the web jumped). Automation and bypass come through the chain as for every device; offline renders run the
// same code, so a bounce equals playback. Not here: the live microphone input (the page's Live button, a web-side
// feature) and the note edits of a clip (the page renders those into the clip's audio, which the engine plays).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "device.h"

namespace al {
namespace vox {

using namespace al::dsp;

static constexpr double kPi = 3.14159265358979323846;

inline double midiOf(double f) { return 69 + 12 * std::log2(f / 440); }
inline double hzOf(double m) { return 440 * std::exp2((m - 69) / 12); }
inline bool inSc(const std::vector<int>& sc, int pc) { return std::find(sc.begin(), sc.end(), pc) != sc.end(); }
inline int pcOf(int k, int key) { return (((k - key) % 12) + 12) % 12; }
// the nearest allowed note with hysteresis around the previous target
inline double snap(double m, int key, const std::vector<int>& sc, double prev, double hyst) {
    const int base = (int)std::lround(m); double best = m, bd = 99;
    for (int k = base - 7; k <= base + 7; k++) if (inSc(sc, pcOf(k, key))) { const double d = std::fabs(k - m); if (d < bd) { bd = d; best = k; } }
    if (prev > 0 && best != prev) { if (inSc(sc, pcOf((int)prev, key)) && std::fabs(m - prev) < .5 + hyst) return prev; }
    return best;
}
// n steps along the scale from note m
inline double sstep(double m, int key, const std::vector<int>& sc, int n) {
    if (!n) return m;
    double k = m; int c = 0, g = 0; const int dir = n > 0 ? 1 : -1;
    while (c < std::abs(n) && g < 48) { k += dir; g++; if (inSc(sc, pcOf((int)std::floor(k), key))) c++; }
    return k;
}

// the Hann table and the cubic read of the web's vxCore
struct Tabs {
    static constexpr int HN = 2048;
    double HT[HN + 2];
    Tabs() { for (int i = 0; i <= HN + 1; i++) HT[i] = .5 + .5 * std::cos(kPi * std::min(i, HN) / HN); }
    double han(double u) const { if (u < 0) u = -u; if (u >= 1) return 0; const double x = u * HN; const int k = (int)x; const double f = x - k; return HT[k] + (HT[k + 1] - HT[k]) * f; }
};
inline const Tabs& tabs() { static const Tabs t; return t; }
inline double rd(const float* x, int64_t M, double p) {
    const int64_t k = (int64_t)std::floor(p); const double f = p - (double)k;
    const double a = x[(k - 1) & M], b = x[k & M], c = x[(k + 1) & M], d = x[(k + 2) & M];
    return ((((.5 * (d - a) + 1.5 * (b - c)) * f + (a - 2.5 * b + 2 * c - .5 * d)) * f + .5 * (c - a)) * f) + b;
}

// the 4th order low-pass and decimation of the pitch copy
struct Dec {
    int q = 1; double sd = 0, a[5], b[5], s[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    static void lpc(double sr, double fc, double Q, double* o) {
        const double w = kTau * fc / sr, c = std::cos(w), sn = std::sin(w), al = sn / (2 * Q), a0 = 1 + al;
        o[0] = (1 - c) / 2 / a0; o[1] = (1 - c) / a0; o[2] = (1 - c) / 2 / a0; o[3] = -2 * c / a0; o[4] = (1 - al) / a0;
    }
    void init(double sr) { q = std::max(1, (int)std::lround(sr / 12000)); sd = sr / q; const double fc = std::min(4000.0, .4 * sr / q); lpc(sr, fc, .5412, a); lpc(sr, fc, 1.3066, b); }
    double step(double x) {
        const double y = a[0] * x + a[1] * s[0] + a[2] * s[1] - a[3] * s[2] - a[4] * s[3]; s[1] = s[0]; s[0] = x; s[3] = s[2]; s[2] = y;
        const double z = b[0] * y + b[1] * s[4] + b[2] * s[5] - b[3] * s[6] - b[4] * s[7]; s[5] = s[4]; s[4] = y; s[7] = s[6]; s[6] = z;
        for (double& v : s) if (v < 1e-30 && v > -1e-30) v = 0;
        return z;
    }
    // group delay of the two biquads near 200 Hz (samples at the full rate)
    double delay(double sr) const {
        const double w = kTau * 200 / sr, dw = 1e-3;
        auto ph = [](const double* c, double w2) {
            const double re = c[0] + c[1] * std::cos(w2) + c[2] * std::cos(2 * w2), im = -c[1] * std::sin(w2) - c[2] * std::sin(2 * w2);
            const double re2 = 1 + c[3] * std::cos(w2) + c[4] * std::cos(2 * w2), im2 = -c[3] * std::sin(w2) - c[4] * std::sin(2 * w2);
            return std::atan2(im, re) - std::atan2(im2, re2);
        };
        double g = 0; for (const double* c : {a, b}) g += -(ph(c, w + dw) - ph(c, w - dw)) / (2 * dw);
        return g;
    }
};

struct Marks { std::vector<double> pos; std::vector<float> T; int64_t head = 0, M = 4095; };

// one PSOLA voice (the web's Vox)
struct Grains {
    static constexpr int NP = 24;
    double due = -1e18, nx = -1, ws = 1; int64_t k = 0; int n = 0;
    double gc[NP], ga[NP], gh[NP], gF[NP];
    void reset() { due = -1e18; nx = -1; n = 0; ws = 1; }
    void drop() {
        int b = 0; for (int j = 1; j < n; j++) if (gc[j] + gh[j] < gc[b] + gh[b]) b = j;
        n--; gc[b] = gc[n]; ga[b] = ga[n]; gh[b] = gh[n]; gF[b] = gF[n];
    }
    template <class Par> void feed(double t, const Marks& MK, Par par) {
        if (nx < 0 || nx < t - 4096) nx = t;
        due = -1e18; int guard = 0;
        while (guard++ < 16) {
            const double c = nx; int64_t kk2 = k; const int64_t M = MK.M, lo = std::max<int64_t>(0, MK.head - MK.M);
            if (kk2 < lo) kk2 = lo; if (kk2 > MK.head - 1) kk2 = MK.head - 1; if (kk2 < 0) return;
            while (kk2 + 1 < MK.head && MK.pos[(kk2 + 1) & M] <= c) kk2++;
            int64_t kk = kk2; if (kk2 + 1 < MK.head && std::fabs(MK.pos[(kk2 + 1) & M] - c) < std::fabs(MK.pos[kk2 & M] - c)) kk = kk2 + 1;
            const double T = MK.T[kk & M]; double r, F; par(kk, r, F);
            double h = std::max(T / F, T / r); if (h * F > 2 * T) h = 2 * T / F;
            if (t < c - h) { due = c - h; break; }
            k = kk2;
            if (n >= NP) drop();
            const int j = n++; gc[j] = c; ga[j] = MK.pos[kk & M]; gh[j] = h; gF[j] = F; nx = c + T / r;
        }
    }
    double tick(double t, const float* X, int64_t XM, double& o) {
        const Tabs& tb = tabs(); double w2 = 0; o = 0; int j = 0;
        while (j < n) {
            const double u = t - gc[j], h = gh[j];
            if (u >= h) { n--; gc[j] = gc[n]; ga[j] = ga[n]; gh[j] = gh[n]; gF[j] = gF[n]; continue; }
            if (u > -h) { const double w = tb.han(u / h), p = ga[j] + u * gF[j]; w2 += w; o += w * rd(X, XM, p); }
            j++;
        }
        return w2;
    }
    void norm(double w2, double& o, double al) { ws += al * (w2 - ws); const double g = w2 > 1e-3 ? std::sqrt(std::max(ws, .25)) / w2 : 0; o *= g; }
};

struct Voice : Processor {
    struct Lane { int64_t dv = 0; double det = 0, pan = 0, fm = 0, g = 1, gv = 0, lf = .11, lp = 0, la = 0, cs = 1, sn = 0; int hs = 0, ho = 0; };
    const double sr;
    int64_t SZ, XM, YM, n = 0, quiet;
    std::vector<float> X, DL, DR, Y;
    int64_t yn = 0;
    Dec dec; double gd = 0; int hop = 256;
    Marks MK; std::vector<uint8_t> mv; std::vector<float> mm, ms, mt;
    double last = -1, Tc, f0 = 0, ap = 1, lv = -120, sh = 0, ptg = 0, mhz = 0, vsec = 0, ssec = 0, cp = 0, cf = 0;
    int vo = 0, cls = -1, hn = 0; double hist[48];
    int maxL = 0, minL = 2, W = 0; std::vector<double> dd, rr;
    int64_t D = 0;
    Grains vox[12]; Lane L[12]; int nL = 0; double gC = 0;   // lanes beyond nL fade out (g 0) with their last settings
    // the knobs
    std::string rg = "n", ch = "none"; double corr = 0, spd = 0, tune = 0; int key = 0; std::vector<int> sc, hsc; bool keep = true, idw = true;
    Smoother mixS, pitS, fmS, wvS;
    bool first = true;
    explicit Voice(RenderContext& c) : sr(c.sampleRate) {
        int64_t sz = 1; while (sz < sr * .36) sz <<= 1; SZ = sz; XM = sz - 1; quiet = sz;
        X.assign(sz, 0); DL.assign(sz, 0); DR.assign(sz, 0);
        dec.init(sr); int64_t ysz = 1; while (ysz < sz / dec.q + 8) ysz <<= 1; Y.assign(ysz, 0); YM = ysz - 1;
        gd = dec.delay(sr) / dec.q;
        int hp = 1; while (hp < sr * .0053) hp <<= 1; hop = hp;
        MK.pos.assign(4096, 0); MK.T.assign(4096, 0); mv.assign(4096, 0); mm.assign(4096, 0); ms.assign(4096, 0); mt.assign(4096, 0);
        Tc = sr / 150; std::fill(hist, hist + 48, 0.0);
        for (Smoother* s : {&mixS, &pitS, &fmS}) s->setTime(8, sr);
        wvS.setTime(10, sr); gC = tauCoef(.01, sr);
        (void)tabs();
    }
    static int64_t latOf(double sr, const std::string& r) { const double fmin = r == "l" ? 65 : r == "h" ? 140 : 85; return (int64_t)std::lround(2 * sr / fmin); }
    int lookAhead() const override { return (int)latOf(sr, p.orStr("rg", "n")); }
    void set(const JValue& np) override { Processor::set(np); configure(); }
    // the knobs; also at the first block (the graph gives a device its first settings with init(), which only stores them)
    void configure() {
        rg = p.orStr("rg", "n"); if (rg != "l" && rg != "h") rg = "n";
        const double fmin = rg == "l" ? 65 : rg == "h" ? 140 : 85, sd = dec.sd;
        maxL = (int)std::ceil(sd / fmin); minL = std::max(2, (int)std::floor(sd / 1100)); W = maxL;
        dd.assign(maxL + 3, 0); rr.assign(maxL + 3, 0);
        const int64_t d2 = latOf(sr, rg); if (D != d2) { D = d2; for (Grains& g : vox) g.reset(); }
        corr = clampd(p.orNum("corr", 0), 0, 100) / 100; spd = std::max(0.0, p.orNum("spd", 0)); tune = p.orNum("tune", 0);
        key = (int)p.orNum("key", 0);
        static const struct { const char* n; int s[12]; int k; } SC[] = {
            {"chrom", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, 12}, {"major", {0, 2, 4, 5, 7, 9, 11}, 7}, {"minor", {0, 2, 3, 5, 7, 8, 10}, 7},
            {"pentmaj", {0, 2, 4, 7, 9}, 5}, {"pentmin", {0, 3, 5, 7, 10}, 5}, {"harm", {0, 2, 3, 5, 7, 8, 11}, 7},
            {"dorian", {0, 2, 3, 5, 7, 9, 10}, 7}, {"blues", {0, 3, 5, 6, 7, 10}, 6}};
        const std::string sn = p.orStr("scaleN", "chrom"); int si = 0; for (int i = 0; i < 8; i++) if (sn == SC[i].n) si = i;
        sc.assign(SC[si].s, SC[si].s + SC[si].k);
        hsc = sc.size() < 12 ? sc : std::vector<int>{0, 2, 4, 5, 7, 9, 11};
        const JValue& kp = p.at("keep"); keep = !(kp.t == JValue::Bool && !kp.b) && !(kp.t == JValue::String && kp.s == "false");
        ch = p.orStr("ch", "none");
        const double pitch = clampd(p.orNum("pitch", 0), -48, 48), fm = clampd(p.orNum("fm", 0), -24, 24);
        const double mix = clampd(p.nnNum("mix", 100), 0, 100) / 100;
        // the voices: lead, choir, doubler
        std::vector<Lane> NL;
        const int nv = std::max(1, std::min(8, (int)std::lround(p.orNum("nv", 1))));
        const double det = p.orNum("det", 0), spr = p.orNum("spr", 0) / 1000 * sr, wd = p.nnNum("wd", 80) / 100, fsp = p.orNum("fsp", 0);
        static const struct { const char* n; int h[3][2]; int k; } HV[] = {
            {"uni", {{0, 0}}, 1}, {"oct", {{0, 0}, {0, 12}, {0, -12}}, 3}, {"low", {{0, 0}, {0, -12}}, 2}, {"third", {{0, 0}, {2, 0}}, 2},
            {"fifth", {{0, 0}, {4, 0}}, 2}, {"triad", {{0, 0}, {2, 0}, {4, 0}}, 3}, {"six", {{0, 0}, {-2, 0}}, 2}};
        const std::string hn2 = p.orStr("harm", "uni"); int hi = 0; for (int i = 0; i < 7; i++) if (hn2 == HV[i].n) hi = i;
        for (int k = 0; k < nv; k++) {
            const double u = nv > 1 ? (double)k / (nv - 1) * 2 - 1 : 0; Lane Q;
            const auto& hh = HV[hi].h[k % HV[hi].k];
            Q.dv = k ? (int64_t)std::lround(spr * (std::fmod(k * .618034, 1.0) * .85 + .15)) : 0; Q.det = det * u;
            Q.pan = std::max(-1.0, std::min(1.0, u * wd)); Q.fm = k ? fsp * (std::fmod(k * .381966, 1.0) * 2 - 1) : 0;
            Q.hs = hh[0]; Q.ho = hh[1]; Q.g = 1 / std::sqrt((double)nv); Q.lf = .11 + .07 * k; Q.lp = k * 1.7; Q.la = nv > 1 ? det * .25 + 2 : 0;
            NL.push_back(Q);
        }
        const double db = clampd(p.orNum("dbl", 0), 0, 100) / 100;
        if (db > 0) {
            Lane a; a.dv = (int64_t)std::lround(.011 * sr); a.det = -7; a.pan = -.8 * std::max(.3, wd); a.g = db * .8; a.lf = .17; a.lp = .5; a.la = 3; NL.push_back(a);
            Lane b; b.dv = (int64_t)std::lround(.019 * sr); b.det = 8; b.pan = .8 * std::max(.3, wd); b.g = db * .8; b.lf = .23; b.lp = 2.1; b.la = 3; NL.push_back(b);
            const double nz = 1 / std::sqrt(1 + 2 * std::pow(db * .8, 2)); for (Lane& q : NL) q.g *= nz;
        }
        for (Lane& q : NL) { const double pa = (q.pan + 1) * kPi / 4; q.cs = std::cos(pa) * std::sqrt(2.0); q.sn = std::sin(pa) * std::sqrt(2.0); }
        idw = !(corr > 0) && !pitch && !fm && !(ch != "none") && nv == 1 && !(db > 0);
        // each lane's level glides (10 ms): a voice added or taken away fades, the others move to their new share
        for (int k = 0; k < 12; k++) {
            const double gv = L[k].gv;
            if (k < (int)NL.size()) { L[k] = NL[k]; L[k].gv = first ? L[k].g : gv; } else L[k].g = 0;
        }
        nL = (int)NL.size();
        if (first) { mixS.snap(mix); pitS.snap(pitch); fmS.snap(fm); wvS.snap(idw ? 0 : 1); first = false; }
        else { mixS.set(mix); pitS.set(pitch); fmS.set(fm); wvS.set(idw ? 0 : 1); }
        chr();
    }
    // pitch every hop; the voice class from the middle pitch of the last voiced seconds
    void yin(int64_t e, double& lag, double& apo) {
        const int64_t s0 = e - W - maxL; double run = 0; dd[0] = 1;
        for (int t = 1; t <= maxL + 1; t++) {
            double sum = 0; for (int j = 0; j < W; j++) { const double a = Y[(s0 + j) & YM] - Y[(s0 + j + t) & YM]; sum += a * a; }
            rr[t] = sum; run += sum; dd[t] = run > 0 ? sum * t / run : 1;
        }
        int best = -1;
        for (int t = minL; t <= maxL; t++) if (dd[t] < .15) { while (t + 1 <= maxL && dd[t + 1] < dd[t]) t++; best = t; break; }
        if (best < 0) { double mv2 = 1e9; for (int t = minL; t <= maxL; t++) if (dd[t] < mv2) { mv2 = dd[t]; best = t; } }
        if (best <= 1 || best > maxL) { lag = 0; apo = 1; return; }
        const double dm = dd[best], a = rr[best - 1], b = rr[best], c = rr[best + 1], den = a - 2 * b + c;
        double s = den > 0 ? .5 * (a - c) / den : 0; s = std::max(-1.0, std::min(1.0, s));
        lag = best + s; apo = dm;
    }
    void est() {
        double lag, apo; yin(yn - (int64_t)std::lround(gd), lag, apo);
        double s = 0; const int nn = (int)std::lround(sr * .02);
        for (int i = 0; i < nn; i++) { const double v = X[(n - 1 - i) & XM]; s += v * v; }
        lv = 10 * std::log10(s / nn + 1e-12);
        double f = lag > 0 ? dec.sd / lag : 0;
        const bool v2 = f > 0 && apo < (vo ? .3 : .22) && lv > (vo ? -58 : -52);
        if (v2 && f0 > 0 && vo) { const double r = f / f0; if (r > 1.85 && r < 2.15) f /= 2; else if (r > .465 && r < .54) f *= 2; }
        vo = v2 ? 1 : 0; f0 = v2 ? f : 0; ap = apo; if (v2) Tc = sr / f;
        const double dt = hop / sr;
        if (v2) {
            vsec += dt; ssec = 0; const int b = std::max(0, std::min(47, (int)std::lround(midiOf(f) - 36))); hist[b] += 1; hn++;
            if (hn > 1200) { for (double& h : hist) h *= .5; hn = 600; }
        } else { ssec += dt; if (ssec > 4) { cls = -1; vsec = 0; std::fill(hist, hist + 48, 0.0); hn = 0; } }
        if (cls < 0 && vsec > 1.5) {
            double c = 0; const double h = hn / 2.0; int md = 0;
            for (int j = 0; j < 48; j++) { c += hist[j]; if (c >= h) { md = j + 36; break; } }
            const double hz = hzOf(md); cls = hz < 165 ? 0 : hz > 255 ? 2 : 1; mhz = hz;
        }
        chr();
    }
    // a new mark: period, voiced, pitch, correction (shared by all voices)
    void mark(double pos) {
        const int64_t M = MK.M, h = MK.head, i = h & M; const double T = vo ? Tc : sr * .005;
        MK.pos[i] = pos; MK.T[i] = (float)T; mv[i] = (uint8_t)vo;
        double s2 = 0, tg = 0;
        if (vo) {
            const double m = midiOf(sr / T); mm[i] = (float)m;
            if (ch == "robot") { const double mr = key + 12 * std::round(((mhz ? midiOf(mhz) : m) - key) / 12); tg = mr; sh = mr - m; s2 = sh; }
            else {
                tg = snap(m, key, sc, ptg, .15); ptg = tg; const double want = (tg + tune / 100 - m) * corr;
                if (!mv[(h - 1) & M] || spd <= .5) sh = want; else sh += (want - sh) * (1 - std::exp(-T / sr * 1000 / spd));
                s2 = sh;
            }
        } else { mm[i] = 0; ptg = 0; }
        ms[i] = (float)s2; mt[i] = (float)tg; MK.head = h + 1; last = pos;
    }
    // character: pitch and formant in semitones
    void chr() {
        const int src = rg == "l" ? 0 : rg == "h" ? 1 : cls;
        const int to = ch == "man" ? 0 : ch == "woman" ? 1 : ch == "child" ? 2 : -1;
        static const double HZ[3] = {120, 210, 270}, CLF[3] = {0, 2.7, 5.5};
        double p2 = 0, f2 = 0;
        if (to >= 0 && src >= 0) { const double hz = mhz ? mhz : HZ[src], ideal = 12 * std::log2(HZ[to] / hz); p2 = std::fabs(ideal) < 6 ? 0 : 12 * std::round(ideal / 12); f2 = CLF[to] - CLF[src]; }
        else if (ch == "deep") f2 = -3; else if (ch == "bright") f2 = 2.5; else if (ch == "giant") { p2 = -12; f2 = -5; } else if (ch == "small") { p2 = 12; f2 = 6; }
        cp = p2; cf = f2;
    }
    void par(const Lane& Q, int64_t k, double& r, double& F) const {
        const int64_t j = k & MK.M; const double fmv = fmS.v;
        if (!mv[j]) { r = 1; F = std::exp2((fmv + cf + Q.fm) / 12); return; }
        double hs = 0;
        if (Q.hs || Q.ho) { const double b0 = mt[j] ? (double)mt[j] : std::round(mm[j]); hs = sstep(b0, key, hsc, Q.hs) - b0 + Q.ho; }
        const double dc = Q.det + Q.la * std::sin(kTau * Q.lf * MK.pos[j] / sr + Q.lp);
        r = std::exp2((ms[j] + pitS.v + cp + hs + dc / 100) / 12);
        F = std::exp2((fmv + cf + Q.fm) / 12) * (keep ? 1 : r);
    }
    void process(const float* Li, const float* Ri, float* oL, float* oR, int nfr) override {
        if (first) configure();
        for (int i = 0; i < nfr; i++) {
            const double l = Li[i], r = Ri ? Ri[i] : Li[i], x = (l + r) * .5; const int64_t w = n & XM;
            const double mix = mixS.tick(); pitS.tick(); fmS.tick(); const double wv = wvS.tick();
            X[w] = (float)x; DL[w] = (float)l; DR[w] = (float)r; if (x != 0) quiet = 0; else quiet++;
            const double y = dec.step(x); if (n % dec.q == 0) { Y[yn & YM] = (float)y; yn++; }
            n++;
            if (n % hop == 0 && quiet < SZ) est();
            if (last < 0 || last < n - sr * .3) mark(n - Tc * 2);
            double nT = vo ? Tc : sr * .005;
            while (last + 2 * nT <= n) { mark(last + nT); nT = vo ? Tc : sr * .005; }
            const int64_t dw = (n - 1 - D) & XM; const double dl = DL[dw], dr = DR[dw];
            if (quiet >= SZ) { oL[i] = 0; oR[i] = 0; continue; }
            if (wv <= 0) { oL[i] = (float)dl; oR[i] = (float)dr; continue; }
            double sL = 0, sR = 0, o;
            for (int v = 0; v < 12; v++) {
                Lane& Q = L[v]; Grains& gx = vox[v];
                Q.gv = Q.g + (Q.gv - Q.g) * gC; if (std::fabs(Q.gv - Q.g) < 1e-9) Q.gv = Q.g;
                if (v >= nL && Q.gv == 0) { gx.reset(); continue; } const double t = (double)(n - 1 - D - Q.dv);
                if (t >= gx.due) gx.feed(t, MK, [&](int64_t k, double& rr2, double& F) { par(Q, k, rr2, F); });
                const double ws = gx.tick(t, X.data(), XM, o); gx.norm(ws, o, .002);
                const double s = o * Q.gv; sL += s * Q.cs; sR += s * Q.sn;
            }
            const double m = mix * wv;
            oL[i] = (float)(dl * (1 - m) + sL * m); oR[i] = (float)(dr * (1 - m) + sR * m);
        }
    }
    void flushTiny() override {}
    std::vector<std::pair<std::string, double>> meters() const override {
        const int64_t j = (MK.head - 1) & MK.M;
        return {{"f", f0}, {"m", mt[j]}, {"s", ms[j] + (vo ? pitS.v : 0) + cp}, {"lv", lv}, {"cls", (double)cls}, {"cp", cp}, {"cf", cf}, {"D", (double)D}};
    }
};

}  // namespace vox
}  // namespace al
