// Filament ('fila'), task PHY2: a digital waveguide string and tube, an instrument (and an effect: audio in as the exciter),
// built only in 421Thalamus. Contract: docs/physical-devices.md sections 0 and 3. Exact DSP: docs/physical-dsp.md section 3
// (task PHY1, tools/phy-lab/waveguide.py; it wins over the contract). Shared parts: phy_kit.h (Part 3 added with this file).
//
// String and Stiff string: two delay lines meet at the excitation point (Strike): a neck side of nn and a bridge side of nb
// samples (nb + nn = Dint). The bridge reflection is the loop low pass (Brightness), the loss g (Sustain as T60 at the note),
// for Stiff string 32 first-order all-pass stages with one coefficient a (dispersion: f_n = n f0 sqrt(1 + B n^2)), and the
// tuning all-pass (eta): the loop is exactly in tune at f0. Exciters: Pluck (3 ms filtered noise), Mallet, Bow (the STK bow
// table at the junction), Audio (the track's input), Breath (on a string: the breath envelope as turbulent noise; a decision
// of this lane, the lab has no string Breath). Tension mod: the bridge line is read shorter with the smoothed output power.
// Sympathetic strings: up to 6 plain loops (T60 8 s) fed by the bridge output, summed into it (not fed back). Pick-ups: two
// combs z[n] - z[n - D] at Pick -/+ Width. Sitar bridge also bends one side of the bridge reflection (jawari).
// Tube (reed) and Tube (jet): one delay loop with the reed table or a saturating jet, driven by the breath envelope.
// Then (both): the Resonator body (parallel RBJ band passes), the DC blocker (one-pole high pass 0.0005), the kit's soft
// limiter at 0.9.
// The dispersion coefficient a: physical-dsp.md fits it at each note-on (golden-section over 30 partials); that is too slow
// for the audio thread, so (as physical-dsp.md allows) a table of a over (Stiffness, f0/fs, loop low pass c) is made once,
// off the audio thread, by the same fit, and read by interpolation. Dint and eta are always exact at the played pitch.
// Voices 1..8: the oldest fades in 3 ms when too many sound; plucked and struck strings ring on after note off (as rmat),
// the bow lifts, a tube's breath releases in 50 ms. Glide, Tune, Fine, the pitch wheel: the loop is re-tuned every 32
// samples. Effect mode: one voice at Key note (ksrc 'Song key' and 'MIDI track': NB needs, Key note until then), the input
// excites it (a tube: the input is the breath), Mix against the dry input.
// Display report (drRead, 64 numbers): [0] model index, [1] note Hz (newest voice), [2] Strike, [3] pick-up L, [4] pick-up R
// (positions 0..1 along the string after Length folding), [5] voices sounding, [6] sympathetic strings in use, [7] Tension
// mod pitch shift now (cents), [8..13] sympathetic string levels (dB, -200 when silent), [14] output level (dB), [15] 0,
// [16..47] the string's (or bore's) displacement at 32 points from the nut (0) to the bridge (1), newest voice, [48..63] 0.
// Real-time rules: the delay memory is made in prepare() (not the audio thread); fixed arrays otherwise; no allocation, lock
// or file access in renderSpan().
#include <cstring>
#include <mutex>
#include <vector>
#include "../dsp/al_biquad.h"
#include "instrument.h"
#include "phy_kit.h"

namespace al {
namespace inst {
namespace {

using namespace al::phy;
constexpr int kV = 8;        // voices
constexpr int kBlk = 32;     // control block (glide, bend, voice end)
constexpr int kMd = 32;      // dispersion stages (physical-dsp.md 3: M = 32)
constexpr int kSy = 6;       // sympathetic strings
constexpr int kDrN = 64;
constexpr int kLines = 3 + kSy;   // bridge, neck, pick-up history, 6 sympathetic loops
enum Model { MString, MStiff, MReed, MJet, kModels };
static const char* const kModelNames[kModels] = {"String", "Stiff string", "Tube (reed)", "Tube (jet)"};
enum Exc { EMallet, EPluck, EBow, EBreath, EAudio, kExcs };
static const char* const kExcNames[kExcs] = {"Mallet", "Pluck", "Bow", "Breath", "Audio"};
static const char* const kSysNames[4] = {"Octaves", "Fifths", "Chord", "Song key"};
static const char* const kBodyNames[5] = {"None", "Guitar", "Violin", "Sitar bridge", "Box"};
struct BodyPart { double f, q, g; };
static const BodyPart kBodies[5][5] = {
    {},
    {{98, 8, 0.8}, {205, 10, 0.7}, {410, 12, 0.5}, {1100, 14, 0.3}},
    {{280, 14, 0.7}, {450, 12, 0.6}, {530, 14, 0.5}, {700, 16, 0.4}, {1500, 18, 0.25}},
    {{160, 9, 0.5}, {330, 12, 0.5}, {760, 16, 0.4}, {1800, 20, 0.3}},
    {{180, 8, 0.8}, {330, 9, 0.6}, {570, 10, 0.5}}};
static const int kBodyN[5] = {0, 4, 5, 4, 3};

// ---- the stiff string's loop design (physical-dsp.md 3, "Stiff string") ----
inline double stiffB(double stiffPct) { return 0.003 * (stiffPct / 100) * (stiffPct / 100); }
inline double loopC(double brightPct) { return 0.85 * (1 - brightPct / 100); }
// the loop's total phase at w (radians, as a positive delay x w) without the integer part
inline double loopPhase(double w, double eta, double c, double a, int M) { return -ap1Phase(eta, w) - lp1Phase(c, w) - (M ? M * ap1Phase(a, w) : 0.0); }
inline double loopGroup(double w, double eta, double c, double a, int M) { return ap1Group(eta, w) + lp1Group(c, w) + (M ? M * ap1Group(a, w) : 0.0); }
// the loop resonance n: w (Dint + tau) = 2 pi n, by Newton from a guess (the phase rises with w: the group delay is > 0)
double resonance(int n, double guess, int Dint, double eta, double c, double a, int M) {
    double w = std::min(guess, 0.999 * kPi);
    for (int it = 0; it < 30; it++) {
        const double f = w * Dint + loopPhase(w, eta, c, a, M) - 2 * kPi * n, d = Dint + loopGroup(w, eta, c, a, M);
        double nw = w - f / std::max(d, 1e-3);
        nw = clampd(nw, 0.5 * w, std::min(1.5 * w, 0.9999 * kPi));
        if (std::fabs(nw - w) < 1e-13) { w = nw; break; }
        w = nw;
    }
    return w;
}
struct LoopTune { int Dint; double eta; };
inline LoopTune tuneLoop(double w0, double c, double a, int M) {
    const double Dreq = 2 * kPi / w0 - lp1Delay(c, w0) - (M ? M * ap1Delay(a, w0) : 0.0);
    const int Di = (int)std::floor(Dreq - 0.5);
    return {Di, ap1ForDelay(Dreq - Di, w0)};
}
// the sum of squared cent errors of partials 2..nmax against Fletcher's (the lab's err())
double stiffErr(double a, double w0, double c, double B) {
    const LoopTune t = tuneLoop(w0, c, a, kMd);
    const int nmax = (int)std::min(30.0, 0.8 * kPi / w0);
    double e = 0, w = w0;
    for (int n = 2; n <= nmax; n++) {
        const double tgt = w0 * n * std::sqrt(1 + B * n * n);
        w = resonance(n, std::min(tgt, 0.999 * kPi), t.Dint, t.eta, c, a, kMd);
        const double ce = 1200 * std::log2(w / tgt); e += ce * ce;
    }
    return e;
}
// golden-section search of a in (-0.98, -0.001), to 1e-4 (the lab: a bounded 1-D minimisation)
double fitA(double w0, double c, double B) {
    const double gr = 0.6180339887498949;
    double lo = -0.98, hi = -0.001, x1 = hi - gr * (hi - lo), x2 = lo + gr * (hi - lo);
    double f1 = stiffErr(x1, w0, c, B), f2 = stiffErr(x2, w0, c, B);
    while (hi - lo > 1e-4) {
        if (f1 < f2) { hi = x2; x2 = x1; f2 = f1; x1 = hi - gr * (hi - lo); f1 = stiffErr(x1, w0, c, B); }
        else { lo = x1; x1 = x2; f1 = f2; x2 = lo + gr * (hi - lo); f2 = stiffErr(x2, w0, c, B); }
    }
    return 0.5 * (lo + hi);
}
// the table: Stiffness 0, 10 .. 100 %, f0/fs from 20/48000 up to 0.2 in half octaves, c = 0 .. 0.85 in 5 steps
constexpr int kTS = 11, kTF = 19, kTC = 5;
constexpr double kTF0 = 20.0 / 48000.0;
struct ATab { float a[kTS][kTF][kTC]; };
const ATab& aTable() {
    static ATab T; static std::once_flag once;
    std::call_once(once, [] {
        for (int i = 0; i < kTS; i++) for (int j = 0; j < kTF; j++) for (int k = 0; k < kTC; k++) {
            const double fn = std::min(0.2, kTF0 * std::pow(2.0, 0.5 * j));
            T.a[i][j][k] = (float)fitA(2 * kPi * fn, 0.85 * k / (kTC - 1), stiffB(10.0 * i));
        }
    });
    return T;
}
double aLookup(double stiffPct, double fn, double c) {
    const ATab& T = aTable();
    const double si = clampd(stiffPct / 10, 0, kTS - 1.0001), fj = clampd(2 * std::log2(std::max(fn, kTF0) / kTF0), 0, kTF - 1.0001), ck = clampd(c / 0.85 * (kTC - 1), 0, kTC - 1.0001);
    const int i = (int)si, j = (int)fj, k = (int)ck; const double u = si - i, v = fj - j, x = ck - k;
    double r = 0;
    for (int di = 0; di < 2; di++) for (int dj = 0; dj < 2; dj++) for (int dk = 0; dk < 2; dk++)
        r += (di ? u : 1 - u) * (dj ? v : 1 - v) * (dk ? x : 1 - x) * T.a[i + di][j + dj][k + dk];
    return r;
}

struct Sym {
    int D = 0; double eta = 0, g = 0, lp = 0, ax = 0, ay = 0, lvl = 0;
};
struct Voice {
    bool on = false, held = false; int note = 60; long long born = 0;
    KeyPath kp{}; double vel = 1, f0 = 261.6, fGo = 261.6, fNow = 261.6;
    int fade = 0, fadeN = 1;
    // string design
    int Dint = 100, nb = 50, nn = 50, Dl = 1, Dr = 1, M = 0; double c = 0, g = 0, eta = 0, a = 0;
    // tube design
    int tDi = 10; double tFr = 0, rend = 0.99;
    // state
    double lpz = 0, apx = 0, apy = 0, dx[kMd], dy[kMd], en = 0, shiftC = 0;
    double bAtt = 0, bRel = 1;
    unsigned w = 0;            // the voice's write position (all its lines share it)
    int nsy = 0; Sym sy[kSy];
    double blkPeak = 0, pkDec = 0.5;
    Mallet mal; PluckBurst plk;
};

class Filament : public Instrument {
public:
    Filament() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;
        std::memset(drV_, 0, sizeof drV_);
        aTable();
    }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"loss", "Sustain", "s", 0.05, 60, 4}, {"bright", "Brightness", "%", 0, 100, 60}, {"stiff", "Stiffness", "%", 0, 100, 0},
            {"len", "Length", "x", 0.25, 4, 1}, {"nonlin", "Tension mod", "%", 0, 100, 0}, {"symp", "Sympathetic", "dB", -90, 0, -90},
            {"hard", "Hardness", "%", 0, 100, 50}, {"bpres", "Pressure", "%", 0, 100, 50}, {"bspd", "Speed", "%", 0, 100, 50},
            {"noise", "Noise", "dB", -90, 0, -90}, {"strike", "Strike", "%", 0, 100, 23}, {"pick", "Pick-up", "%", 0, 100, 20},
            {"pwid", "Width", "%", 0, 100, 50}, {"voices", "Voices", "", 1, 8, 4}, {"glide", "Glide", "ms", 0, 2000, 0},
            {"tune", "Tune", "st", -36, 36, 0}, {"fine", "Fine", "ct", -100, 100, 0}, {"knote", "Key note", "", 0, 127, 60},
            {"mix", "Mix", "%", 0, 100, 100}, {"lv", "Level", "dB", -24, 12, 0}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "body") { for (int i = 0; i < kModels; i++) if (v == kModelNames[i]) modelA_ = i; }
        else if (key == "exc") { for (int i = 0; i < kExcs; i++) if (v == kExcNames[i]) excA_ = i; }
        else if (key == "syset") { for (int i = 0; i < 4; i++) if (v == kSysNames[i]) sysA_ = i; }
        else if (key == "bodyr") { for (int i = 0; i < 5; i++) if (v == kBodyNames[i]) bodyA_ = i; }
        else if (key == "len") { if (v == "Real") set("len", 1); else { char* e = nullptr; const double x = std::strtod(v.c_str(), &e); if (e && e != v.c_str()) set("len", x); } }
        else if (key == "mode") effA_ = v == "Effect";
        else if (key == "ksrc") ksrcA_ = v == "Song key" ? 1 : v == "MIDI track" ? 2 : 0;
        else if (key == "knote") { const int n = noteOfName(v.c_str()); if (n >= 0) set("knote", n); }
        dirty_ = true;
    }
    void setExtra(const std::string& key, double v) override {
        const int i = std::isfinite(v) ? (int)std::floor(v) : 0;
        if (key == "body") modelA_ = (int)clampd(i, 0, kModels - 1);
        else if (key == "exc") excA_ = (int)clampd(i, 0, kExcs - 1);
        else if (key == "syset") sysA_ = (int)clampd(i, 0, 3);
        else if (key == "bodyr") bodyA_ = (int)clampd(i, 0, 4);
        else if (key == "mode") effA_ = i == 1;
        else if (key == "ksrc") ksrcA_ = (int)clampd(i, 0, 2);
        else if (key == "kroot") krootA_ = i >= 0 && i < 12 ? i : -1;   // the song's key, written by the scene (bodyKey, native/model/scene.h)
        else if (key == "kmin") kminA_ = i == 1;
        dirty_ = true;
    }
    void changed(const std::string&) override { dirty_ = true; }
    void settle() override { dirty_ = true; }
    void prepare(double sampleRate) override {
        // the delay memory: every line of a voice holds one period of the lowest note (16 Hz) plus room; made here, never
        // on the audio thread
        int need = (int)(sampleRate / 16.0) + 64, n = 1024; while (n < need) n <<= 1;
        if ((int)mem_.size() < n * kLines * kV) mem_.assign((size_t)n * kLines * kV, 0.0);
        mask_ = (unsigned)n - 1; lineN_ = n;
        Instrument::prepare(sampleRate);
    }
    bool wantsInput() const override { return effA_ || excA_ == EAudio; }
    void input(const float* x, int n) override { for (int i = 0; i < n; i++) { inBuf_[inW_ & (kIn - 1)] = x[i]; inW_++; } }
    void inputEnd() override { inR_ = inW_; }
    void wake() override { std::memset(bz_, 0, sizeof bz_); dcL_ = dcR_ = 0; }
    int drRead(float* o, uint32_t& seq) const override {
        if (drSeq_ == 0) return 0;
        seq = drSeq_; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN;
    }
    // test hooks (phy_check)
    double probe(int what, int v) const {
        const Voice& x = v_[v];
        switch (what) {
            case 0: return x.Dint; case 1: return x.eta; case 2: return x.c; case 3: return x.g; case 4: return x.a; case 5: return x.M;
            case 6: return x.nb; case 7: return x.nn; case 8: return x.nsy; case 9: return prePeak_; case 10: return x.on;
            case 11: return x.tDi + x.tFr;
        }
        return 0;
    }
    // the loop's resonance n of voice v (Hz), from its actual design
    double probeRes(int v, int n) const {
        const Voice& x = v_[v]; const double w0 = 2 * kPi * x.fNow / sr_;
        return resonance(n, n * w0, x.Dint, x.eta, x.c, x.a, x.M) * sr_ / (2 * kPi);
    }

protected:
    void reset() override {
        for (Voice& v : v_) { v = Voice(); clearLines(v); }
        std::memset(bz_, 0, sizeof bz_); dcL_ = dcR_ = 0; rng_.seed(0xF11A0421ull); count_ = 0; blk_ = 0; dirty_ = true;
        inW_ = inR_ = 0; effHeld_ = -1; prePeak_ = 0; pitchModReset(); pm_ = pmUsed_ = 1;
    }
    void onNoteOn(int pitch, double vel) override {
        update();
        if (eff_) { effNote(pitch); return; }
        const int poly = (int)std::lround(clampd(p("voices"), 1, 8));
        int live = 0; Voice* slot = nullptr; double from = -1; long long nbn = -1;
        for (Voice& v : v_) if (v.on && v.fade == 0) live++;
        for (Voice& v : v_) if (v.on && v.born > nbn) { nbn = v.born; from = v.fNow; }
        if (live >= poly) {
            Voice* old = nullptr;
            for (Voice& v : v_) if (v.on && v.fade == 0 && (!old || v.born < old->born)) old = &v;
            if (old) old->fade = old->fadeN = std::max(1, (int)(0.003 * sr_));
        }
        for (Voice& v : v_) if (!v.on) { slot = &v; break; }
        if (!slot) for (Voice& v : v_) if (!slot || (v.fade > 0 && (slot->fade == 0 || v.fade < slot->fade))) slot = &v;
        start(*slot, pitch, vel, from);
    }
    void onNoteOff(int pitch) override {
        for (Voice& v : v_) if (v.on && v.held && v.note == pitch) v.held = false;
        if (eff_ && pitch == effHeld_) effHeld_ = -1;
    }
    void onAllOff() override { for (Voice& v : v_) if (v.on) { v.held = false; v.fade = v.fadeN = std::max(1, (int)(0.003 * sr_)); } }

    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n; i++) {
            if (blk_ == 0) blockStart();
            double inx = 0;
            if (wantsInput() && inR_ < inW_) { inx = inBuf_[inR_ & (kIn - 1)]; inR_++; }
            double oL = 0, oR = 0;
            for (Voice& v : v_) if (v.on) tickVoice(v, inx, oL, oR);
            // the Resonator body: out = x + sum 2 g BP(x), then the DC blocker (one-pole high pass 0.0005)
            if (body_ > 0) {
                double aL = oL, aR = oR;
                for (int k = 0; k < kBodyN[body_]; k++) { aL += bg_[k] * bpTick(k, 0, oL); aR += bg_[k] * bpTick(k, 1, oR); }
                oL = aL; oR = aR;
            }
            dcL_ += 0.0005 * (oL - dcL_); dcR_ += 0.0005 * (oR - dcR_);
            double yl = oL - dcL_, yr = oR - dcR_;
            prePeak_ = std::max(prePeak_, std::max(std::fabs(yl), std::fabs(yr)));
            if (!std::isfinite(yl) || !std::isfinite(yr)) { emergency(); yl = yr = 0; }
            outLvl_ = std::max(outLvl_, std::fabs(yl));
            yl *= lvG_; yr *= lvG_;   // Level, ahead of the limiter: chords of loud presets stay clean
            if (eff_) { yl = inx + mix_ * (yl - inx); yr = inx + mix_ * (yr - inx); }
            L[i] = (float)softLimit(yl, 0.9, 1.0); R[i] = (float)softLimit(yr, 0.9, 1.0);   // never above full scale (NB, 9 Dec)
            count_++;
            if (++blk_ == kBlk) { blk_ = 0; blockEnd(); }
        }
    }

private:
    static constexpr int kIn = 8192;
    // settings (A: as set; the rest: read at a block start)
    int modelA_ = MString, excA_ = EPluck, sysA_ = 1, bodyA_ = 0, ksrcA_ = 0, krootA_ = -1; bool effA_ = false, kminA_ = false, dirty_ = true;
    int model_ = MString, exc_ = EPluck, sys_ = 1, body_ = 0, kroot_ = -1; bool eff_ = false, kmin_ = false;
    double loss_ = 4, bright_ = 60, stiff_ = 0, len_ = 1, nonlin_ = 0, symp_ = -90, hard_ = 50, bpres_ = 50, bspd_ = 50, noise_ = -90;
    double strike_ = 23, pick_ = 20, pwid_ = 50, glideMs_ = 0, tune_ = 0, fine_ = 0, mix_ = 1; int knote_ = 60;
    // memory
    std::vector<double> mem_; unsigned mask_ = 1023; int lineN_ = 1024;
    Voice v_[kV];
    double bb0_[5], bb2_[5], ba1_[5], ba2_[5], bg_[5], bz_[5][2][2];
    double sg_ = 0, ng_ = 0, ea_ = 0;
    double lvG_ = 1;
    double dcL_ = 0, dcR_ = 0, prePeak_ = 0, outLvl_ = 0;
    Rng rng_; long long count_ = 0; int blk_ = 0;
    float inBuf_[kIn]; long long inW_ = 0, inR_ = 0; int effHeld_ = -1;
    double pm_ = 1, pmUsed_ = 1;
    float drV_[kDrN]; uint32_t drSeq_ = 0; int drBlk_ = 0;

    double* line(const Voice& v, int k) { return &mem_[((size_t)(&v - v_) * kLines + k) * lineN_]; }
    void clearLines(Voice& v) { if (!mem_.empty()) std::memset(line(v, 0), 0, sizeof(double) * lineN_ * kLines); v.w = 0; }
    // at note-on: only the part of each line the voice reads before it writes (w starts at 0: the top 'need' entries)
    void clearTail(Voice& v) {
        int need = (tube() ? v.tDi : v.Dint) * 5 / 4 + 16;   // room for the pitch wheel (2 semitones) and Tension mod
        for (int k = 0; k < v.nsy; k++) need = std::max(need, v.sy[k].D + 8);
        need = std::min(need, lineN_);
        for (int k = 0; k < kLines; k++) std::memset(line(v, k) + (lineN_ - need), 0, sizeof(double) * need);
        v.w = 0;
    }
    void readAll() {
        model_ = modelA_; exc_ = excA_; sys_ = sysA_; body_ = bodyA_; eff_ = effA_; kroot_ = krootA_; kmin_ = kminA_;
        loss_ = p("loss"); bright_ = p("bright"); stiff_ = p("stiff"); len_ = p("len"); nonlin_ = p("nonlin"); symp_ = p("symp");
        hard_ = p("hard"); bpres_ = p("bpres"); bspd_ = p("bspd"); noise_ = p("noise"); strike_ = p("strike"); pick_ = p("pick");
        pwid_ = p("pwid"); sg_ = dbToGain(symp_); ng_ = noise_ > -89 ? dbToGain(noise_) : 0.0; ea_ = 1 - std::exp(-1 / (0.03 * sr_)); glideMs_ = p("glide"); tune_ = p("tune"); fine_ = p("fine"); mix_ = p("mix") / 100; lvG_ = dbToGain(p("lv")); knote_ = (int)std::lround(p("knote"));
        for (int k = 0; k < kBodyN[body_]; k++) {   // RBJ band pass, peak gain 1
            const BodyPart& b = kBodies[body_][k]; const auto q = al::dsp::Biquad::bandpass(std::min(b.f, 0.45 * sr_), b.q, sr_);
            bb0_[k] = q.b0; bb2_[k] = q.b2; ba1_[k] = q.a1; ba2_[k] = q.a2; bg_[k] = 2 * b.g;
        }
    }
    inline double bpTick(int k, int ch, double x) {   // transposed direct form II
        double* z = bz_[k][ch]; const double y = bb0_[k] * x + z[0];
        z[0] = -ba1_[k] * y + z[1]; z[1] = bb2_[k] * x - ba2_[k] * y; return y;
    }
    bool tube() const { return model_ == MReed || model_ == MJet; }
    double noteHz(int note) const { return 440.0 * std::pow(2.0, (note - 69 + tune_ + fine_ / 100) / 12.0); }
    // the loop's design at the voice's frequency now; keeps the states (glide, bend, a knob that moves while it rings)
    void design(Voice& v) {
        const double f = clampd(v.fNow * pm_, 16.0, sr_ / 8);
        const double w0 = 2 * kPi * f / sr_;
        if (tube()) {
            const double D = model_ == MReed ? sr_ / f / 2 - 1.5 + 1.1 : sr_ / f - 1.5 + 1.15;
            v.tDi = std::max(1, (int)std::floor(D)); v.tFr = D - v.tDi; if (v.tDi > lineN_ - 4) v.tDi = lineN_ - 4;
            v.pkDec = std::pow(0.1, (double)kBlk / (2.0 * v.tDi + kBlk));
            v.c = 0.6 * (1 - bright_ / 100) + 0.05; v.rend = std::min(0.995, std::pow(10.0, -3.0 / (loss_ * f * 2)));
            return;
        }
        v.c = loopC(bright_);
        v.M = (model_ == MStiff && stiff_ > 0) ? kMd : 0;
        v.a = v.M ? aLookup(stiff_, f / sr_, v.c) : 0;
        const LoopTune t = tuneLoop(w0, v.c, v.a, v.M);
        v.Dint = std::max(4, std::min(t.Dint, lineN_ - 64)); v.eta = t.eta;
        v.g = std::min(1.0, std::pow(10.0, -3.0 / (loss_ * f)) / lp1Mag(v.c, w0));
        v.pkDec = std::pow(0.1, (double)kBlk / (v.Dint + kBlk));
        const double s = clampd(fold01(strike_ / 100 * len_), 0.02, 0.98);
        v.nb = std::max(2, (int)std::lround(v.Dint * (1 - s))); v.nn = std::max(2, v.Dint - v.nb);
        const double wd = 0.4 * pwid_ / 100, pk = pick_ / 100;
        v.Dl = std::max(1, (int)std::lround(clampd(fold01(std::max(pk - wd / 2, 0.0) * len_), 0.02, 0.98) * v.Dint));
        v.Dr = std::max(1, (int)std::lround(clampd(fold01(std::max(pk + wd / 2, 0.0) * len_), 0.02, 0.98) * v.Dint));
    }
    void designSym(Voice& v) {
        v.nsy = 0;
        if (tube() || symp_ <= -89) return;
        const double f0 = v.f0; double fr[kSy];
        switch (sys_) {
            case 0: { const double x[kSy] = {2, 0.5, 4, 0.25, 8, 1.0007}; for (int k = 0; k < kSy; k++) fr[k] = f0 * x[k]; break; }
            case 1: { const double x[kSy] = {1.5, 3, 0.75, 2, 4.5, 6}; for (int k = 0; k < kSy; k++) fr[k] = f0 * x[k]; break; }
            case 2: { const double x[kSy] = {1.25, 1.5, 2, 2.5, 3, 4}; for (int k = 0; k < kSy; k++) fr[k] = f0 * x[k]; break; }
            default: {   // Song key: the chord on the key's root, from the played note up; without a key the note itself, major
                const double r = kroot_ >= 0 ? 440 * std::pow(2.0, (kroot_ - 9) / 12.0) : f0;
                const double b[3] = {r, r * std::pow(2.0, (kroot_ >= 0 && kmin_ ? 3 : 4) / 12.0), r * std::pow(2.0, 7 / 12.0)};
                for (int k = 0; k < 3; k++) { fr[k] = b[k] * std::pow(2.0, std::ceil(std::log2(f0 / b[k]))); fr[k + 3] = 2 * fr[k]; }
            }
        }
        const double c = 0.2;
        for (int k = 0; k < kSy; k++) {
            const double f = fr[k];
            if (!(f > 0 && f < 0.4 * sr_)) continue;
            const double w0 = 2 * kPi * f / sr_, req = sr_ / f - lp1Delay(c, w0);
            const int D = (int)std::floor(req - 0.5);
            if (D < 2 || D > lineN_ - 4) continue;
            Sym& s = v.sy[v.nsy++];
            s.D = D; s.eta = ap1ForDelay(req - D, w0); s.g = std::min(1.0, std::pow(10.0, -3.0 / (8.0 * f)) / lp1Mag(c, w0));
            s.lp = s.ax = s.ay = 0; s.lvl = 0;
        }
    }
    void start(Voice& v, int note, double vel, double from) {
        v.on = true; v.held = true; v.note = note; v.vel = vel; v.born = count_; v.fade = 0;
        v.f0 = noteHz(note); v.fGo = v.f0; v.fNow = (glideMs_ > 0 && from > 0) ? from : v.f0;
        v.lpz = v.apx = v.apy = v.en = 0; std::memset(v.dx, 0, sizeof v.dx); std::memset(v.dy, 0, sizeof v.dy);
        v.bAtt = 0; v.bRel = 1; v.blkPeak = 1;
        design(v); designSym(v);
        if (v.fNow != v.f0 || eff_) clearLines(v); else clearTail(v);   // a glide or the effect's retunes: the whole lines
        v.mal.k = v.mal.W = 0; v.plk.n = v.plk.k = 0;
        if (!tube() && !eff_) {
            if (exc_ == EMallet) v.mal.start(hard_, vel, sr_);
            else if (exc_ == EPluck) v.plk.start(hard_, vel, sr_, rng_);
        }
    }
    void effNote(int pitch) {
        effHeld_ = pitch; Voice& v = v_[0];
        if (!v.on) { start(v, pitch, 1, -1); return; }
        v.note = pitch; v.f0 = v.fGo = noteHz(pitch); if (glideMs_ <= 0) { v.fNow = v.f0; design(v); }
        designSym(v);   // the strings that ring along belong to the new note
    }
    void update() {
        if (!dirty_) return;
        dirty_ = false;
        const int oModel = model_, oSys = sys_, oBody = body_, oRoot = kroot_; const bool oEff = eff_, oMin = kmin_; const double oSymp = symp_;
        readAll();
        for (Voice& v : v_) if (v.on) {
            if (model_ != oModel) { v.on = false; continue; }   // another body: the ringing voice stops (its lines mean something else)
            design(v);
            if (sys_ != oSys || (oSymp <= -89) != (symp_ <= -89) || (sys_ == 3 && (kroot_ != oRoot || kmin_ != oMin))) designSym(v);
        }
        if (eff_ != oEff) for (Voice& v : v_) v.on = false;
        if (body_ != oBody) std::memset(bz_, 0, sizeof bz_);
    }
    void blockStart() {
        update();
        if (eff_ && !v_[0].on) { start(v_[0], knote_, 1, -1); }
        pm_ = pitchMod(sr_ / kBlk);
        const KeyGlide* kg = keyGlide();
        const double gk = glideMs_ > 0 ? 1 - std::exp(-kBlk / (glideMs_ * 1e-3 * sr_ / 3)) : 1;
        for (Voice& v : v_) if (v.on) {
            bool rt = pm_ != pmUsed_;
            if (kg && v.fNow != v.fGo) { kg->goHz(v.kp, v.fNow, v.fGo, gk, keySoft(kBlk / sr_)); rt = true; }
            else if (v.fNow != v.fGo) { v.fNow = std::exp(std::log(v.fNow) + gk * (std::log(v.fGo) - std::log(v.fNow))); if (std::fabs(v.fNow / v.fGo - 1) < 1e-6) v.fNow = v.fGo; rt = true; }
            if (rt) design(v);
            v.blkPeak *= v.pkDec;   // a peak that falls 20 dB per loop period (pulses leave gaps between them)
        }
        pmUsed_ = pm_;
    }
    inline double gauss() { return rng_.gauss(); }
    inline void tickVoice(Voice& v, double inx, double& oL, double& oR) {
        const unsigned w = v.w, m = mask_;
        const double fs = sr_;
        // the breath envelope (tubes, and Breath on a string): 40 ms attack, held, 50 ms release
        if (tube() || exc_ == EBreath) {
            v.bAtt = std::min(1.0, v.bAtt + 1 / (0.04 * fs));
            if (!v.held) v.bRel = std::max(0.0, v.bRel - 1 / (0.05 * fs));
        }
        double outL, outR;
        if (tube()) {
            double* T = line(v, 0);
            const double nz = std::max(ng_, 0.01);
            double br = (0.25 + 0.55 * bpres_ / 100) * v.vel * v.bAtt * v.bRel;
            if (eff_ || exc_ == EAudio) br += inx;   // the effect: the input is the breath
            const double yd = (1 - v.tFr) * T[(w - v.tDi) & m] + v.tFr * T[(w - v.tDi - 1) & m];
            v.lpz = (1 - v.c) * yd + v.c * v.lpz;
            double wv;
            if (model_ == MReed) {
                const double brn = br * (1 + nz * gauss() * 0.3), pd = -v.rend * v.lpz - brn;
                const double rt = clampd(0.7 - (0.2 + 0.3 * hard_ / 100) * pd, -1, 1);
                wv = brn + pd * rt;
            } else {
                const double drive = 1 + 3 * hard_ / 100, gl = v.rend * (0.92 + 0.6 * std::min(1.0, br / 0.5));
                const double u = gl * v.lpz + 0.08 * br * nz * gauss();
                wv = std::tanh(u * drive) / drive;
            }
            T[w & m] = softLimit(wv, 4, 8);
            outL = outR = yd;
            v.blkPeak = std::max(v.blkPeak, std::fabs(yd) + br);
        } else {
            double* B = line(v, 0); double* N = line(v, 1); double* H = line(v, 2);
            double shift = 0;
            if (nonlin_ > 0) { const double dP = 0.05 * nonlin_ / 100 * v.en / (v.en + 0.002); shift = v.nb * (1 - 1 / (1 + dP)); }
            const double rd = v.nb - 1 - shift; const int ri = (int)std::floor(rd); const double fr = rd - ri;
            const double yb = (1 - fr) * B[(w - 1 - ri) & m] + fr * B[(w - 2 - ri) & m];
            const double yn = N[(w - v.nn) & m];
            v.lpz = (1 - v.c) * yb + v.c * v.lpz;
            double t = v.g * v.lpz;
            if (body_ == 3 && t > 0.04) t = 0.04 + 0.3 * (t - 0.04);   // jawari: the curved bridge limits one side
            for (int k = 0; k < v.M; k++) { const double y = v.a * t + v.dx[k] - v.a * v.dy[k]; v.dx[k] = t; v.dy[k] = y; t = y; }
            const double ya = v.eta * t + v.apx - v.eta * v.apy; v.apx = t; v.apy = ya;
            const double bref = -ya, nref = -yn;
            double nv;
            if (eff_ || exc_ == EAudio) nv = inx;
            else if (exc_ == EBow) { const double dv = stkBowSpeed(bspd_) * (v.held ? 1 : 0) - (bref + nref); nv = dv * stkBow(dv, stkBowPress(bpres_)) * 0.25; }
            else if (exc_ == EBreath) nv = 0.05 * (0.25 + 0.55 * bpres_ / 100) * v.vel * v.bAtt * v.bRel * gauss();
            else nv = exc_ == EMallet ? v.mal.tick() : v.plk.tick();
            if (ng_ > 0 && v.held) nv += ng_ * 0.05 * gauss();
            N[w & m] = softLimit(bref + nv, 4, 8); B[w & m] = softLimit(nref + nv, 4, 8);
            v.en += ea_ * (yb * yb - v.en);
            v.shiftC = shift;
            double tot = yb;
            if (v.nsy) {
                const double x = sg_ * yb;
                for (int k = 0; k < v.nsy; k++) {
                    Sym& s = v.sy[k]; double* S = line(v, 3 + k);
                    const double y = S[(w - s.D) & m];
                    s.lp = 0.8 * y + 0.2 * s.lp;
                    const double tt = s.g * s.lp, ya2 = s.eta * tt + s.ax - s.eta * s.ay; s.ax = tt; s.ay = ya2;
                    S[w & m] = softLimit(ya2 + x, 4, 8);
                    tot += y; s.lvl = std::max(s.lvl, std::fabs(y));
                }
            }
            H[w & m] = tot;
            outL = 0.7 * (tot - H[(w - v.Dl) & m]); outR = 0.7 * (tot - H[(w - v.Dr) & m]);
            v.blkPeak = std::max(v.blkPeak, std::fabs(tot));
        }
        v.w = w + 1;
        double gn = 1;
        if (v.fade > 0) { gn = (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; return; } }
        oL += gn * outL; oR += gn * outR;
    }
    void blockEnd() {
        for (Voice& v : v_) if (v.on) {
            flush(v.lpz); flush(v.apx); flush(v.apy); flush(v.en);
            const bool exciting = (eff_ && &v == &v_[0]) || exc_ == EAudio ||
                (tube() ? v.bRel > 0 : ((v.held && (exc_ == EBow || exc_ == EBreath || noise_ > -89)) || !v.mal.done() || !v.plk.done()));
            const bool young = count_ - v.born < 2 * (tube() ? v.tDi : v.Dint) + 2 * kBlk;   // the wave has not reached the pick-up yet
            if (!exciting && !young && v.blkPeak < 1e-7) v.on = false;
        }
        if (++drBlk_ * kBlk >= sr_ / 48) report();
    }
    void report() {
        const Voice* nv = nullptr; int nOn = 0;
        for (const Voice& v : v_) if (v.on) { nOn++; if (!nv || v.born > nv->born) nv = &v; }
        for (int k = 0; k < kDrN; k++) drV_[k] = 0;
        drV_[0] = (float)model_; drV_[5] = (float)nOn;
        const double s = clampd(fold01(strike_ / 100 * len_), 0.02, 0.98), wd = 0.4 * pwid_ / 100, pk = pick_ / 100;
        drV_[2] = (float)s; drV_[3] = (float)clampd(fold01(std::max(pk - wd / 2, 0.0) * len_), 0.02, 0.98);
        drV_[4] = (float)clampd(fold01(std::max(pk + wd / 2, 0.0) * len_), 0.02, 0.98);
        drV_[14] = (float)gainToDb(outLvl_); outLvl_ = 0;
        for (int k = 0; k < 6; k++) drV_[8 + k] = -200;
        if (nv) {
            Voice& v = const_cast<Voice&>(*nv);
            drV_[1] = (float)(v.fNow * pm_); drV_[6] = (float)v.nsy;
            drV_[7] = (float)(v.shiftC > 0 ? 1200 * std::log2(v.nb / std::max(1.0, v.nb - v.shiftC)) : 0);
            for (int k = 0; k < v.nsy; k++) { drV_[8 + k] = (float)gainToDb(v.sy[k].lvl); v.sy[k].lvl = 0; }
            const unsigned m = mask_, w = v.w;
            for (int j = 0; j < 32; j++) {   // displacement from the nut (0) to the bridge (1): the two travelling waves summed
                const double x = j / 31.0; double y;
                if (tube()) { const double* T = line(v, 0); const int d = (int)(x * v.tDi); y = T[(w - 1 - d) & m]; }
                else {
                    const double* B = line(v, 0); const double* N = line(v, 1);
                    if (x <= s) { const double u = x / s; const int d1 = (int)((1 - u) * v.nn / 2), d2 = v.nn - 1 - d1; y = N[(w - 1 - d1) & m] + N[(w - 1 - d2) & m]; }
                    else { const double u = (x - s) / (1 - s); const int d1 = (int)(u * v.nb / 2), d2 = v.nb - 1 - d1; y = B[(w - 1 - d1) & m] + B[(w - 1 - d2) & m]; }
                }
                drV_[16 + j] = (float)y;
            }
        }
        drBlk_ = 0; drSeq_++;
    }
    void emergency() {
        for (Voice& v : v_) { clearLines(v); v.lpz = v.apx = v.apy = v.en = 0; std::memset(v.dx, 0, sizeof v.dx); std::memset(v.dy, 0, sizeof v.dy); for (Sym& s : v.sy) s.lp = s.ax = s.ay = 0; }
        std::memset(bz_, 0, sizeof bz_); dcL_ = dcR_ = 0;
    }
};

}  // namespace
// test hooks (phy_check)
Instrument* phy2MakeFila() { return new Filament(); }
double phy2FilaProbe(Instrument* I, int what, int v, int n) {
    auto* F = static_cast<Filament*>(I);
    if (what == 100) return F->probeRes(v, n);
    if (what == 101) return aLookup(v, n * 1e-6, 0.34);   // the table's a at Stiffness v, f0/fs = n x 1e-6, c 0.34
    if (what == 102) return fitA(2 * kPi * n * 1e-6, 0.34, stiffB(v));
    return F->probe(what, v);
}
REGISTER_AL_INSTRUMENT("fila", Filament);

}  // namespace inst
}  // namespace al
