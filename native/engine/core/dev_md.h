// task MD native (lane O): the mixing devices of task MD in the native engine, written fresh on the shared toolkit
// (native/dsp). They work and sound like the web devices, not bit for bit (the user, 28 Nov: "they just need to work").
//   trans  Transient shaper (H33)  attack, sustain (%), speed, sens (%), atime, rtime (ms), look (ms, 0 to 5),
//                                  bands (shape per band), x1, x2 (Hz), bl, bm, bh (which bands), focus ('full', 'low',
//                                  'mid', 'high': what the detection listens to), mix (%), out (dB), clip (soft clip)
//   clip   Clipper (H34)           gain (Drive, 0 to 24 dB), ceil (dB, -24 to 0), knee (Shape, %: 0 hard, 100 soft from
//                                  12 dB under the ceiling), os ('1x' .. '8x'), ph ('lin' linear phase, else minimum
//                                  phase), tp (true peak safe at the ceiling), match (minus Drive), mix (%), out (dB),
//                                  delta (hear what was cut)
//   mdhg   Master headroom guard (H35), placed by the page at the end of the master's chain while the guard is on:
//                                  thr (dBTP, -12 to 0), tau (s), g (dB, the page's value), id (a new id lets g go
//                                  up: Reset, switching on, an opened project), fixed (export: one fixed gain g)
//   ftvs   Volume Shaper (H32: lane C's FT-F16 extended by task MD): a drawn volume curve locked to the song.
//                                  pts [{x,y,c}], cyc ('1/16' .. '4' bars), depth (%), soft (ms), phase (%), smooth,
//                                  trig ('song' the bar lines, 'note' notes of another track: tb, the trigger beats the
//                                  page adds; 'audio' hits of another track's sound: the key input over thr dB),
//                                  bnd (1 to 3 bands), bs ('100': which bands follow), x1, x2 (Hz)
// Latency: each device has exactly the look-ahead the page reports to delay compensation (mdTrLat, mdClLat in
// index.html), so the engine adds none. Every amount glides in two stages of 1 ms (settled in about 7 ms, no kink).
// All written for AudioLab, no third-party code.
#pragma once
#include "../../dsp/al_biquad.h"
#include "device.h"
#include "../../dsp/al_dsp.h"
#include <atomic>

namespace al {
namespace md {

using namespace al::dsp;

inline double lgd(double x) { return 20.0 * std::log10(std::max(1e-9, x)); }
inline double dbg(double x) { return std::pow(10.0, x / 20.0); }
inline double kOf(double sec, double sr) { return 1.0 - std::exp(-1.0 / std::max(1e-9, sec * sr)); }
// a glide in two one-pole stages (1 ms each: settled in about 7 ms); its slope starts at zero, so even a 30 dB jump does not kink
struct Glide2 {
    double a = 0, b = 0;
    void snap(double v) { a = b = v; }
    double tick(double t, double k) { a += (t - a) * k; b += (a - b) * k; return b; }
};

// ================================================= Transient shaper =================================================
// Two followers on the detection signal: fast (0.8 ms up, Release / 7 down) and slow (Attack up, Release down), both
// divided by Speed. Their difference in dB is the shape: above zero the hit, below zero its tail. Gain = Attack x
// difference x 0.9 on the hit, Sustain x -difference x 0.5 on the tail, at most 18 dB either way, faded out between
// -74 and -80 dB, smoothed over 0.6 ms. The audio waits Look ms; the detection does not.
using TrBq = dsp::Biquad;
inline TrBq trBq(double f, double sr, bool hp) { f = std::min(f, sr * .45); return hp ? TrBq::highpass(f, std::sqrt(.5), sr) : TrBq::lowpass(f, std::sqrt(.5), sr); }
// a 24 dB Linkwitz-Riley section: two Butterworth biquads (transposed direct form II), four state values
inline double trLr(const TrBq& c, double* S, double x) {
    double y = c.b0 * x + S[0]; S[0] = c.b1 * x - c.a1 * y + S[1]; S[1] = c.b2 * x - c.a2 * y;
    const double z = c.b0 * y + S[2]; S[2] = c.b1 * y - c.a1 * z + S[3]; S[3] = c.b2 * y - c.a2 * z;
    return z;
}
inline double trSoftClip(double x) { const double a = std::fabs(x); if (a <= .8) return x; const double y = .8 + .2 * std::tanh((a - .8) / .2); return x < 0 ? -y : y; }

struct Trn : Processor {
    RenderContext& c; double sr;
    double f = 0, s = 0, g = 1, f1 = 150, f2 = 2500;
    Glide2 a, su, go, m, w0, w1, w2, bw;   // bw: how much of the band path is heard (Bands glides in, no click)
    double mg = 1, mx = 1, pf = 0, dm = -99, cnt = 0;
    double lastLo = 1, lastHi = 1, lastPf = 0, lastDm = -99;
    bool u = false, cOk = false;
    TrBq C[4];
    double S[48] = {0};
    double SK[48] = {0};   // task ASG2: the key's own crossover state (Focus on a key)
    int N, w = 0;
    std::vector<double> D;   // per frame: dry L, R, then the three bands of L and of R
    explicit Trn(RenderContext& cx) : c(cx), sr(cx.sampleRate) { N = (int)std::ceil(.0055 * sr) + 2; D.assign((size_t)N * 8, 0.0); }
    int look() const { const double l = p.nnNum("look", 2); return (int)std::lround(std::min(5.0, std::max(0.0, std::isnan(l) ? 0 : l)) * sr / 1000); }
    int lookAhead() const override { return std::min(N - 1, look()); }
    void split(double x, double* st, double* q) {
        const double lo = trLr(C[0], st, x), hi = trLr(C[1], st + 4, x);
        q[0] = trLr(C[2], st + 16, lo) + trLr(C[3], st + 20, lo);   // the low band through an all-pass at X2: the three add up flat
        q[1] = trLr(C[2], st + 8, hi);
        q[2] = trLr(C[3], st + 12, hi);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double sp = std::max(.2, p.orNum("speed", 1)), sens = .5 + p.nnNum("sens", 50) / 100;
        const double At = p.orNum("attack", 0) / 100, St = p.orNum("sustain", 0) / 100, Gt = dbg(p.orNum("out", 0));
        const double Mt = clampd(p.nnNum("mix", 100) / 100, 0, 1);
        const double ta = std::max(.5, p.orNum("atime", 12)) / sp, tr = std::max(5.0, p.orNum("rtime", 140)) / sp;
        const double fa = kOf(.0008 / sp, sr), fr = kOf(tr / 7 * .001, sr), sa = kOf(ta * .001, sr), sr2 = kOf(tr * .001, sr);
        const double gc = kOf(.0006, sr), ks = kOf(.001, sr);
        const bool bands = p.truthy("bands"), clip = p.truthy("clip");
        int fo = 0;
        if (p.is("focus", "low")) fo = 1; else if (p.is("focus", "mid")) fo = 2; else if (p.is("focus", "high")) fo = 3;
        const int La = std::min(N - 1, look());
        const double T0 = p.notFalse("bl") ? 1 : 0, T1 = p.notFalse("bm") ? 1 : 0, T2 = p.notFalse("bh") ? 1 : 0;
        const double X1 = clampd(p.orNum("x1", 150), 30, 1200), X2 = std::max(X1 * 1.5, std::min(14000.0, p.orNum("x2", 2500)));
        const double Bt = bands ? 1 : 0;
        if (!u) { u = true; a.snap(At); su.snap(St); go.snap(Gt); m.snap(Mt); w0.snap(T0); w1.snap(T1); w2.snap(T2); bw.snap(Bt); f1 = X1; f2 = X2; cOk = false; }
        {   // the crossovers glide per block, over about 10 ms; the split always runs, so switching Bands or Focus never starts it cold
            const double kb = 1 - std::exp(-n / (.003 * sr));
            bool ch = !cOk;
            if (f1 != X1) { f1 = std::fabs(X1 - f1) < X1 * 1e-4 ? X1 : f1 + (X1 - f1) * kb; ch = true; }
            if (f2 != X2) { f2 = std::fabs(X2 - f2) < X2 * 1e-4 ? X2 : f2 + (X2 - f2) * kb; ch = true; }
            if (ch) { C[0] = trBq(f1, sr, false); C[1] = trBq(f1, sr, true); C[2] = trBq(f2, sr, false); C[3] = trBq(f2, sr, true); cOk = true; }
        }
        double q[6];
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : kL;   // task ASG2
        for (int i = 0; i < n; i++) {
            const double av = a.tick(At, ks), sv = su.tick(St, ks), gov = go.tick(Gt, ks), mv = m.tick(Mt, ks);
            const double v0 = w0.tick(T0, ks), v1 = w1.tick(T1, ks), v2 = w2.tick(T2, ks), bv = bw.tick(Bt, ks);
            const double xl = L[i], xr = R[i];
            double* o = &D[(size_t)w * 8];
            o[0] = xl; o[1] = xr;
            double det = std::max(std::fabs(xl), std::fabs(xr));
            split(xl, S, q); split(xr, S + 24, q + 3);
            for (int k = 0; k < 6; k++) o[2 + k] = q[k];
            if (fo) det = std::max(std::fabs(q[fo - 1]), std::fabs(q[fo + 2]));
            if (kL) {   // task ASG2: keyed (lane K's sidechain row, f.p.sc): the key's hits drive the shape, the sound is shaped
                const double kl = kL[i], kr = kR[i];
                if (fo) { double kq[6]; split(kl, SK, kq); split(kr, SK + 24, kq + 3); det = std::max(std::fabs(kq[fo - 1]), std::fabs(kq[fo + 2])); }
                else det = std::max(std::fabs(kl), std::fabs(kr));
            }
            f += (det > f ? fa : fr) * (det - f);
            s += (det > s ? sa : sr2) * (det - s);
            const double ls = lgd(s), df = (lgd(f) - ls) * sens;
            double t = df > 0 ? av * df * .9 : sv * (-df) * .5;
            if (f > pf) pf = f;
            if (df > dm) dm = df;
            const double fl = (ls + 80) / 6;
            if (fl < 1) t *= fl > 0 ? fl : 0;
            t = clampd(t, -18, 18);
            g += (dbg(t) - g) * gc;
            const double* r = &D[(size_t)(w >= La ? w - La : w - La + N) * 8];
            double dl = r[0], dr = r[1], yl = dl * g, yr = dr * g;
            if (bv > 0) {   // the band path: only the ticked bands follow the gain
                const double g0 = 1 + v0 * (g - 1), g1 = 1 + v1 * (g - 1), g2 = 1 + v2 * (g - 1);
                const double bl = r[2] + r[3] + r[4], br = r[5] + r[6] + r[7];
                const double cl = r[2] * g0 + r[3] * g1 + r[4] * g2, cr = r[5] * g0 + r[6] * g1 + r[7] * g2;
                dl += (bl - dl) * bv; dr += (br - dr) * bv; yl += (cl - yl) * bv; yr += (cr - yr) * bv;
            }
            yl = (dl + (yl - dl) * mv) * gov; yr = (dr + (yr - dr) * mv) * gov;
            if (clip) { yl = trSoftClip(yl); yr = trSoftClip(yr); }
            oL[i] = (float)yl; oR[i] = (float)yr;
            w = w + 1 == N ? 0 : w + 1;
            if (g < mg) mg = g;
            if (g > mx) mx = g;
        }
        cnt += n;
        if (cnt >= 512) { cnt = 0; lastLo = mg; lastHi = mx; lastPf = pf; lastDm = dm; mg = 1; mx = 1; pf = 0; dm = -99; }
    }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"f", f}, {"s", s}, {"g", g}, {"lo", lastLo}, {"hi", lastHi}, {"pf", lastPf}, {"dm", lastDm}};
    }
    void flushTiny() override { z(f); z(s); for (double& v : S) v = flush(v); for (double& v : SK) v = flush(v); }
};

// ===================================================== Clipper ======================================================
// Drive, then the curve at the oversampled rate: y = x below the knee start T; above it T + (C - T) tanh((|x| - T) / (C - T)),
// never above the ceiling C; T = C - Shape x 0.12 dB. Oversampling by halfband stages: linear phase (windowed-sinc FIR,
// stage delays 35, 12, 8 at each stage's own rate: 35, 41 or 43 frames in all) or minimum phase (polyphase all-pass
// halfbands, no delay). The dry signal runs through the same filters, so Mix and the delta line up. True peak safe: a
// look-ahead gain stage on a 4x estimate of the peak between samples (0.5 ms + 18 frames, as the page reports), then a
// plain clamp at the ceiling. Then Output and Gain match.
static const double kClHb2[12] = {0.024632766055914156, 0.0939079931803703, 0.19572860180114765, 0.3147561373767702, 0.43678913138537423, 0.5515004677868941,
                                  0.6531485656966076, 0.7399029427099999, 0.8126528761623639, 0.873903643889726, 0.9270206247169374, 0.9758592958305158};
static const double kClHb4[6] = {0.03262941871683486, 0.12509227548391386, 0.26416656094596896, 0.4360438734971898, 0.6339747877375774, 0.8647170642539785};

struct ClAllpass {   // a chain of first-order all-passes y = c (x - y1) + x1
    double cf[6] = {0}, x[6] = {0}, y[6] = {0}; int n = 0;
    double t(double v) { for (int i = 0; i < n; i++) { const double o = cf[i] * (v - y[i]) + x[i]; x[i] = v; y[i] = o; v = o; } return v; }
    void flushAll() { for (int i = 0; i < n; i++) { x[i] = flush(x[i]); y[i] = flush(y[i]); } }
};
inline double clI0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= x / (2 * k); t *= x / (2 * k); s += t; } return s; }

// Task SE3 (24 Dec 2026), the linear-phase stages, three quarters of the Clipper's time before: the same filters, summed
// another way. Each history is written twice, M apart, so a tap is read straight from memory (no ring arithmetic per
// tap); the taps are symmetric and evenly spaced, so each pair of samples is added first and multiplied once (half the
// multiplies, two pointers walking apart); and the sum runs on two accumulators (half the chain of additions). A stage
// whose history holds only zeros returns 0 without summing (the clipped-off part, see Clip::one). The result differs
// from the old sum only in the last bits of a double (about 1e-16 of full scale).
struct ClFold {   // a symmetric, evenly spaced tap list: (mid ? gm x[-om] : 0) + sum of g[i] (x[-(oa + i st)] + x[-(ob - i st)])
    std::vector<double> g; int oa = 0, ob = 0, st = 1; double gm = 0; int om = 0; bool mid = false, ok = false;
    void make(const std::vector<std::pair<double, int>>& t) {
        g.clear(); mid = false; ok = true;
        const int n = (int)t.size(), h = n / 2;
        if (n & 1) { mid = true; gm = t[h].first; om = t[h].second; }
        if (h > 0) { oa = t[0].second; ob = t[n - 1].second; st = h > 1 ? t[1].second - t[0].second : 1; }
        for (int i = 0; i < h; i++) {
            g.push_back(t[i].first);
            if (t[i].first != t[n - 1 - i].first || t[i].second != oa + i * st || t[n - 1 - i].second != ob - i * st) ok = false;
        }
        if (st != 1 && st != 2) ok = false;
    }
    template <int ST> double run(const double* x) const {
        const double* a = x - oa; const double* b = x - ob; const double* gg = g.data();
        double y0 = mid ? gm * x[-om] : 0.0, y1 = 0; const int n = (int)g.size(); int i = 0;
        for (; i + 1 < n; i += 2) { y0 += gg[i] * (a[-i * ST] + b[i * ST]); y1 += gg[i + 1] * (a[-(i + 1) * ST] + b[(i + 1) * ST]); }
        if (i < n) y0 += gg[i] * (a[-i * ST] + b[i * ST]);
        return y0 + y1;
    }
    double sum(const double* x) const { return st == 1 ? run<1>(x) : run<2>(x); }   // x: the newest sample; older ones below it
};
struct ClStage {   // one 2x stage, up or down, linear phase or minimum phase
    bool lin = false;
    ClAllpass a, b;                        // minimum phase
    int c = 0, M = 64, wpos = 0, vpos = 0; // linear phase
    std::vector<std::pair<double, int>> P[2], Dn;
    ClFold fP[2], fD; bool fold = false;
    std::vector<double> h, d;              // each 2 M long: sample i also at i + M
    int liveD = 0;                         // down: how many more pairs until the history holds only zeros
    void init(int stage, bool linear) {
        lin = linear;
        if (!lin) {
            const double* co = stage ? kClHb4 : kClHb2; const int nc = stage ? 6 : 12;
            a.n = b.n = 0;
            for (int i = 0; i < nc; i++) { if (i & 1) b.cf[b.n++] = co[i]; else a.cf[a.n++] = co[i]; }
            return;
        }
        static const int CC[3] = {35, 12, 8}; static const double BE[3] = {9, 10, 10};
        c = CC[stage]; const double be = BE[stage], i0 = clI0(be);
        for (int j = 0; j <= 2 * c; j++) {
            const int k = j - c; double g;
            if (k == 0) g = .5;
            else if (!(k & 1)) continue;
            else { const double r = (double)k / c; g = std::sin(kPi * k / 2) / (kPi * k) * clI0(be * std::sqrt(std::max(0.0, 1 - r * r))) / i0; }
            P[j & 1].push_back({2 * g, j >> 1}); Dn.push_back({g, j});
        }
        M = 64; while (M < 2 * c + 4) M *= 2;
        h.assign(2 * (size_t)M, 0.0); d.assign(2 * (size_t)M, 0.0); wpos = vpos = 0;
        fP[0].make(P[0]); fP[1].make(P[1]); fD.make(Dn);
        fold = fP[0].ok && fP[1].ok && fD.ok;   // always so for these windows; else the plain sums
        liveD = 0;
    }
    void up(double x, double* O) {
        if (!lin) { O[0] = a.t(x); O[1] = b.t(x); return; }
        const int mk = M - 1; wpos = (wpos + 1) & mk; h[wpos] = h[wpos + M] = x;
        const double* q = h.data() + wpos + M;
        if (fold) { O[0] = fP[0].sum(q); O[1] = fP[1].sum(q); return; }
        for (int f = 0; f < 2; f++) { double y = 0; for (auto& t : P[f]) y += t.first * q[-t.second]; O[f] = y; }
    }
    double down(double p0, double q0) {
        if (!lin) return .5 * (a.t(q0) + b.t(p0));
        const int mk = M - 1; vpos = (vpos + 1) & mk; d[vpos] = d[vpos + M] = p0; const int at = vpos; vpos = (vpos + 1) & mk; d[vpos] = d[vpos + M] = q0;
        if (p0 != 0 || q0 != 0) liveD = c + 2; else if (liveD > 0) liveD--;
        if (liveD == 0) return 0;   // 2 c + 1 taps reach back over c + 1 pairs: nothing but zeros in reach
        const double* q = d.data() + at + M;
        if (fold) return fD.sum(q);
        double y = 0; for (auto& t : Dn) y += t.first * q[-t.second];
        return y;
    }
    void flushAll() { a.flushAll(); b.flushAll(); for (double& v : h) v = flush(v); for (double& v : d) v = flush(v); }
};

inline double clCurve(double u, double T, double C) {
    const double av = std::fabs(u); double y;
    if (av <= T) y = av; else { const double k = C - T; y = k < 1e-9 ? C : T + k * std::tanh((av - T) / k); }
    return u < 0 ? -y : y;
}

struct ClChan { ClStage up[3], dw[3], dt[3]; };

// the true-peak stage: a 4x estimate of the peak (cubic between samples, 2 frames late), the gain each frame needs, its
// minimum over W frames, a 50 ms recovery, then a W-frame average: the gain is fully down when the peak leaves the delay
struct ClTp {
    int W = 1, la = 0, pos = 0; double C = 1, rel = 0, env = 1, sum = 0;
    std::vector<double> need, avg, dlL, dlR; int ap = 0; double hx[2][4] = {{0}};
    void init(double sr) {
        la = std::max(1, std::min((int)std::lround(.01 * sr), (int)std::lround(.5 * sr / 1000))) + 18;
        W = la - 2 + 1;
        need.assign(W, 1.0); avg.assign(W, 1.0); sum = W; dlL.assign(la + 1, 0.0); dlR.assign(la + 1, 0.0);
        rel = kOf(.05, sr); env = 1; pos = 0; ap = 0;
    }
    static double tp(const double* x) {   // the peak between x[1] and x[2] (and at x[1]), cubic (Catmull-Rom) at 1/4, 1/2, 3/4
        double m = std::fabs(x[1]);
        for (int k = 1; k < 4; k++) {
            const double t = k * .25;
            const double v = x[1] + .5 * t * (x[2] - x[0] + t * (2 * x[0] - 5 * x[1] + 4 * x[2] - x[3] + t * (3 * (x[1] - x[2]) + x[3] - x[0])));
            m = std::max(m, std::fabs(v));
        }
        return m;
    }
    void run(double& l, double& r) {
        for (int ch = 0; ch < 2; ch++) { double* hh = hx[ch]; hh[0] = hh[1]; hh[1] = hh[2]; hh[2] = hh[3]; hh[3] = ch ? r : l; }
        const double pk = std::max(tp(hx[0]), tp(hx[1]));
        const double nd = pk > C ? C / pk : 1.0;
        need[pos] = nd; pos = pos + 1 == W ? 0 : pos + 1;
        double mn = 1; for (double v : need) if (v < mn) mn = v;
        env = mn < env ? mn : std::min(mn, env + (1 - env) * rel);
        sum += env - avg[ap]; avg[ap] = env; ap = ap + 1 == W ? 0 : ap + 1;
        const double g = std::min(1.0, sum / W);
        // the signal waits la frames (the cubic estimate looks 2 frames back, the average W - 1 frames)
        const int n = (int)dlL.size();
        dlL[dpos] = l; dlR[dpos] = r; dpos = dpos + 1 == n ? 0 : dpos + 1;
        double ol = dlL[dpos] * g, orr = dlR[dpos] * g;
        l = clampd(ol, -C, C); r = clampd(orr, -C, C);
    }
    int dpos = 0;
};

struct Clip : Processor {
    RenderContext& c; double sr;
    ClChan ch[2]; int N = 0, ns = 0; std::string key;
    Glide2 d, cc, kn, m, og; double pi = 0, po = 0, pr = 0, lastI = 0, lastO = 0, lastR = 0; int cnt = 0; bool u = false;
    double knLast = -1e300, knPow = 1;   // task SE3: 10^(-knee x 0.006) only when the knee has moved (was a pow per sample)
    ClTp tp; bool tpOn = false;
    std::vector<double> zl, zr; int zw = 0;   // the delta waits as long as the true-peak stage
    explicit Clip(RenderContext& cx) : c(cx), sr(cx.sampleRate) { tp.init(sr); zl.assign(2048, 0.0); zr.assign(2048, 0.0); }
    int osN() const { if (p.is("os", "8x")) return 8; if (p.is("os", "2x")) return 2; if (p.is("os", "1x")) return 1; return 4; }
    int lookAhead() const override {   // the linear-phase filters, up and down, and the true-peak stage (the page's mdClLat)
        const int nN = osN();
        return (p.is("ph", "lin") ? (nN == 8 ? 43 : nN == 4 ? 41 : nN == 2 ? 35 : 0) : 0) + (p.notFalse("tp") ? tp.la : 0);
    }
    void build(int n, bool lin) {
        N = n; ns = n == 8 ? 3 : n == 4 ? 2 : n == 2 ? 1 : 0;
        for (auto& c2 : ch) for (int i = 0; i < 3; i++) { c2.up[i] = ClStage(); c2.dw[i] = ClStage(); c2.dt[i] = ClStage(); if (i < ns) { c2.up[i].init(i, lin); c2.dw[i].init(i, lin); c2.dt[i].init(i, lin); } }
    }
    // one base-rate sample through the oversampled curve; dry: the same sample through the same filters. Returns what the
    // curve took off (clipped minus dry). Task SE3: the filters are linear, so the dry sound and the part taken off come
    // down on their own and add up to the clipped sound; while nothing is clipped that part is exactly 0 and its
    // linear-phase filters rest (ClStage::down)
    double one(double x, ClChan& k, double T, double C, double& dry) {
        if (N == 1) { dry = x; return clCurve(x, T, C) - x; }
        double A[8], B[8]; int n = 1; A[0] = x;
        for (int s = 0; s < ns; s++) { for (int j = 0; j < n; j++) k.up[s].up(A[j], B + 2 * j); n *= 2; for (int j = 0; j < n; j++) A[j] = B[j]; }
        double Wv[8], Tv[8];
        for (int j = 0; j < n; j++) { Tv[j] = A[j]; Wv[j] = clCurve(A[j], T, C) - A[j]; }
        for (int s = ns - 1; s >= 0; s--) { n >>= 1; for (int j = 0; j < n; j++) { Wv[j] = k.dw[s].down(Wv[2 * j], Wv[2 * j + 1]); Tv[j] = k.dt[s].down(Tv[2 * j], Tv[2 * j + 1]); } }
        dry = Tv[0]; return Wv[0];
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double ks = kOf(.001, sr);
        const double Dt = dbg(clampd(p.orNum("gain", 0), 0, 24));
        const double ce = p.nnNum("ceil", -.3), Ct = dbg(clampd(std::isnan(ce) ? -.3 : ce, -24, 0));
        const double kv = p.nnNum("knee", 25), Kt = clampd(std::isnan(kv) ? 25 : kv, 0, 100);
        const double Mt = clampd(p.nnNum("mix", 100) / 100, 0, 1);
        const double Ot = dbg(p.orNum("out", 0)) * (p.truthy("match") ? 1 / Dt : 1);
        const bool tpo = p.notFalse("tp"), delta = p.truthy("delta");
        const int nN = osN(); const bool lin = p.is("ph", "lin");
        const std::string k2 = std::to_string(nN) + (lin ? "l" : "m");
        if (k2 != key) { key = k2; build(nN, lin); }
        if (!u) { u = true; d.snap(Dt); cc.snap(Ct); kn.snap(Kt); m.snap(Mt); og.snap(Ot); }
        tpOn = tpo;
        const int la = tpo ? tp.la : 0;
        for (int i = 0; i < n; i++) {
            const double dv = d.tick(Dt, ks), cv = cc.tick(Ct, ks), kv2 = kn.tick(Kt, ks), mv = m.tick(Mt, ks), ov = og.tick(Ot, ks);
            if (kv2 != knLast) { knLast = kv2; knPow = std::pow(10.0, -kv2 * .006); }
            const double T = cv * knPow;
            const double ul = L[i] * dv, ur = R[i] * dv;
            double tl, tr;
            const double wl = one(ul, ch[0], T, cv, tl), wr = one(ur, ch[1], T, cv, tr);   // wl, wr: what the curve took off
            double vl = tl + wl * mv, vr = tr + wr * mv;
            pi = std::max(pi, std::max(std::fabs(ul), std::fabs(ur)));
            { const double aa = std::max(std::fabs(tl), std::fabs(tr)), bb = std::max(std::fabs(vl), std::fabs(vr)); if (aa > 1e-6 && (bb < aa || pr < 0)) { const double rr = lgd(aa) - lgd(bb); if (rr > pr) pr = rr; } }   // SE3: two logs only where the level fell
            const double cutL = tl - vl, cutR = tr - vr;
            if (tpo) { tp.C = cv; tp.run(vl, vr); }
            zl[zw] = cutL; zr[zw] = cutR;
            if (delta) { const int rr = (zw - la) & 2047; vl = zl[rr]; vr = zr[rr]; }
            zw = (zw + 1) & 2047;
            const double yl = vl * ov, yr = vr * ov;
            oL[i] = (float)yl; oR[i] = (float)yr;
            po = std::max(po, std::max(std::fabs(yl), std::fabs(yr)));
        }
        cnt += n;
        if (cnt >= 512) { cnt = 0; lastI = pi; lastO = po; lastR = pr; pi = po = pr = 0; drSeq++; }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"i", lastI}, {"o", lastO}, {"r", lastR}}; }
    // the display report (the Mixer's live sign): how many dB the curve took off the loudest moment of the last 512 frames, the
    // peak going into the curve and the peak coming out of the device
    uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)lastR; o[1] = (float)lastI; o[2] = (float)lastO; return 3; }
    void flushTiny() override { for (auto& c2 : ch) for (int i = 0; i < ns; i++) { c2.up[i].flushAll(); c2.dw[i].flushAll(); c2.dt[i].flushAll(); } }
};


// ============================================== Master headroom guard ==============================================
// A plain gain. It reads the true peak of its input (the sample and a cubic 4x estimate between samples) and, when the
// peak times the gain would pass thr, sets its target to the gain that puts the peak at thr. By itself the target only
// goes down; the gain follows it in dB with time constant tau (1 s: a slow, clean volume change, no compression). Up
// only when the page sends a new id (Reset, switching on, an opened project), then with a 30 ms time constant. With
// fixed (the export), one fixed gain g for the whole song. No latency. The playing guard publishes its target and gain
// for the page's read-out (the meters line, engine_main.cpp: 'task MD native').
struct HgOut { std::atomic<double> t{0}, g{0}; std::atomic<int> id{0}; std::atomic<uint64_t> live{0}; };
inline HgOut& hgOut() { static HgOut o; return o; }
struct Hg : Processor {
    RenderContext& c; double sr; double t = 0, cg = 0, h[2][4] = {{0}}; int id = 0; bool u = false;
    explicit Hg(RenderContext& cx) : c(cx), sr(cx.sampleRate) {}
    double gIn() const { const double g = p.nnNum("g", 0); return std::isnan(g) ? 0 : std::min(0.0, g); }
    void set(const JValue& np) override {
        Processor::set(np);
        if (!u) return;
        const int nid = (int)p.nnNum("id", 0); const double g = gIn();
        if (p.truthy("fixed")) { t = g; id = nid; return; }
        if (nid != id) { id = nid; t = g; } else if (g < t) t = g;   // a lower value from the page is taken, a higher one only with a new id
    }
    static double tp(const double* x) {   // the peak between x[1] and x[2] (and at x[1]), cubic at 1/4, 1/2, 3/4
        double m = std::fabs(x[1]);
        for (int k = 1; k < 4; k++) { const double s = k * .25;
            const double v = x[1] + .5 * s * (x[2] - x[0] + s * (2 * x[0] - 5 * x[1] + 4 * x[2] - x[3] + s * (3 * (x[1] - x[2]) + x[3] - x[0])));
            m = std::max(m, std::fabs(v)); }
        return m;
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (!u) { u = true; t = cg = gIn(); id = (int)p.nnNum("id", 0); }
        const bool fx = p.truthy("fixed");
        if (fx) { const double g = std::pow(10.0, t / 20); for (int i = 0; i < n; i++) { oL[i] = (float)(L[i] * g); oR[i] = (float)(R[i] * g); } cg = t; return; }
        const double thv = p.nnNum("thr", -1), th = clampd(std::isnan(thv) ? -1 : thv, -12, 0);
        const double tav = p.nnNum("tau", 1), tau = std::max(.05, std::isnan(tav) ? 1 : tav);
        const double kd = kOf(tau, sr), ku = kOf(.03, sr);
        for (int i = 0; i < n; i++) {
            const double l = L[i], r = R[i];
            double* a = h[0]; a[0] = a[1]; a[1] = a[2]; a[2] = a[3]; a[3] = l;
            double* b = h[1]; b[0] = b[1]; b[1] = b[2]; b[2] = b[3]; b[3] = r;
            const double pk = std::max(std::max(std::fabs(l), std::fabs(r)), std::max(tp(a), tp(b)));
            if (pk > 1e-9) { const double need = th - lgd(pk); if (need < t) t = need; }
            cg += (t - cg) * (t < cg ? kd : ku);
            const double g = std::exp(cg * 0.11512925464970229);
            oL[i] = (float)(l * g); oR[i] = (float)(r * g);
        }
        HgOut& o = hgOut(); o.t = t; o.g = cg; o.id = id; o.live = o.live.load() + 1;
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"t", t}, {"g", cg}}; }
    void flushTiny() override { for (auto& a : h) for (double& v : a) z(v); }
};


// =================================================== Volume Shaper ===================================================
// The gain at every sample comes from where the song is: beat = beat0 + frame x bpm / 60 / rate (the engine's frame 0 is
// beat 0, live and in an export alike, so a bounce is the playback), the curve's phase q = beat / cycle + Offset (or,
// triggered, the beats since the last trigger / cycle + Offset, held at the curve's end until the first trigger), gain =
// 1 - Depth + Depth x curve(q). The gain follows that target with Smooth (ms); for 12 ms after any setting arrives it
// glides in two stages of 1 ms (Glide2: no kink, no click when a knob, the curve or a preset changes). Bands: Linkwitz-Riley crossovers at
// X1 (and X2); the bands that follow the curve get the gain, the others pass (the low band through an all-pass at X2,
// so the three add up flat). No latency. The engine has one tempo for the whole song, so the curve follows that tempo.
using VsBq = dsp::Biquad;
inline VsBq vsBq(int k, double f, double sr) {   // 0 low pass, 1 high pass, 2 all-pass
    f = std::min(f, sr * .45); const double q = std::sqrt(.5);
    return k == 0 ? VsBq::lowpass(f, q, sr) : k == 1 ? VsBq::highpass(f, q, sr) : VsBq::allpass(f, q, sr);
}
struct Vs : Processor {
    RenderContext& c; double sr;
    struct Pt { double x, y, c; };
    std::vector<Pt> P; std::vector<double> TB;
    double cyc = 1, ph = 0, d = 1, k = 1, th = .063, f1 = 150, f2 = 2500;
    int tg = 0, bn = 1; bool sm = false, all = true, bs[3] = {true, false, false};
    Glide2 gg; double g = -1, pk = 0, es = INFINITY, lastQ = 0, lastG = 1; long gl = 0; long ti = -1; bool arm = true, u = false;
    VsBq C[5]; double st[36] = {0};
    explicit Vs(RenderContext& cx) : c(cx), sr(cx.sampleRate) {}
    static double cycBeats(const JValue& v) {
        const std::string s = v.t == JValue::String ? v.s : v.t == JValue::Number ? (v.n == 1 ? "1" : v.n == 2 ? "2" : v.n == 4 ? "4" : "") : "";
        return s == "1/16" ? .25 : s == "1/8" ? .5 : s == "1/4" ? 1 : s == "1/2" ? 2 : s == "1" ? 4 : s == "2" ? 8 : s == "4" ? 16 : 1;
    }
    void read() {
        P.clear();
        const JValue& a = p.at("pts");
        if (a.t == JValue::Array) for (auto& q : a.a) { const double x = q["x"].num(NAN), y = q["y"].num(NAN), cc = q["c"].num(0);
            if (std::isfinite(x) && std::isfinite(y)) P.push_back({clampd(x, 0, 1), clampd(y, 0, 1), std::isfinite(cc) ? clampd(cc, -1, 1) : 0}); }
        cyc = cycBeats(p.at("cyc"));
        const double phv = p.nnNum("phase", 0); ph = std::isfinite(phv) ? phv / 100 : 0;
        const double dv = p.nnNum("depth", 100); d = clampd(std::isfinite(dv) ? dv / 100 : 1, 0, 1);
        sm = p.truthy("smooth");
        const double ms = p.orNum("soft", 0); k = std::isfinite(ms) && ms > 0 ? kOf(ms / 1000, sr) : 1;
        tg = p.is("trig", "note") ? 1 : p.is("trig", "audio") ? 2 : 0;
        const double tv = p.nnNum("thr", -24); th = dbg(std::isfinite(tv) ? tv : -24);
        const double bv = p.orNum("bnd", 1); const int nb = (int)clampd(std::isfinite(bv) ? std::round(bv) : 1, 1, 3);
        const std::string b = p.at("bs").t == JValue::String ? p.at("bs").s : p.at("bs").t == JValue::Number ? std::to_string((long long)p.at("bs").n) : "100";
        for (int i = 0; i < 3; i++) bs[i] = i < (int)b.size() && b[i] == '1';
        all = true; for (int i = 0; i < nb; i++) if (!bs[i]) all = false;
        const double n1 = p.orNum("x1", 150), n2 = p.orNum("x2", 2500);
        const double F1 = clampd(std::isfinite(n1) ? n1 : 150, 20, 20000), F2 = clampd(std::isfinite(n2) ? n2 : 2500, 20, 20000);
        if (!u || nb != bn || F1 != f1 || F2 != f2) { bn = nb; f1 = F1; f2 = F2;
            C[0] = vsBq(0, f1, sr); C[1] = vsBq(1, f1, sr); C[2] = vsBq(0, f2, sr); C[3] = vsBq(1, f2, sr); C[4] = vsBq(2, f2, sr); std::fill(st, st + 36, 0.0); }
        TB.clear();
        const JValue& t = p.at("tb");
        if (t.t == JValue::Array) for (auto& v : t.a) if (v.t == JValue::Number && std::isfinite(v.n)) TB.push_back(v.n);
        std::sort(TB.begin(), TB.end()); ti = -1;
    }
    void set(const JValue& np) override { Processor::set(np); read(); gl = std::lround(.012 * sr); if (g >= 0) gg.snap(g); }
    bool runsOnSilence() const override { return tg == 2; }
    double ev(double x) const {   // the curve at x (0..1): segment by segment, each bent by its c, S-shaped with smooth
        size_t i = 0; while (i + 2 < P.size() && P[i + 1].x <= x) i++;
        const Pt& a = P[i]; const Pt& b = P[std::min(P.size() - 1, i + 1)];
        double t = clampd((x - a.x) / std::max(1e-6, b.x - a.x), 0, 1);
        if (sm) t = (1 - std::cos(kPi * t)) / 2;
        t = a.c >= 0 ? std::pow(t, 1 + a.c * 3) : 1 - std::pow(1 - t, 1 - a.c * 3);
        return a.y + (b.y - a.y) * t;
    }
    double f(const VsBq& q, int o, double x) { double* s = st; const double y = q.b0 * x + s[o]; s[o] = q.b1 * x - q.a1 * y + s[o + 1]; s[o + 1] = q.b2 * x - q.a2 * y; return y; }
    double split(double x, int ch, double gg) {
        const int o = ch * 18;
        double lo = f(C[0], o, f(C[0], o + 2, x)), hi = f(C[1], o + 4, f(C[1], o + 6, x));
        if (bn < 3) return lo * (bs[0] ? gg : 1) + hi * (bs[1] ? gg : 1);
        const double md2 = f(C[2], o + 8, f(C[2], o + 10, hi)), hh = f(C[3], o + 12, f(C[3], o + 14, hi));
        lo = f(C[4], o + 16, lo);
        return lo * (bs[0] ? gg : 1) + md2 * (bs[1] ? gg : 1) + hh * (bs[2] ? gg : 1);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (!u) { read(); u = true; }
        if (P.size() < 2) { for (int i = 0; i < n; i++) { oL[i] = L[i]; oR[i] = R[i]; } return; }
        const double bpm = double(c.bpm) > 1 ? double(c.bpm) : 120, bpf = bpm / 60 / sr, F0 = winStart + winOff;
        const double kg = kOf(.001, sr), pkR = std::exp(-1 / (.04 * sr)), gap = std::round(.06 * sr);
        const bool sh = bn > 1 && !all;
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : kL;
        const long nT = (long)TB.size();
        for (int i = 0; i < n; i++) {
            const double beat = double(c.beat0) + (F0 + i) * bpf;
            double q;
            if (tg == 0) { q = beat / cyc + ph; q -= std::floor(q); }
            else {
                double e = INFINITY;
                if (tg == 1) {
                    if (nT) {
                        if (ti >= nT || (ti >= 0 && TB[(size_t)ti] > beat)) ti = (long)(std::upper_bound(TB.begin(), TB.end(), beat) - TB.begin()) - 1;   // a jump back (loop, seek)
                        while (ti + 1 < nT && TB[(size_t)ti + 1] <= beat) ti++;
                        if (ti >= 0) e = beat - TB[(size_t)ti];
                    }
                } else {
                    const double kx = kL ? std::max(std::fabs((double)kL[i]), std::fabs((double)kR[i])) : 0;
                    pk = kx > pk ? kx : pk * pkR; if (pk < 1e-9) pk = 0;
                    if (std::isfinite(es)) es++;
                    if (arm && pk > th && (!std::isfinite(es) || es >= gap)) { es = 0; arm = false; } else if (!arm && pk < th * .5) arm = true;
                    if (std::isfinite(es)) e = es / sr * bpm / 60;
                }
                q = std::isfinite(e) ? std::min(1.0, e / cyc + ph) : 1;
            }
            const double t2 = 1 - d + d * ev(q);
            if (gl > 0) { gl--; if (g < 0) gg.snap(t2); g = gg.tick(t2, kg); }
            else { if (g < 0 || k >= 1) g = t2; else g += (t2 - g) * k; gg.snap(g); }
            const double l = L[i], r = R[i];
            if (sh) { oL[i] = (float)split(l, 0, g); oR[i] = (float)split(r, 1, g); }
            else { oL[i] = (float)(l * g); oR[i] = (float)(r * g); }
            lastQ = q;
            if (g < drWin) drWin = g;
        }
        lastG = g;
        if ((drCnt += n) >= 512) { drCnt = 0; drLow = drWin; drWin = 1; drSeq++; }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"x", lastQ}, {"g", lastG}}; }
    // the display report (the Mixer's live sign): the lowest gain of the last 512 frames
    double drWin = 1, drLow = 1; int drCnt = 0; uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)drLow; return 1; }
    void flushTiny() override { for (double& v : st) z(v); z(pk); }
};

}  // namespace md
}  // namespace al
