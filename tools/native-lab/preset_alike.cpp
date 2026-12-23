// How alike do an instrument's presets sound? (Ilja, 22 Dec 2026: "a lot of the presets sound alike")
// Every preset of native/app/devices/inst_presets.json is played by 421Thalamus's own instrument: C2 for half a second, C3 for
// half a second, the chord C4 E4 G4 for one second, then two seconds without keys (48 kHz, block 128, 120 BPM). What is heard
// is written as a row of numbers per preset: 24 bands (40 Hz to 16 kHz, a third of an octave to half an octave each) in 16
// pieces of time, in dB under the preset's own loudest band (so a louder copy of the same sound counts as the same sound),
// nothing lower than -60. tools/native-lab/preset_alike.py reads the rows and says which presets are near copies.
// Build (repository's root; cmake -S native/instruments -B /tmp/binst && cmake --build /tmp/binst --target al_instruments):
//   g++ -O2 -std=c++17 -mno-sse4.2 -DLIBC_NAMESPACE=__llvm_libc_al -Inative/third_party/llvm-libc -Inative/third_party/llvm-libc/include \
//       -Inative/engine/core tools/native-lab/preset_alike.cpp /tmp/binst/CMakeFiles/al_instruments.dir/*.o -o /tmp/preset_alike
//   /tmp/preset_alike native/app/devices/inst_presets.json > /tmp/alike.tsv
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "../../native/instruments/instrument.h"
using namespace al::inst;
using al::JValue;
using al::parseJson;

namespace {
const double kSr = 48000;
const int kBlock = 128, kFft = 2048, kHop = 1024, kBands = 24, kPieces = 16;
const double kSecs = 4.0;

void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * M_PI / (double)len;
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<double> w(1);
            for (size_t k = 0; k < len / 2; k++) {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// what one preset sounds like: kPieces x kBands numbers; false = no sound at all or not finite
bool listen(const std::string& key, const JValue& settings, std::vector<double>& row, double& peakDb) {
    const long n = (long)(kSecs * kSr);
    auto inst = makeInstrument(key);
    inst->prepare(kSr);
    inst->setJson(settings);
    inst->setTempo(120);
    std::vector<float> l(kBlock), r(kBlock);
    std::vector<double> mono((size_t)n);
    double pk = 0;
    const long tC3 = (long)(.5 * kSr), tChord = (long)(1.0 * kSr), tOff = (long)(2.0 * kSr);
    for (long f = 0; f < n; f += kBlock) {
        if (f == 0) inst->noteOn(0, 36, .9);
        if (f <= tC3 && tC3 < f + kBlock) { inst->noteOff(0, 36); inst->noteOn(0, 48, .9); }
        if (f <= tChord && tChord < f + kBlock) { inst->noteOff(0, 48); for (int k : {60, 64, 67}) inst->noteOn(0, k, .9); }
        if (f <= tOff && tOff < f + kBlock) for (int k : {60, 64, 67}) inst->noteOff(0, k);
        std::fill(l.begin(), l.end(), 0.f);
        std::fill(r.begin(), r.end(), 0.f);
        inst->process(l.data(), r.data(), kBlock);
        for (int i = 0; i < kBlock && f + i < n; i++) {
            if (!std::isfinite(l[i]) || !std::isfinite(r[i])) return false;
            mono[(size_t)(f + i)] = .5 * ((double)l[i] + r[i]);
            pk = std::max(pk, (double)std::max(std::fabs(l[i]), std::fabs(r[i])));
        }
    }
    peakDb = 20 * std::log10(pk + 1e-12);
    if (pk < 1e-5) return false;
    std::vector<double> edge(kBands + 1);
    for (int b = 0; b <= kBands; b++) edge[(size_t)b] = 40 * std::pow(16000.0 / 40, (double)b / kBands);
    std::vector<double> e((size_t)(kPieces * kBands), 0);
    std::vector<std::complex<double>> buf(kFft);
    const long frames = (n - kFft) / kHop + 1;
    for (long fr = 0; fr < frames; fr++) {
        for (int i = 0; i < kFft; i++) buf[(size_t)i] = mono[(size_t)(fr * kHop + i)] * (.5 - .5 * std::cos(2 * M_PI * i / kFft));
        fft(buf);
        const int piece = (int)std::min<long>(kPieces - 1, fr * kPieces / frames);
        for (int k = 1; k < kFft / 2; k++) {
            const double hz = k * kSr / kFft;
            if (hz < edge[0] || hz >= edge[(size_t)kBands]) continue;
            const int b = (int)std::min<double>(kBands - 1, std::floor(std::log(hz / 40) / std::log(16000.0 / 40) * kBands));
            e[(size_t)(piece * kBands + b)] += std::norm(buf[(size_t)k]);
        }
    }
    double top = 0;
    for (double v : e) top = std::max(top, v);
    row.resize(e.size());
    for (size_t i = 0; i < e.size(); i++) row[i] = std::max(-60.0, 10 * std::log10(e[i] / top + 1e-30));
    return true;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: preset_alike inst_presets.json [instrument ...] > rows.tsv\n"); return 2; }
    std::ifstream f(argv[1]);
    std::stringstream ss;
    ss << f.rdbuf();
    JValue all;
    std::string err;
    if (!parseJson(ss.str(), all, err)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    for (auto& iv : all.o) {
        const std::string key = iv.first;
        bool want = argc == 2;
        for (int i = 2; i < argc; i++) want = want || key == argv[i];
        if (!want) continue;
        if (!instrumentRegistry().count(key)) { std::fprintf(stderr, "no instrument %s\n", key.c_str()); continue; }
        const JValue* list = nullptr;
        for (auto& part : iv.second.o) if (part.first == "list") list = &part.second;
        if (!list) continue;
        for (auto& pv : list->a) {
            std::string id, name, group;
            const JValue* p = nullptr;
            for (auto& kv : pv.o) {
                if (kv.first == "id") id = kv.second.str();
                if (kv.first == "name") name = kv.second.str();
                if (kv.first == "g") group = kv.second.str();
                if (kv.first == "p") p = &kv.second;
            }
            if (!p) continue;
            std::vector<double> row;
            double peak = -200;
            const bool ok = listen(key, *p, row, peak);
            std::printf("%s\t%s\t%s\t%s\t%.1f\t%d", key.c_str(), id.c_str(), group.c_str(), name.c_str(), peak, ok ? 1 : 0);
            if (ok) for (double v : row) std::printf("\t%.1f", v);
            std::printf("\n");
            std::fflush(stdout);
        }
    }
    return 0;
}
