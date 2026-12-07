// for: task API-64 (7 Dec 2026)
// "Every main knob changes the sound as its name says" (the native-device 'does it work' list, docs/streamline-2026-11-28.md)
// for the instruments: every knob of every 421Thalamus instrument (native/instruments/, Instrument::params(): min, max,
// default), rendered at its minimum, middle and maximum: a 4-note chord (C3, Eb3, G3, C4, velocity 0.9) from 0 to 1.5 s, a
// second chord (F3, A3, D4, velocity 0.6) from 1.4 s (overlapping: legato and glide) to 2.5 s, one low note (C2, velocity
// 0.3) from 2.6 to 2.9 s, keys 36 to 51 (every drum pad) one after the other from 2.95 s, 50 ms each, then silence to
// 3.5 s; every event at its own sample inside the block; 48 kHz, block 128, 120 BPM.
// A knob whose min and max (and min and mid: a knob symmetric about its middle) differ by less than -90 dB of the defaults'
// energy is tried again with every other knob at its maximum, minimum and middle, then on top of each of the instrument's
// menu presets (setJson with the page's whole t.inst, api_inst_presets_dump.js; they set the modes). One that does nothing
// from every starting point is
//   known    in KNOWN below with the reason (it needs a sample, a pad, the microphone, MIDI controllers the test does not send)
//   fine     a fine knob (ParamInfo.main false: mod envelopes, MSEG, XY box...) that acts only in a mode: listed for review
//   DEAD     a main knob otherwise (exit 1)
// Starting points are capped at 12 (the four above and the first eight presets): all presets took over 30 minutes.
// Build (repository's root; instruments as api_inst_extremes.cpp, plus -Inative/engine/core for json_value.h):
//   node tools/native-lab/api_inst_presets_dump.js /tmp/api_instpre.json
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/engine/core -Inative/third_party/llvm-libc \
//       -Inative/third_party/llvm-libc/include tools/native-lab/api_inst_dead_knobs.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o \
//       -o /tmp/api_inst_dead_knobs
//   /tmp/api_inst_dead_knobs /tmp/api_instpre.json [instrument ...]      (exit 1 on a DEAD knob)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;
using al::JValue;

struct Setup { const JValue* preset = nullptr; std::vector<std::pair<std::string, double>> knobs; };

static std::vector<float> render(const std::string& key, const Setup& s) {
    const double sr = 48000; const int B = 128; const long N = (long)(3.5 * sr);
    auto I = makeInstrument(key); I->prepare(sr);
    if (s.preset) I->setJson(*s.preset);
    for (auto& k : s.knobs) I->set(k.first, k.second);
    I->setTempo(120);
    std::vector<float> L(B), R(B), out; out.reserve(2 * N);
    // the notes: (time in s, key, velocity; 0 = note off), each sent in its block at its own sample offset
    struct Ev { double t; int k; double v; };
    std::vector<Ev> ev = {{0, 48, .9}, {0, 51, .9}, {0, 55, .9}, {0, 60, .9}, {1.4, 53, .6}, {1.4, 57, .6}, {1.4, 62, .6},
                          {1.5, 48, 0}, {1.5, 51, 0}, {1.5, 55, 0}, {1.5, 60, 0}, {2.5, 53, 0}, {2.5, 57, 0}, {2.5, 62, 0},
                          {2.6, 36, .3}, {2.9, 36, 0}};
    for (int k = 36; k <= 51; k++) { ev.push_back({2.95 + (k - 36) * .02, k, .7}); ev.push_back({3.0 + (k - 36) * .02, k, 0}); }   // every drum pad
    for (long f = 0; f < N; f += B) {
        for (const Ev& e : ev) {
            const long at = (long)std::llround(e.t * sr);
            if (at >= f && at < f + B) { if (e.v > 0) I->noteOn((int)(at - f), e.k, e.v); else I->noteOff((int)(at - f), e.k); }
        }
        std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f);
        I->process(L.data(), R.data(), B);
        out.insert(out.end(), L.begin(), L.end()); out.insert(out.end(), R.begin(), R.end());
    }
    return out;
}
static double energy(const std::vector<float>& a) { double e = 0; for (float x : a) if (std::isfinite(x)) e += (double)x * x; return e; }
static double diffDb(const std::vector<float>& a, const std::vector<float>& b, double e0) {
    double ed = 0; for (size_t i = 0; i < a.size() && i < b.size(); i++) { const double x = (double)a[i] - b[i]; if (std::isfinite(x)) ed += x * x; }
    return 10 * std::log10(ed / e0 + 1e-30);
}

// knobs that do nothing in this test, on purpose (instrument.knob -> why)
static const std::map<std::string, std::string> KNOWN = {
    {"psyb.gt", "the gate acts on notes sent with their length (a clip's notes, gateTo); the test's live notes have none"},
};

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_inst_dead_knobs PRESETS.json [instrument ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue P; std::string err;
    if (!al::parseJson(ss.str(), P, err)) { std::fprintf(stderr, "api_inst_dead_knobs: cannot read %s\n", argv[1]); return 2; }
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    int dead = 0, known = 0, knobs = 0, insts = 0, silent = 0;
    for (auto& kv : instrumentRegistry()) {
        const std::string key = kv.first;
        if (!only.empty() && !only.count(key)) continue;
        const std::vector<ParamInfo> ps = makeInstrument(key)->params();
        const double e0 = energy(render(key, Setup()));
        insts++;
        if (e0 < 1e-12) { silent++; std::printf("silent %-12s the test's notes give no sound at the defaults (skipped)\n", key.c_str()); continue; }
        std::vector<Setup> bases(4);
        for (const ParamInfo& p : ps) { bases[1].knobs.push_back({p.key, p.max}); bases[2].knobs.push_back({p.key, p.min}); bases[3].knobs.push_back({p.key, 0.5 * (p.min + p.max)}); }
        const JValue& PR = P[key];
        if (PR.t == JValue::Object) for (auto& pr : PR.o) if (bases.size() < 12 && pr.second.t == JValue::Array && pr.second.a.size() > 1 && pr.second.a[1].t == JValue::Object) { Setup s; s.preset = &pr.second.a[1]; bases.push_back(s); }
        for (const ParamInfo& p : ps) {
            const double md = 0.5 * (p.min + p.max);
            double db = -300;
            for (const Setup& bs : bases) {
                Setup a = bs, b = bs, c = bs;
                a.knobs.push_back({p.key, p.min}); b.knobs.push_back({p.key, p.max}); c.knobs.push_back({p.key, md});
                const std::vector<float> ra = render(key, a);
                db = std::max(db, diffDb(ra, render(key, b), e0));
                if (db < -90) db = std::max(db, diffDb(ra, render(key, c), e0));
                if (db >= -90) break;
            }
            knobs++;
            if (db >= -90) continue;
            const std::string id = key + "." + p.key;
            auto it = KNOWN.find(id);
            if (it != KNOWN.end()) { known++; std::printf("known  %-22s %s\n", id.c_str(), it->second.c_str()); }
            else if (!p.main) std::printf("fine   %-22s (%s) does nothing from these starting points: a fine knob, listed for review\n", id.c_str(), p.label.c_str());
            else { dead++; std::printf("DEAD   %-22s (%s%s) min %g, mid %g and max %g sound the same from all %zu starting points\n", id.c_str(), p.label.c_str(), p.main ? ", main" : ", fine", p.min, md, p.max, bases.size()); }
            std::fflush(stdout);
        }
    }
    std::printf("api_inst_dead_knobs: %d instruments (%d silent), %d knobs, %d known, %s\n", insts, silent, knobs, known, dead ? ("DEAD " + std::to_string(dead)).c_str() : "PASS");
    return dead ? 1 : 0;
}
