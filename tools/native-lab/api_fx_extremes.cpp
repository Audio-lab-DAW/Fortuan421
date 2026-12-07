// for: task API-41 (7 Dec 2026)
// Every knob of every 421Thalamus effect at both ends of the page's range (index.html's FXDEF, dumped by api_fx_ranges.js),
// one knob at a time with the others at their defaults, plus every knob at its minimum and every knob at its maximum together.
// The native-device 'does it work' list (docs/streamline-2026-11-28.md): no NaN, no runaway level. Each render runs as the
// engine runs a device (WorkletShell): a plucked stereo chord (peak about -4 dBFS) every 250 ms for 2 s, then 2 s of silence,
// 48 kHz, block 128, 120 BPM.
//   finite    every sample finite
//   level     peak under +40 dBFS (gain knobs at their tops add up to 36 dB by design: Saturator's band levels +12 and Out +24;
//             a runaway grows far past it, or to Inf)
// Prints one line per failure and the five loudest settings. Build and run (repository's root; the engine's build dir for
// librustfft_ffi.a: cmake -S native -B /tmp/nbuild && cmake --build /tmp/nbuild --target albus):
//   node tools/native-lab/api_fx_ranges.js /tmp/api_fx_ranges.json
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc{,/include} \
//       tools/native-lab/api_fx_extremes.cpp native/engine/core/devices.cpp /tmp/nbuild/libal_fdlibm.a \
//       /tmp/nbuild/cargo/release/librustfft_ffi.a -lpthread -ldl -o /tmp/api_fx_extremes
//   /tmp/api_fx_extremes /tmp/api_fx_ranges.json [type ...]      (exit 1 on a failure)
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

static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static void put(JValue& o, const std::string& k, double v) { for (auto& d : o.o) if (d.first == k) { d.second = num(v); return; } o.o.push_back({k, num(v)}); }

// returns the peak in dBFS, or +999 when a sample is not finite
static double render(const std::string& type, const JValue& p) {
    const double sr = 48000; const int B = 128; const long N = (long)(4.0 * sr);
    RenderContext c; c.sampleRate = sr; c.bpm = 120;
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(B), iR(B), oL(B), oR(B); double pk = 0;
    for (long f = 0; f < N; f += B) {
        for (int i = 0; i < B; i++) {
            const double t = (f + i) / sr, ph = std::fmod(t, 0.25);
            const double env = t < 2.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
            iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
            iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
        }
        c.currentFrame = (double)f;
        d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) return 999;
            pk = std::max(pk, (double)std::max(std::fabs(oL[i]), std::fabs(oR[i])));
        }
    }
    return 20 * std::log10(pk + 1e-12);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_fx_extremes RANGES.json [type ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue R; std::string err;
    if (!parseJson(ss.str(), R, err)) { std::fprintf(stderr, "api_fx_extremes: cannot read %s (%s)\n", argv[1], err.c_str()); return 2; }
    registerCoreDevices();
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    int fails = 0, runs = 0, devs = 0;
    struct Loud { double db; std::string what; }; std::vector<Loud> loud;
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (!only.empty() && !only.count(type)) continue;
        const JValue& K = R[type]; if (K.t != JValue::Object) continue;
        JValue base; parseJson("{}", base, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) put(base, d.key, d.v);
        std::vector<std::pair<std::string, JValue>> cases;
        JValue lo = base, hi = base;
        for (auto& k : K.o) {
            const double mn = k.second.a[0].n, mx = k.second.a[1].n;
            JValue a = base; put(a, k.first, mn); cases.push_back({k.first + " min", a});
            JValue b = base; put(b, k.first, mx); cases.push_back({k.first + " max", b});
            put(lo, k.first, mn); put(hi, k.first, mx);
        }
        cases.push_back({"defaults", base}); cases.push_back({"every knob min", lo}); cases.push_back({"every knob max", hi});
        devs++;
        for (auto& c : cases) {
            const double db = render(type, c.second); runs++;
            const std::string what = type + " " + c.first;
            if (db >= 40) { fails++; std::printf("FAIL   %-34s %s\n", what.c_str(), db > 900 ? "NOT FINITE" : ("peak " + std::to_string(db) + " dBFS").c_str()); std::fflush(stdout); }
            else loud.push_back({db, what});
        }
    }
    std::sort(loud.begin(), loud.end(), [](const Loud& a, const Loud& b) { return a.db > b.db; });
    for (const Loud& l : loud) if (l.what.size() > 9 && l.what.compare(l.what.size() - 9, 9, " defaults") == 0 && l.db > 3)
        std::printf("note: %-34s %+.1f dBFS at the defaults (the input peaks at -5.4 dBFS)\n", l.what.c_str(), l.db);
    for (size_t i = 0; i < loud.size() && i < 5; i++) std::printf("loudest %zu: %-34s %+.1f dBFS\n", i + 1, loud[i].what.c_str(), loud[i].db);
    std::printf("api_fx_extremes: %d devices, %d renders, %s\n", devs, runs, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
