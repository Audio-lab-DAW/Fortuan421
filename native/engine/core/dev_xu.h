// task NP 16 (lane V, 5 Dec): user devices in 421Brain. A device file (.audiolabdevice, tasks XT-EX3 to EX5) is a small
// graph of blocks (gain, delay, filter, drive, pan, comp, reverb, lfo) and wires; the page plays it with browser nodes
// (xtDvBuild) behind its safety stage (the 'al-xtsg' worklet). Here the same graph runs natively, device type "xu".
//
// What the page sends (page block 'task NP 16', npXuFx): p = {
//   g:  the structure as JSON text {"b":[[type, mode or shape], ...], "w":[[from, to, param], ...]} (from -1 = the device's
//       input, to -2 = its output, param "" = the block's input, else the setting an lfo moves: gain, time, freq, q, pan),
//   v:  every block's settings in a fixed order per type (below), ALREADY worked out by the page from the file's formulas
//       ("$time / 1000") and clamped to the block's range, so this engine has no formula evaluator and runs no user text,
//   rs: a counter the page raises when Reset safety is pressed }.
// Settings per type: gain [gain], delay [time s], filter [freq Hz, q, gain dB], drive [amount], pan [pan], comp [threshold dB,
// ratio, attack s, release s], reverb [size s], lfo [rate Hz, depth].
//
// How it runs: on whole blocks of 128 frames (shape::GridDevice), like the browser's render quanta. Blocks run in the order
// of their wires; a delay inside a feedback loop gives its output first (at least 128 frames late, as a DelayNode in a
// cycle in the browser) and takes its input at the end of the block, so every loop runs (the checker allows no loop
// without a delay). Knob changes glide (20 ms, the page's setTargetAtTime); an lfo adds osc x depth to the setting it is
// wired to, per frame. The filter is Chromium's biquad (biquad.h), the comp Chromium's DynamicsCompressor (dyncomp.h,
// the browser's default knee 30 dB), the reverb Chromium's ConvolverNode (convolver.h) on the page's own seeded tail
// (xtDvIR: the same xorshift numbers), the drive tanh(k x) / tanh(k) with k = 1 + amount x 0.4, 2x oversampled.
// Close in sound, not bit for bit (streamline N1: devices need to work and sound good).
//
// The safety stage (XT_SG, the 'al-xtsg' worklet) is ported line by line and ALWAYS runs on the output: broken numbers
// become silence, a limiter at -1 dB (instant attack, 60 ms release, a hard clamp), an auto-mute (above +12 dB for 50 ms ->
// muted 1.5 s; 3 within 10 s -> held until Reset safety), a 10 ms fade in. meters(): gr, nan, trips, muted, held.
// Written for Fortuan 4:2:1; no third-party code.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>
#include "../../dsp/al_oversample.h"
#include "biquad.h"
#include "convolver.h"
#include "dev_shape.h"
#include "device.h"
#include "dyncomp.h"
#include "json_value.h"
#include "xu_safety.h"
#include "np_sg_out.h"   // task NP 21: the frame's read-outs go to the page

namespace al {
namespace xu {

enum Ty { GAIN, DELAY, FILTER, DRIVE, PAN, COMP, REVERB, LFO, NONE };
inline Ty tyOf(const std::string& s) {
    static const char* N[] = {"gain", "delay", "filter", "drive", "pan", "comp", "reverb", "lfo"};
    for (int i = 0; i < 8; i++) if (s == N[i]) return (Ty)i;
    return NONE;
}
inline int nVals(Ty t) { static const int K[] = {1, 1, 3, 1, 1, 4, 1, 2, 0}; return K[t]; }
// the settings an lfo may move (XT_DV.TARGET): index into the block's values
inline int targetOf(Ty t, const std::string& p) {
    if (t == GAIN && p == "gain") return 0;
    if (t == DELAY && p == "time") return 0;
    if (t == FILTER) { if (p == "freq") return 0; if (p == "q") return 1; if (p == "gain") return 2; }
    if (t == PAN && p == "pan") return 0;
    return -1;
}

// the page's xtDvIR: a seeded noise tail, (1 - i/n)^2.6 x 0.5, two channels from one xorshift
inline std::vector<std::vector<float>> irOf(double sr, double sec) {
    const size_t n = (size_t)std::floor(sr * sec);
    std::vector<std::vector<float>> ir(2, std::vector<float>(std::max<size_t>(1, n), 0.f));
    uint32_t s = 0x2545F491u;
    for (int ch = 0; ch < 2; ch++)
        for (size_t i = 0; i < n; i++) {
            s ^= s << 13; s ^= s >> 17; s ^= s << 5;
            ir[ch][i] = (float)(((double)s / 2147483648.0 - 1) * std::pow(1 - (double)i / n, 2.6) * .5);
        }
    return ir;
}

// Safety (XT_SG's worklet) moved to xu_safety.h (task NP 20: the script instrument uses it too)

struct XuDevice : shape::GridDevice {
    static constexpr int Q = 128;
    struct Wire { int from, to, par; };
    struct Blk {
        Ty t = NONE; std::string mode;
        double tgt[4] = {0, 0, 0, 0}, cur[4] = {0, 0, 0, 0};
        std::vector<float> oL = std::vector<float>(Q, 0.f), oR = std::vector<float>(Q, 0.f), iL = std::vector<float>(Q, 0.f), iR = std::vector<float>(Q, 0.f);
        std::vector<int> mods[4];     // lfo blocks wired to each setting
        bool loopDelay = false;
        std::vector<float> rL, rR; size_t w = 0;   // delay ring
        std::unique_ptr<cr::BiquadNode> bq;
        std::unique_ptr<cr::DynamicsCompressor> cp;
        std::unique_ptr<cr::Reverb> rv; double rvSize = -1;
        dsp::Oversample2x<8> os[2];
        double ph = 0;   // lfo phase, cycles
    };
    std::vector<Blk> B;
    std::vector<Wire> W;
    std::vector<int> order;   // non-lfo blocks that are not loop delays, in wire order
    std::string gs_;
    double rs_ = 0;
    bool built = false;
    Safety sg;
    std::vector<float> mod_ = std::vector<float>(Q, 0.f), tL_ = std::vector<float>(Q, 0.f), tR_ = std::vector<float>(Q, 0.f);

    npsg::Reporter rep;   // task NP 21
    explicit XuDevice(RenderContext& c) : GridDevice(c, (unsigned)Q) { sg.prepare(c.sampleRate); rep.prepare(c.sampleRate); }
    bool keepsMono() const override { return false; }
    void ready() override { built = true; apply(); }
    void ensure() override { if (!built) { built = true; apply(); } }
    void set(const JValue& np) override { Processor::set(np); built = true; apply(); }
    std::vector<std::pair<std::string, double>> meters() const override {
        return {{"gr", sg.grSeen}, {"nan", (double)sg.nan}, {"trips", (double)sg.nTrips}, {"muted", (sg.mute > 0 || sg.held) ? 1.0 : 0.0}, {"held", sg.held ? 1.0 : 0.0}, {"blocks", (double)B.size()}};
    }

    void structure(const std::string& gs) {
        gs_ = gs; B.clear(); W.clear(); order.clear();
        JValue g; std::string err;
        if (!parseJson(gs, g, err) || g.t != JValue::Object) return;
        const JValue& bl = g["b"]; const JValue& wl = g["w"];
        if (bl.t != JValue::Array || bl.a.size() > 24) return;
        B.resize(bl.a.size());
        const double sr = ctx.sampleRate;
        for (size_t i = 0; i < bl.a.size(); i++) {
            const JValue& e = bl.a[i]; Blk& b = B[i];
            if (e.t != JValue::Array || e.a.empty()) continue;
            b.t = tyOf(e.a[0].str()); b.mode = e.a.size() > 1 ? e.a[1].str() : "";
            if (b.t == DELAY) { const size_t n = (size_t)std::ceil(2.05 * sr) + 2 * Q + 4; b.rL.assign(n, 0.f); b.rR.assign(n, 0.f); }
            if (b.t == FILTER) { b.bq.reset(new cr::BiquadNode(sr)); cr::BiquadType bt = cr::BiquadType::Lowpass; cr::biquadTypeOf(b.mode, bt); b.bq->setType(bt); }
            if (b.t == COMP) b.cp.reset(new cr::DynamicsCompressor((float)sr));
        }
        if (wl.t == JValue::Array)
            for (const JValue& e : wl.a) {
                if (e.t != JValue::Array || e.a.size() < 2 || W.size() >= 64) continue;
                const int a = (int)e.a[0].num(-9), t = (int)e.a[1].num(-9); const std::string par = e.a.size() > 2 ? e.a[2].str() : "";
                if (a != -1 && (a < 0 || a >= (int)B.size())) continue;
                if (t != -2 && (t < 0 || t >= (int)B.size())) continue;
                if (!par.empty()) {
                    if (t < 0 || a < 0 || B[a].t != LFO) continue;   // only an lfo moves a setting here (the page warns about others)
                    const int k = targetOf(B[t].t, par); if (k < 0) continue;
                    B[t].mods[k].push_back(a); continue;
                }
                if (a >= 0 && B[a].t == LFO) continue;
                if (t >= 0 && B[t].t == LFO) continue;
                W.push_back({a, t, -1});
            }
        // a delay inside a loop: reachable from itself through audio wires
        const int n = (int)B.size();
        for (int d = 0; d < n; d++) {
            if (B[d].t != DELAY) continue;
            std::vector<char> seen(n, 0); std::vector<int> st{d};
            while (!st.empty()) { const int u = st.back(); st.pop_back(); for (const Wire& w : W) if (w.from == u && w.to >= 0) { if (w.to == d) B[d].loopDelay = true; if (!seen[w.to]) { seen[w.to] = 1; st.push_back(w.to); } } }
        }
        // the order: Kahn on the audio wires, loop delays and lfos are sources (worked out before)
        std::vector<int> indeg(n, 0);
        auto counted = [&](int u) { return u >= 0 && B[u].t != LFO && !B[u].loopDelay; };
        for (const Wire& w : W) if (w.to >= 0 && counted(w.to) && counted(w.from)) indeg[w.to]++;
        std::vector<int> q; for (int i = 0; i < n; i++) if (counted(i) && !indeg[i]) q.push_back(i);
        std::vector<char> done(n, 0);
        for (size_t k = 0; k < q.size(); k++) {
            const int u = q[k]; order.push_back(u); done[u] = 1;
            for (const Wire& w : W) if (w.from == u && w.to >= 0 && counted(w.to) && --indeg[w.to] == 0) q.push_back(w.to);
        }
        for (int i = 0; i < n; i++) if (counted(i) && !done[i]) order.push_back(i);   // never with a checked file: reads last block's output
    }
    void apply() {
        const JValue& g = p.at("g");
        if (g.t == JValue::String && g.s != gs_) { structure(g.s); for (Blk& b : B) for (int k = 0; k < 4; k++) b.cur[k] = b.tgt[k]; }
        const JValue& v = p.at("v");
        if (v.t == JValue::Array) {
            size_t j = 0;
            for (Blk& b : B) {
                for (int k = 0; k < nVals(b.t); k++, j++) if (j < v.a.size()) { const double x = v.a[j].num(0); if (std::isfinite(x)) b.tgt[k] = x; }
                if (b.t == REVERB) { const double s = std::round(std::max(.2, std::min(6.0, b.tgt[0])) * 5) / 5; if (s != b.rvSize) { b.rvSize = s; b.rv.reset(new cr::Reverb(irOf(ctx.sampleRate, s), (float)ctx.sampleRate, Q)); } }
                if (b.t == DRIVE) b.tgt[0] = std::round(b.tgt[0]);
            }
        }
        const double r = p.nnNum("rs", 0);
        if (r != rs_) { rs_ = r; sg.reset(); }
        { const JValue& sid = p.at("sid"); if (sid.t == JValue::String) rep.setId(sid.s); rep.setTap(p.nnNum("tp", 0) > 0); }   // task NP 21
        if (!inited_) { inited_ = true; for (Blk& b : B) for (int k = 0; k < 4; k++) b.cur[k] = b.tgt[k]; }
    }
    bool inited_ = false;

    // the inputs of block i (or of the output, i = -2) summed into L, R
    void gather(int to, const float* inL, const float* inR, float* L, float* R) {
        std::fill(L, L + Q, 0.f); std::fill(R, R + Q, 0.f);
        for (const Wire& w : W) {
            if (w.to != to) continue;
            const float* a = w.from < 0 ? inL : B[w.from].oL.data(); const float* b = w.from < 0 ? inR : B[w.from].oR.data();
            for (int i = 0; i < Q; i++) { L[i] += a[i]; R[i] += b[i]; }
        }
    }
    // setting k of block b this block: the glide (20 ms) per frame plus the lfos wired to it
    void line(Blk& b, int k, float* out) {
        const double c = std::exp(-1 / (.02 * ctx.sampleRate));
        double x = b.cur[k];
        for (int i = 0; i < Q; i++) { x = b.tgt[k] + (x - b.tgt[k]) * c; out[i] = (float)x; }
        if (std::fabs(x - b.tgt[k]) < 1e-9) x = b.tgt[k];
        b.cur[k] = x;
        for (int m : b.mods[k]) { const float* o = B[m].oL.data(); for (int i = 0; i < Q; i++) out[i] += o[i]; }
    }
    void lfo(Blk& b) {
        const double sr = ctx.sampleRate;
        const int shape = b.mode == "triangle" ? 1 : b.mode == "square" ? 2 : b.mode == "sawtooth" ? 3 : 0;
        for (int i = 0; i < Q; i++) {
            const double ph = b.ph; double o;
            switch (shape) {
                case 1: o = ph < .25 ? 4 * ph : ph < .75 ? 2 - 4 * ph : 4 * ph - 4; break;
                case 2: o = ph < .5 ? 1 : -1; break;
                case 3: o = ph < .5 ? 2 * ph : 2 * ph - 2; break;
                default: o = std::sin(2 * M_PI * ph);
            }
            b.cur[0] = b.tgt[0] + (b.cur[0] - b.tgt[0]) * std::exp(-1 / (.02 * sr));
            b.cur[1] = b.tgt[1] + (b.cur[1] - b.tgt[1]) * std::exp(-1 / (.02 * sr));
            b.oL[i] = b.oR[i] = (float)(o * b.cur[1]);
            b.ph += std::max(0.0, b.cur[0]) / sr; b.ph -= std::floor(b.ph);
        }
    }
    void delayRead(Blk& b, double minD) {
        const size_t N = b.rL.size(); const double sr = ctx.sampleRate;
        line(b, 0, mod_.data());
        for (int i = 0; i < Q; i++) {
            double d = std::max(minD, std::min(2.05 * sr, (double)mod_[i] * sr));
            const double rp = (double)(b.w + i) - d + (double)N * 4;
            const size_t i0 = (size_t)std::floor(rp); const double fr = rp - std::floor(rp);
            const size_t a = i0 % N, c = (i0 + 1) % N;
            b.oL[i] = (float)(b.rL[a] + (b.rL[c] - b.rL[a]) * fr); b.oR[i] = (float)(b.rR[a] + (b.rR[c] - b.rR[a]) * fr);
        }
    }
    void delayWrite(Blk& b) {
        const size_t N = b.rL.size();
        for (int i = 0; i < Q; i++) { b.rL[(b.w + i) % N] = b.iL[i]; b.rR[(b.w + i) % N] = b.iR[i]; }
    }
    void run(Blk& b) {
        float* L = b.iL.data(); float* R = b.iR.data(); float* oL = b.oL.data(); float* oR = b.oR.data();
        switch (b.t) {
            case GAIN: line(b, 0, mod_.data()); for (int i = 0; i < Q; i++) { oL[i] = L[i] * mod_[i]; oR[i] = R[i] * mod_[i]; } break;
            case DELAY: delayWrite(b); delayRead(b, 0); break;
            case FILTER: {
                float* m1 = tL_.data(); float* m2 = tR_.data(); line(b, 0, mod_.data()); line(b, 1, m1); line(b, 2, m2);
                for (int s = 0; s < Q; s += 16) {
                    b.bq->setFrequency(mod_[s]); b.bq->setQ(m1[s]); b.bq->setGain(m2[s]);
                    const float* in[2] = {L + s, R + s}; float* out[2] = {oL + s, oR + s};
                    b.bq->process(in, out, 2, 16);
                }
                break;
            }
            case DRIVE: {
                const double k = 1 + std::max(0.0, b.tgt[0]) * .4, tk = std::tanh(k);
                auto f = [&](double x) { x = x < -1 ? -1 : x > 1 ? 1 : x; return std::tanh(k * x) / tk; };
                for (int i = 0; i < Q; i++) { oL[i] = (float)b.os[0].process(L[i], f); oR[i] = (float)b.os[1].process(R[i], f); }
                break;
            }
            case PAN: line(b, 0, mod_.data());
                for (int i = 0; i < Q; i++) {
                    const double pn = std::max(-1.0, std::min(1.0, (double)mod_[i]));
                    if (pn <= 0) { const double x = (pn + 1) * M_PI / 2; oL[i] = (float)(L[i] + R[i] * std::cos(x)); oR[i] = (float)(R[i] * std::sin(x)); }
                    else { const double x = pn * M_PI / 2; oL[i] = (float)(L[i] * std::cos(x)); oR[i] = (float)(R[i] + L[i] * std::sin(x)); }
                }
                break;
            case COMP: b.cp->setThreshold(b.tgt[0]); b.cp->setRatio(b.tgt[1]); b.cp->setAttack(b.tgt[2]); b.cp->setRelease(b.tgt[3]); b.cp->process(L, R, oL, oR, Q); break;
            case REVERB: if (b.rv) b.rv->process(L, R, false, oL, oR, Q); else { std::fill(oL, oL + Q, 0.f); std::fill(oR, oR + Q, 0.f); } break;
            default: std::fill(oL, oL + Q, 0.f); std::fill(oR, oR + Q, 0.f);
        }
    }
    void block(float* L, float* R, double frame) override {
        (void)frame;
        std::vector<float>& inL = tmpIL_; std::vector<float>& inR = tmpIR_;
        inL.assign(L, L + Q); inR.assign(R, R + Q);
        for (Blk& b : B) if (b.t == LFO) lfo(b);
        for (Blk& b : B) if (b.t == DELAY && b.loopDelay) delayRead(b, Q);
        for (int i : order) { gather(i, inL.data(), inR.data(), B[i].iL.data(), B[i].iR.data()); run(B[i]); }
        for (size_t i = 0; i < B.size(); i++) if (B[i].t == DELAY && B[i].loopDelay) { gather((int)i, inL.data(), inR.data(), B[i].iL.data(), B[i].iR.data()); delayWrite(B[i]); }
        for (Blk& b : B) if (b.t == DELAY) b.w = (b.w + Q) % b.rL.size();
        gather(-2, inL.data(), inR.data(), L, R);
        sg.run(L, R, Q);
        rep.run(L, R, Q, sg, 0, false, 0);   // task NP 21
    }
    std::vector<float> tmpIL_ = std::vector<float>(Q), tmpIR_ = std::vector<float>(Q);
};

}  // namespace xu
}  // namespace al
