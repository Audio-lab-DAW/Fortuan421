// task NB FX run 44 (3 Dec): the Convolution Reverb ('conv', ND('conv') in index.html) in the native engine, with lane L's
// SND-15 True stereo. Written on the engine's ConvolverNode port (convolver.h, the Space reverb's) from the web version's code:
//   genIR(sr, p)   the generated impulse: per side filtered noise (irRng seeds 12345 / 67890) under a decay envelope with an
//                  attack, a low pass that falls with time, a one-pole low cut, the room type's early reflections (IRT), the
//                  spring's wobble, Width as mid/side, the pre-delay as leading silence, normalised by energy
//   sndCvTs(...)   True stereo: four responses L->L (g), R->L (g/2), L->R (g/2), R->R (g), g = 1/sqrt(1.25); the
//                  convolver adds the two virtual sources (Chromium's reverb.cc case 4 -> 2) and halves its normalisation
//   node           in -> ConvolverNode (normalize on) -> wet (sin(mix pi/2) * out dB * 1.6); in -> dry (cos(mix pi/2))
// Not as the web: a knob that shapes the impulse (type, decay, pre-delay, size, damping, low cut, width, True stereo) makes
// a new impulse 120 ms after the last change while sound plays (the web: 140 ms) and the old and new tails crossfade over
// 20 ms (the web swaps the buffer); mix and out glide over 8 ms (the web sets .value). A user impulse file ('Load IR file…')
// is not in the project, so the engine plays the generated space instead (meter 'fileIR' = 1).
#pragma once
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "convolver.h"
#include "dev_shape.h"
#include "params.h"
#include "../../dsp/al_dsp_base.h"

namespace al {
namespace cvr {

struct IRType { double rt; int er; double att, dn, br; int sp; };
inline IRType irType(const std::string& t) {
    if (t == "room") return {.55, 14, .004, .7, 1, 0};
    if (t == "plate") return {1, 0, .002, 1, 1.25, 0};
    if (t == "chamber") return {.8, 11, .01, .8, .95, 0};
    if (t == "cathedral") return {1.4, 7, .04, .85, .8, 0};
    if (t == "spring") return {.9, 0, .001, .5, .9, 1};
    if (t == "ambient") return {1.2, 0, .25, 1, .85, 0};
    if (t == "tile") return {.7, 18, .002, .7, 1.4, 0};
    return {1, 9, .02, .9, .9, 0};   // hall (and anything unknown)
}

struct IrRng {   // irRng(s): xorshift32 -> [-1, 1)
    uint32_t a;
    explicit IrRng(uint32_t s) : a(s ? s : 1) {}
    double operator()() { a ^= a << 13; a ^= a >> 17; a ^= a << 5; return a / 4294967296.0 * 2 - 1; }
};

struct IRSet { std::string type; double decay, pdel, size, damp, lowcut, width; bool ts; };

// genIR(sr, p) in index.html, then sndCvTs when True stereo is on: 2 or 4 responses
inline std::vector<std::vector<float>> genIR(double sr, const IRSet& s) {
    const double TAU = 2 * dsp::kPi;
    const IRType T = irType(s.type);
    const double dec = std::min(14.0, std::max(.2, s.decay)), len = std::min(15.0, dec * 1.1 + .1);
    const size_t N = (size_t)std::floor(len * sr), pre = (size_t)std::floor(std::max(0.0, s.pdel) / 1000 * sr), tot = N + pre;
    const double size = s.size / 100, W = s.width / 100, damp = std::max(800.0, s.damp > 0 ? s.damp : 9000), lc = std::max(20.0, s.lowcut > 0 ? s.lowcut : 120);
    const double hpc = 1 - std::exp(-TAU * lc / sr), att = std::max(.0005, T.att * (.5 + size)), ks = std::pow(10, -3 / dec);
    std::vector<std::vector<float>> out(2, std::vector<float>(tot, 0.f));
    IrRng R[2] = {IrRng(12345), IrRng(67890)};
    const double kStep = std::pow(ks, 1 / sr), aStep = std::exp(-1 / (att * sr)), fStep = std::pow(.5, 1 / (sr * dec * .4 / T.br));
    for (int c = 0; c < 2; c++) {
        double lp = 0, hp = 0, kt = 1, at = 1, ft = 1;   // ks^t, exp(-t/att), .5^(t/(dec .4/br)) kept by multiplying
        IrRng& rr = R[c];
        float* o = out[c].data() + pre;
        for (size_t i = 0; i < N; i++) {
            const double t = i / sr, fc = std::max(500.0, damp * ft), a = 1 - std::exp(-TAU * fc / sr);
            lp += a * (rr() - lp);
            double y = lp * kt * (1 - at) * (T.sp ? (1 + std::sin(TAU * 28 * t + std::sin(TAU * 3 * t) * 2) * .35) : 1);
            hp += hpc * (y - hp); y -= hp;
            o[i] = (float)y;
            kt *= kStep; at *= aStep; ft *= fStep;
        }
        for (int k = 0; k < T.er; k++) {
            const double r1 = rr(), r2 = rr();
            const size_t dly = (size_t)std::floor(std::max(0.0, (.003 + (.003 + size * .03) * k * (1 + r1 * .4) + r2 * .002) * sr));
            const double g = std::pow(.82, k * .55) * (rr() > 0 ? 1 : -1);
            if (pre + dly < tot) out[c][pre + dly] += (float)(g * .9);
        }
    }
    if (W < 1) for (size_t i = 0; i < tot; i++) { const float m = (out[0][i] + out[1][i]) / 2, sd = (out[0][i] - out[1][i]) / 2; out[0][i] = (float)(m + sd * W); out[1][i] = (float)(m - sd * W); }
    double e = 0; for (size_t i = 0; i < tot; i++) e += (double)out[0][i] * out[0][i] + (double)out[1][i] * out[1][i];
    const double nrm = 1 / std::sqrt(std::max(1e-9, e)) * std::sqrt(sr / 48000) * .8;
    for (auto& ch : out) for (float& v : ch) v = (float)(v * nrm);
    if (!s.ts) return out;
    const double g = 1 / std::sqrt(1.25);   // sndCvTs: [L g, R g/2, L g/2, R g] in Chromium's order L->L, L->R ... see process4
    std::vector<std::vector<float>> q(4, std::vector<float>(tot));
    for (size_t i = 0; i < tot; i++) { q[0][i] = (float)(out[0][i] * g); q[1][i] = (float)(out[1][i] * g * .5); q[2][i] = (float)(out[0][i] * g * .5); q[3][i] = (float)(out[1][i] * g); }
    return q;
}

struct ConvReverb : shape::GridDevice {
    bool ownGain() const override { return true; }
    unsigned Q;
    double tailSleepSec() const override { return 3; }   // task NB 1.21 (perf row 34): no call once the impulse has rung out (pre-delay is under 1 s)
    std::unique_ptr<cr::Reverb> cv, old;
    std::string key, pendKey;
    IRSet pend{};
    double changedAt = -1;   // the frame the impulse's knobs last changed (a rebuild waits 120 ms after it)
    size_t irLen = 0, xf = 0, xfLen = 0;
    bool built = false, fileIR = false, ts = false;
    double gDry = 1, gWet = 0, tDry = 1, tWet = 0, gK = 0;
    std::vector<float> a_, b_, c_, d_, e_, f_, g_, h_;

    explicit ConvReverb(RenderContext& c) : GridDevice(c, (unsigned)std::max(1, c.quantum)), Q((unsigned)std::max(1, c.quantum)) {
        for (auto* v : {&a_, &b_, &c_, &d_, &e_, &f_, &g_, &h_}) v->assign(Q, 0.f);
        gK = std::exp(-1 / (.002 * c.sampleRate));   // 2 ms one-pole: settled (-80 dB) in about 9 ms
    }
    static double fin(double v, double d) { return std::isfinite(v) ? v : d; }
    IRSet readSet() const {
        IRSet s;
        const JValue& t = p.at("type"); s.type = t.t == JValue::String ? t.s : "hall";
        s.decay = fin(p.nnNum("decay", 2.4), 2.4); s.pdel = fin(p.nnNum("pdel", 10), 10); s.size = fin(p.nnNum("size", 50), 50);
        s.damp = fin(p.nnNum("damp", 9000), 9000); s.lowcut = fin(p.nnNum("lowcut", 120), 120); s.width = fin(p.nnNum("width", 100), 100);
        const JValue& v = p.at("ts"); s.ts = v.t == JValue::Bool ? v.b : (v.t == JValue::Number ? v.n != 0 : false);
        return s;
    }
    static std::string keyOf(const IRSet& s) {
        char b[256]; snprintf(b, sizeof b, "%s/%.4f/%.3f/%.3f/%.2f/%.2f/%.3f/%d", s.type.c_str(), s.decay, s.pdel, s.size, s.damp, s.lowcut, s.width, s.ts ? 1 : 0);
        return b;
    }
    void build(const IRSet& s, const std::string& k, bool fade) {
        const auto ir = genIR(ctx.sampleRate, s);
        irLen = ir[0].size(); ts = s.ts; key = k;
        std::unique_ptr<cr::Reverb> nv(new cr::Reverb(ir, (float)ctx.sampleRate, Q, true, 0, 32768));
        if (fade && cv) { old = std::move(cv); xfLen = (size_t)std::max<double>(Q, std::floor(.02 * ctx.sampleRate)); xf = 0; }
        else { old.reset(); xfLen = 0; }
        cv = std::move(nv);
    }
    void apply(bool first) {
        const IRSet s = readSet();
        const std::string k = keyOf(s);
        const JValue& src = p.at("src"); fileIR = src.t == JValue::String && src.s == "file";
        if (first || !cv) build(s, k, false);
        else if (k != key) { pend = s; pendKey = k; changedAt = ctx.currentFrame; }
        else changedAt = -1;
        const double m = std::min(100.0, std::max(0.0, fin(p.nnNum("mix", 30), 30))) / 100, og = fin(p.nnNum("out", 0), 0);
        tDry = std::cos(m * dsp::kPi / 2);
        tWet = std::sin(m * dsp::kPi / 2) * std::pow(10, og / 20) * 1.6 * shape::ogGain(p);
        tDry *= shape::ogGain(p);
        if (first) { gDry = tDry; gWet = tWet; }
    }
    void ensure() override { if (!built) { built = true; apply(true); } }
    void set(const JValue& np) override { const bool first = !built; Processor::set(np); built = true; apply(first); }
    bool keepsMono() const override { return false; }

    void run(cr::Reverb& r, const float* iL, const float* iR, bool mono, float* oL, float* oR) {
        if (r.responses() == 4) r.process4(iL, iR, mono, oL, oR, g_.data(), h_.data(), Q);
        else r.process(iL, iR, mono, oL, oR, Q);
    }
    void block(float* L, float* R, double frame) override {
        if (changedAt >= 0 && frame - changedAt >= .12 * ctx.sampleRate) { changedAt = -1; build(pend, pendKey, true); }
        const bool mono = monoIn;
        const float* iR = mono ? L : R;
        if (cv) run(*cv, L, iR, mono, e_.data(), f_.data()); else { std::fill(e_.begin(), e_.end(), 0.f); std::fill(f_.begin(), f_.end(), 0.f); }
        if (old) {
            run(*old, L, iR, mono, c_.data(), d_.data());
            for (unsigned i = 0; i < Q; i++) {
                const double w = std::min(1.0, (double)(xf + i) / xfLen), a = std::sin(w * dsp::kPi / 2), b = std::cos(w * dsp::kPi / 2);
                e_[i] = (float)(e_[i] * a + c_[i] * b); f_[i] = (float)(f_[i] * a + d_[i] * b);
            }
            xf += Q; if (xf >= xfLen) old.reset();
        }
        if (std::fabs(gDry - tDry) < 1e-7) gDry = tDry;
        if (std::fabs(gWet - tWet) < 1e-7) gWet = tWet;
        for (unsigned i = 0; i < Q; i++) {
            gDry = tDry + (gDry - tDry) * gK; gWet = tWet + (gWet - tWet) * gK;
            const float dl = L[i], dr = mono ? L[i] : R[i];
            L[i] = (float)(dl * gDry + e_[i] * gWet);
            R[i] = (float)(dr * gDry + f_[i] * gWet);
        }
    }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"addedLatency", (double)addedLatency()}, {"irFrames", (double)irLen}, {"trueStereo", ts ? 1.0 : 0.0}, {"fileIR", fileIR ? 1.0 : 0.0},
                {"stages", cv ? (double)cv->stages() : 0.0}};
    }
};

}  // namespace cvr
}  // namespace al
