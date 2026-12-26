// Cortex ('cortex'), task CX-E1 (15 Dec 2026): the neural instrument, first engine stage. A small trained network (the
// model's decoder) turns pitch and loudness into the controls of a harmonic bank and a filtered-noise layer, 250 times a
// second. Contract: docs/cortex-device.md (ids, ranges); exact formulas: docs/cortex-dsp.md sections 1 to 6 (v1 models);
// plan and stages: docs/cortex-plan.md. Engine notes (report layout, model lookup, CPU): docs/cortex-engine.md.
//
// This stage plays MIDI: up to 8 voices (`voices`), each with its own GRU state per model, its own control-frame clock (frame
// 0 at the note's first sample, so the decoder runs one frame ahead with no added delay), plain curves for pitch and
// loudness (the performer model is task CX-E3): velocity -> loudness peak (-60 + 50 v dB, scaled by Dynamics), 10 ms attack,
// 6 dB fall over 0.3 s, release -40 dB in 150 ms down to -100 dB; Scoop (up to 50 cents below, 60 ms), Vibrato (15 cents at
// 100 %, grows from 0.3 s over 0.5 s, at Rate), Humanize (up to +-6 cents and +-2 dB per note), Glide (legato, Voices 1),
// Octave, Tune, the pitch wheel and mod wheel (Instrument::pitchMod). Model A and B blend by Morph in the control frames
// (harmonic amplitudes and noise gains on a log scale), not the audio. Layers: Harmonic and Noise levels, Breath (noise
// trim), Brightness (tilt, k^(tone/100), level kept), Odd / even, Harmonics (count); Level at the output.
// Audio in (task CX-E2, alengine 1.51): src Audio (Sidechain = the track's own input for now): one voice follows the input's
// pitch and loudness through cortex_feat.h (Live or Studio tracker, Low notes), Sensitivity, Snap, Glide, Dynamics, Loudness
// shift; Mix against the dry input delayed by the same latency() that delay compensation gets. Notes play beside it, delayed the same.
// A live microphone (inputLive) is heard down to 50 Hz whatever Low notes says (a spoken voice sits at 80 to 200 Hz), brought to one
// level first and guarded against the loop from the speakers (cortex_mic.h).
// Task CX-E3 (alengine 1.52): v2 models (arch ddsp-gru*-v2, 150 outputs) add the wavetable (one 2048-point table per voice
// per frame, read with the harmonic layer's phase) and the shaper (Chebyshev curves of cos(phase), per-frame DC), with the
// Layers trims lw ls, Wave offset and Shaper drive; v1 and v2 models mix freely. The performer (`<name>.perf`, a GRU 64)
// plays MIDI voices with the pitch and loudness moves of the device or player it learned (Vibrato scales its pitch moves;
// models without a performer keep the plain curves above). Morph A/B, or with Model C/D the 4-model map (A top left, B top
// right, C bottom left, D bottom right; Map X/Y the dot), blends the models' control frames (cortex_layers.h blendPos).
// Task CX-E4 (alengine 1.53): the Body insert per voice (String: a driven string tuned to the voice's pitch; Bar, Bell, Glass,
// Plate: a modal body; phy_kit.h part 4), Body (dry/body mix), Body decay, Body brightness; a voice rings on through its body
// after its sound ends. The room of model A (v2 models: the learned impulse, cortex_room.h), Room (wet amount) and Room size,
// once per device after the voices; the room keeps ringing after the last voice.
//
// Real-time rules: models are loaded and parsed on the control side (setText / settle, before the song plays) and swapped
// by pointer; renderSpan() never allocates, locks or touches a file. Idle voices cost nothing.
#include <atomic>
#include <cstring>
#include <string>
#include "instrument.h"
#include "crx_nn.h"
#include "cortex_model.h"
#include "cortex_dsp.h"
#include "cortex_feat.h"
#include "cortex_layers.h"
#include "cortex_room.h"
#include "cortex_mic.h"
#include "phy_kit.h"

namespace al {
namespace inst {
namespace {

using namespace al::crx;
constexpr int kV = 8;          // voices
constexpr int kSub = 32;       // samples per control sub-block (pitch wheel, report clock)
constexpr int kRing = 4096;    // noise overlap ring per voice (>= 2 grains at 192 kHz)
constexpr int kDrN = 64;

inline double dbg(double db) { return db <= -89.9 ? 0.0 : std::pow(10.0, db / 20.0); }
inline double clampd(double v, double a, double b) { return v < a ? a : v > b ? b : v; }

struct Voice {
    bool on = false, released = false, audio = false; int endAt = -1;
    int pitch = 0; double vel = 0; long long born = 0;
    long long ns = 0; long long k = 0;                 // samples since the voice started; the segment's first frame
    long long noteFrame = 0;                           // the frame the note (re)started at
    double phi = 0;
    double f0[2] = {0, 0};
    alignas(32) float H[2][kHarm]; float N[2][kNoise];
    alignas(32) float hs[kMaxModels][kMaxH];           // GRU state per model of the map (A, B, C, D)
    const Model* ms[kMaxModels] = {};
    alignas(32) float hP[kMaxH]; PerfNotes pn;         // task CX-E3: the performer's state and note stream
    alignas(32) float tabBuf[2][kWtLen + 8]; float* tab[2] = {tabBuf[0], tabBuf[1]}; bool wtOn[2] = {false, false};
    ShaperFrame sh[2];
    double startDb = -100, pkDb = -100, relDb = -100; long long relFrame = 0;
    double st = 60, glideFrom = 60; long long glideAt = 0; int glideFrames = 0;   // semitones (MIDI)
    double humanCt = 0, humanDb = 0;
    uint32_t rng = 0x9E3779B9u;
    float ring[kRing];
    double lastF0 = 0, lastDb = -100; bool voiced = false; float act[kUnits];
    double wtDb = -100, shDb = -100; float w[kMaxModels] = {1, 0, 0, 0};   // task CX-E3: for the report
    // task CX-E4: the body; tail = the sound has ended and only the body rings (no more frames); quiet = samples under -140 dB
    phy::ModalBody mb; phy::StringBody sb; bool tail = false; long long quiet = 0; double bodyF0 = 0; int bodyKind = -1;
};

struct Par {
    double morph = 0, oct = 0, tune = 0, breath = 0, tone = 0, level = 0, glide = 0, dyn = 100, fshift = 0;
    double vib = 100, vrate = 5.5, scoop = 100, human = 50; int voices = 4;
    double lh = 0, ln = 0; int hcount = 64; double oddeven = 0;
    double gate = -55, snap = 0, mix = 1;   // task CX-E2
    double lw = 0, ls = 0, wpos = 0, sdrive = 0, mapx = 0, mapy = 0;   // task CX-E3
    double body = 0, bdec = 1.5, bbright = 0.5, room = 0.25, rsize = 1;     // task CX-E4
};

class Cortex final : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"morph", "Morph", "%", 0, 100, 0}, {"oct", "Octave", "", -3, 3, 0}, {"tune", "Tune", "st", -12, 12, 0},
            {"breath", "Breath", "dB", -24, 12, 0}, {"tone", "Brightness", "%", -100, 100, 0}, {"body", "Body", "%", 0, 100, 0},
            {"room", "Room", "%", 0, 100, 25}, {"mix", "Mix", "%", 0, 100, 100}, {"level", "Level", "dB", -60, 12, 0},
            {"gate", "Sensitivity", "dB", -80, -20, -55, false}, {"snap", "Snap to key", "%", 0, 100, 0, false},
            {"glide", "Glide", "ms", 0, 500, 0, false}, {"dyn", "Dynamics", "%", 0, 200, 100, false},
            {"fshift", "Loudness shift", "dB", -24, 24, 0, false}, {"vib", "Vibrato", "%", 0, 200, 100, false},
            {"vrate", "Rate", "Hz", 3, 8, 5.5, false}, {"scoop", "Scoop", "%", 0, 200, 100, false},
            {"human", "Humanize", "%", 0, 100, 50, false}, {"voices", "Voices", "", 1, 8, 4, false},
            {"mapx", "Map X", "%", 0, 100, 0, false}, {"mapy", "Map Y", "%", 0, 100, 0, false},
            {"lh", "Harmonic", "dB", -90, 6, 0, false}, {"ln", "Noise", "dB", -90, 6, 0, false},
            {"lw", "Wavetable", "dB", -90, 6, 0, false}, {"ls", "Shaper", "dB", -90, 6, 0, false},
            {"hcount", "Harmonics", "", 8, 64, 64, false}, {"oddeven", "Odd / even", "%", -100, 100, 0, false},
            {"wpos", "Wave offset", "%", -100, 100, 0, false}, {"sdrive", "Shaper drive", "dB", -12, 24, 0, false},
            {"bdec", "Body decay", "s", 0.05, 10, 1.5, false}, {"bbright", "Body brightness", "%", 0, 100, 50, false},
            {"rsize", "Room size", "%", 25, 400, 100, false}};
        return P;
    }
    void prepare(double sampleRate) override {   // control side
        ns_.make(sampleRate); grain_.assign((size_t)ns_.N, 0.f);
        room_.make(sampleRate);   // task CX-E4: every buffer for the longest impulse at this rate
        Instrument::prepare(sampleRate);
        setupAudio();
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "ma") { nameA_ = v; loadA(); }
        else if (key == "mb") { nameB_ = v; loadB(); }
        else if (key == "mapath") { fileA_ = v; loadA(); }   // a project's own model: scene_load turns "mafile" (next to the scene) into a path
        else if (key == "mbpath") { fileB_ = v; loadB(); }
        else if (key == "mc") { nameC_ = v; loadX(2); }   // task CX-E3: the map's models C and D
        else if (key == "md") { nameD_ = v; loadX(3); }
        else if (key == "mcpath") { fileC_ = v; loadX(2); }
        else if (key == "mdpath") { fileD_ = v; loadX(3); }
        else if (key == "src") { src_ = v; audA_ = v == "Audio" || v == "Sidechain"; }
        else if (key == "lat") studioA_ = v == "Studio";
        else if (key == "low") lowA_ = v == "On";
        else if (key == "btype") btype_ = phy::bodyOfName(v.c_str());   // task CX-E4
    }
    // ---- task CX-E2: audio in. The track's sound (Effect mode: its clips or buffer) or the monitored input arrives here before
    // each process(), mono. Sidechain plays the track's own input until lane K hands instruments a key input (named in the log).
    bool wantsInput() const override { return audA_; }
    int latency() const override { return audA_ ? L_ : 0; }
    void inputLive(bool live) override {
        if (live == live_ || !audA_) return;
        live_ = live; mic_.reset();
        tr_.tauMaxLive = live || lowA_ ? kTauMax : kTauLowOff;
    }
    void input(const float* x, int n) override {
        if (!audA_) return;
        zeroRun_ = 0;
        for (int i = 0; i < n; i++) push1(x[i]);
    }
    int drRead(float* o, uint32_t& seq) const override {
        const uint32_t s = drSeq_.load(std::memory_order_acquire);
        if (s == 0) return 0;
        seq = s; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN;
    }
    // for tests (cortex_check)
    int statusA() const { return statusA_; }
    const std::string& errorA() const { return errA_; }
    int sounding() const { int n = 0; for (const Voice& v : v_) n += v.on; return n; }

protected:
    void reset() override {
        for (Voice& v : v_) { v.on = false; v.tail = false; std::memset(v.ring, 0, sizeof v.ring); v.mb.reset(); v.sb.reset(); }
        aud_.mb.reset(); aud_.sb.reset(); room_.clear(); roomLeft_ = 0;
        born_ = 0; hrng_ = 0xC0E7E421u; now_ = 0; lastOff_ = -1; lastPitch_ = -1; legNext_ = false; sub_ = 0; repAt_ = 0; repLive_ = false; pitchModReset(); pm_ = 1; dirty_ = true;
    }
    void changed(const std::string&) override { dirty_ = true; }
    void settle() override {
        readPar(); setupAudio();
        const Model* A = mx_[0].load(std::memory_order_acquire);   // task CX-E4: the room's impulse made here, not while playing
        if (par_.room > 0) room_.request(A, par_.rsize, A && A->light, true);
    }
    void onNoteOn(int pitch, double vel) override {
        readPar();
        const Model* A = mx_[0].load(std::memory_order_acquire);
        if (!A) return;
        legNext_ = heldN_ > 0 || (lastOff_ >= 0 && now_ - lastOff_ < 0.03 * sr_);   // the performer's legato input (7.6)
        Voice* v = nullptr;
        if (par_.voices == 1) {   // mono: legato glide when a note is held
            for (Voice& x : v_) if (x.on && !x.released) { v = &x; break; }
            if (v) {
                pushHeld(pitch);
                legato(*v, pitch, vel); return;
            }
        }
        pushHeld(pitch);
        int live = 0; for (Voice& x : v_) live += x.on && !x.released;
        if (live >= par_.voices) {   // steal the oldest held voice: keep its state and level, start the new note from there
            for (Voice& x : v_) if (x.on && !x.released && (!v || x.born < v->born)) v = &x;
        }
        if (!v) for (Voice& x : v_) if (!x.on) { v = &x; break; }
        if (!v) for (Voice& x : v_) if (!v || x.born < v->born) v = &x;   // all releasing: the oldest
        start(*v, pitch, vel, A);
    }
    void onNoteOff(int pitch) override {
        dropHeld(pitch);
        for (Voice& v : v_) if (v.on && !v.released && v.pitch == pitch) {
            if (par_.voices == 1 && heldN_ > 0) { legato(v, held_[heldN_ - 1], v.vel); continue; }
            v.released = true; v.relFrame = v.k + 1; v.relDb = v.lastDb; v.pn.noteOff((double)v.relFrame / kFrameRate);
        }
        lastOff_ = now_;
    }
    void onAllOff() override {
        heldN_ = 0;
        for (Voice& v : v_) if (v.on && !v.released) { v.released = true; v.relFrame = v.k + 1; v.relDb = v.lastDb; v.pn.noteOff((double)v.relFrame / kFrameRate); }
        lastOff_ = now_;
    }
    void renderSpan(float* L, float* R, int n) override {
        if (dirty_) readPar();
        std::memset(L, 0, sizeof(float) * (size_t)n);
        bool any = false; for (const Voice& v : v_) any |= v.on;
        if (audA_) {
            for (int i0 = 0; i0 < n; ) { const int m = std::min(n - i0, 256); any = notesLate(L + i0, m, any); renderAudio(L + i0, m, any); i0 += m; }
            now_ += n; std::memcpy(R, L, sizeof(float) * (size_t)n); return;
        }
        roomKeep();
        if (!any && roomLeft_ <= 0) { now_ += n; if (repLive_) { repLive_ = false; publish(nullptr); } std::memcpy(R, L, sizeof(float) * (size_t)n); return; }
        const double g = dbg(par_.level);
        if (any) notes(L, n);
        roomRun(L, n, any);
        for (int i = 0; i < n; i++) { const float y = (float)(L[i] * g); L[i] = R[i] = std::isfinite(y) ? y : 0.f; }
        repAt_ += n; now_ += n;
        if (repAt_ >= sr_ / 30) { repAt_ = 0; repLive_ = true; publish(newest()); }   // the report: at most 30 a second
    }

private:
    void notes(float* out, int n) {   // the voices that notes play, added
        for (int i0 = 0; i0 < n; ) {
            const int m = std::min(n - i0, kSub - sub_);
            if (sub_ == 0) pm_ = pitchMod(sr_ / kSub);
            for (Voice& v : v_) if (v.on) renderVoice(v, out + i0, m);
            sub_ = (sub_ + m) % kSub; i0 += m;
        }
    }
    // beside audio in, notes come late by the latency() that delay compensation counts with. True while they are heard
    bool notesLate(float* out, int n, bool any) {
        if (any) lateLeft_ = L_ + n;
        if (lateLeft_ <= 0) return false;
        float tmp[256] = {};
        if (any) notes(tmp, n);
        for (int i = 0; i < n; i++) {
            late_[lateW_ & (kDry - 1)] = tmp[i];
            float& o = late_[(lateW_ - L_) & (kDry - 1)]; out[i] = o; if (L_ > 0) o = 0; lateW_++;
        }
        lateLeft_ -= n;
        return true;
    }
    // ---- models (control side) ----
    void loadA() { std::string e; auto m = model(fileA_.empty() ? nameA_ : fileA_, e); hold_[0] = m; mx_[0].store(m.get(), std::memory_order_release);
        statusA_ = m ? 1 : (e.empty() ? 0 : -1); errA_ = e; publishStatus(); }
    void loadB() { loadX(1); }
    void loadX(int i) {
        const std::string& f = i == 1 ? fileB_ : i == 2 ? fileC_ : fileD_; const std::string& nm = i == 1 ? nameB_ : i == 2 ? nameC_ : nameD_;
        std::string e; auto m = model(f.empty() ? nm : f, e); hold_[i] = m; mx_[i].store(m.get(), std::memory_order_release);
    }

    void readPar() {
        dirty_ = false; Par& q = par_;
        q.morph = p("morph") / 100; q.oct = std::round(p("oct")); q.tune = p("tune"); q.breath = p("breath"); q.tone = p("tone") / 100;
        q.level = p("level"); q.glide = p("glide"); q.dyn = p("dyn") / 100; q.fshift = p("fshift"); q.vib = p("vib") / 100;
        q.vrate = p("vrate"); q.scoop = p("scoop") / 100; q.human = p("human") / 100; q.voices = (int)clampd(std::lround(p("voices")), 1, kV);
        q.gate = p("gate"); q.snap = p("snap") / 100; q.mix = p("mix") / 100;   // task CX-E2
        q.lh = p("lh"); q.ln = p("ln"); q.hcount = (int)clampd(std::lround(p("hcount")), 8, 64); q.oddeven = p("oddeven") / 100;
        q.lw = p("lw"); q.ls = p("ls"); q.wpos = p("wpos") / 100; q.sdrive = p("sdrive"); q.mapx = p("mapx") / 100; q.mapy = p("mapy") / 100;
        q.body = clampd(p("body") / 100, 0, 1); q.bdec = clampd(p("bdec"), 0.05, 10); q.bbright = clampd(p("bbright") / 100, 0, 1);   // task CX-E4
        q.room = clampd(p("room") / 100, 0, 1); q.rsize = clampd(p("rsize") / 100, 0.25, 4);
    }
    void pushHeld(int pitch) { dropHeld(pitch); if (heldN_ < 16) held_[heldN_++] = pitch; }
    void dropHeld(int pitch) { int w = 0; for (int i = 0; i < heldN_; i++) if (held_[i] != pitch) held_[w++] = held_[i]; heldN_ = w; }
    double hrand() { return xorshift(hrng_); }   // -1..1

    void start(Voice& v, int pitch, double vel, const Model* A) {
        const bool fresh = !v.on || v.tail;   // a voice whose body still rings starts fresh (the body keeps ringing into it)
        v.tail = false;
        v.pitch = pitch; v.vel = vel; v.born = ++born_; v.released = false; v.endAt = -1;
        v.humanCt = par_.human * 6 * hrand(); v.humanDb = par_.human * 2 * hrand();
        v.st = v.glideFrom = pitch; v.glideFrames = 0;
        v.pkDb = -10 + (-60 + 50 * clampd(vel, 0, 1) + 10) * par_.dyn;
        if (fresh) {   // a voice from silence: fresh GRU state, phase and noise (docs/cortex-dsp.md 3: reset on a note from silence)
            freshState(v, A); v.pn.reset();
            v.phi = 0; std::memset(v.ring, 0, sizeof v.ring); v.rng = 0x9E3779B9u ^ (uint32_t)(v.born * 0x2545F491u);
            v.startDb = -100; v.ns = 0; v.k = 0; v.noteFrame = 0; v.on = true;
            perfOn(v, false);
            frame(v, 0); shift(v); frame(v, 1);
        } else {       // stolen: the note starts again on the voice's own clock, from the level it had
            v.startDb = v.lastDb; v.noteFrame = v.k + 1;
            perfOn(v, false);
        }
    }
    void legato(Voice& v, int pitch, double vel) {
        (void)vel;
        v.glideFrom = currentSt(v, v.k + 1); v.st = pitch; v.pitch = pitch; v.glideAt = v.k + 1;
        v.glideFrames = (int)std::lround(par_.glide / 1000.0 * kFrameRate);
        v.released = false;
        const Model* A = mx_[0].load(std::memory_order_acquire);
        if (A && A->perf) { v.noteFrame = v.k + 1; v.startDb = v.lastDb; perfOn(v, true); }   // the performer hears a legato note
    }
    // task CX-E3: the performer's note stream of the voice (docs/cortex-dsp.md 7.6): the note at the voice's frame noteFrame,
    // the sounding pitch (Octave included), legato and the step from the instrument's previous note
    int soundingPitch(int pitch) const { return (int)clampd(pitch + 12 * par_.oct, 0, 127); }
    void perfOn(Voice& v, bool leg) {
        const int sp = soundingPitch(v.pitch);
        v.pn.noteOn((double)v.noteFrame / kFrameRate, sp, clampd(v.vel, 0, 1), lastPitch_, leg || legNext_);
        lastPitch_ = sp;
    }
    void freshState(Voice& v, const Model* A) {
        std::memset(v.hs, 0, sizeof v.hs); std::memset(v.hP, 0, sizeof v.hP);
        v.ms[0] = A; for (int i = 1; i < kMaxModels; i++) v.ms[i] = nullptr;
        v.wtOn[0] = v.wtOn[1] = false; v.sh[0].nc = v.sh[1].nc = 0;
    }
    double currentSt(const Voice& v, long long j) const {
        if (v.glideFrames <= 0 || j >= v.glideAt + v.glideFrames) return v.st;
        const double t = (double)(j - v.glideAt) / v.glideFrames; const double s = v.glideFrom + (v.st - v.glideFrom) * clampd(t, 0, 1);
        const KeyGlide* kg = keyGlide(); return kg ? kg->step(s, v.st) : s;
    }

    // ---- task CX-E2: audio in ----
    // control side: the pipeline for the current rate and modes; L_ = the fixed delay from input to output (reported to delay
    // compensation): one frame (the decoder runs one frame ahead) + the resampler + Studio's look-ahead (10 frames)
    void setupAudio() {
        rs_.make(sr_); tr_.make(lowA_ || live_, studioA_);
        if (dry_.size() != (size_t)kDry) { dry_.assign((size_t)kDry, 0.f); late_.assign((size_t)kDry, 0.f); }
        const double hop = sr_ / kFrameRate;
        L_ = (int)std::ceil((1 + (studioA_ ? kLag : 0)) * hop + rs_.delayIn() + 4);
        stopAudio();
    }
    void stopAudio() {
        aud_.on = false; rs_.reset(); tr_.reset(); tr_.frame0(); fq_[0] = tr_.live; fqTop_ = 0;
        inCnt_ = outCnt_ = 0; zeroRun_ = 0; pipeOn_ = false; stG_ = -1; gateClosed_ = 0;
        if (!dry_.empty()) std::memset(dry_.data(), 0, sizeof(float) * dry_.size());
    }
    void push1(float x) {
        dry_[inCnt_ & (kDry - 1)] = x; inCnt_++;
        if (live_) x *= mic_.gain();
        rs_.push(x, [this](float y) {
            if (!tr_.push(y)) return;
            const long long k = tr_.frames - 1;
            if (live_) open_[k & (kFq - 1)] = mic_.frame(tr_.live.loudDb - mic_.db(), tr_.live.voiced);
            const auto put = [this](long long q, const Feat& f) {
                Feat& o = fq_[q & (kFq - 1)]; o = f; fqTop_ = q;
                if (live_ && !open_[q & (kFq - 1)]) o.loudDb = -100;   // the room's own noise is silence
            };
            if (!studioA_) put(k, tr_.live);
            else if (tr_.studioNew) { put(k - kLag, tr_.studio); tr_.studioNew = false; }
        });
    }
    void renderAudio(float* out, int n, bool played) {   // played: notes are in out already
        if (!pipeOn_) { if (inCnt_ == 0) { if (played || roomLeft_ > 0) notesOut(out, n, played); return; } pipeOn_ = true; }
        const long long need = outCnt_ + n - inCnt_;   // no input for this span (the transport stopped, monitoring ended): zeros
        if (need > 0) { for (long long i = 0; i < need; i++) push1(0.f); zeroRun_ += need; }
        if (zeroRun_ > (long long)sr_ && !aud_.on && roomLeft_ <= 0) { stopAudio(); if (played) notesOut(out, n, true); return; }
        if (zeroRun_ > (long long)sr_ && aud_.lastDb <= -99 && (par_.body <= 0 || aud_.quiet > (long long)(0.1 * sr_)) && roomLeft_ <= 0) { stopAudio(); if (played) notesOut(out, n, true); return; }   // 1 s with no input and silent (body and room too): idle, no cost
        const Model* A = mx_[0].load(std::memory_order_acquire);
        const long long sp = outCnt_ - L_; const int pre = sp < 0 ? (int)std::min<long long>(n, -sp) : 0;
        if (pre < n && A) {
            if (!aud_.on) startAudio(A);
            float wet[256] = {};
            renderVoice(aud_, wet, n - pre);
            const float to = live_ && mic_.duckDb() < 0 ? (float)dbg(mic_.duckDb()) : 1.f;
            for (int i = 0; i < n - pre; i++) { duck_ += (to - duck_) * 0.004f; out[pre + i] += wet[i] * duck_; }
        }
        roomKeep(); roomRun(out, n, aud_.on || played);
        const double g = dbg(par_.level), m = par_.mix;
        for (int i = 0; i < n; i++) {
            const long long d = outCnt_ + i - L_; const float dry = d >= 0 ? dry_[d & (kDry - 1)] : 0.f;
            const float y = (float)(out[i] * g * m + dry * (1 - m)); out[i] = std::isfinite(y) ? y : 0.f;
        }
        outCnt_ += n;
        repAt_ += n;
        if (repAt_ >= sr_ / 30) { repAt_ = 0; repLive_ = true; const Voice* k = newest(); publish(k && (!aud_.on || aud_.lastDb <= -99) ? k : aud_.on ? &aud_ : nullptr); }
    }
    void notesOut(float* out, int n, bool played) {   // nothing comes in: only the notes, their room and Level
        roomKeep(); roomRun(out, n, played);
        const double g = dbg(par_.level);
        for (int i = 0; i < n; i++) { const float y = (float)(out[i] * g); out[i] = std::isfinite(y) ? y : 0.f; }
        repAt_ += n;
        if (repAt_ >= sr_ / 30) { repAt_ = 0; publish(newest()); }
    }
    void startAudio(const Model* A) {
        Voice& v = aud_;
        v.audio = true; freshState(v, A);
        v.phi = 0; std::memset(v.ring, 0, sizeof v.ring); v.rng = 0x9E3779B9u; v.released = false; v.endAt = -1;
        v.ns = 0; v.k = 0; v.noteFrame = 0; v.born = ++born_; v.on = true; v.lastDb = -100;
        frame(v, 0); shift(v); frame(v, 1);
    }
    // the inputs of audio frame j: the tracker's features (Live: as soon as the frame is in; Studio: 10 frames later), then
    // Sensitivity (gate), Octave, Tune, Snap to key (to the nearest semitone until the page sends the song's scale), Glide,
    // Dynamics, Loudness shift. After 1 s with the gate closed the GRU starts again from zero (docs/cortex-dsp.md 3).
    void audioFrame(Voice& v, long long j, double& f0, double& ld, float* x) {
        const Feat& f = (j <= fqTop_ && j > fqTop_ - kFq) ? fq_[j & (kFq - 1)] : fq_[fqTop_ & (kFq - 1)];
        const bool open = f.loudDb >= par_.gate;
        if (open) gateClosed_ = 0;
        else if (++gateClosed_ == kFrameRate) std::memset(v.hs, 0, sizeof v.hs);
        double fp = 0;
        if (f.f0 > 0) {
            double st = 69 + 12 * std::log2(f.f0 / 440) + 12 * par_.oct + par_.tune;
            st += par_.snap * (std::round(st) - st);
            if (stG_ < 0 || par_.glide <= 0) stG_ = st; else stG_ += (st - stG_) * (1 - std::exp(-4.0 / par_.glide));
            fp = clampd(440.0 * std::pow(2.0, (stG_ - 69) / 12), 20, sr_ * 0.49);
        }
        ld = open ? std::max(-100.0, -10 + (f.loudDb + 10) * par_.dyn + par_.fshift) : -100.0;
        f0 = fp; featInputs(f, fp, ld, x);
        v.voiced = f.voiced;
    }

    // the map's weights (contract 2.6): Model C or D set -> bilinear over the corners (A top left, B top right, C bottom left,
    // D bottom right) at Map X/Y; otherwise Morph between A and B. Missing models' weights go to the others.
    int weights(const Model* const* M, double* w) const {
        if (M[2] || M[3]) { const double x = par_.mapx, y = par_.mapy; w[0] = (1 - x) * (1 - y); w[1] = x * (1 - y); w[2] = (1 - x) * y; w[3] = x * y; }
        else { w[0] = 1 - par_.morph; w[1] = par_.morph; w[2] = w[3] = 0; }
        double sw = 0; for (int i = 0; i < kMaxModels; i++) { if (!M[i]) w[i] = 0; sw += w[i]; }
        if (sw <= 1e-9) { w[0] = 1; sw = 1; }
        int top = 0; for (int i = 0; i < kMaxModels; i++) { w[i] /= sw; if (w[i] > 1e-6) top = i + 1; }
        return top;
    }

    // the inputs of MIDI frame j: the performer (task CX-E3) when model A has one, else the plain curves of CX-E1
    void midiFrame(Voice& v, long long j, const Model* A, double& f0, double& ld, float* x, bool& end) {
        const double t = (double)(j - v.noteFrame) / kFrameRate;
        double st = currentSt(v, j) + 12 * par_.oct + par_.tune + v.humanCt / 100;
        if (A->perf) {
            float xi[9], o[2]; v.pn.inputs(j, xi);
            A->perf->dec.step(v.hP, xi, o, nullptr, scr_);
            const double x1 = 1 / (1 + std::exp(-(double)o[0 + 1]));
            // cents: tanh(o0) * 4800 is the contract's number; CX-L2's files were trained on 12 x semitones (performer.py
            // targets(): 1200 * semitones / 100), so their real cents are 100 / 12 of it; files with "cents_v": 2 (CX-L2b) are
            // in real cents (cortex_model.h centsScale; docs/cortex-dsp.md 7.6 note)
            const double cents = std::tanh((double)o[0]) * 4800 * A->perf->centsScale * par_.vib;
            st += cents / 100;
            ld = -10 + (x1 * 100 - 100 + 10) * par_.dyn + v.humanDb;
            ld = v.startDb + (ld - v.startDb) * clampd(t * kFrameRate, 0, 1);   // the note's first frame from its start level: no click
            const double toff = v.released ? (double)(j - v.relFrame) / kFrameRate : 0;
            end = v.released && j >= v.relFrame && (x1 <= 0.05 || toff > 3.0);
        } else {
            if (!v.released || j < v.relFrame) {
                const double a = clampd(t / 0.01, 0, 1), dec = v.pkDb + v.humanDb - 6 * clampd(t / 0.3, 0, 1);
                ld = v.startDb + (dec - v.startDb) * a;
            } else ld = v.relDb - 40 * ((double)(j - v.relFrame) / kFrameRate) / 0.15;
            end = v.released && ld <= -100;
            st -= 0.5 * par_.scoop * std::pow(1 - clampd(t / 0.06, 0, 1), 2);
            st += 0.15 * par_.vib * clampd((t - 0.3) / 0.5, 0, 1) * std::sin(kTwoPi * par_.vrate * t);
        }
        ld = std::max(-100.0, ld);
        f0 = clampd(440.0 * std::pow(2.0, (st - 69) / 12) * pm_, 20, sr_ * 0.49);
        x[0] = (float)((69 + 12 * std::log2(f0 / 440)) / 127); x[1] = (float)clampd((ld + par_.fshift + 100) / 100, 0, 1); x[2] = x[3] = x[4] = 0;
    }

    // control frame j of voice v into slot 1: inputs -> decoder(s) -> controls -> blend -> layer gains; the noise grain into
    // the ring; the wavetable of the frame
    void frame(Voice& v, long long j) {
        const Model* M[kMaxModels]; for (int i = 0; i < kMaxModels; i++) M[i] = mx_[i].load(std::memory_order_acquire);
        const Model* A = M[0];
        if (!A) { std::memset(v.H[1], 0, sizeof v.H[1]); std::memset(v.N[1], 0, sizeof v.N[1]); v.wtOn[1] = false; v.sh[1].nc = 0; v.endAt = (int)j; return; }
        for (int i = 0; i < kMaxModels; i++) if (v.ms[i] != M[i]) { v.ms[i] = M[i]; std::memset(v.hs[i], 0, sizeof v.hs[i]); }
        double f0, ld; float x[5]; bool end = false;
        if (v.audio) audioFrame(v, j, f0, ld, x);
        else midiFrame(v, j, A, f0, ld, x, end);
        double w[kMaxModels]; const int top = weights(M, w);
        // the decoders: A always (its state stays warm, the report shows its units), the others while they have weight
        int idx[kMaxModels], nm = 0; double band = 1e9, nref = A->noiseRefSr;
        for (int i = 0; i < top || i == 0; i++) {
            if (i > 0 && w[i] <= 1e-6) continue;
            M[i]->dec.step(v.hs[i], x, rawM_, i == 0 ? act_ : nullptr, scr_);
            if (w[i] <= 1e-6) continue;   // A at weight 0
            controls2(rawM_, f0, *M[i], sr_, ctl_[i], par_.wpos * 7.5, dbg(par_.sdrive));
            idx[nm++] = i; band = std::min(band, M[i]->bandHz);
            if (nm == 1) nref = M[i]->noiseRefSr;
        }
        float* Hh = v.H[1]; float* Nn = v.N[1];
        ShaperFrame& sh = v.sh[1]; sh.nc = 0;
        float wt[kWtHarm][2];
        if (nm == 1) {
            const Ctl& c = ctl_[idx[0]];
            std::memcpy(Hh, c.harm, sizeof v.H[1]); std::memcpy(Nn, c.noise, sizeof v.N[1]); std::memcpy(wt, c.wt, sizeof wt);
        } else {
            // the blend (contract 2.6, cortex_layers.h blendPos): harmonic amplitudes, noise gains and wavetable magnitudes as
            // shape (log) + level (linear); a wavetable harmonic's phase is the weighted sum's
            const float* hi[kMaxModels] = {}; const float* ni[kMaxModels] = {}; double ww[kMaxModels] = {};
            float mag[kMaxModels][kWtHarm]; const float* mi[kMaxModels];
            for (int q = 0; q < nm; q++) {
                const Ctl& c = ctl_[idx[q]]; hi[q] = c.harm; ni[q] = c.noise; ww[q] = w[idx[q]]; mi[q] = mag[q];
                for (int k = 0; k < kWtHarm; k++) mag[q][k] = std::sqrt(c.wt[k][0] * c.wt[k][0] + c.wt[k][1] * c.wt[k][1]);
            }
            blendPos(Hh, hi, ww, nm, kHarm); blendPos(Nn, ni, ww, nm, kNoise);
            float mb[kWtHarm]; blendPos(mb, mi, ww, nm, kWtHarm);
            for (int k = 0; k < kWtHarm; k++) {
                double a = 0, b = 0; for (int q = 0; q < nm; q++) { a += ww[q] * ctl_[idx[q]].wt[k][0]; b += ww[q] * ctl_[idx[q]].wt[k][1]; }
                const double r = std::sqrt(a * a + b * b);
                if (r > 1e-12) { wt[k][0] = (float)(mb[k] * a / r); wt[k][1] = (float)(mb[k] * b / r); } else wt[k][0] = wt[k][1] = 0;
            }
        }
        // the shaper: two curves per model (curves 2i, 2i+1 for map slot i), each model's gain times its weight
        const double sg = dbg(par_.ls);
        for (int q = 0; q < nm; q++) {
            const int i = idx[q]; const Ctl& c = ctl_[i];
            if (!c.v2) continue;
            for (int s2 = 0; s2 < kCurves; s2++) {
                const int cc = kCurves * i + s2;
                while (sh.nc <= cc) { sh.g[sh.nc] = 0; sh.d[sh.nc] = 0; sh.dc[sh.nc] = 0; std::memset(sh.cs[sh.nc], 0, sizeof sh.cs[0]); sh.nc++; }
                sh.d[cc] = c.drive[s2]; sh.g[cc] = (float)(c.gain[s2] * w[i] * sg); sh.dc[cc] = c.dc[s2]; std::memcpy(sh.cs[cc], c.cs[s2], sizeof sh.cs[0]);
            }
        }
        // layers: Brightness tilt (level kept), Odd / even, Harmonics count, Harmonic level; Noise level + Breath
        double sum0 = 0, sum1 = 0;
        for (int k = 0; k < kHarm; k++) sum0 += Hh[k];
        for (int k = 0; k < kHarm; k++) {
            const int h = k + 1; double gk = par_.tone != 0 ? std::pow((double)h, par_.tone) : 1.0;
            if (h > 1 && par_.oddeven != 0) { if (h & 1) gk *= par_.oddeven > 0 ? 1 - par_.oddeven : 1; else gk *= par_.oddeven < 0 ? 1 + par_.oddeven : 1; }
            if (h > par_.hcount) gk = 0;
            Hh[k] = (float)(Hh[k] * gk); sum1 += Hh[k];
        }
        const double hg = dbg(par_.lh) * (par_.tone != 0 && sum1 > 1e-12 ? sum0 / sum1 : 1.0), ng = dbg(par_.ln + par_.breath);
        const double wg = dbg(par_.lw);
        bool wOn = false;
        if (end) { std::memset(Hh, 0, sizeof v.H[1]); std::memset(Nn, 0, sizeof v.N[1]); sh.nc = 0; v.endAt = (int)j; }
        else {
            for (int k = 0; k < kHarm; k++) Hh[k] = (float)(Hh[k] * hg);
            for (int b = 0; b < kNoise; b++) Nn[b] = (float)(Nn[b] * ng);
            if (wg > 0) for (int k = 0; k < kWtHarm; k++) { wt[k][0] = (float)(wt[k][0] * wg); wt[k][1] = (float)(wt[k][1] * wg); wOn |= wt[k][0] != 0 || wt[k][1] != 0; }
        }
        bool sOn = false; for (int c = 0; c < sh.nc; c++) sOn |= sh.g[c] != 0;
        if (!sOn) sh.nc = 0;
        v.wtOn[1] = wOn;
        if (wOn) wif_.build(wt, v.tab[1]);   // one 2048-point table per frame (7.3)
        wtAmp_ = 0; for (int k = 0; k < kWtHarm; k++) wtAmp_ += std::fabs(wt[k][0]) + std::fabs(wt[k][1]);
        v.wtDb = wOn ? 20 * std::log10(std::max(1e-9, (double)wtAmp_)) : -100;
        double sgs = 0; for (int c = 0; c < sh.nc; c++) sgs += sh.g[c]; v.shDb = sOn ? 20 * std::log10(std::max(1e-9, sgs)) : -100;
        for (int i = 0; i < kMaxModels; i++) v.w[i] = (float)w[i];
        v.f0[1] = f0; v.lastF0 = f0; v.lastDb = ld;
        bodyTune(v, f0);   // task CX-E4
        for (int u = 0; u < kUnits; u++) v.act[u] = act_[A->units[u]];
        // the noise grain of frame j, centred on the frame: samples round(j hop) - N/2 .. + N - 1 of the voice
        if (!end && ng > 0) {
            ns_.grain(Nn, band, sr_, std::sqrt(sr_ / nref), v.rng, grain_.data());
            const long long a = std::llround(j * (sr_ / kFrameRate)) - ns_.N / 2;
            for (int i = 0; i < ns_.N; i++) { const long long s = a + i; if (s >= v.ns) v.ring[s & (kRing - 1)] += grain_[i]; }
        }
    }
    static void shift(Voice& v) {
        v.f0[0] = v.f0[1]; std::memcpy(v.H[0], v.H[1], sizeof v.H[0]); std::memcpy(v.N[0], v.N[1], sizeof v.N[0]);
        std::swap(v.tab[0], v.tab[1]); v.wtOn[0] = v.wtOn[1]; v.sh[0] = v.sh[1];
    }

    void renderVoice(Voice& v, float* out, int n) {
        const double hop = sr_ / kFrameRate;
        const bool body = par_.body > 0;
        double ph[64], tt[64]; float tmp[64];
        int done = 0;
        while (done < n && v.on) {
            if (v.tail) {   // task CX-E4: only the body rings
                const int m = std::min(n - done, 64);
                std::memset(tmp, 0, sizeof(float) * (size_t)m); bodyRun(v, tmp, out + done, m);
                done += m;
                if (!body || v.quiet > (long long)(0.1 * sr_)) { v.on = false; v.tail = false; }
                continue;
            }
            const long long end = (long long)std::ceil((v.k + 1) * hop - 1e-9);
            const int m = (int)std::min<long long>(n - done, std::min<long long>(end - v.ns, 64));
            if (m > 0) {
                float* dst = out + done;
                if (body) { std::memset(tmp, 0, sizeof(float) * (size_t)m); dst = tmp; }
                const int K = topHarm(v.H[0], v.H[1]);
                const bool v2 = v.wtOn[0] || v.wtOn[1] || v.sh[0].nc > 0 || v.sh[1].nc > 0;
                if (K > 0 || v2) harmonics(v.phi, v.f0[0], v.f0[1], v.H[0], v.H[1], K, (v.ns - v.k * hop) / hop, 1.0 / hop, m, sr_, dst,
                                           v2 ? ph : nullptr, v2 ? tt : nullptr);
                if (v2) wtShaper(ph, tt, m, v.wtOn[0] ? v.tab[0] : nullptr, v.wtOn[1] ? v.tab[1] : nullptr, v.sh[0], v.sh[1], dst);
                for (int i = 0; i < m; i++) { float& r = v.ring[(v.ns + i) & (kRing - 1)]; dst[i] += r; r = 0; }
                if (body) bodyRun(v, tmp, out + done, m);
                v.ns += m; done += m;
            }
            if (v.ns >= end) {
                v.k++;
                if (v.endAt >= 0 && v.k >= v.endAt) {
                    if (body) { v.tail = true; v.quiet = 0; continue; }   // the body rings on
                    v.on = false; break;
                }
                shift(v); frame(v, v.k + 1);
            }
        }
    }
    // task CX-E4: the voice's sound x through its body, mixed by Body into out (added)
    void bodyRun(Voice& v, const float* x, float* out, int m) {
        const double b = par_.body;
        const bool str = btype_ == phy::BodyType::String;
        for (int i = 0; i < m; i++) {
            const double y = phy::softLimit((str ? v.sb.tick(x[i]) : v.mb.tick(x[i])) * kBodyGain, 0.5, 1.0);   // a resonance never runs away
            out[i] += (float)((1 - b) * x[i] + b * y);
            if (std::fabs(y) < 1e-7 && std::fabs(x[i]) < 1e-7) v.quiet++; else v.quiet = 0;
        }
    }
    // task CX-E4: the body follows the voice's pitch (each control frame) and the Body knobs
    void bodyTune(Voice& v, double f0) {
        if (par_.body <= 0 || f0 <= 0) return;
        const int kind = (int)btype_;
        if (kind != v.bodyKind) { v.mb.reset(); v.sb.reset(); v.bodyKind = kind; }
        if (btype_ == phy::BodyType::String) v.sb.tune(f0, par_.bdec, par_.bbright, sr_);
        else v.mb.tune(btype_, f0, par_.bdec, par_.bbright, sr_);
        v.bodyF0 = f0;
    }
    // task CX-E4: the room (model A's impulse, Room size, Light); the wanted impulse is prepared a few partitions per block
    void roomKeep() {
        const Model* A = mx_[0].load(std::memory_order_acquire);
        if (par_.room <= 0) { if (roomLeft_ > 0 || roomOn_) { room_.clear(); roomLeft_ = 0; roomOn_ = false; } return; }
        room_.request(A, par_.rsize, A && A->light, false);
        roomOn_ = room_.any;
    }
    void roomRun(float* x, int n, bool live) {
        if (!roomOn_) { roomLeft_ = 0; return; }
        bool in = live; if (!in) for (int i = 0; i < n && !in; i++) in = x[i] != 0.f;
        room_.process(x, x, n, par_.room);
        if (in) roomLeft_ = room_.tail(); else roomLeft_ -= n;
        if (roomLeft_ <= 0) { roomLeft_ = 0; room_.clear(); }
    }

    const Voice* newest() const { const Voice* b = nullptr; for (const Voice& v : v_) if (v.on && (!b || v.born > b->born)) b = &v; return b; }
    static float pack3(const uint8_t* b) { return (float)(b[0] + 256 * b[1] + 65536 * b[2]); }
    static uint8_t db8(double a) { if (a <= 0) return 0; const double d = 20 * std::log10(a); return (uint8_t)std::lround(255 * clampd((d + 80) / 80, 0, 1)); }
    void publishStatus() { drV_[0] = 1; drV_[1] = (float)statusA_; drSeq_.fetch_add(1, std::memory_order_release); }
    // the display report (docs/cortex-engine.md): 64 numbers, at most 30 a second, nothing while idle
    void publish(const Voice* v) {
        float* o = drV_;
        o[0] = 1; o[1] = (float)statusA_;
        int live = 0; for (const Voice& x : v_) live += x.on; o[2] = (float)live;
        o[3] = v ? (float)v->lastF0 : 0.f; o[4] = v ? (float)v->lastDb : -100.f;
        o[5] = audA_ ? (float)(1000.0 * L_ / sr_ + (!studioA_ && v && v->voiced && v->lastF0 > 0 ? 2000.0 / v->lastF0 : 0)) : 0.f;   // task CX-E2
        const Model* B = mx_[1].load(std::memory_order_relaxed); o[6] = B ? (float)par_.morph : 0.f;
        uint8_t hb[66] = {}, nb[18] = {}, ab[24] = {}; int hn = 0;
        if (v) {
            for (int k = 0; k < kHarm; k++) { hb[k] = db8(v->H[1][k]); if (v->H[1][k] > 0) hn = k + 1; }
            for (int b = 0; b < 16; b++) nb[b] = db8(0.25 * (v->N[1][4 * b] + v->N[1][4 * b + 1] + v->N[1][4 * b + 2] + v->N[1][4 * b + 3]));
            for (int u = 0; u < kUnits; u++) { const double a = std::max(0.f, v->act[u]); ab[u] = (uint8_t)std::lround(255 * a / (1 + a)); }
        }
        o[7] = (float)hn;
        for (int i = 0; i < 22; i++) o[8 + i] = pack3(hb + 3 * i);
        for (int i = 0; i < 6; i++) o[30 + i] = pack3(nb + 3 * i);
        for (int i = 0; i < 8; i++) o[36 + i] = pack3(ab + 3 * i);
        // task CX-E3: [44] flags (1 model A is v2, 2 a performer plays MIDI, 4 the wavetable sounds, 8 the shaper sounds),
        // [45] wavetable level dB (sum of |coefficients|), [46] shaper gain dB, [47..50] the map's weights A B C D (0..1)
        const Model* A = mx_[0].load(std::memory_order_relaxed);
        o[44] = (float)((A && A->v2 ? 1 : 0) | (A && A->perf && v != &aud_ ? 2 : 0) | (v && v->wtOn[1] ? 4 : 0) | (v && v->sh[1].nc ? 8 : 0));
        o[45] = v ? (float)v->wtDb : -100.f; o[46] = v ? (float)v->shDb : -100.f;
        for (int i = 0; i < kMaxModels; i++) o[47 + i] = v ? v->w[i] : (i == 0 ? 1.f : 0.f);
        for (int i = 51; i < kDrN; i++) o[i] = 0;
        // a live microphone: [51] 1 = it listens, [52] how much it is turned up (dB), [53] loops from the speakers it stopped
        if (audA_ && live_) { o[51] = 1; o[52] = (float)mic_.db(); o[53] = (float)mic_.loops(); }
        drSeq_.fetch_add(1, std::memory_order_release);
    }

public:
    Cortex() { scr_.make(kMaxH, 9); wif_.make(); loadA(); }   // control side: the default model (Proxima beam) is ready before any setJson

private:
    Voice v_[kV];
    // task CX-E2: audio in
    static constexpr int kDry = 32768, kFq = 64;
    bool audA_ = false, studioA_ = false, lowA_ = false, pipeOn_ = false;
    Voice aud_; Resampler16 rs_; Tracker tr_; Feat fq_[kFq]; long long fqTop_ = 0;
    std::vector<float> dry_; long long inCnt_ = 0, outCnt_ = 0, zeroRun_ = 0; int L_ = 0; double stG_ = -1; int gateClosed_ = 0;
    MicLevel mic_; bool live_ = false; bool open_[kFq] = {}; float duck_ = 1;
    std::vector<float> late_; long long lateW_ = 1 << 20; long lateLeft_ = 0;
    Par par_; bool dirty_ = true;
    std::string nameA_ = "proxima-beam", nameB_ = "none", fileA_, fileB_, src_ = "MIDI", errA_;
    std::shared_ptr<const Model> hold_[kMaxModels];
    std::atomic<const Model*> mx_[kMaxModels]{};
    std::string nameC_ = "none", nameD_ = "none", fileC_, fileD_;
    int statusA_ = 0;
    NoiseShared ns_; std::vector<float> grain_;
    Decoder::Scratch scr_;
    alignas(32) float act_[kMaxH];
    long long born_ = 0; uint32_t hrng_ = 0xC0E7E421u;
    long long now_ = 0, lastOff_ = -1; int lastPitch_ = -1; bool legNext_ = false;   // task CX-E3: the performer's note stream
    Ctl ctl_[kMaxModels]; WaveIfft wif_; alignas(32) float rawM_[152]; double wtAmp_ = 0;
    // task CX-E4: body type, the device's room
    phy::BodyType btype_ = phy::BodyType::String; Room room_; long long roomLeft_ = 0; bool roomOn_ = false;
    static constexpr double kBodyGain = 0.25;   // -12 dB: a tone at the body's pitch rings up by 10 to 40 dB; Body 100 % then sits near the dry level (psy-bass-v2)
    int held_[16] = {}; int heldN_ = 0;
    double pm_ = 1; int sub_ = 0; double repAt_ = 0; bool repLive_ = false;
    float drV_[kDrN] = {}; std::atomic<uint32_t> drSeq_{0};
};

}  // namespace
REGISTER_AL_INSTRUMENT("cortex", Cortex);
}  // namespace inst
}  // namespace al
