// for: task API-40 (7 Dec 2026)
// Every instrument of 421Thalamus's registry (native/instruments/, makeInstrument) at its own defaults: a 4-note chord
// (C3, Eb3, G3, C4, velocity 0.9) held 2 s, then 10 s with no key, 48 kHz, block 128, 120 BPM. The native-device 'does it work' list
// (docs/streamline-2026-11-28.md): finite, no stuck tail, no cost once silent (a denormal stall or a voice never freed).
// Checks per instrument:
//   finite   every sample finite
//   cpu      the chord (0 to 2.5 s) in % of one core of the runner (fastest of 3 timings; a report)
//   idle     the last second (11 to 12 s, 10 s after the keys let go): under -60 dB or falling 1 dB a second; when it is silent
//            (under -120 dB) it costs under half the chord's cost + 0.2 %
// Build and run (repository's root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/api_inst_idle_cost.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/api_inst_idle_cost
//   /tmp/api_inst_idle_cost [key ...]      (exit 1 on a failure; with keys: only those)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;

struct Res { double cpuPlay = 1e9, cpuTail = 1e9, peakDb = 0, tailDb = 0, tailPrevDb = 0; bool fin = true; };

static Res play(const std::string& key) {
    const double sr = 48000; const int B = 128; const long N = (long)(12.0 * sr), a1 = (long)(2.5 * sr), t0 = (long)(11.0 * sr), tp = (long)(10.0 * sr);
    Res best;
    for (int rep = 0; rep < 3; rep++) {
        auto I = makeInstrument(key); I->prepare(sr); I->setTempo(120);
        std::vector<float> L(B), R(B);
        double tPlay = 0, tTail = 0, pk = 0, et = 0, ep = 0; bool fin = true;
        const int ks[4] = {48, 51, 55, 60};
        for (long f = 0; f < N; f += B) {
            const auto c0 = std::chrono::steady_clock::now();
            if (f == 0) for (int k : ks) I->noteOn(64, k, 0.9);
            if (f == (long)(2.0 * sr)) for (int k : ks) I->noteOff(0, k);
            std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
            I->process(L.data(), R.data(), B);
            const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count();
            if (f < a1) tPlay += dt; if (f >= t0) tTail += dt;
            for (int i = 0; i < B; i++) {
                if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false;
                pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
                const double e = (double)L[i] * L[i] + (double)R[i] * R[i];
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
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    int fails = 0, rows = 0; double worst = 0; std::string worstName;
    for (auto& kv : instrumentRegistry()) {
        const std::string key = kv.first;
        if (!only.empty() && !only.count(key)) continue;
        const Res r = play(key);
        const bool idleOk = r.tailDb > -120 || r.cpuTail < 0.5 * r.cpuPlay + 0.2, tailOk = r.tailDb < -60 || r.tailDb < r.tailPrevDb - 1, good = r.fin && idleOk && tailOk;
        // known (API 7 Dec): Sing Synth (vxsyn, lane V) renders its one voice always (it follows the microphone): ~0.45 % of a core
        const bool known = !good && key == "vxsyn" && r.fin && tailOk && r.cpuTail < 1.0;
        std::printf("%-6s %-12s cpu %6.3f %%  idle cpu %6.3f %%  peak %+6.1f dBFS  last second %7.1f dB (second before %7.1f)%s%s%s\n",
                    good ? "ok" : known ? "known" : "FAIL", key.c_str(), r.cpuPlay, r.cpuTail, r.peakDb, r.tailDb, r.tailPrevDb,
                    r.fin ? "" : "  NOT FINITE", idleOk ? "" : "  RUNS IN SILENCE", tailOk ? "" : "  TAIL STUCK");
        std::fflush(stdout);
        fails += !good && !known; rows++;
        if (r.cpuPlay > worst) { worst = r.cpuPlay; worstName = key; }
    }
    std::printf("most expensive chord: %s %.2f %% of one core\napi_inst_idle_cost: %d instruments, %s\n", worstName.c_str(), worst, rows, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
