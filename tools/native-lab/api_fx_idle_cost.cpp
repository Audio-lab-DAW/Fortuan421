// for: task API-39 (7 Dec 2026)
// Every effect of 421Thalamus's device registry (native/engine/core/devices.cpp) at the app's defaults (fx_defaults.h), run
// the way the engine runs it (WorkletShell, native/engine/core/device.h: after 3 s of silent input a device whose
// runsOnSilence() is false is not called). Input: a plucked stereo chord every 250 ms for 2 s, then 10 s of silence,
// 48 kHz, block 128. Checks per device:
//   finite   every sample finite
//   cpu      while the input plays (0 to 2.5 s): the cost in % of one core of the runner (fastest of 3 timings; a report)
//   idle     the last second (11 to 12 s): when the output is silent (under -120 dB) the device costs under half its playing
//            cost + 0.2 % (a denormal stall, or a device that never lets the shell skip it, costs as much as playing);
//            a device that still sounds must be falling 1 dB a second or be under -60 dB (a stuck tail)
// Build and run (repository's root; the engine's build dir with albus built, for librustfft_ffi.a: cmake -S native -B /tmp/nbuild):
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc{,/include} \
//       tools/native-lab/api_fx_idle_cost.cpp native/engine/core/devices.cpp /tmp/nbuild/libal_fdlibm.a \
//       /tmp/nbuild/cargo/release/librustfft_ffi.a -lpthread -ldl -o /tmp/api_fx_idle_cost
//   /tmp/api_fx_idle_cost [type ...]      (exit 1 on a failure; with types: only those)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

struct Res { double cpuPlay = 1e9, cpuTail = 1e9, peakDb = 0, tailDb = 0, tailPrevDb = 0; bool fin = true; };

static Res play(const std::string& type, const JValue& p) {
    const double sr = 48000; const int B = 128; const long N = (long)(12.0 * sr), a1 = (long)(2.5 * sr), t0 = (long)(11.0 * sr), tp = (long)(10.0 * sr);
    Res best;
    for (int rep = 0; rep < 3; rep++) {
        RenderContext c; c.sampleRate = sr; c.bpm = 120;
        auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
        WorkletShell d(std::move(proc), c);
        std::vector<float> iL(B), iR(B), oL(B), oR(B);
        double tPlay = 0, tTail = 0, pk = 0, et = 0, ep = 0; bool fin = true;
        for (long f = 0; f < N; f += B) {
            for (int i = 0; i < B; i++) {
                const double t = (f + i) / sr, ph = std::fmod(t, 0.25);
                const double env = t < 2.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
                iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
                iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
            }
            c.currentFrame = (double)f;
            const auto c0 = std::chrono::steady_clock::now();
            d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
            const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count();
            if (f < a1) tPlay += dt; if (f >= t0) tTail += dt;
            for (int i = 0; i < B; i++) {
                if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) fin = false;
                pk = std::max(pk, (double)std::max(std::fabs(oL[i]), std::fabs(oR[i])));
                const double e = (double)oL[i] * oL[i] + (double)oR[i] * oR[i];
                if (f + i >= t0) et += e; else if (f + i >= tp) ep += e;
            }
        }
        best.cpuPlay = std::min(best.cpuPlay, tPlay / 2.5 * 100); best.cpuTail = std::min(best.cpuTail, tTail * 100);
        best.peakDb = 20 * std::log10(pk + 1e-12); best.tailDb = 10 * std::log10(et / (2.0 * (N - t0)) + 1e-30);
        best.tailPrevDb = 10 * std::log10(ep / (2.0 * (t0 - tp)) + 1e-30); best.fin = best.fin && fin;
    }
    return best;
}

int main(int argc, char** argv) {
    registerCoreDevices();
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    int fails = 0, rows = 0; double worst = 0; std::string worstName;
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (!only.empty() && !only.count(type)) continue;
        JValue p; std::string err; parseJson("{}", p, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) { JValue v; v.t = JValue::Number; v.n = d.v; p.o.push_back({d.key, v}); }
        const Res r = play(type, p);
        const bool idleOk = r.tailDb > -120 || r.cpuTail < 0.5 * r.cpuPlay + 0.2, tailOk = r.tailDb < -60 || r.tailDb < r.tailPrevDb - 1, good = r.fin && idleOk && tailOk;
        // known (API 7 Dec, docs/backlog-log.md): printed as 'known', not failed; remove a name when its lane has changed it
        const char* why = nullptr;
        if (type == "tdelay" && !tailOk && idleOk && r.fin)
            why = "lane L: FXDEF's default Feedback 45 % with Drive 35 % gives the loop a gain of ~1.25 (index.html's tdfb note): rings forever at ~-13 dB, web too";
        static const std::set<std::string> always = {"blur", "conv", "crk", "etape", "reverb", "vdelay"};
        if (always.count(type) && !idleOk && tailOk && r.fin)
            why = "runsOnSilence() is always true (web parity): runs at full cost after its tail is gone (docs/perf/later.md row 34, NB)";
        std::printf("%-6s %-10s cpu %6.3f %%  idle cpu %6.3f %%  peak %+6.1f dBFS  last second %7.1f dB (second before %7.1f)%s%s%s\n",
                    good ? "ok" : why ? "known" : "FAIL", type.c_str(), r.cpuPlay, r.cpuTail, r.peakDb, r.tailDb, r.tailPrevDb,
                    r.fin ? "" : "  NOT FINITE", idleOk ? "" : "  RUNS IN SILENCE", tailOk ? "" : "  TAIL STUCK");
        if (why) std::printf("       ^ known: %s\n", why);
        std::fflush(stdout);
        fails += !good && !why; rows++;
        if (r.cpuPlay > worst) { worst = r.cpuPlay; worstName = type; }
    }
    std::printf("most expensive while playing: %s %.2f %% of one core\napi_fx_idle_cost: %d devices, %s\n", worstName.c_str(), worst, rows, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
