// task CPP stage 3 (Ilja, 20 Dec 2026: "translate it to C++ and implement it seamlessly"): the warp renders that the page's warp
// worker made, ports of index.html operation for operation, so a render is the worker's to the bit:
//   smooth  = warpRender(chs,sr,pts,o)       Smooth (WSOLA), with Tones (o.ton, o.gs) and Texture (o.tex, o.g, o.f)
//   beats   = wrpBeats(chs,sr,pts,ons,o)     Beats (o.bl '', 'o' or 'b'; o.be 0..100)
//   repitch = wrpPitch(chs,sr,pts)           Re-Pitch (varispeed, 4-point interpolation)
// pts = pairs (s, t) in seconds. JavaScript numbers are doubles, Float32Array stores round to float, Math.* is al::js.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "../core/jsmath.h"

namespace al {
namespace aj {

struct Pt { double s, t; };
struct WarpOpt { double g = 0, gs = 0, f = 0, be = 100; bool ton = false, tex = false; std::string bl; };

// "x,y,x,y,..." as JavaScript wrote it (shortest round trip): strtod gives the same doubles
inline std::vector<double> numList(const std::string& s) {
    std::vector<double> v; const char* p = s.c_str();
    while (*p) { char* e = nullptr; const double x = strtod(p, &e); if (e == p) break; v.push_back(x); p = e; while (*p == ',' || *p == ' ') p++; }
    return v;
}

using Chs = std::vector<std::vector<float>>;

// ---- Smooth / Tones / Texture (warpRender) ----
inline Chs smooth(const std::vector<const float*>& chs, size_t N, double sr, const std::vector<Pt>& pts, const WarpOpt& o) {
    double W = o.g ? js::max(256, js::min(8192, js::pow(2, js::round(js::log2(o.g * sr / 1000))))) : 1024, H = W / 2, DS = 4, DD = W / 16;
    if (o.ton) {
        double per = 0;
        {
            const float* x = chs[0]; const double n = (double)N, F = 2048, lo = std::floor(sr / 1000), hi = js::min(F - 1, std::ceil(sr / 45)),
                         fr = js::max(1, std::floor((n - F) / js::max(1, js::min(160, std::floor(n / F)))));
            std::vector<double> L;
            for (double a = 0; a + F + hi < n; a += fr) {
                const size_t A = (size_t)a; double e0 = 0;
                for (size_t i = 0; i < 2048; i++) e0 += (double)x[A + i] * (double)x[A + i];
                if (e0 < 1e-6 * F) continue;
                double bk = 0, bv = 0, pv = 1; bool rising = false;
                for (double k = lo; k <= hi; k++) {
                    const size_t K = (size_t)k; double s = 0, e1 = 0;
                    for (size_t i = 0; i < 2048; i += 2) { s += (double)x[A + i] * (double)x[A + i + K]; e1 += (double)x[A + i + K] * (double)x[A + i + K]; }
                    const double v = s / std::sqrt(e0 / 2 * e1 + 1e-12);
                    if (v > pv) rising = true;
                    if (rising && v < pv && pv > .6) { bk = k - 1; bv = pv; break; }
                    pv = v; if (v > bv) bv = v;
                }
                if (bk) L.push_back(bk);
            }
            if (L.size() >= 3) { std::sort(L.begin(), L.end()); per = L[L.size() >> 1]; }
        }
        if (per) { W = js::max(256, js::min(8192, 2 * js::round(js::max(per * 4, sr * .025) * (o.gs ? o.gs : 1) / 2))); H = W / 2; DD = js::max(2, std::ceil(per / DS)); }
    }
    double rs = 12345; auto rnd = [&]() { rs = std::fmod(rs * 16807, 2147483647); return rs / 2147483647; };
    const int C = (int)chs.size(); const size_t Wi = (size_t)W, Hi = (size_t)H;
    const double outN = js::round(pts.back().t * sr); const size_t ON = (size_t)outN;
    std::vector<float> hann(Wi); for (size_t i = 0; i < Wi; i++) hann[i] = (float)(0.5 - 0.5 * js::cos(2 * js::PI * (double)i / W));
    std::vector<float> mono(N, 0.f);
    for (int c = 0; c < C; c++) { const float* x = chs[c]; for (size_t i = 0; i < N; i++) mono[i] = (float)((double)mono[i] + (double)x[i] / C); }
    const double M = std::floor((double)N / DS); const size_t Mi = (size_t)M; std::vector<float> dec(Mi);
    for (size_t i = 0; i < Mi; i++) { double s = 0; for (size_t k = 0; k < 4; k++) s += mono[i * 4 + k]; dec[i] = (float)(s / DS); }
    auto at = [](const float* x, double n, double i) -> double { return i >= 0 && i < n ? (double)x[(size_t)i] : 0; };
    auto atD = [&](double i) -> double { return i >= 0 && i < M ? (double)dec[(size_t)i] : 0; };
    Chs out((size_t)C, std::vector<float>(ON + Hi, 0.f)), acc((size_t)C, std::vector<float>(Wi, 0.f));
    double prev = -2 * H, emitted = -H; size_t seg = 0;
    while (emitted < outN) {
        const double t = emitted / sr;
        while (seg + 2 < pts.size() && t >= pts[seg + 1].t) seg++;
        const Pt a = pts[seg], b = pts[seg + 1];
        const double rate = (b.s - a.s) / js::max(1e-9, b.t - a.t), anaPos = (a.s + (t - a.t) * rate) * sr;
        const double nominal = js::round(anaPos), cont = prev + H;
        const double cN = js::round(nominal / DS), cC = js::round(cont / DS), hd = H / DS;
        double bestD = cN, bestDC = -INFINITY;
        for (double k = -DD; k <= DD; k++) {
            double cc = 0; const double cand = cN + k;
            for (double i = 0; i < hd; i++) cc += atD(cand + i) * atD(cC + i);
            if (cc > bestDC) { bestDC = cc; bestD = cand; }
        }
        const double center = bestD * DS; double best = center, bestC = -INFINITY;
        for (double k = -DS; k <= DS; k++) {
            const double cand = center + k; double cc = 0;
            for (double i = 0; i < H; i++) cc += at(mono.data(), (double)N, cand + i) * at(mono.data(), (double)N, cont + i);
            if (cc > bestC) { bestC = cc; best = cand; }
        }
        if (std::fabs(cont - nominal) <= 1) best = cont; else if (std::fabs(rate - 1) < 1e-4) best = nominal;
        if (o.tex) best = nominal + js::round((rnd() * 2 - 1) * (o.f ? o.f : 0) * W);
        for (int c = 0; c < C; c++) {
            const float* x = chs[c]; float* ac = acc[c].data();
            for (size_t i = 0; i < Wi; i++) ac[i] = (float)((double)ac[i] + at(x, (double)N, best + (double)i) * (double)hann[i]);
            float* op = out[c].data();
            for (size_t i = 0; i < Hi; i++) { const double k = emitted + (double)i; if (k >= 0) op[(size_t)k] = ac[i]; }
            std::copy(ac + Hi, ac + Wi, ac); std::fill(ac + (Wi - Hi), ac + Wi, 0.f);
        }
        emitted += H; prev = best;
    }
    for (auto& v : out) v.resize(ON);
    return out;
}

// ---- Beats (wrpBeats) ----
inline Chs beats(const std::vector<const float*>& chs, size_t N, double sr, const std::vector<Pt>& pts, const std::vector<double>* ons, const WarpOpt& o) {
    const std::string bl = o.bl; const double be = o.be;
    const int C = (int)chs.size(); const Pt L = pts.back(); const double outN = js::round(L.t * sr); const size_t ON = (size_t)outN;
    Chs out((size_t)C, std::vector<float>(ON, 0.f));
    std::vector<double> S; for (const Pt& q : pts) S.push_back(q.s);
    if (ons) {
        size_t j = 0;
        for (double x : *ons) {
            if (x <= pts[0].s + .02 || x >= L.s - .02) continue;
            while (j < pts.size() - 1 && pts[j].s < x - .02) j++;
            if (std::fabs(pts[j].s - x) < .02 || (j > 0 && std::fabs(pts[j - 1].s - x) < .02)) continue;
            S.push_back(x);
        }
    }
    std::stable_sort(S.begin(), S.end());
    std::vector<double> T; size_t g = 1;
    for (double x : S) { while (g < pts.size() - 1 && pts[g].s < x) g++; const Pt a = pts[g - 1], z = pts[g]; T.push_back(a.t + (z.t - a.t) * (x - a.s) / js::max(1e-9, z.s - a.s)); }
    const double xf = js::max(16, js::round(sr * .004));
    const double Nd = (double)N;
    auto or0 = [&](const float* x, double i) -> double { if (!(i >= 0 && i < Nd)) return 0; const double v = x[(size_t)i]; return v == 0 || std::isnan(v) ? 0 : v; };   // x[i]||0
    auto lt = [&](const float* x, double i) -> double { return i < Nd ? (i >= 0 ? (double)x[(size_t)i] : NAN) : 0; };                                      // i<N?x[i]:0
    for (size_t k = 0; k + 1 < S.size(); k++) {
        const double s0 = js::round(S[k] * sr), Ls = js::round(S[k + 1] * sr) - s0, o0 = js::round(T[k] * sr), Lt = js::round(T[k + 1] * sr) - o0;
        if (Lt <= 0 || Ls <= 0) continue;
        const bool loop = Lt > Ls; const double Lw = js::min(Ls, js::max(2 * xf, js::min(js::round(Ls * .3), js::round(sr * .12)))), P = Lw - xf, ls0 = s0 + Ls - Lw, e0 = s0 + Ls - xf;
        const bool last = k == S.size() - 2; const double tot = Lt, j0 = k > 0 ? -xf : 0;
        double R = 1;
        if (loop && P >= 1) {
            double a = 0, z = 0;
            for (int c = 0; c < C; c++) { const float* x = chs[c]; for (double i = 0; i < 2 * xf; i++) { const double u = or0(x, ls0 + i), w = or0(x, s0 + Ls - 2 * xf + i); a += u * u; z += w * w; } }
            R = a > 1e-12 ? js::min(1, std::sqrt(z / a)) : 1;
        }
        for (int c = 0; c < C; c++) {
            const float* x = chs[c]; float* op = out[c].data();
            for (double j = j0; j < tot; j++) {
                const double oi = o0 + j; if (oi >= outN) break; if (oi < 0) continue;
                double v;
                if (!loop || j < Ls - xf) { const double si = s0 + j; v = si >= 0 && si < Nd ? (double)x[(size_t)si] : 0; }
                else if (P < 1 || bl == "o") { const double si = s0 + j; v = j < Ls && si < Nd ? (si >= 0 ? (double)x[(size_t)si] : NAN) : 0; if (bl == "o" && j >= Ls - xf) v *= js::max(0, (Ls - j) / xf); }
                else if (bl == "b") {
                    const double q = j - (Ls - xf), n = std::floor(q / Lw), r = q - n * Lw, gn = js::pow(R, n + 1), i2 = std::fmod(n, 2) == 0 ? e0 + xf - 1 - r : ls0 + r;
                    v = q < xf ? (1 - q / xf) * or0(x, s0 + j) + (q / xf) * gn * or0(x, e0 + xf - 1 - q) : gn * (i2 >= 0 && i2 < Nd ? (double)x[(size_t)i2] : 0);
                } else {
                    const double q = j - (Ls - xf), n = std::floor(q / P), r = q - n * P, gn = js::pow(R, n), g1 = gn * R;
                    if (r < xf) { const double a = r / xf, i1 = e0 + r, i2 = ls0 + r; v = (1 - a) * gn * lt(x, i1) + a * g1 * lt(x, i2); }
                    else { const double i2 = ls0 + r; v = g1 * lt(x, i2); }
                }
                double w = j < 0 ? (j + xf) / xf : 1;
                if (!last && j >= Lt - xf) w *= js::max(0, (Lt - j) / xf);
                if (be < 100 && j > 0) w *= js::pow(js::max(0, 1 - j / js::max(1, Lt)), (100 - be) / 20);
                op[(size_t)oi] = (float)((double)op[(size_t)oi] + v * w);
            }
        }
    }
    return out;
}

// ---- Re-Pitch (wrpPitch) ----
inline Chs repitch(const std::vector<const float*>& chs, size_t N, double sr, const std::vector<Pt>& pts) {
    const double outN = js::round(pts.back().t * sr); const size_t ON = (size_t)outN; Chs out;
    for (const float* x : chs) {
        std::vector<float> o(ON); size_t seg = 0;
        auto at = [&](double i) -> double { return i >= 0 && i < (double)N ? (double)x[(size_t)i] : 0; };
        for (size_t n = 0; n < ON; n++) {
            const double t = (double)n / sr;
            while (seg + 2 < pts.size() && t >= pts[seg + 1].t) seg++;
            const Pt a = pts[seg], b = pts[seg + 1];
            const double sp = (a.s + (b.s - a.s) * (t - a.t) / js::max(1e-9, b.t - a.t)) * sr, i = std::floor(sp), f = sp - i;
            const double y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
            o[n] = (float)(y1 + .5 * f * (y2 - y0 + f * (2 * y0 - 5 * y1 + 4 * y2 - y3 + f * (3 * (y1 - y2) + y3 - y0))));
        }
        out.push_back(std::move(o));
    }
    return out;
}

}  // namespace aj
}  // namespace al
