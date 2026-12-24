// task NB 1.25 (task API's 'NB needs', 7 Dec): clip envelopes (volume, pan, filter cutoff, resonance) on MIDI and audio clips,
// and fades on MIDI clips, as the web engine's clipChain plays them: the clip's sound -> fade gain -> volume -> pan (a stereo
// panner, the Web Audio rule) -> a low-pass (2 poles, Q in dB as Web Audio's BiquadFilter; only when cut or res is drawn).
// The scene: "env":{"vol":[[b,v,c],...],"pan":...,"cut":...,"res":...} on a clip of "clips" or "aclips": b in beats from the
// clip's start, v the drawn value 0..1, c the curve (the page's crvF); the page leaves out lanes that are off. MIDI clips
// also take "fi"/"fo" (beats), "gain" (dB) and "ki"/"ko" (curve exponents, the page's fadeK), as the web engine only when a
// fade is set. A dot with a random range has more numbers: [b,v,c,n,w(,n,w)], v its lowest value (core/rand_range.h). A MIDI clip's values hold for a release tail after its end (until the next clip starts).
#pragma once
#include "../core/json_value.h"
#include "../core/rand_range.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace al {

struct ClipEnv {
    struct Pt { double f; float v, c; RandPt r; };   // f: frames from the clip's start; r: its random range
    long at = 0, len = 0, tail = 0;               // frames on the line clock; tail: MIDI clips' release hold
    std::vector<Pt> P[4];                         // vol, pan, cut, res
    bool rnd = false;                             // a dot has a random range
    bool fade = false; float gain = 1.f; double fi = 0, fo = 0; float ki = 1.f, ko = 1.f;
    double sr = 48000;
    // state (the render thread)
    float zL1 = 0, zL2 = 0, zR1 = 0, zR2 = 0; long next = -1; float gPrev = -1.f;

    bool active() const { return fade || !P[0].empty() || !P[1].empty() || !P[2].empty() || !P[3].empty(); }
    bool filt() const { return !P[2].empty() || !P[3].empty(); }
    static float crv(float t, float c) { if (c == 0.f) return t; const float pw = 1.f + std::fabs(c) * 4.f; return c > 0 ? std::pow(t, pw) : 1.f - std::pow(1.f - t, pw); }
    float envAt(int k, double f, float def, uint32_t pass) const {
        const std::vector<Pt>& p = P[k];
        if (p.empty()) return def;
        const uint32_t salt = (uint32_t)at * 4u + (uint32_t)k;   // every clip and every repeat of it picks for itself
        auto val = [&](const Pt& q) { return rnd ? q.v + (float)q.r.at(pass, salt) : q.v; };
        if (f <= p[0].f) return val(p[0]);
        for (size_t i = 1; i < p.size(); i++) { const Pt& a = p[i - 1]; const Pt& z = p[i];
            if (f <= z.f) { const float va = val(a); return va + (val(z) - va) * crv((float)((f - a.f) / std::max(1e-9, z.f - a.f)), a.c); } }
        return val(p.back());
    }
    float fadeAt(double r) const {
        if (!fade) return 1.f;
        float g = 1.f;
        if (fi > 0) g = std::min(g, std::pow((float)std::max(0.0, std::min(1.0, r / fi)), ki));
        if (fo > 0) g = std::min(g, std::pow((float)std::max(0.0, std::min(1.0, (len - r) / fo)), ko));
        return g * gain;
    }
    float volAt(double r, uint32_t pass) const { const float v = envAt(0, r, .75f, pass) / .75f; return v * v * fadeAt(r); }
    // L/R: n frames whose first is r0 frames from the clip's start; changed in place. pass: BusNode::pass
    void process(float* L, float* R, int n, long r0, uint32_t pass) {
        if (r0 != next) { zL1 = zL2 = zR1 = zR2 = 0; gPrev = -1.f; }
        next = r0 + n;
        const bool fl = filt(), pn = !P[1].empty();
        const float nyq = (float)(sr * 0.45);
        for (int i0 = 0; i0 < n; i0 += 16) {
            const int m = std::min(16, n - i0); const double r = (double)(r0 + i0);
            const float g1 = volAt(r + m, pass), g0 = gPrev < 0 ? volAt(r, pass) : gPrev; gPrev = g1;
            float pl = 1, pr = 1, xl = 0, xr = 0; int side = 0;   // the Web Audio stereo panner
            if (pn) { const float p = std::max(-1.f, std::min(1.f, envAt(1, r + m * .5, .5f, pass) * 2.f - 1.f));
                if (p <= 0) { const float x = (p + 1.f) * 1.5707963f; xl = std::cos(x); pr = std::sin(x); side = -1; }
                else { const float x = p * 1.5707963f; pl = std::cos(x); xr = std::sin(x); side = 1; } }
            float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
            if (fl) {
                const float fc = std::min(nyq, 30.f * std::pow(20000.f / 30.f, envAt(2, r, 1.f, pass)));
                const float rv = envAt(3, r, 0.f, pass), qdb = P[3].empty() ? .9f : .7f + rv * rv * 17.f;
                const float w = 2.f * 3.14159265f * fc / (float)sr, cw = std::cos(w), al = std::sin(w) / (2.f * std::pow(10.f, qdb / 20.f)), a0 = 1.f + al;
                b0 = (1.f - cw) * .5f / a0; b1 = (1.f - cw) / a0; b2 = b0; a1 = -2.f * cw / a0; a2 = (1.f - al) / a0;
            }
            for (int j = 0; j < m; j++) {
                const int k = i0 + j; const float g = g0 + (g1 - g0) * (float)(j + 1) / m;
                float l = L[k] * g, rr = R[k] * g;
                if (side < 0) { const float nl = l + rr * xl, nr = rr * pr; l = nl; rr = nr; }
                else if (side > 0) { const float nl = l * pl, nr = rr + l * xr; l = nl; rr = nr; }
                if (fl) {   // transposed direct form II
                    const float yl = b0 * l + zL1; zL1 = b1 * l - a1 * yl + zL2; zL2 = b2 * l - a2 * yl;
                    const float yr = b0 * rr + zR1; zR1 = b1 * rr - a1 * yr + zR2; zR2 = b2 * rr - a2 * yr;
                    l = yl; rr = yr;
                }
                L[k] = l; R[k] = rr;
            }
        }
        if (!(std::fabs(zL1) < 1e18f) || !(std::fabs(zR1) < 1e18f)) { zL1 = zL2 = zR1 = zR2 = 0; }
        if (std::fabs(zL1) < 1e-25f) zL1 = 0; if (std::fabs(zL2) < 1e-25f) zL2 = 0; if (std::fabs(zR1) < 1e-25f) zR1 = 0; if (std::fabs(zR2) < 1e-25f) zR2 = 0;
    }
    // the scene's "env" (and, midi, the fades) of one clip; fpb: frames per beat
    void read(const JValue& c, double fpb, double rate, bool midi) {
        sr = rate;
        static const char* K[4] = {"vol", "pan", "cut", "res"};
        const JValue& e = c["env"];
        if (e.t == JValue::Object) for (int k = 0; k < 4; k++) {
            const JValue& a = e[K[k]]; if (a.t != JValue::Array) continue;
            for (const JValue& q : a.a) {
                if (q.t != JValue::Array || q.a.size() < 2) continue;
                const double b = q.a[0].num(0), v = q.a[1].num(0), cv = q.a.size() > 2 ? q.a[2].num(0) : 0;
                if (!std::isfinite(b) || !std::isfinite(v)) continue;
                P[k].push_back({b * fpb, (float)std::max(0.0, std::min(1.0, v)), (float)(std::isfinite(cv) ? std::max(-1.0, std::min(1.0, cv)) : 0), {}});
                for (size_t i = 3; i + 1 < q.a.size() && i < 7; i += 2) { const double w = q.a[i + 1].num(0); if (std::isfinite(w) && w > 0) { P[k].back().r.add((uint32_t)std::max(0.0, q.a[i].num(0)), std::min(1.0, w)); rnd = true; } }
            }
            std::stable_sort(P[k].begin(), P[k].end(), [](const Pt& x, const Pt& y) { return x.f < y.f; });
        }
        if (midi) {
            fi = std::max(0.0, c["fi"].num(0)) * fpb; fo = std::max(0.0, c["fo"].num(0)) * fpb;
            fade = fi > 0 || fo > 0;
            gain = (float)std::pow(10.0, std::max(-96.0, std::min(24.0, c["gain"].num(0))) / 20.0);
            ki = (float)std::max(0.05, std::min(20.0, c["ki"].num(1))); ko = (float)std::max(0.05, std::min(20.0, c["ko"].num(1)));
        }
    }
};

// a MIDI track's clip envelopes (sorted by start; one entry per clip once any clip has one): the latest-starting clip whose
// span (with its tail) holds a frame shapes it. Render thread, no allocation.
inline void clipEnvApply(std::vector<ClipEnv>& v, float* L, float* R, int Q, long pos, uint32_t pass) {
    int i = 0;
    while (i < Q) {
        const long f = pos + i;
        auto it = std::upper_bound(v.begin(), v.end(), f, [](long x, const ClipEnv& e) { return x < e.at; });
        long end = pos + Q;
        if (it != v.end()) end = std::min(end, it->at);
        if (it == v.begin()) { i = (int)(end - pos); continue; }
        ClipEnv& e = *(it - 1);
        const long stop = e.at + e.len + e.tail;
        if (f >= stop) { i = (int)(end - pos); continue; }
        end = std::min(end, stop);
        const int n = (int)(end - f);
        if (e.active()) e.process(L + i, R + i, n, f - e.at, pass);
        i += n;
    }
}
inline void clipEnvSort(std::vector<ClipEnv>& v) { std::stable_sort(v.begin(), v.end(), [](const ClipEnv& a, const ClipEnv& b) { return a.at < b.at; }); }

}  // namespace al
