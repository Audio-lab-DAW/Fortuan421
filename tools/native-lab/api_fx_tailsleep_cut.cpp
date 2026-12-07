// for: task API-70 (7 Dec 2026)
// alengine 1.21 (task NB, perf row 34) stops calling Reverb, Convolution, Echo Tape, Vector delay, Blur and Fractal once
// their output has stayed under -140 dB with silent input for tailSleepSec(). This check makes sure the sleep never CUTS a
// tail that is still there and that a device wakes cleanly. Every knob of these six at both ends of the page's range
// (api_fx_ranges.js), one at a time, plus the defaults and every knob at its maximum. Each case is rendered twice, 48 kHz,
// block 128: A as the engine runs it (WorkletShell), B called directly every block (never sleeps; the shell's tiny-value
// guard is copied). Input: a plucked stereo chord for 0.5 s, silence, and a second chord starting at 20 s + 37 frames
// (inside a window, so the shell's catch-up path runs). Checks:
//   cut    before the second chord, max |A - B| under -90 dBFS (A and B are the same code: they differ only where A slept)
//   wake   after the second chord: A is finite, its peak within 6 dB of B's (B keeps LFO phases A skipped: not bit-equal),
//          and A's largest sample-to-sample step in the first 10 ms is at most 4x B's + 0.001 (no click on waking)
//   slept  a report: when A fell asleep (or 'never': a loop that rings for ever keeps it awake, by design)
// Build and run (repository's root; the engine's build dir with albus built: cmake -S native -B /tmp/nbuild):
//   node tools/native-lab/api_fx_ranges.js /tmp/api_fx_ranges.json
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc{,/include} \
//       tools/native-lab/api_fx_tailsleep_cut.cpp native/engine/core/devices.cpp /tmp/nbuild/libal_fdlibm.a \
//       /tmp/nbuild/cargo/release/librustfft_ffi.a -lpthread -ldl -o /tmp/api_fx_tailsleep_cut
//   /tmp/api_fx_tailsleep_cut /tmp/api_fx_ranges.json [--q 1024 --b 256] [--sr 192000] [type ...]      (exit 1 on a failure; --q/--b: an export's
//   larger window and call size, default 128/128 as when playing)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include "apprandom.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static void put(JValue& o, const std::string& k, double v) { for (auto& d : o.o) if (d.first == k) { d.second = num(v); return; } o.o.push_back({k, num(v)}); }

struct Res { double cutDb = -999, cutAt = 0, sleptAt = -1, pkA = 0, pkB = 0, stepA = 0, stepB = 0; bool fin = true; };

static double SR = 48000; static int B = 128, Q = 128;   // call size and the engine's window (quantum): --q Q --b B
static long N = 0, W2 = 0;   // set in main() from SR

static void input(long f, float* iL, float* iR) {
    for (int i = 0; i < B; i++) {
        const long n = f + i; double t, env = 0;
        if (n < (long)(0.5 * SR)) t = n / SR; else if (n >= W2 && n < W2 + (long)(0.5 * SR)) t = (n - W2) / SR; else t = -1;
        if (t >= 0) env = std::min(1.0, t / 0.005) * std::exp(-t / 0.12);
        iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
        iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
    }
}

static Res run(const std::string& type, const JValue& p) {
    Res r;
    RenderContext ca; ca.sampleRate = SR; ca.bpm = 120; ca.quantum = Q;
    AppRandom ra("api65"), rb("api65"); ca.appRandom = &ra;   // the Space reverb draws its impulse: the same numbers in A and B
    RenderContext cb = ca; cb.appRandom = &rb;
    auto pa = deviceRegistry()[type](ca); pa->init(p); pa->ready();
    WorkletShell a(std::move(pa), ca);
    auto pb = deviceRegistry()[type](cb); pb->init(p); pb->ready();
    std::vector<float> iL(B), iR(B), aL(B), aR(B), bL(B), bR(B);
    float lastA = 0, lastB = 0; int c16 = 0;
    for (long f = 0; f < N; f += B) {
        input(f, iL.data(), iR.data());
        ca.currentFrame = cb.currentFrame = (double)f;
        a.process(iL.data(), iR.data(), aL.data(), aR.data(), B);
        pb->keyPos = 0; pb->auxPos = 0; pb->winStart = (double)(f - f % Q); pb->winOff = (int)(f % Q);
        pb->process(iL.data(), iR.data(), bL.data(), bR.data(), B);
        if (pb->worklet() && (f + B) % Q == 0 && ++c16 >= 16) { c16 = 0; pb->flushTiny(); }
        if (r.sleptAt < 0 && f < W2 && a.tailAsleep()) r.sleptAt = f / SR;
        for (int i = 0; i < B; i++) {
            const long n = f + i;
            if (!std::isfinite(aL[i]) || !std::isfinite(aR[i])) r.fin = false;
            if (n < W2) {
                const double d = std::max(std::fabs((double)aL[i] - bL[i]), std::fabs((double)aR[i] - bR[i]));
                const double db = 20 * std::log10(d + 1e-30);
                if (db > r.cutDb) { r.cutDb = db; r.cutAt = n / SR; }
            } else {
                r.pkA = std::max(r.pkA, (double)std::max(std::fabs(aL[i]), std::fabs(aR[i])));
                r.pkB = std::max(r.pkB, (double)std::max(std::fabs(bL[i]), std::fabs(bR[i])));
                if (n < W2 + (long)(0.01 * SR)) {
                    r.stepA = std::max(r.stepA, (double)std::fabs(aL[i] - lastA)); r.stepB = std::max(r.stepB, (double)std::fabs(bL[i] - lastB));
                }
            }
            lastA = aL[i]; lastB = bL[i];
        }
    }
    return r;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_fx_tailsleep_cut RANGES.json [type ...]\n"); return 2; }
    std::ifstream fi(argv[1]); std::stringstream ss; ss << fi.rdbuf(); JValue R; std::string err;
    if (!parseJson(ss.str(), R, err)) { std::fprintf(stderr, "api_fx_tailsleep_cut: cannot read %s (%s)\n", argv[1], err.c_str()); return 2; }
    registerCoreDevices();
    std::set<std::string> only;
    for (int i = 2; i < argc; i++) { const std::string a = argv[i]; if (a == "--q" && i + 1 < argc) Q = std::atoi(argv[++i]); else if (a == "--b" && i + 1 < argc) B = std::atoi(argv[++i]); else if (a == "--sr" && i + 1 < argc) SR = std::atof(argv[++i]); else only.insert(a); }
    N = (long)(26.0 * SR); W2 = (long)(20.0 * SR) + 37;
    if (B < 1 || Q < B || Q % B) { std::fprintf(stderr, "api_fx_tailsleep_cut: --q must be a multiple of --b\n"); return 2; }
    int fails = 0, runs = 0, slept = 0;
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (!only.empty() && !only.count(type)) continue;
        { RenderContext c; c.sampleRate = SR; auto pr = kv.second(c); if (!(pr->tailSleepSec() > 0) && only.empty()) continue; }
        const JValue& K = R[type]; if (K.t != JValue::Object) { std::printf("no ranges for %s\n", type.c_str()); continue; }
        JValue base; parseJson("{}", base, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) put(base, d.key, d.v);
        std::vector<std::pair<std::string, JValue>> cases; cases.push_back({"defaults", base});
        JValue hi = base;
        for (auto& k : K.o) {
            const double mn = k.second.a[0].n, mx = k.second.a[1].n;
            JValue a = base; put(a, k.first, mn); cases.push_back({k.first + " min", a});
            JValue b = base; put(b, k.first, mx); cases.push_back({k.first + " max", b});
            put(hi, k.first, mx);
        }
        cases.push_back({"every knob max", hi});
        for (auto& c : cases) {
            const Res r = run(type, c.second); runs++;
            const double gA = 20 * std::log10(r.pkA + 1e-12), gB = 20 * std::log10(r.pkB + 1e-12);
            const bool cutOk = r.cutDb < -90, wakeOk = r.fin && (std::fabs(gA - gB) <= 6 || (gA < -60 && gB < -60)) && r.stepA <= 4 * r.stepB + 0.001;
            if (r.sleptAt >= 0) slept++;
            char sl[32]; if (r.sleptAt >= 0) std::snprintf(sl, sizeof sl, "%.1f s", r.sleptAt); else std::snprintf(sl, sizeof sl, "never");
            const bool good = cutOk && wakeOk;
            std::printf("%-4s %-7s %-26s slept %-7s cut %7.1f dB at %5.2f s  wake peak A %+6.1f B %+6.1f dB  step A %.4f B %.4f%s%s\n",
                        good ? "ok" : "FAIL", type.c_str(), c.first.c_str(), sl, r.cutDb, r.cutAt, gA, gB, r.stepA, r.stepB,
                        cutOk ? "" : "  TAIL CUT", wakeOk ? "" : (r.fin ? "  BAD WAKE" : "  NOT FINITE"));
            std::fflush(stdout);
            fails += !good;
        }
    }
    std::printf("api_fx_tailsleep_cut (window %d, calls %d, %.0f Hz): %d renders, %d fell asleep, %s\n", Q, B, SR, runs, slept, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
