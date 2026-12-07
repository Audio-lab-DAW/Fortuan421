// for: task API-63 (7 Dec 2026)
// "Every main knob changes the sound as its name says" (the native-device 'does it work' list, docs/streamline-2026-11-28.md):
// every knob of every 421Thalamus effect (index.html's FXDEF ranges, dumped by api_fx_ranges.js), one at a time with the
// others at the app's defaults, rendered at its minimum and at its maximum, as the engine runs a device (WorkletShell, a seeded
// AppRandom as an export gives it): a plucked stereo chord every 250 ms for 2 s, a held tone (440 Hz + 6.5 kHz) stepping
// between -8 and -52 dBFS every 125 ms for 1.5 s, then 0.5 s of silence, 48 kHz, block 128, 120 BPM.
// A knob whose two renders differ by less than -90 dB of the defaults' energy does nothing at the defaults; it is tried again
// with every other knob at its maximum, at its minimum and in the middle of its range (a knob that acts only when another one
// is up), then on top of each of the device's menu presets (they set the modes: sync, type, routing; api_fx_presets_dump.js),
// comparing min with max and min with mid (a knob symmetric about its middle). One that does nothing from every starting point is
//   known    in KNOWN below with the reason (a knob that acts only in another mode, a display-only knob, a MIDI device's knob)
//   DEAD     otherwise (exit 1): a knob 421Thalamus ignores (NB's static census, nb_knob_census_check.py, only sees that the
//            name is read), or one that needs a reason added here
// MIDI devices and meter taps (arp, bnotes, chord, mutil, loud, measure, spec, tuner: the page plays or draws them) are skipped.
// Build and run (repository's root; the engine's build dir for the two .a files, as api_fx_extremes.cpp):
//   node tools/native-lab/api_fx_ranges.js /tmp/api_fx_ranges.json; node tools/native-lab/api_fx_presets_dump.js /tmp/api_fxpre.json
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc{,/include} \
//       tools/native-lab/api_fx_dead_knobs.cpp native/engine/core/devices.cpp /tmp/nbuild/libal_fdlibm.a \
//       /tmp/nbuild/cargo/release/librustfft_ffi.a -lpthread -ldl -o /tmp/api_fx_dead_knobs
//   /tmp/api_fx_dead_knobs /tmp/api_fx_ranges.json /tmp/api_fxpre.json [type ...]      (exit 1 on a DEAD knob)
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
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

static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static void put(JValue& o, const std::string& k, double v) { for (auto& d : o.o) if (d.first == k) { d.second = num(v); return; } o.o.push_back({k, num(v)}); }

static std::vector<float> render(const std::string& type, const JValue& p) {
    const double sr = 48000; const int B = 128; const long N = (long)(4.0 * sr);
    RenderContext c; c.sampleRate = sr; c.bpm = 120; AppRandom rnd(std::string("api-dead-knobs")); c.appRandom = &rnd;
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(B), iR(B), oL(B), oR(B), out; out.reserve(2 * N);
    for (long f = 0; f < N; f += B) {
        for (int i = 0; i < B; i++) {
            const double t = (f + i) / sr, ph = std::fmod(t, 0.25);
            const double env = t < 2.0 ? std::min(1.0, ph / 0.005) * std::exp(-ph / 0.12) : 0.0;
            // 2 to 3.5 s: a held tone with high content (De-esser) stepping between -8 and -52 dBFS every 125 ms (gates, releases)
            const double st = t >= 2.0 && t < 3.5 ? (std::fmod(t - 2.0, 0.25) < 0.125 ? 0.4 : 0.0025) : 0.0;
            const double held = st * (std::sin(6.283185307 * 440 * t) + 0.6 * std::sin(6.283185307 * 6500 * t)) / 1.6;
            iL[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t)) + held);
            iR[i] = (float)(0.3 * env * (std::sin(6.283185307 * 220 * t + 0.4) + 0.5 * std::sin(6.283185307 * 331 * t) + 0.3 * std::sin(6.283185307 * 1490 * t + 1.1)) + held);
        }
        c.currentFrame = (double)f;
        d.process(iL.data(), iR.data(), oL.data(), oR.data(), B);
        out.insert(out.end(), oL.begin(), oL.end()); out.insert(out.end(), oR.begin(), oR.end());
    }
    return out;
}
static double energy(const std::vector<float>& a) { double e = 0; for (float x : a) if (std::isfinite(x)) e += (double)x * x; return e; }

// knobs that do nothing at the app's defaults, on purpose (type.knob -> why)
// (API 7 Dec: each read in the device's source; none of the app's defaults or menu presets sets the mode that wakes it)
static const std::map<std::string, std::string> KNOWN = {
    {"bhole.oper", "Orbit's period acts only with Orbit's Sync off (osync free); the defaults and every preset use Note"},
    {"duck.amt", "the Ducker follows its trigger track (keyL/keyR from the bus graph); this test gives it none"},
    {"duck.th", "the Ducker follows its trigger track; none here"}, {"duck.gain", "the Ducker's key gain; no trigger track here"},
    {"duck.at", "the Ducker's attack; no trigger track here"}, {"duck.hd", "the Ducker's hold; no trigger track here"},
    {"duck.rl", "the Ducker's release; no trigger track here"}, {"duck.cv", "the Ducker's curve; no trigger track here"},
    {"duck.ff", "the Ducker's key filter; no trigger track here"},
    {"etape.glide", "glide acts only while a delay time moves; the test holds every time still"},
    {"etape.timeR", "the right side's own time: mode Two with Sync Free only; no preset has both"},
    {"etape.xbias", "cross-feed bias: mode Two with Cross-feed above 0 only; both mode Two presets have Cross-feed 0"},
    {"etape.patlen", "pattern length: Pattern mode only; the default and every preset use One, Two or Bounce"},
    {"shaper.rate", "the LFO Shaper's rate acts only with Sync free (rsync); the default and every preset are synced"},
    {"tstop.stop", "the stop ramp's length acts only when a stop is triggered; the test never triggers one"},
};

static JValue merged(const JValue& base, const JValue& over) {
    JValue r = base;
    for (auto& kv : over.o) { bool done = false; for (auto& d : r.o) if (d.first == kv.first) { d.second = kv.second; done = true; break; } if (!done) r.o.push_back(kv); }
    return r;
}
static double diffDb(const std::vector<float>& a, const std::vector<float>& b, double e0) {
    double ed = 0; for (size_t i = 0; i < a.size() && i < b.size(); i++) { const double x = (double)a[i] - b[i]; if (std::isfinite(x)) ed += x * x; }
    return 10 * std::log10(ed / e0 + 1e-30);
}

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: api_fx_dead_knobs RANGES.json PRESETS.json [type ...]\n"); return 2; }
    JValue R, P; std::string err;
    for (int a = 1; a <= 2; a++) {
        std::ifstream f(argv[a]); std::stringstream ss; ss << f.rdbuf();
        if (!parseJson(ss.str(), a == 1 ? R : P, err)) { std::fprintf(stderr, "api_fx_dead_knobs: cannot read %s (%s)\n", argv[a], err.c_str()); return 2; }
    }
    registerCoreDevices();
    static const std::set<std::string> skip = {"arp", "bnotes", "chord", "mutil", "loud", "measure", "spec", "tuner"};
    std::set<std::string> only; for (int i = 3; i < argc; i++) only.insert(argv[i]);
    int dead = 0, known = 0, knobs = 0, devs = 0;
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (skip.count(type) || (!only.empty() && !only.count(type))) continue;
        const JValue& K = R[type]; if (K.t != JValue::Object) continue;
        JValue base; parseJson("{}", base, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) put(base, d.key, d.v);
        const double e0 = std::max(1e-12, energy(render(type, base)));
        devs++;
        // the starting points: the defaults, every other knob at max, min and mid, then every menu preset of the device
        std::vector<JValue> bases = {base, base, base, base};
        for (auto& k : K.o) { put(bases[1], k.first, k.second.a[1].n); put(bases[2], k.first, k.second.a[0].n); put(bases[3], k.first, 0.5 * (k.second.a[0].n + k.second.a[1].n)); }
        const JValue& PR = P[type];
        if (PR.t == JValue::Object) for (auto& pr : PR.o) if (pr.second.t == JValue::Array && pr.second.a.size() > 1 && pr.second.a[1].t == JValue::Object) bases.push_back(merged(base, pr.second.a[1]));
        for (auto& k : K.o) {
            const double mn = k.second.a[0].n, mx = k.second.a[1].n, md = 0.5 * (mn + mx);
            double db = -300;
            for (const JValue& bs : bases) {
                JValue a = bs; put(a, k.first, mn); JValue b = bs; put(b, k.first, mx); JValue c = bs; put(c, k.first, md);
                const std::vector<float> ra = render(type, a);
                db = std::max(db, diffDb(ra, render(type, b), e0));
                if (db < -90) db = std::max(db, diffDb(ra, render(type, c), e0));   // a knob symmetric about its middle
                if (db >= -90) break;
            }
            knobs++;
            if (db >= -90) continue;
            const std::string id = type + "." + k.first;
            auto it = KNOWN.find(id);
            if (it != KNOWN.end()) { known++; std::printf("known  %-22s %s\n", id.c_str(), it->second.c_str()); }
            else { dead++; std::printf("DEAD   %-22s min %g, mid %g and max %g sound the same from all %zu starting points\n", id.c_str(), mn, md, mx, bases.size()); }
            std::fflush(stdout);
        }
    }
    std::printf("api_fx_dead_knobs: %d devices, %d knobs, %d known, %s\n", devs, knobs, known, dead ? ("DEAD " + std::to_string(dead)).c_str() : "PASS");
    return dead ? 1 : 0;
}
