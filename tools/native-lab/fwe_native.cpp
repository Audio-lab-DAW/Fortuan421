// for: task FWE (15 Dec 2026)
// Filament ('fila') in 421Thalamus, for tools/native-lab/fwe_check.py: renders a scene the check writes.
//   fwe_native render scene.txt out.raw  -> float32 L R interleaved
// scene.txt: line 1 sample rate, line 2 frames, line 3 the instrument's JSON, then events "frame on|off pitch vel" sorted by frame,
// and optionally "in file.raw": a mono float32 input handed to input() before each 128-frame process() (as the bus does).
// Build (instruments: cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++17 -ffp-contract=off -DLIBC_NAMESPACE=__llvm_libc_al -Inative/engine/core -Inative/third_party/llvm-libc \
//       -Inative/third_party/llvm-libc/include tools/native-lab/fwe_native.cpp /tmp/binst/libal_instruments.a -lpthread -o /tmp/fwe_native
#include "../../native/instruments/instrument.h"
#include "json_value.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace al { namespace inst { Instrument* phy2MakeFila(); double phy2FilaProbe(Instrument* I, int what, int v, int n); } }
using namespace al;

int main(int argc, char** argv) {
    if (argc < 4) { std::fprintf(stderr, "usage: fwe_native render scene.txt out.raw\n"); return 2; }
    std::ifstream f(argv[2]); std::string line;
    std::getline(f, line); const double sr = std::atof(line.c_str());
    std::getline(f, line); const long frames = std::atol(line.c_str());
    std::getline(f, line); const std::string js = line;
    struct E { long fr; int on; int p; double v; };
    std::vector<E> ev;
    std::vector<float> in;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        if (line.rfind("in ", 0) == 0) { FILE* r = std::fopen(line.substr(3).c_str(), "rb"); float b[4096]; size_t n; while (r && (n = std::fread(b, 4, 4096, r)) > 0) in.insert(in.end(), b, b + n); if (r) std::fclose(r); continue; }
        std::istringstream s(line); E e; std::string k; s >> e.fr >> k >> e.p >> e.v; e.on = k == "on"; ev.push_back(e);
    }
    std::unique_ptr<inst::Instrument> I(inst::phy2MakeFila());
    I->prepare(sr); I->setTempo(120);
    JValue o; std::string err; parseJson(js, o, err); I->setJson(o);
    std::vector<float> L(frames), R(frames), out(frames * 2);
    size_t k = 0;
    for (long i = 0; i < frames; i += 128) {
        const int n = (int)std::min<long>(128, frames - i);
        while (k < ev.size() && ev[k].fr < i + n) { const int off = (int)std::max<long>(0, ev[k].fr - i); if (ev[k].on) I->noteOn(off, ev[k].p, ev[k].v); else I->noteOff(off, ev[k].p); k++; }
        if (!in.empty() && I->wantsInput()) { std::vector<float> x(n, 0.f); for (int j = 0; j < n; j++) if (i + j < (long)in.size()) x[j] = in[i + j]; I->input(x.data(), n); }
        I->process(&L[i], &R[i], n);
    }
    for (long i = 0; i < frames; i++) { out[2 * i] = L[i]; out[2 * i + 1] = R[i]; }
    FILE* w = std::fopen(argv[3], "wb"); std::fwrite(out.data(), 4, out.size(), w); std::fclose(w);
    return 0;
}
