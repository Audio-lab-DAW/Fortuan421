// for: task API-38 (7 Dec 2026)
// Every preset of Proxima Centauri ('acen', docs/alpha-centauri-presets.json, 20) and Quasar ('quasar', docs/quasar-presets.json
// via native/instruments/tests/presets_qs.h, 16), at Morph 0 and (when the preset has a State B) Morph 100, in the native engine:
// a 4-note chord (the preset's own test key, +3, +7, +12) held 2 s, then 6 s more, 48 kHz, block 128; and the key alone. The user's
// 'a native device is done when it works' list (docs/streamline-2026-11-28.md): no NaN, no runaway level, no denormal stall,
// CPU within budget. The other checks (acen_check R4b, quasar_check T6) play one note per preset; this one plays chords and
// times them. Checks per preset:
//   finite      every sample finite
//   level       the chord's peak at most 12.1 dB over the key alone (4 voices in phase add 12 dB; a runaway grows past it)
//   cpu         4 voices sounding (0 to 2.5 s): under 25 % of one core of the runner (the fastest of 3 timings)
//   tail        the last second (7 to 8 s, 5 s after the keys let go): under -60 dB or still falling 1 dB a second (a long
//               Space, release or one-shot is allowed to ring, a stuck one is not; Quasar's Merger Impact: Expansion 85 %
//               falls ~2.2 dB a second for 30 s, by design); when it is silent (under -120 dB) it costs
//               under half the sounding cost + 0.5 % (a denormal stall or a voice never freed costs as much as playing)
// Build (from the repository's root), against the instruments' objects (cmake -S native/instruments -B /tmp/binst):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/api_presets_cost.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/api_presets_cost
// Usage (repository's root): /tmp/api_presets_cost      (exit 1 on a failure; prints one row per preset and the worst ones)
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
#include "../../native/instruments/tests/presets_qs.h"

using namespace al::inst;
using al::JValue; using al::parseJson;

namespace {
int fails = 0;
struct Res { double cpuPlay, cpuTail, peakDb, tailDb, tailPrevDb; bool fin; double oneDb; };

Res play(const std::string& type, const JValue& o, int key, double bpm) {
    const double sr = 48000; const int B = 128; const long N = (long)(8.0 * sr);
    const long a1 = (long)(2.5 * sr), t0 = (long)(7.0 * sr), tp = (long)(6.0 * sr);
    Res best{1e9, 1e9, 0, 0, 0, true, 0};
    for (int rep = 0; rep < 4; rep++) {   // rep 3: the key alone, not timed
        auto I = makeInstrument(type); I->prepare(sr); I->setJson(o); I->setTempo(bpm);
        std::vector<float> L(N, 0), R(N, 0);
        double tPlay = 0, tTail = 0;
        const int ks[4] = {key, key + 3, key + 7, key + 12};
        for (long f = 0; f < N; f += B) {
            const int m = (int)std::min<long>(B, N - f);
            const auto c0 = std::chrono::steady_clock::now();
            if (f == (long)(0.01 * sr) / B * B) for (int k : ks) { I->noteOn(0, k, 0.9); if (rep == 3) break; }
            if (f == (long)(2.0 * sr) / B * B) for (int k : ks) { I->noteOff(0, k); if (rep == 3) break; }
            I->process(L.data() + f, R.data() + f, m);
            const double dt = std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count();
            if (f < a1) tPlay += dt; if (f >= t0) tTail += dt;
        }
        if (rep == 3) { double p1 = 0; for (long i = 0; i < N; i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) best.fin = false; p1 = std::max(p1, (double)std::max(std::fabs(L[i]), std::fabs(R[i]))); }
            best.oneDb = 20 * std::log10(p1 + 1e-12); continue; }
        Res r; r.fin = true; double pk = 0, et = 0, ep = 0;
        for (long i = 0; i < N; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) r.fin = false;
            pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i])));
            if (i >= t0) et += (double)L[i] * L[i] + (double)R[i] * R[i];
            else if (i >= tp) ep += (double)L[i] * L[i] + (double)R[i] * R[i];
        }
        r.peakDb = 20 * std::log10(pk + 1e-12);
        r.tailDb = 10 * std::log10(et / (2.0 * (N - t0)) + 1e-30);
        r.tailPrevDb = 10 * std::log10(ep / (2.0 * (t0 - tp)) + 1e-30);
        r.cpuPlay = tPlay / 2.5 * 100; r.cpuTail = tTail / 1.0 * 100;
        best.cpuPlay = std::min(best.cpuPlay, r.cpuPlay); best.cpuTail = std::min(best.cpuTail, r.cpuTail);
        best.peakDb = r.peakDb; best.tailDb = r.tailDb; best.tailPrevDb = r.tailPrevDb; best.fin = best.fin && r.fin;
    }
    return best;
}

int rows = 0; double worstCpu = 0, worstTailCpu = 0; std::string worstName, worstTailName;
void check(const std::string& name, const Res& r) {
    const bool cpuOk = r.cpuPlay < 25, tailCpuOk = r.tailDb > -120 || r.cpuTail < 0.5 * r.cpuPlay + 0.5,
               tailLvOk = r.tailDb < -60 || r.tailDb < r.tailPrevDb - 1, lvOk = r.peakDb <= r.oneDb + 12.1;
    const bool good = r.fin && cpuOk && tailCpuOk && tailLvOk && lvOk;
    std::printf("%-6s %-34s cpu %5.2f %%  tail cpu %5.2f %%  peak %+5.1f dBFS (key alone %+5.1f)  tail %7.1f dB (second before %7.1f)%s%s%s%s%s\n",
                good ? "ok" : "FAIL", name.c_str(), r.cpuPlay, r.cpuTail, r.peakDb, r.oneDb, r.tailDb, r.tailPrevDb,
                r.fin ? "" : "  NOT FINITE", cpuOk ? "" : "  CPU", tailCpuOk ? "" : "  TAIL CPU", tailLvOk ? "" : "  TAIL STUCK", lvOk ? "" : "  RUNAWAY");
    if (!good) fails++;
    rows++;
    if (r.cpuPlay > worstCpu) { worstCpu = r.cpuPlay; worstName = name; }
    if (r.cpuTail > worstTailCpu) { worstTailCpu = r.cpuTail; worstTailName = name; }
}
std::string slurp(const char* p) { std::ifstream f(p); std::stringstream ss; ss << f.rdbuf(); return ss.str(); }
void put(JValue& o, const std::string& k, const JValue& v) { for (auto& d : o.o) if (d.first == k) { d.second = v; return; } o.o.push_back({k, v}); }
}  // namespace

int main() {
    JValue P, Rf; std::string err;
    if (!parseJson(slurp("docs/alpha-centauri-presets.json"), P, err) || !parseJson(slurp("tools/as-lab/reference.json"), Rf, err)) {
        std::fprintf(stderr, "api_presets_cost: run from the repository's root\n"); return 2;
    }
    // Proxima Centauri: the defaults plus the preset's set (as the app and acen_check R4b do), key and tempo from the lab's test
    for (const JValue& pr : P["presets"].a) {
        JValue o = P["defaults"];
        for (const auto& kv : pr["set"].o) put(o, kv.first, kv.second);
        const std::string name = pr["name"].str(); const JValue& t = Rf["presets"][name]["test"];
        const int key = (int)t["key"].num(48); const double bpm = t["bpm"].num(145);
        check("Proxima " + name, play("acen", o, key, bpm));
        if (!pr["set"]["b"].o.empty()) { JValue m = o; JValue h; parseJson("100", h, err); put(m, "morph", h); check("Proxima " + name + " Morph 100", play("acen", m, key, bpm)); }
    }
    // Quasar: presets_qs.h holds each preset's whole set and QS1's notes ("t:dur:key,..."): the chord stands on the first key
    for (const QsPreset& q : kQsPresets) {
        JValue o; parseJson(q.json, o, err); int key = 60; double t, d; std::sscanf(q.notes, "%lf:%lf:%d", &t, &d, &key);
        check(std::string("Quasar ") + q.name, play("quasar", o, key, 120));
        if (std::string(q.json).find("\"b\":{}") == std::string::npos) { JValue m = o; JValue h; parseJson("100", h, err); put(m, "morph", h); check(std::string("Quasar ") + q.name + " Morph 100", play("quasar", m, key, 120)); }
    }
    std::printf("worst sounding cost: %s %.2f %% of one core (4 voices); worst tail cost: %s %.2f %%\n", worstName.c_str(), worstCpu, worstTailName.c_str(), worstTailCpu);
    std::printf("api_presets_cost: %d rows, %s\n", rows, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
