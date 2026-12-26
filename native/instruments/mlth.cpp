// Monolith ('mlth'), task MLT (19 Dec 2026): a modeling synth in the spirit of an exciter-into-resonators instrument. Something
// sets an object ringing (Impact: a click, hard or soft, smeared into a scratch by Diffuse; Noise: white, coloured, crackle or a
// pulse at the note, with its own envelope and a delay after the impact) and two resonators ring with it:
//   Modal  - 8 tuned two-pole bands (y = 2 r cos(th) y1 - r^2 y2 + sin(th) g x), from a template (Bells, Chimes, Tines, Harp,
//            Metal bar, Marimba, Glass, Gong) or your own ratios and levels (Custom); one decay, tilted toward the highs or lows.
//   Object - a waveguide: 1, 2 or 4 delay loops tuned to the object's ratios (String, Tube (closed: odd harmonics), Plate,
//            Membrane, Box, Spring), each with a 3-band loss (low/mid/high decay), 4 all-passes (Dispersion), a bounce
//            (Collision), the loops mixed by an orthogonal rotation (Coupling, energy kept), excited at a point (Position), and
//            the tension rising with the level (Pitch mod). The loops are tuned with their filters' phase delay taken off.
// Routing: Parallel, Modal into Object, Object into Modal. Mixer: the exciter itself, Modal, Object; Spread pans the bands and
// loops. Voices: Poly (1..8, the oldest fades in 3 ms), Mono and Legato (a note stack; Legato glides without a new hit).
// The web engine plays the same samples: index.html's mltCore (tools/edits/mlt/mlt_core.js) is this file line for line; any change
// here goes there too. Check: tools/native-lab/mlt_check.py (in ci_local).
// Display report (drRead, 64 numbers): [0] voices sounding, [1] newest voice Hz, [2] its noise envelope, [3] template, [4] object,
// [5] routing, [6] impact sounding, [7] voice mode, [8..15] band levels dB, [16..47] the first loop's shape (32 points), [48..51]
// loop levels dB. Real-time rules: fixed arrays only; settings read at block starts when something changed; no allocation, lock or
// file access in renderSpan().
#include <cstring>
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kV = 8, kB = 8, kL = 4, kBlk = 32, kLine = 8192, kLM = kLine - 1, kH = 8192, kHM = kH - 1, kDrN = 64, kStk = 16;
static const char* const kNTypes[] = {"White", "Coloured", "Crackle", "Pulse"};
static const char* const kTpls[] = {"Bells", "Chimes", "Tines", "Harp", "Metal bar", "Marimba", "Glass", "Gong", "Custom"};
static const char* const kOTypes[] = {"String", "Tube", "Plate", "Membrane", "Box", "Spring"};
static const char* const kRoutes[] = {"Parallel", "Modal into Object", "Object into Modal"};
static const char* const kVModes[] = {"Poly", "Mono", "Legato"};
// the templates: 8 band ratios (x the note) and levels (%); Custom reads r1..r8 and g1..g8
static const double TR[8][kB] = {{.5, 1, 1.183, 1.506, 2, 2.514, 2.662, 3.011}, {1, 2.756, 5.404, 8.933, 13.345, 2, 3, 4}, {1, 2, 3, 4.01, 5.02, 7.03, 14, 6.97},
    {1, 2, 3, 4, 5, 6, 7, 8}, {1, 1.003, 2.756, 2.765, 5.404, 5.42, 8.933, 13.345}, {1, 3.99, 9.95, 15.8, 2.01, 5, 7.9, 12.1},
    {1, 2.32, 4.25, 6.63, 9.38, 12.6, 1.002, 2.325}, {1, 1.52, 1.97, 2.43, 2.98, 3.43, 4.12, 5.27}};
static const double TG[8][kB] = {{70, 100, 75, 55, 80, 45, 40, 35}, {60, 80, 100, 70, 50, 35, 30, 25}, {100, 35, 18, 10, 6, 30, 14, 12},
    {100, 60, 42, 30, 22, 16, 12, 9}, {100, 70, 70, 50, 45, 30, 25, 18}, {100, 45, 20, 8, 10, 6, 4, 3}, {100, 70, 50, 35, 25, 15, 60, 40},
    {100, 80, 75, 65, 60, 55, 45, 35}};
// the objects: loops, their ratios, the loop's sign (-1: a closed tube, odd harmonics), fixed extra dispersion
static const int ON[6] = {1, 1, 4, 4, 4, 2};
static const double ORT[6][kL] = {{1, 1, 1, 1}, {1, 1, 1, 1}, {1, 1.581, 2, 2.236}, {1, 1.593, 2.136, 2.296}, {1, 1.414, 1.732, 2}, {1, 1.003, 1, 1}};
static const double OSG[6] = {1, -1, 1, 1, 1, 1}, ODX[6] = {0, 0, 0, 0, 0, .6};

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline long lroundJs(double x) { return x < 0 ? -(long)std::floor(-x + 0.5) : (long)std::floor(x + 0.5); }   // as the page's Math.round
inline double softLimit(double x, double knee, double ceil) {
    const double a = std::fabs(x); if (a <= knee) return x;
    const double room = ceil - knee, over = a - knee, y = knee + room * over / (over + room); return x < 0 ? -y : y;
}
inline double ap1Phase(double a, double w) { return -w + 2 * std::atan(a * std::sin(w) / (1 + a * std::cos(w))); }
inline double flushd(double x) { return std::fabs(x) < 1e-30 ? 0 : x; }
template <size_t N> int nameIdx(const char* const (&L)[N], const std::string& s) { for (size_t i = 0; i < N; i++) if (s == L[i]) return (int)i; return -1; }

// xorshift32: the same numbers as the page's
struct Rng {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t x) { s = x ? x : 0x9E3779B9u; }
    uint32_t next() { uint32_t x = s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s = x; return x; }
    double uni() { return next() / 4294967296.0; }
    double white() { return next() / 2147483648.0 - 1; }
};

struct Voice {
    bool on, held; int note; long long born; double vel, amp, fGo, fNow; KeyPath kp; int fade, fadeN;
    int iW, iK; double iNorm, iD; int nSt; double nEnv; long nDl; double nLp, ph;
    bool bOn[kB]; double c1[kB], c2[kB], cth[kB], sn[kB], gin[kB], gl[kB], gr[kB], y1[kB], y2[kB];
    bool lOn[kL]; double buf[kL * kLine]; int wp; double dr[kL], d0[kL], gL[kL], gM[kL], gH[kL], sl[kL], sh[kL], apx[kL * 4], apy[kL * 4], pl[kL], pr[kL], zs[kL];
    double hist[kH]; int hp; long hP; double r2, pk, env, pmf; long quiet; double maxD, lvB[kL];
};
void clearVoice(Voice& v) {   // a new voice (as the page's new Voice()): every number 0 except these
    std::memset(&v, 0, sizeof v);
    v.note = 60; v.vel = 1; v.amp = 1; v.fGo = v.fNow = 261.6; v.fadeN = 1; v.nSt = 3; v.pmf = 1;
}

class Monolith : public Instrument {
public:
    Monolith() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        v_ = new Voice[kV];
        for (int i = 0; i < kV; i++) clearVoice(v_[i]);
        std::memset(drV_, 0, sizeof drV_);
        reset();
    }
    ~Monolith() override { delete[] v_; }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"imp", "Impact", "%", 0, 100, 80}, {"ihard", "Hardness", "%", 0, 100, 50}, {"idiff", "Diffuse", "%", 0, 100, 0},
            {"nlev", "Noise", "%", 0, 100, 0}, {"ncol", "Colour", "%", 0, 100, 50}, {"nrate", "Rate", "Hz", 1, 2000, 30},
            {"natt", "Attack", "ms", 0, 2000, 2}, {"ndec", "Decay", "ms", 1, 5000, 300}, {"nsus", "Sustain", "%", 0, 100, 0},
            {"nrel", "Release", "ms", 1, 5000, 200}, {"ndel", "Delay", "ms", 0, 500, 0}, {"vsens", "Velocity", "%", 0, 100, 50},
            {"mlev", "Modal", "%", 0, 100, 70}, {"mdec", "Decay", "s", .01, 20, 2}, {"mtilt", "Tilt", "%", -100, 100, 0}, {"mpick", "Pick-up", "%", 0, 100, 0},
            {"r1", "Ratio 1", "x", .25, 16, 1, false}, {"r2", "Ratio 2", "x", .25, 16, 1.003, false}, {"r3", "Ratio 3", "x", .25, 16, 2.756, false}, {"r4", "Ratio 4", "x", .25, 16, 2.765, false},
            {"r5", "Ratio 5", "x", .25, 16, 5.404, false}, {"r6", "Ratio 6", "x", .25, 16, 5.42, false}, {"r7", "Ratio 7", "x", .25, 16, 8.933, false}, {"r8", "Ratio 8", "x", .25, 16, 13.345, false},
            {"g1", "Level 1", "%", 0, 100, 100, false}, {"g2", "Level 2", "%", 0, 100, 70, false}, {"g3", "Level 3", "%", 0, 100, 70, false}, {"g4", "Level 4", "%", 0, 100, 50, false},
            {"g5", "Level 5", "%", 0, 100, 45, false}, {"g6", "Level 6", "%", 0, 100, 30, false}, {"g7", "Level 7", "%", 0, 100, 25, false}, {"g8", "Level 8", "%", 0, 100, 18, false},
            {"olev", "Object", "%", 0, 100, 50}, {"osize", "Size", "x", .25, 4, 1}, {"odec", "Decay", "s", .01, 20, 1.2}, {"olow", "Low decay", "%", -100, 100, 0},
            {"ohigh", "High decay", "%", -100, 100, -40}, {"odisp", "Dispersion", "%", 0, 100, 0}, {"ocoup", "Coupling", "%", 0, 100, 30}, {"ocoll", "Collision", "%", 0, 100, 0},
            {"opos", "Position", "%", 0, 100, 20}, {"opmod", "Pitch mod", "%", 0, 100, 0}, {"xlev", "Exciter", "%", 0, 100, 0}, {"spread", "Spread", "%", 0, 100, 50},
            {"rdamp", "Release mute", "%", 0, 100, 30}, {"gain", "Volume", "dB", -24, 12, 0}, {"voices", "Voices", "", 1, 8, 4}, {"glide", "Glide", "ms", 0, 2000, 0},
            {"tune", "Tune", "st", -36, 36, 0}, {"fine", "Fine", "ct", -100, 100, 0}};
        return P;
    }
    // switches: by name (setText) or by index (a number: setExtra)
    void setText(const std::string& key, const std::string& v) override {
        int i;
        if (key == "ntype") { if ((i = nameIdx(kNTypes, v)) >= 0) ntA_ = i; }
        else if (key == "mtpl") { if ((i = nameIdx(kTpls, v)) >= 0) tpA_ = i; }
        else if (key == "otype") { if ((i = nameIdx(kOTypes, v)) >= 0) otA_ = i; }
        else if (key == "route") { if ((i = nameIdx(kRoutes, v)) >= 0) roA_ = i; }
        else if (key == "vmode") { if ((i = nameIdx(kVModes, v)) >= 0) vmA_ = i; }
        dirty_ = true;
    }
    void setExtra(const std::string& key, double v) override {
        if (!std::isfinite(v)) return;
        const double i = std::floor(v);
        if (key == "ntype") ntA_ = (int)clampd(i, 0, 3);
        else if (key == "mtpl") tpA_ = (int)clampd(i, 0, 8);
        else if (key == "otype") otA_ = (int)clampd(i, 0, 5);
        else if (key == "route") roA_ = (int)clampd(i, 0, 2);
        else if (key == "vmode") vmA_ = (int)clampd(i, 0, 2);
        dirty_ = true;
    }
    void changed(const std::string&) override { dirty_ = true; }
    void settle() override { dirty_ = true; }
    int drRead(float* o, uint32_t& seq) const override {
        if (drSeq_ == 0) return 0;
        seq = drSeq_; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN;
    }

protected:
    void reset() override {
        for (int i = 0; i < kV; i++) clearVoice(v_[i]);
        dcL_ = dcR_ = 0; rng_.seed(0x5EED4D4Cu); count_ = 0; blk_ = 0; dirty_ = true; nStk_ = 0; repN_ = 0; pm_ = 1; pmU_ = 1; had_ = 0; drSeq_ = 0;
        pitchModReset(); readAll();
    }
    void onNoteOn(int pitch, double vel) override {
        update(); if (!(vel > 0)) { onNoteOff(pitch); return; }
        if (vm_ > 0) {
            stackDrop(pitch);
            if (nStk_ >= kStk) { for (int i = 1; i < kStk; i++) stk_[i - 1] = stk_[i]; nStk_ = kStk - 1; }
            stk_[nStk_++] = pitch;
            Voice& v = v_[0];
            for (int i = 1; i < kV; i++) if (v_[i].on) { Voice& u = v_[i]; u.held = false; u.fade = u.fadeN = std::max(1, (int)(.003 * sr_)); }
            if (v.on && v.fade == 0 && vm_ == 2 && v.held) { v.note = pitch; v.fGo = noteHz(pitch); if (glideMs_ <= 0) { v.fNow = v.fGo; design(v, true); } return; }
            start(v, pitch, vel, v.on ? v.fNow : -1, v.on && v.fade == 0); return;
        }
        const int poly = (int)lroundJs(clampd(p("voices"), 1, 8)); int live = 0; Voice* slot = nullptr;
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].fade == 0) live++;
        double from = -1; long long nb = -1;
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].born > nb) { nb = v_[i].born; from = v_[i].fNow; }
        if (live >= poly) {
            Voice* old = nullptr;
            for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && v.fade == 0 && (!old || v.born < old->born)) old = &v; }
            if (old) old->fade = old->fadeN = std::max(1, (int)(.003 * sr_));
        }
        for (int i = 0; i < kV; i++) if (!v_[i].on) { slot = &v_[i]; break; }
        if (!slot) for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (!slot || (v.fade > 0 && (slot->fade == 0 || v.fade < slot->fade))) slot = &v; }
        start(*slot, pitch, vel, from, false);
    }
    void onNoteOff(int pitch) override {
        update();
        if (vm_ > 0) {
            stackDrop(pitch); Voice& v = v_[0];
            if (v.on && v.held && v.note == pitch) {
                if (nStk_ > 0) { const int n = stk_[nStk_ - 1]; v.note = n; v.fGo = noteHz(n); if (glideMs_ <= 0) { v.fNow = v.fGo; design(v, true); } }
                else release(v);
            }
            return;
        }
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && v.held && v.note == pitch) release(v); }
    }
    void onAllOff() override { nStk_ = 0; for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on) { v.held = false; v.fade = v.fadeN = std::max(1, (int)(.003 * sr_)); } } }

    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n; i++) {
            if (blk_ == 0) blockStart();
            double o[2] = {0, 0};
            for (int k = 0; k < kV; k++) if (v_[k].on) tick(v_[k], o);
            dcL_ += .0005 * (o[0] - dcL_); dcR_ += .0005 * (o[1] - dcR_);
            double yl = o[0] - dcL_, yr = o[1] - dcR_;
            if (!std::isfinite(yl) || !std::isfinite(yr)) { emergency(); yl = yr = 0; }
            L[i] = (float)softLimit(yl, .9, 1); R[i] = (float)softLimit(yr, .9, 1); count_++;
            if (++blk_ == kBlk) { blk_ = 0; blockEnd(); }
        }
    }

private:
    // ---- settings ----
    int ntA_ = 0, tpA_ = 4, otA_ = 2, roA_ = 0, vmA_ = 0; bool dirty_ = true;
    int nt_ = 0, tp_ = 4, ot_ = 2, ro_ = 0, vm_ = 0, nl_ = 4;
    double imp_ = 0, ihard_ = 0, idiff_ = 0, nlev_ = 0, vsens_ = 0, aC_ = 0, nNorm_ = 0, nRate_ = 0, nAinc_ = 0, nDc_ = 0, nSus_ = 0, nRc_ = 0; long nDelN_ = 0;
    double mlev_ = 0, mdec_ = 0, mtilt_ = 0, mpick_ = 0, olev_ = 0, osize_ = 1, odec_ = 0, olow_ = 0, ohigh_ = 0, odisp_ = 0, ocoup_ = 0, ocoll_ = 0, opos_ = 0, opmod_ = 0;
    double xlev_ = 0, spread_ = 0, rdamp_ = 0, gain_ = 1, glideMs_ = 0, tune_ = 0, fine_ = 0, aL_ = 0, aH_ = 0, osg_ = 1, apA_ = 0, thC_ = 0, cc_ = 1, ss_ = 0, nSc_ = 0, oin_ = 4;
    double ratio_[kB] = {0}, bg_[kB] = {0};
    // ---- state ----
    Voice* v_ = nullptr;
    double dcL_ = 0, dcR_ = 0, pm_ = 1, pmU_ = 1, mL_ = 0, mR_ = 0, ms_ = 0, oL_ = 0, oR_ = 0, os_ = 0;
    Rng rng_; long long count_ = 0; int blk_ = 0, stk_[kStk] = {0}, nStk_ = 0, repN_ = 0, had_ = 0;
    float drV_[kDrN]; uint32_t drSeq_ = 0;

    void stackDrop(int pitch) { int j = 0; for (int i = 0; i < nStk_; i++) if (stk_[i] != pitch) stk_[j++] = stk_[i]; nStk_ = j; }
    void readAll() {
        const double sr = sr_;
        nt_ = ntA_; tp_ = tpA_; ot_ = otA_; ro_ = roA_; vm_ = vmA_;
        imp_ = p("imp") / 100; ihard_ = p("ihard"); idiff_ = p("idiff") / 100; nlev_ = p("nlev") / 100; vsens_ = p("vsens") / 100;
        const double fc = std::min(100 * std::pow(2.0, p("ncol") * .073), .45 * sr); aC_ = 1 - std::exp(-2 * kPi * fc / sr); nNorm_ = std::sqrt((2 - aC_) / aC_); nRate_ = p("nrate") / sr;
        nAinc_ = 1 / std::max(1.0, p("natt") * 1e-3 * sr); nDc_ = std::exp(-4.6 / std::max(1.0, p("ndec") * 1e-3 * sr)); nSus_ = p("nsus") / 100;
        nRc_ = std::exp(-4.6 / std::max(1.0, p("nrel") * 1e-3 * sr)); nDelN_ = lroundJs(p("ndel") * 1e-3 * sr);
        mlev_ = p("mlev") / 100; mdec_ = p("mdec"); mtilt_ = p("mtilt") / 100; mpick_ = p("mpick") / 100;
        olev_ = p("olev") / 100; osize_ = p("osize"); odec_ = p("odec"); olow_ = p("olow"); ohigh_ = p("ohigh"); odisp_ = p("odisp") / 100; ocoup_ = p("ocoup") / 100;
        ocoll_ = p("ocoll") / 100; opos_ = p("opos") / 100; opmod_ = p("opmod") / 100;
        xlev_ = p("xlev") / 100; spread_ = p("spread") / 100; rdamp_ = p("rdamp") / 100; gain_ = std::pow(10.0, p("gain") / 20); glideMs_ = p("glide"); tune_ = p("tune"); fine_ = p("fine");
        aL_ = 1 - std::exp(-2 * kPi * 250 / sr); aH_ = 1 - std::exp(-2 * kPi * 3000 / sr);
        static const char* const RK[kB] = {"r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8"}, * const GK[kB] = {"g1", "g2", "g3", "g4", "g5", "g6", "g7", "g8"};
        for (int k = 0; k < kB; k++) {
            if (tp_ < 8) { ratio_[k] = TR[tp_][k]; bg_[k] = TG[tp_][k] / 100; } else { ratio_[k] = p(RK[k]); bg_[k] = p(GK[k]) / 100; }
            const double pf = 1 - mpick_ + mpick_ * std::min(1.0, 1.6 * std::fabs(std::sin(kPi * (k + 1) * .21))); bg_[k] *= pf;
        }
        nl_ = ON[ot_]; osg_ = OSG[ot_]; apA_ = -.7 * std::min(1.0, odisp_ + ODX[ot_]);
        thC_ = (1 - .95 * ocoll_) * .6; const double th = ocoup_ * kPi / 4; cc_ = std::cos(th);
        double Tx = .2;
        if (mlev_ > 0 && mdec_ > Tx) Tx = mdec_;
        if (olev_ > 0 && odec_ > Tx) Tx = odec_;
        nSc_ = .015 * std::sqrt(.2 / Tx);
        ss_ = nl_ == 4 ? std::sin(th) / std::sqrt(3.0) : std::sin(th); oin_ = 4;
    }
    double noteHz(int n) const { return 440 * std::pow(2.0, (n - 69 + tune_ + fine_ / 100) / 12); }
    // the per-note part: band and loop coefficients from the note's frequency now; keeps the states
    void design(Voice& v, bool keep) {
        const double sr = sr_, rel = v.held ? 1 : 1 - .97 * rdamp_, f = v.fNow * pm_, sp = spread_;
        for (int k = 0; k < kB; k++) {
            const double fr = f * ratio_[k];
            if (fr >= .45 * sr || bg_[k] <= 0) { v.bOn[k] = false; v.y1[k] = v.y2[k] = 0; continue; }
            double T = mdec_ * std::pow(ratio_[k], mtilt_) * rel; if (T < .005) T = .005;
            const double r = std::pow(10.0, -3 / (T * sr)), th = 2 * kPi * fr / sr;
            v.cth[k] = std::cos(th); v.c1[k] = 2 * r * v.cth[k]; v.c2[k] = r * r; v.sn[k] = std::sin(th); v.gin[k] = v.sn[k] * bg_[k];
            const double pn = sp * (k % 2 ? 1 : -1) * (.3 + .7 * k / 7), a = (pn + 1) * kPi / 4; v.gl[k] = std::cos(a) * std::sqrt(2.0); v.gr[k] = std::sin(a) * std::sqrt(2.0);
            if (!keep || !v.bOn[k]) { v.y1[k] = v.y2[k] = 0; }
            v.bOn[k] = true;
        }
        lines(v, keep, rel);
    }
    struct Cx { double re, im; };
    static Cx lp1(double a, double cw, double sw) { const double b = 1 - a, dr = 1 - b * cw, di = b * sw, m = dr * dr + di * di; return {a * dr / m, -a * di / m}; }
    void lines(Voice& v, bool keep, double rel) {
        const double sr = sr_, f = v.fNow * pm_ * v.pmf * osize_, sp = spread_; v.maxD = 0;
        for (int i = 0; i < kL; i++) {
            if (i >= nl_) { v.lOn[i] = false; continue; }
            const double fi = f * ORT[ot_][i];
            if (fi >= .45 * sr) { v.lOn[i] = false; continue; }
            double D0 = osg_ < 0 ? sr / (2 * fi) : sr / fi; if (D0 > kLine - 8) D0 = kLine - 8;
            double Tm = odec_ * rel, Tl = Tm * std::pow(2.0, olow_ / 33.3), Th = Tm * std::pow(2.0, ohigh_ / 33.3);
            if (Tm < .003) Tm = .003;
            if (Tl < .003) Tl = .003;
            if (Th < .003) Th = .003;
            const double ps = D0 / sr; v.gL[i] = std::pow(10.0, -3 * ps / Tl); v.gM[i] = std::pow(10.0, -3 * ps / Tm); v.gH[i] = std::pow(10.0, -3 * ps / Th);
            const double w = 2 * kPi * fi / sr, cw = std::cos(w), sw = std::sin(w);
            const Cx A = lp1(aL_, cw, sw), B = lp1(aH_, cw, sw);
            const double re = v.gL[i] * A.re + v.gM[i] * (B.re - A.re) + v.gH[i] * (1 - B.re), im = v.gL[i] * A.im + v.gM[i] * (B.im - A.im) + v.gH[i] * (0 - B.im);
            const double pd = -std::atan2(im, re) / w + 4 * (-ap1Phase(apA_, w) / w);
            double dr = D0 - pd; if (dr < 2) dr = 2; v.dr[i] = dr; v.d0[i] = D0; if (D0 > v.maxD) v.maxD = D0;
            const double pn = nl_ > 1 ? sp * (i % 2 ? 1 : -1) * (i < 2 ? .5 : 1) : 0, a = (pn + 1) * kPi / 4;
            v.pl[i] = std::cos(a) * std::sqrt(2.0); v.pr[i] = std::sin(a) * std::sqrt(2.0);
            if (!keep || !v.lOn[i]) { std::memset(v.buf + i * kLine, 0, sizeof(double) * kLine); v.sl[i] = v.sh[i] = 0; for (int j = 0; j < 4; j++) v.apx[i * 4 + j] = v.apy[i * 4 + j] = 0; }
            v.lOn[i] = true;
        }
        v.r2 = nl_ == 1 ? sp * .25 : 0; v.hP = lroundJs(opos_ * .5 * v.dr[0]);
    }
    void start(Voice& v, int note, double vel, double from, bool keep) {
        v.on = true; v.held = true; v.note = note; v.vel = vel; v.born = count_; v.fade = 0;
        v.amp = 1 - vsens_ + vsens_ * vel; v.fGo = noteHz(note); v.fNow = (glideMs_ > 0 && from > 0) ? from : v.fGo; v.pmf = 1; v.env = 0; v.pk = 0; v.quiet = 0;
        if (!keep) { v.hp = 0; std::memset(v.hist, 0, sizeof v.hist); v.wp = 0; v.nLp = 0; v.ph = 0; }
        design(v, keep); excite(v);
    }
    void excite(Voice& v) {
        const double h = clampd(ihard_ + (v.vel - .7) * vsens_ * 60, 0, 100);
        long W = lroundJs(sr_ * (6e-3 * std::pow(.03, h / 100) + .025 * idiff_)); if (W < 3) W = 3;
        v.iW = (int)W; v.iK = 0; v.iNorm = 1.0 / W * (1 + idiff_ * (.5 * std::sqrt((double)W) - 1)); v.iD = idiff_;
        if (nlev_ > 0) { v.nEnv = 0; v.nDl = nDelN_; v.nSt = v.nDl > 0 ? -1 : 0; } else { v.nSt = 3; v.nEnv = 0; }
    }
    void release(Voice& v) { v.held = false; if (v.nSt == -1) v.nSt = 3; else if (v.nSt == 0 || v.nSt == 1) v.nSt = 2; design(v, true); }
    void update() {
        if (!dirty_) return;
        dirty_ = false; const int oOt = ot_; readAll();
        for (int i = 0; i < kV; i++) if (v_[i].on) design(v_[i], ot_ == oOt);
    }
    void blockStart() {
        update();
        pm_ = pitchMod(sr_ / kBlk);   // the pitch wheel and vibrato (the web engine has none: 1)
        const bool pmc = pm_ != pmU_;
        const KeyGlide* kg = keyGlide();
        const double gk = glideMs_ > 0 ? 1 - std::exp(-kBlk / (glideMs_ * 1e-3 * sr_ / 3)) : 1;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue;
            bool rt = pmc;
            if (kg && v.fNow != v.fGo) { kg->goHz(v.kp, v.fNow, v.fGo, gk, keySoft(kBlk / sr_)); rt = true; }
            else if (v.fNow != v.fGo) { v.fNow = std::exp(std::log(v.fNow) + gk * (std::log(v.fGo) - std::log(v.fNow))); if (std::fabs(v.fNow / v.fGo - 1) < 1e-6) v.fNow = v.fGo; rt = true; }
            if (opmod_ > 0) { const double pm = 1 + .03 * opmod_ * std::min(1.0, v.env * 2); if (pm != v.pmf) { v.pmf = pm; if (!rt) lines(v, true, v.held ? 1 : 1 - .97 * rdamp_); } }
            if (rt) design(v, true);
        }
        pmU_ = pm_;
    }
    inline void tick(Voice& v, double* o) {
        double ex = 0;
        if (v.iK < v.iW) { const double e = 1 - std::cos(2 * kPi * v.iK / v.iW); double s = e * v.iNorm * v.amp * imp_; if (v.iD > 0) s *= 1 - v.iD + v.iD * 2 * rng_.white(); ex += s; v.iK++; }
        if (v.nSt != 3) {
            if (v.nSt == -1) { if (--v.nDl <= 0) v.nSt = 0; }
            else {
                if (v.nSt == 0) { v.nEnv += nAinc_; if (v.nEnv >= 1) { v.nEnv = 1; v.nSt = 1; } }
                else if (v.nSt == 1) v.nEnv = nSus_ + (v.nEnv - nSus_) * nDc_;
                else { v.nEnv *= nRc_; if (v.nEnv < 1e-5) { v.nEnv = 0; v.nSt = 3; } }
                double src;
                if (nt_ == 0) src = rng_.white();
                else if (nt_ == 1) { v.nLp += aC_ * (rng_.white() - v.nLp); src = v.nLp * nNorm_; }
                else if (nt_ == 2) { double s = 0; if (rng_.uni() < nRate_) s = 3 * rng_.white(); v.nLp += aC_ * (s - v.nLp); src = v.nLp * std::min(4.0, nNorm_); }
                else {
                    const double dt = v.fNow / sr_; v.ph += dt; if (v.ph >= 1) v.ph -= 1; const double t = v.ph; double b = 0;
                    if (t < dt) { const double x = t / dt; b = x + x - x * x - 1; } else if (t > 1 - dt) { const double x = (t - 1) / dt; b = x * x + x + x + 1; }
                    v.nLp += aC_ * ((2 * t - 1 - b) - v.nLp); src = v.nLp * .2;
                }
                ex += src * v.nEnv * nlev_ * nSc_ * v.amp;
            }
        }
        mL_ = mR_ = ms_ = oL_ = oR_ = os_ = 0;
        if (ro_ == 2) { objectT(v, ex); modalT(v, os_ * .02); } else { modalT(v, ex); objectT(v, ro_ == 1 ? ms_ * .02 : ex); }
        const double os = os_;
        const double l = xlev_ * ex + mlev_ * .25 * mL_ + olev_ * oL_, r = xlev_ * ex + mlev_ * .25 * mR_ + olev_ * oR_;
        const double pa = std::fabs(l) + std::fabs(r); if (pa > v.pk) v.pk = pa;
        const double ao = std::fabs(os); if (ao > v.env) v.env = ao; else v.env *= .9995;
        double g = gain_;
        if (v.fade > 0) { g *= (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; return; } }
        o[0] += g * l; o[1] += g * r;
    }
    inline void modalT(Voice& v, double x) {
        double mL = 0, mR = 0, ms = 0;
        for (int k = 0; k < kB; k++) {
            if (!v.bOn[k]) continue;
            const double y = v.c1[k] * v.y1[k] - v.c2[k] * v.y2[k] + v.gin[k] * x;
            v.y2[k] = v.y1[k]; v.y1[k] = y; mL += v.gl[k] * y; mR += v.gr[k] * y; ms += y;
        }
        mL_ = mL; mR_ = mR; ms_ = ms;
    }
    inline void objectT(Voice& v, double x) {
        double* b = v.buf; const int wp = v.wp;
        double xin = x; if (v.hP >= 1) xin = x - v.hist[(v.hp - v.hP) & kHM];
        v.hist[v.hp] = x; v.hp = (v.hp + 1) & kHM;
        double oL = 0, oR = 0, os = 0;
        for (int i = 0; i < kL; i++) {
            if (!v.lOn[i]) { v.zs[i] = 0; continue; }
            const int o = i * kLine; const double q = wp - v.dr[i]; const int i0 = (int)std::floor(q); const double fr = q - i0;
            const double rd = b[o + (i0 & kLM)] * (1 - fr) + b[o + ((i0 + 1) & kLM)] * fr;
            v.sl[i] += aL_ * (rd - v.sl[i]); v.sh[i] += aH_ * (rd - v.sh[i]);
            double z = v.gL[i] * v.sl[i] + v.gM[i] * (v.sh[i] - v.sl[i]) + v.gH[i] * (rd - v.sh[i]);
            const double a = apA_;
            for (int j = 0; j < 4; j++) { const double t = a * z + v.apx[i * 4 + j] - a * v.apy[i * 4 + j]; v.apx[i * 4 + j] = z; v.apy[i * 4 + j] = t; z = t; }
            if (ocoll_ > 0) { const double az = std::fabs(z), th = thC_; if (az > th) z = (z < 0 ? -1 : 1) * (th - (az - th) * .6); }
            if (z > 8) z = 8; else if (z < -8) z = -8;
            z *= osg_; v.zs[i] = z;
            double rr = rd;
            if (v.r2 > 0) { const double q2 = q + v.r2 * v.dr[i]; const int j0 = (int)std::floor(q2); const double f2 = q2 - j0; rr = b[o + (j0 & kLM)] * (1 - f2) + b[o + ((j0 + 1) & kLM)] * f2; }
            oL += v.pl[i] * rd; oR += v.pr[i] * rr; os += rd; const double ar = std::fabs(rd); if (ar > v.lvB[i]) v.lvB[i] = ar;
        }
        // coupling: an orthogonal mix (cos I + sin P, P antisymmetric and orthogonal): it moves energy between the loops, never adds or loses any
        const double* zs = v.zs; const double cc = cc_, ss = ss_, xi = xin * oin_;
        if (nl_ == 4) {
            const double a0 = zs[0], a1 = zs[1], a2 = zs[2], a3 = zs[3];
            b[wp] = cc * a0 + ss * (a1 + a2 + a3) + xi; b[kLine + wp] = cc * a1 + ss * (-a0 - a2 + a3) + xi;
            b[2 * kLine + wp] = cc * a2 + ss * (-a0 + a1 - a3) + xi; b[3 * kLine + wp] = cc * a3 + ss * (-a0 - a1 + a2) + xi;
        } else if (nl_ == 2) { const double a0 = zs[0], a1 = zs[1]; b[wp] = cc * a0 + ss * a1 + xi; b[kLine + wp] = cc * a1 - ss * a0 + xi; }
        else b[wp] = zs[0] + xi;
        v.wp = (wp + 1) & kLM; oL_ = oL; oR_ = oR; os_ = os;
    }
    void blockEnd() {
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue;
            for (int k = 0; k < kB; k++) { v.y1[k] = flushd(v.y1[k]); v.y2[k] = flushd(v.y2[k]); }
            const bool exciting = v.iK < v.iW || (v.nSt != 3 && (v.nSt <= 0 || v.nEnv > 1e-5));
            if (v.pk < 1e-6) v.quiet += kBlk; else v.quiet = 0;
            v.pk = 0;
            if (!exciting && v.quiet > v.maxD + 256) v.on = false;
        }
        repN_ += kBlk;
        if (repN_ >= sr_ / 30) { repN_ = 0; int n = 0; for (int i = 0; i < kV; i++) if (v_[i].on) n++; if (n || had_) { had_ = n ? 1 : 0; report(); } }
    }
    void report() {
        const Voice* nv = nullptr; int n = 0;
        for (int i = 0; i < kV; i++) if (v_[i].on) { n++; if (!nv || v_[i].born > nv->born) nv = &v_[i]; }
        float* d = drV_; for (int k = 0; k < kDrN; k++) d[k] = 0;
        d[0] = (float)n; d[1] = nv ? (float)nv->fNow : 0.f; d[2] = nv ? (float)nv->nEnv : 0.f; d[3] = (float)tp_; d[4] = (float)ot_; d[5] = (float)ro_;
        d[6] = nv && nv->iK < nv->iW ? 1.f : 0.f; d[7] = (float)vm_;
        for (int k = 0; k < kB; k++) {
            double a = 0;
            for (int i = 0; i < kV; i++) { const Voice& v = v_[i]; if (v.on && v.bOn[k]) { const double s2 = std::max(v.sn[k] * v.sn[k], 1e-6), A = (v.y1[k] * v.y1[k] + v.y2[k] * v.y2[k] - 2 * v.cth[k] * v.y1[k] * v.y2[k]) / s2 * bg_[k] * bg_[k]; if (A > a) a = A; } }
            d[8 + k] = (float)(a > 0 ? 10 * std::log10(a) : -200);
        }
        if (nv && nv->lOn[0]) for (int j = 0; j < 32; j++) { const double q = nv->wp - 1 - nv->dr[0] * j / 32; const int i0 = (int)std::floor(q); d[16 + j] = (float)nv->buf[i0 & kLM]; }
        for (int i = 0; i < kL; i++) {
            double a = 0; for (int k = 0; k < kV; k++) if (v_[k].on && v_[k].lvB[i] > a) a = v_[k].lvB[i];
            d[48 + i] = (float)(a > 0 ? 20 * std::log10(a) : -200); for (int k = 0; k < kV; k++) v_[k].lvB[i] = 0;
        }
        drSeq_++;
    }
    void emergency() {
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i];
            std::memset(v.y1, 0, sizeof v.y1); std::memset(v.y2, 0, sizeof v.y2); std::memset(v.buf, 0, sizeof v.buf); std::memset(v.sl, 0, sizeof v.sl);
            std::memset(v.sh, 0, sizeof v.sh); std::memset(v.apx, 0, sizeof v.apx); std::memset(v.apy, 0, sizeof v.apy); std::memset(v.hist, 0, sizeof v.hist);
        }
        dcL_ = dcR_ = 0;
    }
};

}  // namespace
REGISTER_AL_INSTRUMENT("mlth", Monolith);

}  // namespace inst
}  // namespace al
