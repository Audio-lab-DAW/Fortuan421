// for: task API-42 (7 Dec 2026)
// Every knob of every 421Thalamus instrument (native/instruments/, Instrument::params(): min, max, default) at both ends, one
// knob at a time with the others at their defaults, plus every knob at its minimum and every knob at its maximum together.
// The native-device 'does it work' list (docs/streamline-2026-11-28.md): no NaN, no runaway level. A 4-note chord (C3, Eb3,
// G3, C4, velocity 0.9) held 1.5 s, then 1.5 s with no key, 48 kHz, block 128, 120 BPM.
//   finite    every sample finite
//   level     peak under +40 dBFS after taking off what the instrument's own output knob adds (og, out, vol or level in dB set
//             above 0; Vector Grain with every knob at the top: +44.6 dBFS, of which Output gives 24 dB and 16 grains x 4
//             notes the rest; it decays after the keys let go). A runaway grows far past it, or to Inf.
// Build and run (repository's root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/api_inst_extremes.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/api_inst_extremes
//   /tmp/api_inst_extremes [key ...]      (exit 1 on a failure)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;

static double render(const std::string& key, const std::vector<std::pair<std::string, double>>& set) {
    const double sr = 48000; const int B = 128; const long N = (long)(3.0 * sr);
    auto I = makeInstrument(key); I->prepare(sr); I->setTempo(120);
    for (auto& s : set) I->set(s.first, s.second);
    std::vector<float> L(B), R(B); double pk = 0; const int ks[4] = {48, 51, 55, 60};
    for (long f = 0; f < N; f += B) {
        if (f == 0) for (int k : ks) I->noteOn(64, k, 0.9);
        if (f == (long)(1.5 * sr) / B * B) for (int k : ks) I->noteOff(0, k);   // on a block boundary (1.5 s is not one)
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        I->process(L.data(), R.data(), B);
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) return 999;
            pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
        }
    }
    return 20 * std::log10(pk + 1e-12);
}

int main(int argc, char** argv) {
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    int fails = 0, runs = 0, insts = 0, knobs = 0;
    struct Loud { double db; std::string what; }; std::vector<Loud> loud;
    for (auto& kv : instrumentRegistry()) {
        const std::string key = kv.first;
        if (!only.empty() && !only.count(key)) continue;
        auto I = makeInstrument(key); const std::vector<ParamInfo> ps = I->params();
        std::vector<std::pair<std::string, std::vector<std::pair<std::string, double>>>> cases;
        std::vector<std::pair<std::string, double>> lo, hi;
        for (const ParamInfo& p : ps) {
            if (!(p.max > p.min)) continue;
            cases.push_back({p.key + " min", {{p.key, p.min}}}); cases.push_back({p.key + " max", {{p.key, p.max}}});
            lo.push_back({p.key, p.min}); hi.push_back({p.key, p.max}); knobs++;
        }
        cases.push_back({"every knob min", lo}); cases.push_back({"every knob max", hi});
        insts++;
        for (auto& c : cases) {
            double outDb = 0;   // what the output knob adds on purpose
            for (auto& s : c.second) for (const ParamInfo& p : ps)
                if (p.key == s.first && p.unit == "dB" && (p.key == "og" || p.key == "out" || p.key == "vol" || p.key == "level")) outDb += std::max(0.0, s.second);
            const double db = render(key, c.second) - (outDb > 0 ? outDb : 0); runs++;
            const std::string what = key + " " + c.first;
            if (db >= 40) { fails++; std::printf("FAIL   %-34s %s\n", what.c_str(), db > 900 ? "NOT FINITE" : ("peak " + std::to_string(db) + " dBFS").c_str()); std::fflush(stdout); }
            else loud.push_back({db, what});
        }
    }
    std::sort(loud.begin(), loud.end(), [](const Loud& a, const Loud& b) { return a.db > b.db; });
    for (size_t i = 0; i < loud.size() && i < 5; i++) std::printf("loudest %zu: %-34s %+.1f dBFS (output knob taken off)\n", i + 1, loud[i].what.c_str(), loud[i].db);
    std::printf("api_inst_extremes: %d instruments, %d knobs, %d renders, %s\n", insts, knobs, runs, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
