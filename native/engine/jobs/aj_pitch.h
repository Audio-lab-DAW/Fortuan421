// task CPP stage 4 (Ilja, 20 Dec 2026: "translate it to C++ and implement it seamlessly"): the Pitch Editor and Audio to MIDI's
// maths in 421Thalamus, ports of index.html operation for operation, so the answers are the page's to the bit:
//   a2m    = a2mCore(x,sr)          the pitch line (YIN), level, aperiodicity, flux, note salience (chords), bands, flatness, envelope
//   cpe    = cpeWRender(chs,sr,o)   the Pitch Editor's render (pitch-synchronous overlap-add around the edited notes), with cpeWOff
// JavaScript numbers are doubles and Float32Array stores round to float; Math.* is al::js; Math.hypot is V8's (Kahan sum).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../core/jsmath.h"
#include "aj_listen.h"

namespace al {
namespace aj {

// V8's Math.hypot(a, b): the largest absolute value, then a Kahan sum of the squares scaled by it
inline double hypot2(double a, double b) {
    if (std::isinf(a) || std::isinf(b)) return INFINITY;
    if (std::isnan(a) || std::isnan(b)) return NAN;
    const double x = std::fabs(a), y = std::fabs(b); double mx = 0; if (x > mx) mx = x; if (y > mx) mx = y;
    if (mx == 0) return 0;
    double sum = 0, comp = 0;
    for (double v : {x, y}) { const double n = v / mx, s = n * n - comp, p = sum + s; comp = (p - sum) - s; sum = p; }
    return std::sqrt(sum) * mx;
}
// x[i]||0: out of range, NaN and -0 all give +0
inline double n0(double v) { return v == 0 || std::isnan(v) ? 0 : v; }   // +v||0
inline double or0(const float* x, size_t n, size_t i) { if (i >= n) return 0; const double v = x[i]; return v == 0 || std::isnan(v) ? 0 : v; }

struct A2m { int F = 0, H = 256, W = 2048, NB = 61, EH = 128; std::vector<float> rms, f0, ap, flux, sal, band, flat, env; };
inline A2m a2m(const float* x, size_t N, double sr) {
    A2m r; const int W = 2048, H = 256, NB = 61, EH = 128;
    const int F = (int)js::max(1, std::floor(((double)N - W) / H) + 1); r.F = F;
    r.rms.assign(F, 0); r.f0.assign(F, 0); r.ap.assign(F, 0); r.flux.assign(F, 0); r.sal.assign((size_t)F * NB, 0); r.band.assign((size_t)F * 3, 0); r.flat.assign(F, 0);
    r.env.assign((size_t)js::max(1, std::floor((double)N / EH)), 0);
    for (size_t k = 0; k < r.env.size(); k++) { double e = 0; const size_t o = k * EH; for (size_t i = 0; i < 256 && o + i < N; i++) { const double v = x[o + i]; e += v * v; } r.env[k] = (float)std::sqrt(e / 256); }
    std::vector<double> re(W * 2), im(W * 2), re2(W), im2(W); std::vector<float> win(W);
    for (int i = 0; i < W; i++) win[i] = (float)(.5 - .5 * js::cos(2 * js::PI * i / (W - 1)));
    std::vector<float> prev(W / 2, 0.f), mag(W / 2);
    const int tmin = (int)std::floor(sr / 1600), tmax = (int)js::min(W - 2, std::floor(sr / 45)); std::vector<double> dfn((size_t)tmax + 2), sq(W + 1);
    for (int f = 0; f < F; f++) {
        const size_t o = (size_t)f * H; double e = 0;
        for (int i = 0; i < W; i++) { const double v = or0(x, N, o + i); e += v * v; }
        r.rms[f] = (float)(10 * js::log10(e / W + 1e-12));
        std::fill(re.begin(), re.end(), 0.0); std::fill(im.begin(), im.end(), 0.0);
        for (int i = 0; i < W; i++) re[i] = or0(x, N, o + i);
        fftIP(re, im); for (int i = 0; i < W * 2; i++) { re[i] = re[i] * re[i] + im[i] * im[i]; im[i] = 0; } fftIP(re, im);
        double cum = 0, bv = 1; int best = -1; sq[0] = 0;
        for (int i = 0; i < W; i++) { const double v = or0(x, N, o + i); sq[i + 1] = sq[i] + v * v; }
        dfn[0] = 1;
        for (int t = 1; t <= tmax; t++) { const double rt = re[t] / (W * 2), d = (sq[W - t] - sq[0]) + (sq[W] - sq[t]) - 2 * rt; cum += d; dfn[t] = cum > 0 ? d * t / cum : 1; }
        for (int t = tmin; t <= tmax; t++) {
            if (dfn[t] < .25) { while (t + 1 <= tmax && dfn[t + 1] < dfn[t]) t++; best = t; bv = dfn[t]; break; }
            if (dfn[t] < bv) { bv = dfn[t]; best = t; }
        }
        if (best > 0) {
            double tt = best;
            if (best > 1 && best < tmax) { const double a = dfn[best - 1], b = dfn[best], cc = dfn[best + 1], den = a + cc - 2 * b; if (den) tt = best + (a - cc) / (2 * den); }
            r.f0[f] = (float)(sr / tt); r.ap[f] = (float)bv;
        } else { r.f0[f] = 0; r.ap[f] = 1; }
        for (int i = 0; i < W; i++) { re2[i] = or0(x, N, o + i) * (double)win[i]; im2[i] = 0; }
        fftIP(re2, im2);
        double fl = 0, b0 = 0, b1 = 0, b2 = 0; mag[0] = 0;
        for (int k = 1; k < W / 2; k++) {
            const double m = hypot2(re2[k], im2[k]); mag[k] = (float)m; const double d = m - (double)prev[k]; if (d > 0) fl += d;
            const double hz = k * sr / W; if (hz < 150) b0 += m * m; else if (hz < 3000) b1 += m * m; else b2 += m * m;
        }
        prev = mag;
        { double gs = 0, as = 0; int cn = 0; for (int k = 6; k < W * .3; k++) { const double v = (double)mag[k] + 1e-9; gs += js::log(v); as += v; cn++; } r.flat[f] = (float)(js::exp(gs / cn) / (as / cn)); }
        r.flux[f] = (float)fl; r.band[(size_t)f * 3] = (float)b0; r.band[(size_t)f * 3 + 1] = (float)b1; r.band[(size_t)f * 3 + 2] = (float)b2;
        for (int q = 0; q < NB; q++) {
            const int p = 36 + q; const double hz = 440 * js::pow(2, (p - 69) / 12.0); double v = 0;
            for (int h = 1; h <= 5; h++) { const double k = hz * h * W / sr; if (k >= W / 2 - 1) break; const double k0 = std::floor(k), fr = k - k0; v += ((1 - fr) * (double)mag[(size_t)k0] + fr * (double)mag[(size_t)k0 + 1]) / h; }
            r.sal[(size_t)f * NB + q] = (float)v;
        }
    }
    double fm = 0; for (float v : r.flux) fm = js::max(fm, (double)v);
    const double dv = fm != 0 && !std::isnan(fm) ? fm : 1;
    for (int f = 0; f < F; f++) r.flux[f] = (float)((double)r.flux[f] / dv);
    return r;
}

// ---- the Pitch Editor's render ----
struct CpeNote { double a, b, p, d, dr, vb, fm, g; bool hasPl = false; std::vector<double> pl; };   // pl: NaN = null
inline void cpeOff(const std::vector<float>& cv, long fa, long fb, double R, const CpeNote& n, std::vector<float>& out) {
    const double vb = n.vb, dr = n0(n.dr), d = n0(n.d); const bool P = n.hasPl && n.pl.size() > 1; const double nP = P ? (double)n.pl.size() - 1 : 0, sp = js::max(1, (double)(fb - fa));
    for (long f = fa; f <= fb; f++) {
        const double v = cv[f]; if (std::isnan(v)) { out[f - fa] = NAN; continue; }
        if (P) {
            const double u = (double)(f - fa) / sp * nP, i = js::min(nP, std::floor(u)), w = u - i, a = n.pl[(size_t)i], b = n.pl[(size_t)js::min(nP, i + 1)];
            double q = NAN; bool has = true;
            if (!std::isnan(a) && !std::isnan(b)) q = a + (b - a) * w; else if (!std::isnan(a) && w < .5) q = a; else if (!std::isnan(b) && w >= .5) q = b; else has = false;
            if (has) { out[f - fa] = (float)(n.p + d + q - v); continue; }
        }
        double s = 0; int k = 0;
        for (long j = (long)js::max((double)fa, f - R), J = (long)js::min((double)fb, f + R); j <= J; j++) { const double u = cv[j]; if (!std::isnan(u)) { s += u; k++; } }
        const double sl = s / k; out[f - fa] = (float)(n.p + d + (1 - dr) * (sl - n.p) + vb * (v - sl) - v);
    }
}
// chs changed in place. cv: the curve with the shift; tm: [source, output] anchors (empty = none)
inline void cpeRender(std::vector<std::vector<float>>& chs, double sr, const std::vector<float>& cv, double hop, double o0, const std::vector<CpeNote>& notes, const std::vector<std::pair<double, double>>& tm) {
    const double N = (double)chs[0].size(); const int C = (int)chs.size(); const long F = (long)cv.size(); const double R = js::max(1, js::round(.075 * sr / hop));
    std::vector<float> off(F, 0.f), fq(F, 0.f), gd(F, 0.f), tmp(F, 0.f);
    struct Bx { double a, b; int tw; }; std::vector<Bx> B;
    for (const CpeNote& n : notes) {
        const long fa = (long)js::max(0, std::ceil((n.a - o0) / hop)), fb = (long)js::min((double)(F - 1), std::floor((n.b - o0) / hop)); if (fb < fa) continue;
        std::vector<float> tg((size_t)(fb - fa + 1)); cpeOff(cv, fa, fb, R, n, tg);
        for (long f = fa; f <= fb; f++) { const double t = tg[f - fa]; off[f] = (float)(!std::isnan(t) ? t : n0(n.d)); fq[f] = (float)n0(n.fm); gd[f] = (float)n0(n.g); }
        B.push_back({js::max(0, std::floor(n.a - .06 * sr)), js::min(N, std::ceil(n.b + .06 * sr)), 0});
    }
    const long r2 = (long)js::max(1, js::round(.012 * sr / hop));
    for (std::vector<float>* A : {&off, &fq, &gd}) {
        tmp = *A;
        for (long f = 0; f < F; f++) { double a = 0; int k = 0; for (long j = std::max(0L, f - r2), J = std::min(F - 1, f + r2); j <= J; j++) { a += tmp[j]; k++; } (*A)[f] = (float)(a / k); }
    }
    std::vector<double> TD, TS;
    if (tm.size() > 2) {
        for (const auto& q : tm) { TS.push_back(q.first); TD.push_back(q.second); }
        for (size_t a = 1; a + 1 < TD.size(); a++) {
            if (std::fabs(TS[a] - TD[a]) <= .5) continue;
            size_t b = a; while (b + 2 < TD.size() && std::fabs(TS[b + 1] - TD[b + 1]) > .5) b++;
            B.push_back({js::max(0, std::floor(TS[a - 1] - .02 * sr)), js::min(N, std::ceil(TS[b + 1] + .02 * sr)), 1}); a = b;
        }
    }
    auto srcOf = [&](double y, size_t& j) {
        while (j + 2 < TD.size() && y >= TD[j + 1]) j++;
        while (j > 0 && y < TD[j]) j--;
        const double d = TD[j + 1] - TD[j]; return TS[j] + (d > 0 ? (y - TD[j]) * (TS[j + 1] - TS[j]) / d : 0);
    };
    std::stable_sort(B.begin(), B.end(), [](const Bx& p, const Bx& q) { return p.a < q.a; });
    std::vector<Bx> M;
    for (const Bx& b : B) { if (!M.empty() && b.a <= M.back().b + .1 * sr) { M.back().b = js::max(M.back().b, b.b); M.back().tw = M.back().tw || b.tw; } else M.push_back(b); }
    auto at = [&](const std::vector<float>& A, double s) -> double {
        const double fr = (s - o0) / hop; if (fr <= 0) return A[0]; if (fr >= F - 1) return A[F - 1];
        const double k = std::floor(fr), u = fr - k; const size_t K = (size_t)k; return (double)A[K] + ((double)A[K + 1] - (double)A[K]) * u;
    };
    auto cvAt = [&](double s) -> double {
        const double fr = (s - o0) / hop; const double k = js::max(0, js::min((double)(F - 1), std::floor(fr)));
        const double a = cv[(size_t)k], b = cv[(size_t)js::min((double)(F - 1), k + 1)], u = js::max(0, js::min(1, fr - k));
        if (!std::isnan(a) && !std::isnan(b)) return a + (b - a) * u; return !std::isnan(a) ? a : b;
    };
    const int hstep = js::toInt32(hop) >> 1;
    for (const Bx& bx : M) {
        const double b0 = bx.a, b1 = bx.b; const bool tw = bx.tw != 0; const double Ld = b1 - b0; if (Ld < 64) continue; const size_t L = (size_t)Ld;
        double mo = 0, mq = 0;
        if (hstep > 0) for (double s = b0; s < b1; s += hstep) { mo = js::max(mo, std::fabs(at(off, s))); mq = js::max(mq, std::fabs(at(fq, s))); }
        std::vector<double> SP(L);
        if (tw) { size_t j = 0; for (size_t i = 0; i < L; i++) SP[i] = srcOf(b0 + (double)i, j) - b0; } else for (size_t i = 0; i < L; i++) SP[i] = (double)i;
        std::vector<float> gain(L); for (size_t i = 0; i < L; i++) gain[i] = (float)js::pow(10, at(gd, b0 + SP[i]) / 20);
        const size_t B0 = (size_t)b0;
        if (!tw && mo < 1e-3 && mq < 1e-3) { for (auto& a : chs) for (size_t i = 0; i < L; i++) a[B0 + i] = (float)((double)a[B0 + i] * (double)gain[i]); continue; }
        std::vector<float> m(L, 0.f); for (auto& a : chs) for (size_t i = 0; i < L; i++) m[i] = (float)((double)m[i] + (double)a[B0 + i]);
        struct Mk { double t, T; int v; }; std::vector<Mk> mk; double t = 0; bool pv = false;
        while (t < Ld) {
            const double v = cvAt(b0 + t);
            if (!std::isnan(v)) {
                const double T = js::max(16, sr / (440 * js::pow(2, (v - 69) / 12))); double p = js::round(t);
                const double lo = js::max(0, js::round(t - T * (pv ? .25 : 0))), hi = js::min(Ld - 1, js::round(t + T * (pv ? .25 : 1))); double bv = -1e9;
                for (double i = lo; i <= hi; i++) if (m[(size_t)i] > bv) { bv = m[(size_t)i]; p = i; }
                if (pv && p < mk.back().t + T * .6) p = js::round(t);
                mk.push_back({p, T, 1}); pv = true; t = p + T;
            } else { const double T = js::round(sr * .005); mk.push_back({js::round(t), T, 0}); pv = false; t += T; }
        }
        std::vector<std::vector<float>> acc((size_t)C, std::vector<float>(L, 0.f)); std::vector<float> ws(L, 0.f);
        double ts = 0, last = -1e9; size_t i = 0;
        while (ts < Ld && !mk.empty()) {
            const double sp = SP[(size_t)js::min(Ld - 1, js::round(ts))];
            while (i + 1 < mk.size() && std::fabs(mk[i + 1].t - sp) <= std::fabs(mk[i].t - sp)) i++;
            const Mk K = mk[i]; const double T = K.T, os = K.v ? at(off, b0 + sp) : 0, q = js::pow(2, at(fq, b0 + sp) / 12);
            const bool still = !tw && std::fabs(os) < 1e-3 && std::fabs(q - 1) < 1e-4; double tc, Ts;
            if (still) {
                if (K.t <= last) { if (i + 1 < mk.size()) { i++; ts = mk[i].t; continue; } break; }
                tc = K.t; Ts = (i + 1 < mk.size() ? mk[i + 1].t : Ld) - ts; if (Ts <= 0) Ts = 1;
            } else { tc = js::round(ts); Ts = js::max(8, T / js::pow(2, os / 12)); }
            const double Lw = js::max(8, js::round(still ? T : T / q)), qq = still ? 1 : q;
            for (double j = -Lw; j <= Lw; j++) {
                const double y = tc + j; if (y < 0 || y >= Ld) continue;
                const double xp = b0 + K.t + j * qq, k = std::floor(xp); if (k < 0 || k + 1 >= N) continue;
                const double u = xp - k, w = .5 + .5 * js::cos(js::PI * j / Lw); const size_t Y = (size_t)y, Kk = (size_t)k;
                ws[Y] = (float)((double)ws[Y] + w);
                for (int ch = 0; ch < C; ch++) { const float* a = chs[ch].data(); acc[ch][Y] = (float)((double)acc[ch][Y] + w * ((double)a[Kk] + ((double)a[Kk + 1] - (double)a[Kk]) * u)); }
            }
            last = tc; ts += Ts;
        }
        const double xf = js::min((double)(L >> 2), js::round(sr * .005));
        for (int ch = 0; ch < C; ch++) {
            float* a = chs[ch].data(); const float* y = acc[ch].data();
            for (size_t ii = 0; ii < L; ii++) {
                const double w = ws[ii], I = (double)ii; const double v = w >= .35 ? y[ii] / w : y[ii] / .35 + (double)a[B0 + ii] * (1 - w / .35);
                const double e = I < xf ? I / xf : I >= Ld - xf ? (Ld - 1 - I) / xf : 1;
                a[B0 + ii] = (float)(((double)a[B0 + ii] * (1 - e) + v * e) * (double)gain[ii]);
            }
        }
    }
}


// ---- task NGP8 (21 Dec 2026): the Pitch Editor's pitch line and notes (the page's cpeCurve and cpeSeg), so the native app's
// Pitch tool finds the notes of an audio clip in 421Thalamus as the page did. Times in samples of x (s0 = where x starts in the
// recording, dec = its decimation).
struct CpeCurve { int F = 0, H = 256, W = 2048; double s0 = 0, dec = 1, sr = 48000, rmax = -200, hop = 256, o0 = 0; std::vector<float> cv, rms, fl; };
inline CpeCurve cpeCurve(const A2m& r, double s0, double dec, double sr, double thrDb = 38, double apMax = .3, double lo = 28, double hi = 100) {
    CpeCurve A; const int F = r.F; A.F = F; A.H = r.H; A.W = r.W; A.s0 = s0; A.dec = dec; A.sr = sr; A.rms = r.rms; A.fl = r.flux;
    std::vector<float> m((size_t)F, NAN);
    double rmax = -200; for (int f = 0; f < F; f++) if (r.rms[f] > rmax) rmax = r.rms[f];
    const double thr = js::max(-58, rmax - thrDb);
    for (int f = 0; f < F; f++) { const double h = r.f0[f]; if (r.rms[f] > thr && r.ap[f] < apMax && h > 30) { const double v = 69 + 12 * std::log2(h / 440); if (v >= lo && v <= hi) m[f] = (float)v; } }
    std::vector<float> cv((size_t)F, NAN);
    for (int f = 0; f < F; f++) {
        if (std::isnan(m[f])) continue;
        float w[5]; int n = 0;
        for (int k = -2; k <= 2; k++) { const int j = f + k; if (j >= 0 && j < F && !std::isnan(m[j])) w[n++] = m[j]; }
        std::sort(w, w + n); cv[f] = w[n >> 1];
    }
    for (int f = 1; f < F; f++) {   // octave slips against the last voiced frame
        if (std::isnan(cv[f])) continue;
        double ref = NAN; for (int k = 1; k < 12 && std::isnan(ref); k++) if (f - k >= 0 && !std::isnan(cv[f - k])) ref = cv[f - k];
        if (!std::isnan(ref)) { const double d = cv[f] - ref; if (std::fabs(std::fabs(d) - 12) < .6) cv[f] = (float)(cv[f] - (d > 0 ? 12 : -12)); }
    }
    for (int f = 0; f < F;) { if (std::isnan(cv[f])) { f++; continue; } int e = f; while (e < F && !std::isnan(cv[e])) e++; if (e - f < 3) for (int k = f; k < e; k++) cv[k] = NAN; f = e; }
    A.cv = std::move(cv); A.rmax = rmax; A.hop = r.H * dec; A.o0 = s0 + r.W / 2.0 * dec;
    return A;
}
inline double cpeT(const CpeCurve& A, double f) { return (A.o0 + f * A.hop) / A.sr; }
inline double cpeMed(const CpeCurve& A, double s, double e) {
    const long a = (long)js::max(0, std::ceil((s * A.sr - A.o0) / A.hop)), b = (long)js::min(A.F - 1, std::floor((e * A.sr - A.o0) / A.hop));
    std::vector<float> w; for (long f = a; f <= b; f++) if (!std::isnan(A.cv[(size_t)f])) w.push_back(A.cv[(size_t)f]);
    if (w.empty()) return NAN; std::sort(w.begin(), w.end()); return w[w.size() >> 1];
}
struct CpeFound { double s, e, p; };   // seconds of the recording, the sung pitch (MIDI, fractional)
// notes: voiced runs, split where the slow pitch line settles on another semitone or where a new note is struck
inline std::vector<CpeFound> cpeSeg(const CpeCurve& A) {
    const int F = A.F; const int R = (int)js::max(1, std::round(.07 * A.sr / A.hop));
    std::vector<float> sl((size_t)F, NAN);
    for (int f = 0; f < F; f++) {
        if (std::isnan(A.cv[f])) continue;
        double s = 0; int k = 0;
        for (int j = std::max(0, f - R); j <= std::min(F - 1, f + R); j++) if (!std::isnan(A.cv[j])) { s += A.cv[j]; k++; }
        sl[f] = (float)(s / k);
    }
    struct Run { int a, b; double L; };
    std::vector<Run> out; bool has = false; Run cur{0, 0, 0}; int gap = 0, offN = 0, farAt = 0;
    auto end = [&](int f) { if (has) { cur.b = f; out.push_back(cur); has = false; } };
    for (int f = 0; f < F; f++) {
        const double v = sl[f];
        if (std::isnan(v)) { if (has && ++gap > 3) end(f - gap); continue; }
        gap = 0;
        if (!has) { cur = {f, 0, std::round(v)}; has = true; offN = 0; continue; }
        if (f - cur.a == 3) cur.L = std::round(v);
        if (std::fabs(v - cur.L) > .7) { if (!offN) farAt = f; if (++offN >= 5) { end(farAt - 1); cur = {farAt, 0, std::round(v)}; has = true; offN = 0; continue; } }
        else offN = 0;
        if (f - cur.a > 10 && A.fl[f] > .4 && A.fl[f] > A.fl[f - 1] && f >= 3 && A.rms[f] - A.rms[f - 3] > 4) { end(f - 1); cur = {f, 0, std::round(v)}; has = true; offN = 0; }
    }
    if (has) end(F - 1);
    const double h = A.hop / A.sr / 2;
    std::vector<CpeFound> r;
    for (const Run& n : out) {
        if (cpeT(A, n.b) - cpeT(A, n.a) < .05) continue;
        const double s = cpeT(A, n.a) - h, e = cpeT(A, n.b) + h, p = cpeMed(A, s, e);
        if (!std::isnan(p)) r.push_back({std::round(s * 1e4) / 1e4, std::round(e * 1e4) / 1e4, std::round(p * 1e3) / 1e3});
    }
    return r;
}

}  // namespace aj
}  // namespace al
