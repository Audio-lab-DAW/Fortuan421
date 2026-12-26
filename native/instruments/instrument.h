// The native instruments' interface and registry (task NB2, lane NB2: native/instruments/).
//
// An instrument takes notes and writes a stereo block. Notes land on the exact frame given (offset inside the next
// process() call), so the output does not depend on the block size. Settings use the app's own keys and units
// (the instrument's object in the project: I.cut, I.res, ...), so the bridge can hand the project's JSON to
// setJson() as it is. Nothing here knows about drawing.
//
// Registration: REGISTER_AL_INSTRUMENT("psyb", PsyBass) puts a factory under the app's preset key
// (t.inst.preset). The engine (task NB) looks a track's instrument up with makeInstrument(preset).
#pragma once
#include <cstdint>
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../engine/core/json_value.h"
#include "../engine/core/song_notes.h"

namespace al {
namespace inst {

struct ParamInfo {
    std::string key, label, unit;
    double min, max, def;
    bool main = true;   // a main knob (this week's knobs, N9); false: a fine one
};

// Glide in steps of the key (alengine 1.89): with the setting "gkey" a glide lands only on notes of the song's key on its way, a
// quick run instead of a slide. One place for every instrument with a Glide: the voice keeps gliding as it does (KeyPath is what
// it glides at, hidden), and what sounds is the nearest allowed note there. Off, no instrument comes here.
struct KeyPath { double at, said; };   // of one voice, zero at first; said: what go() left the voice's note at (another number there: a new start)
class KeyGlide {
public:
    // the note that sounds at `now` on the way to tgt; the end of the way is always the note played, in the key or not
    double step(double now, double tgt) const {
        if (std::fabs(now - tgt) < .5) return tgt;
        const double q = SongNotes::snap((int)std::lround(now), notes.at(beat));
        return (now < tgt ? q >= tgt : q <= tgt) ? tgt : q;
    }
    double stepHz(double now, double tgt) const { return now == tgt ? tgt : hz(step(st(now), st(tgt)), tgt); }
    // one step of a glide that a voice keeps in its own number: c is how much of the way it goes, soft how much of the way
    // to the next note (1: at once; less for what would click, a string's or a bell's tuning)
    void go(KeyPath& p, double& note, double tgt, double c, double soft = 1) const {
        if (note != p.said) p.at = note;
        p.at += (tgt - p.at) * c; if (std::fabs(tgt - p.at) < 1e-4) p.at = tgt;
        const double want = step(p.at, tgt);
        note += (want - note) * soft; if (std::fabs(want - note) < 1e-4) note = want;
        p.said = note;
    }
    void goHz(KeyPath& p, double& f, double tgt, double c, double soft) const {
        if (f != p.said) p.at = st(f);
        const double t = st(tgt); double n = st(f);
        p.at += (t - p.at) * c; if (std::fabs(t - p.at) < 1e-4) p.at = t;
        const double want = step(p.at, t);
        n += (want - n) * soft; f = std::fabs(want - n) < 1e-3 ? hz(want, want == t ? tgt : 0) : hz(n, 0);
        p.said = f;
    }
    SongNotes notes; double beat = 0; bool on = false;
private:
    static double st(double f) { return 69 + 12 * std::log2(f / 440); }
    static double hz(double q, double same) { const double f = 440 * std::exp2((q - 69) / 12); return same > 0 && std::fabs(f / same - 1) < 1e-9 ? same : f; }
};

class Instrument {
public:
    Instrument() { ev_.reserve(kMaxEvents); }
    virtual ~Instrument() = default;
    static constexpr size_t kMaxEvents = 1024;

    // ---- control side (not the audio thread unless said) ----
    virtual void prepare(double sampleRate) { sr_ = sampleRate; reset(); }
    virtual const std::vector<ParamInfo>& params() const = 0;
    // a number in the app's units; clamped to the knob's range
    void set(const std::string& key, double v) {
        for (const ParamInfo& p : params())
            if (p.key == key) { v = std::max(p.min, std::min(p.max, v)); vals_[key] = v; quiet_ = 0; changed(key); return; }
        if (key == "og") { outDb_ = std::max(-24.0, std::min(24.0, v)); return; }   // the device's Gain fader, for an instrument with no "og" of its own
        if (key == "gkey") key_.on = v >= .5;
        else if (key == "kp") key_.notes.base = (uint16_t)(((int)v & 0xFFF) ? (int)v & 0xFFF : 0xFFF);   // the song's key moved
        quiet_ = 0; setExtra(key, v);
    }
    // Glide in steps of the key: the notes it may use, from the instrument's settings (scene_load), and the song's beat
    void keyNotes(const JValue& o) { if (o["gkey"].t == JValue::Undefined) return; Params q; q.v = o; key_.notes.read(q); }
    void keyBeat(double beat) { key_.beat = beat; }
    double outDb() const { return outDb_; }
    void setOutDb(double db) { outDb_ = db; }
    // task VE3 (alengine 1.42): a knob's number where it is kept, for the parameter table (engine/core/param_table.h). numRef: the
    // audio thread that owns the instrument asks once (null: the key is not one of params() or has no number yet; set() then
    // does it the first time); setRef then does what set() does with no search and no allocation.
    double* numRef(const std::string& key, double& lo, double& hi) {
        for (const ParamInfo& p : params()) if (p.key == key) { auto it = vals_.find(key); if (it == vals_.end()) return nullptr; lo = p.min; hi = p.max; return &it->second; }
        return nullptr;
    }
    void setRef(double* ref, double lo, double hi, const std::string& key, double v) { v = std::max(lo, std::min(hi, v)); if (*ref != v) quiet_ = 0; *ref = v; changed(key); }
    double get(const std::string& key) const {
        auto it = vals_.find(key);
        if (it != vals_.end()) return it->second;
        for (const ParamInfo& p : params()) if (p.key == key) return p.def;
        return 0;
    }
    virtual void setText(const std::string& key, const std::string& v) { (void)key; (void)v; }
    // a text that may arrive while the song plays, on the audio thread: setText must take it without allocating
    virtual bool liveText(const std::string& key, const std::string& v) const { (void)key; (void)v; return false; }
    // task NI: a sample file the project names (the Sampler's own sample: scene_load reads the file the shell wrote
    // for "sfile", at the engine's rate, and hands both channels here; off the audio thread, before the song plays)
    // task NI run 6: the song's clock, called by the engine before every process(): the song frame of the block's first
    // frame and the song's beat 0 (instruments whose patterns sit on the song's grid, the Fractal, read it)
    virtual void songPos(long frame, double beat0) { (void)frame; (void)beat0; }
    // the same clock in beats, tempo changes counted: the song beat of the block's first frame and the beats a frame lasts.
    // rolling false: the transport stands and only keys played by hand sound (Psy Bass's roll reads it)
    virtual void songBeat(double beat, double beatsPerFrame, bool rolling) { (void)beat; (void)beatsPerFrame; (void)rolling; }
    // true: a note that began before a jump, the loop's wrap or an edit and is still held there is started again, so what the
    // instrument plays by itself from a held note goes on (Psy Bass with Roll on)
    virtual bool chases() const { return false; }
    // an expression lane takes the switches and texts that params() does not list from the track's own instrument (the same
    // class; audio thread, no allocation)
    virtual void follow(const Instrument& main) { (void)main; }
    virtual void setSample(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) { (void)L; (void)R; }
    // task NP 2: zone i's sample of the Sampler's key and velocity zones ("npz" in the project: scene_load reads zone i's
    // file "f" the same way as "sfile" and hands it here, after setJson; built-in zones "b" the Sampler makes itself)
    virtual void setZoneSample(size_t i, std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) { (void)i; (void)L; (void)R; }
    // task NB slice pads: the Drum kit's pad i of type 'smp' (FT-F23's To pads) plays its own file "f" (pads[i].f), read like a zone's
    virtual void setPadSample(size_t i, std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) { (void)i; (void)L; (void)R; }
    // the instrument's object from the project: numbers, booleans and texts by key (instruments with nested
    // settings, the Drum kit's pads, read those themselves)
    virtual void setJson(const JValue& o) {
        for (auto& kv : o.o) {
            if (kv.second.t == JValue::Number) set(kv.first, kv.second.n);
            else if (kv.second.t == JValue::Bool) set(kv.first, kv.second.b ? 1 : 0);
            else if (kv.second.t == JValue::String) setText(kv.first, kv.second.s);
        }
        settle();
    }
    void setTempo(double bpm) { bpm_ = bpm > 1 ? bpm : 120; }

    // ---- audio thread ----
    // events for the next process() call, at frame `offset` of it (0 .. n-1); any order
    // lenFrames: the note's length when it is known (a clip's note), -1 when it is not (played live); instruments
    // that gate to the tempo (Psy Bass) use it
    void noteOn(int offset, int pitch, double vel, long lenFrames = -1) { queue(offset, 1, pitch, vel, lenFrames); }
    void noteOff(int offset, int pitch) { queue(offset, 0, pitch, 0); }
    void allNotesOff(int offset = 0) { queue(offset, 2, 0, 0); }
    // writes n frames (does not add)
    void process(float* L, float* R, int n) {
        if (ev_.empty() && nHeld_ == 0 && outDb_ == outAt_ && quiet_ >= (long)(kRestSec * sr_) && restOn().load(std::memory_order_relaxed)) {
            for (int i = 0; i < n; i++) L[i] = R[i] = 0.f;   // asleep (see restsExact)
            return;
        }
        if (!ev_.empty()) quiet_ = 0;
        int done = 0;
        size_t k = 0;
        while (done < n) {
            while (k < ev_.size() && ev_[k].off <= done) { fire(ev_[k]); k++; }
            int end = n;
            if (k < ev_.size()) end = std::min(n, std::max(done + 1, ev_[k].off));
            renderSpan(L + done, R + done, end - done);
            done = end;
        }
        for (; k < ev_.size(); k++) fire(ev_[k]);   // events past the block: at its end
        ev_.clear();
        if (outDb_ != outAt_ || outG_ != 1.f || !outOn_) {
            const float g = outDb_ == 0 ? 1.f : (float)std::pow(10.0, outDb_ / 20);
            if (!outOn_) { outOn_ = true; outG_ = g; }
            if ((g != 1.f || outG_ != 1.f) && n > 0) {   // glides over the block, so a drag never clicks
                const float d = (g - outG_) / (float)n;
                for (int i = 0; i < n; i++) { const float k = i == n - 1 ? g : outG_ + d * (float)(i + 1); L[i] *= k; R[i] *= k; }
                outG_ = g;
            }
            outAt_ = outDb_;
        }
        if (nHeld_ || !restsExact() || wantsInput()) { quiet_ = 0; return; }
        float pk = 0.f; for (int i = 0; i < n; i++) pk = std::max(pk, std::max(std::fabs(L[i]), std::fabs(R[i])));
        quiet_ = pk < 1e-12f ? quiet_ + n : 0;
    }
    // ---- sleep: with no key down, no event and nothing sounding for kRestSec the instrument is not rendered at all until the
    // next note, controller or knob. true (the default) says that this changes no bit of what comes after: every instrument
    // is checked by tests/rest_check.cpp, and one whose noise or clocks run on while it is silent answers false.
    static constexpr double kRestSec = 3;
    virtual bool restsExact() const { return true; }
    bool asleep() const { return nHeld_ == 0 && quiet_ >= (long)(kRestSec * sr_); }
    void stir() { quiet_ = 0; }
    bool ctl(int kind, int num, double v) { quiet_ = 0; return control(kind, num, v); }   // how the engine sends a controller
    static std::atomic<bool>& restOn() { static std::atomic<bool> on{!std::getenv("AL_REST_OFF")}; return on; }
    // task NB, live notes: a controller for the next process() call (audio thread). kind 1 a MIDI controller (num 1 the
    // mod wheel, 64 sustain; v 0..1), 2 pitch bend (v -1..1), 3 channel pressure (v 0..1). True when the instrument takes
    // it itself (a VST3 plug-in that maps it); false: the engine holds notes for sustain, the rest is not used yet.
    // alengine 0.19: the built-in instruments take pitch bend (+-2 semitones, the piano roll's lane), the mod wheel
    // (vibrato, 5.5 Hz, up to half a semitone) and channel pressure (adds to the vibrato) here; sustain stays the engine's.
    virtual bool control(int kind, int num, double v) {
        if (kind == 2) { bendT_ = std::max(-1.0, std::min(1.0, v)) * kBendSt; return true; }
        if (kind == 4) { bendT_ = std::max(-48.0, std::min(48.0, v)); return true; }   // task NP 3: a note's slide, in semitones (wider than the wheel)
        if (kind == 1 && num == 1) { modT_ = std::max(0.0, std::min(1.0, v)); return true; }
        if (kind == 3) { pressT_ = std::max(0.0, std::min(1.0, v)); return true; }
        return false;
    }
    static constexpr double kBendSt = 2.0;
    double sampleRate() const { return sr_; }
    // frames the output comes late (oversampled instruments): the engine's delay compensation adds it
    // task NB (alengine 0.79, QS2's 'NB needs'): the instrument's display report, as Processor::drRead for effects: up to 64 (Processor::DR_MAX, alengine 0.81; was 8)
    // numbers and a counter that moves when they are new; read by the device's thread after each hand-over (no lock, no
    // allocation, read-only). The meter line sends it as "di":{"<track id>":[n, v...]}. 0 = no report (most instruments).
    virtual int drRead(float* o, uint32_t& seq) const { (void)o; (void)seq; return 0; }
    virtual int latency() const { return 0; }
    // task W2-C: an instrument that only stands for something that lives longer (a plug-in): which one. Null for every other
    virtual const void* shared() const { return nullptr; }
    // task NP 13 (alengine 0.57): instruments that listen to the input (the Sing Synth's voice). While the engine monitors
    // the track ('monitor' command, mode in/auto), the bus graph hands this quantum's input (one channel, or the two
    // averaged) to input() right before process(), on the audio thread; inputEnd() once when monitoring stops.
    virtual bool wantsInput() const { return false; }
    virtual void input(const float* x, int n) { (void)x; (void)n; }
    virtual void inputEnd() {}
    // an instrument that holds others (Electrum's places A and B): the i-th one, null: none. scene_load.h gives each its own samples
    virtual Instrument* place(int i) { (void)i; return nullptr; }
    // called before input(): true = a live input (a microphone), false = the track's own clips or buffer (audio thread)
    virtual void inputLive(bool live) { (void)live; }
    // the instrument as an effect (engine/core/dev_fila.h) starts again after it rested on silence: its output filters start from 0
    virtual void wake() {}

private:
    double outDb_ = 0, outAt_ = 0;
    float outG_ = 1.f;
    bool outOn_ = false;
    long quiet_ = 0; int nHeld_ = 0; bool held_[128] = {};   // sleep: frames of silence, the keys that are down

    KeyGlide key_;

protected:
    const KeyGlide* keyGlide() const { return key_.on ? &key_ : nullptr; }   // null: glide as ever
    double keySoft(double sec) const { return 1 - std::exp(-sec / .003); }     // KeyGlide::go's soft for steps that far apart
    virtual void reset() {}
    // task NB (H20): the knobs that glide jump to their values (a whole project's settings, before it plays)
    virtual void settle() {}
    virtual void changed(const std::string& key) { (void)key; }
    virtual void setExtra(const std::string& key, double v) { (void)key; (void)v; }
    virtual void onNoteOn(int pitch, double vel) = 0;
    virtual void onNoteOnLen(int pitch, double vel, long lenFrames) { (void)lenFrames; onNoteOn(pitch, vel); }
    virtual void onNoteOff(int pitch) = 0;
    virtual void onAllOff() = 0;
    virtual void renderSpan(float* L, float* R, int n) = 0;
    double p(const std::string& key) const { return get(key); }
    // alengine 0.19: the pitch factor of bend and vibrato for the next sample at rate `rate` (call once a sample; the
    // bend and the vibrato depth glide over about 5 ms, so a jump of the wheel never clicks). 1 when nothing moves.
    double pitchMod(double rate) {
        if (pmRate_ != rate) { pmRate_ = rate; pmC_ = std::exp(-1.0 / (.005 * rate)); pmInc_ = 5.5 / rate; }
        bend_ = bendT_ + (bend_ - bendT_) * pmC_;
        const double dT = .5 * modT_ + .3 * pressT_;
        depth_ = dT + (depth_ - dT) * pmC_;
        if (std::fabs(bend_ - bendT_) < 1e-7) bend_ = bendT_;
        if (depth_ < 1e-6 && dT == 0) { depth_ = 0; lfo_ = 0; if (bend_ == 0) return 1; }
        double st = bend_;
        if (depth_ > 0) { lfo_ += pmInc_; if (lfo_ >= 1) lfo_ -= 1; st += depth_ * std::sin(6.283185307179586 * lfo_); }
        return std::exp2(st / 12.0);
    }
    void pitchModReset() { bendT_ = bend_ = modT_ = pressT_ = depth_ = lfo_ = 0; }

    double sr_ = 48000, bpm_ = 120;
    std::map<std::string, double> vals_;
    double bendT_ = 0, bend_ = 0, modT_ = 0, pressT_ = 0, depth_ = 0, lfo_ = 0, pmRate_ = 0, pmC_ = 0, pmInc_ = 0;

private:
    struct Ev { int off, kind, pitch; double vel; long len; };
    // kept in frame order (stable: same frame keeps arrival order), no allocation on the audio thread
    void queue(int off, int kind, int pitch, double vel, long len = -1) {
        if (ev_.size() >= kMaxEvents) return;
        Ev e{std::max(0, off), kind, pitch, vel, len};
        size_t i = ev_.size();
        ev_.push_back(e);
        while (i > 0 && ev_[i - 1].off > e.off) { ev_[i] = ev_[i - 1]; i--; }
        ev_[i] = e;
    }
    void fire(const Ev& e) {
        const bool dn = e.kind == 1 && e.vel > 0;
        if (e.kind == 2) { nHeld_ = 0; std::fill(held_, held_ + 128, false); }
        else if (e.pitch >= 0 && e.pitch < 128 && held_[e.pitch] != dn) { held_[e.pitch] = dn; nHeld_ += dn ? 1 : -1; }
        if (e.kind == 1) { if (e.vel > 0) onNoteOnLen(e.pitch, e.vel, e.len); else onNoteOff(e.pitch); }
        else if (e.kind == 0) onNoteOff(e.pitch);
        else onAllOff();
    }
    std::vector<Ev> ev_;
};

using InstrumentFactory = std::function<std::unique_ptr<Instrument>()>;
inline std::map<std::string, InstrumentFactory>& instrumentRegistry() {
    static std::map<std::string, InstrumentFactory> r;
    return r;
}
struct RegisterInstrument {
    RegisterInstrument(const char* preset, InstrumentFactory f) { instrumentRegistry()[preset] = std::move(f); }
};
inline std::unique_ptr<Instrument> makeInstrument(const std::string& preset) {
    auto it = instrumentRegistry().find(preset);
    return it == instrumentRegistry().end() ? nullptr : it->second();
}
#define AL_INST_CAT2(a, b) a##b
#define AL_INST_CAT(a, b) AL_INST_CAT2(a, b)
#define REGISTER_AL_INSTRUMENT(preset, Type) \
    static ::al::inst::RegisterInstrument AL_INST_CAT(al_inst_reg_, __COUNTER__)(preset, [] { return std::unique_ptr<::al::inst::Instrument>(new Type()); })

}  // namespace inst
}  // namespace al
