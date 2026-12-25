// task KST (Ilja, 19 Dec 2026: "start all 3 of them and also make the later stages for the same device"): Keystone ('kstone'),
// the key-aware spectral reverb, in 421Thalamus.
//
// Written from the page's own processor (kstCore in index.html, block 'task KST', source tools/edits/kst/kst_core.js): the same
// design, line for line, not bit for bit (streamline N1: std::exp / std::cos against the browser's Math). Change both.
//   in -> pre-delay (0-250 ms) -> early taps (8, unmasked, no latency) ............................................. -> wet
//                              -> low cut -> 4 diffusers -> 8-line feedback delay network (Hadamard, damped, RT60 = Decay)
//      -> STFT 4096 (8192 above 60 kHz), 4x overlap, both channels in one complex FFT:
//         KEY MASK each bin: kept near a note of the pitch classes in force (Width cents, at least one bin; fades over another
//         half Width), the rest turned down by Strength; no mask where a semitone is narrower than two bins (the lows).
//         Pitch classes: song key / own scale ('kp', 12 bits from the page), the chord lane or a MIDI track's notes ('tl',
//         [beat, bits] pairs from the page, looked up at the song's beat), or Listen (what rings, ~2.5 s memory). Hold notes
//         keeps the last chord in gaps (Listen: stops listening).
//         Side 'out' (25 Dec 2026): the notes of the key are taken out of the tail instead: the mask turned round, and below 400 Hz
//         the notches of key_out.h after the frames are laid together. What is left is brought up to the loudness the whole tail
//         had, 12 dB at the most: a sound in key left a tail 20 dB under itself, and nobody heard it (Ilja, 25 Dec 2026).
//         FREEZE holds the spectrum heard when it was pressed (before the mask: a new chord recolours it), phases turning.
//         SHIMMER: the kept bins an octave up (twice the frequency and phase), mono, fed back into the network.
//      -> wet tail, N frames late (the late part of the reverb; the dry sound is not delayed)                            -> wet
//   wet: ducked under the dry signal (Duck), soft limited; out = dry + Mix x (wet - dry).
// Display report (drRead, one per hop like the web worklet's posts): [kept pitch-class bits, input peak, output peak, freeze
// amount, kept level per octave band (4) and note (12), turned-down level per note (12)] = 64 numbers.
// Real-time rules: buffers made once in the constructor, settings read only when a message arrived (pv), no allocation, lock or
// system call in process(). Silent input with a finished tail: zeros, no work.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "../../dsp/al_fft.h"
#include "device.h"
#include "key_out.h"

namespace al {
namespace kst {

constexpr double TAU = 6.283185307179586, LN10 = 2.302585092994046, HAD = 0.35355339059327373;
static const double LMS[8] = {37.1, 41.9, 47.3, 53.9, 61.1, 67.7, 73.9, 83.3}, APMS[4] = {4.7, 3.6, 12.7, 9.3},
                    ERMS[8] = {7.3, 11.9, 17.1, 23.3, 29.9, 37.7, 46.1, 57.3}, ERG[8] = {0.62, -0.55, 0.5, -0.44, 0.39, -0.33, 0.28, -0.22};
inline double cl(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
inline double sclip(double v) { const double a = std::fabs(v); if (a <= 0.8) return v; const double s = 0.8 + 0.2 * std::tanh((a - 0.8) / 0.2); return v < 0 ? -s : s; }

inline bool flag(const Params& p, const char* k) { const JValue& x = p.at(k); return (x.t == JValue::Bool && x.b) || (x.t == JValue::String && x.s == "true") || (x.t == JValue::Number && x.n == 1); }
inline double numv(const Params& p, const char* k, double d) { const double v = p.num(k); return std::isfinite(v) ? v : d; }

struct Keystone : Processor {
    RenderContext& ctx; double sr; int N, H, K;
    dsp::ComplexFft<double> T;
    std::vector<double> win, bL, bR, yL, yR, yF, re, im, fr, fi, G, A, F, ph, d1, mw, lf, dl, ap, pL, pR, tl;
    std::vector<int> p1, p2, bd;
    double len[8] = {0}, lp[8] = {0}, g[8] = {0}, s8[8] = {0}, m8[8] = {0};
    int apn[4] = {0}, apw[4] = {0}, apo[4] = {0}, er[8] = {0};
    double erS[8] = {0}, pds = 0, eS = 0, pA = 0;
    double w[12] = {0}, C[12] = {0}, ce[12] = {0}, rep[64] = {0}, ke[48] = {0}, cu[12] = {0};
    int pos = 0, hc = 0, dm = 0, dw = 0, pn = 0, pw = 0, tn = 0, ti = 0, last = -1, preI = 0, src = 0, kp = 2741;
    uint32_t seed = 0x2545f491u, rs = 0;
    double fzE = 0, hs = 0, env = 0, eA = 0, eR = 0, mixS = 0, dgS = 1, sm = 0, fzA = 0, mi = 0, mo = 0, q = 0;
    double size = 0.55, rt = 4, dA = 0, hA = 0, early = 0.25, str = 0.8, wd = 30, shim = 0, duck = 0, mix = 0.35;
    bool out = false; double tail0 = 0, tail1 = 0, lift = 1, liftTo = 1, liftStep = 0; KeyOut ko; std::vector<double> kx;
    bool fz = false, hold = false, fzOn = false, zz = true, first = true;
    int lastPv = -1;
    explicit Keystone(RenderContext& c) : ctx(c), sr(c.sampleRate) {
        N = sr > 60000 ? 8192 : 4096; H = N >> 2; K = (N >> 1) + 1; T.init(N);
        win.assign(N, 0); for (int i = 0; i < N; i++) win[i] = 0.5 - 0.5 * std::cos(TAU * i / N);
        bL.assign(N, 0); bR.assign(N, 0); yL.assign(N, 0); yR.assign(N, 0); yF.assign(N, 0); re.assign(N, 0); im.assign(N, 0); fr.assign(N, 0); fi.assign(N, 0);
        G.assign(K, 1); A.assign(2 * K, 0); F.assign(2 * K, 0); ph.assign(2 * K, 0);
        p1.assign(K, 0); p2.assign(K, 0); d1.assign(K, 0); mw.assign(K, 0); lf.assign(K, 0); bd.assign(K, 0);
        const double bin = sr / N;
        for (int k = 0; k < K; k++) { const double f = k * bin;
            if (k < 1 || f < 30) { p1[k] = 0; p2[k] = 0; d1[k] = 0; mw[k] = 0; lf[k] = 0; bd[k] = -1; continue; }
            const double m = 69 + 12 * std::log2(f / 440), r = std::round(m); const int ri = (int)r;
            p1[k] = ((ri % 12) + 12) % 12; p2[k] = ((((m > r) ? ri + 1 : ri - 1) % 12) + 12) % 12; d1[k] = (m > r ? m - r : r - m) * 100;
            mw[k] = 1200 * std::log2((f + bin) / f); lf[k] = cl(f * 0.0594630943592953 / bin - 1, 0, 1);
            bd[k] = (f < 100 || f > 8000) ? -1 : f < 261.6255653005986 ? 0 : f < 523.2511306011972 ? 1 : f < 1046.5022612023945 ? 2 : 3; }
        dm = (int)std::ceil(0.16 * sr) + 4; dl.assign((size_t)8 * dm, 0);
        int ao = 0; for (int i = 0; i < 4; i++) { const int n = std::max(2, (int)std::lround(APMS[i] * 0.001 * sr)); apn[i] = n; apo[i] = ao; ao += n; } ap.assign(ao, 0);
        pn = (int)std::ceil(0.42 * sr) + 4; pL.assign(pn, 0); pR.assign(pn, 0); tl.assign(2048, 0); kx.assign((size_t)2 * H, 0); ko.init(sr);
        pA = 1 - std::exp(-1 / (0.05 * sr)); eA = 1 - std::exp(-1 / (0.005 * sr)); eR = 1 - std::exp(-1 / (0.3 * sr)); sm = 1 - std::exp(-1 / (0.02 * sr));
    }
    void apply() {
        size = cl(numv(p, "size", 55), 0, 100) / 100; rt = cl(numv(p, "decay", 4), 0.3, 60); preI = (int)std::lround(cl(numv(p, "pdly", 20), 0, 250) * 0.001 * sr);
        dA = 1 - std::exp(-TAU * std::min(cl(numv(p, "damp", 7000), 500, 20000), sr * 0.45) / sr); hA = 1 - std::exp(-TAU * cl(numv(p, "lo", 120), 10, 2000) / sr);
        early = cl(numv(p, "early", 25), 0, 100) / 100; str = cl(numv(p, "strength", 80), 0, 100) / 100; wd = cl(numv(p, "width", 30), 5, 100); shim = cl(numv(p, "shimmer", 0), 0, 100) / 100;
        duck = cl(numv(p, "duck", 0), 0, 100) / 100; mix = cl(numv(p, "mix", 35), 0, 100) / 100;
        { const JValue& o = p.at("side"); out = o.t == JValue::String && o.s == "out"; } if (first || ko.idle) ko.width(std::min(wd, 45.0));
        fz = flag(p, "freeze"); hold = flag(p, "hold");
        const JValue& sv = p.at("src"); const std::string s = sv.t == JValue::String ? sv.s : std::string("song");
        src = s == "chords" ? 2 : s == "track" ? 3 : s == "learn" ? 4 : s == "scale" ? 1 : 0; kp = ((int)numv(p, "kp", 2741)) & 4095;
        const JValue& tv = p.at("tl"); tn = 0;
        if (tv.t == JValue::Array && tv.a.size() >= 2) { const int n = (int)std::min<size_t>(1024, tv.a.size() >> 1);
            for (int i = 0; i < n; i++) { const double b = Params::toNumber(tv.a[2 * i]), m = Params::toNumber(tv.a[2 * i + 1]); tl[2 * i] = std::isfinite(b) ? b : 0; tl[2 * i + 1] = std::isfinite(m) ? m : 0; } tn = n; }
        ti = 0;
        for (int j = 0; j < 8; j++) er[j] = (int)std::lround(ERMS[j] * 0.001 * sr * (0.4 + 0.9 * size));
        if (first) { first = false; mixS = mix; pds = preI; eS = early; for (int j = 0; j < 8; j++) erS[j] = er[j]; for (int i = 0; i < 8; i++) len[i] = LMS[i] * 0.001 * sr * (0.25 + 1.5 * size); }
    }
    void ready() override { apply(); lastPv = pv; }
    void weights(double b, bool on) {
        int m = -1;
        if (src == 4) { double mx = 0; for (int i = 0; i < 12; i++) if (C[i] > mx) mx = C[i];
            if (mx > 1e-12) { for (int i = 0; i < 12; i++) w[i] = cl((C[i] / mx - 0.2) / 0.3, 0, 1); return; } m = 4095; }
        else if (src >= 2) { int c = 0;
            if (on && tn > 0) { int i = ti; if (i >= tn) i = tn - 1; while (i + 1 < tn && b >= tl[2 * i + 2]) i++; while (i > 0 && b < tl[2 * i]) i--; ti = i; if (b >= tl[2 * i]) c = (int)tl[2 * i + 1]; }
            if (c > 0) { m = c; last = c; } else m = hold && last > 0 ? last : kp; }
        else m = kp;
        if (m == 0) m = 4095; for (int i = 0; i < 12; i++) w[i] = (m >> i) & 1;
    }
    double rnd() { seed = seed * 1664525u + 1013904223u; return seed / 4294967296.0; }
    void hop(double b, bool on) {
        for (int j = 0; j < N; j++) { const int k = (pos + j) % N; re[j] = bL[k] * win[j]; im[j] = bR[k] * win[j]; }
        T.run(re.data(), im.data(), false);
        if (src == 4 && !hold) { std::memset(ce, 0, sizeof ce); double tot = 0;
            for (int k = 1; k < K - 1; k++) { if (bd[k] < 0) continue; const double a = re[k], bb = im[k], c = re[N - k], d = im[N - k], xr = 0.5 * (a + c), xi = 0.5 * (bb - d), zr = 0.5 * (bb + d), zi = 0.5 * (c - a), e = (xr * xr + xi * xi + zr * zr + zi * zi) * lf[k]; ce[p1[k]] += e; tot += e; }
            const double ld = std::exp(-H / (sr * 2.5)); if (tot > 1e-12) for (int i = 0; i < 12; i++) C[i] = C[i] * ld + (ce[i] / tot) * (1 - ld); }
        weights(b, on);
        if (fz && !fzOn) { for (int k = 0; k < 2 * K; k++) { F[k] = A[k]; ph[k] = TAU * rnd(); } fzE = 0; for (int k = 0; k < 2 * K; k++) fzE += F[k]; }
        else if (fz && fzE < 1e-6) { fzE = 0; for (int k = 0; k < 2 * K; k++) { F[k] = A[k]; fzE += F[k]; } }   // pressed while nothing rang: holds the first sound
        fzOn = fz;
        fzA += ((fz ? 1 : 0) - fzA) * 0.25; if (!fz && fzA < 1e-3) fzA = 0; const double fa = fzA; const bool sh = shim > 0;
        std::memset(ke, 0, sizeof ke); std::memset(cu, 0, sizeof cu); if (sh) { std::fill(fr.begin(), fr.end(), 0.0); std::fill(fi.begin(), fi.end(), 0.0); }
        double all = 0, left = 0; for (int k = 0; k < K; k++) { const int k2 = (N - k) & (N - 1); const double a = re[k], bb = im[k], c = re[k2], d = im[k2];
            double xr = 0.5 * (a + c), xi = 0.5 * (bb - d), zr = 0.5 * (bb + d), zi = 0.5 * (c - a); if (k == 0 || k == K - 1) { xi = 0; zi = 0; }
            double t = 1;
            if (lf[k] > 0) { const double W = wd > mw[k] ? wd : mw[k], V = W * 0.5 > 15 ? W * 0.5 : 15, e1 = d1[k], e2 = 100 - e1,
                    f1 = e1 <= W ? 1 : e1 >= W + V ? 0 : 1 - (e1 - W) / V, f2 = e2 <= W ? 1 : e2 >= W + V ? 0 : 1 - (e2 - W) / V,
                    k1 = w[p1[k]] * f1, k2b = w[p2[k]] * f2, kq = k1 > k2b ? k1 : k2b; t = 1 - str * lf[k] * (out ? kq : 1 - kq); }
            G[k] += 0.35 * (t - G[k]); const double gk = G[k];
            const double mL = std::sqrt(xr * xr + xi * xi), mR = std::sqrt(zr * zr + zi * zi); A[k] = 0.75 * A[k] + 0.25 * mL; A[K + k] = 0.75 * A[K + k] + 0.25 * mR;
            if (bd[k] >= 0) { cu[p1[k]] += (mL * mL + mR * mR) * (1 - gk * gk); ke[bd[k] * 12 + p1[k]] += (mL * mL + mR * mR) * gk * gk; }
            if (out) { const double e = (mL * mL + mR * mR) * k / (k + 200.0 * N / sr); all += e; left += e * gk * gk; }
            xr *= gk; xi *= gk; zr *= gk; zi *= gk;
            if (fa > 0) { const double s1 = 0.6 * (rnd() - 0.5), s2 = 0.6 * (rnd() - 0.5); ph[k] += 1.5707963267948966 * k + s1; ph[K + k] += 1.5707963267948966 * k + s2;
                if (ph[k] > 1e4) ph[k] -= TAU * std::floor(ph[k] / TAU); if (ph[K + k] > 1e4) ph[K + k] -= TAU * std::floor(ph[K + k] / TAU);
                const double aL = fa * F[k] * gk, aR = fa * F[K + k] * gk; xr += aL * std::cos(ph[k]); xi += aL * std::sin(ph[k]); zr += aR * std::cos(ph[K + k]); zi += aR * std::sin(ph[K + k]); }
            if (sh && k > 0 && 2 * k < K - 1) { double sr2 = 0, si2 = 0; const double l2 = xr * xr + xi * xi, r2 = zr * zr + zi * zi;
                if (l2 > 1e-24) { const double r = std::sqrt(l2); sr2 += (xr * xr - xi * xi) / r; si2 += 2 * xr * xi / r; }
                if (r2 > 1e-24) { const double r = std::sqrt(r2); sr2 += (zr * zr - zi * zi) / r; si2 += 2 * zr * zi / r; }
                fr[2 * k] = 0.5 * sr2; fi[2 * k] = 0.5 * si2; fr[N - 2 * k] = 0.5 * sr2; fi[N - 2 * k] = -0.5 * si2; }
            if (k == 0 || k == K - 1) { re[k] = xr; im[k] = zr; } else { re[k] = xr - zi; im[k] = xi + zr; re[N - k] = xr + zi; im[N - k] = zr - xi; } }
        T.run(re.data(), im.data(), true); const double sc = 1.0 / 1.5;
        for (int j = 0; j < N; j++) { const int k = (pos + j) % N; const double ww = win[j] * sc; yL[k] += re[j] * ww; yR[k] += im[j] * ww; }
        if (sh) { T.run(fr.data(), fi.data(), true); for (int j = 0; j < N; j++) { const int k = (pos + j) % N; yF[k] += fr[j] * win[j] * sc; } }
        // what is complete now: the next H samples
        if (out || !ko.idle) {
            double want[12]; for (int i = 0; i < 12; i++) want[i] = out ? str * w[i] : 0;
            for (int j = 0; j < H; j++) { const int k = (pos + j) % N; kx[(size_t)j * 2] = yL[k]; kx[(size_t)j * 2 + 1] = yR[k]; }
            ko.run(kx.data(), H, want, std::min(wd, 45.0));
            for (int j = 0; j < H; j++) { const int k = (pos + j) % N; yL[k] = kx[(size_t)j * 2]; yR[k] = kx[(size_t)j * 2 + 1]; }
            for (int i = 0; i < 12; i++) { const double rest = 1 - want[i], gone = ko.gone[i] * 0.75 * (N / 2.0) * (N / 2.0); cu[i] += gone; left -= 0.5 * gone; ke[i] *= rest * rest; }
        }
        if (out) { const double a = 1 - std::exp(-H / (0.35 * sr)); tail0 += (all - tail0) * a; tail1 += (std::max(left, 0.0) - tail1) * a; liftTo = tail0 > 1e-9 ? cl(std::sqrt(tail0 / (tail1 + 1e-12)), 1, 4) : liftTo; liftTo = lift + (liftTo - lift) * 0.2; }
        else { tail0 = tail1 = 0; liftTo = 1; }
        liftStep = (liftTo - lift) / H;
        const double nz = 2.0 / N; int mb = 0; for (int i = 0; i < 12; i++) if (w[i] > 0.5) mb |= 1 << i;
        rep[0] = mb; rep[1] = mi; rep[2] = mo; rep[3] = fa;
        for (int i = 0; i < 48; i++) rep[4 + i] = std::sqrt(ke[i]) * nz; for (int i = 0; i < 12; i++) rep[52 + i] = std::sqrt(cu[i]) * nz;
        mi = 0; mo = 0; rs++;
    }
    void block(const float* inL, const float* inR, float* oL, float* oR, int n, double beat, double bps, bool on) {
        float pk = 0; for (int i = 0; i < n; i++) { const float a = std::fabs(inL[i]), b = std::fabs(inR[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
        if (pk == 0 && !fz && fzA == 0 && q > N + preI + dm) {
            if (!zz) { zz = true; for (auto* v : {&bL, &bR, &yL, &yR, &yF, &dl, &ap, &pL, &pR}) std::fill(v->begin(), v->end(), 0.0);
                std::memset(lp, 0, sizeof lp); hs = 0; env = 0; ko.clear(); std::fill(A.begin(), A.end(), 0.0); }
            for (int i = 0; i < n; i++) { oL[i] = 0; oR[i] = 0; } mixS = mix; pds = preI; eS = early; for (int j = 0; j < 8; j++) erS[j] = er[j]; return; }
        zz = false;
        const double sz = 0.25 + 1.5 * size, bs = 1 - std::exp(-n / (0.08 * sr));
        for (int i = 0; i < 8; i++) { len[i] += (LMS[i] * 0.001 * sr * sz - len[i]) * bs; g[i] = std::exp(-3 * LN10 * len[i] / (sr * rt)); }
        const double g0 = g[0], inG = 0.6 * std::sqrt(std::sqrt(1 - g0 * g0)), fbG = shim * 0.5;
        double* D = dl.data();
        for (int i = 0; i < n; i++) { const double xl = inL[i], xr = inR[i], ax = std::fabs(xl), ay = std::fabs(xr), a = ax > ay ? ax : ay; env += (a > env ? eA : eR) * (a - env);
            // pre-delay and early taps glide (50 ms) to new times: no click when Pre-delay or Size moves
            pL[pw] = xl; pR[pw] = xr; pds += pA * (preI - pds); eS += sm * (early - eS); double rp = pw - pds; if (rp < 0) rp += pn;
            const int i0 = (int)rp; const double f0 = rp - i0; const int i1 = i0 + 1 >= pn ? 0 : i0 + 1;
            double eL = 0, eRr = 0;
            if (eS > 1e-6) for (int j = 0; j < 8; j++) { erS[j] += pA * (er[j] - erS[j]); double qq = rp - erS[j]; if (qq < 0) qq += pn;
                    const int k0 = (int)qq; const double fk = qq - k0; const int k1 = k0 + 1 >= pn ? 0 : k0 + 1; const double vL = pL[k0] + (pL[k1] - pL[k0]) * fk, vR = pR[k0] + (pR[k1] - pR[k0]) * fk;
                    if (j & 1) { eL += ERG[j] * vR; eRr += ERG[j] * vL; } else { eL += ERG[j] * vL; eRr += ERG[j] * vR; } }
            else for (int j = 0; j < 8; j++) erS[j] = er[j];
            const double mono = 0.5 * ((pL[i0] + (pL[i1] - pL[i0]) * f0) + (pR[i0] + (pR[i1] - pR[i0]) * f0)); hs += hA * (mono - hs); double u = mono - hs;
            const double fb = yF[pos]; yF[pos] = 0; if (fbG > 0) u += fbG * std::tanh(fb);
            for (int j = 0; j < 4; j++) { const int o = apo[j], ww = apw[j]; const double d = ap[o + ww], y = d - 0.6 * u; ap[o + ww] = u + 0.6 * y; u = y; apw[j] = ww + 1 >= apn[j] ? 0 : ww + 1; }
            for (int j = 0; j < 8; j++) { double rp = dw - len[j]; while (rp < 0) rp += dm; const int r0 = (int)rp; const double frc = rp - r0; const int r1 = r0 + 1 >= dm ? 0 : r0 + 1; const size_t b = (size_t)j * dm;
                s8[j] = D[b + r0] + (D[b + r1] - D[b + r0]) * frc; }
            const double* s = s8;
            const double a0 = s[0] + s[1], a1 = s[0] - s[1], a2 = s[2] + s[3], a3 = s[2] - s[3], a4 = s[4] + s[5], a5 = s[4] - s[5], a6 = s[6] + s[7], a7 = s[6] - s[7],
                b0 = a0 + a2, b2 = a0 - a2, b1 = a1 + a3, b3 = a1 - a3, b4 = a4 + a6, b6 = a4 - a6, b5 = a5 + a7, b7 = a5 - a7;
            m8[0] = (b0 + b4) * HAD; m8[1] = (b1 + b5) * HAD; m8[2] = (b2 + b6) * HAD; m8[3] = (b3 + b7) * HAD; m8[4] = (b0 - b4) * HAD; m8[5] = (b1 - b5) * HAD; m8[6] = (b2 - b6) * HAD; m8[7] = (b3 - b7) * HAD;
            for (int j = 0; j < 8; j++) { lp[j] += dA * (m8[j] - lp[j]); D[(size_t)j * dm + dw] = ((j & 1) ? -u : u) * inG + g[j] * lp[j]; }
            dw = dw + 1 >= dm ? 0 : dw + 1; pw = pw + 1 >= pn ? 0 : pw + 1;
            const double tL = 0.5 * (s[0] + s[2] + s[4] + s[6]), tR = 0.5 * (s[1] + s[3] + s[5] + s[7]);
            const int P = pos; bL[P] = tL; bR[P] = tR; const double yl = yL[P], yr = yR[P]; yL[P] = 0; yR[P] = 0; pos = P + 1 >= N ? 0 : P + 1;
            if (++hc >= H) { hc = 0; hop(beat + (i + N * 0.5) * bps, on); }
            const double dg = 1 / (1 + duck * 12 * env); dgS += sm * (dg - dgS); mixS += sm * (mix - mixS);
            if (lift != liftTo) lift = std::fabs(liftTo - lift) <= std::fabs(liftStep) ? liftTo : lift + liftStep;
            const double wl = sclip((yl * lift + eS * eL) * dgS), wr = sclip((yr * lift + eS * eRr) * dgS), l = xl + mixS * (wl - xl), r = xr + mixS * (wr - xr);
            oL[i] = (float)l; oR[i] = (float)r; const double ol = std::fabs(l), orr = std::fabs(r); if (ol > mo) mo = ol; if (orr > mo) mo = orr;
            const double lv = std::fabs(tL) + std::fabs(yl) + std::fabs(eL) + a; q = lv > 1e-7 ? 0 : q + 1; }
        for (double& v : lp) if (v < 1e-30 && v > -1e-30) v = 0; if (hs < 1e-30 && hs > -1e-30) hs = 0;
        if (env < 1e-30) env = 0; if (q > 1e9) q = 1e9; if (pk > mi) mi = pk;
    }
    void process(const float* L, const float* R0, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        const float* Rr = (monoIn || !R0) ? L : R0;
        const double bpm = double(ctx.bpm) > 1 ? double(ctx.bpm) : 120, bps = bpm / (60.0 * sr), beat = double(ctx.beat0) + double(ctx.currentFrame) * bps;
        block(L, Rr, oL, oR, n, beat, bps, RenderContext::rolling());
        monoOut = false;
    }
    int drRead(float* o, uint32_t& seq) const override { seq = rs; for (int i = 0; i < 64; i++) o[i] = (float)rep[i]; return 64; }
    bool runsOnSilence() const override { return true; }   // the tail (and Freeze) rings on after the input stops
    double tailSleepSec() const override { return (fz || fzA > 0) ? 0 : std::max(3.0, rt * 1.3 + preI / sr + 2.0 * N / sr + 0.5); }
    void flushTiny() override {}
};

}  // namespace kst
}  // namespace al
