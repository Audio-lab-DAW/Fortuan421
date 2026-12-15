// for: task CX-L1 (15 Dec 2026)
// Renders monophonic phrases through 421Thalamus's own instruments (makeInstrument, setJson with the page's preset, noteOn /
// noteOff, process), the training audio of the Cortex lab. No app, no page: the same C++ the app plays.
//   job.json: {"key": "acen", "inst": {...the page's t.inst...}, "sr": 48000, "seconds": 60, "tempo": 120,
//              "notes": [[start_s, len_s, midi, velocity], ...]}
//   render_dev job.json out.f32     (mono float32, (L+R)/2, little endian)
// Build (repository root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc \
//       -Inative/third_party/llvm-libc/include -Inative/engine/core tools/cortex-lab/render_dev.cpp \
//       /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/render_dev -lpthread
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;
using al::JValue; using al::parseJson;

int main(int argc, char** argv) {
    if (argc < 3) { std::fprintf(stderr, "usage: render_dev job.json out.f32\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue J; std::string err;
    if (!parseJson(ss.str(), J, err)) { std::fprintf(stderr, "bad job: %s\n", err.c_str()); return 2; }
    const std::string key = J["key"].str();
    const double sr = J["sr"].num(), secs = J["seconds"].num(), tempo = J["tempo"].num();
    auto I = makeInstrument(key);
    if (!I) { std::fprintf(stderr, "no instrument %s\n", key.c_str()); return 2; }
    I->prepare(sr); I->setJson(J["inst"]); I->setTempo(tempo);
    struct Ev { long f; bool on; int p; double v; };
    std::vector<Ev> ev;
    for (auto& n : J["notes"].a) {
        const long a = (long)std::llround(n.a[0].num() * sr), b = (long)std::llround((n.a[0].num() + n.a[1].num()) * sr);
        ev.push_back({a, true, (int)n.a[2].num(), n.a[3].num()}); ev.push_back({b, false, (int)n.a[2].num(), 0});
    }
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& x, const Ev& y) { return x.f != y.f ? x.f < y.f : (!x.on && y.on); });
    const long N = (long)(secs * sr); const int B = 64; size_t e = 0;
    std::vector<float> L(B), R(B), out; out.reserve(N);
    long nonfinite = 0;
    for (long t = 0; t < N; t += B) {
        const int n = (int)std::min<long>(B, N - t); int done = 0;
        while (done < n) {   // split the block at each event so notes start on their exact frame
            long next = t + n;
            if (e < ev.size() && ev[e].f < next) next = std::max(ev[e].f, t + done);
            const int m = (int)(next - (t + done));
            if (m > 0) {
                std::fill(L.begin(), L.begin() + m, 0.f); std::fill(R.begin(), R.begin() + m, 0.f);
                I->process(L.data(), R.data(), m);
                for (int i = 0; i < m; i++) {
                    float s = 0.5f * (L[i] + R[i]);
                    if (!std::isfinite(s)) { s = 0; nonfinite++; }
                    out.push_back(s);
                }
                done += m;
            }
            while (e < ev.size() && ev[e].f <= t + done) {
                if (ev[e].on) I->noteOn(0, ev[e].p, ev[e].v); else I->noteOff(0, ev[e].p);
                e++;
            }
        }
    }
    FILE* o = std::fopen(argv[2], "wb"); std::fwrite(out.data(), 4, out.size(), o); std::fclose(o);
    std::printf("%s: %ld frames, %ld not finite\n", key.c_str(), (long)out.size(), nonfinite);
    return 0;
}
