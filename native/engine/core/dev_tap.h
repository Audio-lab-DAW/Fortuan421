// task NB FX run 47: the analysis devices in the native engine: Loudness ('loud'), Spectrum ('spec'), Tuner ('tuner') and
// Meter ('measure'). The sound passes through untouched (output = input, bit for bit). Each device copies what passes into
// its own ring; the engine's meter thread (engine_main.cpp, ~60 lines a second) reads every ring of the playing project and
// sends, per device (by the page's device id, p._nbid):
//   - Loudness and Meter: the readings the page's 'al-meter' worklet posts every 100 ms (M, S, I, LRA, true peaks, peaks,
//     correlation, goniometer points; the Meter's extended ones too: block true peaks, mean squares, waveform min/max), so
//     the page's device code draws them unchanged (page-nb.js, block 'task NB FX run 47');
//   - Spectrum, Tuner and Meter: the samples (16-bit, as the master's), which the page's analysers answer from.
// Fortuan Native gets the same as plain numbers (thal::MeterFrame::Tap): every device's readings, so that the integrated
// loudness is right also when nobody looked, but the samples only of the ones whose picture shows (Registry::want).
// Written fresh from the page's Met worklet (BS.1770-5 K-weighting, 400 ms / 3 s windows on 100 ms hops, gated integrated
// loudness and LRA from 0.1 LU histograms, true peak with the Annex 2 interpolator). The device thread only copies; it never
// waits or allocates. An export's graph has no taps (RenderContext::taps false): nothing is measured there, the sound is the
// same. A device with no id (an old page) measures nothing and still passes the sound.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "device.h"
#include "../../dsp/al_loudness.h"

namespace al {
namespace tap {

enum Kind { LOUD = 1, SPEC = 2, TUNER = 3, MEASURE = 4 };

// what one device hands the meter thread: its id, kind and the frames that passed (single writer: the thread rendering it)
struct Ring {
    static constexpr size_t N = 65536;   // 1.4 s at 48 kHz: the meter thread reads every ~17 ms (250 ms while quiet)
    std::string id; int kind = 0;
    std::vector<float> L = std::vector<float>(N), R = std::vector<float>(N);
    std::atomic<uint64_t> w{0};
};
struct Registry {
    std::mutex m;
    std::vector<std::weak_ptr<Ring>> list;   // newest last: while a project loads, its devices replace the playing ones by id
    std::vector<std::string> resets;   // ids whose integrated readings start again (the Reset buttons); "*" = all of them
    std::set<std::string> want;        // the app: whose samples it draws now ({"cmd":"tap","want":"a,b"})
};
inline Registry& registry() { static Registry r; return r; }

struct Tap : Processor {
    RenderContext& c; const int kind; std::shared_ptr<Ring> ring;
    Tap(RenderContext& cx, int k) : c(cx), kind(k) {}
    void ready() override {   // on the loading thread, once the settings are in
        if (!c.taps || ring) return;
        const JValue& id = p.at("_nbid");
        if (id.t != JValue::String || id.s.empty()) return;
        ring = std::make_shared<Ring>(); ring->id = id.s; ring->kind = kind;
        Registry& g = registry(); std::lock_guard<std::mutex> l(g.m);
        for (auto it = g.list.begin(); it != g.list.end();) { if (it->expired()) it = g.list.erase(it); else ++it; }
        g.list.push_back(ring);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (oL != L) std::memcpy(oL, L, sizeof(float) * (size_t)n);
        if (oR != R) std::memcpy(oR, R, sizeof(float) * (size_t)n);
        if (!ring) return;
        Ring& r = *ring; uint64_t w = r.w.load(std::memory_order_relaxed);
        for (int i = 0; i < n; i++) { const size_t k = (size_t)(w + i) & (Ring::N - 1); r.L[k] = L[i]; r.R[k] = R[i]; }
        r.w.store(w + (uint64_t)n, std::memory_order_release);
    }
    void flushTiny() override {}
    bool runsOnSilence() const override { return true; }   // the page's meter worklet runs on silence too: readings fall
};
struct Loud : Tap { explicit Loud(RenderContext& c) : Tap(c, LOUD) {} };
struct Spec : Tap { explicit Spec(RenderContext& c) : Tap(c, SPEC) {} };
struct Tuner : Tap { explicit Tuner(RenderContext& c) : Tap(c, TUNER) {} };
struct Measure : Tap { explicit Measure(RenderContext& c) : Tap(c, MEASURE) {} };

// ---- the readings (meter thread only) ----
inline double lgdb(double x) { return 20 * std::log10(std::max(1e-9, x)); }

// one reading, of 100 ms: levels in dB, loudness in LUFS, LRA in LU
struct Reading {
    double M = -90, S = -90, I = -70, LRA = 0, tpL = -180, tpR = -180, pkL = -180, pkR = -180, corr = 0, btL = -180, btR = -180, msL = 0, msR = 0;
    float gp[192], wv[20]; int gc = 0, wc = 0;   // goniometer points (L, R), waveform (lowest, highest): gc and wc pairs
};

struct Meter {
    double fs = 48000;
    int hop = 4800, ws = 480;
    dsp::LoudnessMeter lu; dsp::TruePeak tq[2]; double I = -70, LRA = 0; long n = 0;
    double tpL = 0, tpR = 0, pkL = 0, pkR = 0, btL = 0, btR = 0, sLR = 0, sLL = 0, sRR = 0, qL = 0, qR = 0, dc = 0;
    float wv[20]; int wc = 0, wk = 0; float wmn = 0, wmx = 0;
    float gp[192]; int gc = 0, gs = 0;
    std::string out;   // the messages of this line, as JSON objects separated by commas
    std::vector<Reading>* to = nullptr;   // the app: the readings go here as they are, no text is made

    void setRate(double r) {
        fs = r; lu.setRate(r); tq[0].reset(); tq[1].reset();
        hop = (int)std::lround(fs * .1); ws = std::max(1, (int)std::lround(hop / 10.0)); dc = std::exp(-1 / (.3 * fs));
        reset();
    }
    void reset() {
        lu.reset(); I = -70; LRA = 0; n = 0; tpL = tpR = pkL = pkR = btL = btR = 0; sLR = sLL = sRR = 0; qL = qR = 0; wc = wk = 0; wmn = wmx = 0; gc = gs = 0;
    }
    void push(float lf, float rf) {
        const double l = lf, r = rf;
        const double tl = tq[0].push(l), tr = tq[1].push(r);
        if (tl > btL) btL = tl; if (tr > btR) btR = tr; if (tl > tpL) tpL = tl; if (tr > tpR) tpR = tr;
        pkL = std::max(pkL, std::fabs(l)); pkR = std::max(pkR, std::fabs(r));
        sLR = sLR * dc + l * r * (1 - dc); sLL = sLL * dc + l * l * (1 - dc); sRR = sRR * dc + r * r * (1 - dc);
        qL += l * l; qR += r * r;
        const float lo = lf < rf ? lf : rf, hi = lf < rf ? rf : lf; if (lo < wmn) wmn = lo; if (hi > wmx) wmx = hi;
        if (++wk >= ws) { wk = 0; if (wc < 10) { wv[wc * 2] = wmn; wv[wc * 2 + 1] = wmx; wc++; } wmn = 0; wmx = 0; }
        if (++gs >= 250 && gc < 96) { gs = 0; gp[gc * 2] = lf; gp[gc * 2 + 1] = rf; gc++; }
        if (lu.push(l, r)) tick();
    }
    static std::string num(double v, int d = 2) {
        if (!std::isfinite(v)) return "0";
        char b[32]; snprintf(b, sizeof b, "%.*f", d, v);
        std::string s = b; if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
        return s == "-0" ? "0" : s;
    }
    void tick() {
        const double M = lu.blocks() >= 4 ? std::max(-90.0, lu.momentary()) : -90, S = lu.blocks() >= 30 ? std::max(-90.0, lu.shortTerm()) : -90;
        if (++n % 5 == 0) { const double i = lu.integrated(); if (i > dsp::kNoLoudness) I = i; LRA = lu.range(); }
        const double corr = sLR / std::sqrt(sLL * sRR + 1e-12);
        if (to) {
            Reading r; r.M = M; r.S = S; r.I = I; r.LRA = LRA; r.tpL = lgdb(tpL); r.tpR = lgdb(tpR); r.pkL = lgdb(pkL); r.pkR = lgdb(pkR); r.corr = corr;
            r.btL = lgdb(btL); r.btR = lgdb(btR); r.msL = qL / hop; r.msR = qR / hop; r.gc = gc; r.wc = wc;
            std::copy(gp, gp + gc * 2, r.gp); std::copy(wv, wv + wc * 2, r.wv);
            to->push_back(r); next(); return;
        }
        std::string m = "{\"M\":" + num(M) + ",\"S\":" + num(S) + ",\"I\":" + num(I) + ",\"LRA\":" + num(LRA) + ",\"tpL\":" + num(lgdb(tpL)) + ",\"tpR\":" + num(lgdb(tpR)) +
            ",\"pkL\":" + num(lgdb(pkL)) + ",\"pkR\":" + num(lgdb(pkR)) + ",\"corr\":" + num(corr, 3) + ",\"btL\":" + num(lgdb(btL)) + ",\"btR\":" + num(lgdb(btR)) +
            ",\"msL\":" + num(qL / hop, 9) + ",\"msR\":" + num(qR / hop, 9) + ",\"pts\":[";
        for (int i = 0; i < gc * 2; i++) m += (i ? "," : "") + num(gp[i], 3);
        m += "],\"wv\":[";
        for (int i = 0; i < wc * 2; i++) m += (i ? "," : "") + num(wv[i], 4);
        m += "]}";
        if (!out.empty()) out += ",";
        out += m;
        next();
    }
    void next() { pkL = pkR = btL = btR = 0; gc = 0; qL = qR = 0; wc = 0; wk = 0; }
};

}  // namespace tap
}  // namespace al
