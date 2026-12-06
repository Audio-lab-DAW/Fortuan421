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
// Done: R1, R2. Until their step, the other ids are read and kept (main = false) and modes Tick, Beam, Warp and Talk play
// like Hover.
//
// How a note goes (dsp doc 1.3 to 1.9, 2.1 to 2.6): up to three READERS of the reactor (Bend's, Lattice's, Beam's; each a
// full emission train with its own cycle clock, computed once when they are the same numbers) run at 2 x the rate: every
// cycle of the pitch fires one emission (a wavetable read that restarts each cycle or each Fission slot, times a window
// that always ends at zero), Stability's seeded hash decides per cycle whether it fires, how late, how loud and at which
// Charge; Fusion pushes the read phase by the stored last emission; Bend's reader warps the cycle's phase (Mass, Lens) and
// folds the emission (Folds); Element 115 drives a soft saturator ('critical' above 100 %) -> one halfband down to the
// rate -> a 12 Hz DC blocker -> x the amp envelope and the velocity -> the amplifier (Bend: its level; Lattice: 12
// resonators on crystal ratios fed for Strike's time; Beam: a swept comb) -> per amplifier (for the whole instrument): the
// Focus Time delay, the Emitter's tilt and pan -> sum + the Sub in the centre -> the side high-passed at 150 Hz -> Level.
// Pulse: the note is exactly Length long, the crystal and the comb are cut with it. Other modes: the voice lives on until
// the crystal and the comb are under -80 dB.
//
// Real-time rules: no allocation, locks or system calls in renderSpan (fixed voice slots, every id pre-filled in vals_, the
// delay lines sized in reset(), the tables are the shared built-in ones made off the audio thread); every knob glides
// (10 ms; the values read once a cycle change at a cycle border, where the emission is zero); flush-to-zero for the whole
// call (NodeFloatState); band-limited: mip levels chosen per cycle from the cycle's largest Charge and Bend's peak speed
// and folds, the reactor and the drive at 2 x, a 79-tap halfband down, Charge x pitch x Bend's speed held under 0.18 x
// the rate. A note with Phase lock on starts every state at zero (cycle clocks, counters, stored emissions, halfbands, DC
// blockers, Sub, crystal, comb): with Stability 100 % (or any Stability: the pattern is seeded by Seed and key) every
// Pulse hit is the same bits.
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
// dsp doc 2.3: the 12 mode ratios of the four crystals (Cubic, Hex, Quasi, Harmonic); the lowest mode is 1
constexpr double kLat[4][12] = {
    {1, 1.4142135623730951, 1.7320508075688772, 2, 2.2360679774997898, 2.4494897427831779, 2.8284271247461903, 3, 3.1622776601683795, 3.3166247903554, 3.4641016151377544, 3.6055512754639891},
    {1, 1.7320508075688772, 2, 2.6457513110645907, 3, 3.4641016151377544, 3.6055512754639891, 4, 4.3588989435406740, 4.5825756949558398, 5, 5.1961524227066320},
    {1, 1.6180339887498949, 2, 2.6180339887498949, 3.2360679774997898, 3.6180339887498949, 4.2360679774997898, 4.6180339887498949, 5.2360679774997898, 5.8541019662496847, 6.2360679774997898, 6.8541019662496847},
    {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}};
// dsp doc 2.5: Spread 'Interval', semitones by zones of u = 1 - Focus (under 0.2, 0.2, 0.4, 0.6, 0.8 and up)
constexpr double kIvL[5] = {0, 12, 12, 12, 24}, kIvB[5] = {0, 0, 7, 19, 19};
inline std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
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
        // acts in another mode, with another knob up, or from its step on. Texts (setText): mode, iso, lsync, lnote, config,
        // fshape, bpol, text, tstep, tsync, abdir, absync, abnote, enote, w1sync, w1shape, w1to, w2sync, w2shape, w2to, mto.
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
            // ---- Amplifiers (dsp doc 2): Config (text 'Omicron' or 'Delta') and Selected
            {"asel", "Selected", "", 1, 3, 1, false},
            {"a1", "Bend level", "dB", -90, 0, 0}, {"a1amt", "Mass", "%", 0, 100, 0}, {"lens", "Lens", "%", 0, 100, 50, false},
            {"folds", "Folds", "", 0, 8, 0},
            {"a2", "Lattice level", "dB", -90, 0, -90}, {"a2amt", "Strike", "%", 0, 100, 50, false}, {"lshape", "Shape", "%", 0, 100, 0, false},
            {"lsize", "Size", "", 0.25, 8, 1, false}, {"lfix", "Fixed", "", 0, 1, 0, false}, {"lring", "Ring", "ms", 10, 8000, 400, false},
            {"a3", "Beam level", "dB", -90, 0, -90}, {"a3amt", "Feedback", "%", 0, 99, 60, false}, {"bsweep", "Sweep", "oct", -5, 5, 2, false},
            {"btime", "Time", "ms", 5, 2000, 80, false},
            {"focus", "Focus", "%", 0, 100, 100, false},
            {"e1x", "Emitter 1 x", "", -100, 100, 0, false}, {"e1y", "Emitter 1 y", "", -100, 100, 0},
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
            // ---- Field (R3); Space's default is 0 (AS1 run 3)
            {"space", "Space", "%", 0, 100, 0, false}, {"shim", "Shimmer", "%", 0, 100, 0, false}, {"echo", "Echo", "%", 0, 100, 0, false},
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
        else if (key == "config") { omicron_ = as3::lower(v) == "omicron"; targets(); }
        else if (key == "fshape") { const std::string l = as3::lower(v); spread_ = l == "interval" ? 1 : l == "time" ? 2 : 0; }
        else if (key == "bpol") odd_ = as3::lower(v) == "odd";
        // the other texts are read from their step on
    }
    // a switch the page may send as a number
    void setExtra(const std::string& key, double v) override {
        if (key == "mode" && v >= 0 && v < 6) mode_ = (int)v;
        else if (key == "lsync") lsync_ = v >= 0.5;
        else if (key == "config") { omicron_ = v < 0.5; targets(); }   // 0 Omicron, 1 Delta (the menu's order)
        else if (key == "fshape" && v >= 0 && v < 3) spread_ = (int)v;
        else if (key == "bpol") odd_ = v < 0.5;   // 0 Odd, 1 All
    }

    // ---- for the checks (native/instruments/tests/acen_check.cpp)
    static void patternFor(uint32_t seed, uint32_t key, uint32_t n, double u[4]) { as3::pattern(seed, key, n, u); }
    long cyclesFired() const { return fired_; }
    long cyclesAll() const { return cycles_; }
    int voicesOn() const { int k = 0; for (const V& v : v_) if (v.on) k++; return k; }
    long readerSamples() const { return rdN_; }   // reader output samples computed (how many readers ran)

protected:
    void reset() override {
        for (V& v : v_) v.on = false;
        for (as3::Sm* s : smooth()) s->init(10, sr_);
        frame_ = 0; age_ = 0; held_ = 0; fired_ = cycles_ = 0; rdN_ = 0;
        dcR_ = std::exp(-as3::kTau * 12 / sr_);
        kLp_ = 1 - std::exp(-as3::kTau * 1000 / sr_); cB_ = 1 - std::exp(-1 / (0.002 * sr_));
        // the comb's delay lines (one per slot: up to sr / 16 samples) and the Focus Time delays (up to 90 ms), sized here
        bSize_ = 1; while (bSize_ < (int)(sr_ / 16) + 8) bSize_ <<= 1;
        beamBuf_.assign((size_t)bSize_ * as3::kSlots, 0.f);
        for (int i = 0; i < as3::kSlots; i++) { v_[i].bm.buf = beamBuf_.data() + (size_t)i * bSize_; v_[i].bm.dirty = false; }
        dSize_ = 1; while (dSize_ < (int)(0.095 * sr_) + 8) dSize_ <<= 1;
        dl_[0].assign(dSize_, 0.0); dl_[1].assign(dSize_, 0.0); dw_ = 0;
        for (double& x : lp_) x = 0;
        {   // the side's two-pole Butterworth high pass at 150 Hz (dsp doc 2.6)
            const double w0 = as3::kTau * 150 / sr_, cs = std::cos(w0), al = std::sin(w0) / (2 * 0.7071067811865476), a0 = 1 + al;
            hb0_ = (1 + cs) / 2 / a0; hb1_ = -(1 + cs) / a0; hb2_ = hb0_; ha1_ = -2 * cs / a0; ha2_ = (1 - al) / a0;
            hx1_ = hx2_ = hy1_ = hy2_ = 0;
        }
        settle();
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
        for (V& v : v_) if (v.on && !v.fade && !v.tail) live++;
        while (live >= poly) {   // too many: the oldest fades in 3 ms
            V* old = nullptr;
            for (V& v : v_) if (v.on && !v.fade && !v.tail && (!old || v.born < old->born)) old = &v;
            if (!old) break;
            old->fade = old->fadeN = std::max(1, (int)(.003 * sr_)); live--;
        }
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (!slot) for (V& v : v_) if (v.tail && !v.fade && (!slot || v.born < slot->born)) slot = &v;   // a ringing tail gives way first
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
        Fr F; F.h = as3::hbTaps().h;
        for (int j = 0; j < n; j++) {
            F.pm = pitchMod(sr_);
            F.tune = sTune_.tick(); F.chg = sCharge_.tick(); F.ktr = sTrack_.tick(); F.e115 = sE115_.tick();
            F.gSub = sSub_.tick(); F.g[0] = sA1_.tick(); F.g[1] = sA2_.tick(); F.g[2] = sA3_.tick();
            const double fbk = sFb_.tick(); F.fb = odd_ ? -fbk : fbk; F.fbN = std::sqrt(std::max(0.0, 1 - fbk * fbk));
            const double gLvl = sLevel_.tick(), u = 1 - sFocus_.tick();
            // Focus (dsp doc 2.5): Bend never moves; Lattice's and Beam's readers move by Spread
            F.rL = F.rB = 1;
            if (u > 0 && spread_ == 0) { const double ct = 35 * u * std::sqrt(u); F.rL = std::exp2(-ct / 1200); F.rB = std::exp2(ct / 1200); }
            else if (u > 0 && spread_ == 1) { const int z = std::min(4, (int)(u * 5)); F.rL = std::exp2(as3::kIvL[z] / 12); F.rB = std::exp2(as3::kIvB[z] / 12); }
            rL_ = F.rL; rB_ = F.rB;
            double s[4] = {0, 0, 0, 0};   // Bend, Lattice, Beam, the Sub
            for (V& v : v_) if (v.on) voice(v, F, s);
            // Focus Time: Lattice later by 45 u^2 ms, Beam by 90 u^2 ms (the lines are always written)
            dl_[0][dw_] = s[1]; dl_[1][dw_] = s[2];
            if (spread_ == 2 && u > 0) { s[1] = dRead(0, 0.045 * u * u * sr_); s[2] = dRead(1, 0.090 * u * u * sr_); }
            dw_ = (dw_ + 1) & (dSize_ - 1);
            // the Emitters (dsp doc 2.6): tilt and pan per amplifier, the Sub in the centre
            double oL = s[3], oR = s[3];
            for (int a = 0; a < 3; a++) {
                double x = s[a];
                const double lo = lp_[a] += kLp_ * (x - lp_[a]);
                const double ty = sTy_[a].tick();
                if (ty != 0) {
                    if (ty != tyC_[a]) { tyC_[a] = ty; const double g0 = std::pow(10.0, -3 * std::fabs(ty) / 20); tyL_[a] = g0 * std::pow(10.0, -9 * ty / 20); tyH_[a] = g0 * std::pow(10.0, 9 * ty / 20); }
                    x = tyL_[a] * lo + tyH_[a] * (x - lo);
                }
                const double pn = as3::clampd(sPan_[a].tick(), -1, 1);
                if (pn == 0) { oL += x; oR += x; }
                else {
                    if (pn != pnC_[a]) { pnC_[a] = pn; pnL_[a] = std::sqrt(2.0) * std::cos((pn + 1) * as3::kPi / 4); pnR_[a] = std::sqrt(2.0) * std::sin((pn + 1) * as3::kPi / 4); }
                    oL += pnL_[a] * x; oR += pnR_[a] * x;
                }
            }
            // Belly first, always on: the side under 150 Hz is removed (one biquad for the instrument)
            const double mid = 0.5 * (oL + oR), side = 0.5 * (oL - oR);
            double sh = 0;
            if (side != 0 || hy1_ != 0 || hy2_ != 0 || hx1_ != 0 || hx2_ != 0) {
                sh = hb0_ * side + hb1_ * hx1_ + hb2_ * hx2_ - ha1_ * hy1_ - ha2_ * hy2_;
                hx2_ = hx1_; hx1_ = side; hy2_ = hy1_; hy1_ = sh;
            }
            double yl = (mid + sh) * gLvl, yr = (mid - sh) * gLvl;
            if (!std::isfinite(yl) || !std::isfinite(yr)) { yl = yr = 0; panic(); }
            L[j] = (float)yl; R[j] = (float)yr;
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
    // one reader of the reactor at 2 x the rate (dsp doc 1.3 and 2.1): its own cycle clock, pattern counter, stored emission,
    // Element 115 halfband and DC blocker
    struct Rd {
        double tpos = 0, T = 1;   // the current cycle's start (inner samples, a fraction) and length
        uint32_t n = 0; bool fired = true, stale = false;
        double jit = 0, amp = 1, cmul = 1, half = 1, FUS = 0, decMul = 1, dec = 1, te = .1, ts = .1;
        int k = 1, slot = -1; bool decOn = false; double theta = 0;
        const float* fa = nullptr; const float* fb = nullptr; double fm = 0;   // the isotope's two frames at the chosen mip level
        float yprev[as3::kG + 1], ycur[as3::kG + 1]; int gNext = 0; double lastPhi = 0, lastY = 0;
        // Bend's warp (dsp doc 2.2), set per cycle: w(phi) = a phi + b wd (atan((phi - x0) / wd) + atan(x0 / wd))
        bool warp = false; double wa = 1, wb = 0, wwd = 1, wx0 = .5, wat0 = 0, pwPrev = 0, fr2 = .01, ff2 = .01, folds = 0;
        as3::Hb hb; double dcx = 0, dcy = 0, out = 0;
        void clear() {
            n = 0; slot = -1; decOn = false; theta = 0; fired = true; stale = false;
            std::memset(yprev, 0, sizeof yprev); std::memset(ycur, 0, sizeof ycur); gNext = 0; lastPhi = 0; lastY = 0;
            warp = false; pwPrev = 0; folds = 0; hb.reset(); dcx = dcy = out = 0;
        }
    };
    struct Lat {   // the crystal: 12 two-pole resonators (dsp doc 2.3)
        double b[12], c1[12], c2[12], y1[12], y2[12], x1 = 0, x2 = 0, fe = 1, feMul = 1, base = -1;
        int gen = -1, cnt = 0; bool used = false;
        void clear() { std::memset(y1, 0, sizeof y1); std::memset(y2, 0, sizeof y2); x1 = x2 = 0; used = false; }
    };
    struct Bm {    // the comb (dsp doc 2.4)
        float* buf = nullptr; int w = 0; double bsw = 1, bswMul = 1, lf = 0; bool dirty = false, lfOn = false;   // lf: log2 of the comb's pitch, glided (2 ms)
    };
    struct V {
        bool on = false, held = false, rel = false, pulse = false, shot = false, drift = false, tail = false;
        int key = 0, fade = 0, fadeN = 1; uint32_t born = 0; double vel = 0;
        double semi = 0, tgt = 0, cGl = 1, fPrev = 0;   // the pitch (semitones), glide's coefficient, the last sample's pitch (Hz)
        long ii = 0;   // inner samples since the note start (the readers' shared clock; not restarted by legato)
        double sw = 1, swMul = 1;   // the Charge sweep: e^(-3 t / Sweep time)
        Rd rd[3]; int src[3] = {0, 0, 0};   // Bend's, Lattice's and Beam's readers; src: the reader whose numbers it uses
        Lat lat; Bm bm;
        double sp = 0;   // the Sub's phase (cycles)
        Env env; long nOut = 0, lenN = 0, upN = 1, dnN = 1;   // Pulse: exactly Length, 0.5 ms up, 4 ms down
        long tailN = 0; double tailMax = 0;   // the ring-out after the envelope (crystal and comb)
        double drPh = 0, drA = 0, drB = 0; uint32_t drJ = 0; int drKey = 0;   // Hover's Drift walk
    };
    struct Fr {    // the numbers of one output sample, shared by the voices
        const double* h = nullptr;
        double pm = 1, tune = 0, chg = 1, ktr = 1, e115 = 0, gSub = 0, g[3] = {0, 0, 0}, fb = 0, fbN = 1, rL = 1, rB = 1;
    };

    std::vector<as3::Sm*> smooth() {
        return {&sTune_, &sCharge_, &sTrack_, &sE115_, &sSub_, &sA1_, &sA2_, &sA3_, &sFb_, &sFocus_, &sLevel_,
                &sTy_[0], &sTy_[1], &sTy_[2], &sPan_[0], &sPan_[1], &sPan_[2]};
    }
    // the numbers the audio thread reads, copied here when a knob moves (no map lookups per sample)
    struct K {
        double cenv = 3, drift = .2, stab = 1, fiss = 1, half = 1, fus = 0, ipos = 0, subOct = .5, subiso = 0, ctime = 50, ar = .15; uint32_t seed = 115;
        double mass = 0, lens = .5, folds = 0;
        double lsize = 1, lring = .4, tau = .06, invN = 0; bool lfix = false, endless = false; double lr[12], lrT[12], lrG[12];
        double bsweep = 2, btime = .08;
    } k_;
    void targets() {
        k_.cenv = p("cenv"); k_.drift = p("drift") / 100; k_.stab = as3::clampd(p("stab") / 100, 0, 1); k_.fiss = p("fiss");
        k_.half = as3::clampd(p("half") / 100, 0.02, 1); k_.fus = as3::clampd(p("fus") / 100, 0, 1); k_.ipos = as3::clampd(p("ipos") / 100, 0, 1);
        k_.subOct = std::exp2((double)std::lround(p("suboct"))); k_.subiso = p("subiso"); k_.ctime = p("ctime"); k_.ar = p("ar");
        k_.seed = (uint32_t)std::lround(p("seed"));
        // Bend
        k_.mass = as3::clampd(p("a1amt") / 100, 0, 1); k_.lens = as3::clampd(p("lens") / 100, 0, 1); k_.folds = as3::clampd(p("folds"), 0, 8);
        warpKey_ = k_.mass > 0 || k_.folds > 0;
        // Lattice: the ratios of this Shape (a log slide between two neighbours), Ring, Strike's feed time
        {
            const double sh = as3::clampd(p("lshape") / 100, 0, 1) * 3; const int si = std::min(2, (int)sh); const double t = sh - si;
            for (int k = 0; k < 12; k++) {
                const double r = std::exp((1 - t) * std::log(as3::kLat[si][k]) + t * std::log(as3::kLat[si + 1][k]));
                k_.lr[k] = r; k_.lrT[k] = std::pow(r, -0.8); k_.lrG[k] = 1 / std::sqrt(r);
            }
            k_.lsize = as3::clampd(p("lsize"), 0.25, 8); k_.lfix = p("lfix") >= 0.5; k_.lring = as3::clampd(p("lring"), 10, 8000) * 0.001;
            const double st = as3::clampd(p("a2amt") / 100, 0, 1);
            k_.endless = st >= 0.98; k_.tau = 0.002 * std::pow(1000.0, st); k_.invN = k_.endless ? 0 : 1 / (k_.tau * sr_);
            gen_++;
        }
        k_.bsweep = p("bsweep"); k_.btime = std::max(0.005, p("btime") * 0.001);
        sTune_.t = p("tune") + p("fine") / 100;
        sCharge_.t = p("charge"); sTrack_.t = p("ctrack") / 100; sE115_.t = p("e115") / 100;
        sSub_.t = p("sub") <= -89.9 ? 0 : dsp::dbToGain(p("sub"));
        // Delta: all three by their levels; Omicron: only the selected one sounds (the others are not computed)
        const int sel = (int)as3::clampd((double)std::lround(p("asel")), 1, 3);
        as3::Sm* g[3] = {&sA1_, &sA2_, &sA3_}; const char* gk[3] = {"a1", "a2", "a3"};
        for (int a = 0; a < 3; a++) g[a]->t = (omicron_ && sel != a + 1) || p(gk[a]) <= -89.9 ? 0 : dsp::dbToGain(p(gk[a]));
        sFb_.t = as3::clampd(p("a3amt") / 100, 0, 0.99);
        sFocus_.t = as3::clampd(p("focus") / 100, 0, 1);
        const bool belly = p("belly") >= 0.5; const double u = 1 - sFocus_.t;
        const char* ex[3] = {"e1x", "e2x", "e3x"}; const char* ey[3] = {"e1y", "e2y", "e3y"}; const double fan[3] = {0, -0.7 * u, 0.7 * u};
        for (int a = 0; a < 3; a++) { sTy_[a].t = as3::clampd(p(ey[a]) / 100, -1, 1); sPan_[a].t = belly ? 0 : as3::clampd(p(ex[a]) / 100 + fan[a], -1, 1); }
        sLevel_.t = 0.5 * dsp::dbToGain(p("level"));   // 6 dB of headroom: the DC blocker and the halfband lift an asymmetric emission's peak
    }
    void removeHeld(int pitch) {
        int w = 0;
        for (int i = 0; i < held_; i++) if (heldK_[i] != pitch) heldK_[w++] = heldK_[i];
        held_ = w;
    }
    void panic() {
        for (V& v : v_) { v.on = false; v.lat.clear(); if (v.bm.dirty) { std::memset(v.bm.buf, 0, sizeof(float) * bSize_); v.bm.dirty = false; } }
        for (auto& d : dl_) std::fill(d.begin(), d.end(), 0.0);
        for (double& x : lp_) x = 0;
        hx1_ = hx2_ = hy1_ = hy2_ = 0;
    }
    void release(V& v) {
        if (v.rel) return;
        v.rel = true;
        v.env.release(std::max(1L, (long)std::lround(std::max(0.002, k_.ar) * sr_)));
    }
    double dRead(int i, double d) const {
        d = as3::clampd(d, 0, dSize_ - 4); const int di = (int)d; const double fr = d - di;
        const double a = dl_[i][(dw_ - di) & (dSize_ - 1)], b = dl_[i][(dw_ - di - 1) & (dSize_ - 1)];
        return a + fr * (b - a);
    }

    void start(V& v, int pitch, double vel) {
        const bool pulse = mode_ == as3::Pulse;
        const bool lock = pulse || p("plock") >= 0.5;
        v.on = true; v.held = true; v.rel = false; v.tail = false; v.fade = 0; v.fadeN = 1; v.tailN = 0; v.tailMax = 0;
        v.key = pitch; v.born = ++age_; v.vel = as3::clampd(vel, 0, 1);
        v.pulse = pulse; v.shot = !pulse && p("shot") >= 0.5; v.drift = mode_ == as3::Hover;
        v.tgt = v.semi = pitch;
        const double g = p("glide");
        v.cGl = g > 0 ? 1 - std::exp(-1.0 / (g / 3 * 0.001 * sr_)) : 1;   // dsp doc 1.9: a one pole on the pitch, time constant Glide / 3
        v.ii = 0;
        v.sw = 1; v.swMul = std::exp(-3.0 / (std::max(5.0, k_.ctime) * 0.001 * 2 * sr_));
        const double f0 = freqOf(v, 1, sTune_.v);
        v.fPrev = f0;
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
        // the readers: every state at zero (Phase lock); with Phase lock off the phase keeps running with the instrument's clock.
        // Lattice's and Beam's readers use Bend's numbers while they are the same (one reader for a plain patch)
        v.src[0] = 0;
        v.src[1] = (rL_ == 1 && !warpKey_) ? 0 : 1;
        v.src[2] = (rB_ == 1 && !warpKey_) ? 0 : (v.src[1] == 1 && rB_ == rL_) ? 1 : 2;
        const double ratio[3] = {1, rL_, rB_};
        for (int i = 0; i < 3; i++) {
            Rd& r = v.rd[i]; r.clear();
            if (v.src[i] != i) continue;
            const double f = std::min(f0 * ratio[i], 0.45 * sr_);
            r.tpos = lock ? 0 : -std::fmod((double)frame_ * f / sr_, 1.0) * 2 * sr_ / f;
            startCycle(v, r, f, sCharge_.v, sTrack_.v, 0, v.sw, i == 0);
        }
        v.sp = lock ? 0 : std::fmod((double)frame_ * f0 * k_.subOct / sr_, 1.0);
        // the crystal and the comb start empty
        v.lat.clear(); v.lat.fe = 1; v.lat.feMul = k_.endless ? 1 : std::exp(-1 / (k_.tau * sr_)); v.lat.gen = -1; v.lat.cnt = 0;
        if (v.bm.dirty) { std::memset(v.bm.buf, 0, sizeof(float) * bSize_); v.bm.dirty = false; }
        v.bm.w = 0; v.bm.bsw = 1; v.bm.bswMul = std::exp(-3 / (k_.btime * sr_)); v.bm.lfOn = false;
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

    // the start of a cycle (dsp doc 1.3, 1.5, 2.2): pitch, pattern, Fission, Half-life, Fusion, Bend's warp and folds, the
    // mip level, the frames
    void startCycle(V& v, Rd& r, double f0, double chg, double ktr, double lev, double sw, bool bend) {
        const double sr2 = 2 * sr_;
        r.T = sr2 / f0;
        const double s = k_.stab;
        if (s < 1) {
            double u[4]; as3::pattern(k_.seed, (uint32_t)v.key, r.n, u);
            r.fired = u[0] < s * s + 0.02 * (1 - s);
            r.jit = 0.30 * (1 - s) * u[1]; r.amp = 1 - 0.60 * (1 - s) * u[2]; r.cmul = std::exp2(0.5 * (1 - s) * (u[3] - 0.5));
        } else { r.fired = true; r.jit = 0; r.amp = 1; r.cmul = 1; }
        r.n++; cycles_++; if (r.fired) fired_++;
        r.k = (int)as3::clampd((double)std::lround(k_.fiss), 1, 8);
        const double e = as3::clampd(sE115_.v, 0, 1.5), crit = as3::clampd((e - 1) / 0.5, 0, 1);
        r.half = k_.half * (1 + 3 * crit * lev);
        double fus = k_.fus;
        fus += (1 - fus) * 0.6 * std::sqrt(crit) * lev;
        r.FUS = std::pow(fus, 1.5);
        r.decMul = std::exp2(-1.0 / (r.T * r.half)); r.decOn = false;
        r.te = std::max(0.10, 4 * f0 / 44100); r.ts = std::max(0.10, 4 * f0 * r.k / 44100);
        r.slot = -1; r.pwPrev = 0;
        // the largest Charge in this cycle (the sweep is monotonic: its start or its end) picks the mip level
        const double c0 = chargeNow(v, f0, chg, ktr, sw) * r.cmul, c1 = chargeNow(v, f0, chg, ktr, sw * std::pow(v.swMul, r.T)) * r.cmul;
        const double cmax = std::max(0.25, std::min(std::max(c0, c1), std::max(1.0, 0.18 * sr_ / f0)));
        double speed = 1; r.warp = false; r.folds = 0;
        if (bend) {
            const double m = k_.mass;
            if (m > 0) {   // dsp doc 2.2: the pull, its peak speed held so f0 x Charge x speed <= 0.18 x the rate
                const double a = 1 - 0.90 * m, x0 = 0.05 + 0.90 * k_.lens, lim = 0.18 * sr_ / (cmax * f0);
                double wd = 0.25 * (1 - m) * (1 - m) + 0.01;
                auto Af = [&](double w) { return std::atan((1 - x0) / w) + std::atan(x0 / w); };
                if (lim > a) for (int it = 0; it < 3; it++) { const double A = Af(wd); if (a + (1 - a) / (wd * A) > lim) wd = std::max(wd, (1 - a) / ((lim - a) * A)); }
                const double A = Af(wd);
                r.warp = true; r.wa = a; r.wx0 = x0; r.wwd = wd; r.wb = (1 - a) / (wd * A); r.wat0 = std::atan(x0 / wd);
                speed = a + r.wb;
                r.fr2 = std::max(1e-6, 2 * f0 / 44100); r.ff2 = std::max(1e-6, 4 * f0 / 44100);
            }
            if (k_.folds > 0) r.folds = as3::clampd(k_.folds, 0, std::max(0.0, (0.25 * sr_ / (cmax * f0 * speed) - 1) / 1.5));
        }
        const int m = (int)std::floor(std::log2(0.5 * sr_ / (cmax * f0 * speed * (1 + 1.5 * r.folds))));
        const int lvl = (int)as3::clampd(8 - m, 0, wtt::NL - 1);
        const double pos = k_.ipos * (wtt::WTF - 1);
        const int fi = std::min((int)pos, wtt::WTF - 2);
        r.fm = pos - fi; r.fa = tab_->at(fi, lvl) + 1; r.fb = tab_->at(fi + 1, lvl) + 1;
    }
    // the end of a cycle: the stored emission (257 points, a 3-point average); a skipped cycle halves it
    void endCycle(Rd& r) {
        if (r.fired) {
            for (int g = r.gNext; g <= as3::kG; g++) {   // the rest of the cycle falls to the window's zero at phi = 1
                const double x = (double)g / as3::kG, d = 1 - r.lastPhi;
                r.ycur[g] = (float)(d > 1e-12 ? r.lastY * (1 - x) / d : 0);
            }
            r.yprev[0] = (2 * r.ycur[0] + r.ycur[1]) / 3;
            for (int g = 1; g < as3::kG; g++) r.yprev[g] = (r.ycur[g - 1] + r.ycur[g] + r.ycur[g + 1]) / 3;
            r.yprev[as3::kG] = (r.ycur[as3::kG - 1] + 2 * r.ycur[as3::kG]) / 3;
        } else for (float& y : r.yprev) y *= 0.5f;
        r.gNext = 0; r.lastPhi = 0; r.lastY = 0;
    }

    // one inner sample of a reader. iiNow: the inner sample; iiBase: this output sample's first inner sample; f, fp: the
    // reader's pitch now and one output sample ago; cb: Charge now before the cycle's factor; cMaxF: Charge's ceiling
    double rdInner(V& v, Rd& r, double iiNow, double iiBase, double f, double fp, double cb, double cMaxF, double chg, double ktr,
                   double lev, double sw, bool bend) {
        double phi = (iiNow - r.tpos) / r.T;
        if (phi >= 1) {   // the next cycle starts at its exact (fractional) place, with the pitch read there (dsp doc 2.1)
            endCycle(r);
            r.tpos += r.T;
            const double x = (r.tpos - iiBase) * 0.5;   // in output samples from this one (-1..0: since the last one)
            const double fc = x >= 0 ? f : fp + (f - fp) * (1 + std::max(-1.0, x));
            startCycle(v, r, fc, chg, ktr, lev, sw, bend);
            phi = (iiNow - r.tpos) / r.T;
            if (phi >= 1 || phi < 0) { r.tpos = iiNow; phi = 0; }   // (cannot happen: a cycle is longer than a sample)
        }
        const double c = as3::clampd(cb * r.cmul, 0.25, cMaxF);
        const double pw = r.warp ? r.wa * phi + r.wb * r.wwd * (std::atan((phi - r.wx0) / r.wwd) + r.wat0) : phi;
        double y = 0;
        const double phe = pw - r.jit;
        if (r.fired && phe >= 0) {
            const int k = r.k;
            int j = (int)(phe * k); if (j > k - 1) j = k - 1;
            const double phl = phe - (double)j / k;
            if (j != r.slot) { r.slot = j; r.theta = c * phl; } else r.theta += r.warp ? c * (pw - r.pwPrev) : c / r.T;
            double th = r.theta;
            if (r.FUS > 0) {   // dsp doc 1.4: the stored last emission pushes the read phase
                const double q = pw * as3::kG; const int qi = std::min((int)q, as3::kG - 1);
                th += r.FUS * (r.yprev[qi] + (q - qi) * (r.yprev[qi + 1] - r.yprev[qi]));
            }
            if (r.warp) r.dec = std::exp2(-phe / r.half);
            else if (!r.decOn) { r.dec = std::exp2(-phe / r.half); r.decOn = true; } else r.dec *= r.decMul;
            double w = r.amp * r.dec;
            if (pw > 1 - r.te) w *= 0.5 + 0.5 * std::cos(as3::kPi * (pw - (1 - r.te)) / r.te);
            if (k > 1) { const double x = phl * k; if (x > 1 - r.ts) w *= 0.5 + 0.5 * std::cos(as3::kPi * (x - (1 - r.ts)) / r.ts); }
            const double riseW = std::max(std::min(0.25 / c, 0.10 / k), 2 * f / 44100);
            if (phl < riseW) w *= 0.5 - 0.5 * std::cos(as3::kPi * phl / riseW);
            if (r.warp) {   // two more fades on the unwarped phase (dsp doc 2.2)
                if (phi < r.fr2) w *= 0.5 - 0.5 * std::cos(as3::kPi * phi / r.fr2);
                if (phi > 1 - r.ff2) w *= 0.5 + 0.5 * std::cos(as3::kPi * (phi - (1 - r.ff2)) / r.ff2);
            }
            const double t = (th - std::floor(th)) * wtt::NP; int ti = (int)t; if (ti >= wtt::NP) ti = wtt::NP - 1;
            const double fr = t - ti;
            const double a = r.fa[ti] + fr * (r.fa[ti + 1] - r.fa[ti]);
            const double b = r.fb[ti] + fr * (r.fb[ti + 1] - r.fb[ti]);
            y = w * (a + r.fm * (b - a));
        }
        r.pwPrev = pw;
        // the stored emission's points this sample passed (linear between the last sample and this one), before the folds
        if (r.fired) {
            while (r.gNext <= as3::kG && (double)r.gNext / as3::kG <= pw) {
                const double x = (double)r.gNext / as3::kG, d = pw - r.lastPhi;
                r.ycur[r.gNext] = (float)(d > 1e-12 ? r.lastY + (y - r.lastY) * (x - r.lastPhi) / d : y);
                r.gNext++;
            }
            r.lastPhi = pw; r.lastY = y;
        }
        if (r.folds > 0) { const double F = r.folds; y += std::min(F, 1.0) * (std::sin(0.5 * as3::kPi * (1 + F) * y) - y); }
        return y;
    }
    // one output sample of a reader: two inner samples, Element 115, the halfband down, the DC blocker
    void rdRun(V& v, Rd& r, double ratio, double f0, double lev, double g, double gn, const Fr& F, bool bend) {
        const double f = std::min(f0 * ratio, 0.45 * sr_), fp = std::min(v.fPrev * ratio, 0.45 * sr_);
        if (r.stale) {   // it was not needed for a while: it starts a new cycle now (the emission starts at zero)
            r.clear(); r.tpos = (double)v.ii;
            startCycle(v, r, f, F.chg, F.ktr, lev, v.sw, bend);
        }
        const double cMaxF = std::max(1.0, 0.18 * sr_ / f);
        const double cb = chargeNow(v, f, F.chg, F.ktr, v.sw);   // Charge now, once a sample (the sweep moves little in half a sample)
        const double iiBase = (double)v.ii;
        double sw = v.sw;
        for (int s = 0; s < 2; s++) {
            const double y = rdInner(v, r, iiBase + s, iiBase, f, fp, cb, cMaxF, F.chg, F.ktr, lev, sw, bend);
            sw *= v.swMul;
            r.hb.push(as3::tanhC(g * y) * gn);
        }
        const double x = r.hb.out(F.h);
        const double dc = x - r.dcx + dcR_ * r.dcy; r.dcx = x; r.dcy = dc;   // the DC blocker at 12 Hz
        r.out = dc;
        rdN_++;
    }
    // a reader that used another one's numbers goes its own way from here: it takes that reader's state
    void split(V& v, int i, int from) { v.rd[i] = v.rd[from]; v.rd[i].warp = false; v.rd[i].folds = 0; v.src[i] = i; }

    // the crystal's coefficients (dsp doc 2.3) for this base frequency
    void latCoefs(Lat& L, double base) {
        const double invN = k_.invN;
        for (int k = 0; k < 12; k++) {
            const double f = base * k_.lr[k];
            if (f >= 0.45 * sr_ || f < 16) { L.b[k] = L.c1[k] = L.c2[k] = 0; L.y1[k] = L.y2[k] = 0; continue; }
            const double T60 = k_.lring * k_.lrT[k], rho = std::exp(-6.908 / (T60 * sr_));
            L.b[k] = k_.lrG[k] * std::max(1 - rho, invN);
            L.c1[k] = 2 * rho * std::cos(as3::kTau * f / sr_); L.c2[k] = -rho * rho;
        }
        L.base = base; L.gen = gen_;
    }

    // one output sample of a voice: adds Bend, Lattice, Beam and the Sub into o[0..3]
    void voice(V& v, const Fr& F, double o[4]) {
        // the amp: Pulse's window (exactly Length), the envelope, or the ring-out (a = 0)
        double a, gate = 1;
        if (v.pulse) {
            const long i = v.nOut;
            if (i >= v.lenN) { v.on = false; return; }
            a = i < v.upN ? 0.5 - 0.5 * std::cos(as3::kPi * (i + 0.5) / v.upN)
              : i >= v.lenN - v.dnN ? (gate = 0.5 - 0.5 * std::cos(as3::kPi * (v.lenN - i - 0.5) / v.dnN)) : 1;
        } else if (v.tail) a = 0;
        else {
            a = v.env.tick();
            if (v.env.st == Env::Done) {
                if (F.g[1] > 0 || F.g[2] > 0) { v.tail = true; v.tailN = 0; v.tailMax = 0; a = 0; }   // the crystal and the comb ring out
                else { v.on = false; return; }
            }
            if (v.shot && !v.rel && v.env.st == Env::Sus) release(v);
        }
        v.nOut++;
        if (v.cGl < 1) { v.semi += (v.tgt - v.semi) * v.cGl; if (std::fabs(v.tgt - v.semi) < 1e-9) v.semi = v.tgt; } else v.semi = v.tgt;
        const double f0 = freqOf(v, F.pm, F.tune);
        const double lev = v.vel * a;
        double xr[3] = {0, 0, 0};
        if (!v.tail) {
            // Element 115's drive (dsp doc 1.7): 24 e^2 dB, +6 crit x the note's level
            const double e = as3::clampd(F.e115, 0, 1.5), crit = as3::clampd((e - 1) / 0.5, 0, 1);
            const double g = std::pow(10.0, (24 * std::min(e, 1.0) * std::min(e, 1.0) + 6 * crit * lev) / 20), gn = 1 / as3::tanhC(g);
            if (v.drift) {   // Hover's Drift walk: 0.8 steps a second, joined by half cosines
                v.drPh += 0.8 / sr_;
                if (v.drPh >= 1) { v.drPh -= 1; v.drJ++; v.drA = v.drB; v.drB = drTarget(v, v.drJ + 1); }
            }
            // which readers run: a reader that uses another's numbers splits off when they stop being the same
            if (v.src[1] == 0 && !(F.rL == 1 && !warpKey_)) split(v, 1, 0);
            if (v.src[2] == 0 && !(F.rB == 1 && !warpKey_)) split(v, 2, 0);
            else if (v.src[2] == 1 && F.rB != F.rL) split(v, 2, 1);
            bool comp[3] = {false, false, false};
            for (int i = 0; i < 3; i++) if (F.g[i] > 0) comp[v.src[i]] = true;
            const double ratio[3] = {1, F.rL, F.rB};
            for (int i = 0; i < 3; i++) {
                if (comp[i]) rdRun(v, v.rd[i], ratio[i], f0, lev, g, gn, F, i == 0);
                else if (v.src[i] == i) v.rd[i].stale = true;
            }
            for (int i = 0; i < 3; i++) xr[i] = v.rd[v.src[i]].out;
            v.ii += 2;
            v.sw *= v.swMul * v.swMul;
        }
        v.fPrev = f0;
        const double amp = a * v.vel;
        double oB = xr[0] * F.g[0] * amp, oL = 0, oM = 0, sub = 0;
        // the Lattice (dsp doc 2.3): fed by its reader x e^(-t / tau) for Strike's time
        {
            Lat& L = v.lat;
            const double x = xr[1] * amp * L.fe;
            L.fe *= L.feMul;
            if (F.g[1] > 0) {
                const double base = (k_.lfix ? 261.626 : f0 * F.rL) * k_.lsize;
                if (L.gen != gen_ || (--L.cnt <= 0 && std::fabs(base - L.base) > 1e-6 * L.base)) latCoefs(L, base);
                if (L.cnt <= 0) L.cnt = 32;
                const double dx = x - L.x2; L.x2 = L.x1; L.x1 = x;
                double s = 0;
                for (int k = 0; k < 12; k++) { const double y = L.b[k] * dx + L.c1[k] * L.y1[k] + L.c2[k] * L.y2[k]; L.y2[k] = L.y1[k]; L.y1[k] = y; s += y; }
                oL = s * F.g[1] * gate; L.used = true;
            } else if (L.used) L.clear();
        }
        // the Beam (dsp doc 2.4): a comb with a moving delay, a 4-point Lagrange read
        {
            Bm& B = v.bm;
            if (F.g[2] > 0) {
                // the comb's pitch glides over 2 ms: a legato jump moves what rings in it without a step
                const double lt = std::log2(as3::clampd(f0 * F.rB * std::exp2(k_.bsweep * B.bsw), 16, sr_ / 8));
                if (!B.lfOn) { B.lf = lt; B.lfOn = true; } else B.lf += (lt - B.lf) * cB_;
                double D = (F.fb < 0 ? 0.5 : 1.0) * sr_ / std::exp2(B.lf);
                D = as3::clampd(D, 4, bSize_ - 4);
                const int k = (int)D; const double d = D - k; const int M = bSize_ - 1;
                const double ym1 = B.buf[(B.w - (k - 1)) & M], y0 = B.buf[(B.w - k) & M], y1 = B.buf[(B.w - k - 1) & M], y2 = B.buf[(B.w - k - 2) & M];
                const double yd = -d * (d - 1) * (d - 2) / 6 * ym1 + (d + 1) * (d - 1) * (d - 2) / 2 * y0 - (d + 1) * d * (d - 2) / 2 * y1 + (d + 1) * d * (d - 1) / 6 * y2;
                const double y = xr[2] * amp + F.fb * yd;
                B.buf[B.w] = (float)y; B.w = (B.w + 1) & M; B.dirty = true;
                oM = y * F.fbN * F.g[2] * gate;
            } else if (B.dirty) { std::memset(B.buf, 0, sizeof(float) * bSize_); B.dirty = false; }
            B.bsw *= B.bswMul;
        }
        // the Sub: a sine on f0 x 2^Octave, or the isotope's 8 harmonics; straight to the centre, past the amplifiers
        if (F.gSub > 0 && !v.tail) {
            const double fs = f0 * k_.subOct;
            if (k_.subiso >= 0.5) {
                const double t = v.sp * wtt::NP; const int ti = std::min((int)t, wtt::NP - 1); const double fr = t - ti;
                const float* w = tab_->at(std::min((int)(k_.ipos * (wtt::WTF - 1) + 0.5), wtt::WTF - 1), 5) + 1;
                sub = w[ti] + fr * (w[ti + 1] - w[ti]);
            } else sub = std::sin(as3::kTau * v.sp);
            v.sp += fs / sr_; if (v.sp >= 1) v.sp -= std::floor(v.sp);
            sub *= F.gSub * amp;
        }
        double fd = 1;
        if (v.fade > 0) { fd = 0.5 - 0.5 * std::cos(as3::kPi * v.fade / v.fadeN); if (--v.fade == 0) v.on = false; }   // a raised cosine: no corner
        o[0] += oB * fd; o[1] += oL * fd; o[2] += oM * fd; o[3] += sub * fd;
        if (v.tail) {   // the ring-out ends under -80 dB (checked over 1024 samples), or after 12 s
            v.tailMax = std::max(v.tailMax, std::fabs(oL) + std::fabs(oM));
            if (++v.tailN % 1024 == 0) { if (v.tailMax < 1e-4) v.on = false; v.tailMax = 0; }
            if (v.tailN > (long)(12 * sr_) && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.003 * sr_));
            if (F.g[1] <= 0 && F.g[2] <= 0) v.on = false;
        }
    }

    V v_[as3::kSlots];
    const wtt::Table* tab_ = nullptr;
    int mode_ = as3::Pulse; bool lsync_ = false; double lnoteBeats_ = 0.25;
    bool omicron_ = false, odd_ = false, warpKey_ = false; int spread_ = 0; long gen_ = 0;
    as3::Sm sTune_, sCharge_, sTrack_, sE115_, sSub_, sA1_, sA2_, sA3_, sFb_, sFocus_, sLevel_, sTy_[3], sPan_[3];
    double dcR_ = 0.998, kLp_ = 0.1, cB_ = 0.01, rL_ = 1, rB_ = 1;
    double lp_[3] = {0, 0, 0}, tyC_[3] = {0, 0, 0}, tyL_[3] = {1, 1, 1}, tyH_[3] = {1, 1, 1}, pnC_[3] = {0, 0, 0}, pnL_[3] = {1, 1, 1}, pnR_[3] = {1, 1, 1};
    double hb0_ = 1, hb1_ = 0, hb2_ = 0, ha1_ = 0, ha2_ = 0, hx1_ = 0, hx2_ = 0, hy1_ = 0, hy2_ = 0;
    std::vector<float> beamBuf_; int bSize_ = 1;
    std::vector<double> dl_[2]; int dSize_ = 1, dw_ = 0;
    long frame_ = 0; uint32_t age_ = 0; long fired_ = 0, cycles_ = 0, rdN_ = 0;
    int heldK_[kHeld]; int held_ = 0;
};

REGISTER_AL_INSTRUMENT("acen", ProximaCentauri);

// for the checks: the seeded pattern of dsp doc 1.5 and the reactor's cycle counters
void acenPattern(uint32_t seed, uint32_t key, uint32_t n, double u[4]) { as3::pattern(seed, key, n, u); }
long acenReaders(Instrument* I) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? a->readerSamples() : -1; }
long acenCycles(Instrument* I, bool fired) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? (fired ? a->cyclesFired() : a->cyclesAll()) : -1; }

}  // namespace inst
}  // namespace al
