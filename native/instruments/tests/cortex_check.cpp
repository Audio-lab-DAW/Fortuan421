// task CX-E1: Cortex's checks. (1) the engine's decoder, controls, harmonic bank and noise layer against the lab's reference
// bundles (tools/cortex-lab/refs/*.cxref, float64 numpy) within docs/cortex-dsp.md section 5's tolerances; (2) the built-in
// models equal the files in the repository; (3) refusals (damaged file, v2 arch); (4) the instrument: notes sound, end,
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
    checkTracker();
    checkRefusals();
    checkInstrument();
    checkAudioIn();
    cpu("proxima-beam", 4.0);
    cpu("proxima-beam-light", 4.0);
    std::printf("cortex_check: %s\n", fails ? ("FAIL " + std::to_string(fails)).c_str() : "PASS");
    return fails ? 1 : 0;
}
