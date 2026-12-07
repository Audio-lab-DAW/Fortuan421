// for: task API-62 (7 Dec 2026)
// Determinism and hidden shared state in 421Thalamus's devices: "two native exports of one song in one version stay
// byte-identical" (docs/streamline-2026-11-28.md), and two copies of a device on two tracks must not share state.
// Each effect (WorkletShell, each copy with its own seeded AppRandom as an export gives it (alrender.cpp: without one the
// reverbs' impulses come from Math.random by design), the app's defaults, fx_defaults.h) and instrument (makeInstrument, own defaults), 48 kHz, block 128:
//   solo     rendered alone (effects: a plucked stereo chord every 250 ms for 2 s, then 1 s of silence; instruments: a 4-note
//            chord held 1.5 s, a second chord 1.5 to 2.5 s, then 0.5 s without keys)
//   again    a second fresh instance, alone, after the first is gone: byte-identical to solo (a static random generator,
//            a cache filled on first use or a time read gives a different second export)
//   twins    two fresh instances created together and run block by block in turn, the second one on the same input:
//            each byte-identical to solo (state shared between two copies on two tracks shows here)
//   finite   every sample finite
// Build (repository's root; instruments: cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments;
// the engine's build dir for the two .a files, as api_fx_idle_cost.cpp):
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -DLIBC_NAMESPACE=__llvm_libc_al -Inative/engine/core \
//       -Inative/third_party/llvm-libc{,/include} tools/native-lab/api_twins_check.cpp native/engine/core/devices.cpp \
//       /tmp/binst/CMakeFiles/al_instruments.dir/*.o /tmp/nbuild/libal_fdlibm.a /tmp/nbuild/cargo/release/librustfft_ffi.a \
//       -lpthread -ldl -o /tmp/api_twins_check
//   /tmp/api_twins_check [name ...]      (exit 1 on a failure; with names: only those)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include "../../native/instruments/instrument.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

static const double SR = 48000; static const int B = 128;
typedef std::vector<float> Buf;

struct Fx {
    RenderContext c; AppRandom rnd{std::string("api-twins")}; std::unique_ptr<WorkletShell> d;
    Fx(const std::string& type, const JValue& p) {
        c.sampleRate = SR; c.bpm = 120; c.appRandom = &rnd;   // an export's seeded generator (alrender.cpp), one per instance
        auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
        d.reset(new WorkletShell(std::move(proc), c));
    }
    void block(long f, const float* iL, const float* iR, float* oL, float* oR) { c.currentFrame = (double)f; d->process(iL, iR, oL, oR, B); }
};
static void fxIn(long f, float* iL, float* iR) {
    for (int i = 0; i < B; i++) {
        const double t = (f + i) / SR, ph = std::fmod(t, 0.25);
        const double env = t < 2.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
        iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
        iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
    }
}
// n instances of one effect run in turn; out[k] gets instance k's output (L then R interleaved per block)
static std::vector<Buf> fxRun(const std::string& type, const JValue& p, int n) {
    const long N = (long)(3.0 * SR);
    std::vector<std::unique_ptr<Fx>> fx; for (int k = 0; k < n; k++) fx.emplace_back(new Fx(type, p));
    std::vector<Buf> out(n); Buf iL(B), iR(B), oL(B), oR(B);
    for (long f = 0; f < N; f += B) {
        fxIn(f, iL.data(), iR.data());
        for (int k = 0; k < n; k++) {
            fx[k]->block(f, iL.data(), iR.data(), oL.data(), oR.data());
            out[k].insert(out[k].end(), oL.begin(), oL.end()); out[k].insert(out[k].end(), oR.begin(), oR.end());
        }
    }
    return out;
}
static std::vector<Buf> instRun(const std::string& key, int n) {
    const long N = (long)(3.0 * SR);
    std::vector<std::unique_ptr<inst::Instrument>> I;
    for (int k = 0; k < n; k++) { I.push_back(inst::makeInstrument(key)); I[k]->prepare(SR); I[k]->setTempo(120); }
    std::vector<Buf> out(n); Buf L(B), R(B);
    const int c1[4] = {48, 51, 55, 60}, c2[3] = {53, 57, 62};
    for (long f = 0; f < N; f += B) {
        for (int k = 0; k < n; k++) {
            // 1.5 s and 2.5 s fall inside a block: each event at its own sample offset
            const long a1 = (long)(1.5 * SR), a2 = (long)(2.5 * SR);
            if (f == 0) for (int m : c1) I[k]->noteOn(64, m, 0.9);
            if (a1 >= f && a1 < f + B) { for (int m : c1) I[k]->noteOff((int)(a1 - f), m); for (int m : c2) I[k]->noteOn((int)(a1 - f), m, 0.6); }
            if (a2 >= f && a2 < f + B) for (int m : c2) I[k]->noteOff((int)(a2 - f), m);
            std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
            I[k]->process(L.data(), R.data(), B);
            out[k].insert(out[k].end(), L.begin(), L.end()); out[k].insert(out[k].end(), R.begin(), R.end());
        }
    }
    return out;
}
// first differing sample (in seconds) or -1; the largest difference
static double firstDiff(const Buf& a, const Buf& b, double& maxd) {
    maxd = 0; double at = -1;
    for (size_t i = 0; i < a.size() && i < b.size(); i++)
        if (std::memcmp(&a[i], &b[i], sizeof(float)) != 0) {
            const double d = std::fabs((double)a[i] - b[i]); if (d > maxd || std::isnan(d)) maxd = d;
            if (at < 0) at = (double)((i / (2 * B)) * B + i % B) / SR;
        }
    return at;
}
static bool finite(const Buf& a) { for (float x : a) if (!std::isfinite(x)) return false; return true; }
static double peakDb(const Buf& a) { double p = 0; for (float x : a) p = std::max(p, (double)std::fabs(x)); return 20 * std::log10(p + 1e-12); }

static int report(const char* kind, const std::string& name, const Buf& solo, const Buf& again, const std::vector<Buf>& tw) {
    double m1, m2, m3; const double d1 = firstDiff(solo, again, m1), d2 = firstDiff(solo, tw[0], m2), d3 = firstDiff(solo, tw[1], m3);
    const bool fin = finite(solo) && finite(again) && finite(tw[0]) && finite(tw[1]);
    const bool good = fin && d1 < 0 && d2 < 0 && d3 < 0;
    std::printf("%-5s %s %-10s peak %+6.1f dBFS", good ? "ok" : "FAIL", kind, name.c_str(), peakDb(solo));
    if (d1 >= 0) std::printf("  AGAIN DIFFERS from %.3f s (max %.2e)", d1, m1);
    if (d2 >= 0) std::printf("  TWIN 1 DIFFERS from %.3f s (max %.2e)", d2, m2);
    if (d3 >= 0) std::printf("  TWIN 2 DIFFERS from %.3f s (max %.2e)", d3, m3);
    if (!fin) std::printf("  NOT FINITE");
    std::printf("\n"); std::fflush(stdout);
    return good ? 0 : 1;
}

int main(int argc, char** argv) {
    registerCoreDevices();
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    int fails = 0, rows = 0;
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (!only.empty() && !only.count(type)) continue;
        JValue p; std::string err; parseJson("{}", p, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) { JValue v; v.t = JValue::Number; v.n = d.v; p.o.push_back({d.key, v}); }
        const Buf solo = fxRun(type, p, 1)[0], again = fxRun(type, p, 1)[0];
        fails += report("fx  ", type, solo, again, fxRun(type, p, 2)); rows++;
    }
    for (auto& kv : inst::instrumentRegistry()) {
        const std::string key = kv.first;
        if (!only.empty() && !only.count(key)) continue;
        const Buf solo = instRun(key, 1)[0], again = instRun(key, 1)[0];
        fails += report("inst", key, solo, again, instRun(key, 2)); rows++;
    }
    std::printf("api_twins_check: %d devices, %s\n", rows, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
