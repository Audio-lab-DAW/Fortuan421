// Black Hole ('bhole'), task BH2 step E4: Space, the reverb part (contract section 3; the exact form is docs/black-hole-dsp.md
// section 4, BH1 run 4, reference tools/bh-lab/bhspace.py with the constants C4). Stereo in, the wet signal out, no latency.
//
//   in -> Mute gate -> + Loop return -> 20 Hz high pass -> Light delay -> [Curve < 0: 48 rising taps] -> 4 diffusers a channel
//      -> Hold gate -> 16 lines (drifting all-pass read, one all-pass, low and high shelf, two resonance bells, gain), Hadamard mix
//      -> two output sums x kout -> (the Loop return is taken here, through a limiter at -6 dB) -> colour shelves -> limiter 0 dB
//
// Not prototyped by BH1 and built with care here: the line lengths glide through a 150 ms smoother when Expanse moves (the
// filters follow every 32 samples while they glide); the Light delay crossfades to a new tap over 30 ms; crossing Curve's sign
// crossfades the tap bank in or out over 10 ms (the output gain and the diffusers' coefficient move through 10 ms smoothers).
// Real-time: every buffer is sized in prepare() for the longest setting; nothing allocates in tick().
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "../../dsp/al_v2.h"

namespace al {
namespace bh2 {

constexpr double kPiS = 3.14159265358979323846;

struct BhSpace {
    static constexpr int N = 16;
    double sr = 48000;
    // the knobs (contract units)
    double curve = 50, expn = 60, pdelS = 0, lo = 0, hi = 0, res = 0, drift = 20, drate = 0.5, loop = 0; bool hold = false, mute = false;
    // the 16 lines
    std::vector<float> buf[N]; long nbMask = 0, wp = 0;
    std::vector<double> apb[N]; long apCap = 0; long apl[N] = {}, api[N] = {};
    double Lc[N] = {}, Lt[N] = {}, apz[N] = {}, ph[N] = {}, rate[N] = {}, depth[N] = {}, dOff[N] = {}, dInc[N] = {};
    double g[N] = {}, FL[3][N], FH[3][N], B1[5][N], B2[5][N], zl[N] = {}, zh[N] = {}, z1[2][N] = {}, z2[2][N] = {};   // [coefficient][line], for two lines at a time
    double s[N] = {}, hin[2][N], hout[N][2];
    double cL = 0; int dCnt = 0, fCnt = 0; bool gliding = false;
    // the input side
    std::vector<double> pre[2]; long preMask = 0, pw = 0; double preOld = 0, preNew = 0, preX = 1, preStep = 0, prePend = -1;
    std::vector<double> tap[2]; long tapMask = 0, tw = 0; int tt[48] = {}; double tg[48] = {};
    // AGC 10b: Curve below 0, a new tap bank crossfades from the old one over 30 ms; one that arrives during it waits for its end
    int ttO[48] = {}, ttP[48] = {}; double tgO[48] = {}, tgP[48] = {}, tX = 1; bool tPend = false; double invMix = 0, invT = 0;
    std::vector<double> dbuf[2][4]; long dif[2][4] = {}, di[2][4] = {};
    // AGC 10b: Expanse moves the diffusers' lengths: the old chain plays on with its state while a new one fades in (30 ms)
    std::vector<double> dbO[2][4]; long difO[2][4] = {}, diO[2][4] = {}, difP[2][4] = {}; double dX = 1; bool dPend = false; double dg = 0.45, dgT = 0.45, kout = 0.39, koutT = 0.39, c10 = 0;
    double dcx[2] = {0, 0}, dcy[2] = {0, 0}, cDc = 0, fb[2] = {0, 0}, env = 0, env2 = 0, cRel = 0, lnorm = 1, lnormT = 1;
    double hg = 0, mg = 1, nHold = 1, nMute = 1;
    double cs[2][3] = {}, czl[2] = {0, 0}, czh[2] = {0, 0}, csh[2][3] = {};   // the colour shelves
    double cGl = 0;   // 150 ms glide
    bool inv = false; double T = 5.6, size = 1.05;
    long quiet = 0;

    static double clampd2(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
    static int hb(int r, int i) { int b = r & i, c = 0; while (b) { c ^= b & 1; b >>= 1; } return c ? -1 : 1; }   // Sylvester Hadamard entry

    void prepare(double rate_) {
        sr = rate_;
        // lines: the longest is 98.9 ms x 8 plus 4 ms of drift
        long n = 1; while (n < (long)(0.0989 * 8 * sr + 0.005 * sr) + 16) n <<= 1; nbMask = n - 1;
        for (auto& b : buf) b.assign((size_t)n, 0.f);
        apCap = (long)(0.31 * 0.0989 * 8 * sr) + 4; for (auto& b : apb) b.assign((size_t)apCap, 0.0);
        long m = 1; while (m < (long)(2.0 * sr) + 4) m <<= 1; preMask = m - 1; for (auto& b : pre) b.assign((size_t)m, 0.0);
        m = 1; while (m < (long)(3.05 * sr) + 4) m <<= 1; tapMask = m - 1; for (auto& b : tap) b.assign((size_t)m, 0.0);
        const long dmax = (long)(0.0137 * 2 * sr) + 4; for (auto& c : dbuf) for (auto& b : c) b.assign((size_t)dmax, 0.0);
        for (auto& c : dbO) for (auto& b : c) b.assign((size_t)dmax, 0.0);
        for (int i = 0; i < N; i++) { hin[0][i] = hb(5, i) / 4.0; hin[1][i] = hb(10, i) / 4.0; hout[i][0] = hb(3, i); hout[i][1] = hb(12, i); }
        cDc = 1 - 2 * kPiS * 20 / sr; cRel = std::exp(-1 / (0.2 * sr)); c10 = 1 - std::exp(-1 / (0.010 * sr)); cGl = 1 - std::exp(-1 / (0.150 * sr));
        nHold = std::max(1.0, 0.050 * sr); nMute = std::max(1.0, 0.010 * sr); preStep = 1 / std::max(1.0, 0.030 * sr);
        design(true);
        reset();
    }
    void reset() {
        for (auto& b : buf) std::fill(b.begin(), b.end(), 0.f);
        for (auto& b : apb) std::fill(b.begin(), b.end(), 0.0);
        for (auto& b : pre) std::fill(b.begin(), b.end(), 0.0);
        for (auto& b : tap) std::fill(b.begin(), b.end(), 0.0);
        for (auto& c : dbuf) for (auto& b : c) std::fill(b.begin(), b.end(), 0.0);
        dX = 1; dPend = false;
        for (int i = 0; i < N; i++) { apz[i] = zl[i] = zh[i] = 0; z1[0][i] = z1[1][i] = z2[0][i] = z2[1][i] = 0; api[i] = 0; ph[i] = 2 * kPiS * frac(i * 0.7548776662); dOff[i] = depth[i] * std::sin(ph[i]); dInc[i] = 0; }
        for (int c = 0; c < 2; c++) { for (int k = 0; k < 4; k++) di[c][k] = 0; dcx[c] = dcy[c] = fb[c] = czl[c] = czh[c] = 0; }
        env = env2 = 0; dCnt = 0; quiet = 0;
    }
    // the playing diffusers become the old chain (their state kept, no copy), the new chain starts empty at the new lengths
    void newDiff(const long nd[2][4]) {
        for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) {
            dbuf[c][k].swap(dbO[c][k]); difO[c][k] = dif[c][k]; diO[c][k] = di[c][k];
            std::fill(dbuf[c][k].begin(), dbuf[c][k].begin() + std::min<long>((long)dbuf[c][k].size(), nd[c][k] + 1), 0.0);
            dif[c][k] = nd[c][k]; di[c][k] = 0;
        }
        dX = 0;
    }
    static double frac(double x) { return x - std::floor(x); }
    double sizeOf() const { return 0.05 * std::pow(160.0, expn / 100); }
    double swellLen() const { return -curve / 100 * 2.0 * clampd2(std::sqrt(sizeOf()), 0.5, 1.5); }
    static double bandTime(double T, double db) { return db <= 0 ? T * std::exp2(db / 6) : T * (1 + 0.5 / 12 * db); }
    static void shelfLo(double V, double fc, double sr, double* o) { const double K = std::tan(kPiS * fc / sr), s = std::sqrt(V), a0 = 1 + K / s; o[0] = (1 + K * s) / a0; o[1] = (K * s - 1) / a0; o[2] = (K / s - 1) / a0; }
    static void shelfHi(double V, double fc, double sr, double* o) { const double K = std::tan(kPiS * fc / sr), s = std::sqrt(V), a0 = 1 / s + K; o[0] = (s + K) / a0; o[1] = (K - s) / a0; o[2] = (K - 1 / s) / a0; }
    static void bell(double V, double f0, double Q, double sr, double* o) {
        const double A = std::sqrt(V), w = 2 * kPiS * f0 / sr, al = std::sin(w) / (2 * Q), a0 = 1 + al / A;
        o[0] = (1 + al * A) / a0; o[1] = -2 * std::cos(w) / a0; o[2] = (1 - al * A) / a0; o[3] = -2 * std::cos(w) / a0; o[4] = (1 - al / A) / a0;
    }
    // the knobs moved: targets of everything (dsp 4.2 to 4.6). snap: jump there (the first block)
    void design(bool snap) {
        size = sizeOf(); const bool nInv = curve < 0;
        T = nInv ? clampd2(0.2 * swellLen(), 0.25, 0.6) : 0.5 * std::pow(120.0, curve / 100) * std::sqrt(size);
        const double lsize = nInv ? std::min(size, 1.0) : size;
        static const double ms[N] = {20.3, 22.9, 25.1, 28.3, 31.9, 35.3, 39.7, 43.1, 48.7, 53.9, 59.3, 66.1, 72.7, 80.9, 89.3, 98.9};
        for (int i = 0; i < N; i++) {
            Lt[i] = ms[i] * 1e-3 * lsize * sr; if (snap) Lc[i] = Lt[i];
            const double h = frac(i * 0.6180339887);
            rate[i] = drate * (0.7 + 0.6 * h);
            depth[i] = std::min((drift / 100) * std::min(0.007 / (2 * kPiS * rate[i]), 0.004) * sr, 0.25 * Lt[i]);
        }
        const double ds = clampd2(std::sqrt(size), 0.5, 2.0);
        static const double dm[2][4] = {{3.1, 5.3, 8.9, 13.7}, {3.7, 5.9, 9.7, 12.1}};
        { long nd[2][4]; bool same = true;
          for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) { nd[c][k] = std::max(1L, std::lround(dm[c][k] * 1e-3 * ds * sr)); if (nd[c][k] != dif[c][k]) same = false; }
          if (snap) { for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) { dif[c][k] = nd[c][k]; if (di[c][k] >= dif[c][k]) di[c][k] = 0; } dX = 1; dPend = false; }
          else if (dX < 1) { for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) difP[c][k] = nd[c][k]; dPend = true; }
          else if (!same) newDiff(nd); }
        const double cv = curve / 100;
        dgT = nInv ? 0.70 : 0.45 + 0.25 * cv;
        if (nInv) {
            const double W = swellLen() * sr; double e2 = 0; int nt[48]; double ng[48];
            for (int j = 1; j <= 48; j++) {
                const long t = std::lround(W * (j - 0.5 + 0.7 * (frac(j * 0.6180339887) - 0.5)) / 48);
                nt[j - 1] = (int)clampd2((double)t, 0, (double)tapMask - 2); const double gg = std::pow(nt[j - 1] / std::max(1.0, W), 2.0); ng[j - 1] = gg; e2 += gg * gg;
            }
            const double nr = 1 / std::sqrt(std::max(e2, 1e-30));
            for (int j = 1; j <= 48; j++) ng[j - 1] *= nr * (j % 2 == 0 ? 1.0 : -1.0);
            bool same = true; for (int j = 0; j < 48; j++) if (nt[j] != tt[j] || ng[j] != tg[j]) { same = false; break; }
            if (snap || invMix <= 0) { for (int j = 0; j < 48; j++) { tt[j] = nt[j]; tg[j] = ng[j]; } tX = 1; tPend = false; }
            else if (tX < 1) { for (int j = 0; j < 48; j++) { ttP[j] = nt[j]; tgP[j] = ng[j]; } tPend = !same; }
            else if (!same) { for (int j = 0; j < 48; j++) { ttO[j] = tt[j]; tgO[j] = tg[j]; tt[j] = nt[j]; tg[j] = ng[j]; } tX = 0; }
            koutT = 0.7;
        } else koutT = 0.5 * std::pow(size * 2.0 / (0.5 * std::pow(120.0, cv)), 0.25);
        invT = nInv ? 1 : 0; inv = nInv;
        const long np = std::lround(clampd2(pdelS, 0, 2) * sr);
        if (snap) { preNew = preOld = (double)np; preX = 1; prePend = -1; dg = dgT; kout = koutT; invMix = invT; }
        else if (preX < 1) prePend = (double)np == preNew ? -1.0 : (double)np;   // AGC 10: mid-crossfade, the newest value waits for its end
        else if ((double)np != preNew) { preOld = preNew; preNew = (double)np; preX = 0; }
        // the colour shelves on the wet output, at half the dB of Low and High
        shelfLo(std::pow(10.0, 0.5 * lo / 20), 350, sr, csh[0]); shelfHi(std::pow(10.0, 0.5 * hi / 20), 2000, sr, csh[1]);
        filters();
        if (snap) lnorm = lnormT;
    }
    // per line: the gain and the four filters, from the current (gliding) lengths (dsp 4.4); the Loop's norm (4.6)
    void filters() {
        double Tlo = bandTime(T, lo), Thi = bandTime(T, hi); Thi = 1 / (1 / Thi + 1 / 10.0);
        double tm = 0, o[5];
        for (int i = 0; i < N; i++) {
            apl[i] = std::min(apCap - 1, std::max(1L, std::lround(0.31 * Lc[i]))); if (api[i] >= apl[i]) api[i] = 0;
            const double tau = (Lc[i] + apl[i]) / sr; tm += tau;
            g[i] = std::pow(10.0, -3 * tau / T);
            shelfLo(std::pow(10.0, -3 * tau * (1 / Tlo - 1 / T)), 350, sr, o); for (int k = 0; k < 3; k++) FL[k][i] = o[k];
            shelfHi(std::pow(10.0, -3 * tau * (1 / Thi - 1 / T)), 2000, sr, o); for (int k = 0; k < 3; k++) FH[k][i] = o[k];
            const double vpk = std::pow(10.0, 3 * tau * 0.5 * (res / 100) / T);
            bell(vpk, 350, 3, sr, o); for (int k = 0; k < 5; k++) B1[k][i] = o[k];
            bell(vpk, 2000, 3, sr, o); for (int k = 0; k < 5; k++) B2[k][i] = o[k];
        }
        const double q = 1 - std::pow(10.0, -6 * (tm / N) / T);
        lnormT = std::sqrt(q / 2) / std::max(1e-6, koutT);
    }
    static void fwht16(double* v) {
        using namespace dsp;
        V2 a[8]; for (int i = 0; i < 8; i++) a[i] = v2(v[2 * i] + v[2 * i + 1], v[2 * i] - v[2 * i + 1]);
        for (int h = 1; h < 8; h *= 2)
            for (int i = 0; i < 8; i += 2 * h)
                for (int j = i; j < i + h; j++) { const V2 x = a[j], y = a[j + h]; a[j] = x + y; a[j + h] = x - y; }
        for (int i = 0; i < 8; i++) st2(v + 2 * i, a[i] * v2(0.25));
    }
    // one sample: x in (two channels), the wet out. loopOn: Loop and Hold only act while Space is up
    void tick(const double* x, double* y, bool live) {
        const double lp = live ? loop / 100 : 0.0; const bool hd = live && hold;
        hg = hd ? std::min(1.0, hg + 1 / nHold) : std::max(0.0, hg - 1 / nHold);
        mg = mute ? std::max(0.0, mg - 1 / nMute) : std::min(1.0, mg + 1 / nMute);
        dg += (dgT - dg) * c10; kout += (koutT - kout) * c10; lnorm += (lnormT - lnorm) * c10;
        if (invMix != invT) { invMix += invT > invMix ? 1 / nMute : -1 / nMute; if (invMix < 0) invMix = 0; if (invMix > 1) invMix = 1; }
        // the Light delay: whole samples; a new value crossfades over 30 ms
        double pxo = 1, pxn = 0;
        if (preX >= 1 && prePend >= 0) { preOld = preNew; preNew = prePend; prePend = -1; preX = 0; }
        if (preX < 1) { preX = std::min(1.0, preX + preStep); pxn = preX; pxo = 1 - preX; } else pxn = 1, pxo = 0;
        if (tX >= 1 && tPend) { for (int j = 0; j < 48; j++) { ttO[j] = tt[j]; tgO[j] = tg[j]; tt[j] = ttP[j]; tg[j] = tgP[j]; } tPend = false; tX = 0; }
        const double tXn = tX; if (tX < 1) tX = std::min(1.0, tX + preStep);
        if (dX >= 1 && dPend) { dPend = false; bool same = true; for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) if (difP[c][k] != dif[c][k]) same = false; if (!same) newDiff(difP); }
        const double dXn = dX; if (dX < 1) dX = std::min(1.0, dX + preStep);
        double d[2];
        for (int c = 0; c < 2; c++) {
            double u = x[c] * mg + lp * fb[c];
            const double h = u - dcx[c] + cDc * dcy[c]; dcx[c] = u; dcy[c] = h; u = h;
            pre[c][pw & preMask] = u;
            double v = pxn * pre[c][(pw - (long)preNew) & preMask];
            if (pxo > 0) v += pxo * pre[c][(pw - (long)preOld) & preMask];
            if (invMix > 0) {
                tap[c][tw & tapMask] = v; double a = 0;
                for (int j = 0; j < 48; j++) a += tg[j] * tap[c][(tw - tt[j]) & tapMask];
                if (tXn < 1) { double ao = 0; for (int j = 0; j < 48; j++) ao += tgO[j] * tap[c][(tw - ttO[j]) & tapMask]; a = tXn * a + (1 - tXn) * ao; }
                v = (1 - invMix) * v + invMix * a;
            } else tap[c][tw & tapMask] = v;
            double vo = v;
            for (int k = 0; k < 4; k++) {
                double* B = dbuf[c][k].data(); const long idx = di[c][k];
                const double dl = B[idx], w = v - dg * dl; v = dg * w + dl; B[idx] = w;
                di[c][k] = idx + 1 < dif[c][k] ? idx + 1 : 0;
            }
            if (dXn < 1) {
                for (int k = 0; k < 4; k++) {
                    double* B = dbO[c][k].data(); const long idx = diO[c][k];
                    const double dl = B[idx], w = vo - dg * dl; vo = dg * w + dl; B[idx] = w;
                    diO[c][k] = idx + 1 < difO[c][k] ? idx + 1 : 0;
                }
                v = dXn * v + (1 - dXn) * vo;
            }
            d[c] = v * (1 - hg);
        }
        pw++; tw++;
        // the line lengths glide (Expanse), the filters follow every 32 samples while they do
        if (gliding) {
            bool mv = false;
            for (int i = 0; i < N; i++) { Lc[i] += (Lt[i] - Lc[i]) * cGl; if (std::fabs(Lt[i] - Lc[i]) > 0.01) mv = true; else Lc[i] = Lt[i]; }
            if (++fCnt >= 32 || !mv) { fCnt = 0; filters(); }
            gliding = mv;
        }
        // Drift: the sine of each line every 16 samples, ramped between (it stands still in Hold)
        if (dCnt-- <= 0) {
            dCnt = 15;
            for (int i = 0; i < N; i++) {
                ph[i] += 2 * kPiS * rate[i] / sr * 16 * (1 - hg); if (ph[i] > 2 * kPiS) ph[i] -= 2 * kPiS;
                dInc[i] = (depth[i] * std::sin(ph[i]) - dOff[i]) / 16;
            }
        }
        // the 16 lines, two at a time: the drifting all-pass read, the all-pass, shelves, bells, gain
        using namespace dsp;
        V2 out = v2(0); const V2 vh = v2(hg), vg = v2(1 - hg), one = v2(1), half = v2(0.5);
        for (int i = 0; i < N; i += 2) {
            const V2 of = ld2(dOff + i) + ld2(dInc + i); st2(dOff + i, of);
            const V2 dd = ld2(Lc + i) + of - v2(0.1); long m0 = (long)dd[0], m1 = (long)dd[1]; m0 -= dd[0] < (double)m0; m1 -= dd[1] < (double)m1;   // rounded down
            const V2 fr = dd - v2((double)m0, (double)m1) + v2(0.1), a = (one - fr) / (one + fr);
            const float *b0 = buf[i].data(), *b1 = buf[i + 1].data();
            V2 r = a * (v2(b0[(wp - m0) & nbMask], b1[(wp - m1) & nbMask]) - ld2(apz + i)) + v2(b0[(wp - m0 - 1) & nbMask], b1[(wp - m1 - 1) & nbMask]);
            st2(apz + i, r);
            double &A0 = apb[i][(size_t)api[i]], &A1 = apb[i + 1][(size_t)api[i + 1]];
            const V2 dl = v2(A0, A1), w = r - half * dl; r = half * w + dl; A0 = w[0]; A1 = w[1];
            for (int j = i; j < i + 2; j++) api[j] = api[j] + 1 < apl[j] ? api[j] + 1 : 0;
            out += ld2(hout[i]) * v2(r[0]); out += ld2(hout[i + 1]) * v2(r[1]);
            V2 t = ld2(FL[0] + i) * r + ld2(zl + i); st2(zl + i, ld2(FL[1] + i) * r - ld2(FL[2] + i) * t);
            V2 u = ld2(FH[0] + i) * t + ld2(zh + i); st2(zh + i, ld2(FH[1] + i) * t - ld2(FH[2] + i) * u);
            t = ld2(B1[0] + i) * u + ld2(z1[0] + i); st2(z1[0] + i, ld2(B1[1] + i) * u - ld2(B1[3] + i) * t + ld2(z1[1] + i)); st2(z1[1] + i, ld2(B1[2] + i) * u - ld2(B1[4] + i) * t);
            u = ld2(B2[0] + i) * t + ld2(z2[0] + i); st2(z2[0] + i, ld2(B2[1] + i) * t - ld2(B2[3] + i) * u + ld2(z2[1] + i)); st2(z2[1] + i, ld2(B2[2] + i) * t - ld2(B2[4] + i) * u);
            st2(s + i, vg * ld2(g + i) * u + vh * r);
        }
        const double o0 = out[0], o1 = out[1];
        fwht16(s);
        for (int i = 0; i < N; i += 2) {
            const F2 q = __builtin_convertvector(ld2(s + i) + ld2(hin[0] + i) * v2(d[0]) + ld2(hin[1] + i) * v2(d[1]), F2);
            buf[i][(size_t)(wp & nbMask)] = q[0]; buf[i + 1][(size_t)(wp & nbMask)] = q[1];
        }
        wp++;
        const double w0 = kout * o0, w1 = kout * o1;
        // the Loop return: one turn's energy x Loop, through a limiter at -6 dB (both channels share the gain)
        const double e = std::max(std::fabs(w0), std::fabs(w1)) * std::max(1.0, lnorm);
        env = std::max(e, env * cRel); const double gr = std::min(1.0, 0.5 / (env + 1e-30));
        fb[0] = w0 * lnorm * gr; fb[1] = w1 * lnorm * gr;
        // the colour shelves, then the safety limiter at 0 dB
        const double ww[2] = {w0, w1};
        for (int c = 0; c < 2; c++) {
            const double t = csh[0][0] * ww[c] + czl[c]; czl[c] = csh[0][1] * ww[c] - csh[0][2] * t;
            y[c] = csh[1][0] * t + czh[c]; czh[c] = csh[1][1] * t - csh[1][2] * y[c];
        }
        env2 = std::max(std::max(std::fabs(y[0]), std::fabs(y[1])), env2 * cRel);
        if (env2 > 1) { const double gl = 1 / env2; y[0] *= gl; y[1] *= gl; }
        // task NB (API-38b): a tail under -120 dB (inaudible) and an input under -160 dB (the Orbit's last trickle) count as quiet
        quiet = (std::fabs(y[0]) + std::fabs(y[1]) < 1e-6 && std::fabs(x[0]) + std::fabs(x[1]) < 1e-8) ? quiet + 1 : 0;
    }
    // the knobs changed (a message arrived)
    void set(double cv, double ex, double pd, double l, double h, double rs, double dr, double drt, double lp, bool ho, bool mu) {
        if (cv == curve && ex == expn && pd == pdelS && l == lo && h == hi && rs == res && dr == drift && drt == drate && lp == loop && ho == hold && mu == mute) return;   // AGC 2
        const bool lenMove = ex != expn || (cv < 0) != (curve < 0) || (cv < 0 && cv != curve);
        curve = cv; expn = ex; pdelS = pd; lo = l; hi = h; res = rs; drift = dr; drate = drt; loop = lp; hold = ho; mute = mu;
        design(false);
        if (lenMove) gliding = true;
    }
};

}  // namespace bh2
}  // namespace al
