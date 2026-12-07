// for: task API-44 (7 Dec 2026)
// Clicks when an instrument knob jumps while a chord is held (the 'no clicks' item of the native-device list): every knob of
// every 421Thalamus instrument (Instrument::params()) jumps from its default to its maximum, and from its maximum to its
// minimum, at 1.0 s of a held chord (C3, Eb3, G3, C4, velocity 0.9, from 0 s), 48 kHz, block 128, through set() between
// blocks (as a knob move or the engine's per-quantum automation reaches it). The click measure is the biggest second
// difference in the 20 ms after the jump against the same window without the jump and the end setting's own sound (at the
// same time and 40 ms later). A report like api_fx_knob_clicks.cpp: the worst 25 and, per instrument, the knobs over 20x
// with a step over 0.02. Knobs that pick a waveform, mode or voice count step by design.
// Build and run as api_inst_extremes.cpp:   /tmp/api_inst_knob_clicks [key ...]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;

static const double SR = 48000; static const long AT = 48000, W = 960;
static void render(const std::string& key, const std::string& k, double v0, const double* v1, std::vector<float>& L, std::vector<float>& R) {
    const int B = 128; const long N = (long)(1.5 * SR);
    auto I = makeInstrument(key); I->prepare(SR); I->setTempo(120); I->set(k, v0);
    L.assign(N + B, 0); R.assign(N + B, 0);
    for (long f = 0; f < N; f += B) {
        if (f == 0) for (int n : {48, 51, 55, 60}) I->noteOn(0, n, 0.9);
        if (v1 && f == AT) I->set(k, *v1);
        I->process(L.data() + f, R.data() + f, B);
    }
}
static double d2(const std::vector<float>& L, const std::vector<float>& R, long a, long b) {
    double m = 0;
    for (long k = std::max(2L, a); k < b; k++) m = std::max(m, std::max(std::fabs((double)L[k] - 2 * L[k - 1] + L[k - 2]), std::fabs((double)R[k] - 2 * R[k - 1] + R[k - 2])));
    return std::isfinite(m) ? m : 1e9;
}

int main(int argc, char** argv) {
    std::set<std::string> only; for (int i = 1; i < argc; i++) only.insert(argv[i]);
    struct Row { double ratio, abs; std::string key, knob, what; }; std::vector<Row> rows; int jumps = 0;
    for (auto& kv : instrumentRegistry()) {
        const std::string key = kv.first;
        if (!only.empty() && !only.count(key)) continue;
        const std::vector<ParamInfo> ps = makeInstrument(key)->params();
        for (const ParamInfo& p : ps) {
            if (!(p.max > p.min)) continue;
            const double from[2] = {p.def, p.max}, to[2] = {p.max, p.min};
            for (int j = 0; j < 2; j++) {
                if (from[j] == to[j]) continue;
                std::vector<float> L, R, L0, R0, L1, R1;
                render(key, p.key, from[j], &to[j], L, R); render(key, p.key, from[j], nullptr, L0, R0); render(key, p.key, to[j], nullptr, L1, R1);
                const double c = d2(L, R, AT, AT + W);
                const double ref = std::max({d2(L0, R0, AT, AT + W), d2(L1, R1, AT, AT + W), d2(L1, R1, AT + 2 * W, AT + 3 * W), 1e-4});
                char b[160]; std::snprintf(b, sizeof b, "%s %s %g -> %g", key.c_str(), p.key.c_str(), from[j], to[j]);
                rows.push_back({c / ref, c, key, p.key, b}); jumps++;
            }
        }
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.ratio > b.ratio; });
    int over = 0, loud = 0; for (auto& r : rows) over += r.ratio > 4;
    for (size_t i = 0; i < rows.size() && i < 25; i++) std::printf("%2zu  %-40s click %7.1fx the steady sound (peak step %.4f)\n", i + 1, rows[i].what.c_str(), rows[i].ratio, rows[i].abs);
    std::vector<std::string> keys; for (auto& r : rows) if (std::find(keys.begin(), keys.end(), r.key) == keys.end()) keys.push_back(r.key);
    std::sort(keys.begin(), keys.end());
    for (auto& k : keys) {
        std::string line;
        for (auto& r : rows) if (r.key == k && r.ratio > 20 && r.abs > 0.02) { if (line.find(" " + r.knob + ",") == std::string::npos) line += " " + r.knob + ","; loud++; }
        if (!line.empty()) std::printf("audible: %-8s%s\n", k.c_str(), line.substr(0, line.size() - 1).c_str());
    }
    std::printf("api_inst_knob_clicks: %d jumps, %d over 4x, %d over 20x with a step over 0.02\n", jumps, over, loud);
    return 0;
}
