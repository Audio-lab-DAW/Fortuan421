// A device chain rendered over a finished piece of audio (Clip FX in Fortuan Native: the render-once pipeline of an audio
// clip runs the same devices as a track). Runs on the caller's thread, needs no loaded project and never touches the
// playing graph: every device is made fresh in its own context.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

#include "dev_stft.h"
#include "dev_synapse.h"
#include "dev_voice.h"
#include "graph.h"

namespace al {

// How many frames late a device's output is, dry and wet alike, with the settings it has now. Processor::addedLatency
// counts only what comes on top of the device's own design (the page sent the rest as delay compensation: fxLat); this is
// the whole of it. Ask after the render: some devices take their look-ahead over in the first block.
inline int fxLateFrames(const std::string& type, const Processor& d, double sr) {
    const Params& p = d.p;
    auto meter = [&](const char* k) { for (auto& m : d.meters()) if (m.first == k) return (int)std::lround(m.second); return 0; };
    int own = 0;
    if (type == "comp" || type == "ott" || type == "mband" || type == "crk") own = meter("latency");
    else if (type == "eq") own = Params::truthy(p.at("lin")) ? 2048 : 0;
    else if (type == "reson" || type == "pshift" || type == "pcorr") own = 2048;
    else if (type == "voice") own = (int)vox::Voice::latOf(sr, p.orStr("rg", "n"));
    else if (type == "snps") own = snps::Device::latencyAt(sr);
    else if (type == "limit") {
        const std::string st = p.orStr("style", "clean");
        const double ms = p.orNum("look", 2) * sr / 1000;
        if (st == "tp4") own = (int)js::max(1, js::min(js::round(.01 * sr), js::round(ms))) + 18;
        else { own = (int)js::max(1, js::round(ms)); if (st == "aggressive") own = std::max(1, own >> 2); }
    }
    else if (type == "gate") own = (int)js::max(0, js::min(js::round(p.orNum("look", 0) * sr / 1000), js::ceil(sr * .02)));
    else if (type == "trans") { const double l = p.nnNum("look", 2); own = (int)std::lround(std::min(5.0, std::max(0.0, std::isnan(l) ? 0 : l)) * sr / 1000); }
    else if (type == "clip") {
        if (p.is("ph", "lin")) own = p.is("os", "1x") ? 0 : p.is("os", "2x") ? 35 : p.is("os", "8x") ? 43 : 41;
        if (p.notFalse("tp")) own += std::max(1, std::min((int)std::lround(.01 * sr), (int)std::lround(.5 * sr / 1000))) + 18;
    }
    return own + d.addedLatency();
}

// chain: [{"type":..,"on":..,"p":{..}}, ..]. L and R are changed in place and keep their length (the caller adds room for the
// tail); each device's lateness is taken out, so the sound stays where it was. The first frame is beat 0. The random parts
// (reverb impulses, grains) are the same on every render of the same chain. Devices without a port here are passed over and
// named in `skipped`.
inline void renderFxOffline(const JValue& chain, std::vector<float>& L, std::vector<float>& R, double sr, double bpm, std::vector<std::string>* skipped = nullptr) {
    const size_t N = L.size();
    if (!N || R.size() != N || chain.t != JValue::Array) return;
    int slot = 0;
    for (const JValue& d : chain.a) {
        const std::string type = d["type"].str();
        slot++;
        if (d["on"].t == JValue::Bool && !d["on"].b) continue;
        RenderContext ctx;
        ctx.sampleRate = sr; ctx.bpm = bpm; ctx.beat0 = 0;
        AppRandom rnd("clip fx " + std::to_string(slot) + " " + type);
        ctx.appRandom = &rnd;
        Chain ch(ctx);
        std::string err;
        if (!ch.add(type, d["p"], err)) { if (skipped) skipped->push_back(type); continue; }
        Processor& pr = ch.slot(0).dev->proc();
        // room for the longest look-ahead a device can report (fxLateFrames is only final after the render)
        const size_t room = std::max<size_t>(8192, (size_t)pr.maxAddedLatency() + 8192), T = N + room;
        std::vector<float> oL(T), oR(T);
        for (size_t at = 0; at < T; at += kQuantum) {
            float l[kQuantum] = {0}, r[kQuantum] = {0};
            for (size_t i = 0; i < (size_t)kQuantum && at + i < N; i++) { l[i] = L[at + i]; r[i] = R[at + i]; }
            ctx.currentFrame = (double)at;
            ch.process(l, r, kQuantum);
            for (size_t i = 0; i < (size_t)kQuantum && at + i < T; i++) { oL[at + i] = std::isfinite(l[i]) ? l[i] : 0.f; oR[at + i] = std::isfinite(r[i]) ? r[i] : 0.f; }
        }
        const size_t late = std::min(room, (size_t)std::max(0, fxLateFrames(type, pr, sr)));
        std::copy(oL.begin() + (long)late, oL.begin() + (long)(late + N), L.begin());
        std::copy(oR.begin() + (long)late, oR.begin() + (long)(late + N), R.begin());
    }
}

}  // namespace al
