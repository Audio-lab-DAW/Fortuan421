// task CX-E1: Cortex's checks. (1) the engine's decoder, controls, harmonic bank and noise layer against the lab's reference
// bundles (tools/cortex-lab/refs/*.cxref, float64 numpy) within docs/cortex-dsp.md section 5's tolerances; (2) the built-in
// models equal the files in the repository; (3) refusals (damaged file, v2 arch); (4) the instrument: notes sound, end,
// do not depend on the block size, no NaN, report at most 30 a second; (5) CPU per voice (printed; fails only above the
// plan's budget, 2 % of a core per voice for GRU 128 on this machine's kernel).
// Usage: cortex_check [refs dir]      (ci_local: tools/native-lab/cx_cortex_check.py)
#include <array>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../instrument.h"
#include "../crx_nn.h"
#include "../cortex_model.h"
#include "../cortex_dsp.h"

using namespace al;
using namespace al::crx;

static int fails = 0;
#define CHECK(cond, ...) do { if (!(cond)) { std::printf("FAIL "); std::printf(__VA_ARGS__); std::printf("\n"); fails++; } } while (0)

static std::string refsDir = CRX_REFS_DIR;

static bool loadContainer(const std::string& path, std::vector<uint8_t>& bytes, Container& c) {
    std::string e;
    if (!readFileBytes(path, bytes)) { std::printf("FAIL cannot read %s\n", path.c_str()); fails++; return false; }
    if (!c.parse(bytes.data(), bytes.size(), e)) { std::printf("FAIL %s: %s\n", path.c_str(), e.c_str()); fails++; return false; }
    return true;
}

static void checkRef(const std::string& name) {
    std::vector<uint8_t> rb; Container R;
    if (!loadContainer(refsDir + "/" + name + ".cxref", rb, R)) return;
    std::string e;
    auto M = model(name, e);   // the built-in copy
    CHECK(M != nullptr, "%s: built-in model: %s", name.c_str(), e.c_str());
    if (!M) return;
    auto Mf = model(refsDir + "/../models/" + name + ".cortex", e);   // the file in the repository
    CHECK(Mf != nullptr, "%s: model file: %s", name.c_str(), e.c_str());
    const int T = (int)R.h["frames"].num(0), H = M->H, AF = (int)R.h["audio_frames"].num(0);
    const double sr = R.h["sr"].num(48000);
    const Tensor* X = R.get("inputs", {T, 5}); const Tensor* F0 = R.get("f0", {T}); const Tensor* RAW = R.get("raw", {T, 129});
    const Tensor* ACT = R.get("act", {T, H}); const Tensor* HARM = R.get("harm", {T, 64}); const Tensor* NOI = R.get("noise", {T, 64});
    const Tensor* AH = R.get("audio_harm", {AF * 192}); const Tensor* AN = R.get("audio_noise", {AF * 192});
    CHECK(X && F0 && RAW && ACT && HARM && NOI && AH && AN, "%s: a reference tensor is missing", name.c_str());
    if (!(X && F0 && RAW && ACT && HARM && NOI && AH && AN)) return;
    Decoder::Scratch s; s.make(kMaxH, 5);
    alignas(32) float h[kMaxH] = {}, hf[kMaxH] = {}; alignas(32) float raw[136], rawf[136], act[kMaxH];
    std::vector<float> harm((size_t)T * 64), noi((size_t)T * 64);
    double eRaw = 0, eAct = 0, eHarm = 0, eNoi = 0, eFile = 0;
    for (int t = 0; t < T; t++) {
        M->dec.step(h, X->p + t * 5, raw, act, s);
        if (Mf) { Mf->dec.step(hf, X->p + t * 5, rawf, nullptr, s); for (int o = 0; o < 129; o++) eFile = std::max(eFile, (double)std::fabs(raw[o] - rawf[o])); }
        for (int o = 0; o < 129; o++) eRaw = std::max(eRaw, (double)std::fabs(raw[o] - RAW->p[t * 129 + o]));
        for (int j = 0; j < H; j++) eAct = std::max(eAct, (double)std::fabs(act[j] - ACT->p[(size_t)t * H + j]));
        controls(raw, F0->p[t], M->bandHz, sr, M->noiseBias, &harm[(size_t)t * 64], &noi[(size_t)t * 64]);
        for (int k = 0; k < 64; k++) {
            const double a = harm[(size_t)t * 64 + k], b = HARM->p[t * 64 + k];
            eHarm = std::max(eHarm, std::fabs(a - b) / (std::fabs(b) + 1e-4));
            const double c = noi[(size_t)t * 64 + k], d = NOI->p[t * 64 + k];
            eNoi = std::max(eNoi, std::fabs(c - d) / (std::fabs(d) + 1e-6));
        }
    }
    const double tRaw = R.h["tolerance"]["raw"].num(2e-3), tHarm = R.h["tolerance"]["harm_rel"].num(2e-3);
    const double tAH = R.h["tolerance"]["audio_harm"].num(1e-3), tAN = R.h["tolerance"]["audio_noise"].num(1e-3);
    CHECK(eRaw <= tRaw, "%s: raw outputs off by %.2e (tolerance %.0e)", name.c_str(), eRaw, tRaw);
    CHECK(eAct <= tRaw, "%s: activations off by %.2e", name.c_str(), eAct);
    CHECK(eHarm <= tHarm, "%s: harmonic amplitudes off by %.2e relative", name.c_str(), eHarm);
    CHECK(eNoi <= tHarm, "%s: noise gains off by %.2e relative", name.c_str(), eNoi);
    CHECK(eFile == 0, "%s: the built-in model differs from the file (%.2e)", name.c_str(), eFile);
    // the harmonic layer over audio_frames (frame k at k * 192, interpolated to k + 1)
    const int hop = 192; std::vector<float> yh((size_t)AF * hop, 0.f);
    double phi = 0;
    for (int k = 0; k < AF; k++)
        for (int i0 = 0; i0 < hop; i0 += 64) {
            const float* Ha = &harm[(size_t)k * 64]; const float* Hb = &harm[(size_t)(k + 1) * 64];
            harmonics(phi, F0->p[k], F0->p[k + 1], Ha, Hb, topHarm(Ha, Hb), (double)i0 / hop, 1.0 / hop, 64, sr, &yh[(size_t)k * hop + i0]);
        }
    double eAh = 0, pk = 0;
    for (int i = 0; i < AF * hop; i++) { eAh = std::max(eAh, (double)std::fabs(yh[i] - AH->p[i])); pk = std::max(pk, (double)std::fabs(AH->p[i])); }
    CHECK(eAh <= tAH, "%s: harmonic audio off by %.2e (peak %.3f)", name.c_str(), eAh, pk);
    // the noise layer: one generator for the whole run, grains k = 0..AF at k hop - hop
    NoiseShared ns; ns.make(sr);
    CHECK(ns.N == 2 * hop, "noise grain size %d at 48 kHz (want %d)", ns.N, 2 * hop);
    std::vector<float> yn((size_t)(AF + 2) * hop, 0.f), g(ns.N);
    uint32_t rng = 0x9E3779B9u;
    for (int k = 0; k <= AF; k++) {
        ns.grain(&noi[(size_t)k * 64], M->bandHz, sr, std::sqrt(sr / M->noiseRefSr), rng, g.data());
        for (int i = 0; i < ns.N; i++) { const long a = (long)k * hop - hop + i; if (a >= 0 && a < (long)yn.size()) yn[a] += g[i]; }
    }
    double eAn = 0, pn = 0;
    for (int i = 0; i < AF * hop; i++) { eAn = std::max(eAn, (double)std::fabs(yn[i] - AN->p[i])); pn = std::max(pn, (double)std::fabs(AN->p[i])); }
    CHECK(eAn <= tAN, "%s: noise audio off by %.2e (peak %.3f)", name.c_str(), eAn, pn);
    std::printf("ok   %-20s H %3d  raw %.1e  act %.1e  harm %.1e  noise %.1e  audio harm %.1e (peak %.3f)  noise %.1e (peak %.3f)\n",
                name.c_str(), H, eRaw, eAct, eHarm, eNoi, eAh, pk, eAn, pn);
}

static std::unique_ptr<inst::Instrument> makeCortex(double sr, const char* json) {
    auto I = inst::makeInstrument("cortex");
    if (!I) return nullptr;
    I->prepare(sr); I->setTempo(120);
    JValue o; std::string e; parseJson(json, o, e); I->setJson(o);
    return I;
}

// render `secs` with notes (pitch, on s, off s) in blocks of `blk`; returns the left channel
static std::vector<float> play(inst::Instrument& I, double sr, double secs, int blk, const std::vector<std::array<double, 3>>& notes, int* reports = nullptr) {
    const long n = (long)(secs * sr); std::vector<float> L(n), R(n); uint32_t lastSeq = 0; float dr[64];
    for (long a = 0; a < n; a += blk) {
        const int m = (int)std::min<long>(blk, n - a);
        for (auto& x : notes) {
            const long on = (long)(x[1] * sr), off = (long)(x[2] * sr);
            if (on >= a && on < a + m) I.noteOn((int)(on - a), (int)x[0], 0.8);
            if (off >= a && off < a + m) I.noteOff((int)(off - a), (int)x[0]);
        }
        I.process(&L[a], &R[a], m);
        uint32_t sq = 0; if (reports && I.drRead(dr, sq) && sq != lastSeq) { lastSeq = sq; (*reports)++; }
    }
    return L;
}

static void checkInstrument() {
    const double sr = 48000;
    auto I = makeCortex(sr, "{\"preset\":\"cortex\",\"ma\":\"proxima-beam\",\"mb\":\"none\",\"voices\":4}");
    CHECK(I != nullptr, "cortex is not registered");
    if (!I) return;
    int reps = 0;
    std::vector<std::array<double, 3>> notes = {{{60, 0.1, 0.9}}, {{64, 0.3, 1.2}}, {{67, 0.5, 1.4}}};
    auto a = play(*I, sr, 2.5, 128, notes, &reps);
    double pk = 0, pre = 0, tail = 0; bool nan = false;
    for (size_t i = 0; i < a.size(); i++) {
        if (!std::isfinite(a[i])) nan = true;
        pk = std::max(pk, (double)std::fabs(a[i]));
        if (i < (size_t)(0.1 * sr)) pre = std::max(pre, (double)std::fabs(a[i]));
        if (i > (size_t)(2.2 * sr)) tail = std::max(tail, (double)std::fabs(a[i]));
    }
    CHECK(!nan, "NaN in the output");
    CHECK(pk > 0.02 && pk < 1.5, "peak %.3f (want a real but safe level)", pk);
    CHECK(pre == 0, "sound before the first note (%.2e)", pre);
    CHECK(tail < 1e-6, "still sounding 0.8 s after the last note off (%.2e)", tail);
    auto* C = I.get();
    float dr[64]; uint32_t sq = 0; const int nr = C->drRead(dr, sq);
    CHECK(nr == 64 && dr[0] == 1 && dr[1] == 1, "report: n %d, layout %.0f, status %.0f", nr, nr ? dr[0] : -1, nr ? dr[1] : -9);
    CHECK(reps >= 35 && reps <= 2.5 * 30 + 3, "%d reports in 2.5 s (want about 30 a second while sounding, never more)", reps);
    // the first sample of a note starts from silence (attack from -100 dB): no click
    double first = 0; for (long i = (long)(0.1 * sr); i < (long)(0.1 * sr) + 48; i++) first = std::max(first, (double)std::fabs(a[i]));
    CHECK(first < 0.01, "note start jumps to %.3f in the first ms (a click)", first);
    // block size: the same samples at 37 and 512
    auto I2 = makeCortex(sr, "{\"preset\":\"cortex\",\"ma\":\"proxima-beam\",\"voices\":4}");
    auto I3 = makeCortex(sr, "{\"preset\":\"cortex\",\"ma\":\"proxima-beam\",\"voices\":4}");
    auto b = play(*I2, sr, 2.5, 37, notes), c = play(*I3, sr, 2.5, 512, notes);
    double d = 0; for (size_t i = 0; i < b.size(); i++) d = std::max(d, (double)std::fabs(b[i] - c[i]));
    CHECK(d < 1e-6, "block size changes the sound (%.2e)", d);
    // 44.1 kHz, the Light model, the base model, morph, mono legato with glide
    struct V { const char* what; double sr; const char* js; };
    for (const V& v : {V{"44.1 kHz", 44100, "{\"ma\":\"psy-bass\"}"}, V{"light", 48000, "{\"ma\":\"proxima-beam-light\"}"},
                       V{"base", 48000, "{\"ma\":\"base\"}"}, V{"morph 0", 48000, "{\"ma\":\"proxima-beam\",\"mb\":\"psy-bass\",\"morph\":0}"}, V{"morph 50", 48000, "{\"ma\":\"proxima-beam\",\"mb\":\"psy-bass\",\"morph\":50}"}, V{"morph 100", 48000, "{\"ma\":\"proxima-beam\",\"mb\":\"psy-bass\",\"morph\":100}"}, V{"psy-bass", 48000, "{\"ma\":\"psy-bass\"}"},
                       V{"mono glide", 48000, "{\"ma\":\"proxima-beam\",\"voices\":1,\"glide\":120}"},
                       V{"96 kHz", 96000, "{\"ma\":\"proxima-beam\",\"tone\":60,\"oddeven\":-50,\"hcount\":16}"}}) {
        auto J = makeCortex(v.sr, v.js);
        auto y = play(*J, v.sr, 2.0, 256, notes);
        double p = 0, e = 0; bool bad = false; for (float x : y) { p = std::max(p, (double)std::fabs(x)); e += (double)x * x; bad |= !std::isfinite(x); }
        CHECK(!bad && p > 0.01 && p < 1.5, "%s: peak %.3f%s", v.what, p, bad ? " (NaN)" : "");
        std::printf("ok   play %-11s peak %.3f  rms %.1f dB\n", v.what, p, 10 * std::log10(e / y.size() + 1e-20));
    }
    // no model: silent, status -1 for a missing one, 0 for none
    auto N = makeCortex(sr, "{\"ma\":\"no-such-model\"}");
    auto z = play(*N, sr, 0.5, 128, notes);
    double zp = 0; for (float x : z) zp = std::max(zp, (double)std::fabs(x));
    float dz[64]; uint32_t sz = 0; N->drRead(dz, sz);
    CHECK(zp == 0 && dz[1] == -1, "a missing model: peak %.2e, status %.0f (want silence, -1)", zp, dz[1]);
    std::printf("ok   instrument: peak %.3f, %d reports in 2.5 s, block sizes equal (%.1e)\n", pk, reps, d);
}

static void checkRefusals() {
    std::vector<uint8_t> b; std::string e;
    readFileBytes(refsDir + "/../models/psy-bass.cortex", b);
    if (b.size() > 2000) { b[b.size() - 1000] ^= 0x40; auto m = parseModel(b.data(), b.size(), e); CHECK(!m && e.find("CRC") != std::string::npos, "a damaged file was not refused (%s)", e.c_str()); }
    std::vector<uint8_t> v2;
    if (readFileBytes(refsDir + "/../models/v2/proxima-beam.cortex", v2)) {
        auto m = parseModel(v2.data(), v2.size(), e); CHECK(!m && e.find("arch") != std::string::npos, "a v2 model was not refused (%s)", e.c_str());
    }
    std::printf("ok   refusals (damaged file, v2 arch)\n");
}

// CPU per voice: 8 voices held for 10 s at 48 kHz, 128-sample blocks; and the parts on their own
static void cpu(const char* ma, double budgetPct) {
    const double sr = 48000, secs = 10; const int blk = 128;
    std::string js = std::string("{\"ma\":\"") + ma + "\",\"voices\":8}";
    auto I = makeCortex(sr, js.c_str());
    std::vector<std::array<double, 3>> notes; for (int v = 0; v < 8; v++) notes.push_back({{48.0 + 3 * v, 0.0, secs + 1}});
    const auto t0 = std::chrono::steady_clock::now();
    play(*I, sr, secs, blk, notes);
    const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const double per = 100 * s / secs / 8;
    // the parts: decoder frames, harmonic bank (64), noise grains, each for 1 voice-second
    std::string e; auto M = model(ma, e);
    Decoder::Scratch sc; sc.make(kMaxH, 5); alignas(32) float h[kMaxH] = {}; alignas(32) float raw[136], act[kMaxH];
    float x[5] = {0.4f, 0.7f, 0, 0, 0};
    auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 250 * 20; i++) { x[0] = 0.4f + 0.0001f * (i % 100); M->dec.step(h, x, raw, act, sc); }
    const double dec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count() / 20;
    float Ha[64], Hb[64]; for (int k = 0; k < 64; k++) Ha[k] = Hb[k] = 0.01f / (k + 1);
    std::vector<float> y(64); double phi = 0;
    t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 48000 * 5 / 64; i++) harmonics(phi, 110, 110.5, Ha, Hb, 64, 0.0, 1.0 / 192, 64, sr, y.data());
    const double hb = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count() / 5;
    NoiseShared ns; ns.make(sr); std::vector<float> g(ns.N); uint32_t r = 1; float gains[64]; for (float& q : gains) q = 0.01f;
    t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 250 * 5; i++) ns.grain(gains, 12000, sr, 1.41, r, g.data());
    const double nz = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count() / 5;
    std::printf("cpu  %-20s kernel %s: %.2f %% of one core per voice (8 voices, 48 kHz); parts per voice: decoder %.2f %%, harmonics %.2f %%, noise %.2f %%\n",
                ma, kernelName(), per, 100 * dec, 100 * hb, 100 * nz);
    CHECK(per < budgetPct, "%s: %.2f %% of a core per voice (budget %.1f %%)", ma, per, budgetPct);
}

int main(int argc, char** argv) {
    if (argc > 1) refsDir = argv[1];
#if !defined(_WIN32)
    setenv("AL_CRX_FULL", "1", 1);   // an Intel Mac would otherwise play the -light twin of each id
#endif
    std::printf("cortex_check: kernel %s, built-in models:", kernelName());
    for (auto& id : builtinIds()) std::printf(" %s", id.c_str());
    std::printf("\n");
    CHECK(builtinIds().size() >= 4, "only %d built-in models (the CMake step did not find tools/cortex-lab/models)", (int)builtinIds().size());
    for (const char* n : {"proxima-beam", "psy-bass", "proxima-beam-light", "psy-bass-light"}) checkRef(n);
    checkRefusals();
    checkInstrument();
    cpu("proxima-beam", 4.0);
    cpu("proxima-beam-light", 4.0);
    std::printf("cortex_check: %s\n", fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
