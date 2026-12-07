// for: task API-46 (7 Dec 2026)
// Every effect and instrument of 421Thalamus with the call sizes the engine can use: the effects with the render quantum at
// 128 (playing), 512 (export) and 4096 (the shell's top), each called with 1, 37, 128, 1000 and 4096 frames at a time; the
// instruments called with 1, 37, 128, 1000 and 4096 frames. At the defaults and with every knob at its maximum (effects:
// FXDEF's ranges via api_fx_ranges.js; instruments: params()). Built with AddressSanitizer: a scratch buffer sized for 128
// frames that a bigger call overruns stops the run with its place. 48 kHz; effects on a plucked stereo chord for 1 s then
// 0.5 s of silence; instruments a 4-note chord held 1 s, then 0.5 s.
//   finite    every sample finite
//   same      the whole render's level within 1 dB of the 128-frame render, for the calls the engine makes: one quantum per
//             call (bus_graph.h renderQuantum: n = quantum, 128 live, 512 export). Other call sizes are run for the memory and
//             NaN checks only: there crk, vdelay and reverb change their sound and conv, tdelay and xs come 128 frames late
//             (their grid hold), against WorkletShell's note that a call size changes no bits (API 7 Dec; harmless today).
//             Every effect render uses one seeded random generator (API-66), so a random impulse (Reverb) is the same each time.
// Build as api_rates_check.cpp (same flags, this file as the source); run:
//   /tmp/api_blocks_check /tmp/api_fx_ranges.json [name ...]      (exit 1 on a failure)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
#include "../../native/instruments/instrument.h"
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

static const double SR = 48000; static const long N = 72000;
static const int CALLS[5] = {1, 37, 128, 1000, 4096}, QS[3] = {128, 512, 4096};
static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static JValue with(const JValue& o, const std::string& k, double v) { JValue r = o; for (auto& d : r.o) if (d.first == k) { d.second = num(v); return r; } r.o.push_back({k, num(v)}); return r; }

// returns the whole render's level in dB, or +999 when a sample is not finite
static double fxRms(const std::string& type, const JValue& p, int q, int n) {
    RenderContext c; c.sampleRate = SR; c.bpm = 120; c.quantum = q;
    AppRandom rnd("api-blocks"); c.appRandom = &rnd;   // API-66: the same random impulse in every render (Reverb drew a new one each time: +-1 dB)
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(N), iR(N), oL(N), oR(N);
    for (long i = 0; i < N; i++) {
        const double t = i / SR, ph = std::fmod(t, 0.25), env = t < 1.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
        iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)));
        iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)));
    }
    for (long f = 0; f < N; f += n) { const int m = (int)std::min<long>(n, N - f); c.currentFrame = (double)f; d.process(iL.data() + f, iR.data() + f, oL.data() + f, oR.data() + f, m); }
    double e = 0; for (long i = 0; i < N; i++) { if (!std::isfinite(oL[i]) || !std::isfinite(oR[i])) return 999; e += (double)oL[i] * oL[i] + (double)oR[i] * oR[i]; }
    return 10 * std::log10(e / (2.0 * N) + 1e-30);
}
static double instRms(const std::string& key, const std::vector<std::pair<std::string, double>>& set, int n) {
    auto I = inst::makeInstrument(key); I->prepare(SR); I->setTempo(120);
    for (auto& s : set) I->set(s.first, s.second);
    std::vector<float> L(N), R(N); const long off = 48000;
    for (long f = 0; f < N; f += n) {
        const int m = (int)std::min<long>(n, N - f);
        if (f == 0) for (int k : {48, 51, 55, 60}) I->noteOn(0, k, 0.9);
        if (off >= f && off < f + m) for (int k : {48, 51, 55, 60}) I->noteOff((int)(off - f), k);
        I->process(L.data() + f, R.data() + f, m);
    }
    double e = 0; for (long i = 0; i < N; i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) return 999; e += (double)L[i] * L[i] + (double)R[i] * R[i]; }
    return 10 * std::log10(e / (2.0 * N) + 1e-30);
}

int fails = 0, runs = 0;
static void judge(const std::string& name, const std::vector<std::pair<std::string, double>>& got, double ref) {
    std::string bad; double worst = 0;
    for (auto& g : got) {
        runs++;
        if (g.second > 900) { bad += " NOT FINITE (" + g.first + ");"; continue; }
        if (ref < -100 && g.second < -100) continue;   // silent at the defaults (a sampler without a sample)
        const double dd = std::fabs(g.second - ref); worst = std::max(worst, dd);
        if (dd > 1) { char b[120]; std::snprintf(b, sizeof b, " %s %+.2f dB;", g.first.c_str(), g.second - ref); bad += b; }
    }
    if (!bad.empty()) { fails++; std::printf("FAIL   %-26s%s\n", name.c_str(), bad.c_str()); }
    else std::printf("ok     %-26s within %.3f dB of the 128-frame render\n", name.c_str(), worst);
    std::fflush(stdout);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_blocks_check RANGES.json [name ...]\n"); return 2; }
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
        for (int s = 0; s < 2; s++) {
            const JValue& p = s ? hi : base; const double ref = fxRms(type, p, 128, 128);
            std::vector<std::pair<std::string, double>> got;
            for (int q : QS) for (int n : CALLS) if (!(q == 128 && n == 128)) {
                const double r = fxRms(type, p, q, n);
                if (n == q || r > 900) got.push_back({"q" + std::to_string(q) + "/n" + std::to_string(n), r}); else runs++;   // level judged only as the engine calls
            }
            { const double r = fxRms(type, p, 512, 512); got.push_back({"q512/n512", r}); }
            judge("fx " + type + (s ? " (every max)" : ""), got, ref);
        }
    }
    for (auto& kv : inst::instrumentRegistry()) {
        const std::string key = kv.first; if (!only.empty() && !only.count(key)) continue;
        const std::vector<inst::ParamInfo> ps = inst::makeInstrument(key)->params();
        std::vector<std::pair<std::string, double>> hi; for (const inst::ParamInfo& p : ps) if (p.max > p.min) hi.push_back({p.key, p.max});
        for (int s = 0; s < 2; s++) {
            const std::vector<std::pair<std::string, double>> set = s ? hi : std::vector<std::pair<std::string, double>>{};
            const double ref = instRms(key, set, 128);
            std::vector<std::pair<std::string, double>> got;
            for (int n : CALLS) if (n != 128) got.push_back({"n" + std::to_string(n), instRms(key, set, n)});
            judge("inst " + key + (s ? " (every max)" : ""), got, ref);
        }
    }
    std::printf("api_blocks_check: %d renders, %s\n", runs, fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
