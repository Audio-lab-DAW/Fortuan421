// Quasar ('quasar'), task QS2 (lane QS2, the engine side): the black hole instrument, built only in 421Thalamus. It makes its
// own sound from black hole physics and sends each note through the Black Hole effect's sections (lane BH2's code, reused as
// it is: native/engine/core/dev_blackhole.h). Contract: docs/quasar-instrument.md (ids, ranges, defaults); exact numbers:
// docs/quasar-dsp.md (lane QS1, wins over the contract's [guess] values when it exists).
//
// Steps (docs/lanes/qs2-next.md): G1 the skeleton reading every id, voices, Tune, Fine, Glide, One-shot and Gate,
// Matter (the app's 12 wavetables, sub, noise, low pass), the Fates Collapse, Orbit, Flyby and Drone, the hole chain;
// G2 Binary (the inspiral: Spiral time and sync, Ratio, Start, Eccentric, Tilt, Harmonics, Wave), Ring (Hole spin,
// Modes, Overtones, Strike, Length) and the Fate Merge with a click-free hand-over; G3 Drone and Disk; G4 Events, Real
// scale, Render, the display report, Morph and State B of Quasar's own ids, presets. Done: G1, G2 (alengine 0.74); G3 (alengine 0.75): Drone (Ripples, Scan,
// Moan, Cavities, Octave) and Disk (Inner and Outer edge, Heat, Flicker and its rate, Fifth, Hot spots, Viscosity), drone() and disk().
// G4 (alengine 0.81): the Events (eventLayer: Merge, Tidal disruption, Flare, Jet, Evaporation), Real scale and Solar masses
// (targets(), freqOf(), spiralSec()), Morph and State B of Quasar's own ids (texts(), p() reads the morphed values), the display
// report (8 numbers), and QS1's first items: the note is always the 2,2,0 tone, Length up to 1600 %, the real 2,2,2 row.
// Render: the page bounces a one-track project with one note (engine 'bounce'), as long as the one-shot plus its tail.
// QS1's run 1 tuning (alengine 0.83, docs/quasar-dsp.md 1 to 4): the Binary on the exact law (the merge at kappa x the note at
// exactly Spiral time, Curve, Peters' eccentricity, the exact eccentric wave, the real extra tones, the note-on fade), the Fate
// Merge as one carrier from the spiral into the ring's 2,2,0 tone (tanh pitch climb, rounded level top), the mode levels, Strike
// as the start phase.
// QS1's run 3 (alengine 0.93, docs/quasar-dsp.md 8 and 9): the Events on the real laws (Tidal rise and t^(-5/3) tail with
// its pitch following the glow, the Flare's 5 turns with Doppler and beaming from Tilt, the Jet's beam and twin by Tilt, the
// Evaporation's u^(1/3) path to the note with 12 dB per octave and no ring after), Start, Curve and Tilt shaping every Event;
// the Fate Orbit with real Doppler and beaming, steady while held, Inspiral on the fall; the Fate Flyby on a parabola (Barker).
// Real scale of run 3 (alengine 0.94, dsp 11): Solar masses = THE hole, one fold for every pitch (none while audible), the disk's
// inner edge, the 3:2 pair and the Hawking glow from the mass, the Drone's B flat 57 octaves above Perseus, real time only for Merge.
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
constexpr int kSlots = 12, kGrid = 32, kModes = 6, kDr = 12, kDk = 8, kSp = 6;

// Berti, Cardoso and Will 2006 (fits of the Kerr quasinormal modes): F = f1 + f2 (1 - a)^f3 (the frequency times 2 pi M),
// Q = q1 + q2 (1 - a)^q3. Every row checked against the paper's tables by QS1 (docs/quasar-dsp.md 2.1).
struct Qnm { double f1, f2, f3, q1, q2, q3; };
constexpr Qnm kQnm[kModes] = {
    {1.5251, -1.1568, 0.1292, 0.7000, 1.4187, -0.4990},    // 2,2,0 the fundamental
    {1.8956, -1.3043, 0.1818, 0.9000, 2.3430, -0.4810},    // 3,3,0
    {2.3000, -1.5056, 0.2244, 1.1929, 3.1191, -0.4825},    // 4,4,0
    {0.6000, -0.2339, 0.4175, -0.3000, 2.3561, -0.2277},   // 2,1,0
    {1.3673, -1.0260, 0.1628, 0.1000, 0.5436, -0.4731},    // 2,2,1 the first overtone
    {1.3223, -1.0257, 0.1860, -0.1000, 0.4206, -0.4256}};  // 2,2,2 (the paper's row, QS1 run 1)
inline double qnmF(int m, double a) { const Qnm& q = kQnm[m]; return q.f1 + q.f2 * std::pow(1 - a, q.f3); }
inline double qnmQ(int m, double a) { const Qnm& q = kQnm[m]; return std::max(0.3, q.q1 + q.q2 * std::pow(1 - a, q.q3)); }

inline double noteBeats(const std::string& s, double def) {
    return s == "1/1" ? 4 : s == "1/2" ? 2 : s == "1/4" ? 1 : s == "1/8" ? 0.5 : s == "1/16" ? 0.25 : s == "1/32" ? 0.125 : s == "1/64" ? 0.0625 : def;
}
inline double syncMul(const std::string& s) { return (s == "Dotted" || s == "dotted") ? 1.5 : (s == "Triplet" || s == "triplet") ? 2.0 / 3 : 1; }
inline bool isFree(const std::string& s) { return s.empty() || s == "Free" || s == "free"; }
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
// a noise band's level at the centre of a band pass of width f / Q: scaled so every band sounds about as loud (white noise rms 0.577)
inline double bandNorm(double f, double Q, double sr) { return 0.25 / (0.577 * std::sqrt(std::max(1e-9, 2 * f / Q / sr))); }
// a lean TPT band pass (the Svf of inst_dsp.h without the low and high outputs and the flushes: the call runs under
// flush-to-zero); tick() gives the band at 0 dB at its centre
struct Bp {
    double a1 = 0, a2 = 0, a3 = 0, k = 1, ic1 = 0, ic2 = 0;
    void set(double fc, double Q, double sr) {
        const double g = std::tan(kPi * clampd(fc, 5.0, sr * 0.49) / sr);
        k = 1.0 / clampd(Q, 0.025, 100.0); a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    double tick(double x) {
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
        return v1 * k;
    }
};
inline double fadeTop(double f, double sr) { return clampd((0.45 * sr - f) / (0.08 * sr), 0, 1); }   // a harmonic fades out below 0.45 sr
inline double fadeLow(double f) { return clampd((f - 16) / 16, 0, 1); }   // QS1 run 2: a band below hearing is silent (gone at 16 Hz)
// G4 Real scale: c^3 / (2 pi G M_sun) in Hz (the 2,2,0 tone of a one-Sun hole is this times F_220(a): 12.07 kHz at spin 0),
// G M_sun / c^3 in seconds, the final mass of a merger (Mf / M = 1 - 0.0484 (4 nu)^2: 61.9 of 65 Suns for the 2015 event)
constexpr double kFsun = 32312.5, kTsun = 4.9255e-6;
inline double finalMass(double M, double nu) { return M * (1 - 0.0484 * 16 * nu * nu); }
// Bardeen, Press and Teukolsky 1972: the innermost stable circular orbit (prograde), in G M / c^2, for spin a
inline double iscoR(double a) {
    const double z1 = 1 + std::cbrt(1 - a * a) * (std::cbrt(1 + a) + std::cbrt(1 - a)), z2 = std::sqrt(3 * a * a + z1 * z1);
    return 3 + z2 - std::sqrt(std::max(0.0, (3 - z1) * (3 + z1 + 2 * z2)));
}
// Peters 1964: the time left to the merge from gravitational-wave frequency f (Hz), chirp mass Mc in Suns
inline double petersTau(double f, double Mc) { return 5.0 / 256 * std::pow(Mc * kTsun, -5.0 / 3) * std::pow(kPi * f, -8.0 / 3); }
// Peters 1964 (docs/quasar-dsp.md 1.3): the orbit rounds off as the pitch climbs: L(e) = L(e0) + octaves x ln 2
inline double petersL(double e) { return -1.5 * ((12.0 / 19) * std::log(e) + (870.0 / 2299) * std::log(1 + (121.0 / 304) * e * e) - std::log(1 - e * e)); }
inline double petersLd(double e) { return -1.5 * ((12.0 / 19) / e + (870.0 / 2299) * (121.0 / 152) * e / (1 + (121.0 / 304) * e * e) + 2 * e / (1 - e * e)); }
enum EventKind { EvMerge, EvTidal, EvFlare, EvJet, EvEvap };
inline int eventOf(const std::string& s) {
    return (s == "Tidal disruption" || s == "tidal") ? EvTidal : (s == "Flare" || s == "flare") ? EvFlare : (s == "Jet" || s == "jet") ? EvJet
         : (s == "Evaporation" || s == "evaporation") ? EvEvap : EvMerge;
}
}  // namespace qs2

class Quasar : public Instrument {
public:
    enum Fate { Collapse, Orbit, Merge, Flyby, Drone, Event };

    Quasar() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        holeJ_.t = JValue::Object;
        tab_ = tabA_ = sub_ = qs2wt::builtIn(0);
        const size_t np = params().size();
        bv_.assign(np, NAN); eff_.assign(np, 0);
        for (size_t i = 0; i < np; i++) eff_[i] = params()[i].def;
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
            {"bharm", "Harmonics", "%", 0, 100, 20}, {"bwave", "Wave", "%", 0, 100, 0}, {"bcurve", "Curve", "%", 0, 100, 0},
            // ---- Ring (G2) ----
            {"rng", "Ring", "dB", -90, 0, -6}, {"rspin", "Hole spin", "", 0, 0.998, 0.7}, {"rmodes", "Modes", "", 1, 4, 2},
            {"rover", "Overtones", "%", 0, 100, 30}, {"rstrike", "Strike", "%", 0, 100, 60}, {"rlen", "Length", "%", 25, 1600, 100},
            // ---- Drone (G3) ----
            {"drn", "Drone", "dB", -90, 0, -90}, {"dripple", "Ripples", "", 1, 12, 4, false}, {"dscan", "Scan", "%", 0, 100, 30, false},
            {"dmoan", "Moan", "%", 0, 100, 40, false}, {"dcav", "Cavities", "%", 0, 100, 20, false}, {"doct", "Octave", "", -3, 3, 0, false},
            // ---- Disk source (G3) ----
            {"dsk", "Disk", "dB", -90, 0, -90}, {"din", "Inner edge", "", 1, 6, 1, false}, {"dout", "Outer edge", "", 2, 40, 12, false},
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
        if (key == "fate") fateA_ = fateOf(v);
        else if (key == "event") eventA_ = qs2::eventOf(v);
        else if (key == "bsync") bsyncA_ = v;
        else if (key == "bnote") bnoteA_ = v;
        else if (key == "mtab") tabA_ = tableOf(v);   // made once per process, off the audio thread (setJson)
        texts();
    }
    static std::shared_ptr<const qs2wt::Table> tableOf(const std::string& v) {
        int ti = 0;
        for (int i = 0; i < qs2wt::kNT; i++) if (v == qs2wt::kWtNames[i]) ti = i;
        static const char* const shown[qs2wt::kNT] = {"Basic shapes", "Analog PWM", "Vowels", "Filter sweep", "Digital bells", "Drawbar organ",
                                                      "Metal", "Growl", "Glass", "Strings", "Hard sync", "Digital edge"};
        for (int i = 0; i < qs2wt::kNT; i++) if (v == shown[i]) ti = i;
        return qs2wt::builtIn(ti);
    }

    // the whole object (off the audio thread): Quasar's own ids by key, and the hole gets the same object (it reads the
    // effect's ids from it and ignores the rest); its trigger is the note (Sidechain with a silent key: no own onsets)
    void setJson(const JValue& o) override {
        holeJ_ = o; holeJ_.t = JValue::Object;
        for (const ParamInfo& pi : params()) if (!holeJ_.get(pi.key)) { JValue x; x.t = JValue::Number; x.n = pi.def; holeJ_.o.push_back({pi.key, x}); }
        setStr(holeJ_, "trig", "Sidechain");
        setOff(holeJ_, "dshow");   // QS2 T8 (BH2 T6's note): Quasar never reads the hole's display report, so the hole skips it
        // G4 State B (the "b" object, the effect's form): Quasar's own numbers and switches; the hole reads its own ids from "b" itself
        const std::vector<ParamInfo>& P = params();
        for (size_t i = 0; i < P.size(); i++) bv_[i] = NAN;
        hasFateB_ = hasEventB_ = false; tabB_.reset(); bsyncB_.clear(); bnoteB_.clear();
        if (const JValue* b = o.get("b")) if (b->t == JValue::Object) {
            for (size_t i = 0; i < P.size(); i++) if (const JValue* y = b->get(P[i].key)) {
                if (y->t == JValue::Number && std::isfinite(y->n)) bv_[i] = std::max(P[i].min, std::min(P[i].max, y->n));
                else if (y->t == JValue::Bool) bv_[i] = y->b ? 1 : 0;
            }
            if (const JValue* y = b->get("fate")) if (y->t == JValue::String) { fateB_ = fateOf(y->s); hasFateB_ = true; }
            if (const JValue* y = b->get("event")) if (y->t == JValue::String) { eventB_ = qs2::eventOf(y->s); hasEventB_ = true; }
            if (const JValue* y = b->get("bsync")) if (y->t == JValue::String) bsyncB_ = y->s;
            if (const JValue* y = b->get("bnote")) if (y->t == JValue::String) bnoteB_ = y->s;
            if (const JValue* y = b->get("mtab")) if (y->t == JValue::String) tabB_ = tableOf(y->s);
        }
        Instrument::setJson(o);   // numbers and texts by key, then settle()
        makeHole();
        targets(); texts();
    }
    // Real scale, for the checks and the read-out: how many octaves the real pitch was moved (up > 0, down < 0)
    int realOctaves() const { return real_ ? realOct_ : 0; }

    int latency() const override { return 0; }

    // ---- for the checks (tools: native/instruments/tests/quasar_check.cpp) ----
    double binFreqNow() const { for (const V& v : v_) if (v.on && v.carOn && v.n < v.mergeN) return v.fBin; return 0; }
    // QS1 run 3's numbers, for the checks: the newest voice's [0] event pitch (Hz), [1] event level (linear, the grid target),
    // [2] the Fate's pitch (semitones, Orbit and Flyby), [3] the Flare's turns so far
    double probe(int k) const {
        // and of the instrument: [10] Spiral time used (s), [11] Real scale's octaves, [12] the real seconds of the spiral,
        // [13] the ring at middle C, [14] [15] the 3:2 pair at middle C, [16] the disk's inner edge at middle C; [4] the drone's pitch
        if (k == 17) { int c = 0; for (const V& v : v_) if (v.on && !v.fade) c++; return c; }   // task API: voices sounding and not fading out
        if (k >= 10) {
            const double rc = freqOf(60, 0, 1);
            return k == 10 ? spiralSec() : k == 11 ? realOctaves() : k == 12 ? realTs_ : k == 13 ? rc : k == 14 ? rc * fifR_[0] : k == 15 ? rc * fifR_[1] : rc * diskR_;
        }
        const V* nv = nullptr; for (const V& v : v_) if (v.on && (!nv || v.born > nv->born)) nv = &v;
        if (!nv) return 0;
        return k == 0 ? nv->evF : k == 1 ? nv->evAt : k == 2 ? nv->fSt : k == 4 ? nv->fDr : nv->evTn;
    }
    int voicesOn() const { int k = 0; for (const V& v : v_) if (v.on) k++; return k; }

protected:
    void prepare(double sampleRate) override {
        Instrument::prepare(sampleRate);
        if (holeJ_.o.empty()) {   // no project yet: the contract's defaults
            for (const ParamInfo& pi : params()) { JValue x; x.t = JValue::Number; x.n = pi.def; holeJ_.o.push_back({pi.key, x}); }
            setStr(holeJ_, "trig", "Sidechain");
            setOff(holeJ_, "dshow");
        }
        makeHole();
    }
    void reset() override {
        for (V& v : v_) v.on = false;
        gBin_.init(10, sr_); gRng_.init(10, sr_); gMat_.init(10, sr_); gSub_.init(10, sr_); gNoi_.init(10, sr_);
        sTilt_.init(10, sr_); sHarm_.init(10, sr_); sWave_.init(10, sr_); sEcc_.init(10, sr_);
        sTune_.init(8, sr_); sCut_.init(10, sr_); sRes_.init(10, sr_); sPos_.init(10, sr_); sWarp_.init(10, sr_);
        sDop_.init(10, sr_); sWid_.init(10, sr_); sDim_.init(10, sr_);   // task API
        gDrn_.init(10, sr_); gDsk_.init(10, sr_); sScan_.init(10, sr_); sMoan_.init(10, sr_); sCav_.init(10, sr_); sHeat_.init(10, sr_); sFlick_.init(10, sr_); sFifth_.init(10, sr_); sVisc_.init(10, sr_);
        settle();
        frame_ = 0; idle_ = 0; skip_ = false; age_ = 0; lastSemi_ = -1;
    }
    void settle() override {
        targets();
        if (hole_) { sDop_.t = hole_->s.dopp; sWid_.t = hole_->s.swid; sDim_.t = hole_->s.dim; }   // task API
        for (dsp::Smooth* s : {&sDop_, &sWid_, &sDim_, &gBin_, &gRng_, &gMat_, &gSub_, &gNoi_, &sTilt_, &sHarm_, &sWave_, &sEcc_, &sTune_, &sCut_, &sRes_, &sPos_, &sWarp_, &gDrn_, &gDsk_, &sScan_, &sMoan_, &sCav_, &sHeat_, &sFlick_, &sFifth_, &sVisc_}) s->snap(s->t);
    }
    void changed(const std::string& key) override {
        targets();
        // a knob of the hole: the number changes in place in the hole's settings (the key is there: no allocation)
        if (hole_) for (auto& kv : hole_->p.v.o) if (kv.first == key) { kv.second.t = JValue::Number; kv.second.n = get(key); hole_->pv++; break; }
    }

    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long lenFrames) override {
        (void)lenFrames;
        V* slot = nullptr; int live = 0;
        const int poly = (int)std::lround(p("voices"));
        for (V& v : v_) if (v.on && !v.fade) live++;
        for (V& v : v_) if (!v.on) { slot = &v; break; }
        if (live >= poly) {   // too many: the oldest fades in 3 ms
            V* old = nullptr;
            for (V& v : v_) if (v.on && !v.fade && (!old || v.born < old->born)) old = &v;
            if (old) old->fade = old->fadeN = std::max(1, (int)(.003 * sr_));
        }
        if (!slot) {   // every slot busy: the fading voice nearest its end (task API: never one that is still playing)
            for (V& v : v_) if (v.on && v.fade && (!slot || v.fade < slot->fade)) slot = &v;
            if (!slot) for (V& v : v_) if (!slot || v.born < slot->born) slot = &v;   // nobody fading (cannot happen with 8 voices in 12 slots)
        }
        V& v = *slot;
        v = V();
        v.on = true; v.held = true; v.pitch = pitch; v.born = ++age_; v.vel = qs2::clampd(vel, 0, 1);
        v.ev = fate_ == Event ? eventNow_ : -1;
        v.fate = (fate_ == Event && eventNow_ == qs2::EvMerge) ? Merge : fate_;   // the Event Merge is the Fate Merge, played once
        v.shot = p("shot") >= 0.5 || fate_ == Event;   // an Event plays once, whatever the key does
        v.tgt = pitch; v.semi = (p("glide") > 0 && lastSemi_ >= 0) ? lastSemi_ : pitch;
        v.cGl = p("glide") > 0 ? 1 - std::exp(-1.0 / (p("glide") * 0.001 / 4 * sr_)) : 1;
        lastSemi_ = pitch;
        const double fN = noteFreq(v, 1);
        // ---- Binary: the inspiral (Peters 1964, lowest order; docs/quasar-dsp.md 1.1): the loudest moment (the merge) at
        //      kappa x the note at exactly Spiral time, climbing span octaves from the note-on; f ~ u^(-3/8), level ~ f^(2/3)
        const double T = spiralSec(), a = qs2::clampd(p("rspin"), 0, 0.998);
        const double q = p("bratio"), nu = q / ((1 + q) * (1 + q));
        v.nu = nu; v.delta = (1 - q) / (1 + q);
        v.kap = 0.7433 - 0.3843 * nu;
        v.span = std::max(0.25, p("bstart") + std::log2(v.kap));
        v.binOn = p("bin") > -89.9 && !(fate_ == Event && eventNow_ != qs2::EvMerge);   // the other Events bring their own sound
        v.carOn = v.binOn;
        v.T = std::max(1.0, T * sr_);
        v.tauE = v.T / (std::exp2(8 * v.span / 3) - 1);
        v.mergeN = v.binOn ? (long)std::lround(v.T) : 0;
        v.s80 = std::exp2(-v.span / 3); v.s8 = v.s80; v.ampB = v.s80 * v.s80;
        v.fBin = v.kap * fN * v.s80 * v.s80 * v.s80; v.ph = 0;
        v.fiN = qs2::clampd(1 / std::max(1.0, v.fBin), 0.005, 0.03) * sr_;   // the note-on fade: one starting period, 5 to 30 ms
        v.e0 = qs2::clampd(sEcc_.t, 0, 0.9); v.ecc = v.e0 > 1e-4 ? v.e0 : 0; v.L0 = v.ecc > 0 ? qs2::petersL(v.ecc) : 0;
        const double om = 0.2733 + 0.2316 * nu + 0.4463 * nu * nu; v.vpk = std::cbrt(om / 2);
        // the hand-over (docs/quasar-dsp.md 3): the binary's own carrier becomes the ring's 2,2,0 tone
        v.stG = 0.3 + 0.7 * p("rstrike") / 100;
        const double len = p("rlen") / 100, Q0 = qs2::qnmQ(0, a);
        v.tau220 = std::max(1.0, Q0 / (qs2::kPi * fN) * len * sr_);
        v.tauG = qs2::clampd(Q0 / (qs2::kPi * fN), 1 / fN, 0.06) * sr_;
        v.tauX = qs2::clampd(1.5 / fN, 0.002, 0.015) * sr_; v.xfN = (long)std::lround(v.tauX);
        v.s0 = std::min(2.0, 1 + 0.25 * v.tau220 / std::max(1.0, v.tauE));
        v.xR = 0; v.eR = 1; v.dR = std::exp(-1 / v.tau220); v.eX = 1; v.dX = std::exp(-1 / v.tauX);
        // ---- Ring: struck by the note (Binary off, or any Fate but Merge), or its other modes at the merge
        v.ringOn = p("rng") > -89.9; v.ringStarted = false;
        v.carRing = v.ringOn && v.binOn && v.fate == Merge;
        v.ringN = v.carRing ? v.mergeN : 0;
        // ---- G4 Events: the event's own length is Spiral time; a Flare and an Evaporation end in the hole: the ring is struck then
        if (v.ev > qs2::EvMerge) {
            v.Tev = std::max(1.0, T * sr_);
            v.ringN = v.ev == qs2::EvFlare ? (long)std::lround(v.Tev) : 0;   // QS1 run 3: a Flare falls in and the hole rings; after an Evaporation no hole is left
            v.evS = p("bstart"); v.evPh3 = 0;
            v.evCt = 5 / v.Tev * v.evS * 0.6931471805599453 / (1 - std::exp2(-v.evS));   // the Flare's slow circle: exactly 5 turns (per frame)
            v.evTb = qs2::clampd(6 * T / 171, 0.003, 0.06) * sr_;                          // the tidal burst's decay
            v.evPh = v.evPh2 = v.evTh = 0; v.evA = v.evAt = v.evAd = 0; v.evF = fN; v.evG = 0; v.flash = 0;
            v.evBp.reset(); v.evBp2.reset();
            v.evBp.set(std::min(fN * 4, 0.45 * sr_), 1.5, sr_); v.evBp2.set(std::min(fN, 0.45 * sr_), 8, sr_);
            v.evN1 = qs2::bandNorm(std::min(fN * 4, 0.45 * sr_), 1.5, sr_); v.evN2 = qs2::bandNorm(std::min(fN, 0.45 * sr_), 8, sr_);
        }
        // ---- Matter
        v.wph = 0; v.sph = 0; v.nz.seed(0x51A7u + 977u * (unsigned)v.born); v.f.reset();
        // ---- Drone and Disk: their own noise; ripples and hot spots start at spread phases
        v.nz2.seed(0xD15Cu + 7919u * (unsigned)v.born);
        for (int k = 0; k < qs2::kDr; k++) { v.drPh[k] = qs2::kTau * std::fmod(0.25 + 0.618034 * k, 1.0); v.drW[k] = k < (int)std::lround(p("dripple")) ? 1 : 0; }
        for (int k = 0; k < qs2::kSp; k++) { v.spOrb[k] = qs2::kTau * k / qs2::kSp; v.spZr[k] = 1; v.spZi[k] = 0; }
        v.moanW = v.moanT = 0; v.cav = 0; v.rnd = 0; v.dkT = 0; v.scan = 0; v.flk = 0; v.drF = v.dkF = 0;
        v.flkR = v.flkT = 1; v.flkW = 0; v.dkFl = 1;
        for (int j = 0; j < qs2::kDk; j++) { v.dkTb[j] = v.dkTbT[j] = 0; v.dkTbC[j] = (double)j / qs2::kDk; v.dkA[j] = 0; v.dkRate[j] = 1; v.dkLev[j] = 0; }
        // ---- the Fate's times (frames from the note-on)
        const double hs = horizonSec();
        v.fallN = std::max(1.0, 1.25 * hs * sr_);
        v.holdN = (hole_ ? hole_->s.hold : p("hold")) / 1000 * sr_;
        v.tFall = 1e300; v.endEsc = 1e300;
        switch (v.fate) {
            case Collapse: v.tFall = 0; break;
            case Merge: v.tFall = (double)v.mergeN; break;   // with Binary off: 0 (the ring falls in as a Collapse)
            case Event: v.tFall = v.Tev; break;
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
                skip_ = idle_ >= (long)((0.5 + holeGapSec()) * sr_);   // the hole sleeps after half a second with no voice and no sound (task API: plus its longest silent gap)
            }
            renderVoices(L + i, R + i, m);
            if (hole_ && !skip_) {
                hole_->process(L + i, R + i, L + i, R + i, m);
                // task API: the hole sleeps only once its own tail is quiet too (Hawking delay, Space, Orbit loops, Hang ring on
                // long after the voices; cutting them was a click and a lost echo)
                for (int j = i; j < i + m; j++) if (std::fabs(L[j]) > 1e-5f || std::fabs(R[j]) > 1e-5f) { idle_ = 0; break; }
            }
            for (int j = i; j < i + m; j++) { if (!std::isfinite(L[j]) || !std::isfinite(R[j])) { L[j] = R[j] = 0; panic(); } }
            frame_ += m; i += m;
        }
        // task NB (alengine 0.79): the display report, every 2048 frames: voices sounding and the window's output peak;
        // G4 adds, from the newest sounding voice: [2] the binary's orbit phase 0..1, [3] the two holes' separation 0..1 (1 at
        // the note-on, shrinking by the real law, 0 after the merge), [4] the ring's level (linear), [5] the drone's scan angle
        // 0..1 of a turn, [6] the jet's level (linear), [7] Real scale's octaves up (0 when off), [8..13] the hot spots' phases
        // 0..1 of a turn (the first Hot spots of them move); T7: [14] the real spiral's seconds (Real scale on, else 0). 15 numbers.
        for (int j = 0; j < n; j++) drPk_ = std::max(drPk_, std::max(std::fabs(L[j]), std::fabs(R[j])));
        drC_ += n;
        if (drC_ >= 2048) {
            drC_ = 0; int c = 0; const V* nv = nullptr;
            for (const V& v : v_) if (v.on) { c++; if (!nv || v.born > nv->born) nv = &v; }
            drV_[0] = (float)c; drV_[1] = drPk_; drPk_ = 0;
            for (int k = 2; k < kDrN; k++) drV_[k] = 0;
            drV_[7] = (float)realOctaves();
            drV_[14] = real_ ? (float)realTs_ : 0.f;   // task QS2 T7 (QS3 asked): the real spiral's seconds with Real scale (0 when off)
            if (nv) {
                const V& v = *nv;
                drV_[2] = (float)v.ph;
                drV_[3] = (v.binOn && v.n < v.mergeN) ? (float)(v.s80 * v.s80 / (v.s8 * v.s8)) : 0.f;   // sep / sep(0), sep = 1 / s8^2
                drV_[4] = (float)v.rLv;
                drV_[5] = (float)(v.scan / qs2::kTau);
                drV_[6] = v.ev == qs2::EvJet ? (float)v.jet : 0.f;
                for (int k = 0; k < qs2::kSp; k++) drV_[8 + k] = (float)(v.spOrb[k] / qs2::kTau);
            }
            drSeq_++;
        }
    }
    static constexpr int kDrN = 15;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq_; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN; }

private:
    float drPk_ = 0, drV_[15] = {0}; int drC_ = 0; uint32_t drSeq_ = 0;   // task NB 0.79 and G4: the display report
    struct V {
        bool on = false, held = false, shot = true, binOn = false, ringOn = false, ringStarted = false;
        int pitch = 0, fate = Merge, fade = 0, fadeN = 0, dir = 1; unsigned long born = 0; long n = 0;
        KeyPath kp{}; double vel = 1, semi = 60, tgt = 60, cGl = 1;
        // Binary
        double T = 0, tauE = 1, delta = 0, nu = 0.25, kap = 0.65, span = 2, s80 = 0.6, s8 = 0.6, fBin = 50, ph = 0, ampB = 0, ecc = 0, e0 = 0, L0 = 0, vpk = 0.6, fiN = 1;
        long mergeN = 0, xfN = 1; bool carOn = false, carRing = false; double rLv = 0;
        // the hand-over: the ring's time, the pitch climb's time, the cross-fade's time, the rounded top; the level's recursions
        double stG = 1, tau220 = 1, tauG = 1, tauX = 1, s0 = 1, xR = 0, eR = 1, dR = 1, eX = 1, dX = 1, rfN[qs2::kModes] = {0};
        // Ring: per mode a rotating phasor z (re, im), its step (cr, ci) and its weight into the middle (and the side for the fundamental)
        long ringN = 0; int nModes = 0; double zr[qs2::kModes] = {0}, zi[qs2::kModes] = {0}, cr[qs2::kModes] = {0}, ci[qs2::kModes] = {0}, fr[qs2::kModes] = {0}, dec[qs2::kModes] = {0};
        // Matter
        double wph = 0, sph = 0; dsp::Svf f; dsp::Noise nz; int lvl = 0;
        // the Fate
        double tFall = 1e300, fallN = 1, holdN = 0, lingerAt = 1e300, lingerG = 1, Tf = 1, endEsc = 1e300, escG = 1, th = 0;
        double fN = 440, fStrike = 440, fDk = 440, fFi0 = 147, fFi1 = 220, fDr = 440, fEv = 440;   // the note's frequency now (on the 8-frame grid), and when the ring was struck
        // Drone (G3): stacked noise ripples, the scan, the moan, the cavities
        qs2::Bp dr[qs2::kDr]; double drPh[qs2::kDr] = {0}, drA[qs2::kDr] = {0}, drW[qs2::kDr] = {0}, drNorm[qs2::kDr] = {0};
        qs2::Bp moan; double scan = 0, moanW = 0, moanT = 0, cav = 0, drF = 0; long rnd = 0; dsp::Noise nz2; long dkT = 0;
        // Disk (G3): orbit bands, the 3:2 pair, the flicker, the hot spots
        qs2::Bp dk[qs2::kDk], fifth[2]; double dkA[qs2::kDk] = {0}, dkNorm[qs2::kDk] = {0}, dkTb[qs2::kDk] = {0}, dkTbT[qs2::kDk] = {0}, dkTbC[qs2::kDk] = {0}, dkRate[qs2::kDk] = {0}, dkLev[qs2::kDk] = {0}, fiNorm[2] = {0};
        // G4 Events: the kind, its length in frames, two phases, the flare's orbit, the level ramp on the 8-frame grid, two bands
        int ev = -1; double evS = 3, evCt = 0, evB = 0.1, evMean = 0, evSc = 1, evPh3 = 0, evD1 = 1, evD2 = 1, evG1 = 1, evG2 = 0, evTb = 1, evTn = 0, fSt = 0, fG = 1, fPan = 0; double Tev = 1, evPh = 0, evPh2 = 0, evTh = 0, evA = 0, evAt = 0, evAd = 0, evF = 440, evG = 0, flash = 0, jet = 0, evN1 = 1, evN2 = 1; qs2::Bp evBp, evBp2;
        double flk = 0, flkR = 1, flkT = 1, flkW = 0, dkFl = 1, spB[qs2::kSp] = {0}, spMean[qs2::kSp] = {0}, spSc[qs2::kSp] = {0}, spOrb[qs2::kSp] = {0}, spA[qs2::kSp] = {0}, spPan[qs2::kSp] = {0}, spZr[qs2::kSp] = {0}, spZi[qs2::kSp] = {0}, spCr[qs2::kSp] = {0}, spCi[qs2::kSp] = {0}, dkF = 0;
    };

    static void setStr(JValue& o, const char* k, const char* s) {
        for (auto& kv : o.o) if (kv.first == k) { kv.second.t = JValue::String; kv.second.s = s; return; }
        JValue x; x.t = JValue::String; x.s = s; o.o.push_back({k, x});
    }
    static void setOff(JValue& o, const char* k) {
        for (auto& kv : o.o) if (kv.first == k) { kv.second = JValue(); kv.second.t = JValue::Bool; return; }
        JValue x; x.t = JValue::Bool; o.o.push_back({k, x});
    }
    static int fateOf(const std::string& s) {
        return (s == "Collapse" || s == "collapse") ? Collapse : (s == "Orbit" || s == "orbit") ? Orbit : (s == "Flyby" || s == "flyby") ? Flyby
             : (s == "Drone" || s == "drone") ? Drone : (s == "Event" || s == "event") ? Event : Merge;
    }
    void makeHole() {   // off the audio thread (prepare, setJson): a fresh hole on these settings, settled (no first-block jump)
        ctx_.sampleRate = sr_; ctx_.bpm = bpm_;
        hole_ = std::make_unique<bh2::BlackHole>(ctx_);
        hole_->noOnsets = true;   // its trigger is the note
        hole_->init(holeJ_);
        zeros_.assign(8192, 0.f);
        hole_->keyL = hole_->keyR = zeros_.data(); hole_->keyPos = 0;
        float d = 0; hole_->process(&d, &d, &d, &d, 0);
        sDop_.snap(hole_->s.dopp); sWid_.snap(hole_->s.swid); sDim_.snap(hole_->s.dim);   // task API: the glides start on the new settings
    }
    // task API: the longest stretch the hole can be silent with sound still inside it (Hawking's Delay, then Space's Pre-delay,
    // and the gap between two Orbit loops); the sleep waits this long on top of its half second
    double holeGapSec() const {
        if (!hole_) return 0;
        const bh2::S& s = hole_->s; const double bs = 60 / std::max(1.0, bpm_);
        double g = 0;
        if (s.hawk > -89.9) g += s.hdfree ? s.hdel / 1000 : s.hdbeats * bs;
        if (s.sp > 0) g += s.pdfree ? s.pdel / 1000 : s.pdbeats * bs;
        if (s.cap > 0) g += s.ofree ? s.oper / 1000 : s.obeats * bs;
        return g;
    }
    int kGridLeft() const { return qs2::kGrid - (int)(frame_ % qs2::kGrid); }
    int sdir() const { return hole_ ? hole_->s.sdir : 1; }
    double horizonSec() const {
        if (!hole_) return p("hor") / 1000;
        return hole_->s.hfree ? hole_->s.hor / 1000 : hole_->s.hbeats * 60 / bpm_;
    }
    double spiralSec() const {
        if (real_ && (fate_ == Merge || (fate_ == Event && eventNow_ == qs2::EvMerge))) return realT_;   // Real scale (Merge only): the real time of the inspiral from Start to the merge, sped up as far as the pitch was raised
        if (isFreeB()) return p("btime");
        return qs2::clampd(qs2::noteBeats(*bnote_, 4) * qs2::syncMul(*bsync_) * 60 / bpm_, 0.05, 16);
    }
    bool isFreeB() const { return qs2::isFree(*bsync_); }
    // G4 Morph: Quasar's own knobs between their value and State B's (switches and texts change at 50 %); the hole morphs its own ids
    static const std::map<std::string, size_t>& index() {
        static const std::map<std::string, size_t> m = [] { std::map<std::string, size_t> r; Quasar q0(0); const auto& P = q0.params(); for (size_t i = 0; i < P.size(); i++) r[P[i].key] = i; return r; }();
        return m;
    }
    double p(const std::string& k) const { const auto& I = index(); auto it = I.find(k); return it != I.end() ? eff_[it->second] : get(k); }
    void texts() {
        const bool B = get("morph") >= 50;
        fate_ = (B && hasFateB_) ? fateB_ : fateA_;
        eventNow_ = (B && hasEventB_) ? eventB_ : eventA_;
        bsync_ = (B && !bsyncB_.empty()) ? &bsyncB_ : &bsyncA_;
        bnote_ = (B && !bnoteB_.empty()) ? &bnoteB_ : &bnoteA_;
        tab_ = (B && tabB_) ? tabB_ : tabA_;
    }
    void triggerHole() {
        if (!hole_) return;
        // T5 (dsp 15 a): the note IS the attack: open every band in 0.5 ms (kind 1), not with the band's 4 to 8 ms close time
        for (int b = 0; b < hole_->K; b++) hole_->trigger(b, false);
        hole_->ctl = hole_->kCtl;   // the radius and gains are worked out at the next frame (the trigger is exact)
    }
    bool holdsOpen(const V& v) const {
        if (!v.on || v.fade) return false;
        if (v.fate == Flyby || v.fate == Drone) return true;
        return (double)v.n < v.tFall;
    }
    void targets() {
        {   // the knobs' values after Morph
            const std::vector<ParamInfo>& P = params();
            const double m = get("morph") / 100;
            for (size_t i = 0; i < P.size(); i++) {
                const double a = get(P[i].key);
                if (std::isnan(bv_[i]) || m <= 0) eff_[i] = a;
                else if (P[i].key == "shot" || P[i].key == "real" || P[i].key == "voices") eff_[i] = m >= 0.5 ? bv_[i] : a;
                else eff_[i] = a + (bv_[i] - a) * m;
            }
            texts();
        }
        {   // Real scale (QS1 run 3, docs/quasar-dsp.md 11): Solar masses is THE hole (the one that rings, carries the disk and
            // glows); one fold for every pitch: none while the real pitch is audible (ref 30 to 4000 Hz: 4.3 to 576 Suns), else
            // whole octaves into 220 to 440 Hz. Per Sun: ring 32312.5 F_220(a), disk inner edge 32312.5 / (r_isco^1.5 + a), the
            // measured 3:2 pair 1862 and 2793, the Hawking glow 3627 Hz. Only the Merge's time is real (sped up by the fold).
            real_ = p("real") >= 0.5;
            const double M = std::max(1.0, p("msun")), q = p("bratio"), nu = q / ((1 + q) * (1 + q)), a = qs2::clampd(p("rspin"), 0, 0.998);
            const double ref = 17285.5 / M;
            const int k = (ref >= 30 && ref <= 4000) ? 0 : (int)std::ceil(std::log2(220 / ref));
            realF_ = qs2::kFsun / M * std::exp2(k); realOct_ = k;
            const double F = qs2::qnmF(0, a), ringSun = qs2::kFsun * F;
            diskR_ = 1 / ((std::pow(qs2::iscoR(a), 1.5) + a) * F);
            fifR_[0] = 1862 / ringSun; fifR_[1] = 2793 / ringSun;
            evapR_ = 3627 * std::exp2(p("bstart")) / ringSun;
            const double Mt = M / (1 - 0.0484 * 16 * nu * nu);   // the two holes before the merger
            const double kap = 0.7433 - 0.3843 * nu, span = std::max(0.25, p("bstart") + std::log2(kap));
            const double Mc = Mt * std::pow(nu, 0.6), fpk = kap * qs2::kFsun / M * F, fs = fpk * std::exp2(-span);
            const double Tr = qs2::petersTau(fs, Mc) - qs2::petersTau(fpk, Mc);   // seconds from the note-on's pitch to the merge, really
            realTs_ = Tr; realT_ = qs2::clampd(Tr / std::exp2(k), 0.02, 60);
        }
        curve_ = p("bcurve") / 100;
        nRip_ = (int)std::lround(p("dripple")); nSpots_ = (int)std::lround(p("dspots"));   // read per sample: no lookup there
        auto lv = [](double db) { return db <= -89.9 ? 0.0 : dsp::dbToGain(db); };
        gBin_.t = lv(p("bin")); gRng_.t = lv(p("rng")); gMat_.t = lv(p("mat")); gSub_.t = lv(p("msub")); gNoi_.t = lv(p("mnoise"));
        sTilt_.t = p("btilt") * qs2::kPi / 180; sHarm_.t = p("bharm") / 100; sWave_.t = p("bwave") / 100; sEcc_.t = p("becc") / 100;
        sTune_.t = p("tune") + p("fine") / 100; sCut_.t = p("mcut"); sRes_.t = p("mres") / 100; sPos_.t = p("mpos") / 100; sWarp_.t = p("mwarp") / 100;
        gDrn_.t = lv(p("drn")); gDsk_.t = lv(p("dsk")); sScan_.t = p("dscan") / 100; sMoan_.t = p("dmoan") / 100; sCav_.t = p("dcav") / 100;
        sHeat_.t = p("dheat") / 100; sFlick_.t = p("dflick") / 100; sFifth_.t = p("dfifth") / 100; sVisc_.t = p("dvisc") / 100;
    }
    double noteFreq(const V& v, double pm) const { return freqOf(v.semi, 0, pm); }
    // the note's 2,2,0 tone; Real scale: the real hole's tone (with its spin), the keys transpose from middle C, Tune is ignored
    double freqOf(double semi, double fateSt, double pm) const {
        if (real_) return realF_ * qs2::qnmF(0, qs2::clampd(p("rspin"), 0, 0.998)) * std::exp2((semi - 60 + fateSt) / 12) * pm;
        return dsp::mtof(semi + sTune_.v + fateSt) * pm;
    }
    void panic() { for (V& v : v_) v.on = false; makeHoleSafe(); }
    void makeHoleSafe() { if (hole_) hole_->emergency(); }

    // the ring's modes (docs/quasar-dsp.md 2.1, 2.2): struck by the note (every mode, Strike = the start phase 0 to 90 degrees,
    // one raised-cosine fade-in of 0.36 ms), or at the merge (atMerge: the 2,2,0 tone is the binary's own carrier; the other
    // modes start from zero, each under a fade-in of half its own period). The note is always the 2,2,0 tone.
    void strike(V& v, double fN, bool atMerge) {
        const double a = qs2::clampd(p("rspin"), 0, 0.998);
        const int nm = (int)std::lround(p("rmodes"));
        const double st = p("rstrike") / 100, ov = p("rover") / 100, len = p("rlen") / 100, dl = v.delta;
        const double amp[qs2::kModes] = {atMerge ? 0.0 : 1.0, nm >= 2 ? .35 + .44 * dl : 0, nm >= 3 ? .20 : 0, nm >= 4 ? .25 + .43 * dl : 0,
                                         1.2 * ov * (.5 + .5 * st), .8 * ov * (.5 + .5 * st)};
        const double th = atMerge ? 0 : st * qs2::kPi / 2;
        v.nModes = 0;
        for (int m = 0; m < qs2::kModes; m++) {
            const double f = fN * qs2::qnmF(m, a) / qs2::qnmF(0, a);
            const double tau = qs2::qnmQ(m, a) / (qs2::kPi * f) * len;
            v.fr[m] = f; v.dec[m] = std::exp(-1.0 / (std::max(1e-4, tau) * sr_));
            const double A = amp[m] * v.stG * qs2::fadeTop(f, sr_);
            v.zr[m] = A * std::cos(th); v.zi[m] = A * std::sin(th);
            v.cr[m] = v.dec[m] * std::cos(qs2::kTau * std::min(f, 0.49 * sr_) / sr_); v.ci[m] = v.dec[m] * std::sin(qs2::kTau * std::min(f, 0.49 * sr_) / sr_);
            v.rfN[m] = std::max(1.0, atMerge ? 0.5 / f * sr_ : 0.000363 * sr_);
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

    // ---- Drone (G3, QS1 run 2, docs/quasar-dsp.md 5): the Perseus wave train read along a turning direction (NASA's radar
    //      scan). Ripples narrow noise bands on the note and its whole multiples (bands 1 and 2 = NASA's two layers, the rest
    //      the steepened wave's overtones at 1 / k); the pitch leans with the direction (Moan); the Moan band wanders over
    //      the stack; Cavities are four bubbles at fixed directions, the low bands go hollow while the scan crosses one
    void drone(V& v, bool grid, double fN, double g, double scanA, double moanA, double cavA, double& M, double& S) {
        const double sr = sr_;
        const int N = nRip_;
        if (grid) {
            const double sRate = 0.02 + 0.45 * scanA * scanA, dtg = 8 / sr;
            v.scan += qs2::kTau * sRate * dtg; if (v.scan > qs2::kTau) v.scan -= qs2::kTau;
            const double th = v.scan;
            const long tk = ++v.rnd;   // grid ticks of this voice (every 8 frames)
            const bool reset = (tk & 7) == 1;
            // the direction: the ripples are not evenly spaced all round, so the pitch bends as the scan turns
            const double w = 0.6 * std::sin(th) + 0.3 * std::sin(2 * th + 1.3) + 0.2 * std::sin(3 * th + 2.1);
            const double fd = fN * std::exp2((double)std::lround(p("doct")) + moanA * w / 12);
            // the bubbles: (centre in turns, half width, depth)
            static constexpr double kCav[4][3] = {{0.20, 0.10, 1}, {0.72, 0.10, 1}, {0.40, 0.05, 0.6}, {0.57, 0.05, 0.6}};
            double dip = 0; const double tu = th / qs2::kTau;
            for (const auto& c : kCav) {
                double d = std::fabs(tu - c[0]); d = std::min(d, 1 - d);
                if (d < c[1]) dip = std::max(dip, c[2] * (0.5 + 0.5 * std::cos(qs2::kPi * d / c[1])));
            }
            v.cav += (dip - v.cav) * (8 / (0.08 * sr));
            for (int k = 0; k < qs2::kDr; k++) {
                v.drW[k] += ((k < N ? 1.0 : 0.0) - v.drW[k]) * 0.02;   // Ripples: a band fades in or out over about 8 ms
                if (v.drW[k] < 1e-5 && k >= N) { v.drW[k] = 0; v.drA[k] = 0; continue; }
                const double f = fd * (k + 1) * (1 + 0.003 * std::sin(1.7 * k)), Q = std::min(100.0, 60.0 + 8 * k);
                if (reset) { v.dr[k].set(std::min(f, 0.45 * sr), Q, sr); v.drNorm[k] = qs2::bandNorm(f, Q, sr) * qs2::fadeTop(f, sr) * qs2::fadeLow(f) / (k + 1); }
                v.drPh[k] += qs2::kTau * 0.07 * (1 + 0.37 * k) * dtg;
                const double rip = 0.55 + 0.45 * std::sin(v.drPh[k]);
                const double sw = 1 - scanA * 0.75 * (0.5 - 0.5 * std::cos(th - qs2::kTau * k / std::max(1, N)));
                const double hollow = 1 - cavA * v.cav * (k < 2 ? 0.95 : 0.5);
                v.drA[k] = v.drW[k] * rip * sw * hollow * v.drNorm[k];
            }
            // Moan: a band between the drone's pitch and the top of the stack, led by the direction and a slow random value
            if (tk % 2400 == 1) v.moanT = v.nz2.next();
            v.moanW += (v.moanT - v.moanW) * (8 / (0.6 * sr));
            if (reset) {
                const double hi = std::min(2.6, std::log2((double)std::max(1, N)) + 0.2);
                const double pos = qs2::clampd(0.5 + 0.35 * std::sin(2 * th + 0.7) + 0.15 * v.moanW, 0, 1);
                v.moan.set(std::min(0.4 * sr, fd * std::exp2(hi * pos)), 7, sr);
                double s2 = 0; for (int k = 0; k < N; k++) s2 += 1.0 / ((k + 1.0) * (k + 1.0));
                v.drF = 0.8 / std::sqrt(std::max(1e-9, s2));   // the stack's level: the bands add as powers of their own levels
            }
        }
        const double x = v.nz2.next();
        double sum = 0;
        for (int k = 0; k < qs2::kDr; k++) { if (v.drA[k] == 0 && v.drW[k] == 0) continue; sum += v.dr[k].tick(x) * v.drA[k]; }
        const double mo = v.moan.tick(sum);
        const double d = (sum * (1 - 0.3 * moanA) + 1.5 * moanA * mo) * g * v.vel * v.drF;
        M += d; S += d * 0.7 * scanA * std::sin(v.scan);
    }

    // ---- Disk (G3, QS1 run 2, docs/quasar-dsp.md 6): the accretion disk. Rings from Inner edge (the note) to Outer edge
    //      at Kepler's pitch (f ~ r^-3/2), rings below hearing silent; Heat the real thin-disk profile at 60 %; Viscosity
    //      the band width and turbulence carried inward (a swell far out rides on every ring inside it); the rings lean
    //      left and right in turn; Flicker the slow quasi-periodic pulse (Q about 10, with its second harmonic); Fifth the
    //      measured 3:2 pair an octave and a twelfth below the note (the lower one stronger); Hot spots knots at the note /
    //      (k + 1), their tone the real light curve (Doppler factor^4), swept and beamed by Tilt as they circle
    void disk(V& v, bool grid, double fN, double g, double heat, double flick, double fifthA, double visc, double tilt, double& M, double& S) {
        const double sr = sr_;
        const int spots = nSpots_;
        if (grid) {
            const double dtg = 8 / sr, frate = std::max(0.1, p("dfrate"));
            const long tk = ++v.dkT;
            const bool reset = (tk & 7) == 1 || v.dkF != fN;
            if (reset) {
                const double rin = p("din"), rout = std::max(rin * 1.2, p("dout")), Q = 3 + 40 * (1 - visc), pw = heat * (0.5 / 0.6);
                double mx = 1e-9;
                for (int j = 0; j < qs2::kDk; j++) {
                    const double x = std::pow(rout / rin, (double)j / (qs2::kDk - 1)), xp = std::pow(x, -1.5), f = fN * xp;
                    v.dk[j].set(std::max(20.0, std::min(f, 0.45 * sr)), Q, sr);
                    v.dkNorm[j] = qs2::bandNorm(f, Q, sr) * qs2::fadeTop(f, sr) * qs2::fadeLow(f);
                    v.dkLev[j] = std::pow(x, -pw) * std::sqrt(1 - 0.88 / std::sqrt(x)); mx = std::max(mx, v.dkLev[j]);
                    v.dkRate[j] = std::max(0.5, 60 * xp);
                }
                for (int j = 0; j < qs2::kDk; j++) v.dkLev[j] *= v.dkNorm[j] / (mx * 3.2);
                for (int q = 0; q < 2; q++) { const double f = q ? v.fFi1 : v.fFi0; v.fifth[q].set(std::min(f, 0.45 * sr), 60, sr); v.fiNorm[q] = qs2::bandNorm(f, 60, sr) * qs2::fadeTop(f, sr) * qs2::fadeLow(f) * (q ? 0.7 : 1.0) * 0.5; }
                v.dkF = fN;
            }
            // turbulence carried inward: from the outer ring in, each ring's slow random swell multiplies every ring inside it
            double m = 1;
            for (int j = qs2::kDk - 1; j >= 0; j--) {
                v.dkTbC[j] += dtg * v.dkRate[j];
                if (v.dkTbC[j] >= 1) { v.dkTbC[j] -= 1; v.dkTbT[j] = v.nz2.next(); }
                v.dkTb[j] += (v.dkTbT[j] - v.dkTb[j]) * std::min(1.0, 4 * dtg * v.dkRate[j]);
                m = qs2::clampd(m * (1 + 0.35 * visc * v.dkTb[j]), 0.2, 2);
                v.dkA[j] = v.dkLev[j] * m;
            }
            // Flicker: the rate takes a new value (within 18 %) every two cycles and glides there over one cycle
            v.flkW -= dtg;
            if (v.flkW <= 0) { v.flkT = 1 + 0.18 * v.nz2.next(); v.flkW = 2 / frate; }
            v.flkR += (v.flkT - v.flkR) * std::min(1.0, dtg * frate);
            v.flk += qs2::kTau * frate * v.flkR * dtg; if (v.flk > qs2::kTau) v.flk -= qs2::kTau;
            const double q = 0.5 + 0.5 * (0.85 * std::sin(v.flk) + 0.25 * std::sin(2 * v.flk + 1));
            v.dkFl = 1 - flick * qs2::clampd(q, 0, 1);
            // hot spots: spot k on the orbit with k + 1 times the inner edge's period; its speed toward you from Tilt
            const double st = std::sin(tilt), sv = std::min(1.0, std::sqrt(st * st + 0.09));
            for (int k = 0; k < spots && k < qs2::kSp; k++) {
                const double b = 0.408248 * std::cbrt(1.0 / (k + 1)) * sv, b1 = (1 - b) * (1 - b), r4 = (1 - b) / (1 + b);
                v.spB[k] = b;
                v.spMean[k] = b1 * b1 * (1 + 1.5 * b * b) / std::pow(1 - b * b, 3.5);
                v.spSc[k] = 2 / (1 - r4 * r4 * r4 * r4);
                v.spOrb[k] += qs2::kTau * frate / (8.0 * (k + 1)) * dtg; if (v.spOrb[k] > qs2::kTau) v.spOrb[k] -= qs2::kTau;
                const double cs = std::cos(v.spOrb[k]), tune = 0.5 * (1 + std::sqrt(1 - b * b));
                const double f = std::min(0.45 * sr, fN / (k + 1) * tune / (1 - b * cs)), beam = (1 - b) / (1 - b * cs);
                v.spA[k] = 0.22 * beam * beam * qs2::fadeTop(f, sr); v.spPan[k] = std::sin(v.spOrb[k]);
                const double mm = 1 / std::max(1e-9, std::sqrt(v.spZr[k] * v.spZr[k] + v.spZi[k] * v.spZi[k]));
                v.spZr[k] *= mm; v.spZi[k] *= mm;
                v.spCr[k] = std::cos(qs2::kTau * f / sr); v.spCi[k] = std::sin(qs2::kTau * f / sr);
            }
        }
        const double x = v.nz2.next(), F = v.dkFl;
        double sum = 0, sd = 0;
        for (int j = 0; j < qs2::kDk; j++) { const double y = v.dk[j].tick(x) * v.dkA[j]; sum += y; sd += (j & 1) ? -y : y; }
        double mid = sum * F, side = 0.35 * sd * F;
        if (fifthA > 0) { double fi = 0; for (int q = 0; q < 2; q++) { fi += v.fifth[q].tick(x) * v.fiNorm[q]; } mid += fifthA * fi * (0.6 + 0.4 * F); }
        for (int k = 0; k < spots && k < qs2::kSp; k++) {
            const double zr = v.spZr[k] * v.spCr[k] - v.spZi[k] * v.spCi[k], zi = v.spZr[k] * v.spCi[k] + v.spZi[k] * v.spCr[k];
            v.spZr[k] = zr; v.spZi[k] = zi;
            const double b = v.spB[k]; double u = (1 - b) / (1 - b * zr); u *= u; u *= u;   // the knot's light over one orbit
            const double wv = (u - v.spMean[k]) * v.spSc[k];
            mid += v.spA[k] * wv; side += v.spA[k] * wv * v.spPan[k];
        }
        M += mid * g * v.vel; S += side * g * v.vel;
    }

    // ---- G4 Events (Fate Event), QS1 run 3 (docs/quasar-dsp.md 8): one gesture per note from a real process; adds its own sound
    //      to M and S and returns the envelope Matter, Drone and Disk follow. The Binary's path knobs shape every Event: Spiral
    //      time = its length T, Start = how many octaves its pitch travels S, Curve (Evaporation), Tilt = the viewing angle.
    //      Pitch and level on the 8-frame grid, the level ramped; 3 ms fade-in.
    //   Tidal disruption  the fall-back glow: tau = 171 x, level tau^(-5/3) exp(5/3 (1 - 1/tau)) (rises in T/171 to 1, then the
    //                     t^(-5/3) tail, -60 dB at T); its pitch follows the glow: note x level^(1/4) (one octave per 24 dB);
    //                     a noise burst decaying in 6 T / 171 (3 to 60 ms); the Ring is struck at once (our addition)
    //   Flare             a hot spot sinking S octaves up to the note (even climb), circling exactly 5 times, its turn rate rising
    //                     with the pitch; Doppler and beaming from its speed (Kepler) and Tilt; its tone the knot's light curve;
    //                     at the end it falls in and the hole rings
    //   Jet               the beam speeds up along the axis (rapidity S ln2 (1 - e^(-x/0.3))): the beam at d1 = 1 / (cosh w -
    //                     sinh w cos Tilt), its twin at d2 (+ instead of -); head-on the beam in the middle, from the side the two
    //                     beams left and right
    //   Evaporation       Hawking: the path u^(1/3) from S octaves below to the note at exactly T (Curve toward an even climb),
    //                     level 2^(-2 o) (12 dB per octave), a flash at the end and no ring after it (nothing is left)
    double eventLayer(V& v, bool grid, double fN, double tilt, double& M, double& S) {
        const double sr = sr_, t = (double)v.n, x = t / v.Tev, xc = std::min(1.0, x), Sv = v.evS;
        if (grid || v.n == 0) {
            double f = fN, a = 0;
            switch (v.ev) {
                case qs2::EvTidal: {
                    const double tau = 171 * x;
                    a = (x < 1.05 && tau > 1e-3) ? std::pow(tau, -5.0 / 3) * std::exp((5.0 / 3) * (1 - 1 / tau)) : 0;
                    f = fN * std::pow(std::max(a, 0.001), 0.25);
                    break;
                }
                case qs2::EvFlare: {
                    const double o = Sv * (1 - xc), r = qs2::clampd(x / 0.15, 0, 1);
                    a = x < 1 ? r * r * (3 - 2 * r) * (0.4 + 0.6 * x) : 0; f = fN * std::exp2(-o);
                    const double st = std::sin(tilt), sv = std::min(1.0, std::sqrt(st * st + 0.09));
                    const double b = qs2::clampd(0.408 * std::exp2(-o / 3) * sv, 0.01, 0.6), b1 = (1 - b) * (1 - b), r4 = (1 - b) / (1 + b);
                    v.evB = b; v.evMean = b1 * b1 * (1 + 1.5 * b * b) / std::pow(1 - b * b, 3.5); v.evSc = 2 / (1 - r4 * r4 * r4 * r4);
                    break;
                }
                case qs2::EvJet: {
                    a = x < 1.5 ? std::exp(-4 * x) : 0;
                    const double wS = Sv * 0.6931471805599453, w = wS * (1 - std::exp(-x / 0.3)), ct = std::cos(tilt), ch = std::cosh(w), sh = std::sinh(w);
                    v.evD1 = 1 / (ch - sh * ct); v.evD2 = 1 / (ch + sh * ct);
                    const double dmax = ct < std::tanh(wS) ? 1 / std::max(1e-6, std::sin(tilt)) : 1 / (std::cosh(wS) - std::sinh(wS) * ct);
                    v.evG1 = std::min(1.0, v.evD1 / std::max(1.0, dmax)); v.evG2 = std::min(1.0, v.evD2 / std::max(1.0, dmax));
                    f = fN * v.evD1;
                    break;
                }
                case qs2::EvEvap: {
                    const double u = 1 + (1 - xc) * (std::exp2(3 * Sv) - 1);
                    double o = std::log2(u) / 3; o += curve_ * (Sv * (1 - xc) - o);
                    a = x < 1 ? std::exp2(-2 * o) : 0; f = fN * std::exp2(-o);
                    break;
                }
                default: break;
            }
            v.evF = std::min(f, 0.45 * sr);
            v.evAt = a; v.evAd = (a - v.evA) / 8;
            if (v.ev == qs2::EvTidal) { v.evBp2.set(v.evF, 8, sr); v.evN2 = qs2::bandNorm(v.evF, 8, sr); }
            else if (v.ev == qs2::EvJet) { const double fc = std::min(2 * f, 0.45 * sr); v.evBp.set(fc, 2, sr); v.evN1 = qs2::bandNorm(fc, 2, sr) * qs2::fadeTop(2 * f, sr * 1.1); }
            else if (v.ev == qs2::EvEvap) { const double fc = std::min(1.5 * f, 0.45 * sr); v.evBp.set(fc, 3, sr); v.evN1 = qs2::bandNorm(fc, 3, sr); }
            else if (v.ev == qs2::EvFlare) { v.evBp2.set(v.evF, 6, sr); v.evN2 = qs2::bandNorm(v.evF, 6, sr); }
        }
        v.evA += v.evAd; if ((v.evAd < 0 && v.evA < v.evAt) || (v.evAd > 0 && v.evA > v.evAt)) v.evA = v.evAt;
        const double fin = t < 0.003 * sr ? 0.5 - 0.5 * std::cos(qs2::kPi * t / (0.003 * sr)) : 1;   // 3 ms in: no click
        const double A = v.evA * fin, g = 0.5 * v.vel;
        double f = v.evF;
        double mid = 0, side = 0, env = A;
        switch (v.ev) {
            case qs2::EvTidal: {
                const double nz = v.nz2.next();
                const double burst = t < 8 * v.evTb ? v.evBp.tick(nz) * v.evN1 * std::exp(-t / v.evTb) * fin : 0;
                mid = 0.8 * burst + A * (0.6 * std::sin(qs2::kTau * v.evPh) * qs2::fadeTop(f, sr) + 0.4 * v.evBp2.tick(nz) * v.evN2);
                side = 0.3 * burst * std::sin(qs2::kTau * 0.37 * t / sr);
                break;
            }
            case qs2::EvFlare: {
                // the slow circle: 5 turns, the turn rate rising with the pitch; Doppler and beaming as the Disk's knots (6.4)
                v.evTh += qs2::kTau * v.evCt * (f / std::max(1e-9, fN)); v.evTn += v.evCt * (f / std::max(1e-9, fN)); if (v.evTh > qs2::kTau) v.evTh -= qs2::kTau;
                const double b = v.evB, cs = std::cos(v.evTh), tune = 0.5 * (1 + std::sqrt(1 - b * b)), beam = (1 - b) / (1 - b * cs);
                f = std::min(0.45 * sr, f * tune / (1 - b * cs));
                const double endF = qs2::clampd((v.Tev - t) / (0.015 * sr), 0, 1), e = 0.5 - 0.5 * std::cos(qs2::kPi * endF);
                const double c = std::cos(qs2::kTau * v.evPh); double u = (1 - b) / (1 - b * c); u *= u; u *= u;   // the knot's light over one turn
                const double sig = 0.5 * (u - v.evMean) * v.evSc * qs2::fadeTop(4 * f, sr) + 0.3 * v.evBp2.tick(v.nz2.next()) * v.evN2;
                mid = A * e * beam * beam * sig; side = mid * std::sin(v.evTh);
                env = A * e;
                break;
            }
            case qs2::EvJet: {
                const double boost = 0.5 + std::cos(tilt), dt = std::min(0.45, f / sr), f2 = std::min(0.45 * sr, fN * v.evD2), dt2 = std::min(0.45, f2 / sr);
                const double sL = 2 * v.evPh - 1 - dsp::blep(v.evPh, std::min(0.45, dt * 1.005)), sR = 2 * v.evPh2 - 1 - dsp::blep(v.evPh2, std::min(0.45, dt / 1.005));
                const double tw = (2 * v.evPh3 - 1 - dsp::blep(v.evPh3, dt2)) * qs2::fadeTop(f2, sr);
                const double top = qs2::fadeTop(f * 1.005, sr), nz = v.evBp.tick(v.nz2.next()) * v.evN1, jt = 0.5 * (sL + sR) * top;
                mid = A * (0.35 * (jt * v.evG1 + tw * v.evG2) * (0.7 + 0.3 * boost) + 0.5 * boost * v.evG1 * nz);
                side = A * 0.35 * (0.5 * (sL - sR) * top * v.evG1 + 0.7 * std::sin(tilt) * (jt * v.evG1 - tw * v.evG2));
                v.evPh2 += f / 1.005 / sr; if (v.evPh2 >= 1) v.evPh2 -= 1;
                v.evPh3 += f2 / sr; if (v.evPh3 >= 1) v.evPh3 -= 1;
                v.evPh += f * 0.005 / sr;   // with the line below: f x 1.005
                v.jet = A * boost * v.evG1;
                break;
            }
            case qs2::EvEvap: {
                const double endF = qs2::clampd((v.Tev - t) / (0.003 * sr), 0, 1), e = 0.5 - 0.5 * std::cos(qs2::kPi * endF);
                const double nz = v.nz2.next();
                mid = A * e * (0.5 * std::sin(qs2::kTau * v.evPh) * qs2::fadeTop(f, sr) + 0.5 * (0.3 + 0.7 * xc) * v.evBp.tick(nz) * v.evN1);
                if (t >= v.Tev && t < v.Tev + 0.08 * sr) {   // the flash: a white burst, 0.5 ms in, gone in about 30 ms
                    const double uu = t - v.Tev;
                    v.flash = std::min(1.0, uu / (0.0005 * sr)) * std::exp(-uu / (0.008 * sr));
                    mid += 0.7 * v.flash * nz; side += 0.3 * v.flash * v.nz.next();
                } else v.flash = 0;
                env = A * e;
                break;
            }
            default: break;
        }
        v.evPh += f / sr; if (v.evPh >= 1) v.evPh -= 1;
        M += g * mid; S += g * side;
        return env;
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
        // task API: the hole's Doppler, Width and Dim glide here like Quasar's own knobs (a step jumped the Fate's pitch, level and place)
        sDop_.t = hs.dopp; sWid_.t = hs.swid; sDim_.t = hs.dim;
        for (int i = 0; i < n; i++) {
            const double gB = gBin_.tick(), gR = gRng_.tick(), gM = gMat_.tick(), gS = gSub_.tick(), gNz = gNoi_.tick();
            const double tilt = sTilt_.tick(), harm = sHarm_.tick(), wave = sWave_.tick(); sEcc_.tick();   // Eccentric: read at the note-on
            sTune_.tick(); const double cut = sCut_.tick(), res = sRes_.tick(), pos = sPos_.tick(), warp = sWarp_.tick();
            const double pm = pitchMod(sr);
            const double kDop = sDop_.tick(), kWid = sWid_.tick(), kDim = sDim_.tick();   // task API
            const bool grid = ((frame_ + i) & 7) == 0;
            const double ci = std::cos(tilt), aP = (1 + ci * ci) / 2, aX = ci;   // the two polarisations seen at Tilt
            const bool matOn = gM + gS + gNz > 1e-7;
            const double gDr = gDrn_.tick(), gDk = gDsk_.tick(), scanA = sScan_.tick(), moanA = sMoan_.tick(), cavA = sCav_.tick();
            const double heat = sHeat_.tick(), flick = sFlick_.tick(), fifthA = sFifth_.tick(), visc = sVisc_.tick();
            const bool drOn = gDr > 1e-7, dkOn = gDk > 1e-7;
            double oL = 0, oR = 0; bool anyNow = false;
            for (V& v : v_) {
                if (!v.on) continue;
                any = anyNow = true;
                const double t = (double)v.n;
                // ---- the Fate's pitch, level and place ----
                double fateSt = 0, fateG = 1, pan = 0;
                if (v.fate == Orbit) {   // QS1 run 3 (docs/quasar-dsp.md 9.1): steady while held; on the fall the orbit decays by the inspiral law
                    double P = orbitSec;
                    if (t >= v.tFall) { const double y = qs2::clampd((t - v.tFall - v.holdN) / v.fallN, 0, 1); P = std::max(0.025, orbitSec * std::pow(std::max(0.0, 1 - hs.insp / 100 * y), 0.375)); }
                    v.th += v.dir * qs2::kTau / (P * sr); if (v.th > qs2::kTau) v.th -= qs2::kTau; if (v.th < 0) v.th += qs2::kTau;
                    const double c = std::cos(v.th), st = std::sin(tilt), sv = std::min(1.0, std::sqrt(st * st + 0.09));
                    const double b = std::min(0.6, 0.5 * kDop / 100 * sv * std::cbrt(orbitSec / P)), tune = 0.5 * (1 + std::sqrt(1 - b * b)), bm = (1 - b) / (1 - b * c);
                    fateSt = 12 * std::log2(tune / (1 - b * c));   // Doppler: the average pitch stays on the note
                    fateG = bm * bm;                               // beaming: louder coming toward you
                    v.fSt = fateSt;
                    pan = std::sin(v.th) * std::min(1.0, kWid / 100);
                } else if (v.fate == Flyby) {   // QS1 run 3 (9.2): a parabola, Barker's equation solved exactly, on the 8-frame grid
                    if (grid || v.n == 0) {
                        const double We = 12 / std::sqrt(std::max(0.05, hs.bend) / 1.5), W = We * (2 * t / std::max(1.0, v.Tf) - 1);
                        auto Dof = [](double w) { const double y = std::cbrt(1.5 * w + std::sqrt(2.25 * w * w + 1)); return y - 1 / y; };
                        const double D = Dof(W), De = Dof(We), Le = 1 / (1 + De * De);
                        const double Lf = std::max(0.0, (1 / (1 + D * D) - Le) / (1 - Le));
                        const double k = 1 - std::exp2(-std::min(hs.shift, 12.0) / 12), b = kDop / 100 * 0.5 * std::sqrt(k);
                        v.fSt = 12 * std::log2(std::max(1e-3, (1 - k * Lf) / (1 + 2 * b * D * Lf)));
                        v.fG = 1 - 0.8 * kDim / 100 * Lf;
                        v.fPan = v.dir * D / std::sqrt(1 + D * D) * std::min(1.0, kWid / 100);
                    }
                    fateSt = v.fSt; fateG = v.fG; pan = v.fPan;
                }

                // ---- the note's frequency (glide, Tune and Fine, bend and vibrato, the Fate's pitch) ----
                if (const KeyGlide* kg = keyGlide(); kg && v.semi != v.tgt) kg->go(v.kp, v.semi, v.tgt, v.cGl, keySoft(1 / sr_));
                else if (v.semi != v.tgt) { v.semi += (v.tgt - v.semi) * v.cGl; if (std::fabs(v.semi - v.tgt) < 1e-6) v.semi = v.tgt; }
                if (grid || v.n == 0) {
                    const double f = freqOf(v.semi, fateSt, pm);
                    if (v.ringStarted && std::fabs(f - v.fN) > 1e-9 * f) retuneRing(v, f / v.fStrike);
                    v.fN = f;
                    if (real_) {   // Real scale: each generator's own real pitch (dsp 11), the keys transposing from middle C
                        v.fDk = f * diskR_; v.fFi0 = f * fifR_[0]; v.fFi1 = f * fifR_[1];
                        v.fDr = dsp::mtof(v.semi + 0.3506 + fateSt) * pm;   // the Perseus wave: every B flat a whole number of octaves above it
                        v.fEv = v.ev == qs2::EvFlare ? v.fDk : v.ev == qs2::EvEvap ? f * evapR_ : f;
                    } else { v.fDk = v.fDr = v.fEv = f; v.fFi0 = f / 3; v.fFi1 = f / 2; }
                    if (matOn) { v.f.set(cut, 0.7071 + res * res * 14, sr); const double H = 0.45 * sr / std::max(1.0, f); int l = 0; while (l < qs2wt::NL - 1 && (256 >> l) > H) l++; v.lvl = l; }
                }
                const double fN = v.fN;
                double M = 0, S = 0;
                // ---- Binary: the inspiral, then (Fate Merge, Ring on) the same carrier rings as the 2,2,0 tone (docs/quasar-dsp.md 1, 3) ----
                if (v.carOn) {
                    double lev, gC;
                    if (v.n < v.mergeN) {
                        if (grid || v.n == 0) {
                            const double u = 1 + (v.T - t) / v.tauE;
                            double o = 0.375 * std::log2(u);                          // octaves below the merge
                            o += curve_ * (v.span * (1 - t / v.T) - o);                // Curve: toward an even climb in octaves
                            v.s8 = std::exp2(-std::max(0.0, o) / 3);
                            v.fBin = v.kap * fN * v.s8 * v.s8 * v.s8; v.ampB = v.s8 * v.s8;   // level ~ f^(2/3)
                            if (v.e0 > 0) {   // Peters: the orbit rounds off; two Newton steps from the last value
                                const double target = v.L0 + (v.span - std::max(0.0, o)) * 0.6931471805599453;
                                double e = v.ecc;
                                for (int k = 0; k < 2; k++) e = qs2::clampd(e - (qs2::petersL(e) - target) / qs2::petersLd(e), 1e-4, 0.9);
                                v.ecc = e;
                            }
                        }
                        lev = v.ampB; gC = gB * 0.7;
                    } else {
                        const double dt = t - v.mergeN;
                        if (grid || v.n == v.mergeN) {   // the pitch climbs the last stretch to the note in the ring's own time
                            const double k4 = v.kap * v.kap * v.kap * v.kap;
                            v.fBin = dt < 6 * v.tauG ? fN * std::pow(k4 + (1 - k4) * std::tanh(dt / v.tauG), 0.25) : fN;
                            v.ecc *= std::exp(-8 / v.tauX);
                            if (v.ecc < 1e-4) v.ecc = 0;
                        }
                        if (v.carRing) {   // level and slope go on from the spiral, round over, then decay as the ring
                            lev = (1 + v.s0 * v.xR) * v.eR; v.xR += 1 / v.tau220; v.eR *= v.dR;
                            gC = gR * 0.7 * v.stG + (gB * 0.7 - gR * 0.7 * v.stG) * v.eX;
                        } else { lev = 1; gC = gB * 0.7 * v.eX; }   // Ring off: the carrier fades out in tau_x
                        v.eX *= v.dX;
                        if (v.n == v.mergeN && v.carRing) strike(v, fN, true);
                        if ((v.carRing ? lev * v.stG : v.eX) < 1e-5) v.carOn = false;
                    }
                    // the orbit (Kepler): the wave is at twice the orbit; the two polarisations of an eccentric orbit (1.2)
                    const double e = v.ecc, phi = qs2::kTau * v.ph, c1 = std::cos(phi), s1 = std::sin(phi);
                    const double ke = e > 0 ? (1 + e * c1) * (1 + e * c1) / std::pow(1 - e * e, 1.5) : 1;
                    const double fInst = std::min(v.fBin * ke, 0.45 * sr);
                    v.ph += 0.5 * fInst / sr; if (v.ph >= 1) v.ph -= 1;
                    const double s2 = 2 * s1 * c1, c2 = c1 * c1 - s1 * s1, s3 = s2 * c1 + c2 * s1, c3 = c2 * c1 - s2 * s1, s4 = 2 * s2 * c2, c4 = c2 * c2 - s2 * s2;
                    const double cc = ci * ci;
                    double plus = aP * (c2 + e * (1.25 * c1 + 0.25 * c3)) + (1 - cc) * (e / 4) * c1;
                    double cross = aX * (s2 + e * (1.25 * s1 + 0.25 * s3));
                    // the higher wave modes and the unequal masses' tones (1.4): Harmonics 20 % = the real strength
                    const double K = 5 * harm, sv = std::sqrt(1 - cc + 0.09), vv = v.s8 * (v.n < v.mergeN ? 1 : 1 / std::max(1e-9, v.s8));
                    if (K > 0) {
                        const double fo = qs2::fadeTop(0.5 * fInst, sr), f3 = qs2::fadeTop(1.5 * fInst, sr), f4 = qs2::fadeTop(2 * fInst, sr);
                        const double h1 = K * v.delta * v.vpk * sv * vv * fo, h3 = -K * 1.125 * v.delta * v.vpk * sv * vv * f3, h4 = -K * (4.0 / 3) * (1 - 3 * v.nu) * v.vpk * v.vpk * sv * sv * vv * vv * f4;
                        plus += h1 * (5 + cc) / 8 * c1 + h3 * aP * c3 + h4 * aP * c4;
                        cross += h1 * 0.75 * ci * s1 + h3 * aX * s3 + h4 * aX * s4;
                    }
                    if (wave > 0) {   // toward a bright wave: a band-limited saw on the same phase
                        const double dt = std::min(0.45, fInst / sr);
                        double p2 = 2 * v.ph; p2 -= std::floor(p2); double p2q = p2 + 0.25; if (p2q >= 1) p2q -= 1;
                        p2 += 0.25; if (p2 >= 1) p2 -= 1;
                        const double saw = -(2 * p2 - 1 - dsp::blep(p2, dt)), sawq = -(2 * p2q - 1 - dsp::blep(p2q, dt));
                        plus += wave * (aP * sawq - plus); cross += wave * (aX * saw - cross);   // T5 (dsp 16): the saw at gain 1.0
                    }
                    const double ge = (1 - e * e) / (1 + 1.5 * e);   // the close passes peak at the round orbit's level
                    const double fin = t < v.fiN ? 0.5 - 0.5 * std::cos(qs2::kPi * t / v.fiN) : 1;   // the note-on fade: one starting period
                    const double amp = gC * v.vel * lev * ge * fin;
                    M += amp * plus; S += amp * cross;
                    v.rLv = v.n >= v.mergeN ? gR * lev * v.stG : 0;
                }
                // ---- Ring: struck by the note, or its other modes at the merge ----
                if (v.ringOn && !v.ringStarted && !v.carRing && v.n >= v.ringN) strike(v, fN, false);
                if (v.ringStarted && v.nModes) {
                    const double a = gR * v.vel * 0.7, dtr = t - (v.carRing ? v.mergeN : v.ringN);
                    double mid = 0, side = 0, lv = 0;
                    for (int m = 0; m < v.nModes; m++) {
                        const double zr = v.zr[m] * v.cr[m] - v.zi[m] * v.ci[m], zi = v.zr[m] * v.ci[m] + v.zi[m] * v.cr[m];
                        v.zr[m] = zr; v.zi[m] = zi;
                        const double fd = dtr < v.rfN[m] ? 0.5 - 0.5 * std::cos(qs2::kPi * dtr / v.rfN[m]) : 1;
                        mid += fd * zi; side -= fd * zr;
                        lv = std::max(lv, zr * zr + zi * zi);
                    }
                    M += a * aP * mid; S += a * aX * side;
                    if (!v.carRing) v.rLv = gR * std::sqrt(lv);
                    if (lv < 1e-14 && dtr > 64) v.nModes = 0;   // rung out
                }
                const double M0 = M, S0 = S;   // G4: what follows (Matter, Drone, Disk) sounds under an Event's envelope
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
                if (drOn) drone(v, grid, v.fDr, gDr, scanA, moanA, cavA, M, S);
                if (dkOn) disk(v, grid, v.fDk, gDk, heat, flick, fifthA, visc, tilt, M, S);
                if (t < 0.002 * sr) {   // T5 (dsp 15 b): the 2 ms fade-in only on Matter, Drone and Disk (Binary, Ring, Events keep their own)
                    const double fi = (t + 1) / (0.002 * sr); M = M0 + (M - M0) * fi; S = S0 + (S - S0) * fi;
                }
                if (v.ev > qs2::EvMerge) { double Me = 0, Se = 0; const double eo = eventLayer(v, grid, v.fEv, tilt, Me, Se); M = M0 + (M - M0) * eo + Me; S = S0 + (S - S0) * eo + Se; }
                // ---- the voice's level: the Fate, its own fall into the hole, linger, escape, steal ----
                double env = fateG;
                bool done = false;
                if (t >= v.tFall) {
                    const double u = (t - v.tFall - v.holdN) / v.fallN;
                    if (u >= 1) { done = true; env = 0; }
                    else if (u > 0) { const double r = hole_ ? hole_->shape(u, pa) : 1 - u; env *= std::pow(std::max(0.0, r), pe); }
                }
                if (t >= v.lingerAt) { v.lingerG *= lingerC; env *= v.lingerG; if (v.lingerG < 1e-5) done = true; }
                if (t >= v.endEsc) { v.escG *= std::exp(std::log(1e-5) / (std::max(0.02, 0.3 * v.Tf / sr) * sr)); env *= v.escG; if (v.escG < 1e-5) done = true; }
                if (v.fate == Merge && v.binOn && t > v.mergeN && !v.carOn && !v.nModes && !matOn && !drOn && !dkOn) done = true;   // rung out, nothing left
                if (!v.binOn && !v.ringOn && !matOn && !drOn && !dkOn && v.fate == Merge) done = true;
                if (v.ev > qs2::EvMerge && t > v.Tev + 0.1 * sr && v.flash < 1e-6 && !v.nModes && (t >= v.ringN + v.xfN || !v.ringOn) && v.evA < 1e-6) done = true;   // the event is over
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
    explicit Quasar(int) {}   // a bare object for index(): params() only
    int fate_ = Merge, fateA_ = Merge, fateB_ = Merge, eventA_ = qs2::EvMerge, eventB_ = qs2::EvMerge, eventNow_ = qs2::EvMerge; bool hasFateB_ = false, hasEventB_ = false;
    std::string bsyncA_ = "Free", bnoteA_ = "1/1", bsyncB_, bnoteB_; const std::string* bsync_ = &bsyncA_; const std::string* bnote_ = &bnoteA_;
    std::vector<double> bv_, eff_;   // State B's numbers (NaN = not set) and the knobs after Morph, in params() order
    int nRip_ = 4, nSpots_ = 0; double curve_ = 0;
    bool real_ = false; double realF_ = 440, realT_ = 1, realTs_ = 1, diskR_ = 1, fifR_[2] = {1.0 / 3, 0.5}, evapR_ = 1; int realOct_ = 0;
    std::shared_ptr<const qs2wt::Table> tab_, tabA_, tabB_, sub_;   // sub_: the Basic table's sine (frame 0), made in the constructor
    RenderContext ctx_;
    std::unique_ptr<bh2::BlackHole> hole_;
    JValue holeJ_;
    std::vector<float> zeros_;
    bh2::S sDef_;
    dsp::Smooth gBin_, gRng_, gMat_, gSub_, gNoi_, sTilt_, sHarm_, sWave_, sEcc_, sTune_, sCut_, sRes_, sPos_, sWarp_;
    dsp::Smooth sDop_, sWid_, sDim_;   // task API
    dsp::Smooth gDrn_, gDsk_, sScan_, sMoan_, sCav_, sHeat_, sFlick_, sFifth_, sVisc_;
    unsigned long long frame_ = 0; long idle_ = 0; bool skip_ = false; unsigned long age_ = 0; double lastSemi_ = -1;
};

REGISTER_AL_INSTRUMENT("quasar", Quasar);
// for quasar_check only (task QS2 T3): QS1 run 3's numbers read from a live Quasar (see Quasar::probe)
double qs2Probe(Instrument* I, int k) { const Quasar* q = dynamic_cast<const Quasar*>(I); return q ? q->probe(k) : 0; }

}  // namespace inst
}  // namespace al
