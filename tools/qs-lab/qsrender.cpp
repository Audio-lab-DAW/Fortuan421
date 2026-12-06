// Task QS1 run 4: renders Quasar presets through the REAL engine (native/instruments/quasar.cpp, lane QS2's) to WAV files,
// so the presets and the listening page are what the app plays. Reads nothing from native/ but the instrument interface.
// Build (after cmake --build <dir> --target quasar_check in native/instruments): see tools/qs-lab/qsengine.py.
// Use: qsrender JOBS.txt    each line: out.wav <tab> seconds <tab> t:dur:pitch:vel,t:dur:pitch:vel,... <tab> {json of the ids}
// dur 0 = the key is never released. Prints one line per job: peak dB, RMS dB of the loudest 0.4 s, seconds to -60 dB, and
// the processor time of the render as a percentage of the sound's length (one core).
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;
using al::JValue; using al::parseJson;
static void writeWav(const std::string& p, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = std::fopen(p.c_str(), "wb"); if (!f) return;
    const uint32_t n = (uint32_t)L.size(), bytes = n * 8; auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + bytes); std::fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(3); u16(2); u32(sr); u32(sr * 8); u16(8); u16(32);
    std::fwrite("data", 1, 4, f); u32(bytes);
    for (uint32_t i = 0; i < n; i++) { std::fwrite(&L[i], 4, 1, f); std::fwrite(&R[i], 4, 1, f); }
    std::fclose(f);
}
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const int sr = argc > 2 ? std::atoi(argv[2]) : 44100;
    std::ifstream in(argv[1]); std::string line; int bad = 0;
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::vector<std::string> c; { std::stringstream ss(line); std::string x; while (std::getline(ss, x, '\t')) c.push_back(x); }
        if (c.size() < 4) continue;
        const double len = std::atof(c[1].c_str());
        struct E { long f; bool on; int p; double v; }; std::vector<E> ev;
        { std::stringstream ss(c[2]); std::string x; while (std::getline(ss, x, ',')) { double t, d, v = 0.9; int p; if (std::sscanf(x.c_str(), "%lf:%lf:%d:%lf", &t, &d, &p, &v) >= 3) { ev.push_back({(long)(t * sr), true, p, v}); if (d > 0) ev.push_back({(long)((t + d) * sr), false, p, v}); } } }
        auto I = makeInstrument("quasar"); I->prepare(sr);
        JValue o; std::string err; if (!parseJson(c[3], o, err)) { std::printf("%s\tbad json %s\n", c[0].c_str(), err.c_str()); bad++; continue; }
        I->setJson(o);
        const long N = (long)(len * sr); std::vector<float> L(N, 0), R(N, 0);
        const auto c0 = std::chrono::steady_clock::now();
        for (long f = 0; f < N; f += 128) {
            const int m = (int)std::min<long>(128, N - f);
            for (const E& e : ev) if (e.f >= f && e.f < f + m) { if (e.on) I->noteOn((int)(e.f - f), e.p, (float)e.v); else I->noteOff((int)(e.f - f), e.p); }
            I->process(L.data() + f, R.data() + f, m);
        }
        const double cpu = 100 * std::chrono::duration<double>(std::chrono::steady_clock::now() - c0).count() / len;
        double pk = 0; bool fin = true; long last = 0;
        for (long i = 0; i < N; i++) { if (!std::isfinite(L[i]) || !std::isfinite(R[i])) fin = false; pk = std::max(pk, (double)std::max(std::fabs(L[i]), std::fabs(R[i]))); }
        for (long i = 0; i < N; i++) if (std::fabs(L[i]) > pk * 1e-3 || std::fabs(R[i]) > pk * 1e-3) last = i;
        const long W = (long)(0.4 * sr); double best = 0, acc = 0;
        for (long i = 0; i < N; i++) { acc += 0.5 * ((double)L[i] * L[i] + (double)R[i] * R[i]); if (i >= W) acc -= 0.5 * ((double)L[i - W] * L[i - W] + (double)R[i - W] * R[i - W]); best = std::max(best, acc); }
        std::printf("%s\t%s\tpeak %.1f dB\trms %.1f dB\tends %.2f s\tcpu %.2f %%\n", c[0].c_str(), fin ? "ok" : "NaN", 20 * std::log10(std::max(1e-9, pk)), 10 * std::log10(std::max(1e-18, best / std::min(W, N))), last / (double)sr, cpu);
        writeWav(c[0], L, R, sr);
    }
    return bad ? 1 : 0;
}
