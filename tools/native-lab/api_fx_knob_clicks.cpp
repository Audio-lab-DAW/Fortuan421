// for: task API-43 (7 Dec 2026)
// Clicks when an effect knob jumps while sound plays (the 'no clicks' item of the native-device list, docs/streamline-2026-11-28.md):
// every knob of every 421Thalamus effect (ranges from index.html's FXDEF via api_fx_ranges.js) jumps from its default to its
// maximum, and from its maximum to its minimum, at 1.0 s of a steady stereo chord (110, 165 and 220 Hz, -10 dBFS, no attacks),
// 48 kHz, block 128, as the engine runs a device (WorkletShell; the knob arrives as a set() message between blocks, like the
// page's automation and knob moves). The click measure is the biggest second difference |x[n] - 2x[n-1] + x[n-2]| in the 20 ms
// after the jump, against the same window of the same render without the jump, and against the end state's own steady
// second difference (so a brighter end setting is not called a click). A report, not a gate: prints the worst 25 jumps and
// how many are over 4x (the bh2_knob_bench rule is 2x; whole-number knobs such as bit depth step by design).
// Build and run as api_fx_extremes.cpp:   /tmp/api_fx_knob_clicks /tmp/api_fx_ranges.json [type ...]
#include "json_value.h"
#include "device.h"
#include "fx_defaults.h"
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

static JValue num(double v) { JValue j; j.t = JValue::Number; j.n = v; return j; }
static JValue with(const JValue& o, const std::string& k, double v) { JValue r = o; for (auto& d : r.o) if (d.first == k) { d.second = num(v); return r; } r.o.push_back({k, num(v)}); return r; }

static const double SR = 48000; static const long AT = 48000, W = 960;
// renders 1.5 s; the change (a one-knob object) at AT when given; returns the left and right outputs
static void render(const std::string& type, const JValue& p, const JValue* chg, std::vector<float>& L, std::vector<float>& R) {
    const int B = 128; const long N = (long)(1.5 * SR);
    RenderContext c; c.sampleRate = SR; c.bpm = 120;
    auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
    WorkletShell d(std::move(proc), c);
    std::vector<float> iL(B), iR(B); L.assign(N + B, 0); R.assign(N + B, 0);   // room for the last whole block
    for (long f = 0; f < N; f += B) {
        if (chg && f == AT) d.set(*chg);
        for (int i = 0; i < B; i++) {
            const double t = (f + i) / SR, a = std::min(1.0, t / 0.05) * 0.1;
            iL[i] = (float)(a * (std::sin(6.283185307 * 110 * t) + std::sin(6.283185307 * 165 * t) + std::sin(6.283185307 * 220 * t)));
            iR[i] = (float)(a * (std::sin(6.283185307 * 110 * t + 0.3) + std::sin(6.283185307 * 165 * t + 0.7) + std::sin(6.283185307 * 220 * t + 1.1)));
        }
        c.currentFrame = (double)f;
        d.process(iL.data(), iR.data(), L.data() + f, R.data() + f, B);
    }
}
static double d2(const std::vector<float>& L, const std::vector<float>& R, long a, long b) {
    double m = 0;
    for (long k = std::max(2L, a); k < b; k++) m = std::max(m, std::max(std::fabs((double)L[k] - 2 * L[k - 1] + L[k - 2]), std::fabs((double)R[k] - 2 * R[k - 1] + R[k - 2])));
    return std::isfinite(m) ? m : 1e9;
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: api_fx_knob_clicks RANGES.json [type ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue Rg; std::string err;
    if (!parseJson(ss.str(), Rg, err)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    registerCoreDevices();
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    struct Row { double ratio, abs; std::string what; }; std::vector<Row> rows; int jumps = 0;
    for (auto& kv : deviceRegistry()) {
        const std::string type = kv.first;
        if (!only.empty() && !only.count(type)) continue;
        const JValue& K = Rg[type]; if (K.t != JValue::Object) continue;
        JValue base; parseJson("{}", base, err);
        for (const FxDefault& d : kFxDefaults) if (d.type && type == d.type) base = with(base, d.key, d.v);
        for (auto& k : K.o) {
            const double mn = k.second.a[0].n, mx = k.second.a[1].n, df = k.second.a[2].n;
            const double from[2] = {df, mx}, to[2] = {mx, mn};
            for (int j = 0; j < 2; j++) {
                if (from[j] == to[j]) continue;
                const JValue p0 = with(base, k.first, from[j]), p1 = with(base, k.first, to[j]);
                JValue chg; parseJson("{}", chg, err); chg = with(chg, k.first, to[j]);
                std::vector<float> L, R, L0, R0, L1, R1;
                render(type, p0, &chg, L, R); render(type, p0, nullptr, L0, R0); render(type, p1, nullptr, L1, R1);
                const double c = d2(L, R, AT, AT + W);
                const double ref = std::max({d2(L0, R0, AT, AT + W), d2(L1, R1, AT, AT + W), d2(L1, R1, AT + 2 * W, AT + 3 * W), 1e-4});
                char b[160]; std::snprintf(b, sizeof b, "%s %s %g -> %g", type.c_str(), k.first.c_str(), from[j], to[j]);
                rows.push_back({c / ref, c, b}); jumps++;
            }
        }
    }
    std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.ratio > b.ratio; });
    int over = 0; for (auto& r : rows) over += r.ratio > 4;
    for (size_t i = 0; i < rows.size() && i < 25; i++) std::printf("%2zu  %-44s click %6.1fx the steady sound (peak step %.4f)\n", i + 1, rows[i].what.c_str(), rows[i].ratio, rows[i].abs);
    // per device, the knobs whose jump is over 20x AND a step over 0.02 (the input peaks near 0.3): clear, unsmoothed steps;
    // 4x to 20x is often a knob that changes the waveform a lot (Saturate's drives: the start state is jagged itself)
    std::vector<std::string> types; for (auto& r : rows) { const std::string t = r.what.substr(0, r.what.find(' ')); if (std::find(types.begin(), types.end(), t) == types.end()) types.push_back(t); }
    std::sort(types.begin(), types.end()); int loud = 0;
    for (auto& t : types) {
        std::string line;
        for (auto& r : rows) if (r.ratio > 20 && r.abs > 0.02 && r.what.compare(0, t.size() + 1, t + " ") == 0) {
            std::string k = r.what.substr(t.size() + 1, r.what.find(' ', t.size() + 1) - t.size() - 1);
            if (line.find(" " + k + ",") == std::string::npos) line += " " + k + ","; loud++; }
        if (!line.empty()) std::printf("audible: %-8s%s\n", t.c_str(), line.substr(0, line.size() - 1).c_str());
    }
    std::printf("api_fx_knob_clicks: %d jumps, %d over 4x, %d over 20x with a step over 0.02\n", jumps, over, loud);
    return 0;
}
