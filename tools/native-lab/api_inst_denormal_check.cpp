// for: task API-61 (7 Dec 2026)
// Denormal stalls in 421Thalamus's instruments (native/instruments/, makeInstrument). The engine's audio thread does not
// flush denormal numbers for instruments (no FTZ set anywhere in native/), so a voice, filter or effect state decaying
// through the denormal range (under 1.2e-38) can cost many times more per sample on x86 (the Windows app); Apple's M chips
// take no such penalty. Each instrument at its own defaults: a 4-note chord (C3, Eb3, G3, C4, velocity 0.9) held 2 s,
// then 15 s with no key, 48 kHz, block 128, 120 BPM, rendered three times in each float state:
//   web   denormals kept (as the engine runs it)    ftz   flush-to-zero and denormals-are-zero (same instrument, same notes)
// Per 0.25 s window the fastest run is kept. Checks per instrument:
//   finite   every sample finite
//   stall    fewer than 4 windows after the keys let go (4 windows = 1 s) cost in 'web' over 1.8 times the same window in
//            'ftz' AND over 0.3 % of one core more (a sustained denormal stall; single windows are the runner's noise)
//   API_DN_PROFILE=1 prints every window (web/ftz)
// Run it on a quiet machine (a build running beside it gives false stalls).
// Build and run (repository's root; the instruments' objects from cmake -S native -B /tmp/nbuild && cmake --build /tmp/nbuild):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       tools/native-lab/api_inst_denormal_check.cpp /tmp/nbuild/instruments/CMakeFiles/al_instruments.dir/*.o -o /tmp/api_inst_denormal_check
//   /tmp/api_inst_denormal_check [key ...]      (exit 1 on a failure; with keys: only those; x86 only)
#include <xmmintrin.h>
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;

static const double SR = 48000; static const int B = 128; static const double SECS = 17, WIN = 0.25;
static const int NW = (int)(SECS / WIN);

struct Run { std::vector<double> w; long denorm = 0; bool fin = true; };

static Run play(const std::string& key, bool ftz) {
    const long N = (long)(SECS * SR);
    Run r; r.w.assign(NW, 0);
    const unsigned saved = _mm_getcsr();
    _mm_setcsr(ftz ? ((saved | 0x8040u) & ~0x6000u) : (saved & ~0x8040u & ~0x6000u));
    auto I = makeInstrument(key); I->prepare(SR); I->setTempo(120);
    _mm_setcsr(saved);
    std::vector<float> L(B), R(B);
    const int ks[4] = {48, 51, 55, 60};
    for (long f = 0; f < N; f += B) {
        const auto c0 = std::chrono::steady_clock::now();
        _mm_setcsr(ftz ? ((saved | 0x8040u) & ~0x6000u) : (saved & ~0x8040u & ~0x6000u));
        if (f == 0) for (int k : ks) I->noteOn(64, k, 0.9);
        if (f == (long)(2.0 * SR)) for (int k : ks) I->noteOff(0, k);
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        I->process(L.data(), R.data(), B);
        _mm_setcsr(saved);
        r.w[std::min(NW - 1, (int)(f / SR / WIN))] += std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count();
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) r.fin = false;
            if ((L[i] != 0 && std::fabs(L[i]) < FLT_MIN) || (R[i] != 0 && std::fabs(R[i]) < FLT_MIN)) r.denorm++;
        }
    }
    for (double& x : r.w) x = x / WIN * 100;   // % of one core
    return r;
}

static Run best(const std::string& key, bool ftz) {
    Run a = play(key, ftz);
    for (int k = 0; k < 2; k++) {
        Run b = play(key, ftz);
        for (int i = 0; i < NW; i++) a.w[i] = std::min(a.w[i], b.w[i]);
        a.fin = a.fin && b.fin; a.denorm = std::max(a.denorm, b.denorm);
    }
    return a;
}

int main(int argc, char** argv) {
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    int fails = 0, rows = 0;
    const int w0 = (int)(2.0 / WIN);
    for (auto& kv : instrumentRegistry()) {
        const std::string key = kv.first;
        if (!only.empty() && !only.count(key)) continue;
        const Run web = best(key, false), ftz = best(key, true);
        double playc = 0; for (int i = 0; i < w0; i++) playc += web.w[i]; playc /= w0;
        double mWeb = 0, mFtz = 0; int slow = 0;
        for (int i = w0; i < NW; i++) {
            mWeb += web.w[i] / (NW - w0); mFtz += ftz.w[i] / (NW - w0);
            if (web.w[i] > 1.8 * ftz.w[i] && web.w[i] - ftz.w[i] > 0.3) slow++;
        }
        const bool stall = slow >= 4, good = web.fin && ftz.fin && !stall;
        std::printf("%-5s %-12s chord %6.3f %%  tail mean %6.3f %% (ftz %6.3f %%)  slow windows %2d of %d  denormal out %ld%s%s\n",
                    good ? "ok" : "FAIL", key.c_str(), playc, mWeb, mFtz, slow, NW - w0, web.denorm,
                    web.fin && ftz.fin ? "" : "  NOT FINITE", stall ? "  DENORMAL STALL" : "");
        if (std::getenv("API_DN_PROFILE")) {
            for (int i = 0; i < NW; i++) std::printf(" %.2f:%.2f/%.2f", i * WIN, web.w[i], ftz.w[i]);
            std::printf("\n");
        }
        std::fflush(stdout);
        fails += !good; rows++;
    }
    std::printf("api_inst_denormal_check: %d instruments, %s\n", rows, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
