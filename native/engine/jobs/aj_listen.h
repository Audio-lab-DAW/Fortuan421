// task CPP stage 2 (Ilja, 20 Dec 2026: "translate it to C++ and implement it seamlessly"): the page's listening maths in
// 421Thalamus, each a port of index.html operation for operation, so the answers are the page's to the bit:
//   onsets  = wrpOnsets(x0,x1,sr)        hit times of a clip's source (warp markers, Beats mode, split at hits)
//   drum    = wrpDrum(x0,x1,sr,ons)      how drum-like the source is (Auto warp mode)
//   feat    = sbxFeat(buf)               the sample browser's sound words and "find similar" fingerprint
//   chroma  = sbxChroma(buf)             the pitch colour for "Fits this song"
//   key     = ftsbChroma(buf)            the key of a sample
//   mapCells= the loudness map's per-cell maths in mapAnalyze (K-weighted mean square, bands, min/max, peak)
// JavaScript numbers are doubles and Float32Array stores round to float: every sum is a double, every stored value a float,
// Math.* is al::js (V8's results). Build with -ffp-contract=off.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>
#include "../core/jsmath.h"

namespace al {
namespace aj {

inline double jsFloor(double x) { return std::floor(x); }

// ---- hits (wrpOnsets) ----
inline std::vector<double> onsets(const float* x0, const float* x1, size_t n, double sr) {
    const double hop = js::max(64, js::round(sr * .0058)); const size_t H = (size_t)hop, F = (size_t)jsFloor(n / hop);
    std::vector<float> e(F), fl(F);
    double p = 0;
    for (size_t f = 0; f < F; f++) {
        double s = 0, hp = 0;
        for (size_t i = f * H, end = i + H; i < end; i++) { const double v = ((double)x0[i] + (double)x1[i]) * .5, d = v - p; p = v; s += v * v; hp += d * d; }
        e[f] = (float)js::log1p(1000 * (s * .3 + hp * 2) / hop);
    }
    for (size_t f = 1; f < F; f++) { const double d = (double)e[f] - (double)e[f - 1]; fl[f] = (float)(d > 0 ? d : 0); }
    const long W = (long)js::round(.25 * sr / hop), gap = (long)js::round(.045 * sr / hop); long last = -1000000000;
    std::vector<double> on;
    for (long f = 2; f < (long)F - 1; f++) {
        if (fl[f] < fl[f - 1] || fl[f] < fl[f + 1]) continue;
        double a = 0; long k = 0;
        for (long j = std::max<long>(0, f - W); j < std::min<long>((long)F, f + W); j++) { a += fl[j]; k++; }
        const double th = a / k * 1.6 + .08;
        if ((double)fl[f] < th || f - last < gap) continue;
        long pk = f * (long)H; double best = 0;
        for (long i = std::max<long>(0, (f - 2) * (long)H); i < std::min<long>((long)n, (f + 1) * (long)H); i++) {
            const double v = std::fabs((double)x0[i]) + std::fabs((double)x1[i]); if (v > best) { best = v; pk = i; }
        }
        on.push_back(js::max(0, ((double)pk - js::round(sr * .004)) / sr)); last = f;
    }
    return on;
}

// ---- drum score (wrpDrum) ----
inline double drum(const float* x0, const float* x1, size_t n, double sr, const std::vector<double>& ons) {
    const double dur = n / sr; const size_t L = ons.size();
    if (L < 4 || L / dur < .8) return 0;
    const long a = (long)js::round(sr * .03), b0 = (long)js::round(sr * .04), b1 = (long)js::round(sr * .12), g = (long)js::round(sr * .005),
               step = std::max<long>(1, (long)jsFloor(L / 200.0)), min = (long)js::round(sr * .02);
    std::vector<double> R;
    for (size_t k = 0; k < L; k += (size_t)step) {
        const long i = (long)js::round(ons[k] * sr), nx = k + 1 < L ? (long)js::round(ons[k + 1] * sr) - g : (long)n,
                   e = std::min(std::min(i + b1, nx), (long)n);
        if (e - (i + b0) < min) continue;
        double e1 = 0, e2 = 0;
        for (long j = i; j < i + a; j++) { const double v = (double)x0[j] + (double)x1[j]; e1 += v * v; }
        for (long j = i + b0; j < e; j++) { const double v = (double)x0[j] + (double)x1[j]; e2 += v * v; }
        R.push_back((e1 / a) / (e2 / (double)(e - i - b0) + 1e-12));
    }
    if (R.size() < 4) return 0;
    std::sort(R.begin(), R.end());
    return R[R.size() >> 1];
}

// ---- fftIP (in place, radix 2) ----
inline void fftIP(std::vector<double>& re, std::vector<double>& im) {
    const size_t n = re.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b;
        if (i < j) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double a = -2 * js::PI / (double)len, wr = js::cos(a), wi = js::sin(a); const size_t h = len / 2;
        for (size_t i = 0; i < n; i += len) {
            double cr = 1, ci = 0;
            for (size_t k = 0; k < h; k++) {
                const double ur = re[i + k], ui = im[i + k], vr = re[i + k + h] * cr - im[i + k + h] * ci, vi = re[i + k + h] * ci + im[i + k + h] * cr;
                re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + h] = ur - vr; im[i + k + h] = ui - vi;
                const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
            }
        }
    }
}

// ---- the sample's sound (sbxFeat) ----
struct Feat { bool ok = false; double br = 0, pu = 0, nz = 0, lo = 0, tn = 0, ai = 0; std::vector<double> fp; };
inline double r3(double v) { return js::round(v * 1000) / 1000; }
inline double cl01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
// X1 = nullptr for mono; len and sr are the whole buffer's (its duration counts); only the first 20 s are read
inline Feat feat(const float* X0, const float* X1, size_t len, double sr) {
    constexpr int NB = 20;   // SBX_NB
    Feat r;
    const double f = js::max(1, js::round(sr / 22050)), sr2 = sr / f; const size_t F = (size_t)f;
    const size_t n = (size_t)jsFloor(js::min((double)len, sr * 20) / f);
    if (n < 256) return r;
    std::vector<float> y(n);
    for (size_t i = 0; i < n; i++) { double s = 0; for (size_t j = 0; j < F; j++) { const size_t k = i * F + j; s += (double)X0[k] + (double)(X1 ? X1[k] : X0[k]); } y[i] = (float)(s / (2 * f)); }
    const double hwD = js::max(1, js::round(sr2 * .01)); const size_t hw = (size_t)hwD, nw = (size_t)jsFloor(n / hwD);
    std::vector<float> db(nw); double pk = 0, ss = 0;
    for (size_t w = 0; w < nw; w++) {
        double s = 0;
        for (size_t i = w * hw, e = i + hw; i < e; i++) { const double v = y[i]; s += v * v; const double a = v < 0 ? -v : v; if (a > pk) pk = a; }
        ss += s; db[w] = (float)(10 * js::log10(s / hwD + 1e-12));
    }
    const double rms = std::sqrt(ss / js::max(1, (double)nw * hwD));
    if (!(rms > 1e-5)) return r;
    const double crest = js::min(30, 20 * js::log10(pk / rms + 1e-9));
    long ons = 0, last = -99; std::vector<double> jumps;
    for (size_t w = 1; w < nw; w++) {
        const double d = (double)db[w] - js::max(db[w - 1], w > 1 ? (double)db[w - 2] : -200.0);
        if (db[w] > -60) { if (d > 0) jumps.push_back(d); if (d > 6 && (long)w - last > 4) { ons++; last = (long)w; } }
    }
    std::sort(jumps.begin(), jumps.end(), [](double a, double b) { return a > b; });
    const double jt = jumps.size() ? jumps[std::min(jumps.size() - 1, (size_t)jsFloor(jumps.size() * .03))] : 0, secs = n / sr2, onr = ons / secs;
    std::vector<double> env;
    {
        const int P = 8; double mx = -std::numeric_limits<double>::infinity(); for (float v : db) mx = js::max(mx, (double)v);
        for (int p = 0; p < P; p++) {
            const size_t a = (size_t)jsFloor((double)p * nw / P), b = std::max(a + 1, (size_t)jsFloor((double)(p + 1) * nw / P));
            double s = 0; for (size_t w = a; w < b; w++) s += js::pow(10, (double)db[w] / 10);
            env.push_back(js::max(-60, 10 * js::log10(s / (double)(b - a) + 1e-12) - mx) / 60);
        }
    }
    const size_t N = 1024, H = N >> 1;
    const size_t hop = (size_t)js::max(512, jsFloor(((double)n - (double)N) / 300));
    std::vector<float> win(N); for (size_t i = 0; i < N; i++) win[i] = (float)(.5 - .5 * js::cos(2 * js::PI * (double)i / (double)(N - 1)));
    const double fmax = js::min(11000, sr2 / 2 - 1); std::vector<size_t> edge;
    for (int b = 0; b <= NB; b++) edge.push_back((size_t)js::max(1, js::min((double)H, js::round(40 * js::pow(fmax / 40, (double)b / NB) * (double)N / sr2))));
    std::vector<double> re(N), im(N), cm(12, 0), cq(12, 0), L(NB, 0), Lsum(NB, 0);
    double cen = 0, rol = 0, fla = 0, ton = 0, low = 0, air = 0; long tot = 0;
    const double i150 = js::round(150 * (double)N / sr2), i6k = js::round(6000 * (double)N / sr2);
    for (size_t o = 0; o + N <= n; o += hop) {
        double e = 0;
        for (size_t i = 0; i < N; i++) { const double v = y[o + i]; e += v * v; re[i] = v * (double)win[i]; im[i] = 0; }
        if (e / N < 1e-8) continue;
        fftIP(re, im);
        double S = 0, SC = 0, lg = 0, mxp = 0, lo = 0, ai = 0;
        for (size_t k = 1; k < H; k++) {
            const double p = re[k] * re[k] + im[k] * im[k]; S += p; SC += p * (double)k; lg += js::log(p + 1e-20);
            if (p > mxp) mxp = p; if ((double)k <= i150) lo += p; if ((double)k >= i6k) ai += p;
        }
        if (!(S > 0)) continue;
        cen += SC / S * sr2 / (double)N; fla += js::exp(lg / (double)(H - 1)) / (S / (double)(H - 1)); ton += mxp / S; low += lo / S; air += ai / S; tot++;
        { double acc = 0; const double th = S * .85; size_t k = 1; for (; k < H; k++) { acc += re[k] * re[k] + im[k] * im[k]; if (acc >= th) break; } rol += (double)k * sr2 / (double)N; }
        for (int b = 0; b < NB; b++) {
            double s = 0; for (size_t k = edge[b], e2 = std::max(edge[b] + 1, edge[b + 1]); k < e2; k++) s += re[k] * re[k] + im[k] * im[k];
            L[b] = js::log10(s + 1e-12); Lsum[b] += L[b];
        }
        for (int c = 1; c <= 12; c++) { double s = 0; for (int b = 0; b < NB; b++) s += L[b] * js::cos(js::PI * c * (b + .5) / NB); cm[c - 1] += s; cq[c - 1] += s * s; }
    }
    if (!tot) return r;
    for (int c = 0; c < 12; c++) { cm[c] /= tot; cq[c] = std::sqrt(js::max(0, cq[c] / tot - cm[c] * cm[c])); }
    cen /= tot; rol /= tot; fla /= tot; ton /= tot; low /= tot; air /= tot;
    const double br = cl01(js::log2(js::max(100, cen) / 250) / js::log2(5000.0 / 250)), pu = cl01((jt - 3) / 22 * .7 + (crest - 6) / 18 * .3),
                 nz = cl01(fla * 3), lo2 = cl01(low * 1.6), tn = cl01(ton * 4), ai2 = cl01(air * 2.5);
    for (int c = 0; c < 12; c++) r.fp.push_back(r3(cm[c] / 4));
    for (int c = 0; c < 6; c++) r.fp.push_back(r3(cq[c] / 2));
    for (double v : env) r.fp.push_back(r3(v));
    const double dur = (double)len / sr;
    for (double v : {js::log2(js::max(50, cen) / 1000), js::log2(js::max(50, rol) / 2000), fla * 4, js::log1p(onr), pu * 2, crest / 10, js::log2(js::max(.05, dur)), tn * 2}) r.fp.push_back(r3(v));
    r.ok = true; r.br = r3(br); r.pu = r3(pu); r.nz = r3(nz); r.lo = r3(lo2); r.tn = r3(tn); r.ai = r3(ai2);
    return r;
}

// ---- Goertzel note classes, shared by sbxChroma and ftsbChroma ----
inline void goertzel(const std::vector<float>& z, size_t N, const std::vector<std::pair<int, double>>& co, std::vector<double>& ch) {
    for (const auto& pc : co) {
        const double c = pc.second; double s1 = 0, s2 = 0;
        for (size_t i = 0; i < N; i++) { const double s0 = (double)z[i] + c * s1 - s2; s2 = s1; s1 = s0; }
        ch[pc.first] += std::sqrt(js::max(0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double)N;
    }
}

// ---- the pitch colour (sbxChroma): 12 values or empty ----
inline std::vector<double> chroma(const float* x, size_t len, double sr) {
    std::vector<double> out;
    const double f = js::max(1, js::round(sr / 11025)), sr2 = sr / f; const size_t F = (size_t)f, n = (size_t)jsFloor(js::min((double)len, sr * 30) / f);
    if (n < 2048) return out;
    std::vector<float> y(n); for (size_t i = 0; i < n; i++) { double s = 0; for (size_t j = 0; j < F; j++) s += x[i * F + j]; y[i] = (float)(s / f); }
    const size_t N = std::min<size_t>(4096, n); std::vector<std::pair<int, double>> co;
    for (int m = 45; m <= 96; m++) { const double fr = 440 * js::pow(2, (m - 69) / 12.0); co.emplace_back(m % 12, 2 * js::cos(2 * js::PI * fr / sr2)); }
    std::vector<double> ch(12, 0); std::vector<float> z(N); const size_t st = (size_t)js::max((double)N, jsFloor(((double)n - (double)N) / 16)); int fl = 0;
    for (size_t o = 0; o + N <= n && fl < 16; o += st) {
        double e = 0;
        for (size_t i = 0; i < N; i++) { const double v = y[o + i]; e += v * v; z[i] = (float)(v * (.5 - .5 * js::cos(2 * js::PI * (double)i / (double)(N - 1)))); }
        if (e / N < 1e-8) continue;
        fl++; goertzel(z, N, co, ch);
    }
    double sum = 0; for (int i = 0; i < 12; i++) sum += ch[i];
    if (!fl || !(sum > 0)) return out;
    for (int i = 0; i < 12; i++) out.push_back(js::round(ch[i] / sum * 100) / 100);
    return out;
}

// ---- the key (ftsbChroma): r = root, m = 0 major, 1 minor, 2 one clear note; ok=false for none ----
struct Key { bool ok = false; int r = 0, m = 0; double c = 0; };
inline Key key(const float* x, const float* C, size_t len, double sr) {
    static const double MAJ[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88},
                        MIN[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
    Key K;
    const double f = js::max(1, js::round(sr / 11025)), sr2 = sr / f; const size_t F = (size_t)f;
    const double maxS = js::min((double)len, jsFloor(sr * 30)); const size_t n = (size_t)jsFloor(maxS / f);
    if (n < 1024) return K;
    std::vector<float> y(n);
    for (size_t i = 0; i < n; i++) { double s = 0; for (size_t j = 0; j < F; j++) { const size_t k = i * F + j; s += (double)x[k] + (double)(C ? C[k] : x[k]); } y[i] = (float)(s / (2 * f)); }
    const size_t N = std::min<size_t>(4096, n); std::vector<std::pair<int, double>> co;
    for (int m = 36; m <= 96; m++) { const double fr = 440 * js::pow(2, (m - 69) / 12.0); co.emplace_back(m % 12, 2 * js::cos(2 * js::PI * fr / sr2)); }
    std::vector<float> win(N); for (size_t i = 0; i < N; i++) win[i] = (float)(.5 - .5 * js::cos(2 * js::PI * (double)i / (double)(N - 1)));
    std::vector<double> ch(12, 0); std::vector<float> z(N); int fl = 0;
    for (size_t o = 0; o + N <= n && fl < 40; o += N) {
        double e = 0;
        for (size_t i = 0; i < N; i++) { const double v = y[o + i]; e += v * v; z[i] = (float)(v * (double)win[i]); }
        if (e / N < 1e-8) continue;
        fl++; goertzel(z, N, co, ch);
    }
    if (!fl) return K;
    double sum = 0, mx = 0; int mi = 0;
    for (int i = 0; i < 12; i++) { sum += ch[i]; if (ch[i] > mx) { mx = ch[i]; mi = i; } }
    if (!(sum > 0)) return K;
    if (mx / sum >= .5) { K.ok = true; K.r = mi; K.m = 2; K.c = js::round(mx / sum * 100) / 100; return K; }
    auto cor = [&](const double* p, int r) {
        double a = 0, b = 0, c = 0, mp = 0, mc = 0;
        for (int i = 0; i < 12; i++) { mp += p[i]; mc += ch[(i + r) % 12]; }
        mp /= 12; mc /= 12;
        for (int i = 0; i < 12; i++) { const double u = p[i] - mp, v = ch[(i + r) % 12] - mc; a += u * v; b += u * u; c += v * v; }
        double bc = b * c; if (bc == 0 || std::isnan(bc)) bc = 1;   // b*c||1
        return a / std::sqrt(bc);
    };
    bool have = false; int br = 0, bm = 0; double bcv = 0;
    for (int r = 0; r < 12; r++) for (int m = 0; m < 2; m++) { const double c = cor(m ? MIN : MAJ, r); if (!have || c > bcv) { have = true; br = r; bm = m; bcv = c; } }
    if (have && bcv >= .6) { K.ok = true; K.r = br; K.m = bm; K.c = js::round(bcv * 100) / 100; }
    return K;
}

// ---- the loudness map's cells (mapAnalyze's inner loop, with kFilter) ----
// A, B: kBiquads(sr) as the page computes them (shelf, high-pass), five numbers each
inline std::vector<float> kFilter(const float* x, size_t n, const double* A, const double* B) {
    std::vector<float> y(n); double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0, w1 = 0, w2 = 0;
    for (size_t i = 0; i < n; i++) {
        const double v = x[i], o = A[0] * v + A[1] * x1 + A[2] * x2 - A[3] * y1 - A[4] * y2; x2 = x1; x1 = v; y2 = y1; y1 = o;
        const double p = B[0] * o + B[1] * z1 + B[2] * z2 - B[3] * w1 - B[4] * w2; z2 = z1; z1 = o; w2 = w1; w1 = p; y[i] = (float)p;
    }
    return y;
}
struct MapCells { std::vector<float> mn, mx, lo, md, hi, ms, pk, cn; };
// Lc, Rc: the two channels (Rc = Lc for mono, as the page reads channel 0 twice)
inline MapCells mapCells(const float* Lc, const float* Rc, bool stereo, size_t len, double off, double spq, size_t n, double k1, double k2, const double* A, const double* B) {
    MapCells M; for (auto* v : {&M.mn, &M.mx, &M.lo, &M.md, &M.hi, &M.ms, &M.pk, &M.cn}) v->assign(n, 0.f);
    const std::vector<float> KL = kFilter(Lc, len, A, B), KR = stereo ? kFilter(Rc, len, A, B) : KL;
    double l1 = 0, l2 = 0;
    for (double di = js::max(0, jsFloor(off - spq * 2)); di < (double)len; di++) {
        const size_t i = (size_t)di;
        const double x = ((double)Lc[i] + (double)Rc[i]) * .5; l1 += k1 * (x - l1); l2 += k2 * (x - l2);
        if (di < off) continue;
        const double qd = jsFloor((di - off) / spq); if (qd >= (double)n) break; const size_t q = (size_t)qd;
        if (x < M.mn[q]) M.mn[q] = (float)x; if (x > M.mx[q]) M.mx[q] = (float)x;
        M.lo[q] = (float)((double)M.lo[q] + l1 * l1); const double m = l2 - l1; M.md[q] = (float)((double)M.md[q] + m * m); const double hh = x - l2; M.hi[q] = (float)((double)M.hi[q] + hh * hh);
        M.ms[q] = (float)((double)M.ms[q] + ((double)KL[i] * (double)KL[i] + (double)KR[i] * (double)KR[i])); M.cn[q] = (float)((double)M.cn[q] + 1);
        const double a = js::max(std::fabs((double)Lc[i]), std::fabs((double)Rc[i])); if (a > M.pk[q]) M.pk[q] = (float)a;
    }
    return M;
}

}  // namespace aj
}  // namespace al
