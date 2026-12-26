// Resonant Matter ('rmat'), task PHY2: modal synthesis, an instrument (and an effect: audio in as the exciter), built only in
// 421Thalamus. Contract: docs/physical-devices.md sections 0 and 2. Exact DSP: docs/physical-dsp.md section 2 (task PHY1,
// tools/phy-lab/modal.py; it wins over the contract). Shared parts: phy_kit.h.
//
// Per voice: up to 64 two-pole resonators y = 2 r cos(th) y1 - r^2 y2 + sin(th) g x[n-1], f_k = note x Size x ratio_k^(1 + 0.5
// Inharmonic), T60_k = Decay / (1 + c (f_k/f_1)^1.5) with Mute's added loss; modes at or above 0.45 fs are dropped. Mode shapes
// at Strike and at the two pick-ups (Pick -/+ 0.2 Width) give the input and output gains; the level is normalised so Strike and
// Pick-up do not change the loudness. Exciters: Mallet, Pluck, Bow (friction against the modes' velocity at the bow point),
// Audio (the track's input). Bloom: every 32 samples power flows from each mode to the next two (weights 1 and 0.5), at most
// 40 % of a mode per block, conserved exactly; then a cap of 16 on a voice's total power. Output: DC blocker, then the kit's
// soft limiter (transparent under 0.9).
// Voices 1..8: the oldest fades in 3 ms when too many sound; a struck voice rings on after its note off (as the real object;
// Mute and aftertouch damp it), the bow lifts at note off. Glide, Tune, Fine, the pitch wheel: the mode angles follow every 32
// samples. Effect mode (mode 'Effect'): one voice at Key note (ksrc 'Fixed'; 'Song key' and 'MIDI track' fall back to Key note
// until the engine hands those over: NB needs; task KIN: 'MIDI track' plays the effect from that track's notes), excited by the input, Mix against the dry input.
// Display report (drRead, 64 numbers): [0] shape index, [1] lowest mode Hz (newest voice), [2] Decay s, [3] modes sounding,
// [4] voices sounding, [5] Bloom power moved in the last window, [6..7] 0, [8..15] Bloom flows of 8 mode groups, [16..63] the
// levels (dB) of modes 1 to 48 (loudest voice).
// Real-time rules: fixed arrays only; settings read at block starts when something changed; no allocation, lock or file access
// in renderSpan(). The shape tables (Bessel zeros for the membrane) are made once, at the first use, off the audio thread.
#include <cstring>
#include <mutex>
#include "instrument.h"
#include "phy_kit.h"

namespace al {
namespace inst {
namespace {

using namespace al::phy;
constexpr int kM = 64;       // modes
constexpr int kV = 8;        // voices
constexpr int kBlk = 32;     // control block (Bloom, glide, coefficients)
constexpr int kDrN = 64;
enum Shape { Bar, Plate, Bell, Glass, Membrane, Tube, Free, kShapes };
static const char* const kShapeNames[kShapes] = {"Bar", "Plate", "Bell", "Glass bowl", "Membrane", "Tube", "Free"};

// Bessel J_m(x) by the trapezoid rule on (1/pi) int_0^pi cos(m t - x sin t) dt (spectrally exact for this periodic integrand)
double besselJ(int m, double x) {
    const int N = 128; double s = 0;
    for (int i = 0; i <= N; i++) { const double t = kPi * i / N, v = std::cos(m * t - x * std::sin(t)); s += (i == 0 || i == N) ? 0.5 * v : v; }
    return s / N;
}
// the membrane's modes: the 64 lowest Bessel zeros j(m, n), m = 0..11, n = 1..8 (modal.py), sorted
struct MembTab { double j[kM]; int m[kM]; };
const MembTab& membTab() {
    static MembTab T; static std::once_flag once;
    std::call_once(once, [] {
        double zj[12 * 8]; int zm[12 * 8]; int nz = 0;
        for (int m = 0; m < 12; m++) {
            int found = 0; double x0 = 0.5, f0 = besselJ(m, x0);
            for (double x = 0.55; found < 8 && x < 80; x += 0.05) {
                const double f1 = besselJ(m, x);
                if ((f0 < 0) != (f1 < 0)) {
                    double a = x - 0.05, b = x, fa = f0;
                    for (int it = 0; it < 60; it++) { const double c = 0.5 * (a + b), fc = besselJ(m, c); if ((fa < 0) != (fc < 0)) b = c; else { a = c; fa = fc; } }
                    zj[nz] = 0.5 * (a + b); zm[nz] = m; nz++; found++;
                }
                f0 = f1;
            }
        }
        for (int i = 1; i < nz; i++) for (int k = i; k > 0 && zj[k] < zj[k - 1]; k--) { std::swap(zj[k], zj[k - 1]); std::swap(zm[k], zm[k - 1]); }
        for (int i = 0; i < kM; i++) { T.j[i] = zj[i]; T.m[i] = zm[i]; }
    });
    return T;
}
// the free-free bar's roots of cos(b) cosh(b) = 1 (as cos(b) = 1 / cosh(b), Newton from (n + 0.5) pi)
const double* barBetas() {
    static double B[kM]; static std::once_flag once;
    std::call_once(once, [] {
        for (int n = 1; n <= kM; n++) {
            double b = n == 1 ? 4.73 : (n + 0.5) * kPi;
            for (int it = 0; it < 50; it++) {
                const double g = std::cos(b) - 1 / std::cosh(b), d = -std::sin(b) + std::tanh(b) / std::cosh(b);
                const double nb = b - g / d; if (std::fabs(nb - b) < 1e-14) { b = nb; break; } b = nb;
            }
            B[n - 1] = b;
        }
    });
    return B;
}
// a free-free bar's mode shape at p (modal.py shape_gain, the stable exponential form)
double barShape(double b, double p) {
    const double E = std::exp(-b), N = 1 - E * E - 2 * E * std::sin(b), D = 1 + E * E - 2 * E * std::cos(b);
    const double s = D / N, om = (-2 * E * E - 2 * E * std::sin(b) + 2 * E * std::cos(b)) / N;
    const double ex = E > 1e-300 ? std::exp(-b * (1 - p)) * (om / E) : 0.0;
    return (std::cos(b * p) - s * std::sin(b * p) + 0.5 * ex + 0.5 * std::exp(-b * p) * (1 + s)) / 2.0;
}

struct Voice {
    bool on = false, held = false; int note = 60; long long born = 0;
    KeyPath kp{}; double vel = 1, f0 = 261.6, fGo = 261.6, fNow = 261.6;   // fGo: glide target, fNow: the note frequency the modes are at
    int fade = 0, fadeN = 1;
    int N = 0;                                // modes sounding (below 0.45 fs)
    double c1[kM], c2[kM], sn[kM], cth[kM], gs[kM], gin[kM], gl[kM], gr[kM], y1[kM], y2[kM], A2[kM];
    double s = 1, xprev = 0;
    Mallet mal; Pluck plk; bool bow = false;
};

class ResonantMatter : public Instrument {
public:
    ResonantMatter() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        std::memset(inBuf_, 0, sizeof inBuf_); std::memset(drV_, 0, sizeof drV_);
        membTab(); barBetas();
    }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"modes", "Modes", "", 4, 64, 32}, {"size", "Size", "x", 0.25, 4, 1}, {"mat", "Material", "%", 0, 100, 50},
            {"damp", "Decay", "s", 0.005, 20, 1.5}, {"inh", "Inharmonic", "%", 0, 100, 0}, {"bloom", "Bloom", "%", 0, 100, 0},
            {"mute", "Mute", "%", 0, 100, 0}, {"bright", "Brightness", "%", 0, 100, 50},
            {"free1", "Ratio 1", "", 0.5, 16, 1, false}, {"free2", "Ratio 2", "", 0.5, 16, 2, false}, {"free3", "Ratio 3", "", 0.5, 16, 3, false},
            {"free4", "Ratio 4", "", 0.5, 16, 4, false}, {"free5", "Ratio 5", "", 0.5, 16, 5, false}, {"free6", "Ratio 6", "", 0.5, 16, 6, false},
            {"free7", "Ratio 7", "", 0.5, 16, 7, false}, {"free8", "Ratio 8", "", 0.5, 16, 8, false},
            {"hard", "Hardness", "%", 0, 100, 50}, {"bpres", "Pressure", "%", 0, 100, 50}, {"bspd", "Speed", "%", 0, 100, 50},
            {"noise", "Noise", "dB", -90, 0, -90}, {"strike", "Strike", "%", 0, 100, 36}, {"pick", "Pick-up", "%", 0, 100, 50},
            {"pwid", "Width", "%", 0, 100, 50}, {"voices", "Voices", "", 1, 8, 4}, {"glide", "Glide", "ms", 0, 2000, 0},
            {"tune", "Tune", "st", -36, 36, 0}, {"fine", "Fine", "ct", -100, 100, 0}, {"knote", "Key note", "", 0, 127, 60},
            {"mix", "Mix", "%", 0, 100, 100}, {"lv", "Level", "dB", -24, 12, 0}};
        return P;
    }
    // switches: by name (setText) or by index (a number: setExtra)
    void setText(const std::string& key, const std::string& v) override {
        if (key == "shape") { for (int i = 0; i < kShapes; i++) if (v == kShapeNames[i]) shapeA_ = i; }
        else if (key == "exc") { static const char* const E[] = {"Mallet", "Pluck", "Bow", "Audio"}; for (int i = 0; i < 4; i++) if (v == E[i]) excA_ = i; }
        else if (key == "mode") effA_ = v == "Effect";
        else if (key == "ksrc") { ksrcA_ = v == "Song key" ? 1 : v == "MIDI track" ? 2 : 0; }
        else if (key == "knote") { const int n = noteOfName(v.c_str()); if (n >= 0) set("knote", n); }
        dirty_ = true;
    }
    void setExtra(const std::string& key, double v) override {
        const int i = std::isfinite(v) ? (int)std::floor(v) : 0;
        if (key == "shape") shapeA_ = (int)clampd(i, 0, kShapes - 1);
        else if (key == "exc") excA_ = (int)clampd(i, 0, 3);
        else if (key == "mode") effA_ = i == 1;
        else if (key == "ksrc") ksrcA_ = (int)clampd(i, 0, 2);
        dirty_ = true;
    }
    void changed(const std::string&) override { dirty_ = true; }
    void settle() override { dirty_ = true; }
    bool wantsInput() const override { return effA_ || excA_ == 3; }
    void input(const float* x, int n) override {   // the engine hands the block's input right before the block
        for (int i = 0; i < n; i++) { inBuf_[inW_ & (kIn - 1)] = x[i]; inW_++; }
    }
    void inputEnd() override { inR_ = inW_; }
    int drRead(float* o, uint32_t& seq) const override {
        if (drSeq_ == 0) return 0;
        seq = drSeq_; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN;
    }
    // test hooks (phy_check)
    int probeN(int v) const { return v_[v].N; }
    double probeF(int v, int k) const { return v_[v].fNow * size_ * ratio_[k]; }
    double probeT60(int v, int k) const { const double r = std::sqrt(v_[v].c2[k]); return -3.0 / (std::log10(r) * sr_); }
    double probeGs(int k) const { return gS_[k]; }
    double probeGl(int k) const { return gL_[k]; }
    double probeGr(int k) const { return gR_[k]; }
    double probeRatio(int k) const { return ratio_[k]; }
    double bloomImbalance() const { return bloomErr_; }
    double peakPreLimit() const { return prePeak_; }

protected:
    void reset() override {
        for (Voice& v : v_) v = Voice();
        dcL_ = dcR_ = 0; rng_.seed(0x5EED1234ull); count_ = 0; blk_ = 0; dirty_ = true; inW_ = inR_ = 0; effOn_ = false;
        pitchModReset();
    }
    void onNoteOn(int pitch, double vel) override {
        update();
        if (eff_) { effNote(pitch, vel); return; }
        const int poly = (int)std::lround(clampd(p("voices"), 1, 8));
        int live = 0; Voice* slot = nullptr;
        for (Voice& v : v_) if (v.on && v.fade == 0) live++;
        double from = -1; long long nb = -1;
        for (Voice& v : v_) if (v.on && v.born > nb) { nb = v.born; from = v.fNow; }
        if (live >= poly) {   // the oldest fades in 3 ms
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
            if (wantsInput()) { if (inR_ < inW_) { inx = inBuf_[inR_ & (kIn - 1)]; inR_++; } }
            double oL = 0, oR = 0;
            for (Voice& v : v_) if (v.on) tickVoice(v, inx, oL, oR);
            dcL_ += 0.0005 * (oL - dcL_); dcR_ += 0.0005 * (oR - dcR_);
            double yl = oL - dcL_, yr = oR - dcR_;
            prePeak_ = std::max(prePeak_, std::max(std::fabs(yl), std::fabs(yr)));
            if (!std::isfinite(yl) || !std::isfinite(yr)) { emergency(); yl = yr = 0; }
            yl *= lvG_; yr *= lvG_;   // Level, ahead of the limiter: chords of loud presets stay clean
            if (eff_) { const double m = mix_; yl = inx + m * (yl - inx); yr = inx + m * (yr - inx); }
            L[i] = (float)softLimit(yl, 0.9, 1.0); R[i] = (float)softLimit(yr, 0.9, 1.0);   // never above full scale (NB, 9 Dec)
            count_++;
            if (++blk_ == kBlk) { blk_ = 0; blockEnd(); }
        }
    }

private:
    static constexpr int kIn = 8192;
    // ---- settings ----
    int shapeA_ = Bar, excA_ = 0, ksrcA_ = 0; bool effA_ = false;
    bool dirty_ = true;
    int shape_ = Bar, exc_ = 0, nModes_ = 32; bool eff_ = false;
    double size_ = 1, mat_ = 50, damp_ = 1.5, inh_ = 0, bloom_ = 0, mute_ = 0, bright_ = 50, hard_ = 50, bpres_ = 50, bspd_ = 50, noise_ = -90;
    double strike_ = 36, pick_ = 50, pwid_ = 50, glideMs_ = 0, tune_ = 0, fine_ = 0, mix_ = 1, press_ = 0;
    int knote_ = 60;
    // note-independent tables: ratio (with Inharmonic), shapes at Strike and at the pick-ups, the tilt
    double ratio_[kM], gS_[kM], gL_[kM], gR_[kM];
    // state
    Voice v_[kV];
    double dcL_ = 0, dcR_ = 0, prePeak_ = 0, bloomErr_ = 0;
    Rng rng_;
    long long count_ = 0; int blk_ = 0;
    float inBuf_[kIn]; long long inW_ = 0, inR_ = 0;
    bool effOn_ = false; int effHeld_ = -1;
    double pm_ = 1, pmUsed_ = 1;
    // display
    double lvG_ = 1;
    float drV_[kDrN]; uint32_t drSeq_ = 0; int drBlk_ = 0; double flow8_[8] = {0}, moved_ = 0;

    void readAll() {
        shape_ = shapeA_; exc_ = excA_; eff_ = effA_;
        nModes_ = (int)std::lround(p("modes")); size_ = p("size"); mat_ = p("mat"); damp_ = p("damp"); inh_ = p("inh");
        bloom_ = p("bloom"); mute_ = p("mute"); bright_ = p("bright"); hard_ = p("hard"); bpres_ = p("bpres"); bspd_ = p("bspd");
        noise_ = p("noise"); strike_ = p("strike"); pick_ = p("pick"); pwid_ = p("pwid"); glideMs_ = p("glide"); tune_ = p("tune");
        fine_ = p("fine"); mix_ = p("mix") / 100; lvG_ = dbToGain(p("lv")); knote_ = (int)std::lround(p("knote"));
        tables();
    }
    double baseRatio(int k) const {
        switch (shape_) {
            case Bar: { const double* B = barBetas(); return (B[k] / B[0]) * (B[k] / B[0]); }
            case Tube: return k + 1;
            case Plate: { int m, q; plateMN(k, m, q); return (m * m + q * q) / 2.0; }
            case Membrane: { const MembTab& T = membTab(); return T.j[k] / T.j[0]; }
            case Bell: { static const double b[9] = {0.5, 1.0, 1.2, 1.5, 2.0, 2.5, 2.6667, 3.0, 4.0}; return k < 9 ? b[k] : 4.0 + 0.5 * (k - 8); }
            case Glass: { const int n = 2 + k / 2; const double v = n * (n * n - 1) / std::sqrt(n * n + 1.0) / (6 / std::sqrt(5.0)); return (k & 1) ? v * 1.0015 : v; }
            default: { static const char* const F[8] = {"free1", "free2", "free3", "free4", "free5", "free6", "free7", "free8"}; return get(F[k % 8]) * std::pow(2.0, k / 8); }
        }
    }
    // the plate's (m, n) pairs sorted by m^2 + n^2, then m (modal.py)
    static void plateMN(int k, int& m, int& q) {
        static int Mm[kM], Mq[kM]; static std::once_flag once;
        std::call_once(once, [] {
            int a[121][3]; int c = 0;
            for (int i = 1; i < 12; i++) for (int j = 1; j < 12; j++) { a[c][0] = i * i + j * j; a[c][1] = i; a[c][2] = j; c++; }
            for (int i = 1; i < c; i++) for (int t = i; t > 0 && (a[t][0] < a[t - 1][0] || (a[t][0] == a[t - 1][0] && a[t][1] < a[t - 1][1])); t--) for (int z = 0; z < 3; z++) std::swap(a[t][z], a[t - 1][z]);
            for (int i = 0; i < kM; i++) { Mm[i] = a[i][1]; Mq[i] = a[i][2]; }
        });
        m = Mm[k]; q = Mq[k];
    }
    double shapeAt(int k, double pos, double ang) const {
        switch (shape_) {
            case Bar: return barShape(barBetas()[k], pos);
            case Tube: return std::sin((k + 1) * kPi * pos);
            case Plate: { int m, q; plateMN(k, m, q); const double y = std::fmod(0.31 + 0.5 * pos, 1.0); return std::sin(m * kPi * pos) * std::sin(q * kPi * y); }
            case Membrane: { const MembTab& T = membTab(); return besselJ(T.m[k], T.j[k] * pos) * std::cos(T.m[k] * ang); }
            case Glass: return std::cos((k + 1) * kPi * pos);   // modal.py: ('cosk', index) as listed (1, 2, 3, ...)
            default: return std::cos((k + 1) * kPi * pos);
        }
    }
    void tables() {
        const double s = inh_ / 100, w = 0.4 * pwid_ / 100, pk = pick_ / 100;
        const double pl = clampd(pk - w / 2, 0, 1), pr = clampd(pk + w / 2, 0, 1), st = strike_ / 100;
        for (int k = 0; k < nModes_; k++) {
            ratio_[k] = std::pow(baseRatio(k), 1 + 0.5 * s);
            gS_[k] = shapeAt(k, st, 0.6) * std::pow(ratio_[k], (bright_ - 50) / 50);
            gL_[k] = shapeAt(k, pl, 0.6); gR_[k] = shapeAt(k, pr, 0.6 + 2.2);
        }
    }
    // the per-note part: frequencies, decays, gains; keeps the states (a knob that moves while a voice rings)
    void design(Voice& v, bool keepStates) {
        const double c = std::pow(10.0, -2.4 * mat_ / 100), mu = std::max(mute_, press_ * 100) / 100 / 0.0115;
        int N = 0; double f1 = 0;
        for (int k = 0; k < nModes_; k++) {
            const double f = v.fNow * size_ * ratio_[k];
            if (f >= 0.45 * sr_) break;
            if (k == 0) f1 = f;
            double T = damp_ / (1 + c * std::pow(f / f1, 1.5)); T = 1 / (1 / T + mu);
            const double r = std::pow(10.0, -3.0 / (T * sr_)), th = 2 * kPi * f / sr_;
            v.cth[k] = std::cos(th); v.c1[k] = 2 * r * v.cth[k]; v.c2[k] = r * r; v.sn[k] = std::sin(th);
            v.gs[k] = gS_[k]; v.gin[k] = v.sn[k] * gS_[k]; v.gl[k] = gL_[k]; v.gr[k] = gR_[k];
            if (!keepStates || k >= v.N) { v.y1[k] = v.y2[k] = 0; }
            N++;
        }
        v.N = N;
        double e = 0; for (int k = 0; k < N; k++) e += v.gs[k] * v.gs[k] * (v.gl[k] * v.gl[k] + v.gr[k] * v.gr[k]) / 2;
        v.s = 0.3 / (std::sqrt(e) + 1e-3);
    }
    // retune only (glide, bend): the angles, the decays kept
    void retune(Voice& v) {
        for (int k = 0; k < v.N; k++) {
            const double f = std::min(v.fNow * pm_ * size_ * ratio_[k], 0.449 * sr_), th = 2 * kPi * f / sr_, r = std::sqrt(v.c2[k]);
            v.cth[k] = std::cos(th); v.c1[k] = 2 * r * v.cth[k]; v.sn[k] = std::sin(th); v.gin[k] = v.sn[k] * v.gs[k];
        }
    }
    double noteHz(int note) const { return 440.0 * std::pow(2.0, (note - 69 + tune_ + fine_ / 100) / 12.0); }   // MIDI note (69 = A 440 Hz)
    void start(Voice& v, int note, double vel, double from) {
        v.on = true; v.held = true; v.note = note; v.vel = vel; v.born = count_; v.fade = 0; v.xprev = 0;
        v.f0 = noteHz(note); v.fGo = v.f0; v.fNow = (glideMs_ > 0 && from > 0) ? from : v.f0;
        design(v, false); if (pm_ != 1) retune(v);
        v.bow = exc_ == 2;
        v.mal.k = v.mal.W = 0; v.plk.n = v.plk.k = 0;
        if (exc_ == 0) v.mal.start(hard_, vel, sr_);
        else if (exc_ == 1) v.plk.start(hard_, strike_, v.f0, vel, sr_, rng_);
    }
    void effNote(int pitch, double vel) {   // the effect's one voice: a played note retunes it
        effHeld_ = pitch; Voice& v = v_[0];
        if (!v.on) { start(v, pitch, 1, -1); return; }
        v.note = pitch; v.f0 = v.fGo = noteHz(pitch); if (glideMs_ <= 0) { v.fNow = v.f0; design(v, true); }
        (void)vel;
    }
    void update() {
        if (!dirty_) return;
        dirty_ = false;
        const int oShape = shape_, oModes = nModes_; const bool oEff = eff_;
        readAll();
        for (Voice& v : v_) if (v.on) {
            if (shape_ != oShape || nModes_ != oModes) { v.N = std::min(v.N, nModes_); design(v, shape_ == oShape); }
            else design(v, true);
            if (pm_ != 1) retune(v);
            v.bow = v.held && exc_ == 2;
        }
        if (eff_ != oEff) { for (Voice& v : v_) v.on = false; effOn_ = false; }
    }
    void blockStart() {
        if (pressT_ != press_) { press_ = pressT_; dirty_ = true; }   // aftertouch adds to Mute
        update();
        // the effect's voice: at Key note while no note is played (Song key and MIDI track: NB needs)
        if (eff_ && !v_[0].on) { start(v_[0], knote_, 1, -1); v_[0].held = true; effOn_ = true; }
        pm_ = pitchMod(sr_ / kBlk);
        const KeyGlide* kg = keyGlide();
        const double gk = glideMs_ > 0 ? 1 - std::exp(-kBlk / (glideMs_ * 1e-3 * sr_ / 3)) : 1;   // about 3 time constants per Glide
        for (Voice& v : v_) if (v.on) {
            bool rt = pm_ != pmUsed_;
            if (kg && v.fNow != v.fGo) { kg->goHz(v.kp, v.fNow, v.fGo, gk, keySoft(kBlk / sr_)); rt = true; }
            else if (v.fNow != v.fGo) { v.fNow = std::exp(std::log(v.fNow) + gk * (std::log(v.fGo) - std::log(v.fNow))); if (std::fabs(v.fNow / v.fGo - 1) < 1e-6) v.fNow = v.fGo; rt = true; }
            if (rt) retune(v);
        }
        pmUsed_ = pm_;
    }
    inline void tickVoice(Voice& v, double inx, double& oL, double& oR) {
        double x;
        if (v.bow) {
            double vm = 0; for (int k = 0; k < v.N; k++) vm += v.gs[k] * ((v.c1[k] * v.y1[k] - v.c2[k] * v.y2[k]) - v.y1[k]);
            x = bowForce(bowSpeed(bspd_) * (v.held ? 1 : 0) - vm, bowPress(bpres_));
        } else if (exc_ == 3 || eff_) x = inx;
        else x = exc_ == 0 ? v.mal.tick() : v.plk.tick();
        if (noise_ > -89) x += dbToGain(noise_) * 0.05 * rng_.white() * (v.held ? 1 : 0);
        double l = 0, r = 0; const double xp = v.xprev;
        double* __restrict y1 = v.y1; double* __restrict y2 = v.y2;
        for (int k = 0; k < v.N; k++) {
            const double y = v.c1[k] * y1[k] - v.c2[k] * y2[k] + v.gin[k] * xp;
            y2[k] = y1[k]; y1[k] = y; l += v.gl[k] * y; r += v.gr[k] * y;
        }
        v.xprev = x;
        double g = v.s;
        if (v.fade > 0) { g *= (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; return; } }
        oL += g * l; oR += g * r;
    }
    void blockEnd() {
        const double lam = 30.0 * bloom_ / 100, dt = kBlk / sr_;
        double fl8[8] = {0};
        bloomErr_ = 0;
        for (Voice& v : v_) if (v.on) {
            const int N = v.N; double tot = 0;
            for (int k = 0; k < N; k++) {
                const double sn2 = std::max(v.sn[k] * v.sn[k], 1e-6);
                v.A2[k] = (v.y1[k] * v.y1[k] + v.y2[k] * v.y2[k] - 2 * v.cth[k] * v.y1[k] * v.y2[k]) / sn2;
                tot += v.A2[k];
            }
            if (lam > 0 && N > 1) {
                double mv[kM] = {0}, P[kM];
                for (int k = 0; k < N; k++) P[k] = v.A2[k];
                for (int k = 0; k < N - 1; k++) if (P[k] > 0) {
                    const double base = lam * P[k] * P[k] / (P[k] + 0.5) * dt;
                    const double want = base * (1.0 + (k + 2 < N ? 0.5 : 0.0));
                    const double sc = want > 0 ? std::min(1.0, 0.4 * P[k] / want) : 1.0;
                    const double a = base * sc; mv[k] -= a; mv[k + 1] += a;
                    if (k + 2 < N) { mv[k] -= 0.5 * a; mv[k + 2] += 0.5 * a; }
                    fl8[std::min(7, k * 8 / N)] += a * (k + 2 < N ? 1.5 : 1.0);
                }
                double sum = 0;
                for (int k = 0; k < N; k++) {
                    sum += mv[k];
                    const double Pn = std::max(P[k] + mv[k], 0.0);
                    if (P[k] > 1e-12) { const double g = std::sqrt(Pn / P[k]); v.y1[k] *= g; v.y2[k] *= g; }
                }
                bloomErr_ = std::max(bloomErr_, std::fabs(sum) / (tot + 1e-30));
            }
            if (tot > 16) { const double g = std::sqrt(16 / tot); for (int k = 0; k < N; k++) { v.y1[k] *= g; v.y2[k] *= g; } }
            for (int k = 0; k < N; k++) { flush(v.y1[k]); flush(v.y2[k]); }
            // a voice is over once its exciter is done and its power fell below -150 dB
            const bool exciting = v.bow || (!v.mal.done()) || (!v.plk.done()) || (eff_ && &v == &v_[0]) || exc_ == 3 || (noise_ > -89 && v.held);
            if (!exciting && tot * v.s * v.s < 1e-15) v.on = false;
        }
        for (int j = 0; j < 8; j++) { flow8_[j] += fl8[j]; moved_ += fl8[j]; }
        if (++drBlk_ * kBlk >= sr_ / 48) report();
    }
    void report() {
        const Voice* nv = nullptr; int nOn = 0;
        for (const Voice& v : v_) if (v.on) { nOn++; if (!nv || v.born > nv->born) nv = &v; }
        drV_[0] = (float)shape_; drV_[1] = nv ? (float)(nv->fNow * pm_ * size_ * ratio_[0]) : 0.f; drV_[2] = (float)damp_;
        drV_[3] = nv ? (float)nv->N : 0.f; drV_[4] = (float)nOn; drV_[5] = (float)moved_; drV_[6] = drV_[7] = 0;
        for (int j = 0; j < 8; j++) { drV_[8 + j] = (float)flow8_[j]; flow8_[j] = 0; }
        for (int k = 0; k < 48; k++) {
            double a = 0; for (const Voice& v : v_) if (v.on && k < v.N) a = std::max(a, v.A2[k] * v.s * v.s);
            drV_[16 + k] = (float)(a > 0 ? 10 * std::log10(a) : -200);
        }
        moved_ = 0; drBlk_ = 0; drSeq_++;
    }
    void emergency() { for (Voice& v : v_) { for (int k = 0; k < kM; k++) v.y1[k] = v.y2[k] = 0; v.xprev = 0; } dcL_ = dcR_ = 0; }
};

}  // namespace
// test hook (phy_check): the instrument with its probes
Instrument* phy2MakeRmat() { return new ResonantMatter(); }
double phy2RmatProbe(Instrument* I, int what, int v, int k) {
    auto* R = static_cast<ResonantMatter*>(I);
    switch (what) {
        case 0: return R->probeN(v); case 1: return R->probeF(v, k); case 2: return R->probeT60(v, k);
        case 3: return R->probeGs(k); case 4: return R->probeGl(k); case 5: return R->probeGr(k); case 6: return R->probeRatio(k);
        case 7: return R->bloomImbalance(); case 8: return R->peakPreLimit();
    }
    return 0;
}
REGISTER_AL_INSTRUMENT("rmat", ResonantMatter);

}  // namespace inst
}  // namespace al
