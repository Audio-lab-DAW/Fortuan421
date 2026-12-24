// How alike do an effect's presets sound? (Ilja, 22 Dec 2026: "a lot of the presets sound alike"; the instruments'
// twin of this is preset_alike.cpp.)
// Every effect preset of native/app/devices/catalog.json runs in 421Thalamus as the engine runs a device (WorkletShell):
// the device's own defaults from the catalog first, the preset's values over them. What goes in (48 kHz, block 128,
// 120 BPM, the same for every preset): for two seconds a bright plucked saw chord on every half second, a noise hit on
// the quarter seconds between and a held low note; then two seconds of silence, where tails are heard.
// What comes out is written as a row per preset: 24 bands (40 Hz to 16 kHz) in 16 pieces of time, in dB under the row's
// loudest band (a louder copy counts as the same sound), nothing lower than -60; then the peak, and how far left and
// right are apart. tools/native-lab/preset_alike.py reads the rows.
// Build (repository's root; an engine build in $B: cmake -S native -B $B && cmake --build $B --target albus; when that
// build has -D_GLIBCXX_USE_CXX11_ABI=0, as the app's has for the VST3 SDK, give it here too, or no device is found):
//   g++ -O2 -std=c++17 -mno-sse4.2 -ffp-contract=off -Inative/engine/core -Inative/third_party/llvm-libc{,/include} \
//       tools/native-lab/fx_preset_alike.cpp -Wl,--start-group $B/libthalamus.a $B/libalhost.a $B/libal_fdlibm.a \
//       $B/cargo/release/librustfft_ffi.a -Wl,--end-group -lpthread -ldl -o /tmp/fx_preset_alike
//   Filament and Resonant Matter as effects wrap an instrument: add the instruments' object files of the same build to the line
//   ($B/instruments/CMakeFiles/*/*.o) and -DLIBC_NAMESPACE=__llvm_libc_al, or their sound passes unchanged and every preset
//   looks the same. The same goes for Resonant Matter.
//   /tmp/fx_preset_alike native/app/devices/catalog.json [type ...] > /tmp/fx_alike.tsv
#include "json_value.h"
#include "device.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>
namespace al { void registerCoreDevices(); }
using namespace al;

static const JValue* get(const JValue& o, const char* k) { for (auto& kv : o.o) if (kv.first == k) return &kv.second; return nullptr; }
static void put(JValue& o, const std::string& k, const JValue& v) { for (auto& kv : o.o) if (kv.first == k) { kv.second = v; return; } o.o.push_back({k, v}); }

static void fft(std::vector<std::complex<double>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap(a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<double> w = std::polar(1.0, -6.283185307179586 / len);
        for (size_t i = 0; i < n; i += len) { std::complex<double> x = 1; for (size_t k = 0; k < len / 2; k++) { auto u = a[i + k], v = a[i + k + len / 2] * x; a[i + k] = u + v; a[i + k + len / 2] = u - v; x *= w; } }
    }
}

int main(int argc, char** argv) {
    if (argc < 2) { std::fprintf(stderr, "usage: fx_preset_alike catalog.json [type ...]\n"); return 2; }
    std::ifstream f(argv[1]); std::stringstream ss; ss << f.rdbuf(); JValue C; std::string err;
    if (!parseJson(ss.str(), C, err)) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 2; }
    registerCoreDevices();
    // FX_RAW_DIR=dir also writes what each preset played as dir/<type>.<id>.f32 (stereo, 48 kHz floats) to listen to
    const char* rawDir = std::getenv("FX_RAW_DIR");
    std::set<std::string> only; for (int i = 2; i < argc; i++) only.insert(argv[i]);
    const double sr = 48000; const int B = 128; const long N = (long)(4.0 * sr);
    // what goes in
    std::vector<float> inL(N), inR(N);
    uint32_t rs = 12345;
    for (long i = 0; i < N; i++) {
        const double t = i / sr; double l = 0, r = 0;
        if (t < 2.0) {
            const double ph = std::fmod(t, .5), env = std::min(1.0, ph / .003) * std::exp(-ph / .16);
            const double fr[3] = {220, 277.18, 329.63};
            for (int k = 0; k < 3; k++) for (int h = 1; h <= 24; h++) { const double a = .09 / h; l += a * env * std::sin(6.283185307 * fr[k] * h * t); r += a * env * std::sin(6.283185307 * fr[k] * h * t + .3 * k); }
            const double p2 = std::fmod(t + .25, .5), e2 = std::min(1.0, p2 / .001) * std::exp(-p2 / .05);
            rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; const double nz = rs / 2147483648.0 - 1;
            l += .25 * e2 * nz; r += .25 * e2 * nz;
            const double low = .2 * std::min(1.0, t / .01) * std::min(1.0, (2.0 - t) / .01) * std::sin(6.283185307 * 55 * t);
            l += low; r += low;
        }
        inL[i] = (float)l; inR[i] = (float)r;
    }
    const JValue* fx = get(C, "fx");
    if (!fx) return 2;
    for (auto& d : fx->a) {
        const JValue* ty = get(d, "type"); const JValue* pre = get(d, "presets");
        if (!ty || !pre || pre->a.empty()) continue;
        const std::string type = ty->str();
        if (!only.empty() && !only.count(type)) continue;
        if (!deviceRegistry().count(type)) { std::fprintf(stderr, "no engine device: %s\n", type.c_str()); continue; }
        JValue def; parseJson("{}", def, err);
        if (const JValue* P = get(d, "p")) for (auto& q : P->a) { const JValue* k = get(q, "k"); const JValue* s = get(q, "s"); if (k && s && s->a.size() > 2) put(def, k->str(), s->a[2]); }
        for (auto& pv : pre->a) {
            const JValue* id = get(pv, "id"); const JValue* nm = get(pv, "name"); const JValue* v = get(pv, "v");
            if (!id || !nm || !v) continue;
            JValue p = def;
            if (type == "fila" || type == "rmat" || type == "latt") for (const char* k : {"kv", "sd"}) { JValue one; one.t = JValue::Number; one.n = 1; put(p, k, one); }   // as the app marks a new one (dev_fila.h)
            for (auto& kv : v->o) put(p, kv.first, kv.second);
            if (const JValue* b = get(pv, "bands")) put(p, "bands", *b);
            if (type == "ftvs" && p["bnd"].t == JValue::String && p["bnd"].s == "2") {   // two bands: the scene hands the engine the marks of the lower and the upper one (model/scene.h)
                const std::string m = p["bs"].t == JValue::String ? p["bs"].s : "100";
                JValue two; two.t = JValue::String; two.s = {m[0], m.size() > 2 && (m[1] == '1' || m[2] == '1') ? '1' : '0'}; put(p, "bs", two);
            }
            RenderContext c; c.sampleRate = sr; c.bpm = 120;
            auto proc = deviceRegistry()[type](c); proc->init(p); proc->ready();
            WorkletShell dev(std::move(proc), c);
            std::vector<float> oL(N), oR(N); bool fin = true; double pk = 0, mm = 0, ssd = 0;
            for (long fr = 0; fr + B <= N; fr += B) {
                c.currentFrame = (double)fr; dev.process(inL.data() + fr, inR.data() + fr, oL.data() + fr, oR.data() + fr, B);
                for (int i = 0; i < B; i++) {
                    const double l = oL[fr + i], r = oR[fr + i];
                    if (!std::isfinite(l) || !std::isfinite(r)) { fin = false; oL[fr + i] = oR[fr + i] = 0; continue; }
                    pk = std::max(pk, std::max(std::fabs(l), std::fabs(r))); mm += (l + r) * (l + r); ssd += (l - r) * (l - r);
                }
            }
            if (rawDir) {
                std::ofstream w(std::string(rawDir) + "/" + type + "." + id->str() + ".f32", std::ios::binary);
                for (long i = 0; i < N; i++) { const float lr[2] = {oL[i], oR[i]}; w.write((const char*)lr, sizeof lr); }
            }
            // 16 pieces of time x 24 bands
            const int T = 16, NB = 24, FN = 8192; std::vector<double> row(T * NB, 0.0); double top = 0;
            for (int t = 0; t < T; t++) {
                const long a0 = (long)(t * N / T);
                for (int ch = 0; ch < 2; ch++) {
                    std::vector<std::complex<double>> x(FN);
                    for (int i = 0; i < FN; i++) { const long k = a0 + i; const double w = .5 - .5 * std::cos(6.283185307 * i / FN); x[i] = k < N ? (ch ? oR[k] : oL[k]) * w : 0; }
                    fft(x);
                    for (int i = 1; i < FN / 2; i++) {
                        const double hz = i * sr / FN; if (hz < 40 || hz >= 16000) continue;
                        const int b = std::min(NB - 1, (int)(std::log(hz / 40) / std::log(16000.0 / 40) * NB));
                        row[t * NB + b] += std::norm(x[i]);
                    }
                }
            }
            for (double e : row) top = std::max(top, e);
            const std::string name = nm->str(); const size_t bar = name.find('|');
            std::printf("%s\t%s\t%s\t%s\t%.2f\t%d", type.c_str(), id->str().c_str(), bar == std::string::npos ? "" : name.substr(0, bar).c_str(),
                        bar == std::string::npos ? name.c_str() : name.substr(bar + 1).c_str(), 20 * std::log10(pk + 1e-12), fin && top > 1e-12 ? 1 : 0);
            for (double e : row) std::printf("\t%.1f", top > 0 ? std::max(-60.0, 10 * std::log10(e / top + 1e-30)) : -60.0);
            std::printf("\t%.1f\n", 10 * std::log10((ssd + 1e-30) / (mm + 1e-30)));
            std::fflush(stdout);
        }
    }
    return 0;
}
