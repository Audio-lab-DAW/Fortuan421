// task PNO (21 Dec 2026): renders the Piano ('pno', native/instruments/piano.cpp) to a WAV file, for listening and for
// tools/native-lab/pno_analyse.py (partials, decays, levels against reference recordings).
//   pno_render OUT.wav [--sr 48000] [--len 6] [key=value ...] [--note T,KEY,VEL,DUR ...] [--cc T,NUM,VAL ...]
// Built by native/instruments/CMakeLists.txt as pno_render.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <algorithm>
#include "../../native/instruments/instrument.h"

using namespace al::inst;

static void wav(const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
    FILE* f = std::fopen(path, "wb"); if (!f) { std::perror(path); std::exit(2); }
    const uint32_t n = (uint32_t)L.size(), data = n * 4, riff = 36 + data; const uint16_t ch = 2, bits = 16, fmt = 1, ba = 4; const uint32_t br = sr * 4, fl = 16;
    std::fwrite("RIFF", 1, 4, f); std::fwrite(&riff, 4, 1, f); std::fwrite("WAVEfmt ", 1, 8, f); std::fwrite(&fl, 4, 1, f); std::fwrite(&fmt, 2, 1, f); std::fwrite(&ch, 2, 1, f);
    const uint32_t srr = sr; std::fwrite(&srr, 4, 1, f); std::fwrite(&br, 4, 1, f); std::fwrite(&ba, 2, 1, f); std::fwrite(&bits, 2, 1, f); std::fwrite("data", 1, 4, f); std::fwrite(&data, 4, 1, f);
    for (uint32_t i = 0; i < n; i++) { for (float x : {L[i], R[i]}) { const int16_t s = (int16_t)std::max(-32767.f, std::min(32767.f, x * 32767.f)); std::fwrite(&s, 2, 1, f); } }
    std::fclose(f);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "pno_render OUT.wav [--sr N] [--len S] [key=value ...] [--note T,KEY,VEL,DUR ...] [--cc T,NUM,VAL ...]\n"); return 1; }
    int sr = 48000; double len = 6; struct Ev { double t; int kind, a; double v; }; std::vector<Ev> ev;
    std::unique_ptr<Instrument> I = makeInstrument("pno"); if (!I) { std::fprintf(stderr, "pno is not registered\n"); return 3; }
    std::vector<std::pair<std::string, std::string>> kv;
    for (int i = 2; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "--sr" && i + 1 < argc) sr = std::atoi(argv[++i]);
        else if (a == "--len" && i + 1 < argc) len = std::atof(argv[++i]);
        else if (a == "--note" && i + 1 < argc) { double t, v, d; int k; if (std::sscanf(argv[++i], "%lf,%d,%lf,%lf", &t, &k, &v, &d) == 4) { ev.push_back({t, 1, k, v}); ev.push_back({t + d, 0, k, 0}); } }
        else if (a == "--cc" && i + 1 < argc) { double t, v; int k; if (std::sscanf(argv[++i], "%lf,%d,%lf", &t, &k, &v) == 3) ev.push_back({t, 2, k, v}); }
        else { const size_t e = a.find('='); if (e != std::string::npos) kv.push_back({a.substr(0, e), a.substr(e + 1)}); }
    }
    I->prepare(sr);
    for (auto& p : kv) { char* end = nullptr; const double v = std::strtod(p.second.c_str(), &end); if (end && *end == 0) I->set(p.first, v); else I->setText(p.first, p.second); }
    std::stable_sort(ev.begin(), ev.end(), [](const Ev& a, const Ev& b) { return a.t < b.t; });
    const long total = (long)(len * sr); std::vector<float> L(total), R(total); const int B = 128; size_t k = 0;
    for (long f = 0; f < total; f += B) {
        const int n = (int)std::min<long>(B, total - f);
        while (k < ev.size() && (long)(ev[k].t * sr) < f + n) {
            const int off = (int)std::max<long>(0, (long)(ev[k].t * sr) - f);
            if (ev[k].kind == 1) I->noteOn(off, ev[k].a, ev[k].v); else if (ev[k].kind == 0) I->noteOff(off, ev[k].a); else I->control(1, ev[k].a, ev[k].v);
            k++;
        }
        I->process(L.data() + f, R.data() + f, n);
    }
    wav(argv[1], L, R, sr);
    float pk = 0; for (long i = 0; i < total; i++) pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
    std::printf("%s: %.2f s, peak %.1f dB\n", argv[1], len, 20 * std::log10(std::max(1e-9f, pk)));
    return 0;
}
