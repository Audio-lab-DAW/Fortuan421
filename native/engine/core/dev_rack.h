// Rack (task NGP8, 21 Dec 2026): the page's Rack device (FT-F33, type "ftrack") inside 421Thalamus. The web app played a rack by
// splitting the track into group nodes in the scene (ftF33NbSplit); the native app sends the rack as one device and the engine
// runs its chains side by side here.
//
// Settings (the page's p): ch = [{id, n, g (dB), pan (-1..1), m (mute), s (solo), fx: [{id, type, on, p}]}], out (dB, the rack's
// output), m1..m4 (macros, 0..100), mm = [{d (device id), k (knob), m (macro 1..4), lo, hi (0..1 of the knob's range),
// s: [min, max, log] (the knob's range, added by the app from the device catalog)}].
//
// Each chain hears the rack's input, runs its devices in series, then its gain (g dB x out dB) and pan; the chains are summed.
// With a soloed chain only soloed chains play; otherwise every chain that is not muted. A rack with no chains passes its input
// at the output gain. Plug-ins, the Ducker, MIDI devices and racks inside racks are left out (the page's ftF33Ok).
//
// Live changes: a message that keeps the rack's shape (the same chains with the same devices, on or off) is applied at once:
// gains, pans, mutes, solos, the macros and every device's knobs. A change of shape (a device or chain added, removed or
// moved) changes the track's scene signature, so the app reloads the track and the rack is built again.
#pragma once
#include <cmath>
#include <memory>
#include <string>
#include <vector>
#include "graph.h"
#include "delay_ring.h"
#include "dev_midifx.h"
#include "../../dsp/al_mix.h"

namespace al {
namespace rack {

inline bool deviceOk(const std::string& t) {
    if (t.empty() || t == "ftrack" || t == "serp" || t == "vst3" || t == "duck") return false;   // serp: the Serpent holds effects itself
    if (t == "chord" || t == "sing" || midi::isNoteDevice(t)) return false;
    return deviceRegistry().count(t) != 0;
}
inline float dbGain(double v) { return !std::isfinite(v) || v <= -60 ? 0.f : (float)std::pow(10.0, v / 20.0); }
inline double clamp01(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// The value a macro gives a knob (the page's ftF33MapVal): lo..hi of the knob's range at the macro's place, through its scale.
inline bool macroValue(const JValue& rp, const JValue& q, double& out) {
    const JValue& s = q["s"];
    if (s.t != JValue::Array || s.a.size() < 2) return false;
    const double a = s.a[0].num(NAN), b = s.a[1].num(NAN);
    const bool lg = s.a.size() > 2 && Params::truthy(s.a[2]);
    if (!std::isfinite(a) || !std::isfinite(b)) return false;
    const int m = (int)q["m"].num(0);
    if (m < 1 || m > 4) return false;
    const double mv = clamp01(Params::toNumber(rp["m" + std::to_string(m)]) / 100.0);
    const double lo = q["lo"].num(0), hi = q["hi"].num(0);
    const double t = clamp01(lo + (hi - lo) * (std::isfinite(mv) ? mv : 0));
    out = lg && a > 0 && b > 0 ? a * std::pow(b / a, t) : a + (b - a) * t;
    return std::isfinite(out);
}

// A chain device's settings with the macros mapped onto it (ftF33Eff)
inline JValue effective(const JValue& rp, const JValue& dev) {
    JValue p = dev["p"];
    if (p.t != JValue::Object) { p = JValue(); p.t = JValue::Object; }
    const JValue& mm = rp["mm"];
    if (mm.t != JValue::Array) return p;
    const std::string id = dev["id"].t == JValue::String ? dev["id"].s : std::string();
    for (const JValue& q : mm.a) {
        if (q.t != JValue::Object || id.empty() || q["d"].str() != id) continue;
        const std::string k = q["k"].str();
        for (auto& kv : p.o) {
            if (kv.first != k || kv.second.t != JValue::Number) continue;
            double v; if (macroValue(rp, q, v)) kv.second.n = v;
        }
    }
    return p;
}

inline std::vector<bool> active(const JValue& ch) {
    std::vector<bool> r; bool so = false;
    if (ch.t != JValue::Array) return r;
    for (auto& c : ch.a) if (c.t == JValue::Object && Params::truthy(c["s"])) so = true;
    for (auto& c : ch.a) r.push_back(c.t == JValue::Object && (so ? Params::truthy(c["s"]) : !Params::truthy(c["m"])));
    return r;
}

// The rack's shape: chains and their playing devices, by id and type (on/off counts: an off device is not built)
inline std::string shape(const JValue& rp) {
    std::string o;
    const JValue& ch = rp["ch"];
    if (ch.t != JValue::Array) return o;
    for (auto& c : ch.a) {
        o += '[';
        if (c.t == JValue::Object && c["fx"].t == JValue::Array)
            for (auto& d : c["fx"].a) {
                if (d.t != JValue::Object) continue;
                const bool on = !(d["on"].t == JValue::Bool && !d["on"].b);
                if (!on || !deviceOk(d["type"].str())) continue;
                o += d["id"].str() + ':' + d["type"].str() + ',';
            }
        o += ']';
    }
    return o;
}

struct Rack : Processor {
    explicit Rack(RenderContext& c) : ctx(c) {}
    RenderContext& ctx;
    struct Branch {
        std::unique_ptr<Chain> chain;
        float gain = 1, pan = 0; bool on = true;
        float was = -1;                // the level the last block ended at (-1: none yet): a moved level or M / S glides over one block
        std::vector<float> L, R;
        DelayRing pad; int want = 0;   // a chain with less look-ahead than the longest one waits for it (the page's ftF33Lat)
    };
    std::vector<Branch> br;
    static int latOf(const Branch& b) { int l = 0; for (size_t k = 0; b.chain && k < b.chain->size(); k++) l += b.chain->slot(k).dev->proc().lookAhead(); return l; }
    int lookAhead() const override { int l = 0; for (auto& b : br) l = std::max(l, latOf(b)); return l; }
    void pads() { const int l = lookAhead(); for (auto& b : br) b.want = l - latOf(b); }
    float outG = 1;
    std::string sig;
    JValue lastP;
    bool worklet() const override { return false; }
    void ready() override { build(); }
    void flushTiny() override {}
    size_t chains() const { return br.size(); }
    size_t devicesIn(size_t i) const { return i < br.size() && br[i].chain ? br[i].chain->size() : 0; }

    void build() {
        registerCoreDevices();
        lastP = p.v; br.clear(); sig = shape(lastP);
        const JValue& ch = lastP["ch"];
        if (ch.t == JValue::Array)
            for (auto& c : ch.a) {
                Branch b; b.chain.reset(new Chain(ctx));
                if (c.t == JValue::Object && c["fx"].t == JValue::Array)
                    for (auto& d : c["fx"].a) {
                        if (d.t != JValue::Object) continue;
                        if (d["on"].t == JValue::Bool && !d["on"].b) continue;
                        if (!deviceOk(d["type"].str())) continue;
                        std::string err;
                        b.chain->add(d["type"].str(), effective(lastP, d), err);
                    }
                b.L.assign(kMaxBlock, 0.f); b.R.assign(kMaxBlock, 0.f);
                br.push_back(std::move(b));
            }
        levels(); pads();
        if (br.size() > 1) {   // room for the look-ahead knobs and linear-phase switches of the devices in it
            int room = lookAhead() + (int)(ctx.sampleRate * .03);
            for (auto& b : br) for (size_t k = 0; k < b.chain->size(); k++) if (b.chain->slot(k).type == "eq") room += 2048;
            for (auto& b : br) { b.pad.make(room); b.pad.start(b.want); }
        }
    }
    void levels() {
        outG = dbGain(Params::toNumber(lastP["out"]));
        const JValue& ch = lastP["ch"];
        const std::vector<bool> act = active(ch);
        for (size_t i = 0; i < br.size() && ch.t == JValue::Array && i < ch.a.size(); i++) {
            const JValue& c = ch.a[i];
            const double g = Params::toNumber(c["g"]);
            br[i].gain = dbGain(std::isfinite(g) ? g : 0);
            double pn = Params::toNumber(c["pan"]); if (!std::isfinite(pn)) pn = 0;
            br[i].pan = (float)(pn < -1 ? -1 : pn > 1 ? 1 : pn);
            br[i].on = i < act.size() && act[i];
        }
    }
    void set(const JValue& np) override {
        Processor::set(np);
        if (np.t == JValue::Object && np.o.empty()) { // a single number (VE3 setNum): a macro or the output
            lastP = p.v; levels(); knobs(); return;
        }
        if (shape(p.v) != sig) { lastP = p.v; levels(); return; }   // the app reloads the track for a new shape
        lastP = p.v; levels(); knobs();
    }
    // every chain device's knobs again (macros and the page's own values)
    void knobs() {
        const JValue& ch = lastP["ch"];
        if (ch.t != JValue::Array) return;
        for (size_t i = 0; i < br.size() && i < ch.a.size(); i++) {
            const JValue& c = ch.a[i];
            if (c["fx"].t != JValue::Array) continue;
            size_t k = 0;
            for (auto& d : c["fx"].a) {
                if (d.t != JValue::Object) continue;
                if (d["on"].t == JValue::Bool && !d["on"].b) continue;
                if (!deviceOk(d["type"].str())) continue;
                if (k < br[i].chain->size()) br[i].chain->slot(k).dev->set(effective(lastP, d));
                k++;
            }
        }
        pads();
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        monoOut = false;
        if (br.empty()) { for (int i = 0; i < n; i++) { oL[i] = L[i] * outG; oR[i] = R[i] * outG; } return; }
        for (int i = 0; i < n; i++) { oL[i] = 0; oR[i] = 0; }
        float pL[kMaxBlock], pR[kMaxBlock];
        for (auto& b : br) {
            const float to = b.on ? b.gain * outG : 0.f, from = b.was < 0 ? to : b.was;
            b.was = to;
            if (!b.on && from == 0.f) continue;
            float* bl = b.L.data(); float* bR = b.R.data();
            for (int i = 0; i < n; i++) { bl[i] = L[i]; bR[i] = R[i]; }
            bool mono = monoIn;
            b.chain->process(bl, bR, n, &mono);
            b.pad.run(bl, bR, n, b.want, std::max(64, (int)(ctx.sampleRate * .02)));
            panFixed(b.pan, bl, bR, mono, pL, pR, (size_t)n);
            if (from == to) for (int i = 0; i < n; i++) { oL[i] += pL[i] * to; oR[i] += pR[i] * to; }
            else for (int i = 0; i < n; i++) { const float g = from + (to - from) * (float)(i + 1) / (float)n; oL[i] += pL[i] * g; oR[i] += pR[i] * g; }
        }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"chains", (double)br.size()}}; }
};

}  // namespace rack
}  // namespace al
