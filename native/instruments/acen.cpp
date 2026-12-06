// Proxima Centauri ('acen'), task AS3 (the engine side): the alien spaceship synth, built only in 421Thalamus. Shown name
// Proxima Centauri (the user, 6 Dec 2026); the id 'acen' and the docs' file names (docs/alpha-centauri-*) stay.
// Contract: docs/alpha-centauri-instrument.md (ids, ranges, defaults); exact numbers: docs/alpha-centauri-dsp.md (lane AS1,
// the sound lab; it wins over the contract's [guess] values).
//
// Steps (docs/lanes/as3-next.md): R1 the skeleton reading every id, voices, Mono and Glide, the amp envelope, the Reactor
// (emissions from a wavetable frame, Charge with key follow and its sweep, Half-life, Stability with Seed, Fission, Fusion,
// Element 115 with 'critical', Sub, Phase lock), modes Hover and Pulse with Length and sync. R2 the amplifiers Bend,
// Lattice and Beam, Omicron and Delta, Focus, the Emitters and Belly first. R3 Tick, Beam, Warp, Abduction, the Field, the
// Waves and the second envelope. R4 Transmission, the sample isotope, Render, the display report, Morph and State B.
// Done: R1. Until their step, the other ids are read and kept (main = false) and modes Tick, Beam, Warp and Talk play
// like Hover.
//
// How a note goes (dsp doc 1.3 to 1.9): the REACTOR runs at 2 x the rate: every cycle of the pitch fires one emission (a
// wavetable read that restarts each cycle or each Fission slot, times a window that always ends at zero), Stability's
// seeded hash decides per cycle whether it fires, how late, how loud and at which Charge; Fusion pushes the read phase
// by the stored last emission; Element 115 drives a soft saturator ('critical' above 100 %: a loud note lengthens its
// Half-life and growls by itself) -> one halfband down to the rate -> a 12 Hz DC blocker -> + the Sub (a sine or the
// isotope's 8 harmonics, phase 0 at a locked note start) -> x the amp envelope (Pulse: exactly Length, no tail) and the
// velocity -> x Bend level (Bend at Mass 0 passes the reactor through, dsp doc 2.2) -> Level. Mono until the Emitters (R2).
//
// Real-time rules: no allocation, locks or system calls in renderSpan (fixed voice slots, every id pre-filled in vals_, the
// tables are the shared built-in ones made off the audio thread); every knob glides (Charge, Key follow, Element 115, Sub,
// Bend level, Level, Tune and Fine: 10 ms; the values read once a cycle change at a cycle border, where the emission is
// zero); flush-to-zero for the whole call (NodeFloatState); band-limited: mip levels chosen per cycle from the cycle's
// largest Charge, the reactor and the drive at 2 x, a 79-tap halfband down, Charge x pitch held under 0.18 x the rate.
// A note with Phase lock on starts every state at zero (cycle clock, counter, stored emission, halfband, DC blocker, Sub):
// with Stability 100 % (or any Stability: the pattern is seeded by Seed and key) every Pulse hit is the same bits.
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "../engine/core/device.h"   // NodeFloatState
#include "inst_dsp.h"
#include "instrument.h"
#include "wt_tables.h"

namespace al {
namespace inst {

namespace as3 {
constexpr double kPi = 3.141592653589793, kTau = 6.283185307179586;
constexpr int kSlots = 12, kG = 256;   // voice slots (8 voices + fading ones); the stored emission's points - 1

// dsp doc 1.5: the seeded pattern (32 bit, wrapping). Check: seed 115, key 36: n = 0 gives 0.648043, 0.235151, 0.144005,
// 0.114535; n = 1 gives 0.130711, 0.864563, 0.317387, 0.309797
inline uint32_t mix(uint32_t h) { h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16; return h; }
inline void pattern(uint32_t seed, uint32_t key, uint32_t n, double u[4]) {
    uint32_t h = mix(seed * 0x9E3779B1u + key * 0x85EBCA6Bu + n * 0xC2B2AE35u + 0x27D4EB2Fu);
    for (int i = 0; i < 4; i++) { if (i) h = mix(h + 0x9E3779B9u); u[i] = h / 4294967296.0; }
}
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
// dsp doc 1.7: tanh(v) = v (27 + v^2) / (27 + 9 v^2) for |v| <= 3, else the sign
inline double tanhC(double v) { if (v >= 3) return 1; if (v <= -3) return -1; const double q = v * v; return v * (27 + q) / (27 + 9 * q); }
inline double noteBeats(std::string s, double def) {
    double mul = 1;
    auto ends = [&](const char* t) { const size_t n = std::strlen(t); return s.size() >= n && s.compare(s.size() - n, n, t) == 0; };
    if (ends(" dotted")) { mul = 1.5; s.resize(s.size() - 7); } else if (ends(" triplet")) { mul = 2.0 / 3; s.resize(s.size() - 8); }
    else if (ends("d")) { mul = 1.5; s.pop_back(); } else if (ends("t")) { mul = 2.0 / 3; s.pop_back(); }
    const size_t sl = s.find('/');
    if (sl == std::string::npos) return def;
    const double a = std::atof(s.substr(0, sl).c_str()), b = std::atof(s.substr(sl + 1).c_str());
    return (a > 0 && b > 0) ? 4 * a / b * mul : def;
}
inline bool isFree(const std::string& s) { return s.empty() || s == "Free" || s == "free" || s == "0" || s == "false"; }
// a smoothed knob: one pole in about 10 ms, snaps to its target when it is that close (so a settled value is exact)
struct Sm {
    double v = 0, t = 0, c = 0;
    void init(double ms, double sr) { c = std::exp(-1.0 / (ms * 0.001 * sr)); }
    void snap(double x) { v = t = x; }
    double tick() { if (v != t) { v = t + (v - t) * c; if (std::fabs(v - t) <= 1e-12 * (1 + std::fabs(t))) v = t; } return v; }
};
// the halfband of inst_dsp.h (Kaiser-windowed sinc, 79 taps, beta 10.2) with its taps shared by every voice: a voice holds
// only the state, so starting a note never recomputes the filter
struct HbTaps {
    static constexpr int L = 79, M = 39;
    double h[L];
    HbTaps() {
        auto bi0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; if (t < 1e-17 * s) break; } return s; };
        const double be = 10.2, d = bi0(be); double sm = 0;
        for (int n = 0; n < L; n++) {
            const int m = n - M; const double r = (double)m / M, w = bi0(be * std::sqrt(std::max(0.0, 1 - r * r))) / d;
            const double sn = m == 0 ? .5 : (m % 2 == 0 ? 0 : std::sin(kPi * m / 2) / (kPi * m));
            h[n] = sn * w; sm += h[n];
        }
        for (double& x : h) x /= sm;
    }
};
inline const HbTaps& hbTaps() { static const HbTaps T; return T; }
struct Hb {
    double buf[2 * HbTaps::L]; int pos = 0;
    void reset() { std::memset(buf, 0, sizeof buf); pos = 0; }
    void push(double x) { buf[pos] = buf[pos + HbTaps::L] = x; pos = pos + 1 == HbTaps::L ? 0 : pos + 1; }
    double out(const double* h) const {
        const double* w = buf + pos;
        double y = h[HbTaps::M] * w[HbTaps::L - 1 - HbTaps::M];
        for (int k = 0; k < HbTaps::L; k += 2) y += h[k] * w[HbTaps::L - 1 - k];
        return y;
    }
};
enum Mode { Hover, Pulse, Tick, Beam, Warp, Talk };
inline int modeOf(const std::string& s) {
    static const char* const N[6] = {"hover", "pulse", "tick", "beam", "warp", "talk"};
    std::string l = s; for (char& c : l) c = (char)std::tolower((unsigned char)c);
    for (int i = 0; i < 6; i++) if (l == N[i]) return i;
    return -1;
}
inline const wtt::Table* tableOf(const std::string& v) {
    static const char* const shown[wtt::kNT] = {"Basic shapes", "Analog PWM", "Vowels", "Filter sweep", "Digital bells", "Drawbar organ",
                                                "Metal", "Growl", "Glass", "Strings", "Hard sync", "Digital edge"};
    int ti = 0;
    for (int i = 0; i < wtt::kNT; i++) if (v == wtt::kWtNames[i] || v == shown[i]) ti = i;
    return wtt::builtIn(ti).get();   // made once per process (call_once) and kept: a plain pointer is safe to hold
}
}  // namespace as3

class ProximaCentauri : public Instrument {
public:
    ProximaCentauri() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        tab_ = as3::tableOf("basic");
        (void)as3::hbTaps();
    }

    const std::vector<ParamInfo>& params() const override {
        // main = acts in this step and in the default mode Pulse (inst_check moves every main knob); false: read and kept,
        // acts in another mode or from its step on. Texts (setText): mode, iso, lsync, lnote, config, fshape, bpol, text,
        // tstep, tsync, abdir, absync, abnote, enote, w1sync, w1shape, w1to, w2sync, w2shape, w2to, mto.
        static const std::vector<ParamInfo> P = {
            // ---- the note
            {"shot", "One-shot", "", 0, 1, 0, false}, {"voices", "Voices", "", 1, 8, 4, false}, {"mono", "Mono", "", 0, 1, 1, false},
            {"glide", "Glide", "ms", 0, 2000, 0, false}, {"tune", "Tune", "st", -36, 36, 0}, {"fine", "Fine", "ct", -100, 100, 0},
            {"len", "Length", "ms", 5, 8000, 90}, {"ticks", "Emissions", "", 1, 32, 1, false},
            // ---- Reactor (dsp doc 1)
            {"ipos", "Position", "%", 0, 100, 0}, {"sstart", "Sample start", "%", 0, 100, 0, false}, {"ssize", "Size", "%", 1, 100, 10, false},
            {"charge", "Charge", "", 0.25, 32, 1}, {"ctrack", "Key follow", "%", 0, 100, 100}, {"half", "Half-life", "%", 2, 100, 100},
            {"stab", "Stability", "%", 0, 100, 100}, {"seed", "Seed", "", 0, 999, 115, false}, {"fiss", "Fission", "", 1, 8, 1},
            {"fus", "Fusion", "%", 0, 100, 0}, {"e115", "Element 115", "%", 0, 150, 50},
            {"sub", "Sub", "dB", -90, 0, -90}, {"suboct", "Octave", "", -2, 0, -1, false}, {"subiso", "Same isotope", "", 0, 1, 0, false},
            {"plock", "Phase lock", "", 0, 1, 1, false}, {"cenv", "Charge sweep", "oct", -4, 4, 3}, {"ctime", "Sweep time", "ms", 5, 2000, 50},
            {"drift", "Drift", "%", 0, 100, 20, false},
            // ---- Amplifiers (R2): Bend's level acts now (Bend at Mass 0 is the reactor itself)
            {"asel", "Selected", "", 1, 3, 1, false},
            {"a1", "Bend level", "dB", -90, 0, 0}, {"a1amt", "Mass", "%", 0, 100, 0, false}, {"lens", "Lens", "%", 0, 100, 50, false},
            {"folds", "Folds", "", 0, 8, 0, false},
            {"a2", "Lattice level", "dB", -90, 0, -90, false}, {"a2amt", "Strike", "%", 0, 100, 50, false}, {"lshape", "Shape", "%", 0, 100, 0, false},
            {"lsize", "Size", "", 0.25, 8, 1, false}, {"lfix", "Fixed", "", 0, 1, 0, false}, {"lring", "Ring", "ms", 10, 8000, 400, false},
            {"a3", "Beam level", "dB", -90, 0, -90, false}, {"a3amt", "Feedback", "%", 0, 99, 60, false}, {"bsweep", "Sweep", "oct", -5, 5, 2, false},
            {"btime", "Time", "ms", 5, 2000, 80, false},
            {"focus", "Focus", "%", 0, 100, 100, false},
            {"e1x", "Emitter 1 x", "", -100, 100, 0, false}, {"e1y", "Emitter 1 y", "", -100, 100, 0, false},
            {"e2x", "Emitter 2 x", "", -100, 100, 0, false}, {"e2y", "Emitter 2 y", "", -100, 100, 0, false},
            {"e3x", "Emitter 3 x", "", -100, 100, 0, false}, {"e3y", "Emitter 3 y", "", -100, 100, 0, false},
            {"belly", "Belly first", "", 0, 1, 1, false},
            // ---- Transmission (R4)
            {"rand", "Random", "", 0, 1, 1, false}, {"tseed", "Seed", "", 0, 999, 51, false}, {"lang", "Language", "%", 0, 100, 70, false},
            {"tongue", "Tongue", "ms", 5, 500, 60, false}, {"throat", "Throat", "st", -12, 12, 0, false}, {"talk", "Talk amount", "%", 0, 100, 0, false},
            // ---- Abduction (R3)
            {"abd", "Abduct", "", 0, 1, 0, false}, {"abdep", "Depth", "oct", 0.5, 5, 2, false}, {"abtime", "Time", "ms", 50, 8000, 1000, false},
            {"abwob", "Wobble", "%", 0, 100, 40, false}, {"abrate", "Rate", "Hz", 1, 40, 8, false}, {"absnap", "Snap", "ms", 0, 1000, 30, false},
            {"abhold", "Hold", "", 0, 1, 0, false}, {"abmw", "Mod wheel", "", 0, 1, 0, false},
            // ---- Field (R3)
            {"space", "Space", "%", 0, 100, 10, false}, {"shim", "Shimmer", "%", 0, 100, 0, false}, {"echo", "Echo", "%", 0, 100, 0, false},
            {"efb", "Echo feedback", "%", 0, 90, 30, false},
            // ---- Motion (R3)
            {"w1rate", "Wave 1 rate", "Hz", 0.02, 40, 1, false}, {"w1amt", "Wave 1 amount", "%", -100, 100, 0, false},
            {"w2rate", "Wave 2 rate", "Hz", 0.02, 40, 1, false}, {"w2amt", "Wave 2 amount", "%", -100, 100, 0, false},
            // ---- the amp envelope (a fast pluck; Hover, Tick, Beam, Warp and Talk use it, Pulse has its own window)
            {"aa", "Attack", "s", 0, 10, 0.002, false}, {"ah", "Hold", "s", 0, 10, 0, false}, {"ad", "Decay", "s", 0, 10, 0.4, false},
            {"as", "Sustain", "%", 0, 100, 30, false}, {"ar", "Release", "s", 0, 10, 0.15, false},
            // ---- the second envelope (R3)
            {"ma", "Env 2 attack", "s", 0, 10, 0.002, false}, {"mh", "Env 2 hold", "s", 0, 10, 0, false}, {"md", "Env 2 decay", "s", 0, 10, 0.3, false},
            {"ms", "Env 2 sustain", "%", 0, 100, 0, false}, {"mr", "Env 2 release", "s", 0, 10, 0.1, false}, {"mamt", "Env 2 amount", "%", -100, 100, 0, false},
            // ---- global
            {"level", "Level", "dB", -24, 12, -6}, {"morph", "Morph", "%", 0, 100, 0, false}};
        return P;
    }

    void setText(const std::string& key, const std::string& v) override {
        if (key == "mode") { const int m = as3::modeOf(v); if (m >= 0) mode_ = m; }
        else if (key == "iso") { if (v != "sample") tab_ = as3::tableOf(v); }   // 'sample': the dropped sample (R4); until then the table stays
        else if (key == "lsync") lsync_ = !as3::isFree(v);
        else if (key == "lnote") lnoteBeats_ = as3::noteBeats(v, 0.25);
        // the other texts are read from their step on
    }
    // a switch the page may send as a number
    void setExtra(const std::string& key, double v) override {
        if (key == "mode" && v >= 0 && v < 6) mode_ = (int)v;
        else if (key == "lsync") lsync_ = v >= 0.5;
    }

    // ---- for the checks (native/instruments/tests/acen_check.cpp)
    static void patternFor(uint32_t seed, uint32_t key, uint32_t n, double u[4]) { as3::pattern(seed, key, n, u); }
    long cyclesFired() const { return fired_; }
    long cyclesAll() const { return cycles_; }
    int voicesOn() const { int k = 0; for (const V& v : v_) if (v.on) k++; return k; }

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        for (as3::Sm* s : smooth()) s->init(10, sr_);
        settle();
        frame_ = 0; age_ = 0; held_ = 0; fired_ = cycles_ = 0;
        dcR_ = std::exp(-as3::kTau * 12 / sr_);
        pitchModReset();
    }
    void settle() override { targets(); for (as3::Sm* s : smooth()) s->snap(s->t); }
    void changed(const std::string& key) override { (void)key; targets(); }

    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long lenFrames) override {
        (void)lenFrames;
        const bool mono = p("mono") >= 0.5;
        // the key stack (mono's legato and its return to a held key)
        removeHeld(pitch);
        if (held_ < kHeld) heldK_[held_++] = pitch;
        // mono legato (not in Pulse: every Pulse note is a new hit): the sounding voice takes the new pitch
        if (mono && mode_ != as3::Pulse && held_ > 1) {
            for (V& v : v_) if (v.on && !v.fade && v.held && !v.rel) {
                v.tgt = pitch; v.key = pitch; v.vel = as3::clampd(vel, 0, 1);
                if (p("glide") <= 0) v.semi = pitch;
                return;
            }
        }
        V* slot = nullptr; int live = 0;
        const int poly = mono ? 1 : (int)std::lround(p("voices"));
        for (V& v : v_) if (v.on && !v.fade) live++;
        while (live >= poly) {   // too many: the oldest fades in 3 ms
            V* old = nullptr;
            for (V& v : v_) if (v.on && !v.fade && (!old || v.born < old->born)) old = &v;
            if (!old) break;
            old->fade = old->fadeN = std::max(1, (int)(.003 * sr_)); live--;
        }
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (!slot) for (V& v : v_) if (!slot || v.fade < slot->fade) slot = &v;   // every slot busy: the one nearest its end
        start(*slot, pitch, vel);
    }
    void onNoteOff(int pitch) override {
        removeHeld(pitch);
        const bool mono = p("mono") >= 0.5;
        for (V& v : v_) {
            if (!v.on || !v.held || v.key != pitch) continue;
            if (mono && mode_ != as3::Pulse && held_ > 0) {   // back to the newest key still held, legato
                v.tgt = v.key = heldK_[held_ - 1];
                if (p("glide") <= 0) v.semi = v.tgt;
                continue;
            }
            v.held = false;
            if (!v.pulse && !v.shot) release(v);
        }
    }
    void onAllOff() override {
        held_ = 0;
        for (V& v : v_) if (v.on) { v.held = false; if (!v.fade) v.fade = v.fadeN = std::max(1, (int)(.003 * sr_)); }
    }

    void renderSpan(float* L, float* R, int n) override {
        NodeFloatState fz;   // flush-to-zero for the whole call: no denormal stalls in any recursive state
        const double* h = as3::hbTaps().h;
        for (int j = 0; j < n; j++) {
            const double pm = pitchMod(sr_);
            const double tune = sTune_.tick(), chg = sCharge_.tick(), ktr = sTrack_.tick(), e115 = sE115_.tick();
            const double gSub = sSub_.tick(), gA1 = sA1_.tick(), gLvl = sLevel_.tick();
            double y = 0;
            for (V& v : v_) if (v.on) y += voice(v, pm, tune, chg, ktr, e115, gSub, gA1, h);
            y *= gLvl;
            if (!std::isfinite(y)) { y = 0; panic(); }
            L[j] = R[j] = (float)y;
            frame_++;
        }
    }

private:
    static constexpr int kHeld = 16;
    struct Env {   // attack (straight), hold, decay and release (a capacitor curve), sustain
        enum St { Att, Hold, Dec, Sus, Rel, Done } st = Done;
        dsp::Seg s; double v = 0, S = 0; long hold = 0, nH = 0, nD = 1;
        void start(long nA, long nh, long nd, double sus) { S = sus; hold = nh; nD = nd; st = Att; v = 0; s.set(0, 1, std::max(1L, nA), 0); }
        void release(long nR) { if (st >= Rel) return; st = Rel; s.set(v, 0, std::max(1L, nR), 4); }
        double tick() {
            switch (st) {
                case Done: return v = 0;
                case Sus: return v = S;
                case Hold: if (++nH >= hold) { st = Dec; s.set(1, S, nD, 4); } return v = 1;
                default: break;
            }
            double y = s.tick();
            if (s.done()) {
                if (st == Att) { if (hold > 0) { st = Hold; nH = 0; } else { st = Dec; s.set(1, S, nD, 4); } y = 1; }
                else if (st == Dec) { st = Sus; y = S; }
                else { st = Done; y = 0; }
            }
            return v = y;
        }
    };
    struct V {
        bool on = false, held = false, rel = false, pulse = false, shot = false, drift = false;
        int key = 0, fade = 0, fadeN = 1; uint32_t born = 0; double vel = 0;
        double semi = 0, tgt = 0, cGl = 1;   // the pitch (semitones), glide's coefficient
        // the reactor at 2 x the rate
        long ii = 0;   // inner samples since the note start (the sweep clock is not restarted by legato)
        double tpos = 0, T = 1;   // the current cycle's start (inner samples, a fraction) and length
        uint32_t n = 0; bool fired = true, cyc = false;
        double jit = 0, amp = 1, cmul = 1, half = 1, fus = 0, FUS = 0, decMul = 1, dec = 1, te = .1, ts = .1;
        int k = 1, slot = -1; bool decOn = false; double theta = 0;
        const float* fa = nullptr; const float* fb = nullptr; double fm = 0;   // the isotope's two frames at the chosen mip level
        float yprev[as3::kG + 1], ycur[as3::kG + 1]; int gNext = 0; double lastPhi = 0, lastY = 0;
        double sw = 1, swMul = 1;   // the Charge sweep: e^(-3 t / Sweep time)
        as3::Hb hb; double dcx = 0, dcy = 0;
        double sp = 0;   // the Sub's phase (cycles)
        Env env; long nOut = 0, lenN = 0, upN = 1, dnN = 1;   // Pulse: exactly Length, 0.5 ms up, 4 ms down
        double drPh = 0, drA = 0, drB = 0; uint32_t drJ = 0; int drKey = 0;   // Hover's Drift walk
    };

    std::vector<as3::Sm*> smooth() { return {&sTune_, &sCharge_, &sTrack_, &sE115_, &sSub_, &sA1_, &sLevel_}; }
    // the numbers the audio thread reads, copied here when a knob moves (no map lookups per sample)
    struct K { double cenv = 3, drift = .2, stab = 1, fiss = 1, half = 1, fus = 0, ipos = 0, subOct = .5, subiso = 0, ctime = 50, ar = .15; uint32_t seed = 115; } k_;
    void targets() {
        k_.cenv = p("cenv"); k_.drift = p("drift") / 100; k_.stab = as3::clampd(p("stab") / 100, 0, 1); k_.fiss = p("fiss");
        k_.half = as3::clampd(p("half") / 100, 0.02, 1); k_.fus = as3::clampd(p("fus") / 100, 0, 1); k_.ipos = as3::clampd(p("ipos") / 100, 0, 1);
        k_.subOct = std::exp2((double)std::lround(p("suboct"))); k_.subiso = p("subiso"); k_.ctime = p("ctime"); k_.ar = p("ar");
        k_.seed = (uint32_t)std::lround(p("seed"));
        sTune_.t = p("tune") + p("fine") / 100;
        sCharge_.t = p("charge"); sTrack_.t = p("ctrack") / 100; sE115_.t = p("e115") / 100;
        sSub_.t = p("sub") <= -89.9 ? 0 : dsp::dbToGain(p("sub"));
        sA1_.t = p("a1") <= -89.9 ? 0 : dsp::dbToGain(p("a1"));
        sLevel_.t = 0.5 * dsp::dbToGain(p("level"));   // 6 dB of headroom: the DC blocker and the halfband lift an asymmetric emission's peak
    }
    void removeHeld(int pitch) {
        int w = 0;
        for (int i = 0; i < held_; i++) if (heldK_[i] != pitch) heldK_[w++] = heldK_[i];
        held_ = w;
    }
    void panic() { for (V& v : v_) v.on = false; }
    void release(V& v) {
        if (v.rel) return;
        v.rel = true;
        v.env.release(std::max(1L, (long)std::lround(std::max(0.002, k_.ar) * sr_)));
    }

    void start(V& v, int pitch, double vel) {
        const bool pulse = mode_ == as3::Pulse;
        const bool lock = pulse || p("plock") >= 0.5;
        v.on = true; v.held = true; v.rel = false; v.fade = 0; v.fadeN = 1;
        v.key = pitch; v.born = ++age_; v.vel = as3::clampd(vel, 0, 1);
        v.pulse = pulse; v.shot = !pulse && p("shot") >= 0.5; v.drift = mode_ == as3::Hover;
        v.tgt = v.semi = pitch;
        const double g = p("glide");
        v.cGl = g > 0 ? 1 - std::exp(-1.0 / (g / 3 * 0.001 * sr_)) : 1;   // dsp doc 1.9: a one pole on the pitch, time constant Glide / 3
        // every state starts at zero (Phase lock); with Phase lock off the phase keeps running with the instrument's clock
        v.ii = 0; v.n = 0; v.slot = -1; v.decOn = false; v.cyc = false; v.theta = 0;
        std::memset(v.yprev, 0, sizeof v.yprev); std::memset(v.ycur, 0, sizeof v.ycur); v.gNext = 0; v.lastPhi = 0; v.lastY = 0;
        v.hb.reset(); v.dcx = v.dcy = 0;
        v.sw = 1; v.swMul = std::exp(-3.0 / (std::max(5.0, k_.ctime) * 0.001 * 2 * sr_));
        const double f0 = freqOf(v, 1, sTune_.v);
        if (lock) { v.tpos = 0; v.sp = 0; }
        else {
            const double ph = std::fmod((double)frame_ * f0 / sr_, 1.0);
            v.tpos = -ph * 2 * sr_ / f0;
            v.sp = std::fmod((double)frame_ * f0 * k_.subOct / sr_, 1.0);
        }
        v.T = 2 * sr_ / f0;
        v.nOut = 0;
        if (pulse) {
            const double sec = lsync_ ? lnoteBeats_ * 60.0 / bpm_ : p("len") * 0.001;
            v.lenN = std::max(2L, (long)std::lround(as3::clampd(sec, 0.005, 8) * sr_));
            v.upN = std::max(1L, (long)std::lround(0.0005 * sr_)); v.dnN = std::max(1L, (long)std::lround(0.004 * sr_));
            if (v.upN + v.dnN > v.lenN) { v.upN = v.lenN / 4 + 1; v.dnN = v.lenN - v.upN; }
        } else {
            v.env.start((long)std::lround(std::max(0.0005, p("aa")) * sr_), (long)std::lround(p("ah") * sr_),
                        std::max(1L, (long)std::lround(std::max(0.001, p("ad")) * sr_)), p("as") / 100);
        }
        v.drKey = pitch; v.drJ = 0; v.drPh = 0; v.drA = drTarget(v, 0); v.drB = drTarget(v, 1);
        startCycle(v, f0, sCharge_.v, sTrack_.v, 0);
    }
    double drTarget(const V& v, uint32_t j) const { double u[4]; as3::pattern(k_.seed, (uint32_t)v.drKey, 100000u + j, u); return 2 * u[0] - 1; }

    double freqOf(const V& v, double pm, double tune) const {
        return as3::clampd(dsp::mtof(v.semi + tune) * pm, 1.0, 0.45 * sr_);
    }
    // dsp doc 1.3a: Charge now (without the cycle's own pattern factor), clamped later
    double chargeNow(const V& v, double f0, double chg, double ktr, double sw) const {
        double c = chg * std::exp2(k_.cenv * sw);
        if (ktr < 1) c *= std::pow(65.406 / f0, 1 - ktr);
        if (v.drift) {
            const double x = 0.5 - 0.5 * std::cos(as3::kPi * v.drPh);
            c *= std::exp2(k_.drift * (v.drA + (v.drB - v.drA) * x));
        }
        return c;
    }

    // the start of a cycle (dsp doc 1.3 and 1.5): pitch, pattern, Fission, Half-life, Fusion, the mip level, the frames
    void startCycle(V& v, double f0, double chg, double ktr, double lev) {
        const double sr2 = 2 * sr_;
        v.T = sr2 / f0;
        const double s = k_.stab;
        if (s < 1) {
            double u[4]; as3::pattern(k_.seed, (uint32_t)v.key, v.n, u);
            v.fired = u[0] < s * s + 0.02 * (1 - s);
            v.jit = 0.30 * (1 - s) * u[1]; v.amp = 1 - 0.60 * (1 - s) * u[2]; v.cmul = std::exp2(0.5 * (1 - s) * (u[3] - 0.5));
        } else { v.fired = true; v.jit = 0; v.amp = 1; v.cmul = 1; }
        v.n++; cycles_++; if (v.fired) fired_++;
        v.k = (int)as3::clampd((double)std::lround(k_.fiss), 1, 8);
        const double e = as3::clampd(sE115_.v, 0, 1.5), crit = as3::clampd((e - 1) / 0.5, 0, 1);
        v.half = k_.half * (1 + 3 * crit * lev);
        double fus = k_.fus;
        fus += (1 - fus) * 0.6 * std::sqrt(crit) * lev;
        v.FUS = std::pow(fus, 1.5);
        v.decMul = std::exp2(-1.0 / (v.T * v.half)); v.decOn = false;
        v.te = std::max(0.10, 4 * f0 / 44100); v.ts = std::max(0.10, 4 * f0 * v.k / 44100);
        v.slot = -1;
        // the largest Charge in this cycle (the sweep is monotonic: its start or its end) picks the mip level
        const double c0 = chargeNow(v, f0, chg, ktr, v.sw) * v.cmul, c1 = chargeNow(v, f0, chg, ktr, v.sw * std::pow(v.swMul, v.T)) * v.cmul;
        const double cmax = std::min(std::max(c0, c1), std::max(1.0, 0.18 * sr_ / f0));
        const int m = (int)std::floor(std::log2(0.5 * sr_ / (std::max(0.25, cmax) * f0)));
        const int lvl = (int)as3::clampd(8 - m, 0, wtt::NL - 1);
        const double pos = k_.ipos * (wtt::WTF - 1);
        const int fi = std::min((int)pos, wtt::WTF - 2);
        v.fm = pos - fi; v.fa = tab_->at(fi, lvl) + 1; v.fb = tab_->at(fi + 1, lvl) + 1;
        v.cyc = true;
    }
    // the end of a cycle: the stored emission (257 points, a 3-point average); a skipped cycle halves it
    void endCycle(V& v) {
        if (v.fired) {
            for (int g = v.gNext; g <= as3::kG; g++) {   // the rest of the cycle falls to the window's zero at phi = 1
                const double x = (double)g / as3::kG, d = 1 - v.lastPhi;
                v.ycur[g] = (float)(d > 1e-12 ? v.lastY * (1 - x) / d : 0);
            }
            v.yprev[0] = (2 * v.ycur[0] + v.ycur[1]) / 3;
            for (int g = 1; g < as3::kG; g++) v.yprev[g] = (v.ycur[g - 1] + v.ycur[g] + v.ycur[g + 1]) / 3;
            v.yprev[as3::kG] = (v.ycur[as3::kG - 1] + 2 * v.ycur[as3::kG]) / 3;
        } else for (float& y : v.yprev) y *= 0.5f;
        v.gNext = 0; v.lastPhi = 0; v.lastY = 0;
    }

    // one inner sample of the reactor (2 x the rate); c = Charge now (with the cycle's factor, clamped), rise = the rise width
    double reactor(V& v, double c, double riseW) {
        double phi = ((double)v.ii - v.tpos) / v.T;
        v.ii++;
        if (phi >= 1) return -2;   // the caller starts the next cycle and asks again
        double y = 0;
        const double phe = phi - v.jit;
        if (v.fired && phe >= 0) {
            const int k = v.k;
            int j = (int)(phe * k); if (j > k - 1) j = k - 1;
            const double phl = phe - (double)j / k;
            if (j != v.slot) { v.slot = j; v.theta = c * phl; } else v.theta += c / v.T;
            double th = v.theta;
            if (v.FUS > 0) {   // dsp doc 1.4: the stored last emission pushes the read phase
                const double q = phi * as3::kG; const int qi = std::min((int)q, as3::kG - 1);
                th += v.FUS * (v.yprev[qi] + (q - qi) * (v.yprev[qi + 1] - v.yprev[qi]));
            }
            if (!v.decOn) { v.dec = std::exp2(-phe / v.half); v.decOn = true; } else v.dec *= v.decMul;
            double w = v.amp * v.dec;
            if (phi > 1 - v.te) w *= 0.5 + 0.5 * std::cos(as3::kPi * (phi - (1 - v.te)) / v.te);
            if (k > 1) { const double x = phl * k; if (x > 1 - v.ts) w *= 0.5 + 0.5 * std::cos(as3::kPi * (x - (1 - v.ts)) / v.ts); }
            if (phl < riseW) w *= 0.5 - 0.5 * std::cos(as3::kPi * phl / riseW);
            const double t = (th - std::floor(th)) * wtt::NP; int ti = (int)t; if (ti >= wtt::NP) ti = wtt::NP - 1;
            const double fr = t - ti;
            const double a = v.fa[ti] + fr * (v.fa[ti + 1] - v.fa[ti]);
            const double b = v.fb[ti] + fr * (v.fb[ti + 1] - v.fb[ti]);
            y = w * (a + v.fm * (b - a));
        }
        // the stored emission's points this sample passed (linear between the last sample and this one)
        if (v.fired) {
            while (v.gNext <= as3::kG && (double)v.gNext / as3::kG <= phi) {
                const double x = (double)v.gNext / as3::kG, d = phi - v.lastPhi;
                v.ycur[v.gNext] = (float)(d > 1e-12 ? v.lastY + (y - v.lastY) * (x - v.lastPhi) / d : y);
                v.gNext++;
            }
            v.lastPhi = phi; v.lastY = y;
        }
        return y;
    }

    // one output sample of a voice
    double voice(V& v, double pm, double tune, double chg, double ktr, double e115, double gSub, double gA1, const double* h) {
        // the amp: Pulse's window (exactly Length), or the envelope
        double a;
        if (v.pulse) {
            const long i = v.nOut;
            if (i >= v.lenN) { v.on = false; return 0; }
            a = i < v.upN ? 0.5 - 0.5 * std::cos(as3::kPi * (i + 0.5) / v.upN)
              : i >= v.lenN - v.dnN ? 0.5 - 0.5 * std::cos(as3::kPi * (v.lenN - i - 0.5) / v.dnN) : 1;
        } else {
            a = v.env.tick();
            if (v.env.st == Env::Done) { v.on = false; return 0; }
            if (v.shot && !v.rel && v.env.st == Env::Sus) release(v);
        }
        v.nOut++;
        if (v.cGl < 1) { v.semi += (v.tgt - v.semi) * v.cGl; if (std::fabs(v.tgt - v.semi) < 1e-9) v.semi = v.tgt; } else v.semi = v.tgt;
        const double f0 = freqOf(v, pm, tune);
        const double lev = v.vel * a;
        // Element 115's drive (dsp doc 1.7): 24 e^2 dB, +6 crit x the note's level
        const double e = as3::clampd(e115, 0, 1.5), crit = as3::clampd((e - 1) / 0.5, 0, 1);
        const double g = std::pow(10.0, (24 * std::min(e, 1.0) * std::min(e, 1.0) + 6 * crit * lev) / 20), gn = 1 / as3::tanhC(g);
        if (v.drift) {   // Hover's Drift walk: 0.8 steps a second, joined by half cosines
            v.drPh += 0.8 / sr_;
            if (v.drPh >= 1) { v.drPh -= 1; v.drJ++; v.drA = v.drB; v.drB = drTarget(v, v.drJ + 1); }
        }
        // two inner samples
        const double cMaxF = std::max(1.0, 0.18 * sr_ / f0);
        const double cb = chargeNow(v, f0, chg, ktr, v.sw);   // Charge now, once a sample (the sweep moves little in half a sample)
        for (int s = 0; s < 2; s++) {
            double c = as3::clampd(cb * v.cmul, 0.25, cMaxF);
            const double riseW = std::max(std::min(0.25 / c, 0.10 / v.k), 2 * f0 / 44100);
            double y = reactor(v, c, riseW);
            if (y == -2) {   // the cycle ended: the next one starts at its exact (fractional) place
                v.ii--;
                endCycle(v);
                v.tpos += v.T;
                startCycle(v, f0, chg, ktr, lev);
                c = as3::clampd(cb * v.cmul, 0.25, cMaxF);
                y = reactor(v, c, std::max(std::min(0.25 / c, 0.10 / v.k), 2 * f0 / 44100));
                if (y == -2) { y = 0; v.tpos = (double)v.ii; }   // (cannot happen: a cycle is longer than a sample)
            }
            v.sw *= v.swMul;
            v.hb.push(as3::tanhC(g * y) * gn);
        }
        double x = v.hb.out(h);
        // the DC blocker at 12 Hz
        const double dc = x - v.dcx + dcR_ * v.dcy; v.dcx = x; v.dcy = dc;
        // the Sub: a sine on f0 x 2^Octave, or the isotope's 8 harmonics; straight to the centre, past the amplifiers
        double sub = 0;
        if (gSub > 0) {
            const double fs = f0 * k_.subOct;
            if (k_.subiso >= 0.5) {
                const double t = v.sp * wtt::NP; const int ti = std::min((int)t, wtt::NP - 1); const double fr = t - ti;
                const float* w = tab_->at(std::min((int)(k_.ipos * (wtt::WTF - 1) + 0.5), wtt::WTF - 1), 5) + 1;
                sub = w[ti] + fr * (w[ti + 1] - w[ti]);
            } else sub = std::sin(as3::kTau * v.sp);
            v.sp += fs / sr_; if (v.sp >= 1) v.sp -= std::floor(v.sp);
            sub *= gSub;
        }
        double out = (dc * gA1 + sub) * a * v.vel;
        if (v.fade > 0) { out *= 0.5 - 0.5 * std::cos(as3::kPi * v.fade / v.fadeN); if (--v.fade == 0) v.on = false; }   // a raised cosine: no corner
        return out;
    }

    V v_[as3::kSlots];
    const wtt::Table* tab_ = nullptr;
    int mode_ = as3::Pulse; bool lsync_ = false; double lnoteBeats_ = 0.25;
    as3::Sm sTune_, sCharge_, sTrack_, sE115_, sSub_, sA1_, sLevel_;
    double dcR_ = 0.998;
    long frame_ = 0; uint32_t age_ = 0; long fired_ = 0, cycles_ = 0;
    int heldK_[kHeld]; int held_ = 0;
};

REGISTER_AL_INSTRUMENT("acen", ProximaCentauri);

// for the checks: the seeded pattern of dsp doc 1.5 and the reactor's cycle counters
void acenPattern(uint32_t seed, uint32_t key, uint32_t n, double u[4]) { as3::pattern(seed, key, n, u); }
long acenCycles(Instrument* I, bool fired) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? (fired ? a->cyclesFired() : a->cyclesAll()) : -1; }

}  // namespace inst
}  // namespace al
