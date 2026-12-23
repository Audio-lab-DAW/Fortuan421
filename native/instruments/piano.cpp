// Piano ('pno'): an acoustic piano built from three measured instruments (redone 22 Dec 2026: Ilja heard "a weird artificial guitar"
// in the first one, whose strings were waveguide loops struck by an idealized hammer). How it sounds now:
//   Strings  - each key is a set of damped modes, up to 300: every partial of the real string with its real frequency, its beating
//              and two-stage decay (1 to 4 modes a partial, left and right), and how strong it is at that blow. All of it is
//              measured from recordings of a real grand or upright (piano_model.h, tools/piano-lab); no note is a recording: the
//              knobs change the modes. Body picks the instrument: over 85 % the concert grand, 45 to 85 % the studio grand, below
//              the upright (the same steps as the picture); within an instrument it makes the case bigger or smaller.
//   Hammer   - what is left of the recordings when the strings are taken out: the hammer's knock through the soundboard, two
//              strengths a key. Hammer noise sets its level (35 % = as recorded, 100 % = 22 dB louder, 0 % = none). Hammer tone,
//              length and pitch shape it; Hammers (soft felt, felt, hard felt, wood, tacks) also changes how bright the strings
//              are struck, and wood and tacks add their own click.
//   Mechanism- recorded keys and pedals: Key noise (the key landing, and coming back up), Damper noise, Pedal noise.
//   Dampers  - a felt lands on the strings when the key comes up (unless the sustain pedal holds them); the top 20 keys have none.
//   Pedals   - sustain (CC 64): dampers up, the free strings of all keys ring along (sympathetic resonance: a bank of the partials of
//              84 keys, driven by what is played; the top strings have no dampers and always do), and every blow leaves a wash in
//              all of them (a long, dense space, set to the concert grand recorded with and without the pedal); soft (CC 67):
//              una corda.
//   Knobs    - at Hardness 55, Strike point 12, Felt 0, Unison 1, Sustain 100, Prompt 50, Tone decay 65, Stiffness 100, Lid 65,
//              Width 80 and Soundboard 0 the instrument is as measured; every knob moves away from there.
// Display report (drRead, 64 numbers): [0] keys sounding, [1] sustain pedal, [2] soft pedal, [3] hammer flash (newest strike,
// falls in 0.2 s), [4] key-noise flash, [5] newest key, [6] newest velocity, [7] resonance level dB, [8..51] the 88 keys, two per
// number (a*256+b, a = key 2i, b = key 2i+1, each 0..199: level 0..99 from -60..0 dB, +100 while the key is held), [52] body level
// dB, [53] voices in use, [54] damper flash. Real-time rules: fixed arrays only (allocated in the constructor); settings read when
// something changed; no allocation, lock or file access in renderSpan(). Housekeeping every 32 samples of the instrument's own
// clock, so the output does not depend on the block size.
#include <cstring>
#include "../dsp/al_biquad.h"
#include "instrument.h"
#include "piano_model.h"

namespace al {
namespace inst {
namespace {

constexpr double kPi = 3.14159265358979323846, kTau = 2 * kPi;
constexpr int kV = 64, kM = 320, kBlk = 32, kDrN = 64;
constexpr int kNE = 64, kSyKeys = 84, kSyP = 5, kSy = kSyKeys * kSyP + 4, kFl = 16;   // kFl: the delay lines of a space
constexpr int kKey0 = 21, kKeys = 88, kNoDamper = 89;   // A0 = 21; keys from F6 (89) up have no dampers
constexpr int kSyTop = (kNoDamper - kKey0) * kSyP / 8 * 8;   // the first free string without a damper: from here up they always ring along
constexpr int kW = 8;   // modes are computed eight at a time
typedef float Vf __attribute__((vector_size(kW * 4)));
static_assert(kM % kW == 0 && kSy % kW == 0, "whole vectors");
static const char* const kViews[] = {"Player", "Audience", "Mono"};
static const char* const kMats[] = {"Soft felt", "Felt", "Hard felt", "Wood", "Tacks"};
constexpr int kCk = 6;   // the tones of a wooden or metal hammer's click
struct Mat { double colour, edge, tone, click; double f[kCk], t[kCk]; };   // strings struck as if so many blows harder, and their highs up or down (dB an octave above 700 Hz); the knock's tone; the click's level, tones (Hz) and how long they ring (s, 60 dB)
static const Mat kMat[] = {
    {-3.5, -2.2, -.35, 0, {0}, {0}}, {0, 0, 0, 0, {0}, {0}}, {3, 1.3, .3, 0, {0}, {0}},
    {2.5, 1.8, .15, 1.1, {430, 790, 1270, 1930, 2870, 4310}, {.090, .070, .050, .038, .028, .020}},
    {5, 3, .3, .8, {2630, 3710, 5170, 6890, 9050, 11600}, {.085, .070, .058, .046, .036, .028}}};

[[gnu::always_inline]] inline Vf load(const float* p) { Vf v; std::memcpy(&v, p, sizeof v); return v; }
inline void store(float* p, const Vf& v) { std::memcpy(p, &v, sizeof v); }
inline float sum(const Vf& v) { float s = 0; for (int i = 0; i < kW; i++) s += v[i]; return s; }
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double flushd(double x) { return std::fabs(x) < 1e-25 ? 0 : x; }
inline double softLimit(double x, double knee, double ceil) {
    const double a = std::fabs(x); if (a <= knee) return x;
    const double room = ceil - knee, over = a - knee, y = knee + room * over / (over + room); return x < 0 ? -y : y;
}
template <size_t N> int nameIdx(const char* const (&L)[N], const std::string& s) { for (size_t i = 0; i < N; i++) if (s == L[i]) return (int)i; return -1; }
// piecewise-linear table over keys
inline double tab(const double* k, const double* v, int n, double m) {
    if (m <= k[0]) return v[0];
    for (int i = 1; i < n; i++) if (m <= k[i]) { const double u = (m - k[i - 1]) / (k[i] - k[i - 1]); return v[i - 1] + (v[i] - v[i - 1]) * u; }
    return v[n - 1];
}
// how long the free string of a key rings (T60, s) for the sympathetic resonance
static const double kTk[] = {21, 33, 45, 57, 69, 81, 93, 105, 108}, kTv[] = {14, 14, 12, 9, 7, 5, 2.5, 1.2, 1};
// the recordings' strengths by MIDI velocity (Salamander's own map)
static const double kBv[] = {1, 13, 30, 35.5, 40, 45, 48.5, 53.5, 60.5, 68.5, 76.5, 84.5, 92.5, 100.5, 108.5, 116.5, 124, 127},
                    kBs[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 16.4};
inline double db2g(double db) { return std::exp(db * 0.11512925464970228); }

struct Rng {
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t x) { s = x ? x : 0x9E3779B9u; }
    uint32_t next() { uint32_t x = s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s = x; return x; }
    double uni() { return next() / 4294967296.0; }
    double white() { return next() / 2147483648.0 - 1; }
};
inline double hash01(uint32_t x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x / 4294967296.0; }

struct Voice {
    bool on, held, sus, damped, ghost; int key, n; long long born; double vel, f0, level;
    alignas(32) float zr[kM], zi[kM], pr[kM], pi[kM], lr[kM], li[kM], rr[kM], ri[kM], dk[kM];   // state, pole, left and right, damping (1/s)
    long age, delay, rise; int dampSteps, tick; float pk, lv, lvR;
};
struct Clip {   // a recorded noise: one or two strengths, stereo, played once
    bool on; float wash; const pnm::Pcm* p[2][2]; int layers; long dly; double pos, step; float g[2][2], lp[2], lpK, hp[2], hpK, mid, side, env, envK; long age;
};   // wash: how much of it the free strings get; env: a slope over the clip's time (Hammer length)
struct Click { bool on; int n; long left; double zr[kCk], zi[kCk], pr[kCk], pi[kCk]; float gl, gr, wash; };   // a hammer of wood or metal: a few short tones
struct NoiseEv {   // the damper felts: a filtered noise burst
    bool on; long dly; double nAmp, nDec, nAtt, nEnv, nRise, k1, k2, k3, s1, s2, hp, gl, gr; long age; Rng r;   // its own noise, so the sound does not depend on the block size
};
// A space (the soundboard, the room, the free strings' wash): 16 delay lines of prime lengths, mixed by a Hadamard matrix, so that
// every line feeds all the others alike: echoes get dense fast and no line rings on its own (8 lines with a Householder matrix
// did: each kept three quarters of itself, which is heard as a metallic ring). Each line has its own low-pass and gain, set so
// that the lows die in T0 seconds and the sound at fRef in Th seconds whatever the line's length.
inline void hadamard16(double* x) {   // x := H x / 4
    for (int h = 1; h < kFl; h <<= 1) for (int i = 0; i < kFl; i += h << 1) for (int j = i; j < i + h; j++) { const double a = x[j], b = x[j + h]; x[j] = a + b; x[j + h] = a - b; }
    for (int i = 0; i < kFl; i++) x[i] *= .25;
}
inline bool isPrime(int n) { if (n < 2) return false; for (int d = 2; d * d <= n; d++) if (n % d == 0) return false; return true; }
template <int N> struct Space {
    float line[kFl][N]; int L[kFl], wp; double g[kFl], p[kFl], lp[kFl];
    void clear() { std::memset(line, 0, sizeof line); wp = 0; for (int i = 0; i < kFl; i++) lp[i] = 0; }
    static double gainFor(int len, double T, double sr) { return std::pow(10, -3.0 * len / (T * sr)); }
    void set(const double* ms, double scale, double sr, double T0, double Th, double fRef) {
        const double c = std::cos(kTau * fRef / sr);
        for (int i = 0; i < kFl; i++) {
            int n = std::max(2, (int)std::lround(ms[i] * scale * sr / 1000));
            for (;; n++) { bool used = !isPrime(n); for (int j = 0; j < i && !used; j++) used = L[j] == n; if (!used) break; }
            L[i] = std::min(N - 2, n); g[i] = gainFor(L[i], T0, sr);
            const double A = std::pow(gainFor(L[i], Th, sr) / g[i], 2);
            p[i] = A < .999999 ? ((1 - A * c) - std::sqrt(std::max(0.0, (1 - A * c) * (1 - A * c) - (1 - A) * (1 - A)))) / (1 - A) : 0;
        }
    }
    // in: left and right, each into one line (the matrix spreads them); out: two sums that have nothing in common
    inline void tick(double inL, double inR, double& oL, double& oR) {
        double x[kFl];
        for (int i = 0; i < kFl; i++) { const double r = line[i][(wp - L[i]) & (N - 1)]; lp[i] = r + p[i] * (lp[i] - r); x[i] = lp[i] * g[i]; }
        oL = .5 * (x[0] - x[1] + x[2] - x[3] - x[4] + x[5] - x[6] + x[7] + x[8] - x[9] + x[10] - x[11] - x[12] + x[13] - x[14] + x[15]);   // the matrix's rows 5 and 10
        oR = .5 * (x[0] + x[1] - x[2] - x[3] + x[4] + x[5] - x[6] - x[7] - x[8] - x[9] + x[10] + x[11] - x[12] - x[13] + x[14] + x[15]);
        hadamard16(x); x[0] += inL; x[1] += inR;
        for (int i = 0; i < kFl; i++) line[i][wp] = (float)x[i];
        wp = (wp + 1) & (N - 1);
    }
};
struct Allpass {   // smears a sound in time without colouring it: the room's first echoes come as a cloud, not one by one
    float buf[2048]; int d = 1, at = 0;
    void clear() { std::memset(buf, 0, sizeof buf); at = 0; }
    inline double run(double x) { const double v = buf[at], w = x + .6 * v; buf[at] = (float)w; if (++at >= d) at = 0; return v - .6 * w; }
};
struct Biq {   // the shared biquad's shapes, two channels
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1[2] = {0, 0}, x2[2] = {0, 0}, y1[2] = {0, 0}, y2[2] = {0, 0};
    void set(const al::dsp::Biquad& q) { b0 = q.b0; b1 = q.b1; b2 = q.b2; a1 = q.a1; a2 = q.a2; }
    void peak(double sr, double f, double q, double db) { set(al::dsp::Biquad::bell(f, q, db, sr)); }
    void shelfHi(double sr, double f, double db) { set(al::dsp::Biquad::highShelf(f, std::sqrt(.5), db, sr)); }
    void hp(double sr, double f, double q) { set(al::dsp::Biquad::highpass(f, q, sr)); }
    inline double run(int ch, double x) {
        const double y = b0 * x + b1 * x1[ch] + b2 * x2[ch] - a1 * y1[ch] - a2 * y2[ch];
        x2[ch] = x1[ch]; x1[ch] = x; y2[ch] = y1[ch]; y1[ch] = flushd(y); return y;
    }
    void clear() { x1[0] = x1[1] = x2[0] = x2[1] = y1[0] = y1[1] = y2[0] = y2[1] = 0; }
};

class Piano : public Instrument {
public:
    Piano() : bank_(pnm::bank()) {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        v_ = new Voice[kV]; cl_ = new Clip[kNE]; ne_ = new NoiseEv[kNE]; ck_ = new Click[kNE](); bd_ = new Space<8192>; rm_ = new Space<16384>; ws_ = new Space<32768>;
        std::memset(drV_, 0, sizeof drV_);
        reset();
    }
    ~Piano() override { delete[] v_; delete[] cl_; delete[] ne_; delete[] ck_; delete bd_; delete rm_; delete ws_; }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"hard", "Hardness", "%", 0, 100, 55}, {"dyn", "Dynamics", "%", 0, 100, 55}, {"strike", "Strike point", "%", 6, 20, 12},
            {"felt", "Felt mute", "%", 0, 100, 0},
            {"hnoise", "Hammer noise", "%", 0, 100, 35}, {"knoise", "Key noise", "%", 0, 100, 30}, {"dnoise", "Damper noise", "%", 0, 100, 30},
            {"pnoise", "Pedal noise", "%", 0, 100, 30, false},
            {"htone", "Hammer tone", "%", -100, 100, 0}, {"hlen", "Hammer length", "%", 10, 200, 100}, {"hpitch", "Hammer pitch", "st", -12, 12, 0},
            {"unison", "Unison", "ct", 0, 12, 1.0}, {"sus", "Sustain", "%", 10, 300, 100}, {"prompt", "Prompt decay", "%", 0, 100, 50},
            {"hidec", "Tone decay", "%", 0, 100, 65}, {"inharm", "Stiffness", "%", 0, 300, 100}, {"stretch", "Stretch", "%", 0, 200, 100},
            {"damper", "Damper time", "%", 10, 400, 100}, {"age", "Condition", "%", 0, 100, 0},
            {"size", "Body", "%", 0, 100, 75}, {"board", "Soundboard", "%", 0, 100, 20}, {"reso", "Resonance", "%", 0, 100, 45},
            {"room", "Room", "%", 0, 100, 15}, {"bright", "Lid", "%", 0, 100, 65}, {"width", "Width", "%", 0, 100, 80},
            {"voices", "Voices", "", 8, 64, 48, false}, {"gain", "Volume", "dB", -24, 12, 0},
            {"tune", "Tune", "st", -12, 12, 0, false}, {"fine", "Fine", "ct", -50, 50, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        int i; if (key == "view") { if ((i = nameIdx(kViews, v)) >= 0) view_ = i; dirty_ = true; }
        if (key == "hmat") { if ((i = nameIdx(kMats, v)) >= 0) mat_ = i; }
    }
    void setExtra(const std::string& key, double v) override {
        if (!std::isfinite(v)) return;
        if (key == "view") { view_ = (int)clampd(std::floor(v), 0, 2); dirty_ = true; }
        if (key == "hmat") mat_ = (int)clampd(std::floor(v), 0, 4);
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
        for (int i = 0; i < kV; i++) v_[i].on = false;
        for (int i = 0; i < kNE; i++) { ne_[i].on = cl_[i].on = ck_[i].on = false; }
        rng_.seed(0x50A0F00Du); clock_ = 0; born_ = 0; dirty_ = true; pedal_ = pedalT_ = 0; soft_ = softT_ = 0;
        hFlash_ = kFlash_ = dFlash_ = 0; lastKey_ = -1; lastVel_ = 0; idle_ = 0; idleN_ = 0; drSeq_ = 0; repN_ = 0; had_ = 0; bodyPk_ = 0; combPk_ = 0; outPk_ = 0;
        clearSpaces(); pitchModReset(); update(); setupSpaces(); setupSympathy();
    }
    void onNoteOn(int pitch, double vel) override {
        if (dirty_) update();
        if (!(vel > 0)) { onNoteOff(pitch); return; }
        const int key = pitch + tuneSt_;   // the string that sounds (Tune moves the whole keyboard)
        if (key < kKey0 || key >= kKey0 + kKeys || !bank_.ok) return;   // a piano has 88 keys
        vel = clampd(vel, .01, 1);
        // a key struck again: the blow comes on top of the string still ringing, which the hammer partly stops
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].key == key) { Voice& w = v_[i]; w.held = w.sus = false; if (!w.ghost) { w.ghost = true; if (!w.damped) decayBy(w, 9); } }
        Voice* v = nullptr; int nOn = 0;
        for (int i = 0; i < kV; i++) if (v_[i].on) nOn++; else if (!v) v = &v_[i];
        if (!v || nOn >= maxV_) {   // steal: the quietest key not held (else the oldest)
            double best = 1e30; for (int i = 0; i < kV; i++) { Voice& w = v_[i]; if (!w.on) continue; const double s = w.lv * (w.held ? 1e6 : 1) + 1e-12 * (double)w.born; if (s < best) { best = s; v = &w; } }
        }
        strike(*v, key, vel);
        // the key lands on the keybed a moment after the hammer is thrown
        keyNoise(key, vel, true);
        lastKey_ = key; lastVel_ = vel; hFlash_ = 1; kFlash_ = std::max(kFlash_, .5 + .5 * vel); syDirty_ = true;
    }
    void onNoteOff(int pitch) override {
        const int key = pitch + tuneSt_;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on || v.key != key || !v.held) continue;
            v.held = false; keyNoise(key, v.vel, false);
            for (int j = 0; j < kV; j++) { Voice& w = v_[j]; if (!w.on || w.key != key || w.held || w.damped) continue; if (pedal_ > .5) w.sus = true; else damp(w, false, &w == &v); }
        }
    }
    void onAllOff() override {
        for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (!v.on) continue; v.held = false; v.sus = false; damp(v, true, false); }
        pedalT_ = 0;
    }
    void renderSpan(float* L, float* R, int n) override {
        if (dirty_) update();
        for (int done = 0; done < n;) {
            const int at = (int)(clock_ & (kBlk - 1));
            if (at == 0) house();
            const int m = std::min(n - done, kBlk - at);
            clock_ += m;
            if (idle_ > 2) for (int i = 0; i < m; i++) L[done + i] = R[done + i] = 0;
            else chunk(L + done, R + done, m);
            done += m;
        }
    }

private:
    void chunk(float* L, float* R, int n) {   // at most kBlk frames, between two calls of house()
        float dL[kBlk] = {0}, dR[kBlk] = {0};
        for (int k = 0; k < kV; k++) if (v_[k].on) voiceRun(v_[k], dL, dR, n);
        float str[kBlk]; for (int i = 0; i < n; i++) str[i] = .6f * (dL[i] + dR[i]);   // what the wash does not get: most of the strings, the pedal's noise, a hammer turned up
        for (int k = 0; k < kNE; k++) if (cl_[k].on) clipRun(cl_[k], dL, dR, str, n);
        for (int k = 0; k < kNE; k++) if (ck_[k].on) clickRun(ck_[k], dL, dR, str, n);
        for (int k = 0; k < kNE; k++) {
            NoiseEv& e = ne_[k]; if (!e.on) continue;
            for (int i = 0; i < n; i++) {
                if (e.dly > 0) { e.dly--; continue; }
                if (e.nRise < 1) { e.nRise += e.nAtt; if (e.nRise > 1) e.nRise = 1; }
                const double w = e.r.white() * e.nEnv * e.nRise; e.nEnv *= e.nDec;
                e.s1 += e.k1 * (w - e.s1); e.s2 += e.k2 * (e.s1 - e.s2); e.hp += e.k3 * (e.s2 - e.hp);   // a band: two low-passes less a slow one
                const double x = e.s2 - e.hp; dL[i] += (float)(x * e.gl); dR[i] += (float)(x * e.gr); e.age++;
            }
        }
        float mono[kBlk], sL[kBlk] = {0}, sR[kBlk] = {0};
        for (int i = 0; i < n; i++) mono[i] = dL[i] + dR[i];
        if (syOn_) sympathyRun(mono, sL, sR, n);
        if (wsOn_) washRun(mono, str, sL, sR, n);
        for (int i = 0; i < n; i++) {
            double xL = dL[i] + sL[i], xR = dR[i] + sR[i];
            // the case (smaller: thinner and boxier), presence and the lid
            xL = eqA_.run(0, xL); xR = eqA_.run(1, xR); xL = eqB_.run(0, xL); xR = eqB_.run(1, xR);
            xL = eqC_.run(0, xL); xR = eqC_.run(1, xR); xL = eqD_.run(0, xL); xR = eqD_.run(1, xR);
            // more soundboard than the recordings hold, and the room
            double bL = 0, bR = 0, rL = 0, rR = 0;
            if (boardMix_ > 0) { const double m = xL + xR; bdLp_ += bdK_ * (m - bdLp_); bd_->tick((m + .8 * bdLp_) * bdIn_, 0, bL, bR); }   // one board; it answers the lows most
            if (roomMix_ > 0) {
                double aL = xL * rmIn_, aR = xR * rmIn_; for (int k = 0; k < 3; k++) { aL = rmAp_[0][k].run(aL); aR = rmAp_[1][k].run(aR); }
                rm_->tick(aL, aR, rL, rR);
            }
            const double a0 = std::fabs(xL) + std::fabs(xR); if (a0 > bodyPk_) bodyPk_ = a0;
            const double oL = (xL + bL * boardMix_ + rL * roomMix_) * outG_, oR = (xR + bR * boardMix_ + rR * roomMix_) * outG_;
            const double yL = oL - dcxL_ + .9995 * dcL_, yR = oR - dcxR_ + .9995 * dcR_; dcxL_ = oL; dcxR_ = oR; dcL_ = flushd(yL); dcR_ = flushd(yR);
            const double a = std::fabs(yL) + std::fabs(yR); if (a > outPk_) outPk_ = a;
            L[i] = (float)softLimit(yL, .8, 1.3); R[i] = (float)softLimit(yR, .8, 1.3);
            if (!std::isfinite(L[i]) || !std::isfinite(R[i])) { L[i] = R[i] = 0; emergency(); }
        }
    }
    // ---------------- settings ----------------
    void update() {
        dirty_ = false;
        hard_ = p("hard") / 100; dyn_ = p("dyn") / 100; strike_ = p("strike") / 100; felt_ = p("felt") / 100;
        hn_ = p("hnoise") / 100; kn_ = p("knoise") / 100; dn_ = p("dnoise") / 100; pn_ = p("pnoise") / 100;
        htone_ = p("htone") / 100; hlen_ = p("hlen") / 100; hpitch_ = p("hpitch");
        unison_ = p("unison"); sus_ = p("sus") / 100; prompt_ = p("prompt") / 100; hidec_ = p("hidec") / 100; inh_ = p("inharm") / 100;
        stretch_ = p("stretch") / 100; dampT_ = p("damper") / 100; age_ = p("age") / 100; size_ = p("size") / 100; board_ = p("board") / 100;
        reso_ = p("reso") / 100; room_ = p("room") / 100; bright_ = p("bright") / 100; width_ = p("width") / 100;
        maxV_ = (int)clampd(std::floor(p("voices")), 8, kV); gainDb_ = p("gain"); tuneSt_ = (int)std::lround(p("tune")); fine_ = p("fine");
        model_ = size_ > .85 ? 1 : size_ >= .45 ? 0 : 2;   // concert grand, studio grand, upright
        const double mid = model_ == 1 ? .85 : model_ == 0 ? .75 : .2, big = size_ - mid;   // (at 100 % the concert grand gets a little warmth: its recordings are thin around 130 Hz)
        outG_ = db2g(gainDb_) * .5;
        boardMix_ = board_ * .28; roomMix_ = room_ * .55;
        const double sr = sr_;
        eqA_.set(al::dsp::Biquad::lowShelf(170, std::sqrt(.5), clampd(big * 16, -6, 6), sr));
        eqB_.peak(sr, 420, .9, clampd(-big * 9, -4, 4));
        eqC_.peak(sr, 2600, .7, 8 * (bright_ - .65));
        eqD_.shelfHi(sr, 5000, 16 * (bright_ - .65));
        if (prepared_ != sr_ || sizeK_ != size_ || roomK_ != room_ || susK_ != sus_) setupSpaces();
        const double sk = fine_ + 1e3 * stretch_ + 1e6 * inh_;
        if (syKey_ != sk || sySr_ != sr_) setupSympathy();
    }
    void setupSpaces() {
        prepared_ = sr_; sizeK_ = size_; roomK_ = room_; susK_ = sus_;
        // the soundboard: short lines (the first echo after 5 ms), longer for a bigger instrument; dark, 0.3 to 0.55 s
        static const double bms[kFl] = {5.1, 6.7, 8.3, 9.7, 11.3, 12.7, 14.3, 15.7, 17.3, 18.9, 20.3, 21.9, 23.3, 24.9, 26.9, 29.3};
        const double Tb = .3 + .25 * size_;
        bd_->set(bms, .55 + .6 * size_, sr_, Tb, .3 * Tb, 2600); bdIn_ = .54; bdK_ = 1 - std::exp(-kTau * 160 / sr_);
        // the room: 0.8 to 1.4 s, the highs (4 kHz) not half as long; three all-passes a side smear what goes in
        static const double rms[kFl] = {21.3, 24.7, 27.9, 31.1, 34.9, 38.3, 42.1, 45.7, 49.9, 53.3, 58.1, 62.9, 67.3, 72.7, 77.9, 83.3};
        static const double aps[2][3] = {{3.1, 5.3, 8.9}, {3.7, 6.1, 9.7}};
        const double Tr = .8 + .6 * room_;
        rm_->set(rms, 1, sr_, Tr, .45 * Tr, 4000); rmIn_ = .8;
        for (int c = 0; c < 2; c++) for (int k = 0; k < 3; k++) rmAp_[c][k].d = (int)clampd(std::lround(aps[c][k] * sr_ / 1000), 1, 2047);
        // the free strings' wash (sustain pedal down): all the strings answer the blow; measured on the concert grand played with
        // and without the pedal (the level between the partials): 11 s in the lows, 3.5 s at 2.5 kHz; 0.25 s once the dampers are back
        static const double wms[kFl] = {40.9, 44.3, 48.1, 52.7, 56.9, 61.3, 65.9, 70.1, 74.3, 79.9, 84.7, 89.3, 94.1, 99.7, 104.9, 110.3};
        ws_->set(wms, 1, sr_, 11 * std::max(.3, sus_), 3.5 * std::max(.3, sus_), 2500);
        for (int i = 0; i < kFl; i++) { wsG_[1][i] = ws_->g[i]; wsG_[0][i] = Space<32768>::gainFor(ws_->L[i], .25, sr_); if (pedal_ <= .5) ws_->g[i] = wsG_[0][i]; }
        wsK_ = 1 - std::exp(-kTau * 250 / sr_);
    }
    double keyHz(int key) const {
        // stretch: Railsback's curve, octaves widened to match the strings' stiffness
        const double m = key, st = stretch_ * (m >= 60 ? 32 * std::pow((m - 60) / 48, 2.2) : -28 * std::pow((60 - m) / 39, 2.2));
        const double old = age_ * 14 * (hash01((uint32_t)key * 2654435761u + 7) - .5);   // an old piano: each key a little off
        return 440 * std::pow(2, (m - 69 + (st + old + fine_) / 100) / 12);
    }
    const pnm::Note& measured(int key) const {
        const std::vector<pnm::Note>& N = bank_.pianos[(size_t)model_].notes; const pnm::Note* b = &N[0];
        for (const pnm::Note& n : N) if (std::abs(n.key - key) < std::abs(b->key - key)) b = &n;
        return *b;
    }
    // a partial's level (dB) at a blow between the measured ones, and a little beyond them
    static double gainAt(const float* g, double s) {
        const double* at = pnm::kBlowAt; constexpr int n = pnm::kBlow;
        if (s <= at[0]) return g[0] - std::min(4.0, at[0] - s) * (g[1] - g[0]) / (at[1] - at[0]);
        if (s >= at[n - 1]) return g[n - 1] + std::min(6.0, s - at[n - 1]) * (g[n - 1] - g[n - 3]) / (at[n - 1] - at[n - 3]);
        int i = 1; while (s > at[i]) i++;
        const double u = (s - at[i - 1]) / (at[i] - at[i - 1]); return g[i - 1] + (g[i] - g[i - 1]) * u;
    }
    // ---------------- a key ----------------
    void strike(Voice& v, int key, double vel) {
        const pnm::Note& N = measured(key); const double sr = sr_;
        const double r1 = hash01((uint32_t)key * 747796405u + 1), r2 = hash01((uint32_t)key * 2891336453u + 3), r3 = hash01((uint32_t)key * 1597334677u + 5);
        v.on = true; v.key = key; v.born = ++born_; v.vel = vel; v.pk = 0; v.lv = 1; v.lvR = 0; v.held = true; v.sus = v.damped = v.ghost = false; v.dampSteps = 0; v.tick = 0;
        v.f0 = keyHz(key); v.age = 0;
        // how hard: the recording's strength for this velocity, never twice exactly the same; Hardness plays its colour harder or softer
        const double blow = tab(kBv, kBs, 18, vel * 127) + .35 * rng_.white(), colour = blow + (hard_ - .55) * 13 + kMat[mat_].colour + age_ * 3 * (r3 - .5) - 2.5 * soft_;
        const double ext = -(1 - vel) * 30 * std::max(0.0, dyn_ - .25) + (1 - vel) * 24 * std::max(0.0, .25 - dyn_) + .5 * rng_.white() + age_ * 4 * (r1 - .5) - 2.5 * soft_;
        // the level belongs to the blow, the colour to the colour: the difference in loudness is taken back
        double e0 = 0, e1 = 0;
        for (const pnm::Partial& q : N.partials) {
            double a = 0; for (int j = 0; j < q.nModes; j++) { const pnm::Mode& o = N.modes[(size_t)(q.first + j)]; a += o.lr * o.lr + o.li * o.li + o.rr * o.rr + o.ri * o.ri; }
            e0 += a * db2g(2 * gainAt(q.gain, blow)); e1 += a * db2g(2 * gainAt(q.gain, colour));
        }
        const double lev = db2g(ext) * std::sqrt(e0 / std::max(1e-20, e1)) * (1 - .25 * felt_);
        v.level = std::sqrt(std::max(1e-14, e0)) * db2g(ext);
        const double scale = v.f0 / N.f1, B = N.B, nyq = .45 * sr;
        const double u = unison_ * (1 + age_ * 2.5 * r1) * (.75 + .5 * r2), wide = std::max(0.0, u - 1.3), tight = std::min(1.0, unison_);
        const double side = view_ == 2 ? 0 : view_ == 0 ? width_ / .8 : -width_ / .8;
        const double slow = db2g((.5 - prompt_) * 14), fast = std::pow(2, (prompt_ - .5) * 1.6), hi = (.65 - hidec_) * 3.4 + 1.2 * felt_ + .8 * age_;
        int n = 0;
        for (const pnm::Partial& q : N.partials) {
            const bool str = q.num > 0; const double k = q.num;
            // the string's own partials move with the key; the free treble strings and the body's tones stay
            double f = q.f * (str || key < 60 ? scale : 1);
            if (str && inh_ != 1) f *= std::sqrt((1 + B * inh_ * k * k) / (1 + B * k * k));
            if (f >= nyq || n + 2 > kM) continue;
            double g = lev * db2g(gainAt(q.gain, colour));
            if (str && strike_ != .12) g *= (.3 + std::fabs(std::sin(kPi * k * strike_))) / (.3 + std::fabs(std::sin(kPi * k * .12)));
            if (kMat[mat_].edge != 0 && f > 700) g *= db2g(kMat[mat_].edge * std::min(3.0, std::log2(f / 700)));
            if (felt_ > 0) g *= db2g(-felt_ * 9.5 * std::log2(1 + f / 600));
            double dMin = 1e9; int big = 0; double eBig = -1;
            for (int j = 0; j < q.nModes; j++) { const pnm::Mode& o = N.modes[(size_t)(q.first + j)]; dMin = std::min(dMin, (double)o.d); const double e = (std::fabs(o.lr) + std::fabs(o.li) + std::fabs(o.rr) + std::fabs(o.ri)); if (e > eBig) { eBig = e; big = j; } }
            const double hiK = std::pow(2, hi * std::min(1.5, f / 2500));
            for (int j = 0; j < q.nModes && n + 2 <= kM; j++) {
                const pnm::Mode& o = N.modes[(size_t)(q.first + j)];
                const bool prompt = o.d > dMin * 1.6;
                const double d = std::max(.12, o.d / sus_ * (prompt ? fast : 1) * hiK), gg = g * (prompt || q.nModes == 1 ? 1 : slow);
                const double mL = .5 * (o.lr + o.rr), mI = .5 * (o.li + o.ri), sR = .5 * side * (o.lr - o.rr), sI = .5 * side * (o.li - o.ri);
                double df = o.df * tight; int copies = 1; double part = 1;
                if (wide > 0 && str) { if (j == big) { copies = 2; part = .62; } }   // out of tune: the strings of the key stand apart
                for (int c = 0; c < copies; c++) {
                    const double cents = wide > 0 && str ? (j == big ? (c ? -.55 : .5) * wide : (j & 1 ? .2 : -.15) * wide) : 0;
                    const double ff = f * std::pow(2, cents / 1200) + df, w = kTau * ff / sr, r = std::exp(-d / sr);
                    if (gg * part * eBig < 2e-6) continue;
                    v.zr[n] = (float)(gg * part); v.zi[n] = 0; v.pr[n] = (float)(r * std::cos(w)); v.pi[n] = (float)(r * std::sin(w));
                    v.lr[n] = (float)(mL + sR); v.li[n] = (float)(mI + sI); v.rr[n] = (float)(mL - sR); v.ri[n] = (float)(mI - sI);
                    v.dk[n] = (float)(.7 + .6 * std::min(1.0, f / 1500)); n++;
                }
            }
        }
        v.n = n; padVoice(v);
        v.delay = (long)(N.delay * sr); v.rise = std::max(4L, (long)((N.rise + .004 * felt_) * sr));
        // the knock: how loud at this blow, from the two recorded strengths
        if (hn_ > 0) {
            // up to 35 % as before, above it louder faster: 100 % is 22 dB over the recording
            const double boost = db2g((hn_ - .35) * (hn_ > .35 ? 34 : 25)) * std::min(1.0, hn_ / .08);
            const double x = blow, natural = gainAtKnock(N, x) * db2g(ext) * (1 - .3 * felt_), raw = natural * boost, lv = raw / (1 + std::max(0.0, raw - natural) / .56);   // (turned up, the hardest blows stay under full scale)
            const double t = clampd((colour - N.knockAt[0]) / std::max(1.f, N.knockAt[1] - N.knockAt[0]), 0, 1);
            // Played at the key's own pitch, like the strings: what the modes leave of the partials' first moments is in it, and at
            // another pitch it would sound beside them. So Hammer pitch takes the knock of a key further down (or up) and brings
            // it to this key: the wood's tones move, the strings' stay in tune.
            const pnm::Note& K = hpitch_ == 0 ? N : measured((int)clampd(std::lround(key - hpitch_), kKey0, kKey0 + kKeys - 1));
            const float wash = (float)std::min(4.0, natural / std::max(1e-9, lv));   // (the free strings answer the blow, not the slider)
            Clip& c = newClip(); c.layers = 2; c.dly = 0; c.pos = 0; c.step = pnm::kKnockRate / sr * v.f0 / K.f1; c.wash = wash;
            // Hammer tone: darker (a low-pass from 9 kHz down to 350 Hz) or brighter (the lows below up to 1.4 kHz go), its loudness kept roughly
            const double tone = clampd(htone_ + kMat[mat_].tone, -1, 1), even = db2g(tone > 0 ? 11 * tone : -5 * tone);
            for (int l = 0; l < 2; l++) {
                const double a = (l ? std::sin(t * kPi / 2) : std::cos(t * kPi / 2)) * lv * even / std::max(1e-7f, K.knockRms[l]);
                for (int s = 0; s < 2; s++) { c.p[l][s] = &K.k[l][s]; c.g[l][s] = (float)a; }
            }
            double lp = felt_ > 0 ? 9000 * std::pow(.06, felt_) : 1e9; if (tone < 0) lp = std::min(lp, 9000 * std::pow(.039, -tone));
            c.side = (float)side; c.mid = 1; c.lpK = lp < 1e8 ? (float)(1 - std::exp(-kTau * lp / sr)) : 1; c.hpK = tone > 0 ? (float)(1 - std::exp(-kTau * 60 * std::pow(23, tone) / sr)) : 0;
            // Hammer length: shorter, the clip dies faster; longer, its end comes up
            c.envK = (float)std::exp((hlen_ < 1 ? -5 * (1 / hlen_ - 1) : 11 * (hlen_ - 1)) / sr);
            click(key, lv * kMat[mat_].click * (.6 + .8 * vel), wash);
        }
    }
    static double gainAtKnock(const pnm::Note& N, double s) { float g[pnm::kBlow]; for (int i = 0; i < pnm::kBlow; i++) g[i] = (float)(20 * std::log10(std::max(1e-6f, N.knock[i]))); return db2g(gainAt(g, s)); }
    static void padVoice(Voice& v) { for (int i = v.n; i < kM && (i % kW || i == v.n); i++) { v.zr[i] = v.zi[i] = v.pr[i] = v.pi[i] = v.lr[i] = v.li[i] = v.rr[i] = v.ri[i] = 0; v.dk[i] = 0; if (i % kW == kW - 1) break; } }
    void voiceRun(Voice& v, float* dL, float* dR, int n) {
        Vf aL[kBlk], aR[kBlk]; std::memset(aL, 0, sizeof(Vf) * (size_t)n); std::memset(aR, 0, sizeof(Vf) * (size_t)n);
        for (int g = 0; g < v.n; g += kW) {
            Vf zr = load(v.zr + g), zi = load(v.zi + g); const Vf pr = load(v.pr + g), pi = load(v.pi + g), lr = load(v.lr + g), li = load(v.li + g), rr = load(v.rr + g), ri = load(v.ri + g);
            for (int i = 0; i < n; i++) { aL[i] += zr * lr - zi * li; aR[i] += zr * rr - zi * ri; const Vf t = zr * pr - zi * pi; zi = zr * pi + zi * pr; zr = t; }
            store(v.zr + g, zr); store(v.zi + g, zi);
        }
        for (int i = 0; i < n; i++) {
            float l = sum(aL[i]), r = sum(aR[i]);
            if (v.age < v.delay + v.rise) { const double u = v.age < v.delay ? 0 : std::sin(kPi / 2 * (double)(v.age - v.delay) / (double)v.rise); l *= (float)(u * u); r *= (float)(u * u); }
            v.age++; const float a = std::fabs(l) + std::fabs(r); if (a > v.pk) v.pk = a;
            dL[i] += l; dR[i] += r;
        }
    }
    void decayBy(Voice& v, double d) {   // more damping, in 1/s, weighted per mode
        for (int i = 0; i < v.n; i++) { const float g = (float)std::exp(-d * v.dk[i] / sr_); v.pr[i] *= g; v.pi[i] *= g; }
    }
    void damp(Voice& v, bool fast, bool noise) {
        if (v.damped && !fast) return;
        v.damped = true;
        if (v.key >= kNoDamper && !fast) return;   // the top keys have no dampers: they ring out
        v.dampSteps = fast ? 1 : 12;   // the felt settles in about 8 ms
        const double Td = fast ? .05 : (.10 + .42 * std::pow(clampd((96.0 - v.key) / 75, 0, 1), 1.5)) * dampT_;
        dampD_[&v - v_] = 6.9 / Td / v.dampSteps;
        if (noise && dn_ > 0) damperNoise(v);
        dFlash_ = 1; syDirty_ = true;
    }
    // ---------------- the free strings ----------------
    void setupSympathy() {
        syKey_ = fine_ + 1e3 * stretch_ + 1e6 * inh_; sySr_ = sr_; syOn_ = syLow_ = false; syDirty_ = true;
        for (int i = 0; i < kSy; i++) { sZr_[i] = sZi_[i] = sPr_[i] = sPi_[i] = sGl_[i] = sGr_[i] = sIn_[i] = 0; sD_[i] = 0; sWc_[i] = sWs_[i] = 0; }
        for (int k = 0; k < kSyKeys; k++) {
            const int key = kKey0 + k; const double f0 = keyHz(key), B = std::pow(10, key >= 48 ? -4.0 + .038 * (key - 48) : -4.0 + .02 * (48 - key)) * inh_;
            const double pan = clampd((key - 64.5) / 43.5, -1, 1) * .5, T = tab(kTk, kTv, 9, key);
            for (int j = 0; j < kSyP; j++) {
                const int i = k * kSyP + j; const double n = j + 1, f = n * f0 * std::sqrt(1 + B * n * n); if (f > .4 * sr_ || f > 5000) continue;
                sWc_[i] = (float)std::cos(kTau * f / sr_); sWs_[i] = (float)std::sin(kTau * f / sr_); sD_[i] = (float)(6.9 / T * (1 + .25 * j));
                sGl_[i] = (float)(std::cos((pan + 1) * kPi / 4) / std::sqrt(n)); sGr_[i] = (float)(std::sin((pan + 1) * kPi / 4) / std::sqrt(n)) * ((k + j) & 1 ? -1.f : 1.f);
            }
        }
    }
    void setSympathy() {   // which strings are free, and which of those are driven (a struck string is its own voice)
        syDirty_ = false; bool own[kSyKeys] = {false}, down[kSyKeys] = {false};
        for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].key - kKey0 < kSyKeys) { const int k = v_[i].key - kKey0; if (!v_[i].damped) own[k] = true; if (v_[i].held) down[k] = true; }
        for (int k = 0; k < kSyKeys; k++) for (int j = 0; j < kSyP; j++) {
            const int i = k * kSyP + j; const bool open = k + kKey0 >= kNoDamper, free = pedal_ > .5 || down[k] || open;
            const float r = (float)std::exp(-(free ? sD_[i] / std::max(.3, sus_) : 40.0) / sr_); sPr_[i] = r * sWc_[i]; sPi_[i] = r * sWs_[i];
            // (the recordings already hold some of the open top strings; with the pedal down the wash carries half of what rings along)
            sIn_[i] = free && !own[k] ? (float)((pedal_ > .5 ? .55 : open ? .5 : 1.1) / sr_) : 0.f;
        }
        bool any = false; for (int i = 0; i < kV; i++) any |= v_[i].on;
        if (reso_ > 0 && !syOn_ && (any || pedal_ > .5)) { syOn_ = true; syTick_ = 0; }
        if (reso_ > 0 && pedal_ > .5) syLow_ = true;   // (without the pedal only the top strings are computed)
    }
    void sympathyRun(const float* in, float* oL, float* oR, int n) {
        Vf aL[kBlk], aR[kBlk]; std::memset(aL, 0, sizeof(Vf) * (size_t)n); std::memset(aR, 0, sizeof(Vf) * (size_t)n);
        for (int g = syLow_ ? 0 : kSyTop; g < kSy; g += kW) {
            Vf zr = load(sZr_ + g), zi = load(sZi_ + g); const Vf pr = load(sPr_ + g), pi = load(sPi_ + g), gl = load(sGl_ + g), gr = load(sGr_ + g), gi = load(sIn_ + g);
            for (int i = 0; i < n; i++) { aL[i] += zr * gl; aR[i] += zr * gr; const Vf t = zr * pr - zi * pi + gi * in[i]; zi = zr * pi + zi * pr; zr = t; }
            store(sZr_ + g, zr); store(sZi_ + g, zi);
        }
        const float o = (float)(reso_ * 2);
        for (int i = 0; i < n; i++) { oL[i] = sum(aL[i]) * o; oR[i] = sum(aR[i]) * o; const double a = std::fabs(oL[i]) + std::fabs(oR[i]); if (a > combPk_) combPk_ = a; }
    }
    // the wash: while the pedal is down the blow (and a part of the strings' sound; less of the highs) goes into the strings' space.
    // Level and balance are the concert grand's, recorded with and without the pedal: the wash between the partials within about
    // 3 dB from 150 to 1200 Hz, the whole sound 1 to 5 dB up after half a second (Resonance 45 %)
    void washRun(const float* in, const float* less, float* oL, float* oR, int n) {
        const double o = reso_ * 1.054, sd = view_ == 2 ? 0 : (view_ == 0 ? 1 : -1) * std::min(1.0, width_ / .8), open = pedal_ > .5 ? 1 : 0;
        for (int i = 0; i < n; i++) {
            const double x = in[i] - less[i]; wsLp_ += wsK_ * (x - wsLp_); double a, b; ws_->tick(open * (.316 * x + .684 * wsLp_), 0, a, b);   // the blow in full, the strings at 0.4
            const double m = .5 * (a + b) * o, d = .5 * (a - b) * o * sd; oL[i] += (float)(m + d); oR[i] += (float)(m - d);
            const double pk = std::fabs(m) + std::fabs(d); if (pk > wsPk_) wsPk_ = pk; if (pk > combPk_) combPk_ = pk;
        }
        wsLp_ = flushd(wsLp_);
    }
    // ---------------- the noises ----------------
    Clip& newClip() {
        Clip* best = nullptr; long oldest = -1;
        for (int i = 0; i < kNE; i++) { if (!cl_[i].on) { best = &cl_[i]; break; } if (cl_[i].age > oldest) { oldest = cl_[i].age; best = &cl_[i]; } }
        std::memset(best, 0, sizeof *best); best->on = true; best->lpK = 1; best->mid = best->wash = best->env = best->envK = 1; return *best;
    }
    void clickRun(Click& c, float* dL, float* dR, float* dry, int n) {
        for (int i = 0; i < n; i++) {
            if (c.left-- <= 0) { c.on = false; return; }
            double x = 0; for (int k = 0; k < c.n; k++) { x += c.zi[k]; const double t = c.zr[k] * c.pr[k] - c.zi[k] * c.pi[k]; c.zi[k] = c.zr[k] * c.pi[k] + c.zi[k] * c.pr[k]; c.zr[k] = t; }
            const float l = (float)x * c.gl, r = (float)x * c.gr; dL[i] += l; dR[i] += r; dry[i] += (1 - c.wash) * (l + r);
        }
    }
    // the click of a wooden or metal hammer on the string: level g, never twice the same
    void click(int key, double g, float wash) {
        const Mat& m = kMat[mat_]; if (m.click <= 0) return;
        Click* c = nullptr; for (int i = 0; i < kNE && !c; i++) if (!ck_[i].on) c = &ck_[i];
        if (!c) return;
        *c = Click{}; c->on = true; c->wash = wash;
        const double up = std::pow(2, (hpitch_ + (key - 60) * .1) / 12), len = std::min(1.6, hlen_), pos = clampd((key - 64.5) / 43.5, -1, 1), pan = view_ == 2 ? 0 : (view_ == 0 ? pos : -pos) * width_ * .7;
        double T = 0;
        for (int k = 0; k < kCk; k++) {
            const double f = m.f[k] * up * (1 + .03 * rng_.white()), t = m.t[k] * len; if (f > .45 * sr_) continue;
            const double r = std::exp(-6.9 / (t * sr_)), w = kTau * f / sr_; const int i = c->n++; T = std::max(T, t);
            c->zr[i] = db2g(htone_ * 7 * std::log2(f / (m.f[2] * up)) + 2 * rng_.white()) * ((k & 1) ? -1 : 1); c->zi[i] = 0; c->pr[i] = r * std::cos(w); c->pi[i] = r * std::sin(w);
        }
        c->left = (long)(1.6 * T * sr_);
        c->gl = (float)(g * 1.41 * std::cos((pan + 1) * kPi / 4)); c->gr = (float)(g * 1.41 * std::sin((pan + 1) * kPi / 4));
    }
    void clipRun(Clip& c, float* dL, float* dR, float* dry, int n) {
        const int len = c.p[0][0]->n;
        for (int i = 0; i < n; i++) {
            if (c.dly > 0) { c.dly--; continue; }
            if (c.pos >= len - 1) { c.on = false; return; }
            float x[2] = {0, 0};
            for (int l = 0; l < c.layers; l++) for (int s = 0; s < 2; s++) if (c.g[l][s] > 0) x[s] += c.p[l][s]->read(c.pos) * c.g[l][s];
            for (int s = 0; s < 2; s++) { c.lp[s] += c.lpK * (x[s] - c.lp[s]); x[s] = c.lp[s]; c.hp[s] += c.hpK * (x[s] - c.hp[s]); x[s] -= c.hp[s]; }
            const float mid = .5f * (x[0] + x[1]) * c.mid * c.env, sd = .5f * (x[0] - x[1]) * c.side * c.env; dL[i] += mid + sd; dR[i] += mid - sd; dry[i] += (1 - c.wash) * 2 * mid; c.env *= c.envK; c.pos += c.step; c.age++;
        }
    }
    // a noise slider: 0 off, 30 % as loud as beside a real piano's keys, 100 % clearly in front
    static double nz(double x) { return x <= 0 ? 0 : db2g(-39 + 33 * x) * std::min(1.0, x / .05); }
    void keyClip(int key, double g, double speed, double fLo, double fHi, long dly) {
        const std::vector<pnm::Pcm>& K = bank_.keys; if (K.empty()) return;
        const int i = (int)clampd((key - kKey0) * (double)K.size() / kKeys + rng_.uni() * 1.6 - .3, 0, (double)K.size() - 1);
        Clip& c = newClip(); c.layers = 1; c.dly = dly; c.step = pnm::kKnockRate / sr_ * speed * (.94 + .12 * rng_.uni());
        const double pos = clampd((key - 64.5) / 43.5, -1, 1), pan = view_ == 2 ? 0 : (view_ == 0 ? pos : -pos) * width_ * .7;
        c.p[0][0] = c.p[0][1] = &K[(size_t)i]; c.g[0][0] = (float)(g * 1.41 * std::cos((pan + 1) * kPi / 4)); c.g[0][1] = (float)(g * 1.41 * std::sin((pan + 1) * kPi / 4));
        c.side = 1; c.lpK = (float)(1 - std::exp(-kTau * fHi / sr_)); c.hpK = (float)(1 - std::exp(-kTau * fLo / sr_));
    }
    void keyNoise(int key, double vel, bool down) {
        if (kn_ <= 0) return;
        const double g = nz(kn_) * 2.2;
        // down: the key lands on the felt of the keybed, lower and with the finger's force; up: the lighter clack of the action falling back
        if (down) keyClip(key, g * (.4 + .9 * vel), .95, 260, 9000, (long)((.002 + .010 * (1 - vel)) * sr_));
        else keyClip(key, g * (.35 + .2 * vel), 1.2, 320, 12000, 0);
    }
    void damperNoise(Voice& v) {
        const double lv = nz(dn_) * (1.1 - .7 * clampd((v.key - 45.0) / 44, 0, 1)) * (.45 + .55 * clampd(v.lv * 4, 0, 1));
        keyClip(v.key, lv * .8, .62, 90, 1400, (long)(.006 * sr_));   // the damper head landing
        NoiseEv* e = nullptr; for (int i = 0; i < kNE && !e; i++) if (!ne_[i].on) e = &ne_[i];
        if (!e) return;
        *e = NoiseEv{}; e->on = true; e->r.seed(rng_.next()); e->dly = (long)(.004 * sr_);   // the felt brushing the strings
        const double T = .07 + .06 * clampd((70.0 - v.key) / 50, 0, 1);
        e->nEnv = lv * 1.6; e->nDec = std::exp(-6.9 / (T * sr_)); e->nAtt = 1 / (.008 * sr_);
        e->k1 = 1 - std::exp(-kTau * 1700 / sr_); e->k2 = 1 - std::exp(-kTau * 2400 / sr_); e->k3 = 1 - std::exp(-kTau * 300 / sr_);
        const double pos = clampd((v.key - 64.5) / 43.5, -1, 1), pan = view_ == 2 ? 0 : (view_ == 0 ? pos : -pos) * width_ * .7;
        e->gl = std::cos((pan + 1) * kPi / 4); e->gr = std::sin((pan + 1) * kPi / 4);
    }
    void pedalNoise(bool down) {
        if (pn_ <= 0) return;
        const int i = (down ? 0 : 2) + (int)(rng_.next() & 1); const float g = (float)(nz(pn_) * (down ? .8 : .6));
        Clip& c = newClip(); c.layers = 1; c.step = pnm::kKnockRate / sr_;
        for (int s = 0; s < 2; s++) { c.p[0][s] = &bank_.pedal[i][s]; c.g[0][s] = g; }
        c.side = (float)(view_ == 2 ? 0 : 1); c.hpK = (float)(1 - std::exp(-kTau * 60 / sr_)); c.wash = 0;   // (its recording holds the strings' answer already)
    }
    // ---------------- every 32 samples ----------------
    void house() {
        if (pedalT_ != pedal_) {
            const bool down = pedalT_ > .5; pedal_ = pedalT_; pedalNoise(down); syDirty_ = true;
            for (int i = 0; i < kFl; i++) ws_->g[i] = wsG_[down ? 1 : 0][i];   // the wash: the dampers of all strings
            if (!down) for (int i = 0; i < kV; i++) { Voice& v = v_[i]; if (v.on && !v.held && (v.sus || v.ghost) && !v.damped && !keyHeld(v.key)) { v.sus = false; damp(v, false, !v.ghost); } }
        }
        soft_ = softT_;
        int n = 0; bool anyNoise = false;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue; n++;
            if (v.dampSteps > 0) { v.dampSteps--; decayBy(v, dampD_[i]); }
            v.lv = std::max(v.pk, v.lv * .995f); if (v.lv > v.lvR) v.lvR = v.lv; v.pk = 0;
            if ((++v.tick & 31) == 0) pruneVoice(v);   // counted from the blow, not by the clock: sleep must not change a bit
            if (v.n == 0) { v.on = false; syDirty_ = true; }
        }
        if (syDirty_) setSympathy();
        if (reso_ > 0 && pedal_ > .5) wsOn_ = true; else if (wsOn_ && wsPk_ < 1e-8) wsOn_ = false;   // (what is left in it then is far below hearing)
        wsPk_ = 0;
        const bool prune = syOn_ && (++syTick_ & 31) == 0;
        if (prune) {
            float lo = 0, hi = 0;
            for (int i = syLow_ ? 0 : kSyTop; i < kSy; i++) {
                const float e = std::fabs(sZr_[i]) + std::fabs(sZi_[i]); if (e < 1e-9f) { sZr_[i] = sZi_[i] = 0; continue; }
                float& m = i < kSyTop ? lo : hi; if (e > m) m = e;
            }
            if (syLow_ && pedal_ < .5 && lo < 1e-7f) { syLow_ = false; for (int i = 0; i < kSyTop; i++) sZr_[i] = sZi_[i] = 0; }
            if (n == 0 && pedal_ < .5 && lo < 1e-7f && hi < 1e-7f) { syOn_ = syLow_ = false; for (int i = 0; i < kSy; i++) sZr_[i] = sZi_[i] = 0; }
        }
        if (syOn_ && n == 0) for (int i = 0; i < kSy && !anyNoise; i++) anyNoise = sZr_[i] != 0 || sZi_[i] != 0;
        for (int i = 0; i < kNE; i++) { if (cl_[i].on || ck_[i].on) anyNoise = true; NoiseEv& e = ne_[i]; if (!e.on) continue; anyNoise = true; if (e.dly <= 0 && e.nEnv < 1e-6) e.on = false; }
        hFlash_ *= std::exp(-kBlk / (.2 * sr_)); kFlash_ *= std::exp(-kBlk / (.15 * sr_)); dFlash_ *= std::exp(-kBlk / (.15 * sr_));
        // idle: nothing sounding for half a second: stop computing and clear the spaces once
        if (n == 0 && !anyNoise && outPk_ < 1e-7 && pedalT_ == pedal_) { if (idle_ < 3) { idleN_ += kBlk; if (idleN_ > (long)(.5 * sr_)) { clearSpaces(); idle_ = 3; } } }
        else { idle_ = 0; idleN_ = 0; }
        outPk_ = 0;
        repN_ += kBlk;
        if (repN_ >= sr_ / 30) { repN_ = 0; if (n || had_) { had_ = n ? 1 : 0; report(n); } }
    }
    bool keyHeld(int key) const { for (int i = 0; i < kV; i++) if (v_[i].on && v_[i].key == key && v_[i].held) return true; return false; }
    void pruneVoice(Voice& v) {   // modes that can no longer be heard are dropped
        int n = v.n;
        for (int i = 0; i < n;) {
            const float a = (std::fabs(v.zr[i]) + std::fabs(v.zi[i])) * (std::fabs(v.lr[i]) + std::fabs(v.li[i]) + std::fabs(v.rr[i]) + std::fabs(v.ri[i]));
            if (a > 4e-6f) { i++; continue; }
            n--; for (float* q : {v.zr, v.zi, v.pr, v.pi, v.lr, v.li, v.rr, v.ri, v.dk}) q[i] = q[n];
        }
        if (n != v.n) { v.n = n; padVoice(v); }
    }
    void clearSpaces() {
        for (int i = 0; i < kSy; i++) sZr_[i] = sZi_[i] = 0;
        bd_->clear(); rm_->clear(); ws_->clear(); wsLp_ = bdLp_ = 0; wsOn_ = false; for (auto& c : rmAp_) for (Allpass& a : c) a.clear();
        eqA_.clear(); eqB_.clear(); eqC_.clear(); eqD_.clear(); dcL_ = dcR_ = dcxL_ = dcxR_ = 0;
    }
    void report(int n) {
        float* d = drV_; for (int k = 0; k < kDrN; k++) d[k] = 0;
        d[0] = (float)n; d[1] = (float)pedal_; d[2] = (float)soft_; d[3] = (float)hFlash_; d[4] = (float)kFlash_; d[5] = (float)lastKey_; d[6] = (float)lastVel_;
        d[7] = (float)(combPk_ > 1e-9 ? 20 * std::log10(combPk_) : -200);
        int lv[kKeys]; for (int k = 0; k < kKeys; k++) lv[k] = 0;
        for (int i = 0; i < kV; i++) {
            Voice& v = v_[i]; if (!v.on) continue; const int k = v.key - kKey0; if (k < 0 || k >= kKeys) continue;
            const double db = v.lvR > 1e-9 ? 20 * std::log10(v.lvR / std::max(1e-6, v.level)) : -200;
            const int q = (int)clampd(std::lround((db + 60) / 60 * 99), 0, 99) + (v.held ? 100 : 0);
            if (q > lv[k]) lv[k] = q;
            v.lvR = 0;
        }
        for (int i = 0; i < 44; i++) d[8 + i] = (float)(lv[2 * i] * 256 + lv[2 * i + 1]);
        d[52] = (float)(bodyPk_ > 1e-9 ? 20 * std::log10(bodyPk_) : -200); d[53] = (float)n; d[54] = (float)dFlash_;
        bodyPk_ = 0; combPk_ = 0; drSeq_++;
    }
    void emergency() { for (int i = 0; i < kV; i++) v_[i].on = false; for (int i = 0; i < kNE; i++) ne_[i].on = cl_[i].on = ck_[i].on = false; clearSpaces(); }

    const pnm::Bank& bank_;
    Voice* v_ = nullptr; Clip* cl_ = nullptr; NoiseEv* ne_ = nullptr; Click* ck_ = nullptr; Space<8192>* bd_ = nullptr; Space<16384>* rm_ = nullptr; Space<32768>* ws_ = nullptr;
    Allpass rmAp_[2][3];
    double dampD_[kV] = {0};
    alignas(32) float sZr_[kSy], sZi_[kSy], sPr_[kSy], sPi_[kSy], sGl_[kSy], sGr_[kSy], sIn_[kSy], sWc_[kSy], sWs_[kSy], sD_[kSy];
    Biq eqA_, eqB_, eqC_, eqD_;
    Rng rng_;
    bool dirty_ = true, syOn_ = false, syLow_ = false, syDirty_ = true, wsOn_ = false;
    long long clock_ = 0, born_ = 0; long idleN_ = 0; int syTick_ = 0, idle_ = 0, repN_ = 0, had_ = 0, view_ = 0, maxV_ = 48, tuneSt_ = 0, lastKey_ = -1, model_ = 0, mat_ = 1;
    double prepared_ = 0, sizeK_ = -1, roomK_ = -1, susK_ = -1, syKey_ = -1e9, sySr_ = 0;
    double htone_ = 0, hlen_ = 1, hpitch_ = 0, hard_ = .5, dyn_ = .6, strike_ = .12, felt_ = 0, hn_ = .35, kn_ = .3, dn_ = .25, pn_ = .3, unison_ = 1.2, sus_ = 1, prompt_ = .5, hidec_ = .6, inh_ = 1,
           stretch_ = 1, dampT_ = 1, age_ = 0, size_ = .8, board_ = .5, reso_ = .4, room_ = .15, bright_ = .6, width_ = .7, gainDb_ = 0, fine_ = 0;
    double outG_ = .5, boardMix_ = 0, roomMix_ = 0, bdIn_ = .54, rmIn_ = .8, wsG_[2][kFl] = {{0}}, wsK_ = 0, wsLp_ = 0, wsPk_ = 0, bdK_ = 0, bdLp_ = 0;
    double pedal_ = 0, pedalT_ = 0, soft_ = 0, softT_ = 0, dcL_ = 0, dcR_ = 0, dcxL_ = 0, dcxR_ = 0, outPk_ = 0;
    double hFlash_ = 0, kFlash_ = 0, dFlash_ = 0, lastVel_ = 0, bodyPk_ = 0, combPk_ = 0;
    float drV_[kDrN]; uint32_t drSeq_ = 0;
};

}  // namespace
REGISTER_AL_INSTRUMENT("pno", Piano);

}  // namespace inst
}  // namespace al
