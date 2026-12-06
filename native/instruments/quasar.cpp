// Quasar ('quasar'), task QS2 (lane QS2, the engine side): the black hole instrument, built only in 421Thalamus. It makes its
// own sound from black hole physics and sends each note through the Black Hole effect's sections (lane BH2's code, reused as
// it is: native/engine/core/dev_blackhole.h). Contract: docs/quasar-instrument.md (ids, ranges, defaults); exact numbers:
// docs/quasar-dsp.md (lane QS1, wins over the contract's [guess] values when it exists).
//
// Steps (docs/lanes/qs2-next.md): G1 (this) the skeleton reading every id, voices, Tune, Fine, Glide, One-shot and Gate,
// Matter (the app's 12 wavetables, sub, noise, low pass), the Fates Collapse, Orbit, Flyby and Drone, the hole chain;
// G2 (this) Binary (the inspiral: Spiral time and sync, Ratio, Start, Eccentric, Tilt, Harmonics, Wave), Ring (Hole spin,
// Modes, Overtones, Strike, Length) and the Fate Merge with a click-free hand-over; G3 Drone and Disk; G4 Events, Real
// scale, Render, the display report, Morph and State B of Quasar's own ids, presets.
//
// How a note goes: the generators of a voice (Binary, Ring, Matter) -> the voice's Fate (its level, pitch and place over
// time) -> the sum of the voices -> ONE hole (bh2::BlackHole, the effect's own class) whose trigger is the note: a note-on
// opens every band, a voice that "holds the hole open" (Merge until the merge, Orbit and Drone while held, Flyby always)
// re-opens it every 32 frames, and when nobody holds it any more the bands fall in on the effect's own law (Mass, Depth,
// Texture, Horizon, Plunge, Edge, Tidal). Each voice also falls on its own in 1.25 x Horizon, so a Collapse note falls in
// while another note holds the hole open. The hole's Level is the instrument's Level.
//
// Real-time rules: no allocation, locks or system calls in renderSpan (fixed voice slots, every id pre-filled in vals_ and
// in the hole's settings so a live set() changes a number in place); every knob glides (levels, Tilt, Harmonics, Wave,
// Eccentric, Tune, Fine, Cutoff, Resonance: 8 to 10 ms; the hole's own knobs through its smoothers); denormals off for the
// whole call (NodeFloatState); every harmonic fades out before 0.45 x the rate (no folding), the bright Wave is polyBLEP.
// The hole's decisions sit on a grid of 32 frames counted from the instrument's first frame and on the notes' own
// frames, so the output does not depend on the block size.
#include <cmath>
#include <memory>
#include <vector>
#include "../engine/core/dev_blackhole.h"
#include "inst_dsp.h"
#include "instrument.h"
#include "quasar_wt.h"

namespace al {
namespace inst {

namespace qs2 {
constexpr double kPi = 3.141592653589793, kTau = 6.283185307179586;
constexpr int kSlots = 12, kGrid = 32, kModes = 6;

// Berti, Cardoso and Will 2006 (fits of the Kerr quasinormal modes): F = f1 + f2 (1 - a)^f3 (the frequency times 2 pi M),
// Q = q1 + q2 (1 - a)^q3. [check] QS1: verify the 3,3,0 / 4,4,0 / 2,1,0 / 2,2,1 rows; the 2,2,2 row is a [guess].
struct Qnm { double f1, f2, f3, q1, q2, q3; };
constexpr Qnm kQnm[kModes] = {
    {1.5251, -1.1568, 0.1292, 0.7000, 1.4187, -0.4990},    // 2,2,0 the fundamental
    {1.8956, -1.3043, 0.1818, 0.9000, 2.3430, -0.4810},    // 3,3,0
    {2.3000, -1.5056, 0.2244, 1.1929, 3.1191, -0.4825},    // 4,4,0
    {0.6000, -0.2339, 0.4175, -0.3000, 2.3561, -0.2277},   // 2,1,0
    {1.3673, -1.0260, 0.1628, 0.1000, 0.5436, -0.4731},    // 2,2,1 the first overtone
    {1.2366, -1.0040, 0.1868, 0.0500, 0.3000, -0.4700}};   // 2,2,2 [guess]
inline double qnmF(int m, double a) { const Qnm& q = kQnm[m]; return q.f1 + q.f2 * std::pow(1 - a, q.f3); }
inline double qnmQ(int m, double a) { const Qnm& q = kQnm[m]; return std::max(0.3, q.q1 + q.q2 * std::pow(1 - a, q.q3)); }

inline double noteBeats(const std::string& s, double def) {
    return s == "1/1" ? 4 : s == "1/2" ? 2 : s == "1/4" ? 1 : s == "1/8" ? 0.5 : s == "1/16" ? 0.25 : s == "1/32" ? 0.125 : s == "1/64" ? 0.0625 : def;
}
inline double syncMul(const std::string& s) { return (s == "Dotted" || s == "dotted") ? 1.5 : (s == "Triplet" || s == "triplet") ? 2.0 / 3 : 1; }
inline bool isFree(const std::string& s) { return s.empty() || s == "Free" || s == "free"; }
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double fadeTop(double f, double sr) { return clampd((0.45 * sr - f) / (0.08 * sr), 0, 1); }   // a harmonic fades out below 0.45 sr
}  // namespace qs2

class Quasar : public Instrument {
public:
    enum Fate { Collapse, Orbit, Merge, Flyby, Drone, Event };

    Quasar() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        holeJ_.t = JValue::Object;
        tab_ = sub_ = qs2wt::builtIn(0);
    }

    const std::vector<ParamInfo>& params() const override {
        // main = acts in this step (the checks move every main knob); false: read and kept, acts from its step on
        static const std::vector<ParamInfo> P = {
            // ---- Fate and the voice ----
            {"shot", "One-shot", "", 0, 1, 1}, {"voices", "Voices", "", 1, 8, 4}, {"glide", "Glide", "ms", 0, 2000, 0},
            {"tune", "Tune", "st", -36, 36, 0}, {"fine", "Fine", "ct", -100, 100, 0},
            // ---- Binary (G2) ----
            {"bin", "Binary", "dB", -90, 0, -6}, {"btime", "Spiral time", "s", 0.05, 16, 0.8}, {"bratio", "Ratio", "", 0.05, 1, 0.8},
            {"bstart", "Start", "oct", 0.5, 8, 3}, {"becc", "Eccentric", "%", 0, 90, 0}, {"btilt", "Tilt", "deg", 0, 90, 30},
            {"bharm", "Harmonics", "%", 0, 100, 20}, {"bwave", "Wave", "%", 0, 100, 0},
            // ---- Ring (G2) ----
            {"rng", "Ring", "dB", -90, 0, -6}, {"rspin", "Hole spin", "", 0, 0.998, 0.7}, {"rmodes", "Modes", "", 1, 4, 2},
            {"rover", "Overtones", "%", 0, 100, 30}, {"rstrike", "Strike", "%", 0, 100, 60}, {"rlen", "Length", "%", 25, 400, 100},
            // ---- Drone (G3) ----
            {"drn", "Drone", "dB", -90, 0, -90, false}, {"dripple", "Ripples", "", 1, 12, 4, false}, {"dscan", "Scan", "%", 0, 100, 30, false},
            {"dmoan", "Moan", "%", 0, 100, 40, false}, {"dcav", "Cavities", "%", 0, 100, 20, false}, {"doct", "Octave", "", -3, 3, 0, false},
            // ---- Disk source (G3) ----
            {"dsk", "Disk", "dB", -90, 0, -90, false}, {"din", "Inner edge", "", 1, 6, 1, false}, {"dout", "Outer edge", "", 2, 40, 12, false},
            {"dheat", "Heat", "%", 0, 100, 60, false}, {"dflick", "Flicker", "%", 0, 100, 20, false}, {"dfrate", "Flicker rate", "Hz", 0.1, 30, 6, false},
            {"dfifth", "Fifth", "%", 0, 100, 0, false}, {"dspots", "Hot spots", "", 0, 6, 0, false}, {"dvisc", "Viscosity", "%", 0, 100, 50, false},
            // ---- Matter ----
            {"mat", "Matter", "dB", -90, 0, -90}, {"mpos", "Position", "%", 0, 100, 0, false}, {"mwarp", "Warp", "%", 0, 100, 0, false},
            {"msub", "Sub", "dB", -90, 0, -90}, {"mnoise", "Noise", "dB", -90, 0, -90},
            {"mcut", "Cutoff", "Hz", 20, 20000, 20000, false}, {"mres", "Resonance", "%", 0, 100, 0, false},
            // ---- Scale (G4) ----
            {"real", "Real scale", "", 0, 1, 0, false}, {"msun", "Solar masses", "", 1, 1e8, 65, false},
            // ---- the hole: the Black Hole effect's ids (docs/black-hole-device.md section 4), the same ranges ----
            {"mass", "Mass", "%", 0, 150, 60}, {"depth", "Depth", "dB", -90, -6, -90}, {"sense", "Sense", "dB", 1, 24, 6, false},
            {"hold", "Stable orbit", "ms", 0, 500, 20, false}, {"tex", "Texture", "%", 0, 100, 80, false}, {"hor", "Horizon", "ms", 5, 4000, 180},
            {"plunge", "Plunge", "%", 0, 100, 70, false}, {"edge", "Edge", "%", 0, 100, 50, false},
            {"hang", "Hang", "dB", -90, -12, -90, false}, {"linger", "Linger", "s", 0.1, 20, 2, false},
            {"shift", "Shift", "st", 0, 36, 7, false}, {"bend", "Bend", "", 0.25, 4, 1.5, false}, {"dim", "Dim", "%", 0, 100, 50, false},
            {"dilate", "Dilate", "%", 0, 100, 30, false}, {"blue", "Blue", "", 0, 1, 0, false},
            {"tilt", "Tilt", "%", -100, 100, 0, false}, {"tstr", "Stretch", "", 0, 4, 1, false}, {"smear", "Smear", "%", 0, 100, 20, false}, {"tear", "Tear", "%", 0, 100, 0, false},
            {"spin", "Spin", "%", 0, 100, 0, false}, {"srate", "Spin rate", "Hz", 0.05, 12, 0.5, false}, {"kepler", "Kepler", "%", 0, 100, 50, false},
            {"dopp", "Doppler", "%", 0, 100, 30, false}, {"swid", "Width", "%", 0, 200, 100, false},
            {"grain", "Grain", "", 8, 256, 32, false}, {"heat", "Heat", "%", 0, 100, 0, false}, {"turb", "Turbulence", "%", 0, 100, 10, false},
            {"ring", "Photon ring", "dB", -12, 12, 0, false}, {"orbits", "Orbits", "", 0, 6, 0, false}, {"pgap", "Gap", "ms", 5, 250, 40, false},
            {"pfade", "Fade", "dB", 3, 30, 12, false}, {"glow", "Glow", "%", 0, 100, 0, false},
            {"hawk", "Hawking", "dB", -90, 0, -90, false}, {"htemp", "Temperature", "%", 0, 100, 50, false}, {"hdel", "Delay", "ms", 0, 2000, 0, false},
            {"hout", "Own output", "", 0, 1, 0, false},
            {"cap", "Capture", "%", 0, 100, 0, false}, {"oper", "Period", "ms", 20, 2000, 250, false}, {"odec", "Decay", "", 1, 24, 6, false},
            {"insp", "Inspiral", "%", 0, 100, 0, false},
            {"sp", "Space", "%", 0, 100, 0, false}, {"curve", "Curve", "%", -100, 100, 50, false}, {"exp", "Expansion", "%", 0, 100, 60, false},
            {"pdel", "Pre-delay", "ms", 0, 2000, 0, false}, {"lo", "Low", "dB", -18, 12, 0, false}, {"hi", "High", "dB", -18, 12, 0, false},
            {"res", "Resonance", "%", 0, 100, 0, false}, {"drift", "Drift", "%", 0, 100, 20, false}, {"drate", "Drift rate", "Hz", 0.05, 10, 0.5, false},
            {"loop", "Loop", "%", 0, 100, 0, false}, {"shold", "Hold", "", 0, 1, 0, false}, {"smute", "Mute", "", 0, 1, 0, false},
            {"mix", "Mix", "%", 0, 100, 100}, {"level", "Level", "dB", -24, 12, 0}, {"morph", "Morph", "%", 0, 100, 0, false}};
        return P;
    }

    void setText(const std::string& key, const std::string& v) override {
        if (key == "fate") fate_ = fateOf(v);
        else if (key == "event") event_ = v;
        else if (key == "bsync") bsync_ = v;
        else if (key == "bnote") bnote_ = v;
        else if (key == "mtab") {
            int ti = 0;
            for (int i = 0; i < qs2wt::kNT; i++) if (v == qs2wt::kWtNames[i]) ti = i;
            static const char* const shown[qs2wt::kNT] = {"Basic shapes", "Analog PWM", "Vowels", "Filter sweep", "Digital bells", "Drawbar organ",
                                                          "Metal", "Growl", "Glass", "Strings", "Hard sync", "Digital edge"};
            for (int i = 0; i < qs2wt::kNT; i++) if (v == shown[i]) ti = i;
            tab_ = qs2wt::builtIn(ti);   // made once per process, off the audio thread (setJson)
        }
    }

    // the whole object (off the audio thread): Quasar's own ids by key, and the hole gets the same object (it reads the
    // effect's ids from it and ignores the rest); its trigger is the note (Sidechain with a silent key: no own onsets)
    void setJson(const JValue& o) override {
        holeJ_ = o; holeJ_.t = JValue::Object;
        for (const ParamInfo& pi : params()) if (!holeJ_.get(pi.key)) { JValue x; x.t = JValue::Number; x.n = pi.def; holeJ_.o.push_back({pi.key, x}); }
        setStr(holeJ_, "trig", "Sidechain");
        Instrument::setJson(o);   // numbers and texts by key, then settle()
        makeHole();
    }

    int latency() const override { return 0; }

    // ---- for the checks (tools: native/instruments/tests/quasar_check.cpp) ----
    double binFreqNow() const { for (const V& v : v_) if (v.on && v.binOn && v.n < v.mergeN) return v.fBin; return 0; }
    int voicesOn() const { int k = 0; for (const V& v : v_) if (v.on) k++; return k; }

protected:
    void prepare(double sampleRate) override {
        Instrument::prepare(sampleRate);
        if (holeJ_.o.empty()) {   // no project yet: the contract's defaults
            for (const ParamInfo& pi : params()) { JValue x; x.t = JValue::Number; x.n = pi.def; holeJ_.o.push_back({pi.key, x}); }
            setStr(holeJ_, "trig", "Sidechain");
        }
        makeHole();
    }
    void reset() override {
        for (V& v : v_) v.on = false;
        gBin_.init(10, sr_); gRng_.init(10, sr_); gMat_.init(10, sr_); gSub_.init(10, sr_); gNoi_.init(10, sr_);
        sTilt_.init(10, sr_); sHarm_.init(10, sr_); sWave_.init(10, sr_); sEcc_.init(10, sr_);
        sTune_.init(8, sr_); sCut_.init(10, sr_); sRes_.init(10, sr_); sPos_.init(10, sr_); sWarp_.init(10, sr_);
        settle();
        frame_ = 0; idle_ = 0; skip_ = false; age_ = 0; lastSemi_ = -1;
    }
    void settle() override {
        targets();
        for (dsp::Smooth* s : {&gBin_, &gRng_, &gMat_, &gSub_, &gNoi_, &sTilt_, &sHarm_, &sWave_, &sEcc_, &sTune_, &sCut_, &sRes_, &sPos_, &sWarp_}) s->snap(s->t);
    }
    void changed(const std::string& key) override {
        targets();
        // a knob of the hole: the number changes in place in the hole's settings (the key is there: no allocation)
        if (hole_) for (auto& kv : hole_->p.v.o) if (kv.first == key) { kv.second.t = JValue::Number; kv.second.n = p(key); hole_->pv++; break; }
    }

    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long lenFrames) override {
        (void)lenFrames;
        V* slot = nullptr; int live = 0;
        const int poly = (int)std::lround(p("voices"));
        for (V& v : v_) if (v.on && !v.fade) live++;
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (live >= poly || !slot) {   // too many: the oldest fades in 3 ms
            V* old = nullptr;
            for (V& v : v_) if (v.on && !v.fade && (!old || v.born < old->born)) old = &v;
            if (old) old->fade = old->fadeN = std::max(1, (int)(.003 * sr_));
            if (!slot) {   // every slot busy: the one nearest its end
                for (V& v : v_) if (v.on && (!slot || v.fade < slot->fade)) slot = &v;
            }
        }
        V& v = *slot;
        v = V();
        v.on = true; v.held = true; v.pitch = pitch; v.born = ++age_; v.vel = qs2::clampd(vel, 0, 1);
        v.fate = fate_ == Event ? Merge : fate_;   // Events come with G4; until then an Event note is a Merge
        v.shot = p("shot") >= 0.5;
        v.tgt = pitch; v.semi = (p("glide") > 0 && lastSemi_ >= 0) ? lastSemi_ : pitch;
        v.cGl = p("glide") > 0 ? 1 - std::exp(-1.0 / (p("glide") * 0.001 / 4 * sr_)) : 1;
        lastSemi_ = pitch;
        const double fN = noteFreq(v, 1);
        // ---- Binary: the inspiral (Peters 1964, Newtonian order): f(tau) = f_m (tau / tau_e)^(-k), amplitude ~ f^(2/3);
        //      k = 3/8 for equal masses, a little steeper for unequal ones [guess, QS1]
        const double T = spiralSec();
        const double q = p("bratio"), eta = q / ((1 + q) * (1 + q));
        v.delta = (1 - q) / (1 + q);
        v.k = 0.375 * (1 + 0.15 * (1 - 4 * eta));
        v.binOn = p("bin") > -89.9;
        v.T = T * sr_;
        v.tauE = v.T * std::exp2(-p("bstart") / v.k);
        v.mergeN = v.binOn ? (long)std::lround(v.T - v.tauE) : 0;
        v.xfN = std::max(1L, (long)std::lround(qs2::clampd(1.5 / fN, 0.002, 0.015) * sr_));
        v.fStart = fN * std::exp2(-p("bstart")); v.fBin = v.fStart; v.ph = 0;
        // ---- Ring: struck now, or at the merge
        v.ringN = v.mergeN; v.ringOn = p("rng") > -89.9; v.ringStarted = false;
        // ---- Matter
        v.wph = 0; v.sph = 0; v.nz.seed(0x51A7u + 977u * (unsigned)v.born); v.f.reset();
        // ---- the Fate's times (frames from the note-on)
        const double hs = horizonSec();
        v.fallN = std::max(1.0, 1.25 * hs * sr_);
        v.holdN = (hole_ ? hole_->s.hold : p("hold")) / 1000 * sr_;
        v.tFall = 1e300; v.endEsc = 1e300;
        switch (v.fate) {
            case Collapse: v.tFall = 0; break;
            case Merge: v.tFall = (double)v.mergeN; break;
            case Orbit: if (v.shot) v.tFall = T * sr_; break;
            case Drone: if (v.shot) v.lingerAt = T * sr_; break;
            case Flyby: v.Tf = T * sr_; if (v.shot) v.endEsc = v.Tf; break;
            default: break;
        }
        // Orbit (the effect's Orbit section: Period, synced or free, Inspiral; Spin's Doppler, Width, Kepler, Direction)
        v.th = 0; v.dir = sdir() == 0 ? -1 : sdir() == 2 ? ((v.born & 1) ? 1 : -1) : 1;
        skip_ = false; idle_ = 0;
        triggerHole();
    }
    void onNoteOff(int pitch) override {
        for (V& v : v_) {
            if (!v.on || !v.held || v.pitch != pitch) continue;
            v.held = false;
            if (v.shot) continue;   // One-shot: the key's length does not matter
            const double now = (double)v.n;
            if (v.fate == Drone) v.lingerAt = std::min(v.lingerAt, now);
            else if (v.fate == Flyby) v.endEsc = std::min(v.endEsc, now);
            else v.tFall = std::min(v.tFall, now);
        }
    }
    void onAllOff() override { for (V& v : v_) if (v.on && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.005 * sr_)); }

    void renderSpan(float* L, float* R, int n) override {
        NodeFloatState fz;   // flush-to-zero for the whole call: no denormal stalls in any recursive state
        int i = 0;
        while (i < n) {
            const int toGrid = kGridLeft();
            const int m = std::min(n - i, toGrid);
            if (frame_ % qs2::kGrid == 0) {
                for (const V& v : v_) if (holdsOpen(v)) { triggerHole(); break; }
                skip_ = idle_ >= (long)(0.5 * sr_);   // the hole sleeps after half a second with no voice (its filters have rung out)
            }
            renderVoices(L + i, R + i, m);
            if (hole_ && !skip_) hole_->process(L + i, R + i, L + i, R + i, m);
            for (int j = i; j < i + m; j++) { if (!std::isfinite(L[j]) || !std::isfinite(R[j])) { L[j] = R[j] = 0; panic(); } }
            frame_ += m; i += m;
        }
    }

private:
    struct V {
        bool on = false, held = false, shot = true, binOn = false, ringOn = false, ringStarted = false;
        int pitch = 0, fate = Merge, fade = 0, fadeN = 0, dir = 1; unsigned long born = 0; long n = 0;
        double vel = 1, semi = 60, tgt = 60, cGl = 1;
        // Binary
        double T = 0, tauE = 1, k = 0.375, delta = 0, fStart = 50, fBin = 50, kepF = 1, ph = 0, ampB = 0, ecc = 0; long mergeN = 0, xfN = 1;
        // Ring: per mode a rotating phasor z (re, im), its step (cr, ci) and its weight into the middle (and the side for the fundamental)
        long ringN = 0; int nModes = 0; double zr[qs2::kModes] = {0}, zi[qs2::kModes] = {0}, cr[qs2::kModes] = {0}, ci[qs2::kModes] = {0}, fr[qs2::kModes] = {0}, dec[qs2::kModes] = {0};
        // Matter
        double wph = 0, sph = 0; dsp::Svf f; dsp::Noise nz; int lvl = 0;
        // the Fate
        double tFall = 1e300, fallN = 1, holdN = 0, lingerAt = 1e300, lingerG = 1, Tf = 1, endEsc = 1e300, escG = 1, th = 0;
        double fN = 440, fStrike = 440;   // the note's frequency now (on the 8-frame grid), and when the ring was struck
    };

    static void setStr(JValue& o, const char* k, const char* s) {
        for (auto& kv : o.o) if (kv.first == k) { kv.second.t = JValue::String; kv.second.s = s; return; }
        JValue x; x.t = JValue::String; x.s = s; o.o.push_back({k, x});
    }
    static int fateOf(const std::string& s) {
        return (s == "Collapse" || s == "collapse") ? Collapse : (s == "Orbit" || s == "orbit") ? Orbit : (s == "Flyby" || s == "flyby") ? Flyby
             : (s == "Drone" || s == "drone") ? Drone : (s == "Event" || s == "event") ? Event : Merge;
    }
    void makeHole() {   // off the audio thread (prepare, setJson): a fresh hole on these settings, settled (no first-block jump)
        ctx_.sampleRate = sr_; ctx_.bpm = bpm_;
        hole_ = std::make_unique<bh2::BlackHole>(ctx_);
        hole_->init(holeJ_);
        zeros_.assign(8192, 0.f);
        hole_->keyL = hole_->keyR = zeros_.data(); hole_->keyPos = 0;
        float d = 0; hole_->process(&d, &d, &d, &d, 0);
    }
    int kGridLeft() const { return qs2::kGrid - (int)(frame_ % qs2::kGrid); }
    int sdir() const { return hole_ ? hole_->s.sdir : 1; }
    double horizonSec() const {
        if (!hole_) return p("hor") / 1000;
        return hole_->s.hfree ? hole_->s.hor / 1000 : hole_->s.hbeats * 60 / bpm_;
    }
    double spiralSec() const {
        if (isFreeB()) return p("btime");
        return qs2::clampd(qs2::noteBeats(bnote_, 4) * qs2::syncMul(bsync_) * 60 / bpm_, 0.05, 16);
    }
    bool isFreeB() const { return qs2::isFree(bsync_); }
    void triggerHole() {
        if (!hole_) return;
        for (int b = 0; b < hole_->K; b++) hole_->trigger(b, true);
        hole_->ctl = hole_->kCtl;   // the radius and gains are worked out at the next frame (the trigger is exact)
    }
    bool holdsOpen(const V& v) const {
        if (!v.on || v.fade) return false;
        if (v.fate == Flyby || v.fate == Drone) return true;
        return (double)v.n < v.tFall;
    }
    void targets() {
        auto lv = [](double db) { return db <= -89.9 ? 0.0 : dsp::dbToGain(db); };
        gBin_.t = lv(p("bin")); gRng_.t = lv(p("rng")); gMat_.t = lv(p("mat")); gSub_.t = lv(p("msub")); gNoi_.t = lv(p("mnoise"));
        sTilt_.t = p("btilt") * qs2::kPi / 180; sHarm_.t = p("bharm") / 100; sWave_.t = p("bwave") / 100; sEcc_.t = p("becc") / 100;
        sTune_.t = p("tune") + p("fine") / 100; sCut_.t = p("mcut"); sRes_.t = p("mres") / 100; sPos_.t = p("mpos") / 100; sWarp_.t = p("mwarp") / 100;
    }
    double noteFreq(const V& v, double pm) const { return dsp::mtof(v.semi + sTune_.v) * pm; }
    void panic() { for (V& v : v_) v.on = false; makeHoleSafe(); }
    void makeHoleSafe() { if (hole_) hole_->emergency(); }

    // the ring's modes, struck at the voice's frame (phase0: the fundamental's phase, so a merge hands over without a step)
    void strike(V& v, double fN, double phase0) {
        const double a = qs2::clampd(p("rspin"), 0, 0.998);
        const double f220 = fN * std::pow(qs2::qnmF(0, a) / qs2::qnmF(0, 0.7), 0.25);   // the note at spin 0.7; spin nudges the pitch [guess]
        const int nm = (int)std::lround(p("rmodes"));
        const double st = p("rstrike") / 100, ov = p("rover") / 100, len = p("rlen") / 100, dl = v.delta;
        const double amp[qs2::kModes] = {1, nm >= 2 ? .12 + .5 * dl : 0, nm >= 3 ? .08 : 0, nm >= 4 ? .05 + .3 * dl : 0, ov * 1.2 * (.5 + .5 * st), ov * .8 * st};
        const double g = (0.3 + 0.7 * st) * 0.8;
        v.nModes = 0;
        for (int m = 0; m < qs2::kModes; m++) {
            const double f = f220 * qs2::qnmF(m, a) / qs2::qnmF(0, a);
            const double tau = qs2::qnmQ(m, a) / (qs2::kPi * f) * len;
            v.fr[m] = f; v.dec[m] = std::exp(-1.0 / (std::max(1e-4, tau) * sr_));
            const double A = amp[m] * g * (m ? (0.5 + st) : 1) * qs2::fadeTop(f, sr_);
            const double ph = m == 0 ? phase0 : 0;   // the other modes start at sine phase 0 (no step)
            v.zr[m] = A * std::cos(ph); v.zi[m] = A * std::sin(ph);
            v.cr[m] = v.dec[m] * std::cos(qs2::kTau * f / sr_); v.ci[m] = v.dec[m] * std::sin(qs2::kTau * f / sr_);
            if (A > 0) v.nModes = m + 1;
        }
        v.fStrike = fN; v.ringStarted = true;
    }
    void retuneRing(V& v, double ratio) {   // pitch bend and glide while it rings: every mode follows
        for (int m = 0; m < v.nModes; m++) {
            const double f = v.fr[m] * ratio, w = qs2::kTau * std::min(f, 0.49 * sr_) / sr_;
            v.cr[m] = v.dec[m] * std::cos(w); v.ci[m] = v.dec[m] * std::sin(w);
        }
    }

    // all voices into L and R (written, not added); true when a voice sounds
    bool renderVoices(float* L, float* R, int n) {
        bool any = false;
        for (int i = 0; i < n; i++) L[i] = R[i] = 0;
        const double sr = sr_;
        // the hole's own settings for the Fates (read by the hole when its settings arrive)
        const bh2::S& hs = hole_ ? hole_->s : sDef_;
        const double pe = 1.5 * std::pow(3.0, (50 - hs.edge) / 50), pa = hs.plunge / 50;
        const double orbitSec = hs.ofree ? hs.oper / 1000 : hs.obeats * 60 / bpm_;
        const double lingerC = std::exp(std::log(1e-5) / (std::max(0.1, hs.linger) * sr));
        for (int i = 0; i < n; i++) {
            const double gB = gBin_.tick(), gR = gRng_.tick(), gM = gMat_.tick(), gS = gSub_.tick(), gNz = gNoi_.tick();
            const double tilt = sTilt_.tick(), harm = sHarm_.tick(), wave = sWave_.tick(), ecc0 = sEcc_.tick();
            sTune_.tick(); const double cut = sCut_.tick(), res = sRes_.tick(), pos = sPos_.tick(), warp = sWarp_.tick();
            const double pm = pitchMod(sr);
            const bool grid = ((frame_ + i) & 7) == 0;
            const double ci = std::cos(tilt), aP = (1 + ci * ci) / 2, aX = ci;   // the two polarisations seen at Tilt
            const bool matOn = gM + gS + gNz > 1e-7;
            double oL = 0, oR = 0; bool anyNow = false;
            for (V& v : v_) {
                if (!v.on) continue;
                any = anyNow = true;
                const double t = (double)v.n;
                // ---- the Fate's pitch, level and place ----
                double fateSt = 0, fateG = 1, pan = 0;
                if (v.fate == Orbit) {
                    const double insp = std::exp(-hs.insp / 100 * 1.2 * t / sr);
                    const double P = std::max(0.015, orbitSec * insp);
                    v.th += v.dir * qs2::kTau / (P * sr); if (v.th > qs2::kTau) v.th -= qs2::kTau; if (v.th < 0) v.th += qs2::kTau;
                    const double c = std::cos(v.th);
                    fateSt = 12 * std::log2(1 + 0.03 * hs.dopp / 100 * c);   // Doppler: up when it comes toward you
                    fateG = 1 - 0.5 * hs.kepler / 100 * (1 - c) / 2;          // dimmer behind the hole
                    pan = std::sin(v.th) * std::min(1.0, hs.swid / 100);
                } else if (v.fate == Flyby) {
                    const double tc = 0.5 * v.Tf, w = std::max(1.0, v.Tf / 6 * std::sqrt(hs.bend / 1.5)), x = (t - tc) / w, g = std::exp(-x * x);
                    fateSt = -hs.shift * g - 2 * hs.dopp / 100 * std::tanh(x);   // the dip at closest approach, Doppler before and after
                    fateG = 1 - 0.8 * hs.dim / 100 * g;
                    pan = v.dir * std::tanh(x / 1.5) * std::min(1.0, hs.swid / 100);
                }
                // ---- the note's frequency (glide, Tune and Fine, bend and vibrato, the Fate's pitch) ----
                if (v.semi != v.tgt) { v.semi += (v.tgt - v.semi) * v.cGl; if (std::fabs(v.semi - v.tgt) < 1e-6) v.semi = v.tgt; }
                if (grid || v.n == 0) {
                    const double f = dsp::mtof(v.semi + sTune_.v + fateSt) * pm;
                    if (v.ringStarted && std::fabs(f - v.fN) > 1e-9 * f) retuneRing(v, f / v.fStrike);
                    v.fN = f;
                    if (matOn) { v.f.set(cut, 0.7071 + res * res * 14, sr); const double H = 0.45 * sr / std::max(1.0, f); int l = 0; while (l < qs2wt::NL - 1 && (256 >> l) > H) l++; v.lvl = l; }
                }
                const double fN = v.fN;
                double M = 0, S = 0;
                // ---- Binary ----
                double gx = 0;   // the binary's weight in the hand-over (1 before the merge, falls to 0 over xfN)
                if (v.binOn && (v.n < v.mergeN + v.xfN)) {
                    if (v.n < v.mergeN) {
                        if (grid || v.n == 0) {
                            const double r = (v.T - t) / v.tauE;   // > 1 until the merge
                            const double c = std::pow(r, -v.k);
                            v.fBin = fN * c; v.ampB = std::pow(c, 2.0 / 3);
                            v.ecc = std::min(0.9, ecc0 * std::pow(std::max(1.0, v.fBin / v.fStart), -19.0 / 18));   // the orbit rounds off as it shrinks (e ~ f^(-19/18))
                        }
                        gx = 1;
                    } else {
                        v.fBin = fN; v.ampB = 1; v.ecc = 0;
                        const double j = (t - v.mergeN) / v.xfN;
                        gx = 0.5 * (1 + std::cos(qs2::kPi * j));
                    }
                    // the orbit: true anomaly nu (Kepler: d nu / dt = n (1 + e cos nu)^2 / (1 - e^2)^1.5); the wave is at 2 nu
                    const double e = v.ecc, nu = qs2::kTau * v.ph, c1 = std::cos(nu), s1 = std::sin(nu);
                    const double kf = e > 0 ? (1 + e * c1) * (1 + e * c1) / std::pow(1 - e * e, 1.5) : 1;
                    const double fInst = v.fBin * kf;
                    v.ph += 0.5 * fInst / sr; if (v.ph >= 1) v.ph -= 1;
                    const double s2 = 2 * s1 * c1, c2 = c1 * c1 - s1 * s1, s3 = s2 * c1 + c2 * s1, c3 = c2 * c1 - s2 * s1, s4 = 2 * s2 * c2, c4 = c2 * c2 - s2 * s2;
                    const double cB = std::cbrt(v.fBin / std::max(1.0, fN));   // v / v_merge, roughly
                    const double h21 = v.delta * 0.3 * cB, h33 = (0.6 * v.delta + 0.3 * harm) * cB * qs2::fadeTop(1.5 * fInst, sr), h44 = harm * 0.5 * cB * cB * qs2::fadeTop(2 * fInst, sr);
                    double plus = s2 + h21 * s1 + h33 * s3 + h44 * s4, cross = c2 + h21 * c1 + h33 * c3 + h44 * c4;
                    if (wave > 0) {   // toward a bright wave: a band-limited saw on the same phase
                        const double dt = std::min(0.45, fInst / sr);
                        double p2 = 2 * v.ph; p2 -= std::floor(p2); double p2q = p2 + 0.25; if (p2q >= 1) p2q -= 1;
                        p2 += 0.25; if (p2 >= 1) p2 -= 1;   // sin(2 nu) starts at 0 rising: the saw lines up a quarter later
                        const double saw = -(2 * p2 - 1 - dsp::blep(p2, dt)), sawq = -(2 * p2q - 1 - dsp::blep(p2q, dt));
                        plus += wave * (0.6 * saw - plus); cross += wave * (0.6 * sawq - cross);
                    }
                    const double eA = e > 0 ? std::pow((1 + e * c1) / (1 + e), 2) : 1;   // pulses: loud and bright at closest approach
                    const double a = gB * v.vel * v.ampB * eA * gx * 0.7;
                    M += a * aP * plus; S += a * aX * cross;
                    if (v.ringOn && !v.ringStarted && v.n == v.mergeN) strike(v, fN, qs2::kTau * (2 * v.ph - std::floor(2 * v.ph)));
                }
                // ---- Ring ----
                if (v.ringOn && !v.ringStarted && v.n >= v.ringN) strike(v, fN, 0);
                if (v.ringStarted && v.nModes) {
                    const double rIn = v.binOn ? (1 - gx) : std::min(1.0, (t - v.ringN) / (0.001 * sr));   // fades in over the hand-over (or 1 ms)
                    const double a = gR * v.vel * rIn;
                    double mid = 0;
                    for (int m = 0; m < v.nModes; m++) {
                        const double zr = v.zr[m] * v.cr[m] - v.zi[m] * v.ci[m], zi = v.zr[m] * v.ci[m] + v.zi[m] * v.cr[m];
                        v.zr[m] = zr; v.zi[m] = zi;
                        if (m) mid += zi;
                    }
                    M += a * (aP * v.zi[0] + mid); S += a * aX * v.zr[0];
                    if (v.zr[0] * v.zr[0] + v.zi[0] * v.zi[0] < 1e-14 && t > v.ringN + v.xfN) v.nModes = 0;   // rung out
                }
                // ---- Matter: the wavetable (Position, Warp), the sub an octave down, noise, the low pass ----
                if (matOn) {
                    const double dtw = fN / sr;
                    double ph = v.wph + warp * 0.9 * v.wph * (1 - v.wph);   // phase warp, monotonic (|slope| < 1 + 0.9)
                    if (ph >= 1) ph -= 1;
                    const double fp = pos * (qs2wt::WTF - 1); const int f0 = std::min(qs2wt::WTF - 2, (int)fp); const double fx = fp - f0;
                    const double w0 = qs2wt::cubic(tab_->at(f0, v.lvl), ph), w1 = qs2wt::cubic(tab_->at(f0 + 1, v.lvl), ph);
                    const double wt = w0 + (w1 - w0) * fx;
                    const double sub = qs2wt::cubic(subTab()->at(0, qs2wt::NL - 1), v.sph);
                    const double x = gM * wt + gS * sub + gNz * v.nz.next();
                    M += v.vel * v.f.tick(x) * 0.5;
                    v.wph += dtw; if (v.wph >= 1) v.wph -= 1;
                    v.sph += 0.5 * dtw; if (v.sph >= 1) v.sph -= 1;
                }
                // ---- the voice's level: 2 ms in, the Fate, its own fall into the hole, linger, escape, steal ----
                double env = std::min(1.0, (t + 1) / (0.002 * sr)) * fateG;
                bool done = false;
                if (t >= v.tFall) {
                    const double u = (t - v.tFall - v.holdN) / v.fallN;
                    if (u >= 1) { done = true; env = 0; }
                    else if (u > 0) { const double r = hole_ ? hole_->shape(u, pa) : 1 - u; env *= std::pow(std::max(0.0, r), pe); }
                }
                if (t >= v.lingerAt) { v.lingerG *= lingerC; env *= v.lingerG; if (v.lingerG < 1e-5) done = true; }
                if (t >= v.endEsc) { v.escG *= std::exp(std::log(1e-5) / (std::max(0.02, 0.3 * v.Tf / sr) * sr)); env *= v.escG; if (v.escG < 1e-5) done = true; }
                if (v.fate == Merge && v.binOn && t > v.mergeN + v.xfN && !v.nModes && !matOn) done = true;   // rung out, nothing left
                if (!v.binOn && !v.ringOn && !matOn && v.fate == Merge) done = true;
                if (v.fade) { env *= (double)v.fade / v.fadeN; if (--v.fade == 0) done = true; }
                // stereo: middle and side, then the Fate's place (a balance)
                double l = (M + S) * env, r = (M - S) * env;
                if (pan != 0) { l *= std::min(1.0, 1 - pan); r *= std::min(1.0, 1 + pan); }
                oL += l; oR += r;
                v.n++;
                if (done) v.on = false;
            }
            L[i] = (float)oL; R[i] = (float)oR;
            if (anyNow) idle_ = 0; else idle_++;
        }
        return any;
    }
    const qs2wt::Table* subTab() const { return sub_.get(); }

    V v_[qs2::kSlots];
    int fate_ = Merge;
    std::string event_ = "Merge", bsync_ = "Free", bnote_ = "1/1";
    std::shared_ptr<const qs2wt::Table> tab_, sub_;   // sub_: the Basic table's sine (frame 0), made in the constructor
    RenderContext ctx_;
    std::unique_ptr<bh2::BlackHole> hole_;
    JValue holeJ_;
    std::vector<float> zeros_;
    bh2::S sDef_;
    dsp::Smooth gBin_, gRng_, gMat_, gSub_, gNoi_, sTilt_, sHarm_, sWave_, sEcc_, sTune_, sCut_, sRes_, sPos_, sWarp_;
    unsigned long long frame_ = 0; long idle_ = 0; bool skip_ = false; unsigned long age_ = 0; double lastSemi_ = -1;
};

REGISTER_AL_INSTRUMENT("quasar", Quasar);

}  // namespace inst
}  // namespace al
