// for: task API-47 (7 Dec 2026)
// Every effect preset of the page's preset menus (FXPRE, dumped by api_fx_presets_dump.js: 1018 presets of 50 devices on
// 7 Dec) in 421Thalamus, as the engine runs a device (WorkletShell, the knobs a preset leaves out at FXDEF's defaults, as
// Chain::withDefaults): a plucked stereo chord (peak -5.4 dBFS) every 250 ms for 2 s, then 10 s of silence, 48 kHz, block 128.
//   finite    every sample finite (a failure)
//   loud      peak over +12 dBFS (listed for review)
//   endless   the last second (11 to 12 s) over -60 dB and not falling 1 dB a second (listed for review: a Freeze, a drone or
//             a self-oscillating loop may ring for ever on purpose; anything else is a preset that builds up)
// Build as api_fx_extremes.cpp; run:  /tmp/api_fx_presets_check /tmp/api_fx_presets.json [type ...]   (exit 1 on NaN)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

struct Res { double peakDb, tailDb, prevDb; bool fin; };
static Res render(const std::string& type, const JValue& p) {
    const double sr = 48000; const int B = 128; const long N = (long)(12.0 * sr), t0 = (long)(11.0 * sr), tp = (long)(10.0 * sr);
    RenderContext c; c.sampleRate = sr; c.bpm = 120;
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(B), iR(B), oL(B), oR(B); double pk = 0, et = 0, ep = 0; bool fin = true;
    for (long f = 0; f < N; f += B) {
        for (int i = 0; i < B; i++) {
            const double t = (f + i) / sr, ph = std::fmod(t, 0.25), env = t < 2.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
            iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
            iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
        }
        c.currentFrame = (double)f; d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) { fin = false; continue; }
            pk = std::max(pk, (double)std::max(std::fabs(oL[i]), std::fabs(oR[i])));
            const double e = (double)oL[i] * oL[i] + (double)oR[i] * oR[i];
            if (f + i >= t0) et += e; else if (f + i >= tp) ep += e;
        }
    }
    return {20 * std::log10(pk + 1e-12), 10 * std::log10(et / (2.0 * (N - t0)) + 1e-30), 10 * std::log10(ep / (2.0 * (t0 - tp)) + 1e-30), fin};
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_fx_presets_check PRESETS.json [type ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue P; std::string err;
    if (!parseJson(ss.str(), P, err)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    registerCoreDevices();
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    int nan = 0, loud = 0, endless = 0, runs = 0, devs = 0; std::vector<std::string> skipped;
    for (auto& tv : P.o) {
        const std::string type = tv.first;
        if (!only.empty() && !only.count(type)) continue;
        if (!deviceRegistry().count(type)) { skipped.push_back(type); continue; }
        devs++;
        for (auto& pv : tv.second.o) {
            JValue p; parseJson("{}", p, err);
            for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) { JValue v; v.t = JValue::Number; v.n = d.v; p.o.push_back({d.key, v}); }
            for (auto& kv : pv.second.a[1].o) { bool hit = false; for (auto& q : p.o) if (q.first == kv.first) { q.second = kv.second; hit = true; } if (!hit) p.o.push_back(kv); }
            const Res r = render(type, p); runs++;
            const std::string name = type + " '" + pv.second.a[0].str() + "' (" + pv.first + ")";
            if (!r.fin) { nan++; std::printf("FAIL     %-52s NOT FINITE\n", name.c_str()); }
            if (r.peakDb > 12) { loud++; std::printf("loud     %-52s peak %+.1f dBFS\n", name.c_str(), r.peakDb); }
            if (r.tailDb > -60 && r.tailDb > r.prevDb - 1) { endless++; std::printf("endless  %-52s %.1f dB at 11 s (%.1f at 10 s)\n", name.c_str(), r.tailDb, r.prevDb); }
            std::fflush(stdout);
        }
    }
    if (!skipped.empty()) { std::printf("not in 421Thalamus (the page plays them):"); for (auto& s : skipped) std::printf(" %s", s.c_str()); std::printf("\n"); }
    std::printf("api_fx_presets_check: %d devices, %d presets, %d not finite, %d loud, %d endless: %s\n", devs, runs, nan, loud, endless, nan ? "FAIL" : "PASS");
    return nan ? 1 : 0;
}
