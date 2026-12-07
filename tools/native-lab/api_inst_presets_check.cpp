// for: task API-48 (7 Dec 2026)
// Every instrument preset of the page's device menus (IPRE on PRESETS, dumped by api_inst_presets_dump.js: 881 presets of 36
// instruments on 7 Dec) in 421Thalamus's instrument of the same key (makeInstrument(preset), setJson with the page's whole
// t.inst): a 4-note chord (C3, Eb3, G3, C4, velocity 0.9) held 2 s, then 10 s without keys, 48 kHz, block 128, 120 BPM.
//   finite    every sample finite (a failure)
//   loud      peak over +18 dBFS for the chord (listed for review; the defaults reach +11 dBFS for some)
//   endless   the last second (11 to 12 s) over -60 dB and not falling 1 dB a second (listed for review)
//   silent    no sound at all (listed: an instrument that needs a sample or a key it did not get; Mouth Kit (vxkit) plays only
//             its seven pads on 36, 37, 38, 39, 42, 45, 46, so the chord is silent there by design)
// Build as api_inst_extremes.cpp, adding -Inative/engine/core for json_value.h; run:
//   /tmp/api_inst_presets_check /tmp/api_inst_presets.json [instrument ...]   (exit 1 on NaN)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;
using al::JValue; using al::parseJson;

struct Res { double peakDb, tailDb, prevDb; bool fin; };
static Res render(const std::string& key, const JValue& o) {
    const double sr = 48000; const int B = 128; const long N = (long)(12.0 * sr), t0 = (long)(11.0 * sr), tp = (long)(10.0 * sr);
    auto I = makeInstrument(key); I->prepare(sr); I->setJson(o); I->setTempo(120);
    std::vector<float> L(B), R(B); double pk = 0, et = 0, ep = 0; bool fin = true;
    for (long f = 0; f < N; f += B) {
        if (f == 0) for (int k : {48, 51, 55, 60}) I->noteOn(0, k, 0.9);
        if (f == (long)(2.0 * sr)) for (int k : {48, 51, 55, 60}) I->noteOff(0, k);
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); I->process(L.data(), R.data(), B);
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { fin = false; continue; }
            pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
            const double e = (double)L[i] * L[i] + (double)R[i] * R[i];
            if (f + i >= t0) et += e; else if (f + i >= tp) ep += e;
        }
    }
    return {20 * std::log10(pk + 1e-12), 10 * std::log10(et / (2.0 * (N - t0)) + 1e-30), 10 * std::log10(ep / (2.0 * (t0 - tp)) + 1e-30), fin};
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_inst_presets_check PRESETS.json [instrument ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue P; std::string err;
    if (!parseJson(ss.str(), P, err)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    int nan = 0, loud = 0, endless = 0, silent = 0, runs = 0, insts = 0; std::vector<std::string> skipped;
    for (auto& iv : P.o) {
        const std::string key = iv.first;
        if (!only.empty() && !only.count(key)) continue;
        if (!instrumentRegistry().count(key)) { skipped.push_back(key); continue; }
        insts++;
        for (auto& pv : iv.second.o) {
            const Res r = render(key, pv.second.a[1]); runs++;
            const std::string name = key + " '" + pv.second.a[0].str() + "' (" + pv.first + ")";
            if (!r.fin) { nan++; std::printf("FAIL     %-48s NOT FINITE\n", name.c_str()); }
            if (r.peakDb > 18) { loud++; std::printf("loud     %-48s peak %+.1f dBFS\n", name.c_str(), r.peakDb); }
            if (r.peakDb < -100) { silent++; std::printf("silent   %-48s\n", name.c_str()); }
            if (r.tailDb > -60 && r.tailDb > r.prevDb - 1) { endless++; std::printf("endless  %-48s %.1f dB at 11 s (%.1f at 10 s)\n", name.c_str(), r.tailDb, r.prevDb); }
            std::fflush(stdout);
        }
    }
    if (!skipped.empty()) { std::printf("not in 421Thalamus:"); for (auto& s : skipped) std::printf(" %s", s.c_str()); std::printf("\n"); }
    std::printf("api_inst_presets_check: %d instruments, %d presets, %d not finite, %d loud, %d endless, %d silent: %s\n", insts, runs, nan, loud, endless, silent, nan ? "FAIL" : "PASS");
    return nan ? 1 : 0;
}
