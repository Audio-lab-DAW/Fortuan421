// The Space reverb ('reverb', mkFxNode in index.html) on the engine core's interface (task NB-N3i). Fractals'
// "Plate reverb" return is one (decay 1 s, pre-delay 15 ms, damping 7 kHz, low cut 500 Hz, mix 100 %).
//
// Browser nodes, as the app builds them:
//   in (Gain 1) -> dry (Gain 1 - mix/200) -> out;  in -> pre (DelayNode, max 1 s) -> highpass (BiquadFilterNode)
//   -> ConvolverNode -> wet (Gain mix/100 * 1.4) -> out;  wet -> analyser (only listens)
//   set(): when decay (to 2 decimals) or damping (rounded) changes the impulse is made again (irBuf) and given to the
//   convolver (at once the first time and offline; while playing 120 ms later); every other value by .value.
//   mkFxNode's wrapper adds a GainNode for 'og'.
// The impulse (irBuf): two channels of filtered noise, len = floor(sr * (decay * 1.1 + .1)) frames, each sample
// y = (1 - a) * (RND() * 2 - 1) + a * y with a one-pole coefficient a that glides from 20 kHz down to the damping,
// times exp(-6.9 t / decay). RND() is the app's generator (apprandom.h), in JavaScript's doubles, Math.exp from the
// engine's copy of V8's maths (jsmath.h), each sample stored as a float.
// The ConvolverNode is convolver.h. The whole graph runs on the browser's render quanta (GridDevice): the
// convolver's stages take exactly one quantum per call; calls off that grid hold one quantum (addedLatency).
#pragma once
#include <cstdio>
#include "convolver.h"
#include "dev_shape.h"
#include "dev_tdelay.h"
#include "../../dsp/al_dsp_base.h"

namespace al {
namespace rvb {

// task NB defaults (4 Dec): a decay that is not a number or below zero (a scene without the knob) gave a length of NaN or
// below zero and crashed the engine (std::length_error): such a decay counts as 0, and at most 60 s of tail
inline size_t irLenOf(double sr, double dec) {
    const double s = sr * ((std::isfinite(dec) ? std::min(std::max(dec, 0.0), 54.5) : 0) * 1.1 + .1);
    return (size_t)std::floor(std::max(1.0, s));
}
// irBuf(c, dec, damp) in index.html
inline std::vector<std::vector<float>> irBuf(double sr, double dec, double damp, AppRandom& rnd) {
    const size_t len = irLenOf(sr, dec);
    std::vector<std::vector<float>> b(2, std::vector<float>(len));
    for (int ch = 0; ch < 2; ch++) {
        float* d = b[ch].data();
        double y = 0;
        for (size_t i = 0; i < len; i++) {
            const double t = (double)i / sr;
            const double fc = damp + (20000 - damp) * js::exp(-3 * t / dec);
            const double a = js::exp(-2 * js::PI * js::min(fc, sr * .45) / sr);
            const double r = rnd.next();
            y = (1 - a) * (r * 2 - 1) + a * y;
            d[i] = (float)(y * js::exp(-6.9 * t / dec) * (1 + (1 - a) * .5));
        }
    }
    return b;
}

// task NB FX run 41 (3 Dec): lane L's SND-15 Hi-Fi tail (sndRvIr): the same filtered noise from a fixed xorshift seed per side,
// a build-up (1 - exp(-t / 18 ms)) at the plain tail's energy, then 14 early reflections (4 ms + 7.5 ms k (1 + 0.35 r), the right
// 1.1 ms later, gain 3 rms 0.87^k, sign alternating by k + side, spread 1, 0.5, 0.2) and the energy scaled back again.
inline std::vector<std::vector<float>> irHiFi(double sr, double dec, double damp) {
    const size_t len = irLenOf(sr, dec);
    std::vector<std::vector<float>> b(2, std::vector<float>(len));
    for (int ch = 0; ch < 2; ch++) {
        uint32_t st = ch ? 5151u : 4141u;
        auto R = [&st]() { st ^= st << 13; st ^= st >> 17; st ^= st << 5; return st / 4294967296.0 * 2 - 1; };
        std::vector<double> d(len);
        double y = 0, e0 = 0;
        for (size_t i = 0; i < len; i++) {
            const double t = (double)i / sr, fc = damp + (20000 - damp) * std::exp(-3 * t / dec), a = std::exp(-2 * dsp::kPi * std::min(fc, sr * .45) / sr);
            y = (1 - a) * R() + a * y;
            const double v = y * std::exp(-6.9 * t / dec) * (1 + (1 - a) * .5);
            e0 += v * v; d[i] = v * (1 - std::exp(-t / .018));
        }
        double e1 = 0; for (double v : d) e1 += v * v;
        const double nz = std::sqrt(e0 / std::max(1e-12, e1)); for (double& v : d) v *= nz;
        const double pk = std::sqrt(e0 / std::max<double>(1, (double)len)) * 3;
        for (int k = 0; k < 14; k++) {
            const size_t j = (size_t)std::floor((.004 + .0075 * k * (1 + R() * .35) + (ch ? .0011 : 0)) * sr);
            if (j + 4 < len) { const double g = pk * std::pow(.87, k) * (((k + ch) & 1) ? -1 : 1) * (.8 + .2 * R()); d[j] += g; d[j + 1] += g * .5; d[j + 2] += g * .2; }
        }
        double e2 = 0; for (double v : d) e2 += v * v;
        const double q = std::sqrt(e0 / std::max(1e-12, e2));
        for (size_t i = 0; i < len; i++) b[ch][i] = (float)(d[i] * q);
    }
    return b;
}

// Number.prototype.toFixed(2): the decimal nearest the exact value, the larger one on a tie
inline std::string toFixed2(double x) {
    if (!std::isfinite(x) || std::fabs(x) >= 1e21) { char b[64]; snprintf(b, sizeof b, "%.17g", x); return b; }
    char buf[512];
    snprintf(buf, sizeof buf, "%.60f", std::fabs(x));   // the exact binary value in decimal (glibc and Apple's libc)
    std::string s(buf);
    const size_t dot = s.find('.');
    std::string ip = s.substr(0, dot), fp = s.substr(dot + 1);
    const bool up = fp[2] >= '5';   // past half or exactly half: up (on a tie toFixed picks the larger n)
    std::string digits = ip + fp.substr(0, 2);
    if (up) {
        int i = (int)digits.size() - 1;
        while (i >= 0) { if (digits[i] == '9') { digits[i] = '0'; i--; } else { digits[i]++; break; } }
        if (i < 0) digits.insert(digits.begin(), '1');
    }
    std::string r = digits.substr(0, digits.size() - 2) + "." + digits.substr(digits.size() - 2);
    const bool zero = r.find_first_not_of("0.") == std::string::npos;
    return (x < 0 && !zero ? "-" : "") + r;
}

struct SpaceReverb : shape::GridDevice {
    bool ownGain() const override { return true; }
    unsigned Q;
    double tailSleepSec() const override { return 3; }   // task NB 1.21 (perf row 34): no call once the impulse has rung out (pre-delay is under 1 s)
    std::unique_ptr<cr::DelayLine> pre[2];
    cr::BiquadNode hp;
    std::unique_ptr<cr::Reverb> cv;
    AppRandom* rnd_;   // the context's generator when the device was made (the app draws the impulse at set())
    std::unique_ptr<AppRandom> ownRnd;
    std::string key;
    float gDry = 1, gWet = 1, gOg = 1;
    double setFrame = 0;
    bool built = false;
    size_t irLen = 0;
    double pDuck = 0, dEnv = 0, dG = 1;   // SND-15 Duck (run 41)
    std::vector<float> a_, b_, c_, d_, e_, f_;
    // task NB knob glides (API-43): Mix and Out glide per sample (about 10 ms); a new Decay or Damp impulse crossfades from the
    // old convolver over 120 ms (equal power) instead of switching; a change during a crossfade waits for it to end
    std::unique_ptr<cr::Reverb> cvOld;
    size_t xfPos = 0, xfLen = 0;
    bool pendIr = false;
    double gwC = 0, gdC = 0, goC = 0; bool gOn = false;
    std::vector<float> g_, h_;

    explicit SpaceReverb(RenderContext& c) : GridDevice(c, (unsigned)std::max(1, c.quantum)), Q((unsigned)std::max(1, c.quantum)), hp(c.sampleRate), rnd_(c.appRandom) {
        hp.setType(cr::BiquadType::Highpass);
        for (auto& d : pre) d.reset(new cr::DelayLine(1, (float)c.sampleRate, Q));
        for (auto* v : {&a_, &b_, &c_, &d_, &e_, &f_, &g_, &h_}) v->assign(Q, 0.f);
    }
    AppRandom& rnd() {
        if (rnd_) return *rnd_;
        if (!ownRnd) ownRnd.reset(new AppRandom());
        return *ownRnd;
    }
    void apply() {
        const double dec = p.num("decay"), damp = p.num("damp");
        const bool hq = p.at("_sq").t == JValue::String && p.at("_sq").s == "clean";
        const std::string k = toFixed2(dec) + "/" + std::to_string((long long)js::round(damp)) + (hq ? "/h" : "");
        if (k != key) {
            if (cvOld) pendIr = true;   // task NB knob glides: one crossfade at a time
            else {
                key = k; pendIr = false;
                const auto ir = hq ? irHiFi(ctx.sampleRate, dec, damp) : irBuf(ctx.sampleRate, dec, damp, rnd());
                irLen = ir[0].size();
                if (cv) { cvOld = std::move(cv); xfPos = 0; xfLen = (size_t)std::max(1.0, std::round(.12 * ctx.sampleRate)); }
                cv.reset(new cr::Reverb(ir, (float)ctx.sampleRate, Q));
            }
        }
        const double now = std::floor(ctx.currentFrame / Q) * Q;
        // SND-15 pre-delay sync: a note length at the song's tempo, at most 1 s; 'free' (or none) = the knob
        double pd = p.nnNum("predelay", 0) / 1000;
        { const JValue& ps = p.at("psync"); if (ps.t == JValue::String && ps.s != "free") { const double m = tdl::TDelay::syncs(ps.s); if (m > 0) pd = std::min(1.0, m * 60 / std::max(1.0, double(ctx.bpm))); } }
        for (auto& d : pre) d->setDelayTime(pd);
        { const double dk = p.nnNum("duck", 0) / 100; pDuck = std::isfinite(dk) ? std::min(1.0, std::max(0.0, dk)) : 0; }
        hp.setFrequency(p.num("lowcut"));
        gWet = (float)(p.num("mix") / 100 * 1.4);
        gDry = (float)(1 - p.num("mix") / 200);
        setFrame = now;
        gOg = shape::ogGain(p);
    }
    void ensure() override { if (!built) { built = true; apply(); } }
    void set(const JValue& np) override { Processor::set(np); built = true; apply(); }
    bool keepsMono() const override { return false; }   // the convolver's output is stereo

    void block(float* L, float* R, double frame) override {
        const bool sa = std::floor(frame / Q) == std::floor(setFrame / Q);
        const bool mono = monoIn;
        const int nch = mono ? 1 : 2;
        float* in[2] = {L, R};
        float* dly[2] = {a_.data(), b_.data()};
        float* hpo[2] = {c_.data(), d_.data()};
        // in (Gain 1) copies; pre (DelayNode) -> highpass
        for (int k = 0; k < nch; k++) pre[k]->process(in[k], dly[k], (int)Q, 0);
        hp.process(dly, hpo, nch, (int)Q);
        // the ConvolverNode (no impulse: a silent output)
        bool cvOn = (bool)cv;
        if (cv) cv->process(hpo[0], hpo[mono ? 0 : 1], mono, e_.data(), f_.data(), Q);
        else { std::fill(e_.begin(), e_.end(), 0.f); std::fill(f_.begin(), f_.end(), 0.f); }
        if (cvOld) {   // task NB knob glides: the old impulse fades out, the new one in
            cvOld->process(hpo[0], hpo[mono ? 0 : 1], mono, g_.data(), h_.data(), Q);
            for (size_t i = 0; i < Q; i++) {
                const double t = std::min(1.0, (double)(xfPos + i) / (double)xfLen), a = std::sin(t * 1.5707963267948966), b = std::cos(t * 1.5707963267948966);
                e_[i] = (float)(e_[i] * a + g_[i] * b); f_[i] = (float)(f_[i] * a + h_[i] * b);
            }
            xfPos += Q;
            if (xfPos >= xfLen) { cvOld.reset(); if (pendIr) apply(); }
        }
        // wet, dry, out: dry.connect(out) first, then wet.connect(out); a mono dry is up-mixed (copied to both sides)
        if (!gOn) { gOn = true; gwC = gWet; gdC = gDry; goC = gOg; }
        const double gk = 1 - std::exp(-1000.0 / (10 * ctx.sampleRate));
        const bool glW = gwC != (double)gWet, glD = gdC != (double)gDry, glO = goC != (double)gOg;
        auto glide = [&](double& c, float t, float* a, float* b, const float* ia, const float* ib, size_t n) {   // in place or in -> out, both sides
            for (size_t i = 0; i < n; i++) { const double d = (double)t - c; c = (d > 1e-7 || d < -1e-7) ? c + gk * d : t; a[i] = (float)(ia[i] * c); if (b) b[i] = (float)(ib[i] * c); }
        };
        bool wOn;
        if (glW && cvOn) { glide(gwC, gWet, e_.data(), f_.data(), e_.data(), f_.data(), Q); wOn = true; }
        else {
            wOn = tdl::TDelay::gain(gWet, e_.data(), cvOn, e_.data(), Q, sa);
            tdl::TDelay::gain(gWet, f_.data(), cvOn, f_.data(), Q, sa);
            if (glW) gwC = gWet;
        }
        if (wOn && (pDuck > 0 || dG < .99999)) {   // SND-15 Duck: the Echo's (dry peak 3 / 250 ms, gain 1 - duck min(1, 3 env), 2 ms)
            const double sr = ctx.sampleRate, ca = std::exp(-1 / (.003 * sr)), cr = std::exp(-1 / (.25 * sr)), cg = std::exp(-1 / (.002 * sr));
            for (size_t i = 0; i < Q; i++) {
                const double xa = std::fabs((double)L[i]), xb = std::fabs((double)(mono ? L[i] : R[i])), m = xa > xb ? xa : xb;
                dEnv = m > dEnv ? dEnv * ca + m * (1 - ca) : dEnv * cr + m * (1 - cr);
                const double t = 1 - pDuck * std::min(1.0, dEnv * 3); dG = t + (dG - t) * cg;
                e_[i] = (float)(e_[i] * dG); f_[i] = (float)(f_[i] * dG);
            }
            if (dEnv < 1e-30) dEnv = 0;
        } else if (pDuck == 0) { dEnv = 0; dG = 1; }
        float* dry[2] = {a_.data(), b_.data()};
        bool dOn;
        if (glD) {
            glide(gdC, gDry, dry[0], mono ? nullptr : dry[1], L, R, Q); dOn = true;
            if (mono) std::copy(dry[0], dry[0] + Q, dry[1]);
        } else {
            dOn = tdl::TDelay::gain(gDry, L, true, dry[0], Q, sa);
            if (!mono) tdl::TDelay::gain(gDry, R, true, dry[1], Q, sa); else std::copy(dry[0], dry[0] + Q, dry[1]);
        }
        shape::sum2(dry[0], dOn, e_.data(), wOn, L, (int)Q);
        shape::sum2(dry[1], dOn, f_.data(), wOn, R, (int)Q);
        if (glO) glide(goC, gOg, L, R, L, R, Q);
        else { shape::gainNode(gOg, L, L, (int)Q); shape::gainNode(gOg, R, R, (int)Q); }
    }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"addedLatency", (double)addedLatency()}, {"irFrames", (double)irLen}, {"stages", cv ? (double)cv->stages() : 0.0},
                {"scale", cv ? (double)cv->scale() : 0.0}};
    }
};

}  // namespace rvb
}  // namespace al
