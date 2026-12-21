// Piano ('pno'), task PNO (21 Dec 2026): an acoustic piano built as a physical model (Ilja picked a model over samples on 21 Dec), in
// the spirit of modelled pianos such as Pianoteq. Every note is its own set of strings, struck by a felt hammer:
//   Hammer   - a force pulse as long as the felt touches the string (about 4 ms in the bass to 0.5 ms at the top, shorter when played
//              harder), more peaked and brighter the harder it is played (the felt's stiffness grows with the force), through two
//              low-passes set by Hardness, velocity and the Felt mute; it is put into the string at the strike point (a comb: the
//              wave reflected from the near end comes back inverted after strike x period).
//   Strings  - 1 (two polarisations), 2 or 3 strings per key as in a grand (A0-E1 one, F1-A#2 two, the rest three), each a waveguide
//              loop: delay + first-order Thiran fraction + a one-pole loss fitted to the decay at the fundamental and at a high
//              partial (decay rate b1 + b3 f^2) + a cascade of first-order all-passes for the stiffness (partials at
//              k f0 sqrt(1 + B k^2), B per key from measured grands, fitted at the K-th partial). Unison strings are detuned by
//              Unison (cents). The two-stage decay of a real piano (a loud prompt sound that dies fast while the bridge drinks
//              the energy, then a long quiet aftersound) is one extra fast-decaying loop per key for the prompt part and the
//              strings ringing at the aftersound level (Prompt sets the balance); a bridge-coupling model was tried first and
//              killed the treble.
//   Dampers  - a felt lands on the strings when the key comes up (unless the sustain pedal holds them); the top 20 keys have none.
//   Pedals   - sustain (CC 64): dampers up, the strings of every key ring along with what is played (sympathetic resonance: 24
//              tuned loops E1..D#3), with the pedal's own thump and the swish of the dampers; soft (CC 67): una corda, the hammers
//              shift and strike 2 of 3 strings with a softer part of the felt.
//   Noises   - Hammer noise: the knock of the hammer and the action through the frame and soundboard (a low thud, a wooden knock
//              and the felt's slap); Key noise: the key landing on the keybed and coming back up; Damper noise: the damper felts
//              landing; Pedal noise. Each its own slider.
//   Body     - the soundboard: a short dense feedback-delay network (8 lines, size from Body) and the radiation's colour (a wood
//              resonance, presence, the lid as a high shelf); Room: a second, longer network; keys panned across the stereo field
//              as the player (or the audience) hears them.
// Display report (drRead, 64 numbers): [0] keys sounding, [1] sustain pedal, [2] soft pedal, [3] hammer flash (newest strike,
// falls in 0.2 s), [4] key-noise flash, [5] newest key, [6] newest velocity, [7] resonance level dB, [8..51] the 88 keys, two per
// number (a*256+b, a = key 2i, b = key 2i+1, each 0..199: level 0..99 from -60..0 dB, +100 while the key is held), [52] body level
// dB, [53] voices in use, [54] damper flash. Real-time rules: fixed arrays only (allocated in the constructor); settings read when
// something changed; no allocation, lock or file access in renderSpan(). Housekeeping every 32 samples of the instrument's own
// clock, so the output does not depend on the block size.
#include <cstring>
#include "instrument.h"

namespace al {
namespace inst {
namespace {

constexpr double kPi = 3.14159265358979323846, kTau = 2 * kPi;
constexpr int kV = 64, kS = 4, kLine = 8192, kLM = kLine - 1, kMaxM = 12, kEH = 2048, kEHM = kEH - 1, kBlk = 32, kDrN = 64;
constexpr int kNE = 48, kComb = 24, kCombLen = 8192, kCombM = kCombLen - 1, kFdn = 8, kFdnLen = 32768, kFdnM = kFdnLen - 1;
constexpr int kKey0 = 21, kKeys = 88, kNoDamper = 89;   // A0 = 21; keys from F6 (89) up have no dampers
static const char* const kViews[] = {"Player", "Audience", "Mono"};

inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double flushd(double x) { return std::fabs(x) < 1e-25 ? 0 : x; }
inline float flushf(float x) { return std::fabs(x) < 1e-25f ? 0.f : x; }
inline double softLimit(double x, double knee, double ceil) {
    const double a = std::fabs(x); if (a <= knee) return x;
    const double room = ceil - knee, over = a - knee, y = knee + room * over / (over + room); return x < 0 ? -y : y;
}
template <size_t N> int nameIdx(const char* const (&L)[N], const std::string& s) { for (size_t i = 0; i < N; i++) if (s == L[i]) return (int)i; return -1; }
// phase delays (samples) at w (radians per sample)
inline double apDelay(double a, double w) { return (w - 2 * std::atan2(a * std::sin(w), 1 + a * std::cos(w))) / w; }   // (a + z^-1) / (1 + a z^-1)
inline double lpDelay(double p, double w) { return std::atan2(p * std::sin(w), 1 - p * std::cos(w)) / w; }               // (1 - p) / (1 - p z^-1)
inline double lpMag(double p, double w) { return (1 - p) / std::sqrt(1 - 2 * p * std::cos(w) + p * p); }
// piecewise-linear table over keys
inline double tab(const double* k, const double* v, int n, double m) {
    if (m <= k[0]) return v[0];
    for (int i = 1; i < n; i++) if (m <= k[i]) { const double u = (m - k[i - 1]) / (k[i] - k[i - 1]); return v[i - 1] + (v[i] - v[i - 1]) * u; }
    return v[n - 1];
}
// the fundamental's decay (T60, s) of a concert grand's key, measured pianos (aftersound; the prompt part is the bridge's)
static const double kTk[] = {21, 33, 45, 57, 69, 81, 93, 105, 108}, kTv[] = {35, 40, 32, 28, 18, 12, 6, 2.5, 1.8};
// the prompt sound's T60 (what the bridge hears while the unison strings still swing together), measured on the same grand
static const double kPk[] = {21, 36, 48, 60, 72, 84, 96, 108}, kPv[] = {6, 4, 3, 2.6, 1.6, 1.4, 1.2, .8};
// stiffness: log10 B per key (wound bass rising to A0, plain strings rising steadily to C8)
inline double log10B(double m) { return m >= 48 ? -3.97 + 0.038 * (m - 48) : m >= 36 ? -4.04 + .07 * (m - 36) / 12 : -4.04 + 0.033 * (36 - m); }   // fitted to a Yamaha C5's notes
// voicing constants found by ear and by comparing against recordings of a real grand (tools/native-lab/pno_analyse.py); -D overrides
// them for experiments with tools/native-lab/pno_render.cpp. A0/A1: aftersound level below the prompt (dB, + per Prompt);
// PK: prompt loss; CB: octaves of crest fall; KD: high-partial loss; UE: hammer unevenness; CW: crest width (ms); CR: crest level;
// TC: contact time scale; Q: pulse peakedness; FC, FV: hammer low-pass and its velocity span
#ifndef HC_A0
#define HC_A0 4.0
#endif
#ifndef HC_A1
#define HC_A1 20.0
#endif
#ifndef HC_PK
#define HC_PK 4.0
#endif
#ifndef HC_CB
#define HC_CB 30.0
#endif
#ifndef HC_KD
#define HC_KD .015
#endif
#ifndef HC_UE
#define HC_UE .12
#endif
#ifndef HC_CW
#define HC_CW .12
#endif
#ifndef HC_CR
#define HC_CR .5
#endif
#ifndef HC_TC
#define HC_TC 2.0
#endif
#ifndef HC_Q
#define HC_Q 2.0
#endif
#ifndef HC_FC
#define HC_FC 6000.0
#endif
#ifndef HC_FV
#define HC_FV 1.7
#endif
// the level each key needs to sound even (measured on the model at velocity 0.8, dB)
static const double kLk[] = {21, 33, 45, 57, 69, 81, 93, 108}, kLv[] = {8, 4, 1, -1, -1.5, -1, 3, 7};

struct Rng {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t x) { s = x ? x : 0x9E3779B9u; }
    uint32_t next() { uint32_t x = s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s = x; return x; }
    double uni() { return next() / 4294967296.0; }
    double white() { return next() / 2147483648.0 - 1; }
};
inline double hash01(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x / 4294967296.0; }

struct Str {
    float buf[kLine]; int wp, N; double eta, tx, ty, g, p, ly; int M; double ad, ax[kMaxM], ay[kMaxM]; double z, exG;
};
struct Voice {
    bool on, held, sus, damped; int key; long long born; double vel, f0, P;
    int nS, nStr; Str s[kS]; double pr, aft, c, leak, dmp, dmpT, dmpK, sgn[kS];
    // the hammer
    long exN, exT; int tc, tcN; double q, crest, amp, k1, k2, l1, l2, comb; int cD; float eh[kEH]; int ehp;
    double gl, gr, pk, lv, lvR; long quiet;
};
struct NoiseEv {   // a mechanical noise: two decaying sines and a filtered noise burst, after a delay
    bool on; long dly; double c1a, c2a, ya1, ya2, c1b, c2b, yb1, yb2, nAmp, nDec, nAtt, nEnv, nRise, k1, k2, k3, s1, s2, hp, gl, gr; long age;
};
struct Comb { float buf[kCombLen]; int L, wp; double g, gT, gk, lp; };
struct Fdn {
    float line[kFdn][kFdnLen]; int L[kFdn], wp; double g[kFdn], lp[kFdn], kd;
    void clear() { std::memset(line, 0, sizeof line); wp = 0; for (int i = 0; i < kFdn; i++) lp[i] = 0; }
    // in: mono; out: two decorrelated sums
    inline void tick(double in, double& oL, double& oR) {
        double x[kFdn], sum = 0;
        for (int i = 0; i < kFdn; i++) { double r = line[i][(wp - L[i]) & kFdnM]; lp[i] += kd * (r - lp[i]); x[i] = lp[i] * g[i]; sum += x[i]; }
        sum *= 2.0 / kFdn;   // Householder: x - 2/N sum
        oL = x[0] - x[2] + x[4] - x[6]; oR = x[1] - x[3] + x[5] - x[7];
        for (int i = 0; i < kFdn; i++) line[i][wp] = (float)(x[i] - sum + ((i & 1) ? -in : in));
        wp = (wp + 1) & kFdnM;
    }
};
struct Biq {   // RBJ biquad, two channels
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1[2] = {0, 0}, x2[2] = {0, 0}, y1[2] = {0, 0}, y2[2] = {0, 0};
    void peak(double sr, double f, double q, double db) {
        const double A = std::pow(10, db / 40), w = kTau * f / sr, al = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + al / A;
        b0 = (1 + al * A) / a0; b1 = -2 * c / a0; b2 = (1 - al * A) / a0; a1 = -2 * c / a0; a2 = (1 - al / A) / a0;
    }
    void shelfHi(double sr, double f, double db) {
        const double A = std::pow(10, db / 40), w = kTau * f / sr, c = std::cos(w), al = std::sin(w) / 2 * std::sqrt(2.0), sA = 2 * std::sqrt(A) * al, a0 = (A + 1) - (A - 1) * c + sA;
        b0 = A * ((A + 1) + (A - 1) * c + sA) / a0; b1 = -2 * A * ((A - 1) + (A + 1) * c) / a0; b2 = A * ((A + 1) + (A - 1) * c - sA) / a0;
        a1 = 2 * ((A - 1) - (A + 1) * c) / a0; a2 = ((A + 1) - (A - 1) * c - sA) / a0;
    }
    void hp(double sr, double f, double q) {
        const double w = kTau * f / sr, al = std::sin(w) / (2 * q), c = std::cos(w), a0 = 1 + al;
        b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = (1 + c) / 2 / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
    }
    inline double run(int ch, double x) {
        const double y = b0 * x + b1 * x1[ch] + b2 * x2[ch] - a1 * y1[ch] - a2 * y2[ch];
        x2[ch] = x1[ch]; x1[ch] = x; y2[ch] = y1[ch]; y1[ch] = flushd(y); return y;
    }
    void clear() { x1[0] = x1[1] = x2[0] = x2[1] = y1[0] = y1[1] = y2[0] = y2[1] = 0; }
};

class Piano : public Instrument {
public:
    Piano() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        v_ = new Voice[kV]; ne_ = new NoiseEv[kNE]; cb_ = new Comb[kComb]; bd_ = new Fdn; rm_ = new Fdn;
        std::memset(drV_, 0, sizeof drV_);
        reset();
    }
    ~Piano() override { delete[] v_; delete[] ne_; delete[] cb_; delete bd_; delete rm_; }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"hard", "Hardness", "%", 0, 100, 55}, {"dyn", "Dynamics", "%", 0, 100, 55}, {"strike", "Strike point", "%", 6, 20, 12},
            {"felt", "Felt mute", "%", 0, 100, 0},
            {"hnoise", "Hammer noise", "%", 0, 100, 30}, {"knoise", "Key noise", "%", 0, 100, 22}, {"dnoise", "Damper noise", "%", 0, 100, 22},
            {"pnoise", "Pedal noise", "%", 0, 100, 25, false},
            {"unison", "Unison", "ct", 0, 12, 1.0}, {"sus", "Sustain", "%", 10, 300, 115}, {"prompt", "Prompt decay", "%", 0, 100, 50},
            {"hidec", "Tone decay", "%", 0, 100, 65}, {"inharm", "Stiffness", "%", 0, 300, 90}, {"stretch", "Stretch", "%", 0, 200, 100},
            {"damper", "Damper time", "%", 10, 400, 100}, {"age", "Condition", "%", 0, 100, 0},
            {"size", "Body", "%", 0, 100, 100}, {"board", "Soundboard", "%", 0, 100, 55}, {"reso", "Resonance", "%", 0, 100, 45},
            {"room", "Room", "%", 0, 100, 25}, {"bright", "Lid", "%", 0, 100, 65}, {"width", "Width", "%", 0, 100, 75},
            {"voices", "Voices", "", 8, 64, 48, false}, {"gain", "Volume", "dB", -24, 12, 0},
            {"tune", "Tune", "st", -12, 12, 0, false}, {"fine", "Fine", "ct", -50, 50, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        int i; if (key == "view") { if ((i = nameIdx(kViews, v)) >= 0) view_ = i; dirty_ = true; }
    }
    void setExtra(const std::string& key, double v) override {
        if (!std::isfinite(v)) return;
        if (key == "view") { view_ = (int)clampd(std::floor(v), 0, 2); dirty_ = true; }
    }
    void changed(const std::string&) override { dirty_ = true; }
    void settle() override { dirty_ = true; }
    // CC 64 sustain, CC 67 soft (una corda). Pitch bend and the mod wheel do nothing on a piano.
    bool control(int kind, int num, double v) override {
        if (kind == 1 && num == 64) { pedalT_ = v >= .5 ? 1 : 0; return true; }
        if (kind == 1 && num == 67) { softT_ = v >= .5 ? 1 : 0; return true; }
        return kind == 2 || kind == 4 || (kind == 1 && num == 1) || kind == 3;
    }
    int drRead(float* o, uint32_t& seq) const override {
        if (drSeq_ == 0) return 0;
        seq = drSeq_; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN;
    }
    void prepare(double sampleRate) override { sr_ = sampleRate; prepared_ = 0; reset(); }

protected:
    void reset() override {
        for (int i = 0; i < kV; i++) { v_[i].on = false; }
        for (int i = 0; i < kNE; i++) ne_[i].on = false;
        for (int i = 0; i < kComb; i++) { std::memset(cb_[i].buf, 0, sizeof cb_[i].buf); cb_[i].wp = 0; cb_[i].lp = 0; cb_[i].g = cb_[i].gT = 0; }
        bd_->clear(); rm_->clear(); eqA_.clear(); eqB_.clear(); eqC_.clear(); eqD_.clear();
        rng_.seed(0x50A0F00Du); clock_ = 0; born_ = 0; dirty_ = true; pedal_ = pedalT_ = 0; soft_ = softT_ = 0; dcL_ = dcR_ = dcxL_ = dcxR_ = 0;
        hFlash_ = kFlash_ = dFlash_ = 0; lastKey_ = -1; lastVel_ = 0; idle_ = 0; drSeq_ = 0; repN_ = 0; had_ = 0; bodyPk_ = 0; combPk_ = 0;
        pitchModReset(); update(); setupSpaces();
    }
    void onNoteOn(int pitch, double vel) override {
        if (dirty_) update();
        if (!(vel > 0)) { onNoteOff(pitch); return; }
        const int key = pitch + tuneSt_;   // the string that sounds (Tune moves the whole keyboard)
        if (key < kKey0 || key >= kKey0 + kKeys) return;   // a piano has 88 keys
        vel = clampd(vel, .01, 1);
        // a key struck again hits its own strings, still ringing
        Voice* v = nullptr;
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].key == key) { v = &v_[i]; break; }
        if (v) { strike(*v, vel, true); }
        else {
            int nOn = 0; for (int i = 0; i < kV; i++) if (v_[i].on) nOn++;
            for (int i = 0; i < kV && !v; i++) if (!v_[i].on && nOn < maxV_) v = &v_[i];
            if (!v) {   // steal: the quietest key not held (else the oldest)
                double best = 1e30; for (int i = 0; i < kV; i++) { Voice& w = v_[i]; if (!w.on) continue; const double s = w.lv * (w.held ? 1e6 : 1) + 1e-12 * (double)w.born; if (s < best) { best = s; v = &w; } }
                if (!v) return;
            }
            start(*v, key, vel);
        }
        v->held = true; v->sus = false; v->damped = false; v->dmpT = 1;
        // the key's own noises: the key lands on the keybed a moment after the hammer strikes; the hammer's knock
        keyNoise(key, vel, true); hammerNoise(key, vel);
        lastKey_ = key; lastVel_ = vel; hFlash_ = 1; kFlash_ = std::max(kFlash_, .5 + .5 * vel);
    }
    void onNoteOff(int pitch) override {
        const int key = pitch + tuneSt_;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on || v.key != key || !v.held) continue;
            v.held = false; keyNoise(key, v.vel, false);
            if (pedal_ > .5) v.sus = true; else damp(v);
        }
    }
    void onAllOff() override {
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (!v.on) continue; v.held = false; v.sus = false; damp(v, true); }
        pedalT_ = 0;
    }
    void renderSpan(float* L, float* R, int n) override {
        if (dirty_) update();
        for (int i = 0; i < n; i++) {
            if ((clock_ & (kBlk - 1)) == 0) house();
            clock_++;
            if (idle_ > 2) { L[i] = R[i] = 0; continue; }
            double dL = 0, dR = 0, mono = 0;
            // the keys
            for (int k = 0; k < kV; k++) {
                Voice& v = v_[k]; if (!v.on) continue;
                const double b = voiceTick(v);
                dL += b * v.gl; dR += b * v.gr; mono += b;
            }
            // the mechanical noises
            double nL = 0, nR = 0, nM = 0;
            for (int k = 0; k < kNE; k++) {
                NoiseEv& e = ne_[k]; if (!e.on) continue;
                if (e.dly > 0) { e.dly--; continue; }
                const double ya = e.c1a * e.ya1 - e.c2a * e.ya2; e.ya2 = e.ya1; e.ya1 = ya;
                const double yb = e.c1b * e.yb1 - e.c2b * e.yb2; e.yb2 = e.yb1; e.yb1 = yb;
                if (e.nRise < 1) { e.nRise += e.nAtt; if (e.nRise > 1) e.nRise = 1; }
                const double w = rng_.white() * e.nEnv * e.nRise; e.nEnv *= e.nDec;
                e.s1 += e.k1 * (w - e.s1); e.s2 += e.k2 * (e.s1 - e.s2); e.hp += e.k3 * (e.s2 - e.hp);   // a band: two low-passes less a slow one
                const double x = ya + yb + (e.s2 - e.hp);
                nL += x * e.gl; nR += x * e.gr; nM += x; e.age++;
            }
            // the strings of all keys, free with the pedal down (sympathetic resonance)
            double cOut = 0;
            if (combOn_) {
                const double in = (mono + nM * .5) * combIn_;
                for (int k = 0; k < kComb; k++) {
                    Comb& c = cb_[k]; const double r = c.buf[(c.wp - c.L) & kCombM];
                    c.lp += .45 * (r - c.lp); c.g += c.gk * (c.gT - c.g);
                    const double y = c.lp * c.g; c.buf[c.wp] = (float)(y + in); c.wp = (c.wp + 1) & kCombM; cOut += y;
                }
                cOut *= combOut_;
                const double a = std::fabs(cOut); if (a > combPk_) combPk_ = a;
            }
            double xL = dL + nL + cOut * .8, xR = dR + nR + cOut * .8;
            // the soundboard's colour (wood, presence, the lid)
            xL = eqA_.run(0, xL); xR = eqA_.run(1, xR); xL = eqB_.run(0, xL); xR = eqB_.run(1, xR);
            xL = eqC_.run(0, xL); xR = eqC_.run(1, xR); xL = eqD_.run(0, xL); xR = eqD_.run(1, xR);
            // the soundboard's ringing body and the room
            double bL = 0, bR = 0, rL = 0, rR = 0;
            if (boardMix_ > 0) { bd_->tick((mono + nM + cOut) * bdIn_, bL, bR); const double a = std::fabs(bL) + std::fabs(bR); if (a > bodyPk_) bodyPk_ = a; }
            if (roomMix_ > 0) rm_->tick((xL + xR) * rmIn_, rL, rR);
            double oL = (xL + bL * boardMix_ + rL * roomMix_) * outG_, oR = (xR + bR * boardMix_ + rR * roomMix_) * outG_;
            // DC blocker (the hammer's pulse has some) and a soft ceiling
            const double yL = oL - dcxL_ + .9995 * dcL_, yR = oR - dcxR_ + .9995 * dcR_; dcxL_ = oL; dcxR_ = oR; dcL_ = flushd(yL); dcR_ = flushd(yR);
            const double a = std::fabs(yL) + std::fabs(yR); if (a > outPk_) outPk_ = a;
            L[i] = (float)softLimit(yL, .9, 1.6); R[i] = (float)softLimit(yR, .9, 1.6);
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { L[i] = R[i] = 0; emergency(); }
        }
    }

private:
    // ---------------- settings ----------------
    void update() {
        dirty_ = false;
        hard_ = p("hard") / 100; dyn_ = p("dyn") / 100; strike_ = p("strike") / 100; felt_ = p("felt") / 100;
        hn_ = p("hnoise") / 100; kn_ = p("knoise") / 100; dn_ = p("dnoise") / 100; pn_ = p("pnoise") / 100;
        unison_ = p("unison"); sus_ = p("sus") / 100; prompt_ = p("prompt") / 100; hidec_ = p("hidec") / 100; inh_ = p("inharm") / 100;
        stretch_ = p("stretch") / 100; dampT_ = p("damper") / 100; age_ = p("age") / 100; size_ = p("size") / 100; board_ = p("board") / 100;
        reso_ = p("reso") / 100; room_ = p("room") / 100; bright_ = p("bright") / 100; width_ = p("width") / 100;
        maxV_ = (int)clampd(std::floor(p("voices")), 8, kV); gainDb_ = p("gain"); tuneSt_ = (int)std::lround(p("tune")); fine_ = p("fine");
        outG_ = std::pow(10, gainDb_ / 20) * .27;
        boardMix_ = board_ * .55; roomMix_ = room_ * .55; combOn_ = reso_ > 0;
        combIn_ = .02 * reso_; combOut_ = .9;
        // the radiation's colour: a wood resonance (bigger body: lower), presence and the lid (a high shelf), a low cut under the bass
        const double sr = sr_;
        eqA_.hp(sr, 70 + 50 * (1 - size_), .9);   // a soundboard hardly radiates the lowest fundamentals
        eqB_.peak(sr, 95 + 90 * (1 - size_), 1.1, 1.5 + 2.5 * size_);
        eqC_.peak(sr, 2600, .7, -4 + 7 * bright_ - 3 * felt_);
        eqD_.shelfHi(sr, 5500, -10 + 13 * bright_ - 6 * felt_);
        if (prepared_ != sr_ || sizeK_ != size_ || roomK_ != room_) setupSpaces();
    }
    void setupSpaces() {
        prepared_ = sr_; sizeK_ = size_; roomK_ = room_;
        // the soundboard: 8 short lines, longer for a bigger instrument; dark, about 0.25 to 0.45 s
        static const double bms[kFdn] = {2.03, 2.81, 3.67, 4.43, 5.29, 6.17, 7.13, 8.39};
        const double sc = .55 + .75 * size_, Tb = .22 + .25 * size_;
        for (int i = 0; i < kFdn; i++) { bd_->L[i] = std::max(8, (int)std::lround(bms[i] * sc * sr_ / 1000)); bd_->g[i] = std::pow(10, -3.0 * bd_->L[i] / (Tb * sr_)); }
        bd_->kd = 1 - std::exp(-kTau * 2600 / sr_); bdIn_ = .35;
        // the room: 8 longer lines, 0.9 s
        static const double rms[kFdn] = {19.1, 23.7, 29.3, 31.9, 37.1, 41.3, 47.9, 53.3};
        const double Tr = .8 + .6 * room_;
        for (int i = 0; i < kFdn; i++) { rm_->L[i] = std::min(kFdnLen - 2, (int)std::lround(rms[i] * sr_ / 1000)); rm_->g[i] = std::pow(10, -3.0 * rm_->L[i] / (Tr * sr_)); }
        rm_->kd = 1 - std::exp(-kTau * 4200 / sr_); rmIn_ = .18;
        // 24 free strings (E1..D#3): each a loop at its key
        for (int k = 0; k < kComb; k++) { Comb& c = cb_[k]; const double f = 440 * std::pow(2, (28 + k - 69) / 12.0); c.L = std::min(kCombLen - 2, std::max(4, (int)std::lround(sr_ / f))); c.gk = 1 - std::exp(-1 / (.03 * sr_)); }
        setCombGains();
    }
    void setCombGains() {
        for (int k = 0; k < kComb; k++) { Comb& c = cb_[k]; const double T = pedal_ > .5 ? 3.5 * std::max(.3, sus_) : .12; c.gT = std::pow(10, -3.0 * c.L / (T * sr_)) / lpMag(.55, kTau * (sr_ / c.L) / sr_); }
    }
    double keyHz(int key, int strNo, double cents) const {
        // stretch: Railsback's curve, octaves widened to match the strings' stiffness
        const double m = key, st = stretch_ * (m >= 60 ? 32 * std::pow((m - 60) / 48, 2.2) : -28 * std::pow((60 - m) / 39, 2.2));
        const double old = age_ * 14 * (hash01((uint32_t)key * 2654435761u + 7) - .5);   // an old piano: each key a little off
        (void)strNo;
        return 440 * std::pow(2, (m - 69 + (st + old + fine_ + cents) / 100) / 12);
    }
    // ---------------- a key ----------------
    void start(Voice& v, int key, double vel) {
        v.on = true; v.key = key; v.born = ++born_; v.pk = 0; v.lv = 1; v.lvR = 0; v.quiet = 0; v.held = true; v.sus = v.damped = false;
        v.dmp = 1; v.dmpT = 1; v.dmpK = 1 - std::exp(-1 / (.012 * sr_));
        const double m = key;
        v.nS = key <= 28 ? 1 : (key <= 46 ? 2 : 3);
        const int nl = v.nS == 1 ? 2 : v.nS;   // one string: two polarisations
        // unison: the strings of a key a little apart (an old piano more, and unevenly)
        const double r1 = hash01((uint32_t)key * 747796405u + 1), r2 = hash01((uint32_t)key * 2891336453u + 3);
        const double u = unison_ * (1 + age_ * 2.5 * r1) * (.75 + .5 * r2);
        double cents[kS] = {0, 0, 0};
        if (v.nS == 3) { cents[0] = 0; cents[1] = u; cents[2] = -.8 * u; }
        else if (v.nS == 2) { cents[0] = .5 * u; cents[1] = -.5 * u; }
        else { cents[0] = 0; cents[1] = .12 + .1 * u; }
        v.f0 = keyHz(key, 0, 0); v.P = sr_ / v.f0;
        // the decays: fundamental (aftersound), a high partial (b1 + b3 f^2), the prompt part (bridge coupling)
        const double T1 = tab(kTk, kTv, 9, m) * sus_ * (.7 + .3 * size_) * (1 - .35 * age_ * r2);
        const double kd = HC_KD * std::pow(10, -1.5 * hidec_) * (1 + 4 * felt_) * (1 + 1.5 * age_);
        const double B = std::pow(10, log10B(m)) * inh_ * (1.6 - .6 * size_);
        for (int i = 0; i < nl; i++) designString(v.s[i], v.f0 * std::pow(2, cents[i] / 1200), T1, kd, B, m);
        // the two-stage decay: while the unison strings swing together the bridge drains them fast (the prompt sound); what is
        // left out of phase rings on (the aftersound). Modelled as a loop of its own at the key's pitch with the prompt decay,
        // struck with the strings; Prompt decay sets how much of the blow goes there and how fast it dies.
        const double q = clampd(prompt_, 0, 1), Tp = std::min(T1 * .7, tab(kPk, kPv, 8, m) * (.6 + .4 * sus_) * (1.4 - .8 * q));
        v.aft = q > 0 ? std::pow(10, -(HC_A0 + HC_A1 * q) / 20) : 1; v.pr = 1 - v.aft;   // the aftersound's level under the prompt sound
        if (v.pr > 0) { designString(v.s[nl], v.f0, Tp, kd * HC_PK, B, m); v.nS = nl + 1; } else v.nS = nl;
        v.nStr = nl;
        for (int i = v.nS; i < kS; i++) v.s[i].N = 0;
        v.c = 0;
        v.leak = key <= 28 ? .45 : .12;
        for (int i = 0; i < kS; i++) v.sgn[i] = i >= nl ? 0 : (i & 1) ? -1 : 1;
        // where the key sits in the stereo picture
        const double pos = clampd((m - 64.5) / 43.5, -1, 1), pan = view_ == 2 ? 0 : (view_ == 0 ? pos : -pos) * width_;
        v.gl = std::cos((pan + 1) * kPi / 4); v.gr = std::sin((pan + 1) * kPi / 4);
        strike(v, vel, false);
    }
    void designString(Str& s, double f, double T1, double kd, double B, double m) {
        std::memset(s.buf, 0, sizeof s.buf); s.wp = 0; s.tx = s.ty = s.ly = s.z = 0; for (int j = 0; j < kMaxM; j++) s.ax[j] = s.ay[j] = 0;
        const double sr = sr_, w1 = kTau * f / sr, P = sr / f;
        // loss: |H| at f and at a high partial fh
        const double fh = std::min(.42 * sr, std::max(3 * f, 2500.0)), wh = kTau * fh / sr;
        const double invTh = 1 / T1 + kd * (fh / 1000) * (fh / 1000) - kd * (f / 1000) * (f / 1000);
        const double G1 = std::pow(10, -3 / (T1 * f)), Gh = std::pow(10, -3 * (fh / f) / (fh * (1 / invTh))), ratio = std::pow(Gh, 1.0) / G1;   // per pass
        // per pass at fh: the loop passes once per period P; the partial at fh decays by 60 dB in 1/invTh s, i.e. per pass 10^(-3 P/(sr Th))
        const double GhP = std::pow(10, -3 * P * invTh / sr), want = GhP / G1;
        (void)ratio; (void)Gh;
        double lo = 0, hi = .97, pp = 0;
        if (want < 1) { for (int it = 0; it < 50; it++) { const double mid = (lo + hi) / 2, r = lpMag(mid, wh) / lpMag(mid, w1); if (r > want) lo = mid; else hi = mid; } pp = (lo + hi) / 2; }
        for (int it = 0; it < 80 && pp > 1e-4 && G1 / lpMag(pp, w1) > .99999; it++) pp *= .9;   // a loop never gains: the top keys give up some of the high damping
        s.p = pp; s.g = std::min(.99999, G1 / lpMag(pp, w1));
        // stiffness: M first-order all-passes, a fitted so that partial K lands at K f sqrt(1 + B K^2)
        int M = m < 33 ? 12 : m < 45 ? 10 : m < 57 ? 8 : m < 69 ? 6 : m < 81 ? 4 : m < 93 ? 2 : 0;
        const int K = (int)clampd(std::floor(std::min(.45 * sr, 6000.0) / f), 0, 16);
        double ad = 0;
        auto restOf = [&](double a, int MM) { return P - MM * apDelay(a, w1) - lpDelay(pp, w1); };
        if (K < 2 || B <= 0) M = 0;
        if (M > 0) {
            const double wK = kTau * K * f * std::sqrt(1 + B * K * K) / sr;
            if (wK >= kPi * .95) M = 0;
            else {
                auto err = [&](double a) { return wK * (restOf(a, M) + M * apDelay(a, wK) + lpDelay(pp, wK)) - kTau * K; };
                double a0 = -.97, a1 = 0;
                // keep at least 4 samples of plain delay
                if (restOf(a0, M) < 4) { double l = a0, h = 0; for (int it = 0; it < 50; it++) { const double mid = (l + h) / 2; if (restOf(mid, M) < 4) l = mid; else h = mid; } a0 = h; }
                if (err(a1) <= 0) ad = 0;
                else if (err(a0) > 0) ad = a0;
                else { for (int it = 0; it < 50; it++) { const double mid = (a0 + a1) / 2; if (err(mid) > 0) a1 = mid; else a0 = mid; } ad = (a0 + a1) / 2; }
                if (ad == 0) M = 0;
            }
        }
        s.M = M; s.ad = ad;
        // the rest of the period: an integer delay and a Thiran fraction (0.5 .. 1.5 samples)
        const double rest = restOf(ad, M);
        int N = (int)std::floor(rest - .5); if (N < 1) N = 1; if (N > kLine - 4) N = kLine - 4;
        double d = rest - N; double eta = (1 - d) / (1 + d);
        for (int it = 0; it < 4; it++) { const double got = apDelay(eta, w1); d += (rest - N) - got; d = clampd(d, .05, 2.5); eta = (1 - d) / (1 + d); }
        s.N = N; s.eta = eta; s.exG = 1;
    }
    void strike(Voice& v, double vel, bool again) {
        const double m = v.key, sr = sr_;
        v.vel = vel;
        // loudness: Dynamics is the range from the softest to the hardest blow (24 to 54 dB)
        const double range = 18 + 32 * dyn_;
        v.amp = std::pow(10, range * (vel - 1) / 20) * std::pow(10, tab(kLk, kLv, 8, m) / 20);
        // the felt: contact time, how peaked the pulse is, and its brightness
        const double soft = soft_ > .5 ? 1 : 0;
        const double tcMs = HC_TC * std::pow(2, -(m - 60) / 30.0) * (1.2 - .45 * vel) * (1.35 - .7 * hard_) * (1 + 1.5 * felt_) * (1 + .25 * soft);
        v.tc = std::max(2, (int)std::lround(std::min(tcMs * sr / 1000, .5 * v.P)));   // never longer than half a period (the top keys)
        v.q = 1 + HC_Q * vel * (.3 + hard_) * (1 - .7 * felt_);
        const double fc = clampd(HC_FC * std::pow(2, 2.6 * (hard_ - .5)) * std::pow(2, (m - 60) / 36.0) * std::pow(2, HC_FV * (vel - .6)) * std::pow(.2, felt_) * (soft ? .62 : 1), 120, .45 * sr);
        v.tcN = std::max(1, (int)std::lround(HC_CW * (1.3 - .6 * hard_) * (1 + 2 * felt_) * sr / 1000));
        v.crest = HC_CR * std::min(3.0, std::pow(2, -(m - 60) / HC_CB)) * std::pow(vel, 1.1) * (.3 + hard_) * (1 - .85 * felt_) * (soft ? .5 : 1);
        v.k1 = 1 - std::exp(-kTau * fc / sr); v.k2 = 1 - std::exp(-kTau * fc * 1.6 / sr);
        if (!again) { v.l1 = v.l2 = 0; std::memset(v.eh, 0, sizeof v.eh); v.ehp = 0; }
        v.cD = std::min(kEH - 1, std::max(1, (int)std::lround(strike_ * v.P)));
        v.comb = .92;
        v.exT = 0; v.exN = v.tc + v.cD + (long)(.012 * sr);
        // una corda: the first string is barely touched
        // a hammer never meets its strings quite evenly: that part rings on as the aftersound
        const double ue = HC_UE * (1 + age_), A = v.aft;
        if (v.nStr == 3) { v.s[0].exG = (soft ? .12 : 1) * A; v.s[1].exG = (1 - ue) * A; v.s[2].exG = (1 - 1.7 * ue) * A; }
        else if (v.nStr == 2 && v.key > 28) { v.s[0].exG = (soft ? .5 : 1) * A; v.s[1].exG = (1 - 1.3 * ue) * A; }
        else { v.s[0].exG = A; v.s[1].exG = .3 * A; }
        if (v.nS > v.nStr) v.s[v.nStr].exG = v.pr * (v.nStr == 2 && v.key <= 28 ? 1.3 : v.nStr) * (soft ? .7 : 1);
        if (again) { v.dmp = 1; v.dmpT = 1; }
        v.quiet = 0;
    }
    inline double voiceTick(Voice& v) {
        // the hammer's force
        double u = 0;
        if (v.exT < v.exN) {
            double f = 0;
            if (v.exT < v.tc) { const double s = std::sin(kPi * (v.exT + .5) / v.tc); f = v.amp * std::pow(s, v.q); }
            { const long d = v.exT - v.tc / 2; if (d > -v.tcN && d < v.tcN) { const double c = std::cos(kPi * .5 * d / v.tcN); f += v.amp * v.crest * c * c; } }
            v.l1 += v.k1 * (f - v.l1); v.l2 += v.k2 * (v.l1 - v.l2);
            const double e = v.l2; v.eh[v.ehp] = (float)e;
            u = e - v.comb * v.eh[(v.ehp - v.cD) & kEHM]; v.ehp = (v.ehp + 1) & kEHM; v.exT++;
        }
        // the strings
        v.dmp += v.dmpK * (v.dmpT - v.dmp);
        double sum = 0, anti = 0, z[kS];
        const int nl = v.nS;
        for (int i = 0; i < nl; i++) {
            Str& s = v.s[i];
            const double rd = s.buf[(s.wp - s.N) & kLM];
            const double t = s.eta * rd + s.tx - s.eta * s.ty; s.tx = rd; s.ty = t;
            s.ly = s.g * (1 - s.p) * t + s.p * s.ly;
            double x = s.ly; const double a = s.ad;
            for (int j = 0; j < s.M; j++) { const double y = a * x + s.ax[j] - a * s.ay[j]; s.ax[j] = x; s.ay[j] = y; x = y; }
            x *= v.dmp; z[i] = x; sum += x; anti += v.sgn[i] * x;
        }
        const double c = v.c;
        for (int i = 0; i < nl; i++) { Str& s = v.s[i]; s.buf[s.wp] = (float)(z[i] - c * sum + u * s.exG); s.wp = (s.wp + 1) & kLM; }
        const double out = sum + v.leak * anti;
        const double a = std::fabs(out); if (a > v.pk) v.pk = a;
        return out;
    }
    void damp(Voice& v, bool fast = false) {
        if (v.key >= kNoDamper && !fast) { v.damped = true; return; }   // the top keys have no dampers: they ring out
        v.damped = true;
        const double m = v.key, Td = (fast ? .05 : .09 + .45 * std::pow(clampd((96 - m) / 75, 0, 1), 1.5)) * dampT_;
        v.dmpT = std::pow(10, -3 * v.P / (Td * sr_)) ;   // per pass
        v.dmpK = 1 - std::exp(-1 / (.015 * sr_));   // the felt settles in about 15 ms
        if (!fast && dn_ > 0) damperNoise(v);
        dFlash_ = 1;
    }
    // ---------------- the noises ----------------
    NoiseEv* newNoise() {
        NoiseEv* best = nullptr; long oldest = -1;
        for (int i = 0; i < kNE; i++) { if (!ne_[i].on) { best = &ne_[i]; break; } if (ne_[i].age > oldest) { oldest = ne_[i].age; best = &ne_[i]; } }
        std::memset(best, 0, sizeof *best); best->on = true; best->nRise = 1; return best;
    }
    void res(double f, double T, double amp, double& c1, double& c2, double& y1, double& y2) {
        f = clampd(f, 20, .45 * sr_); const double r = std::exp(-6.9 / (T * sr_)), th = kTau * f / sr_;
        c1 = 2 * r * std::cos(th); c2 = r * r; y1 = amp * std::sin(th); y2 = 0;
    }
    void noiseBand(NoiseEv& e, double amp, double T, double fLo, double fHi, double att) {
        e.nAmp = amp; e.nEnv = amp; e.nDec = std::exp(-6.9 / (std::max(.001, T) * sr_));
        e.k1 = 1 - std::exp(-kTau * clampd(fHi, 50, .45 * sr_) / sr_); e.k2 = 1 - std::exp(-kTau * clampd(fHi * 1.3, 50, .45 * sr_) / sr_);
        e.k3 = 1 - std::exp(-kTau * clampd(fLo, 20, .45 * sr_) / sr_); e.nAtt = att > 0 ? 1 / (att * sr_) : 1; e.nRise = att > 0 ? 0 : 1;
    }
    void place(NoiseEv& e, int key) {
        const double pos = clampd((key - 64.5) / 43.5, -1, 1), pan = view_ == 2 ? 0 : (view_ == 0 ? pos : -pos) * width_ * .7;
        e.gl = std::cos((pan + 1) * kPi / 4); e.gr = std::sin((pan + 1) * kPi / 4);
    }
    void hammerNoise(int key, double vel) {
        if (hn_ <= 0) return;
        const double m = key, lv = nz(hn_) * std::pow(vel, 1.6) * std::pow(10, (range() * (vel - 1) * .25) / 20) * 2.8;
        const double up = .45 + .9 * clampd((m - 21) / 87, 0, 1);   // the knock is clearer in the treble
        NoiseEv& e = *newNoise(); place(e, key);
        res(85 + 40 * (1 - size_), .06, lv * .55, e.c1a, e.c2a, e.ya1, e.ya2);              // the frame's thud
        res(900 + 500 * (1 - size_) + 4 * (m - 60), .018, lv * .35 * up, e.c1b, e.c2b, e.yb1, e.yb2);   // the wooden knock
        noiseBand(e, lv * .35 * (.5 + hard_) * (1 - .5 * felt_), .004, 1500, 3500 + 3000 * hard_, 0);   // the felt's slap
    }
    void keyNoise(int key, double vel, bool down) {
        if (kn_ <= 0) return;
        NoiseEv& e = *newNoise(); place(e, key);
        const double r = hash01((uint32_t)key * 977u + (down ? 11 : 29));
        if (down) {   // the key bottoms out on the keybed felt
            const double lv = nz(kn_) * (.15 + .85 * vel * vel) * 1.3;
            e.dly = (long)((.003 + .009 * (1 - vel)) * sr_);
            res(230 + 90 * r, .028, lv, e.c1a, e.c2a, e.ya1, e.ya2);
            res(70 + 20 * r, .04, lv * .6, e.c1b, e.c2b, e.yb1, e.yb2);
            noiseBand(e, lv * .4, .005, 800, 2800, 0);
        } else {      // the key comes back up against the rail
            const double lv = nz(kn_) * (.3 + .4 * vel) * .45;
            res(480 + 160 * r, .016, lv, e.c1a, e.c2a, e.ya1, e.ya2);
            res(160 + 40 * r, .03, lv * .5, e.c1b, e.c2b, e.yb1, e.yb2);
            noiseBand(e, lv * .5, .004, 1000, 4000, 0);
        }
    }
    void damperNoise(Voice& v) {
        const double lv = nz(dn_) * clampd(v.lv * 3, .15, 1) * (.4 + .6 * v.vel) * 1.1;
        NoiseEv& e = *newNoise(); place(e, v.key);
        e.dly = (long)(.004 * sr_);
        res(140 + .8 * v.f0, .025, lv * .4, e.c1a, e.c2a, e.ya1, e.ya2);   // the felt on the string, a muffled bit of its note
        res(std::min(3000.0, 2 * v.f0), .012, lv * .25, e.c1b, e.c2b, e.yb1, e.yb2);
        noiseBand(e, lv * .6, .05, 300, 1200, .006);
    }
    void pedalNoise(bool down) {
        if (pn_ <= 0) return;
        const double lv = nz(pn_) * .6;
        NoiseEv& e = *newNoise(); e.gl = e.gr = std::sqrt(.5);
        res(62, down ? .09 : .07, lv * (down ? .8 : .6), e.c1a, e.c2a, e.ya1, e.ya2);   // the pedal's thump in the case
        res(330, .03, lv * .25, e.c1b, e.c2b, e.yb1, e.yb2);
        noiseBand(e, lv * (down ? .5 : .35), down ? .18 : .08, 200, 1800, down ? .02 : .004);   // all dampers lifting (a swish) or landing
    }
    // a noise slider: 0 off, then -30 dB .. 0 dB (each step sounds like a step)
    static double nz(double x) { return x <= 0 ? 0 : std::pow(10, -30 * (1 - x) / 20); }
    double range() const { return 18 + 32 * dyn_; }
    // ---------------- every 32 samples ----------------
    void house() {
        // pedals glide in their own time (as the real ones take a moment)
        if (pedalT_ != pedal_) {
            const bool down = pedalT_ > .5; pedal_ = pedalT_; pedalNoise(down);
            if (!down) for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && !v.held && v.sus) { v.sus = false; damp(v); } }
            setCombGains();
        }
        soft_ = softT_;
        int n = 0; bool anyNoise = false;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue; n++;
            for (int s = 0; s < v.nS; s++) { Str& q = v.s[s]; q.tx = flushd(q.tx); q.ty = flushd(q.ty); q.ly = flushd(q.ly); for (int j = 0; j < q.M; j++) { q.ax[j] = flushd(q.ax[j]); q.ay[j] = flushd(q.ay[j]); } }
            v.lv = std::max(v.pk, v.lv * .995); if (v.lv > v.lvR) v.lvR = v.lv;
            const bool exciting = v.exT < v.exN;
            if (v.pk < 3e-6 && !exciting) v.quiet += kBlk; else v.quiet = 0;
            v.pk = 0;
            if (v.quiet > (long)(.15 * sr_) && (!v.held || v.quiet > (long)(.5 * sr_))) v.on = false;
        }
        for (int i = 0; i < kNE; i++) { NoiseEv& e = ne_[i]; if (!e.on) continue; anyNoise = true;
            e.ya1 = flushd(e.ya1); e.ya2 = flushd(e.ya2); e.yb1 = flushd(e.yb1); e.yb2 = flushd(e.yb2); e.s1 = flushd(e.s1); e.s2 = flushd(e.s2); e.hp = flushd(e.hp);
            if (e.dly <= 0 && e.age > (long)(.02 * sr_) && std::fabs(e.ya1) + std::fabs(e.yb1) + e.nEnv < 1e-7) e.on = false; }
        for (int k = 0; k < kComb; k++) cb_[k].lp = flushd(cb_[k].lp);
        hFlash_ *= std::exp(-kBlk / (.2 * sr_)); kFlash_ *= std::exp(-kBlk / (.15 * sr_)); dFlash_ *= std::exp(-kBlk / (.15 * sr_));
        // idle: nothing sounding for half a second: stop computing and clear the spaces once
        if (n == 0 && !anyNoise && outPk_ < 1e-7 && pedalT_ == pedal_) { if (idle_ < 3) { idleN_ += kBlk; if (idleN_ > (long)(.5 * sr_)) { if (idle_ < 2) { clearSpaces(); } idle_ = 3; } } }
        else { idle_ = 0; idleN_ = 0; }
        outPk_ = 0;
        repN_ += kBlk;
        if (repN_ >= sr_ / 30) { repN_ = 0; if (n || had_) { had_ = n ? 1 : 0; report(n); } }
    }
    void clearSpaces() {
        for (int i = 0; i < kComb; i++) { std::memset(cb_[i].buf, 0, sizeof cb_[i].buf); cb_[i].lp = 0; }
        bd_->clear(); rm_->clear(); eqA_.clear(); eqB_.clear(); eqC_.clear(); eqD_.clear(); dcL_ = dcR_ = dcxL_ = dcxR_ = 0;
    }
    void report(int n) {
        float* d = drV_; for (int k = 0; k < kDrN; k++) d[k] = 0;
        d[0] = (float)n; d[1] = (float)pedal_; d[2] = (float)soft_; d[3] = (float)hFlash_; d[4] = (float)kFlash_; d[5] = (float)lastKey_; d[6] = (float)lastVel_;
        d[7] = (float)(combPk_ > 1e-9 ? 20 * std::log10(combPk_) : -200);
        int lv[kKeys]; for (int k = 0; k < kKeys; k++) lv[k] = 0;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue; const int k = v.key - kKey0; if (k < 0 || k >= kKeys) continue;
            const double db = v.lvR > 1e-9 ? 20 * std::log10(v.lvR / std::max(1e-7, v.amp)) : -200;
            const int q = (int)clampd(std::lround((db + 60) / 60 * 99), 0, 99) + (v.held ? 100 : 0);
            if (q > lv[k]) lv[k] = q;
            v.lvR = 0;
        }
        for (int i = 0; i < 44; i++) d[8 + i] = (float)(lv[2 * i] * 256 + lv[2 * i + 1]);
        d[52] = (float)(bodyPk_ > 1e-9 ? 20 * std::log10(bodyPk_) : -200); d[53] = (float)n; d[54] = (float)dFlash_;
        bodyPk_ = 0; combPk_ = 0; drSeq_++;
    }
    void emergency() { for (int i = 0; i < kV; i++) v_[i].on = false; for (int i = 0; i < kNE; i++) ne_[i].on = false; clearSpaces(); }

    Voice* v_ = nullptr; NoiseEv* ne_ = nullptr; Comb* cb_ = nullptr; Fdn* bd_ = nullptr; Fdn* rm_ = nullptr;
    Biq eqA_, eqB_, eqC_, eqD_;
    Rng rng_;
    bool dirty_ = true, combOn_ = false;
    long long clock_ = 0, born_ = 0; long idleN_ = 0; int idle_ = 0, repN_ = 0, had_ = 0, view_ = 0, maxV_ = 48, tuneSt_ = 0, lastKey_ = -1;
    double prepared_ = 0, sizeK_ = -1, roomK_ = -1;
    double hard_ = .5, dyn_ = .6, strike_ = .12, felt_ = 0, hn_ = .35, kn_ = .3, dn_ = .25, pn_ = .3, unison_ = 1.2, sus_ = 1, prompt_ = .5, hidec_ = .6, inh_ = 1,
           stretch_ = 1, dampT_ = 1, age_ = 0, size_ = .8, board_ = .5, reso_ = .4, room_ = .15, bright_ = .6, width_ = .7, gainDb_ = 0, fine_ = 0;
    double outG_ = .5, boardMix_ = 0, roomMix_ = 0, combIn_ = 0, combOut_ = 0, bdIn_ = .35, rmIn_ = .18;
    double pedal_ = 0, pedalT_ = 0, soft_ = 0, softT_ = 0, dcL_ = 0, dcR_ = 0, dcxL_ = 0, dcxR_ = 0, outPk_ = 0;
    double hFlash_ = 0, kFlash_ = 0, dFlash_ = 0, lastVel_ = 0, bodyPk_ = 0, combPk_ = 0;
    float drV_[kDrN]; uint32_t drSeq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("pno", Piano);

}  // namespace inst
}  // namespace al
