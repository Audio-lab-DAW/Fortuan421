// task NB FX run 43 (3 Dec): Saturate ('sat', new, lane L's SND-16a N2) and the Drive ('drive', now on the same core with
// Model, Tone and Bias, B29 Q4) in the native engine. Written on the shared toolkit from the web version (index.html
// sndSatCore, v0.535): the same sound design, not bit for bit (streamline N5).
//   - up to three bands: a Linkwitz-Riley 4th-order split (two cascaded Butterworth biquads), the low band through the
//     allpass of the upper split so the bands add back flat; Drive is the same core with one band;
//   - ten models with closed-form antiderivatives (first-order ADAA): Tube, Tape, Soft, Rational (the old Drive curve),
//     Fuzz, Diode, Sine, Clip, Fold, Rectify; the input is scaled by g = 0.05 + 1.5 x Drive(%) and the result by
//     1 / model(g), so full scale in is full scale out; the curve does not stop at +-1;
//   - Hi-Fi (the page sends p._sq 'clean'): ADAA at 2x through the polyphase IIR halfband (the web kit's HB2, flt::Half);
//     the dry path goes through the same pair when the mix is under 100 %, so a part-wet mix stays phase-matched. No
//     latency to report (minimum-phase IIR, as the web version);
//   - Bias is an offset before the curve, a 3 Hz DC blocker follows every band, Tone a one-pole low pass on the wet sound
//     (off at 19.99 kHz and up), Level trims a band in dB, Output and the device wrapper's 'og' at the end;
//   - every knob glides per sample (8 ms one-pole): drive, level, the model's make-up, bias, mix, output, tone and the two
//     split frequencies (on a log scale, the crossover recomputed every 16 frames while it moves). A model switch keeps
//     the ADAA state consistent (F recomputed at the old input), so it does not click.
#pragma once
#include <cmath>
#include <string>
#include "device.h"
#include "dev_filt.h"   // flt::Half: the IIR halfband the Filter v2 already uses

namespace al {
namespace sat {

constexpr double PI = 3.141592653589793, LN2 = 0.6931471805599453, HP = PI / 2, TP = 2 / PI, DBG = 0.11512925464970229;
inline double T25() { static const double t = std::tanh(.25); return t; }
inline double lc(double x) { const double a = std::fabs(x); return a + std::log1p(std::exp(-2 * a)) - LN2; }

// the model's curve
inline double fN(int m, double x) {
    const double a = std::fabs(x);
    switch (m) {
        case 0: return std::tanh(x);
        case 1: return std::tanh(x + .25) - T25();
        case 2: return a >= 1 ? (x < 0 ? -1 : 1) : 1.5 * (x - x * x * x / 3);
        case 3: return x / (1 + a);
        case 4: { const double y = 1 - std::exp(-a); return x < 0 ? -y : y; }
        case 5: return x >= 0 ? 1 - std::exp(-x) : .5 * (std::exp(2 * x) - 1);
        case 6: return a >= 1 ? (x < 0 ? -1 : 1) : std::sin(HP * x);
        case 7: return x > 1 ? 1 : (x < -1 ? -1 : x);
        case 8: { const double p = x + 1, t = p - 4 * std::floor(p * .25); return t < 2 ? t - 1 : 3 - t; }
        case 9: return std::tanh(a);
    }
    return std::tanh(x);
}
// its antiderivative
inline double FN(int m, double x) {
    const double a = std::fabs(x);
    switch (m) {
        case 0: return lc(x);
        case 1: return lc(x + .25) - x * T25();
        case 2: return a <= 1 ? 1.5 * (.5 * x * x - x * x * x * x / 12) : .625 + a - 1;
        case 3: return a - std::log1p(a);
        case 4: return a + std::exp(-a) - 1;
        case 5: return x >= 0 ? x + std::exp(-x) - 1 : .25 * std::exp(2 * x) - .5 * x - .25;
        case 6: return a <= 1 ? -TP * std::cos(HP * x) : a - 1;
        case 7: return a <= 1 ? .5 * x * x : a - .5;
        case 8: { const double p = x + 1, t = p - 4 * std::floor(p * .25); if (t < 2) { const double u = t - 1; return .5 * u * u; } const double u = 3 - t; return 1 - .5 * u * u; }
        case 9: return x < 0 ? -lc(x) : lc(x);
    }
    return lc(x);
}
// 1 / the model's output at drive g: full scale in, full scale out
inline double norm(int m, double g) {
    double v;
    switch (m) {
        case 0: case 9: v = std::tanh(g); break;
        case 1: v = std::tanh(g + .25) - T25(); break;
        case 2: v = g < 1 ? 1.5 * (g - g * g * g / 3) : 1; break;
        case 3: v = g / (1 + g); break;
        case 4: case 5: v = 1 - std::exp(-g); break;
        case 6: v = g < 1 ? std::sin(HP * g) : 1; break;
        case 7: v = g < 1 ? g : 1; break;
        default: v = 1;
    }
    return v > 1e-6 ? 1 / v : 1;
}
inline int modelOf(const Params& p, const char* k, int dflt) {
    static const char* N[10] = {"tube", "tape", "soft", "rational", "fuzz", "diode", "sine", "clip", "fold", "rectify"};
    const JValue& v = p.at(k);
    if (v.t != JValue::String) return dflt;
    for (int i = 0; i < 10; i++) if (v.s == N[i]) return i;
    return 3;   // sndSatMi: an unknown name is Rational
}
// mkFxNode's wrapper gain p.og (dB), as shape::ogGain
inline double ogGain(const Params& p) { const double v = std::pow(10.0, p.orNum("og", 0) / 20); return std::fabs(1.0 - v) > 1e-4 ? v : 1.0; }
inline double fl(double v) { return v < 1e-30 && v > -1e-30 ? 0 : v; }

struct Bq {
    double z1 = 0, z2 = 0;
    double run(const double* c, double x) { const double y = c[0] * x + z1; z1 = c[1] * x - c[3] * y + z2; z2 = c[2] * x - c[4] * y; return y; }
    void flushAll() { z1 = fl(z1); z2 = fl(z2); }
};
inline void coef(double* o, bool hp, double fc, double sr) {
    const double w = 2 * PI * fc / sr, cw = std::cos(w), sw = std::sin(w), al = sw / (2 * .7071067811865476), a0 = 1 + al, k = hp ? (1 + cw) : (1 - cw);
    const double b0 = k * .5 / a0;
    o[0] = b0; o[1] = hp ? -k / a0 : k / a0; o[2] = b0; o[3] = -2 * cw / a0; o[4] = (1 - al) / a0;
}
struct Ad {   // first-order ADAA state of one band
    double x = 0, F = 0;
    double tick(int m, double u) {
        const double Fx = FN(m, u), d = u - x; double y;
        if (d > 1e-5 || d < -1e-5) y = (Fx - F) / d; else y = fN(m, .5 * (u + x));
        x = u; F = Fx; return y;
    }
};
struct Chan {
    Bq q[12]; Ad ad[3], ao[3]; flt::Half osU[3], osD[3], dU, dD; double dx[3] = {0, 0, 0}, dy[3] = {0, 0, 0}, tl = 0;
    void flushAll() {
        for (auto& z : q) z.flushAll();
        for (int b = 0; b < 3; b++) { osU[b].flushAll(); osD[b].flushAll(); dx[b] = fl(dx[b]); dy[b] = fl(dy[b]); }
        dU.flushAll(); dD.flushAll(); tl = fl(tl);
    }
};

struct Core : Processor {
    bool ownGain() const override { return true; }
    const bool one; const double sr;
    Chan ch[2];
    // targets and their glided values
    struct V { double t = 0, c = 0; };
    V g[3], cc[3], nn[3], bias, mix, out, lx1, lx2, tone;
    int m[3] = {0, 0, 0}, pm[3] = {0, 0, 0}, nb = 1; double xf[3] = {0, 0, 0}, xfStep = 0; bool hq = false, first = true, dirty = true;
    double a = 0, R = 0, co[4][5] = {{0}}, cx1 = -1, cx2 = -1; int cnt = 0;
    Core(RenderContext& c, bool one_) : one(one_), sr(c.sampleRate) { a = 1 - std::exp(-1 / (sr * .008)); xfStep = 1 / (.01 * sr); R = 1 - 2 * PI * 3 / sr; }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void targets() {
        const JValue& q = p.at("_sq");
        hq = q.t == JValue::String && q.s == "clean";
        double d[3], l[3]; int mm[3];
        if (one) {
            nb = 1; d[0] = p.nnNum("drive", 30); mm[0] = modelOf(p, "mode", 3); l[0] = 0; d[1] = d[2] = 0; l[1] = l[2] = 0; mm[1] = mm[2] = 0;
            mix.t = p.nnNum("mix", 100) / 100; out.t = 0;
        } else {
            nb = 3; const char* dk[3] = {"d1", "d2", "d3"}; const char* lk[3] = {"l1", "l2", "l3"}; const char* mk[3] = {"m1", "m2", "m3"};
            for (int b = 0; b < 3; b++) { d[b] = p.nnNum(dk[b], 20); l[b] = p.nnNum(lk[b], 0); mm[b] = modelOf(p, mk[b], 0); }
            mix.t = p.nnNum("mix", 100) / 100; out.t = p.nnNum("out", 0);
            const double x1 = std::min(800.0, std::max(40.0, p.nnNum("x1", 150)));
            const double x2 = std::min(12000.0, std::max(std::max(800.0, p.nnNum("x2", 2500)), x1 * 1.2));
            lx1.t = std::log(x1); lx2.t = std::log(x2);
        }
        for (int b = 0; b < 3; b++) {
            const double dd = std::min(100.0, std::max(0.0, d[b]));
            g[b].t = .05 + 1.5 * dd; cc[b].t = std::exp(std::min(12.0, std::max(-24.0, l[b])) * DBG) / (1 + dd / 60);
            nn[b].t = norm(mm[b], g[b].t);
            if (first) { m[b] = pm[b] = mm[b]; for (auto& c : ch) c.ad[b].F = FN(m[b], c.ad[b].x); }
            else if (mm[b] != m[b]) {   // a model switch crossfades from the old curve to the new one in 10 ms
                pm[b] = m[b]; m[b] = mm[b]; xf[b] = 1;
                for (auto& c : ch) { c.ao[b] = c.ad[b]; c.ad[b].F = FN(m[b], c.ad[b].x); }
            }
        }
        bias.t = 2 * std::min(1.0, std::max(-1.0, p.nnNum("bias", 0) / 100));
        mix.t = std::min(1.0, std::max(0.0, mix.t));
        out.t = std::exp(std::min(24.0, std::max(-24.0, out.t)) * DBG) * ogGain(p);
        tone.t = std::min(20000.0, std::max(500.0, p.nnNum("tone", 20000)));
        if (first) {
            for (V* v : {&g[0], &g[1], &g[2], &cc[0], &cc[1], &cc[2], &nn[0], &nn[1], &nn[2], &bias, &mix, &out, &lx1, &lx2, &tone}) v->c = v->t;
            first = false;
        }
    }
    void crossover() {
        const double f1 = std::exp(lx1.c), f2 = std::exp(lx2.c);
        if (f1 == cx1 && f2 == cx2) return;
        cx1 = f1; cx2 = f2;
        coef(co[0], false, f1, sr); coef(co[1], true, f1, sr); coef(co[2], false, f2, sr); coef(co[3], true, f2, sr);
    }
    void process(const float* L, const float* Rr, float* oL, float* oR, int n) override {
        if (dirty) { targets(); dirty = false; }
        if (nb == 3) crossover();
        const double A = a;
        for (int i = 0; i < n; i++) {
            for (int b = 0; b < nb; b++) { g[b].c += (g[b].t - g[b].c) * A; cc[b].c += (cc[b].t - cc[b].c) * A; nn[b].c += (nn[b].t - nn[b].c) * A; }
            bias.c += (bias.t - bias.c) * A; mix.c += (mix.t - mix.c) * A; out.c += (out.t - out.c) * A; tone.c += (tone.t - tone.c) * A;
            if (nb == 3) {
                const bool mv = std::fabs(lx1.t - lx1.c) > 1e-6 || std::fabs(lx2.t - lx2.c) > 1e-6;
                lx1.c += (lx1.t - lx1.c) * A; lx2.c += (lx2.t - lx2.c) * A;
                if (mv && (i & 15) == 0) crossover(); else if (!mv && (lx1.c != lx1.t || lx2.c != lx2.t)) { lx1.c = lx1.t; lx2.c = lx2.t; crossover(); }
            }
            for (int b = 0; b < nb; b++) if (xf[b] > 0) { xf[b] -= xfStep; if (xf[b] < 0) xf[b] = 0; }   // the model crossfade, once per frame
            const bool toneOn = tone.c < 19990;
            const double tc = toneOn ? 1 - std::exp(-2 * PI * tone.c / sr) : 1;
            const bool wetOn = mix.t > .0001 || mix.c > .0001, dryNeed = hq && (mix.t < .999 || mix.c < .999);
            for (int k = 0; k < 2; k++) {
                const double x = k ? (Rr ? Rr[i] : L[i]) : L[i];
                Chan& S = ch[k];
                double w = 0, dry = x, xb[3] = {x, 0, 0};
                if (nb == 3) {
                    const double lo = S.q[1].run(co[0], S.q[0].run(co[0], x)), hi1 = S.q[3].run(co[1], S.q[2].run(co[1], x));
                    xb[0] = S.q[5].run(co[2], S.q[4].run(co[2], lo)) + S.q[7].run(co[3], S.q[6].run(co[3], lo));
                    xb[1] = S.q[9].run(co[2], S.q[8].run(co[2], hi1));
                    xb[2] = S.q[11].run(co[3], S.q[10].run(co[3], hi1));
                    dry = xb[0] + xb[1] + xb[2];
                }
                for (int b = 0; b < nb; b++) {
                    const double u = g[b].c * xb[b] + bias.c; double y = 0;
                    if (wetOn) {
                        const double f = xf[b];
                        if (hq) {
                            double o0, o1; S.osU[b].up(u, o0, o1);
                            double p0 = S.ad[b].tick(m[b], o0), p1 = S.ad[b].tick(m[b], o1);
                            if (f > 0) { p0 = p0 + (S.ao[b].tick(pm[b], o0) - p0) * f; p1 = p1 + (S.ao[b].tick(pm[b], o1) - p1) * f; }
                            y = S.osD[b].down(p0, p1);
                        } else { y = S.ad[b].tick(m[b], u); if (f > 0) y += (S.ao[b].tick(pm[b], u) - y) * f; }
                    }
                    y *= nn[b].c * cc[b].c;
                    const double dy = y - S.dx[b] + R * S.dy[b]; S.dx[b] = y; S.dy[b] = dy; w += dy;
                }
                if (toneOn || S.tl != 0) { S.tl += tc * (w - S.tl); if (toneOn) w = S.tl; else S.tl = 0; }
                if (dryNeed) { double o0, o1; S.dU.up(dry, o0, o1); dry = S.dD.down(o0, o1); }
                const double y = (dry * (1 - mix.c) + w * mix.c) * out.c;
                (k ? oR : oL)[i] = (float)y;
            }
        }
        if (!std::isfinite(oL[n ? n - 1 : 0]) || !std::isfinite(oR[n ? n - 1 : 0])) {   // never let a NaN stick in the state
            for (auto& c : ch) c = Chan();
            for (int b = 0; b < 3; b++) for (auto& c : ch) c.ad[b].F = FN(m[b], 0);
            for (int i = 0; i < n; i++) oL[i] = oR[i] = 0;
        }
    }
    void flushTiny() override { for (auto& c : ch) c.flushAll(); }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"bands", (double)nb}, {"hq", hq ? 1.0 : 0.0}}; }
};

struct Saturate : Core { explicit Saturate(RenderContext& c) : Core(c, false) {} };
struct Drive : Core { explicit Drive(RenderContext& c) : Core(c, true) {} };

}  // namespace sat
}  // namespace al
