// for: task API-61 (7 Dec 2026)
// Denormal stalls in 421Thalamus's effects. The engine runs every worklet device with denormal numbers KEPT (WebFloatState
// in native/engine/core/graph.h, as Chromium's worklet thread), so a filter or delay state that decays through the denormal
// range (under 1.2e-38) can cost many times more per sample on x86 (the Windows app); Apple's M chips take no such penalty.
// Each effect of the registry at the app's defaults (fx_defaults.h) through WorkletShell: a plucked stereo chord every 250 ms
// for 2 s, then 15 s of silence, 48 kHz, block 128, rendered twice in each float state:
//   web   denormals kept (the engine's state)        ftz   flush-to-zero and denormals-are-zero (the same device, same input)
// Per 0.25 s window the faster of the two runs is kept. Checks per device:
//   finite   every sample finite
//   stall    fewer than 4 tail windows (2 s to the end; 4 windows = 1 s) cost in 'web' over 1.8 times the same window in 'ftz'
//            AND over 0.3 % of one core more (a sustained denormal stall; single windows are the runner's noise); printed:
//            playing cost, the tail's mean cost in both states, the slow windows, denormal output samples
//   API_DN_PROFILE=1 prints every window (web/ftz)
// Build and run (repository's root; cmake -S native -B /tmp/nbuild && cmake --build /tmp/nbuild, for the two .a files):
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc{,/include} \
//       tools/native-lab/api_fx_denormal_check.cpp native/engine/core/devices.cpp /tmp/nbuild/libal_fdlibm.a \
//       /tmp/nbuild/cargo/release/librustfft_ffi.a -lpthread -ldl -o /tmp/api_fx_denormal_check
//   /tmp/api_fx_denormal_check [type ...]      (exit 1 on a failure; with types: only those; x86 only)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include <xmmintrin.h>
#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

static const double SR = 48000; static const int B = 128; static const double SECS = 17, WIN = 0.25;
static const int NW = (int)(SECS / WIN);

struct Run { std::vector<double> w; long denorm = 0; bool fin = true; };

static Run play(const std::string& type, const JValue& p, bool ftz) {
    const long N = (long)(SECS * SR);
    Run r; r.w.assign(NW, 0);
    RenderContext c; c.sampleRate = SR; c.bpm = 120;
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(B), iR(B), oL(B), oR(B);
    const unsigned saved = _mm_getcsr();
    for (long f = 0; f < N; f += B) {
        for (int i = 0; i < B; i++) {
            const double t = (f + i) / SR, ph = std::fmod(t, 0.25);
            const double env = t < 2.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
            iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
            iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
        }
        c.currentFrame = (double)f;
        const auto c0 = std::chrono::steady_clock::now();
        _mm_setcsr(ftz ? ((saved | 0x8040u) & ~0x6000u) : (saved & ~0x8040u & ~0x6000u));
        d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
        _mm_setcsr(saved);
        r.w[std::min(NW - 1, (int)(f / SR / WIN))] += std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count();
        for (int i = 0; i < B; i++) {
            if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) r.fin = false;
            if ((oL[i] != 0 && std::fabs(oL[i]) < FLT_MIN) || (oR[i] != 0 && std::fabs(oR[i]) < FLT_MIN)) r.denorm++;
        }
    }
    for (double& x : r.w) x = x / WIN * 100;   // % of one core
    return r;
}

static Run best(const std::string& type, const JValue& p, bool ftz) {
    Run a = play(type, p, ftz);
    for (int k = 0; k < 2; k++) {
        Run b = play(type, p, ftz);
        for (int i = 0; i < NW; i++) a.w[i] = std::min(a.w[i], b.w[i]);
        a.fin = a.fin && b.fin; a.denorm = std::max(a.denorm, b.denorm);
    }
    return a;
}

int main(int argc, char** argv) {
    registerCoreDevices();
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    int fails = 0, rows = 0;
    const int w0 = (int)(2.0 / WIN), wp = (int)(2.0 / WIN);
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (!only.empty() && !only.count(type)) continue;
        JValue p; std::string err; parseJson("{}", p, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) { JValue v; v.t = JValue::Number; v.n = d.v; p.o.push_back({d.key, v}); }
        const Run web = best(type, p, false), ftz = best(type, p, true);
        double playc = 0; for (int i = 0; i < wp; i++) playc += web.w[i]; playc /= wp;
        double mWeb = 0, mFtz = 0; int slow = 0;
        for (int i = w0; i < NW; i++) {
            mWeb += web.w[i] / (NW - w0); mFtz += ftz.w[i] / (NW - w0);
            if (web.w[i] > 1.8 * ftz.w[i] && web.w[i] - ftz.w[i] > 0.3) slow++;
        }
        const bool stall = slow >= 4, good = web.fin && ftz.fin && !stall;
        std::printf("%-5s %-10s play %6.3f %%  tail mean %6.3f %% (ftz %6.3f %%)  slow windows %2d of %d  denormal out %ld%s%s\n",
                    good ? "ok" : "FAIL", type.c_str(), playc, mWeb, mFtz, slow, NW - w0, web.denorm,
                    web.fin && ftz.fin ? "" : "  NOT FINITE", stall ? "  DENORMAL STALL" : "");
        if (std::getenv("API_DN_PROFILE")) {
            for (int i = 0; i < NW; i++) std::printf(" %.2f:%.2f/%.2f", i * WIN, web.w[i], ftz.w[i]);
            std::printf("\n");
        }
        std::fflush(stdout);
        fails += !good; rows++;
    }
    std::printf("api_fx_denormal_check: %d devices, %s\n", rows, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
