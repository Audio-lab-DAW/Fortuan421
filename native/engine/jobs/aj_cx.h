// task CPP stage 3b (Ilja, 20 Dec 2026: "translate it to C++ and implement it seamlessly"): the Complex warp renders in 421Thalamus.
// The page's warp worker runs Signalsmith Stretch (MIT) compiled to WebAssembly (tools/edits/wse/wse.cpp); here the same C++ is
// built into the engine (native/third_party/signalsmith) and driven exactly as wseCx / wseRender / wseRenderHigh drive it:
//   cx(chs, sr, pts, semis, formant, keep, cheap)  = wseCx(M,chs,sr,pts,st,fm,fk,cheap)  (cheap 0 Normal, 1 Light, 2 High)
//   guard(out, lim)                                 = wrpGuard(out, lim) after a Complex render, lim = wrpPk(source)
// WebAssembly's maths library and SIMD differ from the device's, so a render is the same by ear, not to the bit
// (tools/native-lab/ajob_same_check.js: the first 0.2 s agree to the float's rounding, 90 dB and more; then the phase vocoder's running
// phases drift apart by rounding, while the magnitude spectra stay within 45 dB and more of each other).
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "signalsmith-stretch/signalsmith-stretch.h"
#include "../../../tools/edits/wse/wse_high.h"
#include "../core/jsmath.h"

namespace al {
namespace aj {
namespace cxi {
using Stretch = signalsmith::stretch::SignalsmithStretch<float>;
struct View { float** p; int off; float* operator[](int c) { return p[c] + off; } };
inline double mapAt(const double* m, int n, double o) {
    int i = 1; while (i < n - 1 && m[2 * i + 1] < o) i++;
    double i0 = m[2 * (i - 1)], o0 = m[2 * (i - 1) + 1], i1 = m[2 * i], o1 = m[2 * i + 1];
    return i0 + (i1 - i0) * (o - o0) / std::max(1e-9, o1 - o0);
}
// wse.cpp's wseRender, line for line
inline int render(float* in, int ch, int inLen, int inStride, float* out, int outLen, double* map, int nMap, float semis, float formantShift, int formantKeep, int cheap, float sr) {
    (void)inLen;
    Stretch st;
    if (cheap) st.presetCheaper(ch, sr); else st.presetDefault(ch, sr);
    st.setTransposeSemitones(semis, 8000.f / sr);
    st.setFormantSemitones(formantShift, formantKeep != 0);
    st.setFormantBase(0);
    std::vector<float*> ip(ch), op(ch);
    for (int c = 0; c < ch; ++c) { ip[c] = in + (size_t)c * inStride; op[c] = out + (size_t)c * outLen; }
    const int iL = st.inputLatency(), oL = st.outputLatency(), B = 256;
    double r0 = (map[2] - map[0]) / std::max(1e-9, map[3] - map[1]);
    int seekLen = std::min(st.outputSeekLength((float)std::max(1e-3, r0)), inStride);
    st.outputSeek(View{ip.data(), 0}, seekLen);
    long consumed = seekLen, need = seekLen;
    int outEnd = std::max(0, outLen - st.intervalSamples());
    for (int pos = 0; pos < outEnd; pos += B) {
        int blk = std::min(B, outEnd - pos);
        double inPos = mapAt(map, nMap, (double)(pos + blk + oL));
        long idx = std::lround(inPos) + iL;
        need = std::max(need, idx);
        long cnt = std::max(0L, std::min(idx, (long)inStride) - consumed);
        st.process(View{ip.data(), (int)consumed}, (int)cnt, View{op.data(), pos}, blk);
        consumed += cnt;
    }
    st.flush(View{op.data(), outEnd}, outLen - outEnd);
    return (int)need;
}
}  // namespace cxi

// wseCx: pts = (s, t) seconds; st/fm semitones; fk keep formants; cheap 0 Normal, 1 Light, 2 High
inline std::vector<std::vector<float>> cx(const std::vector<const float*>& chs, size_t N, double sr, const std::vector<std::pair<double, double>>& pts,
                                          double st, double fm, bool fk, int cheap) {
    const int C = (int)chs.size();
    const size_t outN = (size_t)js::max(1, js::round(pts.back().second * sr)), pad = (size_t)std::ceil(sr * 2), stride = N + pad;
    std::vector<float> ip((size_t)C * stride, 0.f), op((size_t)C * outN, 0.f);
    const bool sh = st != 0 || fm != 0; const double R = 1 - 2 * js::PI * 10 / sr;
    for (int c = 0; c < C; c++) {
        float* H = ip.data() + (size_t)c * stride; std::copy(chs[c], chs[c] + N, H);
        if (sh) { double px = 0, py = 0; for (size_t i = 0; i < N; i++) { const double x = H[i]; py = x - px + R * py; px = x; H[i] = (float)py; } }
    }
    std::vector<double> mp; for (const auto& p : pts) { mp.push_back(p.first * sr); mp.push_back(p.second * sr); }
    if (cheap == 2 && !sh) wsh::render(ip.data(), C, (int)N, (int)stride, op.data(), (int)outN, mp.data(), (int)pts.size(), (float)sr);
    else cxi::render(ip.data(), C, (int)N, (int)stride, op.data(), (int)outN, mp.data(), (int)pts.size(), (float)st, (float)fm, fk && sh ? 1 : 0, cheap == 2 ? 0 : cheap ? 1 : 0, (float)sr);
    std::vector<std::vector<float>> out;
    for (int c = 0; c < C; c++) out.emplace_back(op.begin() + (long)c * (long)outN, op.begin() + (long)(c + 1) * (long)outN);
    return out;
}

// wrpPk
inline double peakAbs(const std::vector<const float*>& chs, size_t N) {
    double m = 0; for (const float* x : chs) for (size_t i = 0; i < N; i++) { const double v = x[i] < 0 ? -(double)x[i] : (double)x[i]; if (v > m) m = v; }
    return m;
}
// wrpGuard
inline void guard(std::vector<std::vector<float>>& out, double lim) {
    if (!(lim > 0) || out.empty()) return;
    const size_t N = out[0].size(), B = 256, nb = (N + B - 1) / B; std::vector<float> g(nb); bool any = false;
    for (size_t b = 0; b < nb; b++) {
        double m = 0; const size_t e = std::min(N, (b + 1) * B);
        for (auto& x : out) for (size_t i = b * B; i < e; i++) { const double v = x[i] < 0 ? -(double)x[i] : (double)x[i]; if (v > m) m = v; }
        g[b] = (float)(m > lim ? lim / m : 1); if (m > lim) any = true;
    }
    if (!any) return;
    std::vector<float> h(nb);
    for (size_t b = 0; b < nb; b++) h[b] = (float)js::min(js::min(g[b], b > 0 ? (double)g[b - 1] : 1.0), b < nb - 1 ? (double)g[b + 1] : 1.0);
    for (size_t b = 0; b < nb; b++) {
        const double c0 = (double)(b * B) + B / 2.0;
        for (size_t i = b * B, e = std::min(N, (b + 1) * B); i < e; i++) {
            const double nbh = (double)i < c0 ? (b > 0 ? h[b - 1] : h[b]) : (b < nb - 1 ? h[b + 1] : h[b]), f = std::fabs((double)i - c0) / B, gg = (double)h[b] + (nbh - (double)h[b]) * f;
            if (gg < 1) for (auto& x : out) x[i] = (float)((double)x[i] * gg);
        }
    }
}

}  // namespace aj
}  // namespace al
