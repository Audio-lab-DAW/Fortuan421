// How loud are the instruments' presets? (Ilja's app had presets of one instrument 12 dB louder than another's.)
// Plays presets of native/app/devices/inst_presets.json with 421Thalamus's own instruments (48 kHz, block 128, 145 BPM) and
// measures them as BS.1770 does: K weighted, 400 ms blocks every 100 ms, gated at -70 LUFS and 10 LU under the mean.
// tools/native-lab/preset_loudness.py gives it the notes, reads the numbers and works out the levels.
//   preset_loudness inst_presets.json < lines      one line a sound: type id seconds n  start length key velocity  (n times)
//   prints a line each: type id  integrated LUFS  loudest 400 ms  sample peak in dB
// Build (repository's root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       -Inative/engine/core tools/native-lab/preset_loudness.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/preset_loudness
//   (add the .a files that build's inst_check links)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;
using al::JValue;
using al::parseJson;

static void kWeight(std::vector<double>& x) {   // the two filters of BS.1770-4 at 48 kHz
    static const double c[2][5] = {{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, .73248077421585},
                                   {1, -2, 1, -1.99004745483398, .99007225036621}};
    for (auto& k : c) {
        double z1 = 0, z2 = 0;
        for (double& v : x) { const double y = k[0] * v + z1; z1 = k[1] * v - k[3] * y + z2; z2 = k[2] * v - k[4] * y; v = y; }
    }
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf();
    JValue all; std::string err; if (!parseJson(ss.str(), all, err)) { std::fprintf(stderr, "%s\n", err.c_str()); return 2; }
    std::map<std::string, const JValue*> presets;
    for (auto& t : all.o) for (auto& part : t.second.o) if (part.first == "list") for (auto& v : part.second.a) {
        std::string id; const JValue* p = nullptr;
        for (auto& kv : v.o) { if (kv.first == "id") id = kv.second.str(); if (kv.first == "p") p = &kv.second; }
        presets[t.first + "." + id] = p;
    }
    const double sr = 48000; const int B = 128;
    for (std::string line; std::getline(std::cin, line);) {
        std::istringstream s(line); std::string type, id; double secs; int n; s >> type >> id >> secs >> n;
        auto it = presets.find(type + "." + id); if (it == presets.end() || !it->second) { std::fprintf(stderr, "missing %s %s\n", type.c_str(), id.c_str()); continue; }
        struct Event { long t; int key; bool on; double vel; long len; }; std::vector<Event> ev;
        for (int i = 0; i < n; i++) { double t, l, v; int k; s >> t >> l >> k >> v; ev.push_back({(long)(t * sr), k, true, v, (long)(l * sr)}); ev.push_back({(long)((t + l) * sr), k, false, 0, 0}); }
        std::stable_sort(ev.begin(), ev.end(), [](const Event& a, const Event& b) { return a.t < b.t || (a.t == b.t && !a.on && b.on); });
        auto in = makeInstrument(type); if (!in) continue;
        in->prepare(sr); in->setTempo(145); in->setJson(*it->second);
        const long N = (long)(secs * sr) / B * B; std::vector<double> ch[2]; double peak = 0; size_t e = 0;
        for (long fr = 0; fr < N; fr += B) {
            float l[B] = {}, r[B] = {};
            for (; e < ev.size() && ev[e].t < fr + B; e++) { const int at = (int)std::max(0L, ev[e].t - fr); if (ev[e].on) in->noteOn(at, ev[e].key, ev[e].vel, ev[e].len); else in->noteOff(at, ev[e].key); }
            in->process(l, r, B);
            for (int i = 0; i < B; i++) for (int c = 0; c < 2; c++) { const double v = c ? r[i] : l[i]; const double w = std::isfinite(v) ? v : 0; ch[c].push_back(w); peak = std::max(peak, std::fabs(w)); }
        }
        for (auto& c : ch) kWeight(c);
        std::vector<double> blocks; const long W = 19200, H = 4800;
        for (long a = 0; a + W <= N; a += H) { double sum = 0; for (auto& c : ch) for (long i = a; i < a + W; i++) sum += c[i] * c[i]; blocks.push_back(sum / W); }
        auto lufs = [](double x) { return -.691 + 10 * std::log10(x + 1e-12); };
        auto mean = [&](double gate) { double sum = 0; int k = 0; for (double b : blocks) if (lufs(b) > gate) { sum += b; k++; } return k ? sum / k : 0.0; };
        const double first = mean(-70), whole = first > 0 ? mean(std::max(-70.0, lufs(first) - 10)) : 0, top = blocks.empty() ? 0 : *std::max_element(blocks.begin(), blocks.end());
        std::printf("%s\t%s\t%.2f\t%.2f\t%.2f\n", type.c_str(), id.c_str(), lufs(whole), lufs(top), 20 * std::log10(peak + 1e-9));
    }
}
