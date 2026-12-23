// task CX-E1: Cortex's checks. (1) the engine's decoder, controls, harmonic bank and noise layer against the lab's reference
// bundles (tools/cortex-lab/refs/*.cxref, float64 numpy) within docs/cortex-dsp.md section 5's tolerances; (2) the built-in
// models equal the files in the repository; (3) refusals (damaged file, unknown arch); task CX-E3: v2 layers and performers; (4) the instrument: notes sound, end,
// do not depend on the block size, no NaN, report at most 30 a second; (5) CPU per voice (printed; fails only above the
// plan's budget, 2 % of a core per voice for GRU 128 on this machine's kernel).
// Usage: cortex_check [refs dir]      (ci_local: tools/native-lab/cx_cortex_check.py)
#include <algorithm>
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
#include "../cortex_feat.h"
#include "../cortex_layers.h"
#include "../cortex_room.h"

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


// task CX-E3: a v2 model (wavetable, shaper) against refs/v2/<name>.cxref: decoder, controls (harm, noise, wt, drive, gain,
// DC) and the four layers' audio. `bi` = the built-in id ("" = file only: the NSynth instruments are not built in).
static void checkRefV2(const std::string& name, const std::string& bi) {
    std::vector<uint8_t> rb; Container R;
    if (!loadContainer(refsDir + "/v2/" + name + ".cxref", rb, R)) return;
    std::string e;
    auto Mf = model(refsDir + "/../models/v2/" + name + ".cortex", e);
    CHECK(Mf != nullptr && Mf->v2, "%s v2: model file: %s", name.c_str(), e.c_str());
    if (!Mf) return;
    auto M = bi.empty() ? Mf : model(bi, e);
    CHECK(M != nullptr, "%s: built-in %s: %s", name.c_str(), bi.c_str(), e.c_str());
    if (!M) return;
    const int T = (int)R.h["frames"].num(0), H = M->H, AF = (int)R.h["audio_frames"].num(0), O = 150;
    const double sr = R.h["sr"].num(48000);
    const Tensor* X = R.get("inputs", {T, 5}); const Tensor* F0 = R.get("f0", {T}); const Tensor* RAW = R.get("raw", {T, O});
    const Tensor* ACT = R.get("act", {T, H}); const Tensor* HARM = R.get("harm", {T, 64}); const Tensor* NOI = R.get("noise", {T, 64});
    const Tensor* WT = R.get("wt", {T, 128, 2}); const Tensor* DR = R.get("drive", {T, 2}); const Tensor* SG = R.get("sgain", {T, 2});
    const Tensor* SDC = R.get("sdc", {T, 2});
    const int AN_ = AF * 192;
    const Tensor* AH = R.get("audio_harm", {AN_}); const Tensor* AN = R.get("audio_noise", {AN_});
    const Tensor* AW = R.get("audio_wt", {AN_}); const Tensor* AS = R.get("audio_shaper", {AN_});
    const bool okT = X && F0 && RAW && ACT && HARM && NOI && WT && DR && SG && SDC && AH && AN && AW && AS;
    CHECK(okT, "%s v2: a reference tensor is missing", name.c_str());
    if (!okT) return;
    Decoder::Scratch s; s.make(kMaxH, 9);
    alignas(32) float h[kMaxH] = {}, hf[kMaxH] = {}; alignas(32) float raw[152], rawf[152], act[kMaxH];
    std::vector<Ctl> C((size_t)T);
    double eRaw = 0, eAct = 0, eHarm = 0, eNoi = 0, eWt = 0, eDr = 0, eG = 0, eDc = 0, eFile = 0, wPk = 0;
    for (int t = 0; t < T; t++) {
        M->dec.step(h, X->p + t * 5, raw, act, s);
        if (M != Mf) { Mf->dec.step(hf, X->p + t * 5, rawf, nullptr, s); for (int o = 0; o < O; o++) eFile = std::max(eFile, (double)std::fabs(raw[o] - rawf[o])); }
        for (int o = 0; o < O; o++) eRaw = std::max(eRaw, (double)std::fabs(raw[o] - RAW->p[t * O + o]));
        for (int j = 0; j < H; j++) eAct = std::max(eAct, (double)std::fabs(act[j] - ACT->p[(size_t)t * H + j]));
        Ctl& c = C[(size_t)t];
        controls2(raw, F0->p[t], *M, sr, c);
        for (int k = 0; k < 64; k++) {
            const double a = c.harm[k], b = HARM->p[t * 64 + k]; eHarm = std::max(eHarm, std::fabs(a - b) / (std::fabs(b) + 1e-4));
            const double q = c.noise[k], d = NOI->p[t * 64 + k]; eNoi = std::max(eNoi, std::fabs(q - d) / (std::fabs(d) + 1e-6));
        }
        for (int k = 0; k < 128; k++) for (int q = 0; q < 2; q++) {
            const double r = WT->p[((size_t)t * 128 + k) * 2 + q]; wPk = std::max(wPk, std::fabs(r));
            eWt = std::max(eWt, std::fabs(c.wt[k][q] - r));
        }
        for (int q = 0; q < 2; q++) {
            eDr = std::max(eDr, (double)std::fabs(c.drive[q] - DR->p[t * 2 + q]));
            eG = std::max(eG, std::fabs(c.gain[q] - SG->p[t * 2 + q]) / (std::fabs(SG->p[t * 2 + q]) + 1e-4));
            eDc = std::max(eDc, (double)std::fabs(c.dc[q] - SDC->p[t * 2 + q]));
        }
    }
    const double tRaw = R.h["tolerance"]["raw"].num(2e-3), tHarm = R.h["tolerance"]["harm_rel"].num(2e-3);
    CHECK(eRaw <= tRaw && eAct <= tRaw, "%s v2: raw %.2e, act %.2e (tolerance %.0e)", name.c_str(), eRaw, eAct, tRaw);
    CHECK(eHarm <= tHarm && eNoi <= tHarm, "%s v2: harm %.2e, noise %.2e relative", name.c_str(), eHarm, eNoi);
    CHECK(eWt <= 1e-3 * std::max(1.0, wPk), "%s v2: wavetable coefficients off by %.2e (peak %.3f)", name.c_str(), eWt, wPk);
    CHECK(eDr <= 1e-4 && eG <= tHarm && eDc <= 1e-4, "%s v2: shaper drive %.2e, gain %.2e rel, DC %.2e", name.c_str(), eDr, eG, eDc);
    CHECK(eFile == 0, "%s v2: the built-in model differs from the file (%.2e)", name.c_str(), eFile);
    // the layers' audio over audio_frames (frame k at k * 192)
    const int hop = 192; std::vector<float> yh((size_t)AN_, 0.f), yw((size_t)AN_, 0.f), ys((size_t)AN_, 0.f);
    WaveIfft wi; wi.make(); std::vector<float> ta(kWtLen + 1), tb(kWtLen + 1);
    double phi = 0, ph[64], tt[64];
    auto shf = [&](int k, ShaperFrame& f) { const Ctl& c = C[(size_t)k]; f.nc = 2; for (int q = 0; q < 2; q++) { f.d[q] = c.drive[q]; f.g[q] = c.gain[q]; f.dc[q] = c.dc[q]; std::memcpy(f.cs[q], c.cs[q], sizeof f.cs[q]); } };
    for (int k = 0; k < AF; k++) {
        wi.build(C[(size_t)k].wt, ta.data()); wi.build(C[(size_t)k + 1].wt, tb.data());
        ShaperFrame sa, sb; shf(k, sa); shf(k + 1, sb);
        for (int i0 = 0; i0 < hop; i0 += 64) {
            const float* Ha = C[(size_t)k].harm; const float* Hb = C[(size_t)k + 1].harm;
            harmonics(phi, F0->p[k], F0->p[k + 1], Ha, Hb, topHarm(Ha, Hb), (double)i0 / hop, 1.0 / hop, 64, sr, &yh[(size_t)k * hop + i0], ph, tt);
            ShaperFrame none; 
            wtShaper(ph, tt, 64, ta.data(), tb.data(), none, none, &yw[(size_t)k * hop + i0]);
            wtShaper(ph, tt, 64, nullptr, nullptr, sa, sb, &ys[(size_t)k * hop + i0]);
        }
    }
    auto err = [&](const std::vector<float>& y, const Tensor* ref, double& pk) { double e2 = 0; pk = 0; for (int i = 0; i < AN_; i++) { e2 = std::max(e2, (double)std::fabs(y[i] - ref->p[i])); pk = std::max(pk, (double)std::fabs(ref->p[i])); } return e2; };
    double pH, pW, pS; const double eAh = err(yh, AH, pH), eAw = err(yw, AW, pW), eAs = err(ys, AS, pS);
    CHECK(eAh <= 1e-3, "%s v2: harmonic audio off by %.2e", name.c_str(), eAh);
    CHECK(eAw <= R.h["tolerance"]["audio_wt"].num(1e-3), "%s v2: wavetable audio off by %.2e (peak %.3f)", name.c_str(), eAw, pW);
    CHECK(eAs <= R.h["tolerance"]["audio_shaper"].num(1e-3), "%s v2: shaper audio off by %.2e (peak %.3f)", name.c_str(), eAs, pS);
    // noise as v1 (band 20 kHz, reference rate 48 kHz)
    NoiseShared ns; ns.make(sr); std::vector<float> yn((size_t)(AF + 2) * hop, 0.f), g(ns.N); uint32_t rng = 0x9E3779B9u;
    for (int k = 0; k <= AF; k++) {
        ns.grain(C[(size_t)k].noise, M->bandHz, sr, std::sqrt(sr / M->noiseRefSr), rng, g.data());
        for (int i = 0; i < ns.N; i++) { const long a = (long)k * hop - hop + i; if (a >= 0 && a < (long)yn.size()) yn[a] += g[i]; }
    }
    double eAn = 0, pN = 0; for (int i = 0; i < AN_; i++) { eAn = std::max(eAn, (double)std::fabs(yn[i] - AN->p[i])); pN = std::max(pN, (double)std::fabs(AN->p[i])); }
    CHECK(eAn <= 1e-3, "%s v2: noise audio off by %.2e", name.c_str(), eAn);
    std::printf("ok   v2 %-17s H %3d  raw %.1e  harm %.1e  wt %.1e  shaper d %.1e g %.1e dc %.1e | audio harm %.1e (pk %.3f) noise %.1e (pk %.3f) wt %.1e (pk %.3f) shaper %.1e (pk %.3f)\n",
                name.c_str(), H, eRaw, eHarm, eWt, eDr, eG, eDc, eAh, pH, eAn, pN, eAw, pW, eAs, pS);
}

// task CX-E3: a performer against refs/v2/<name>.perf.cxref (the four test notes, 500 frames): the engine's note inputs
// (PerfNotes, the same code the instrument uses) and the network's cents and loudness
static void checkPerf(const std::string& name, const std::string& bi) {
    std::vector<uint8_t> rb; Container R;
    if (!loadContainer(refsDir + "/v2/" + name + ".perf.cxref", rb, R)) return;
    std::string e;
    auto P = model(bi.empty() ? refsDir + "/../models/v2/" + name + ".perf.cortex" : bi, e);
    CHECK(P && P->performer, "%s performer: %s", name.c_str(), e.c_str());
    if (!P) return;
    if (!bi.empty()) { auto D = model(name, e); CHECK(D && D->perf == P, "%s: the decoder does not find its performer %s", name.c_str(), bi.c_str()); }
    const Tensor* X = R.get("inputs", {500, 9}); const Tensor* C = R.get("cents", {500}); const Tensor* L = R.get("loud", {500});
    CHECK(X && C && L, "%s.perf.cxref: a tensor is missing", name.c_str());
    if (!(X && C && L)) return;
    // the inputs from the notes, as the instrument makes them: one note stream, frame k = k / 250 s
    PerfNotes pn; double eX = 0;
    const double notes[4][4] = {{0.05, 0.3, 57, 0.9}, {0.36, 0.2, 60, 0.5}, {0.56, 0.6, 64, 1.0}, {1.4, 0.4, 52, 0.3}};
    int cur = -1;
    for (int k = 0; k < 500; k++) {
        const double t = (double)k / 250;
        for (int i = cur + 1; i < 4; i++) if (t >= notes[i][0]) {
            const bool leg = cur >= 0 && notes[i][0] - (notes[cur][0] + notes[cur][1]) < 0.03;
            pn.noteOn(notes[i][0], (int)notes[i][2], notes[i][3], cur >= 0 ? (int)notes[cur][2] : -1, leg);
            pn.noteOff(notes[i][0] + notes[i][1]); cur = i;
        }
        float x[9]; pn.inputs(k, x);
        for (int j = 0; j < 9; j++) eX = std::max(eX, (double)std::fabs(x[j] - X->p[k * 9 + j]));
    }
    Decoder::Scratch s; s.make(kMaxH, 9); alignas(32) float h[kMaxH] = {}; float o[8];
    double eC = 0, eL = 0;
    for (int k = 0; k < 500; k++) {
        P->dec.step(h, X->p + k * 9, o, nullptr, s);
        eC = std::max(eC, std::fabs(std::tanh((double)o[0]) * 4800 - C->p[k]));
        eL = std::max(eL, std::fabs(1 / (1 + std::exp(-(double)o[1])) - L->p[k]));
    }
    CHECK(eX <= 1e-5, "%s performer: note inputs off by %.2e", name.c_str(), eX);
    CHECK(eC <= R.h["tolerance"]["cents"].num(1) && eL <= R.h["tolerance"]["loud"].num(1e-3), "%s performer: cents %.3f, loudness %.2e", name.c_str(), eC, eL);
    std::printf("ok   performer %-11s inputs %.1e  cents %.4f  loudness %.1e\n", name.c_str(), eX, eC, eL);
}

// task CX-E2: the Live and Studio trackers against tools/cortex-lab/refs/tracker.cxref (16 kHz in, frame by frame)
static void checkTracker() {
    std::vector<uint8_t> rb; Container R;
    if (!loadContainer(refsDir + "/tracker.cxref", rb, R)) return;
    const Tensor* X = R.get("input", {32000});
    const int F = 501;
    const Tensor* LF = R.get("live_f0", {F}); const Tensor* LV = R.get("live_voiced", {F}); const Tensor* LP = R.get("live_periodicity", {F});
    const Tensor* LL = R.get("live_loud_db", {F}); const Tensor* LC = R.get("live_centroid", {F});
    const Tensor* SF = R.get("studio_f0", {F}); const Tensor* SV = R.get("studio_voiced", {F});
    CHECK(X && LF && LV && LP && LL && LC && SF && SV, "tracker.cxref: a tensor is missing");
    if (!(X && LF && LV && LP && LL && LC && SF && SV)) return;
    Tracker tr; tr.make(true); tr.frame0();
    std::vector<Feat> live(F), studio(F);
    live[0] = tr.live; int k = 1;
    for (int i = 0; i < 32000; i++) if (tr.push(X->p[i])) { live[k] = tr.live; if (tr.studioNew) { studio[k - kLag] = tr.studio; tr.studioNew = false; } k++; }
    CHECK(k == F, "tracker: %d frames (want %d)", k, F);
    auto near = [&](const Tensor* V, int i) { for (int d = -1; d <= 1; d++) { const int j = std::max(0, std::min(F - 1, i + d)); if (V->p[j] != V->p[i]) return true; } return false; };
    double eF = 0, eL = 0, eP = 0, eC = 0, eS = 0; int vBad = 0, sBad = 0, nv = 0;
    for (int i = 0; i < F; i++) {
        const bool rv = LV->p[i] > .5;
        if (rv != live[i].voiced && !near(LV, i)) vBad++;
        if (rv && live[i].voiced) { nv++; eF = std::max(eF, std::fabs(1200 * std::log2(live[i].f0 / LF->p[i]))); eP = std::max(eP, std::fabs(live[i].per - LP->p[i])); }
        if (LL->p[i] > -60) { eL = std::max(eL, std::fabs(live[i].loudDb - LL->p[i])); eC = std::max(eC, std::fabs(live[i].cen - LC->p[i]) / std::max(1.0, (double)LC->p[i])); }
        if (i < F - kLag) {
            const bool sv = SV->p[i] > .5;
            if (sv != studio[i].voiced && !near(SV, i)) sBad++;
            if (SF->p[i] > 0 && studio[i].f0 > 0) eS = std::max(eS, std::fabs(1200 * std::log2(studio[i].f0 / SF->p[i])));
        }
    }
    CHECK(eF <= 1.0 && vBad == 0, "Live: f0 off by %.3f cents, %d voicing differences", eF, vBad);
    CHECK(eP <= 0.01, "Live: periodicity off by %.4f", eP);
    CHECK(eL <= 0.05, "loudness off by %.4f dB", eL);
    CHECK(eC <= 0.005, "centroid off by %.4f relative", eC);
    CHECK(eS <= 1.0 && sBad == 0, "Studio: f0 off by %.3f cents, %d voicing differences", eS, sBad);
    std::printf("ok   tracker: Live f0 %.4f cents (%d voiced frames), periodicity %.1e, loudness %.1e dB, centroid %.1e; Studio f0 %.4f cents\n", eF, nv, eP, eL, eC, eS);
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


static double median(std::vector<float> v);
// task CX-E3: the instrument with v2 models, the performer, the Layers trims and the map
static std::vector<float> playRep(inst::Instrument& I, double sr, double secs, int blk, const std::vector<std::array<double, 3>>& notes,
                                  std::vector<std::array<float, 64>>* reps) {
    const long n = (long)(secs * sr); std::vector<float> L(n), R(n); uint32_t lastSeq = 0; std::array<float, 64> dr;
    for (long a = 0; a < n; a += blk) {
        const int m = (int)std::min<long>(blk, n - a);
        for (auto& x : notes) {
            const long on = (long)(x[1] * sr), off = (long)(x[2] * sr);
            if (on >= a && on < a + m) I.noteOn((int)(on - a), (int)x[0], 0.8);
            if (off >= a && off < a + m) I.noteOff((int)(off - a), (int)x[0]);
        }
        I.process(&L[a], &R[a], m);
        uint32_t sq = 0; if (reps && I.drRead(dr.data(), sq) && sq != lastSeq) { lastSeq = sq; reps->push_back(dr); }
    }
    return L;
}
static void stats(const std::vector<float>& y, double& pk, double& rmsDb, bool& bad) {
    pk = 0; double e = 0; bad = false; for (float x : y) { pk = std::max(pk, (double)std::fabs(x)); e += (double)x * x; bad |= !std::isfinite(x); }
    rmsDb = 10 * std::log10(e / std::max<size_t>(1, y.size()) + 1e-20);
}
static void checkV2Instrument() {
    const double sr = 48000;
    std::vector<std::array<double, 3>> one = {{{60, 0.1, 1.1}}};
    std::vector<std::array<double, 3>> notes = {{{60, 0.1, 0.9}}, {{64, 0.3, 1.2}}, {{67, 0.5, 1.4}}};
    // v2 + performer: sounds, starts without a click, ends, flags in the report, pitch near the note while held
    {
        auto I = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"voices\":4}");
        std::vector<std::array<float, 64>> R;
        auto y = playRep(*I, sr, 3.5, 128, one, &R);
        double pk, rd; bool bad; stats(y, pk, rd, bad);
        double first = 0; for (long i = (long)(0.1 * sr); i < (long)(0.1 * sr) + 48; i++) first = std::max(first, (double)std::fabs(y[i]));
        double tail = 0; for (size_t i = (size_t)(3.0 * sr); i < y.size(); i++) tail = std::max(tail, (double)std::fabs(y[i]));
        int flags = 0; std::vector<float> f0; double wdb = -100, sdb = -100;
        for (auto& r : R) if (r[2] > 0) { flags |= (int)r[44]; if (r[3] > 0) f0.push_back(r[3]); wdb = std::max(wdb, (double)r[45]); sdb = std::max(sdb, (double)r[46]); }
        const double fm = median(f0), ct = 1200 * std::log2(std::max(fm, 1.0) / 261.63);
        CHECK(!bad && pk > 0.01 && pk < 1.5, "v2 + performer: peak %.3f%s", pk, bad ? " (NaN)" : "");
        CHECK(first < 0.02, "v2 + performer: the note starts with a jump to %.3f in the first ms", first);
        CHECK(tail < 1e-6, "v2 + performer: still sounding 1.9 s after the note off (%.2e)", tail);
        CHECK((flags & 15) == 15, "v2 report flags %d (want v2, performer, wavetable, shaper)", flags);
        CHECK(std::fabs(ct) < 600, "v2 + performer: median pitch %.1f Hz for middle C (%.0f cents)", fm, ct);
        std::printf("ok   v2 + performer: peak %.3f, rms %.1f dB, median pitch %.1f Hz (%+.0f cents), wavetable %.1f dB, shaper %.1f dB\n", pk, rd, fm, ct, wdb, sdb);
    }
    // the four layers add up: full = harmonic+noise only + wavetable only + shaper only (same performer, same noise seed)
    {
        auto run = [&](const char* js) { auto I = makeCortex(sr, js); return play(*I, sr, 1.5, 128, notes); };
        auto full = run("{\"ma\":\"proxima-beam-v2\"}");
        auto hn = run("{\"ma\":\"proxima-beam-v2\",\"lw\":-90,\"ls\":-90}");
        auto w = run("{\"ma\":\"proxima-beam-v2\",\"lh\":-90,\"ln\":-90,\"ls\":-90}");
        auto sh = run("{\"ma\":\"proxima-beam-v2\",\"lh\":-90,\"ln\":-90,\"lw\":-90}");
        double e = 0, pw = 0, ps = 0;
        for (size_t i = 0; i < full.size(); i++) { e = std::max(e, (double)std::fabs(full[i] - hn[i] - w[i] - sh[i])); pw = std::max(pw, (double)std::fabs(w[i])); ps = std::max(ps, (double)std::fabs(sh[i])); }
        CHECK(e < 1e-5 && pw > 1e-3 && ps > 1e-4, "layers: the sum is off by %.2e (wavetable peak %.3f, shaper peak %.3f)", e, pw, ps);
        // block size: the same samples at 37 and 512
        auto I2 = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"mb\":\"psy-bass\",\"morph\":40}");
        auto I3 = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"mb\":\"psy-bass\",\"morph\":40}");
        auto b = play(*I2, sr, 1.5, 37, notes), c = play(*I3, sr, 1.5, 512, notes);
        double d = 0; for (size_t i = 0; i < b.size(); i++) d = std::max(d, (double)std::fabs(b[i] - c[i]));
        CHECK(d < 1e-6, "v2 morph: block size changes the sound (%.2e)", d);
        std::printf("ok   layers add up (%.1e; wavetable peak %.3f, shaper peak %.3f), block sizes equal (%.1e)\n", e, pw, ps, d);
    }
    // the map: at a corner the other models do not sound (equal to that model with Morph); the middle of four is one sound
    {
        auto a = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"mb\":\"psy-bass-v2\",\"morph\":100}");
        auto m = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"mb\":\"psy-bass-v2\",\"mc\":\"base-v2\",\"md\":\"psy-bass\",\"mapx\":100,\"mapy\":0}");
        auto ya = play(*a, sr, 1.5, 128, notes), ym = play(*m, sr, 1.5, 128, notes);
        double d = 0; for (size_t i = 0; i < ya.size(); i++) d = std::max(d, (double)std::fabs(ya[i] - ym[i]));
        CHECK(d < 1e-6, "map corner B differs from Morph 100 (%.2e)", d);
        auto mid = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"mb\":\"psy-bass-v2\",\"mc\":\"base-v2\",\"md\":\"psy-bass\",\"mapx\":50,\"mapy\":50}");
        std::vector<std::array<float, 64>> R;
        auto y = playRep(*mid, sr, 1.5, 128, notes, &R);
        double pk, rd; bool bad; stats(y, pk, rd, bad);
        double wsum = 0; for (auto& r : R) if (r[2] > 0) { wsum = r[47] + r[48] + r[49] + r[50]; }
        CHECK(!bad && pk > 0.01 && pk < 1.5 && std::fabs(wsum - 1) < 1e-4, "map middle: peak %.3f, weights sum %.3f", pk, wsum);
        std::printf("ok   map: corner = morph (%.1e), middle of four peak %.3f rms %.1f dB\n", d, pk, rd);
    }
    // knobs at their ends stay finite and safe; v1 + v2 morph; a model without a performer (plain curves); 44.1 kHz
    struct V { const char* what; double sr; const char* js; };
    for (const V& v : {V{"wpos -100", 48000, "{\"ma\":\"psy-bass-v2\",\"wpos\":-100}"}, V{"wpos 100", 48000, "{\"ma\":\"psy-bass-v2\",\"wpos\":100}"},
                       V{"sdrive 24", 48000, "{\"ma\":\"psy-bass-v2\",\"sdrive\":24}"}, V{"sdrive -12", 48000, "{\"ma\":\"psy-bass-v2\",\"sdrive\":-12}"},
                       V{"v1+v2 50", 48000, "{\"ma\":\"proxima-beam\",\"mb\":\"psy-bass-v2\",\"morph\":50}"},
                       V{"vib 200", 48000, "{\"ma\":\"proxima-beam-v2\",\"vib\":200}"}, V{"vib 0", 48000, "{\"ma\":\"proxima-beam-v2\",\"vib\":0}"},
                       V{"v2 44.1k", 44100, "{\"ma\":\"psy-bass-v2\",\"oct\":-1}"}, V{"v2 light", 48000, "{\"ma\":\"proxima-beam-v2-light\"}"},
                       V{"base-v2", 48000, "{\"ma\":\"base-v2\"}"}, V{"mono legato", 48000, "{\"ma\":\"proxima-beam-v2\",\"voices\":1,\"glide\":80}"}}) {
        auto J = makeCortex(v.sr, v.js);
        auto y = play(*J, v.sr, 2.0, 256, notes);
        double pk, rd; bool bad; stats(y, pk, rd, bad);
        CHECK(!bad && pk > 0.005 && pk < 2.0, "%s: peak %.3f%s", v.what, pk, bad ? " (NaN)" : "");
        std::printf("ok   play %-11s peak %.3f  rms %.1f dB\n", v.what, pk, rd);
    }
}

// task CX-E4: the room against refs/v2 audio_out (the four reference layers through the room, y = dry + dry * room), in
// blocks of 37 (the convolution's own 128 grid must not show), and the instrument's body and room
static void checkRoomRef(const std::string& name) {
    std::vector<uint8_t> rb; Container R;
    if (!loadContainer(refsDir + "/v2/" + name + ".cxref", rb, R)) return;
    std::string e; auto M = model(refsDir + "/../models/v2/" + name + ".cortex", e);
    if (!M) { CHECK(false, "%s: %s", name.c_str(), e.c_str()); return; }
    const int AN_ = (int)R.h["audio_frames"].num(0) * 192;
    const Tensor* P[4] = {R.get("audio_harm", {AN_}), R.get("audio_noise", {AN_}), R.get("audio_wt", {AN_}), R.get("audio_shaper", {AN_})};
    const Tensor* O = R.get("audio_out", {AN_});
    if (!(P[0] && P[1] && P[2] && P[3] && O)) { CHECK(false, "%s: audio tensors missing", name.c_str()); return; }
    std::vector<float> dry(AN_), y(AN_);
    for (int i = 0; i < AN_; i++) dry[i] = P[0]->p[i] + P[1]->p[i] + P[2]->p[i] + P[3]->p[i];
    Room room; room.make(48000); room.request(M.get(), 1.0, false, true);
    for (int a = 0; a < AN_; a += 37) { const int m = std::min(37, AN_ - a); for (int i = 0; i < m; i++) y[a + i] = dry[a + i]; room.process(&dry[a], &y[a], m, 1.0); }
    double err = 0, pk = 0, wpk = 0;
    for (int i = 0; i < AN_; i++) { err = std::max(err, (double)std::fabs(y[i] - O->p[i])); pk = std::max(pk, (double)std::fabs(O->p[i])); wpk = std::max(wpk, (double)std::fabs(O->p[i] - dry[i])); }
    const double tol = R.h["tolerance"]["audio_out"].num(2e-3);
    CHECK(err <= tol && wpk > 1e-3, "%s room: audio_out off by %.2e (tolerance %.0e, wet peak %.3f)", name.c_str(), err, tol, wpk);
    std::printf("ok   room %-15s audio_out %.1e (peak %.3f, wet peak %.3f), %d partitions of 128\n", name.c_str(), err, pk, wpk, room.P[room.cur]);
}
static void checkBodyRoom() {
    const double sr = 48000;
    std::vector<std::array<double, 3>> notes = {{{60, 0.1, 0.9}}, {{64, 0.3, 1.2}}, {{67, 0.5, 1.4}}};
    auto run = [&](const char* js, double secs, int blk = 128, double srr = 48000) { auto I = makeCortex(srr, js); return play(*I, srr, secs, blk, notes); };
    // the last sample above -140 dBFS (a quiet model's room or body tail is still well above that)
    auto lastLoud = [&](const std::vector<float>& y, double srr) { long l = -1; for (long i = 0; i < (long)y.size(); i++) if (std::fabs(y[i]) > 1e-7) l = i; return l / srr; };
    // the room: rings after the notes, ends, Room 0 = none, block size free
    // (proxima-beam-v2: a sustained model; Psy bass's performer lets most notes fall silent within 100 ms, like the device)
    auto r0 = run("{\"ma\":\"proxima-beam-v2\",\"room\":0}", 3.0), r1 = run("{\"ma\":\"proxima-beam-v2\",\"room\":100}", 3.0);
    auto r2 = run("{\"ma\":\"proxima-beam-v2\",\"room\":100}", 3.0, 37), r4 = run("{\"ma\":\"proxima-beam-v2\",\"room\":100,\"rsize\":400}", 4.0);
    double d = 0; for (size_t i = 0; i < r1.size(); i++) d = std::max(d, (double)std::fabs(r1[i] - r2[i]));
    const double e0 = lastLoud(r0, sr), e1 = lastLoud(r1, sr), e4 = lastLoud(r4, sr);
    double p1, rd1, p4, rd4; bool b1, b4; stats(r1, p1, rd1, b1); stats(r4, p4, rd4, b4);
    double tail1 = 0; for (size_t i = (size_t)(2.6 * sr); i < r1.size(); i++) tail1 = std::max(tail1, (double)std::fabs(r1[i]));
    CHECK(d < 1e-6, "room: block size changes the sound (%.2e)", d);
    double wet = 0; for (size_t i = 0; i < r1.size(); i++) wet = std::max(wet, (double)std::fabs(r1[i] - r0[i]));
    CHECK(wet > 1e-4 && e1 > e0 + 0.005 && tail1 == 0, "room: rings after the dry sound (%.2f s vs %.2f s) and ends (%.2e at 2.6 s)", e1, e0, tail1);
    CHECK(!b1 && !b4 && p1 < 1.5 && p4 < 1.5 && e4 > e1 + 0.2, "room size 400 %%: rings longer (%.2f s vs %.2f s), peaks %.3f %.3f", e4, e1, p1, p4);
    std::printf("ok   room: dry ends %.2f s, room 100 %% %.2f s, size 400 %% %.2f s; block sizes equal (%.1e); rms %.1f / %.1f dB\n", e0, e1, e4, d, rd1, rd4);
    // Room size turned while playing: the new impulse is made a few partitions per block, no NaN, no jump
    {
        auto I = makeCortex(sr, "{\"ma\":\"proxima-beam-v2\",\"room\":100}");
        const long n = (long)(2.0 * sr); std::vector<float> L(n), R(n);
        I->noteOn(0, 60, 0.8);
        for (long a = 0; a < n; a += 128) { if (a % 4800 == 0) I->set("rsize", 25 + 375.0 * a / n); I->process(&L[a], &R[a], 128); }
        double pk, rd; bool bad; stats(L, pk, rd, bad);
        double jump = 0; for (long i = 1; i < n; i++) jump = std::max(jump, (double)std::fabs(L[i] - L[i - 1]));
        CHECK(!bad && pk < 1.5 && jump < 0.5, "room size sweep: peak %.3f, largest step %.3f%s", pk, jump, bad ? " (NaN)" : "");
        std::printf("ok   room size swept 25 -> 400 %% while playing: peak %.3f, largest step %.3f\n", pk, jump);
    }
    // the bodies: each plays, rings on after the voice's sound, ends; the level against the dry sound
    auto dry = run("{\"ma\":\"proxima-beam-v2\",\"room\":0}", 4.0);
    double pd, rdd; bool bd; stats(dry, pd, rdd, bd);
    const double ed = lastLoud(dry, sr);
    for (const char* bt : {"String", "Bar", "Bell", "Glass", "Plate"}) {
        std::string js = std::string("{\"ma\":\"proxima-beam-v2\",\"room\":0,\"body\":100,\"bdec\":1.0,\"btype\":\"") + bt + "\"}";
        auto y = run(js.c_str(), 4.0);
        auto y2 = run(js.c_str(), 4.0, 37);
        double pk, rd; bool bad; stats(y, pk, rd, bad);
        double dd = 0; for (size_t i = 0; i < y.size(); i++) dd = std::max(dd, (double)std::fabs(y[i] - y2[i]));
        const double eb = lastLoud(y, sr);
        double tail = 0; for (size_t i = (size_t)(3.9 * sr); i < y.size(); i++) tail = std::max(tail, (double)std::fabs(y[i]));
        CHECK(!bad && pk > 0.005 && pk < 1.5, "body %s: peak %.3f%s", bt, pk, bad ? " (NaN)" : "");
        CHECK(eb > ed + 0.05 && tail < 1e-5, "body %s: rings on after the sound (%.2f s vs %.2f s) and dies (%.2e at 3.9 s)", bt, eb, ed, tail);
        CHECK(dd < 1e-6, "body %s: block size changes the sound (%.2e)", bt, dd);
        std::printf("ok   body %-6s peak %.3f  rms %.1f dB (dry %.1f dB)  rings to %.2f s (dry %.2f s)\n", bt, pk, rd, rdd, eb, ed);
    }
    // Body 50 % on audio in, 44.1 kHz String with a long decay: finite
    auto y = run("{\"ma\":\"psy-bass-v2\",\"body\":50,\"bdec\":10,\"bbright\":100,\"oct\":-1}", 2.0, 256, 44100);
    double pk, rd; bool bad; stats(y, pk, rd, bad);
    CHECK(!bad && pk < 1.5, "String 10 s, 44.1 kHz: peak %.3f%s", pk, bad ? " (NaN)" : "");
}

// task CX-E2: Cortex as an effect (audio in): a harmonic tone in, the model follows its pitch, the delay is the one reported,
// Low notes, Studio, Mix 0 = the dry input delayed exactly, idle after the input stops
struct AudRun { std::vector<float> out; std::vector<float> f0; int lat = 0; int sound = 0; };
static AudRun runAudio(const char* js, double sr, const std::vector<float>& in, double extraSecs = 0, int blk = 128) {
    AudRun r; auto I = makeCortex(sr, js); r.lat = I->latency();
    const long n = (long)in.size() + (long)(extraSecs * sr); r.out.resize(n); std::vector<float> R(blk); float dr[64]; uint32_t sq = 0, last = 0;
    for (long a = 0; a < n; a += blk) {
        const int m = (int)std::min<long>(blk, n - a);
        if (a < (long)in.size()) I->input(&in[a], std::min<int>(m, (int)(in.size() - a)));
        I->process(&r.out[a], R.data(), m);
        if (I->drRead(dr, sq) && sq != last) { last = sq; r.f0.push_back(dr[3]); }
    }
    r.sound = static_cast<int>(I->drRead(dr, sq) ? dr[2] : -1);
    return r;
}
static std::vector<float> tone(double sr, double secs, double hz, double amp = 0.3, double start = 0.2) {
    std::vector<float> x((size_t)(secs * sr)); double ph = 0;
    for (size_t i = 0; i < x.size(); i++) {
        const double t = i / sr; ph += kTwoPi * hz / sr; double v = 0;
        for (int k = 1; k <= 8; k++) v += std::sin(k * ph) / (k * 1.2);
        const double env = std::min(1.0, std::max(0.0, (t - start) / 0.02)) * std::min(1.0, std::max(0.0, (secs - 0.1 - t) / 0.05));
        x[i] = (float)(amp * 0.5 * v * env);
    }
    return x;
}
static double median(std::vector<float> v) { v.erase(std::remove_if(v.begin(), v.end(), [](float a) { return a <= 0; }), v.end()); if (v.empty()) return 0; std::sort(v.begin(), v.end()); return v[v.size() / 2]; }
static void checkAudioIn() {
    const double sr = 48000;
    auto in = tone(sr, 1.5, 220);
    AudRun a = runAudio("{\"ma\":\"proxima-beam\",\"src\":\"Audio\",\"lat\":\"Live\",\"mix\":100}", sr, in, 1.5);
    double pk = 0; bool nan = false; for (float v : a.out) { pk = std::max(pk, (double)std::fabs(v)); nan |= !std::isfinite(v); }
    const double fm = median(a.f0);
    CHECK(!nan && pk > 0.01 && pk < 1.5, "audio in: peak %.3f%s", pk, nan ? " (NaN)" : "");
    CHECK(std::fabs(1200 * std::log2(fm / 220)) < 10, "audio in follows the pitch: %.1f Hz for 220 Hz in", fm);
    CHECK(a.sound == 0, "audio in: still sounding 1.5 s after the input ended (%d)", a.sound);
    const double latLive = 1000.0 * a.lat / sr;
    CHECK(latLive > 4 && latLive < 6, "Live delay %.2f ms (want one frame + the resampler, about 4.5 ms)", latLive);
    // the dry path: Mix 0 = the input delayed by exactly latency()
    AudRun d = runAudio("{\"ma\":\"proxima-beam\",\"src\":\"Audio\",\"mix\":0}", sr, in, 0.2);
    double e = 0; for (size_t i = 0; i < in.size(); i++) { const long j = (long)i + d.lat; if (j < (long)d.out.size()) e = std::max(e, (double)std::fabs(d.out[j] - in[i])); }
    CHECK(e < 1e-6, "Mix 0 is the dry input delayed by the reported latency (off by %.2e)", e);
    // the wet onset sits at the input's onset + the reported delay (within the tracker's two periods + 2 ms)
    long on = -1; for (size_t i = 0; i < a.out.size(); i++) if (std::fabs(a.out[i]) > 0.01) { on = (long)i; break; }
    const double onMs = 1000.0 * (on - 0.2 * sr) / sr;
    CHECK(on > 0 && onMs >= latLive - 1 && onMs < latLive + 2 * 1000 / 220.0 + 12, "wet onset %.1f ms after the input (reported %.1f ms)", onMs, latLive);
    // a live microphone: a low voice, a quiet one and both at once play as loud as a high loud one; notes play beside it
    for (double hz : {90.0, 120.0, 220.0}) for (double amp : {0.3, 0.01}) for (bool notes : {false, true}) {
        auto I = makeCortex(sr, "{\"ma\":\"proxima-beam\",\"src\":\"Audio\",\"room\":0}"); const auto x = tone(sr, 1.5, hz, notes ? 0 : amp);
        std::vector<float> L(128), R(128); double e = 0; long m = 0;
        if (notes) I->noteOn(0, 60, 0.8);
        for (size_t t = 0; t + 128 <= x.size(); t += 128) { I->inputLive(true); I->input(&x[t], 128); I->process(L.data(), R.data(), 128); if (notes ? t < sr / 8 : t > sr / 2 && t < sr) for (float v : L) { e += v * v; m++; } }
        const double db = 10 * std::log10(e / m + 1e-12);
        CHECK(db > -32 && db < -5, "live microphone, %.0f Hz at %.2f%s: %.1f dB out", hz, amp, notes ? " (silent), a note" : "", db);
    }
    // Studio: 40 ms more, same pitch
    AudRun st = runAudio("{\"ma\":\"proxima-beam\",\"src\":\"Audio\",\"lat\":\"Studio\"}", sr, in, 1.5);
    const double latSt = 1000.0 * st.lat / sr;
    CHECK(std::fabs(latSt - latLive - 40) < 0.1, "Studio delay %.2f ms (Live %.2f + 40)", latSt, latLive);
    CHECK(std::fabs(1200 * std::log2(median(st.f0) / 220)) < 10, "Studio follows the pitch: %.1f Hz", median(st.f0));
    // Low notes: a 110 Hz note has no pitch with Low notes off (Live), and is followed with it on
    auto lo = tone(sr, 1.2, 110);
    AudRun l0 = runAudio("{\"ma\":\"psy-bass\",\"src\":\"Audio\",\"low\":\"Off\"}", sr, lo), l1 = runAudio("{\"ma\":\"psy-bass\",\"src\":\"Audio\",\"low\":\"On\"}", sr, lo);
    const double m0 = median(l0.f0), m1 = median(l1.f0);
    CHECK(std::fabs(1200 * std::log2(std::max(m1, 1.0) / 110)) < 10, "Low notes On follows 110 Hz (%.1f Hz)", m1);
    CHECK(m0 == 0 || std::fabs(1200 * std::log2(m0 / 110)) > 600, "Low notes Off does not follow 110 Hz (%.1f Hz)", m0);
    // 44.1 kHz and an octave down
    auto in44 = tone(44100, 1.2, 330);
    AudRun c = runAudio("{\"ma\":\"proxima-beam\",\"src\":\"Audio\",\"oct\":-1}", 44100, in44);
    CHECK(std::fabs(1200 * std::log2(median(c.f0) / 165)) < 10, "44.1 kHz, Octave -1: %.1f Hz for 330 Hz in", median(c.f0));
    // MIDI notes do nothing in audio mode; silence in = silence out
    AudRun z = runAudio("{\"ma\":\"proxima-beam\",\"src\":\"Audio\"}", sr, std::vector<float>((size_t)sr, 0.f));
    double zp = 0; for (float v : z.out) zp = std::max(zp, (double)std::fabs(v));
    CHECK(zp < 1e-4, "silence in: %.2e out", zp);
    std::printf("ok   audio in: 220 Hz -> %.1f Hz, peak %.3f, Live %.2f ms (onset %.1f ms), Studio %.2f ms, Low notes off/on %.1f / %.1f Hz, 44.1k oct -1 %.1f Hz\n",
                fm, pk, latLive, onMs, latSt, m0, m1, median(c.f0));
    // CPU: audio in, Live, GRU 128, 10 s
    auto big = tone(sr, 10, 196);
    const auto t0 = std::chrono::steady_clock::now();
    runAudio("{\"ma\":\"proxima-beam\",\"src\":\"Audio\"}", sr, big);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("cpu  audio in (Live, GRU 128): %.2f %% of one core\n", 10.0 * secs);
    CHECK(10.0 * secs < 6.0, "audio in costs %.2f %% of a core (budget 3 %% on Apple Silicon; 6 here)", 10.0 * secs);
}

static void checkRefusals() {
    std::vector<uint8_t> b; std::string e;
    readFileBytes(refsDir + "/../models/psy-bass.cortex", b);
    if (b.size() > 2000) { b[b.size() - 1000] ^= 0x40; auto m = parseModel(b.data(), b.size(), e); CHECK(!m && e.find("CRC") != std::string::npos, "a damaged file was not refused (%s)", e.c_str()); }
    // an arch this engine does not play (the header's arch renamed; the CRC covers only the blob)
    std::vector<uint8_t> v2;
    if (readFileBytes(refsDir + "/../models/v2/proxima-beam.cortex", v2)) {
        std::string h((const char*)v2.data(), std::min<size_t>(v2.size(), 4096)); const size_t at = h.find("ddsp-gru128-v2");
        if (at != std::string::npos) std::memcpy(&v2[at], "ddsp-gru128-v9", 14);
        auto m = parseModel(v2.data(), v2.size(), e); CHECK(!m && e.find("arch") != std::string::npos, "an unknown arch was not refused (%s)", e.c_str());
    }
    std::printf("ok   refusals (damaged file, unknown arch)\n");
}

// CPU per voice: 8 voices held for 10 s at 48 kHz, 128-sample blocks; and the parts on their own
static void cpu(const char* ma, double budgetPct, const char* extra = "") {
    const double sr = 48000, secs = 10; const int blk = 128;
    std::string js = std::string("{\"ma\":\"") + ma + "\",\"voices\":8" + extra + "}";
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
    std::printf("cpu  %-20s%s kernel %s: %.2f %% of one core per voice (8 voices, 48 kHz); parts per voice: decoder %.2f %%, harmonics %.2f %%, noise %.2f %%\n",
                ma, *extra ? " + body, room 100" : "", kernelName(), per, 100 * dec, 100 * hb, 100 * nz);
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
    // task CX-E3: v2 models and performers
    checkRefV2("proxima-beam", "proxima-beam-v2"); checkRefV2("proxima-beam-light", "proxima-beam-v2-light");
    checkRefV2("psy-bass", "psy-bass-v2"); checkRefV2("strings", "");
    checkPerf("proxima-beam", "proxima-beam.perf"); checkPerf("psy-bass", "psy-bass.perf");
    for (const char* n : {"strings", "brass", "flute", "reed", "voice"}) checkPerf(n, "");
    checkTracker();
    checkRefusals();
    checkInstrument();
    checkV2Instrument();
    for (const char* n : {"proxima-beam", "proxima-beam-light", "psy-bass", "strings"}) checkRoomRef(n);
    checkBodyRoom();
    checkAudioIn();
    cpu("proxima-beam", 4.0);
    cpu("proxima-beam-light", 4.0);
    cpu("proxima-beam-v2", 4.0);
    cpu("proxima-beam-v2-light", 4.0);
    cpu("proxima-beam-v2", 4.0, ",\"body\":100,\"btype\":\"Plate\",\"room\":100");   // task CX-E4
    std::printf("cortex_check: %s\n", fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
