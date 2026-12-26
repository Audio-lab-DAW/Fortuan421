// Topograph ('topo'), task TPG (19 Dec 2026): wave terrain + scanned synthesis. An orbit flies over a landscape at the note's
// frequency and the height under it is the sound; the landscape itself ripples like water (a 16 x 16 wave surface that the notes
// push, that a held key keeps pressing and that rain can fall on), so the tone lives.
//   Terrain  - two landscapes out of ten (Hills, Waves, Ridges, Crater, Saddle, Dunes, Plateaus, Organ, Noise, Fractal), 64 x 64
//              heights that wrap round at the edges, morphed; Detail adds the finer hills. Read with a Catmull-Rom (cubic) patch.
//   Orbit    - Ellipse (Squash), Lissajous and Rose and Epicycle (Ratio), or Attractor (a Rossler system whose Chaos goes from a
//              plain tone through period doubling into noise); Size, Centre X / Y, Tilt, Drift (the centre wanders).
//   Ripples  - the wave equation on a 16 x 16 torus, one step a block (Tension, Damping), mixed in by Ripple; Push (note on),
//              Press (a held note keeps pushing), Rain (random drops).
//   Voice    - DC blocker, Drive (tanh), a state-variable filter (Low/Band/High-pass or Off, Key tracking, Env amount), amp ADSR,
//              a mod envelope for the cutoff, Size and Morph; Poly (1..8), Mono, Legato with glide; Hi-Fi runs everything at
//              twice the rate and comes down through a 47-tap half-band filter.
// The web engine plays the same samples: index.html's tpgCore (tools/edits/tpg/tpg_core.js) is this file line for line; any change
// here goes there too. Check: tools/native-lab/tpg_check.py (in ci_local).
// Display report (drRead, 64 numbers): [0] voices sounding, [1] newest voice Hz, [2] its amp envelope, [3] its mod envelope,
// [4] terrain A, [5] terrain B, [6] orbit shape, [7] its morph, [8..39] its orbit trail (16 points x, y, oldest first),
// [40..41] where it is now, [42] its size, [43..62] the ripple surface (5 x 4 samples, row by row), [63] its cutoff Hz.
// Real-time rules: fixed arrays only; settings read at block starts when something changed; no allocation, lock or file access
// in renderSpan(). Landscapes are built again only when Terrain A / B or Detail change (at most every 16 blocks while Detail moves).
#include <cstring>
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kV = 8, kBlk = 32, kT = 64, kTM = kT - 1, kR = 16, kRM = kR - 1, kS = 4096, kDrN = 64, kStk = 16, kTr = 16, kHR = 64, kHRM = kHR - 1;
static const char* const kTerr[] = {"Hills", "Waves", "Ridges", "Crater", "Saddle", "Dunes", "Plateaus", "Organ", "Noise", "Fractal"};
static const char* const kShapes[] = {"Ellipse", "Lissajous", "Rose", "Epicycle", "Attractor"};
static const char* const kRatios[] = {"1:1", "1:2", "2:1", "2:3", "3:2", "3:4", "3:5", "4:5", "5:4", "5:7", "7:5"};
static const int RA[11] = {1, 1, 2, 2, 3, 3, 3, 4, 5, 5, 7}, RB[11] = {1, 2, 1, 3, 2, 4, 5, 5, 4, 7, 5};
static const char* const kFModes[] = {"Low-pass", "Band-pass", "High-pass", "Off"};
static const char* const kVModes[] = {"Poly", "Mono", "Legato"};
static const char* const kQual[] = {"Standard", "Hi-Fi"};
// the half-band filter of Hi-Fi (47 taps, Kaiser 8): the odd taps from the edge to the middle; the even ones are 0
static const double HB[12] = {-3.2368087846022732e-05, 0.00021460425686417524, -0.00069000360080541043, 0.0016906510319408036, -0.0035394678469438628, 0.0066708475820561304,
    -0.011685384108269973, 0.01951168258705124, -0.031906212044827478, 0.05323959921792349, -0.099534583629436915, 0.31606293622138282};
static const double HBC = 0.49999539684182204;

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline long lroundJs(double x) { return x < 0 ? -(long)std::floor(-x + 0.5) : (long)std::floor(x + 0.5); }   // as the page's Math.round
inline double softLimit(double x, double knee, double ceil) {
    const double a = std::fabs(x); if (a <= knee) return x;
    const double room = ceil - knee, over = a - knee, y = knee + room * over / (over + room); return x < 0 ? -y : y;
}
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

// a sine table (4096 steps, read with a straight line between them: -130 dB) so the orbit costs no sin() a sample
struct Tables {
    double sin[kS + 1];
    int nzx[24], nzy[24]; double nzp[24];
    Tables() {
        for (int i = 0; i <= kS; i++) sin[i] = std::sin(2 * kPi * i / kS);
        Rng r; r.seed(0x70906A11u);
        for (int n = 0; n < 24; n++) {
            int fx = 0, fy = 0;
            while (fx == 0 && fy == 0) { fx = (int)std::floor(r.uni() * 7) - 3; fy = (int)std::floor(r.uni() * 7) - 3; }
            nzx[n] = fx; nzy[n] = fy; nzp[n] = r.uni();
        }
    }
};
const Tables& tab() { static const Tables t; return t; }
inline double sinT(double c) { const double* S = tab().sin; c = c - std::floor(c); const double q = c * kS; const int i = (int)std::floor(q); const double f = q - i; return S[i] + (S[i + 1] - S[i]) * f; }
inline double cosT(double c) { return sinT(c + .25); }

// one landscape, kT x kT heights over x, y in [-1, 1) (the edges wrap round), mean 0, the highest point 1. d = Detail 0..1
void terrain(int type, double d, double* T) {
    const double PI = kPi; const Tables& Z = tab(); double mx = 0, sum = 0;
    for (int j = 0; j < kT; j++) {
        const double y = -1 + 2.0 * j / kT, Y = PI * y;
        for (int i = 0; i < kT; i++) {
            const double x = -1 + 2.0 * i / kT, X = PI * x; double z = 0;
            if (type == 0) z = std::cos(X) * std::cos(Y) + d * (.5 * std::cos(2 * X) * std::cos(3 * Y) + .3 * std::sin(3 * X + 2 * Y));
            else if (type == 1) z = std::sin(X + Y) + d * (.5 * std::sin(3 * X - Y) + .25 * std::sin(5 * X + 2 * Y));
            else if (type == 2) { const double s = std::sin(X + 2 * Y), s2 = std::sin(3 * X - Y); z = 1 - 2 * std::sqrt(s * s + .01) + d * (.6 - 1.2 * std::sqrt(s2 * s2 + .01)); }
            else if (type == 3) { const double r = std::sqrt((2 - std::cos(X) - std::cos(Y)) / 4), q = (r - .55) / .12; z = std::cos(PI * (1 + 3 * d) * r) - .6 * std::exp(-q * q); }
            else if (type == 4) z = .5 * (std::cos(X) - std::cos(Y)) + d * .4 * std::cos(2 * X) * std::cos(2 * Y);
            else if (type == 5) z = std::sin(X + .9 * std::sin(Y)) + d * .4 * std::sin(3 * X + 1.5 * std::cos(2 * Y));
            else if (type == 6) { const double h = std::cos(X) * std::cos(Y) + .5 * std::cos(2 * X + Y); z = std::tanh((1.5 + 6 * d) * h); }
            else if (type == 7) { const double b = .5 + .5 * std::cos(Y); for (int k = 1; k <= 8; k++) z += std::sin(k * X) / k * (k == 1 ? 1 : std::pow(d, .5 * (k - 1)) * b); }
            else if (type == 8) {
                for (int n = 0; n < 24; n++) {
                    const int fx = n < 12 ? Z.nzx[n] : 2 * Z.nzx[n], fy = n < 12 ? Z.nzy[n] : 2 * Z.nzy[n];
                    const double a = (n < 12 ? 1 : d) / std::sqrt((double)(fx * fx + fy * fy)); z += a * std::cos(fx * X + fy * Y + 2 * PI * Z.nzp[n]);
                }
            } else {
                const double g = .3 + .45 * d; double a = 1, m = 1;
                for (int o = 0; o < 5; o++) { for (int n = 0; n < 3; n++) { const int q = o * 3 + n; z += a * std::cos(m * (Z.nzx[q] * X + Z.nzy[q] * Y) + 2 * PI * Z.nzp[q]); } a *= g; m *= 2; }
            }
            T[j * kT + i] = z; sum += z;
        }
    }
    const double mean = sum / (kT * kT);
    for (int k = 0; k < kT * kT; k++) { T[k] -= mean; const double a = std::fabs(T[k]); if (a > mx) mx = a; }
    const double s = mx > 1e-12 ? 1 / mx : 1;
    for (int k = 0; k < kT * kT; k++) T[k] *= s;
}
// the orbit's point at phase ph (cycles) for the drawn shapes; the Attractor is the voice's own state
inline void orbit(int shape, int a, int b, double sq, double ph, double* o) {
    if (shape == 0) { o[0] = cosT(ph); o[1] = sinT(ph) * (1 - .95 * sq); }
    else if (shape == 1) { o[0] = sinT(a * ph + .25); o[1] = sinT(b * ph); }
    else if (shape == 2) { const double r = cosT(a * ph); o[0] = r * cosT(ph); o[1] = r * sinT(ph); }
    else { const int k = a + b; o[0] = .62 * cosT(ph) + .38 * cosT(k * ph); o[1] = .62 * sinT(ph) - .38 * sinT(k * ph); }
}
// Catmull-Rom weights
inline void cw(double f, double* w) { w[0] = ((-.5 * f + 1) * f - .5) * f; w[1] = ((1.5 * f - 2.5) * f) * f + 1; w[2] = ((-1.5 * f + 2) * f + .5) * f; w[3] = ((.5 * f - .5) * f) * f; }

struct Voice {
    bool on, held; int note; long long born; double vel, amp, fGo, fNow; int fade, fadeN;
    double ph, ax, ay, az; int aSt; double aE; int mSt; double mE, hz, ic1, ic2, a1, a2, a3, k;
    double dx, dy, tx, ty; long dN; double pl, pr; int slot; double x, y, m, S, fc, inc;
    double trX[kTr], trY[kTr]; int trI, trN; long trS;
};
void clearVoice(Voice& v, int slot) {   // a new voice (as the page's new Voice()): every number 0 except these
    std::memset(&v, 0, sizeof v);
    v.note = 60; v.vel = 1; v.amp = 1; v.fGo = v.fNow = 261.6; v.fadeN = 1; v.k = 2; v.pl = v.pr = 1; v.trS = 1; v.slot = slot;
}

class Topograph : public Instrument {
public:
    Topograph() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        v_ = new Voice[kV];
        for (int i = 0; i < kV; i++) clearVoice(v_[i], i);
        std::memset(drV_, 0, sizeof drV_);
        tab();
        reset();
    }
    ~Topograph() override { delete[] v_; }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"morph", "Morph", "%", 0, 100, 0}, {"det", "Detail", "%", 0, 100, 40}, {"rip", "Ripple", "%", 0, 100, 25}, {"ten", "Tension", "%", 0, 100, 50},
            {"damp", "Damping", "%", 0, 100, 40}, {"push", "Push", "%", 0, 100, 50}, {"press", "Press", "%", 0, 100, 0}, {"rain", "Rain", "%", 0, 100, 0},
            {"size", "Size", "%", 0, 100, 55}, {"cx", "Centre X", "%", -100, 100, 25}, {"cy", "Centre Y", "%", -100, 100, -15}, {"tilt", "Tilt", "deg", -180, 180, 0},
            {"sq", "Squash", "%", 0, 100, 0}, {"chaos", "Chaos", "%", 0, 100, 40}, {"drift", "Drift", "%", 0, 100, 0},
            {"cut", "Cutoff", "Hz", 20, 20000, 9000}, {"res", "Resonance", "%", 0, 100, 15}, {"ktrk", "Key track", "%", 0, 100, 50}, {"fenv", "Env amount", "%", -100, 100, 0},
            {"drive", "Drive", "%", 0, 100, 0},
            {"att", "Attack", "ms", 0, 5000, 6}, {"dec", "Decay", "ms", 1, 10000, 600}, {"sus", "Sustain", "%", 0, 100, 80}, {"rel", "Release", "ms", 1, 10000, 500},
            {"vsens", "Velocity", "%", 0, 100, 50},
            {"eatt", "Attack", "ms", 0, 5000, 0}, {"edec", "Decay", "ms", 1, 10000, 800}, {"esus", "Sustain", "%", 0, 100, 0}, {"erel", "Release", "ms", 1, 10000, 600},
            {"esize", "Env > Size", "%", -100, 100, 0}, {"emorph", "Env > Morph", "%", -100, 100, 0},
            {"spread", "Spread", "%", 0, 100, 40}, {"gain", "Volume", "dB", -24, 12, 0}, {"voices", "Voices", "", 1, 8, 6}, {"glide", "Glide", "ms", 0, 2000, 0},
            {"tune", "Tune", "st", -36, 36, 0}, {"fine", "Fine", "ct", -100, 100, 0}};
        return P;
    }
    // switches: by name (setText) or by index (a number: setExtra)
    void setText(const std::string& key, const std::string& v) override {
        int i;
        if (key == "ta") { if ((i = nameIdx(kTerr, v)) >= 0) taA_ = i; }
        else if (key == "tb") { if ((i = nameIdx(kTerr, v)) >= 0) tbA_ = i; }
        else if (key == "oshape") { if ((i = nameIdx(kShapes, v)) >= 0) shA_ = i; }
        else if (key == "ratio") { if ((i = nameIdx(kRatios, v)) >= 0) raA_ = i; }
        else if (key == "fmode") { if ((i = nameIdx(kFModes, v)) >= 0) fmA_ = i; }
        else if (key == "vmode") { if ((i = nameIdx(kVModes, v)) >= 0) vmA_ = i; }
        else if (key == "hifi") { if ((i = nameIdx(kQual, v)) >= 0) qA_ = i; }
        dirty_ = true;
    }
    void setExtra(const std::string& key, double v) override {
        if (!std::isfinite(v)) return;
        const double i = std::floor(v);
        if (key == "ta") taA_ = (int)clampd(i, 0, 9);
        else if (key == "tb") tbA_ = (int)clampd(i, 0, 9);
        else if (key == "oshape") shA_ = (int)clampd(i, 0, 4);
        else if (key == "ratio") raA_ = (int)clampd(i, 0, 10);
        else if (key == "fmode") fmA_ = (int)clampd(i, 0, 3);
        else if (key == "vmode") vmA_ = (int)clampd(i, 0, 2);
        else if (key == "hifi") qA_ = (int)clampd(i, 0, 1);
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
        for (int i = 0; i < kV; i++) clearVoice(v_[i], i);
        dcL_ = dcR_ = 0; rng_.seed(0x70906AF1u); count_ = 0; blk_ = 0; dirty_ = true; nStk_ = 0; repN_ = 0; pm_ = 1; pmU_ = 1; had_ = 0; drSeq_ = 0;
        u0_ = 0; u1_ = 1; u2_ = 2; std::memset(U_, 0, sizeof U_); std::memset(hbL_, 0, sizeof hbL_); std::memset(hbR_, 0, sizeof hbR_); hbW_ = 0;
        tBuilt_ = false; tAge_ = 1000000000L;
        pitchModReset(); readAll(); terrains();
    }
    void onNoteOn(int pitch, double vel) override {
        update(); if (!(vel > 0)) { onNoteOff(pitch); return; }
        if (vm_ > 0) {
            stackDrop(pitch);
            if (nStk_ >= kStk) { for (int i = 1; i < kStk; i++) stk_[i - 1] = stk_[i]; nStk_ = kStk - 1; }
            stk_[nStk_++] = pitch;
            Voice& v = v_[0];
            for (int i = 1; i < kV; i++) if (v_[i].on) { Voice& u = v_[i]; u.held = false; u.fade = u.fadeN = std::max(1, (int)(.003 * R_)); }
            if (v.on && v.fade == 0 && vm_ == 2 && v.held) { v.note = pitch; v.fGo = noteHz(pitch); if (glideMs_ <= 0) v.fNow = v.fGo; return; }
            start(v, pitch, vel, v.on ? v.fNow : -1, v.on && v.fade == 0); return;
        }
        const int poly = (int)lroundJs(clampd(p("voices"), 1, 8)); int live = 0; Voice* slot = nullptr;
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].fade == 0) live++;
        double from = -1; long long nb = -1;
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].born > nb) { nb = v_[i].born; from = v_[i].fNow; }
        if (live >= poly) {
            Voice* old = nullptr;
            for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && v.fade == 0 && (!old || v.born < old->born)) old = &v; }
            if (old) old->fade = old->fadeN = std::max(1, (int)(.003 * R_));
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
                if (nStk_ > 0) { const int n = stk_[nStk_ - 1]; v.note = n; v.fGo = noteHz(n); if (glideMs_ <= 0) v.fNow = v.fGo; }
                else release(v);
            }
            return;
        }
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && v.held && v.note == pitch) release(v); }
    }
    void onAllOff() override { nStk_ = 0; for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on) { v.held = false; v.fade = v.fadeN = std::max(1, (int)(.003 * R_)); } } }

    void renderSpan(float* L, float* R, int n) override {
        for (int i = 0; i < n; i++) {
            if (blk_ == 0) blockStart();
            double l = 0, r = 0;
            for (int q = 0; q < os_; q++) {
                const double bf = (double)(blk_ * os_ + q) / (kBlk * os_); double a = 0, b = 0;
                for (int k = 0; k < kV; k++) { Voice& v = v_[k]; if (!v.on) continue; const double s = tick(v, bf); a += v.pl * s; b += v.pr * s; }
                if (os_ == 1) { l = a; r = b; } else { hbL_[hbW_] = a; hbR_[hbW_] = b; hbW_ = (hbW_ + 1) & kHRM; }
            }
            if (os_ == 2) {
                const int w = hbW_ - 1; l = HBC * hbL_[(w - 23) & kHRM]; r = HBC * hbR_[(w - 23) & kHRM];
                for (int k = 0; k < 12; k++) { const int a = (w - 2 * k) & kHRM, b = (w - 46 + 2 * k) & kHRM; l += HB[k] * (hbL_[a] + hbL_[b]); r += HB[k] * (hbR_[a] + hbR_[b]); }
            }
            l *= gain_; r *= gain_; dcL_ += .0005 * (l - dcL_); dcR_ += .0005 * (r - dcR_); double yl = l - dcL_, yr = r - dcR_;
            if (!std::isfinite(yl) || !std::isfinite(yr)) { emergency(); yl = yr = 0; }
            L[i] = (float)softLimit(yl, .9, 1); R[i] = (float)softLimit(yr, .9, 1); count_++;
            if (++blk_ == kBlk) { blk_ = 0; blockEnd(); }
        }
    }

private:
    // ---- settings ----
    int taA_ = 0, tbA_ = 3, shA_ = 0, raA_ = 3, fmA_ = 0, vmA_ = 0, qA_ = 0; bool dirty_ = true;
    int ta_ = 0, tb_ = 3, sh_ = 0, ra_ = 3, fm_ = 0, vm_ = 0, os_ = 1;
    double R_ = 48000, morph_ = 0, det_ = 0, rip_ = 0, c2_ = 0, dmp_ = 0, push_ = 0, press_ = 0, rainP_ = 0, size_ = 0, cx_ = 0, cy_ = 0, ct_ = 1, st_ = 0, sq_ = 0;
    double chaos_ = 0, rc_ = 0, rs_ = 0, drift_ = 0, cut_ = 0, res_ = 0, ktrk_ = 0, fenv_ = 0, drive_ = 0, dg_ = 1, dgN_ = 1;
    double aInc_ = 0, aDc_ = 0, aSus_ = 0, aRc_ = 0, eInc_ = 0, eDc_ = 0, eSus_ = 0, eRc_ = 0, esize_ = 0, emorph_ = 0, vsens_ = 0;
    double spread_ = 0, gain_ = 1, glideMs_ = 0, tune_ = 0, fine_ = 0, aDC_ = 0;
    // ---- state ----
    Voice* v_ = nullptr;
    double TA_[kT * kT], TB_[kT * kT], U_[3][kR * kR], hbL_[kHR], hbR_[kHR], wx_[4], wy_[4], oo_[2];
    int u0_ = 0, u1_ = 1, u2_ = 2, hbW_ = 0;
    bool tBuilt_ = false; int tTa_ = -1, tTb_ = -1; double tDet_ = -1; long tAge_ = 0;
    double dcL_ = 0, dcR_ = 0, pm_ = 1, pmU_ = 1;
    Rng rng_; long long count_ = 0; int blk_ = 0, stk_[kStk] = {0}, nStk_ = 0, repN_ = 0, had_ = 0;
    float drV_[kDrN]; uint32_t drSeq_ = 0;

    void stackDrop(int pitch) { int j = 0; for (int i = 0; i < nStk_; i++) if (stk_[i] != pitch) stk_[j++] = stk_[i]; nStk_ = j; }
    void readAll() {
        ta_ = taA_; tb_ = tbA_; sh_ = shA_; ra_ = raA_; fm_ = fmA_; vm_ = vmA_; os_ = qA_ ? 2 : 1; const double R = sr_ * os_; R_ = R;
        morph_ = p("morph") / 100; det_ = p("det") / 100; rip_ = p("rip") / 100; c2_ = .03 + .42 * p("ten") / 100; const double dm = p("damp") / 100; dmp_ = 1 - (.002 + .15 * dm * dm);
        push_ = p("push") / 100; press_ = p("press") / 100; const double rn = p("rain") / 100; rainP_ = rn * rn * 40 * kBlk / sr_;
        size_ = p("size") / 100; cx_ = p("cx") / 100; cy_ = p("cy") / 100; const double tl = p("tilt") / 360; ct_ = cosT(tl); st_ = sinT(tl); sq_ = p("sq") / 100;
        chaos_ = p("chaos") / 100; rc_ = 2.3 + 3.9 * chaos_; rs_ = 1 / (2.6 + 1.6 * rc_); drift_ = p("drift") / 100 * .45;
        cut_ = p("cut"); res_ = p("res") / 100; ktrk_ = p("ktrk") / 100; fenv_ = p("fenv") / 100; drive_ = p("drive") / 100; dg_ = 1 + 9 * drive_; dgN_ = 1 / std::tanh(dg_);
        aInc_ = 1 / std::max(1.0, p("att") * 1e-3 * R); aDc_ = std::exp(-4.6 / std::max(1.0, p("dec") * 1e-3 * R)); aSus_ = p("sus") / 100; aRc_ = std::exp(-4.6 / std::max(1.0, p("rel") * 1e-3 * R));
        eInc_ = 1 / std::max(1.0, p("eatt") * 1e-3 * R); eDc_ = std::exp(-4.6 / std::max(1.0, p("edec") * 1e-3 * R)); eSus_ = p("esus") / 100; eRc_ = std::exp(-4.6 / std::max(1.0, p("erel") * 1e-3 * R));
        esize_ = p("esize") / 100; emorph_ = p("emorph") / 100; vsens_ = p("vsens") / 100;
        spread_ = p("spread") / 100; gain_ = std::pow(10.0, p("gain") / 20); glideMs_ = p("glide"); tune_ = p("tune"); fine_ = p("fine"); aDC_ = 1 - std::exp(-2 * kPi * 8 / R);
    }
    double noteHz(int n) const { return 440 * std::pow(2.0, (n - 69 + tune_ + fine_ / 100) / 12); }
    // the two landscapes: built again when Terrain A / B or Detail changed, at most every 16 blocks while Detail moves
    void terrains() {
        if (tBuilt_ && ta_ == tTa_ && tb_ == tTb_ && det_ == tDet_) return;
        if (tBuilt_ && tAge_ < 16) return;
        tBuilt_ = true; tTa_ = ta_; tTb_ = tb_; tDet_ = det_; tAge_ = 0; terrain(ta_, det_, TA_); terrain(tb_, det_, TB_);
    }
    // the filter's coefficients from the voice's cutoff now (block rate)
    void coef(Voice& v) {
        const double R = R_; double fc = cut_ * std::pow(2.0, (v.note - 60) / 12.0 * ktrk_) * std::pow(2.0, fenv_ * v.mE * 7); fc = clampd(fc, 16, .45 * R); v.fc = fc;
        const double g = std::tan(kPi * fc / R), k = 2 - 1.96 * res_; v.k = k; v.a1 = 1 / (1 + g * (g + k)); v.a2 = g * v.a1; v.a3 = g * v.a2;
    }
    void start(Voice& v, int note, double vel, double from, bool keep) {
        v.on = true; v.held = true; v.note = note; v.vel = vel; v.born = count_; v.fade = 0;
        v.amp = 1 - vsens_ + vsens_ * vel; v.fGo = noteHz(note); v.fNow = (glideMs_ > 0 && from > 0) ? from : v.fGo;
        if (!keep) { v.ph = 0; v.ax = -1; v.ay = -3; v.az = 0; v.aE = 0; v.mE = 0; v.hz = 0; v.ic1 = v.ic2 = 0; v.trN = 0; v.trI = 0; v.dN = 0; v.dx = v.dy = v.tx = v.ty = 0; }
        v.aSt = 0; v.mSt = 0; v.inc = v.fNow * pm_ / R_; v.trS = 1;
        const double sp = spread_ * (v.slot % 2 ? 1 : -1) * (.3 + .7 * (v.slot >> 1) / 3), a = (sp + 1) * kPi / 4; v.pl = std::cos(a) * std::sqrt(2.0); v.pr = std::sin(a) * std::sqrt(2.0);
        coef(v);
        // pressing a note pushes the surface where its orbit flies
        if (push_ > 0) splat(cx_, cy_, push_ * (.4 + .6 * vel) * 1.2);
    }
    void release(Voice& v) { v.held = false; v.aSt = 2; v.mSt = 2; }
    // a push into the ripple surface at x, y: a soft 3 x 3 dent
    void splat(double x, double y, double a) {
        const int ui = (int)std::floor((x + 1) * kR / 2 + .5), uj = (int)std::floor((y + 1) * kR / 2 + .5); double* U = U_[u1_];
        for (int dj = -1; dj <= 1; dj++) for (int di = -1; di <= 1; di++) { const double w = (di == 0 ? 1 : .5) * (dj == 0 ? 1 : .5); U[((uj + dj) & kRM) * kR + ((ui + di) & kRM)] += a * w; }
    }
    void update() {
        if (!dirty_) return;
        dirty_ = false; const double oR = R_; readAll();
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on) { if (R_ != oR && v.fade > 0) v.fade = v.fadeN = 1; coef(v); } }
    }
    void blockStart() {
        update(); tAge_++; terrains();
        pm_ = pitchMod(sr_ / kBlk);   // the pitch wheel and vibrato (the web engine has none: 1)
        const double gk = glideMs_ > 0 ? 1 - std::exp(-kBlk / (glideMs_ * 1e-3 * sr_ / 3)) : 1; int any = 0;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue; any = 1;
            if (v.fNow != v.fGo) { v.fNow = std::exp(std::log(v.fNow) + gk * (std::log(v.fGo) - std::log(v.fNow))); if (std::fabs(v.fNow / v.fGo - 1) < 1e-6) v.fNow = v.fGo; }
            const KeyGlide* kg = keyGlide(); v.inc = (kg ? kg->stepHz(v.fNow, v.fGo) : v.fNow) * pm_ / R_;
            // drift: the orbit's centre wanders to a new random place about twice a second
            if (drift_ > 0) { if (--v.dN <= 0) { v.dN = lroundJs(sr_ * .5 / kBlk); v.tx = rng_.white() * drift_; v.ty = rng_.white() * drift_; } v.dx += .05 * (v.tx - v.dx); v.dy += .05 * (v.ty - v.dy); }
            // Press: a held note keeps pushing the surface where its orbit is
            if (press_ > 0 && v.held) splat(v.x, v.y, press_ * .06 * v.aE);
            coef(v);
        }
        pmU_ = pm_;
        // the ripple surface: one step of the wave equation a block (it only moves while something sounds)
        if (any && rip_ > 0) {
            if (rainP_ > 0 && rng_.uni() < rainP_) { const double x = rng_.white(), y = rng_.white(), a = (.4 + .6 * rng_.uni()) * (rng_.uni() < .5 ? -1 : 1); splat(x, y, a); }
            const double* A = U_[u0_]; const double* B = U_[u1_]; double* C = U_[u2_]; const double c2 = c2_, dm = dmp_;
            for (int j = 0; j < kR; j++) {
                const int r = j * kR, ru = ((j + 1) & kRM) * kR, rd = ((j - 1) & kRM) * kR;
                for (int i = 0; i < kR; i++) {
                    const double b = B[r + i], lap = B[ru + i] + B[rd + i] + B[r + ((i + 1) & kRM)] + B[r + ((i - 1) & kRM)] - 4 * b;
                    double u = b + (b - A[r + i]) * dm + c2 * lap; if (u > 3) u = 3; else if (u < -3) u = -3; else if (u < 1e-30 && u > -1e-30) u = 0; C[r + i] = u;
                }
            }
            const int t = u0_; u0_ = u1_; u1_ = u2_; u2_ = t;
        }
    }
    // the height of the landscape (and its ripples) under x, y; bf: where in the block (the ripples glide from the last step to this one)
    double height(const Voice& v, double x, double y, double bf) {
        double* wx = wx_; double* wy = wy_;
        double u = (x + 1) * kT / 2, w = (y + 1) * kT / 2; const int i0 = (int)std::floor(u), j0 = (int)std::floor(w); cw(u - i0, wx); cw(w - j0, wy); const double m = v.m; double ha = 0, hb = 0;
        for (int b = 0; b < 4; b++) {
            const int r = ((j0 - 1 + b) & kTM) * kT; double sa = 0, sb = 0;
            for (int a = 0; a < 4; a++) { const int c = r + ((i0 - 1 + a) & kTM); if (m < 1) sa += wx[a] * TA_[c]; if (m > 0) sb += wx[a] * TB_[c]; }
            ha += wy[b] * sa; hb += wy[b] * sb;
        }
        double h = ha * (1 - m) + hb * m;
        if (rip_ > 0) {
            u = (x + 1) * kR / 2; w = (y + 1) * kR / 2; const int k0 = (int)std::floor(u), l0 = (int)std::floor(w); const double fu = u - k0, fw = w - l0; const double* P = U_[u0_]; const double* Q = U_[u1_];
            const int a = (l0 & kRM) * kR, b = ((l0 + 1) & kRM) * kR, c0 = k0 & kRM, c1 = (k0 + 1) & kRM; const double w00 = (1 - fu) * (1 - fw), w10 = fu * (1 - fw), w01 = (1 - fu) * fw, w11 = fu * fw;
            const double r0 = w00 * P[a + c0] + w10 * P[a + c1] + w01 * P[b + c0] + w11 * P[b + c1], r1 = w00 * Q[a + c0] + w10 * Q[a + c1] + w01 * Q[b + c0] + w11 * Q[b + c1];
            h += rip_ * .6 * (r0 + (r1 - r0) * bf);
        }
        return h;
    }
    // one voice, one sample at the inner rate
    double tick(Voice& v, double bf) {
        if (v.aSt == 0) { v.aE += aInc_; if (v.aE >= 1) { v.aE = 1; v.aSt = 1; } } else if (v.aSt == 1) v.aE = aSus_ + (v.aE - aSus_) * aDc_; else { v.aE *= aRc_; if (v.aE < 1e-5) { v.aE = 0; v.on = false; return 0; } }
        if (v.mSt == 0) { v.mE += eInc_; if (v.mE >= 1) { v.mE = 1; v.mSt = 1; } } else if (v.mSt == 1) v.mE = eSus_ + (v.mE - eSus_) * eDc_; else v.mE *= eRc_;
        double ox, oy;
        if (sh_ == 4) {
            // the step is rounded to 2^-40 so a last-bit difference of the maths libraries never grows in the chaos
            const double h = std::floor(v.inc * 2 * kPi * .91 * 1099511627776.0 + .5) / 1099511627776.0, c = rc_, ax = v.ax, ay = v.ay, az = v.az;
            const double k1x = -ay - az, k1y = ax + .2 * ay, k1z = .2 + az * (ax - c), mx = ax + .5 * h * k1x, my = ay + .5 * h * k1y, mz = az + .5 * h * k1z;
            const double k2x = -my - mz, k2y = mx + .2 * my, k2z = .2 + mz * (mx - c); v.ax = ax + h * k2x; v.ay = ay + h * k2y; v.az = az + h * k2z;
            if (!(std::fabs(v.ax) + std::fabs(v.ay) + std::fabs(v.az) < 1e3)) { v.ax = -1; v.ay = -3; v.az = 0; }
            ox = v.ax * rs_; oy = v.ay * rs_;
        } else { v.ph += v.inc; if (v.ph >= 1) v.ph -= 1; orbit(sh_, RA[ra_], RB[ra_], sq_, v.ph, oo_); ox = oo_[0]; oy = oo_[1]; }
        double S = size_ * (1 + esize_ * v.mE); if (S < 0) S = 0; else if (S > 1.5) S = 1.5;
        const double x = cx_ + v.dx + S * (ox * ct_ - oy * st_), y = cy_ + v.dy + S * (ox * st_ + oy * ct_); v.x = x; v.y = y; v.S = S;
        double m = morph_ + emorph_ * v.mE; if (m < 0) m = 0; else if (m > 1) m = 1; v.m = m;
        if (--v.trS <= 0) { v.trX[v.trI] = x; v.trY[v.trI] = y; v.trI = (v.trI + 1) % kTr; if (v.trN < kTr) v.trN++; v.trS = std::max(1L, (long)std::floor(R_ / (v.fNow * kTr) * (sh_ == 4 ? 3 : 1))); }
        double s = height(v, x, y, bf);
        v.hz += aDC_ * (s - v.hz); s -= v.hz;
        if (drive_ > 0) s = std::tanh(s * dg_) * dgN_;
        if (fm_ < 3) {
            const double v3 = s - v.ic2, v1 = v.a1 * v.ic1 + v.a2 * v3, v2 = v.ic2 + v.a2 * v.ic1 + v.a3 * v3; v.ic1 = 2 * v1 - v.ic1; v.ic2 = 2 * v2 - v.ic2;
            s = fm_ == 0 ? v2 : (fm_ == 1 ? v1 * v.k : s - v.k * v1 - v2);
        }
        double g = v.aE * v.amp * .32;
        if (v.fade > 0) { g *= (double)v.fade / v.fadeN; if (--v.fade == 0) { v.on = false; return 0; } }
        return s * g;
    }
    void blockEnd() {
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on) { v.ic1 = flushd(v.ic1); v.ic2 = flushd(v.ic2); v.hz = flushd(v.hz); } }
        repN_ += kBlk;
        if (repN_ >= sr_ / 30) { repN_ = 0; int n = 0; for (int i = 0; i < kV; i++) if (v_[i].on) n++; if (n || had_) { had_ = n ? 1 : 0; report(); } }
    }
    void report() {
        const Voice* nv = nullptr; int n = 0;
        for (int i = 0; i < kV; i++) if (v_[i].on) { n++; if (!nv || v_[i].born > nv->born) nv = &v_[i]; }
        float* d = drV_; for (int k = 0; k < kDrN; k++) d[k] = 0;
        d[0] = (float)n; d[1] = nv ? (float)nv->fNow : 0.f; d[2] = nv ? (float)nv->aE : 0.f; d[3] = nv ? (float)nv->mE : 0.f; d[4] = (float)ta_; d[5] = (float)tb_; d[6] = (float)sh_; d[7] = (float)(nv ? nv->m : morph_);
        if (nv) {
            for (int k = 0; k < kTr; k++) { const int j = (nv->trI + k) % kTr; const bool ok = k >= kTr - nv->trN; d[8 + 2 * k] = (float)(ok ? nv->trX[j] : nv->x); d[9 + 2 * k] = (float)(ok ? nv->trY[j] : nv->y); }
            d[40] = (float)nv->x; d[41] = (float)nv->y; d[42] = (float)nv->S; d[63] = (float)nv->fc;
        }
        const double* U = U_[u1_];
        for (int j = 0; j < 4; j++) for (int i = 0; i < 5; i++) d[43 + j * 5 + i] = (float)U[(int)std::floor((j + .5) * kR / 4) * kR + (int)std::floor((i + .5) * kR / 5)];
        drSeq_++;
    }
    void emergency() {
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; v.ic1 = v.ic2 = 0; v.hz = 0; v.ax = -1; v.ay = -3; v.az = 0; }
        std::memset(U_, 0, sizeof U_); std::memset(hbL_, 0, sizeof hbL_); std::memset(hbR_, 0, sizeof hbR_); dcL_ = dcR_ = 0;
    }
};

}  // namespace
REGISTER_AL_INSTRUMENT("topo", Topograph);

}  // namespace inst
}  // namespace al
