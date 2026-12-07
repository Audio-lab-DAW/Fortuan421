// for: task API-45 (7 Dec 2026)
// Every effect and instrument of 421Thalamus at the sample rates a Mac or PC may run: 44.1, 48, 88.2, 96 and 192 kHz, at the
// defaults and with every knob at its maximum (effects: FXDEF's ranges via api_fx_ranges.js; instruments: params()).
// Built with AddressSanitizer, so a buffer sized for 48 kHz that a higher rate overruns stops the run with its place.
// Effects run as the engine runs them (WorkletShell) on a plucked stereo chord for 1 s then 1 s of silence; instruments play
// a 4-note chord for 1 s then 1 s without keys. Block 128.
//   finite    every sample finite
//   level     peak under +40 dBFS (after the instrument's own output knob, as api_inst_extremes.cpp)
//   rate      at the defaults the level stays within 6 dB of its 48 kHz level (a coefficient computed for one rate only
//             shows as a level or a pitch change; 6 dB is loose on purpose: band-limited sounds differ a little)
// Build (repository's root):
//   cmake -S native/instruments -B /tmp/binst_asan -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_CXX_FLAGS=-mno-sse4.2 -fsanitize=address -fno-omit-frame-pointer"
//   cmake --build /tmp/binst_asan --target al_instruments        (and the engine's build dir for librustfft_ffi.a, as api_fx_extremes.cpp)
//   node tools/native-lab/api_fx_ranges.js /tmp/api_fx_ranges.json
//   g++ -O1 -g -std=c++17 -mno-sse4.2 -fsanitize=address -ffp-contract=off -DLIBC_NAMESPACE=__llvm_libc_al -Inative/engine/core \
//       -Inative/third_party/llvm-libc{,/include} tools/native-lab/api_rates_check.cpp native/engine/core/devices.cpp \
//       /tmp/binst_asan/CMakeFiles/al_instruments.dir/*.o /tmp/nbuild/libal_fdlibm.a /tmp/nbuild/cargo/release/librustfft_ffi.a \
//       -lpthread -ldl -o /tmp/api_rates_check
//   /tmp/api_rates_check /tmp/api_fx_ranges.json [name ...]      (exit 1 on a failure)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include "../../native/instruments/instrument.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

static const double RATES[5] = {44100, 48000, 88200, 96000, 192000};
static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static JValue with(const JValue& o, const std::string& k, double v) { JValue r = o; for (auto& d : r.o) if (d.first == k) { d.second = num(v); return r; } r.o.push_back({k, num(v)}); return r; }

static double fxPeak(const std::string& type, const JValue& p, double sr) {
    const int B = 128; const long N = (long)(2.0 * sr);
    RenderContext c; c.sampleRate = sr; c.bpm = 120;
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(B), iR(B), oL(B), oR(B); double pk = 0;
    for (long f = 0; f < N; f += B) {
        for (int i = 0; i < B; i++) {
            const double t = (f + i) / sr, ph = std::fmod(t, 0.25), env = t < 1.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
            iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
            iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
        }
        c.currentFrame = (double)f; d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
        for (int i = 0; i < B; i++) { if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) return 999; pk = std::max(pk, (double)std::max(std::fabs(oL[i]), std::fabs(oR[i]))); }
    }
    return 20 * std::log10(pk + 1e-12);
}
static double instPeak(const std::string& key, const std::vector<std::pair<std::string, double>>& set, double sr) {
    const int B = 128; const long N = (long)(2.0 * sr);
    auto I = inst::makeInstrument(key); I->prepare(sr); I->setTempo(120);
    for (auto& s : set) I->set(s.first, s.second);
    std::vector<float> L(B), R(B); double pk = 0;
    for (long f = 0; f < N; f += B) {
        if (f == 0) for (int n : {48, 51, 55, 60}) I->noteOn(0, n, 0.9);
        if (f == (long)(1.0 * sr) / B * B) for (int n : {48, 51, 55, 60}) I->noteOff(0, n);
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); I->process(L.data(), R.data(), B);
        for (int i = 0; i < B; i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) return 999; pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i]))); }
    }
    return 20 * std::log10(pk + 1e-12);
}

int fails = 0, runs = 0;
static void judge(const std::string& name, const double pd[5], const double pm[5], double outDb) {
    std::string bad;
    for (int r = 0; r < 5; r++) {
        char b[96];
        if (pd[r] > 900 || pm[r] > 900) { std::snprintf(b, sizeof b, " NOT FINITE at %g Hz%s;", RATES[r], pd[r] > 900 ? " (defaults)" : " (every knob max)"); bad += b; continue; }
        if (pm[r] - outDb >= 40) { std::snprintf(b, sizeof b, " every knob max %+.1f dBFS at %g Hz;", pm[r], RATES[r]); bad += b; }
        if (pd[1] > -100 && std::fabs(pd[r] - pd[1]) > 6) { std::snprintf(b, sizeof b, " defaults %+.1f dB at %g Hz against 48 kHz;", pd[r] - pd[1], RATES[r]); bad += b; }
    }
    runs += 10;
    if (!bad.empty()) { fails++; std::printf("FAIL   %-12s%s\n", name.c_str(), bad.c_str()); }
    else std::printf("ok     %-12s defaults %+.1f dBFS at 48 kHz (44.1 to 192 kHz within %.1f dB)\n", name.c_str(), pd[1],
                     *std::max_element(pd, pd + 5) - *std::min_element(pd, pd + 5));
    std::fflush(stdout);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_rates_check RANGES.json [name ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue Rg; std::string err;
    if (!parseJson(ss.str(), Rg, err)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    registerCoreDevices();
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first; if (!only.empty() && !only.count(type)) continue;
        JValue base; parseJson("{}", base, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) base = with(base, d.key, d.v);
        JValue hi = base; const JValue& K = Rg[type];
        if (K.t == JValue::Object) for (auto& k : K.o) hi = with(hi, k.first, k.second.a[1].n);
        double pd[5], pm[5]; for (int r = 0; r < 5; r++) { pd[r] = fxPeak(type, base, RATES[r]); pm[r] = fxPeak(type, hi, RATES[r]); }
        judge("fx " + type, pd, pm, 0);
    }
    for (auto& kv : inst::instrumentRegistry()) {
        const std::string key = kv.first; if (!only.empty() && !only.count(key)) continue;
        std::vector<std::pair<std::string, double>> hi; double outDb = 0;
        const std::vector<inst::ParamInfo> ps = inst::makeInstrument(key)->params();   // a copy: the instrument is gone after this line
        for (const inst::ParamInfo& p : ps) if (p.max > p.min) {
            hi.push_back({p.key, p.max});
            if (p.unit == "dB" && (p.key == "og" || p.key == "out" || p.key == "vol" || p.key == "level")) outDb += std::max(0.0, p.max);
        }
        double pd[5], pm[5]; for (int r = 0; r < 5; r++) { pd[r] = instPeak(key, {}, RATES[r]); pm[r] = instPeak(key, hi, RATES[r]); }
        judge("inst " + key, pd, pm, outDb);
    }
    std::printf("api_rates_check: %d renders, %s\n", runs, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
