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
// shift; Mix against the dry input delayed by the same latency() that delay compensation gets. MIDI notes do nothing then.
// Not yet (later stages, as the plan says): performer, wavetable, shaper, Map C/D (CX-E3), body and room (CX-E4). Their ids
// are read and kept, and change nothing here.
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
    alignas(32) float hA[kMaxH]; alignas(32) float hB[kMaxH];
    const Model* mA = nullptr; const Model* mB = nullptr;
    double startDb = -100, pkDb = -100, relDb = -100; long long relFrame = 0;
    double st = 60, glideFrom = 60; long long glideAt = 0; int glideFrames = 0;   // semitones (MIDI)
    double humanCt = 0, humanDb = 0;
    uint32_t rng = 0x9E3779B9u;
    float ring[kRing];
    double lastF0 = 0, lastDb = -100; bool voiced = false; float act[kUnits];
};

struct Par {
    double morph = 0, oct = 0, tune = 0, breath = 0, tone = 0, level = 0, glide = 0, dyn = 100, fshift = 0;
    double vib = 100, vrate = 5.5, scoop = 100, human = 50; int voices = 4;
    double lh = 0, ln = 0; int hcount = 64; double oddeven = 0;
    double gate = -55, snap = 0, mix = 1;   // task CX-E2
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
        Instrument::prepare(sampleRate);
        setupAudio();
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "ma") { nameA_ = v; loadA(); }
        else if (key == "mb") { nameB_ = v; loadB(); }
        else if (key == "mapath") { fileA_ = v; loadA(); }   // a project's own model: scene_load turns "mafile" (next to the scene) into a path
        else if (key == "mbpath") { fileB_ = v; loadB(); }
        else if (key == "src") { src_ = v; audA_ = v == "Audio" || v == "Sidechain"; }
        else if (key == "lat") studioA_ = v == "Studio";
        else if (key == "low") lowA_ = v == "On";
    }
    // ---- task CX-E2: audio in. The track's sound (Effect mode: its clips or buffer) or the monitored input arrives here before
    // each process(), mono. Sidechain plays the track's own input until lane K hands instruments a key input (named in the log).
    bool wantsInput() const override { return audA_; }
    int latency() const override { return audA_ ? L_ : 0; }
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
        for (Voice& v : v_) { v.on = false; std::memset(v.ring, 0, sizeof v.ring); }
        born_ = 0; hrng_ = 0xC0E7E421u; sub_ = 0; repAt_ = 0; repLive_ = false; pitchModReset(); pm_ = 1; dirty_ = true;
    }
    void changed(const std::string&) override { dirty_ = true; }
    void settle() override { readPar(); setupAudio(); }
    void onNoteOn(int pitch, double vel) override {
        readPar();
        if (audA_) return;   // audio in: the input plays it, notes do nothing
        const Model* A = mA_.load(std::memory_order_acquire);
        if (!A) return;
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
            v.released = true; v.relFrame = v.k + 1; v.relDb = v.lastDb;
        }
    }
    void onAllOff() override {
        heldN_ = 0;
        for (Voice& v : v_) if (v.on && !v.released) { v.released = true; v.relFrame = v.k + 1; v.relDb = v.lastDb; }
    }
    void renderSpan(float* L, float* R, int n) override {
        if (dirty_) readPar();
        std::memset(L, 0, sizeof(float) * (size_t)n);
        if (audA_) { renderAudio(L, n); std::memcpy(R, L, sizeof(float) * (size_t)n); return; }
        bool any = false; for (const Voice& v : v_) any |= v.on;
        if (!any) { if (repLive_) { repLive_ = false; publish(nullptr); } std::memcpy(R, L, sizeof(float) * (size_t)n); return; }
        const double g = dbg(par_.level);
        for (int i0 = 0; i0 < n; ) {
            const int m = std::min(n - i0, kSub - sub_);
            if (sub_ == 0) pm_ = pitchMod(sr_ / kSub);
            for (Voice& v : v_) if (v.on) renderVoice(v, L + i0, m);
            sub_ = (sub_ + m) % kSub; i0 += m;
        }
        for (int i = 0; i < n; i++) { const float y = (float)(L[i] * g); L[i] = R[i] = std::isfinite(y) ? y : 0.f; }
        repAt_ += n;
        if (repAt_ >= sr_ / 30) { repAt_ = 0; repLive_ = true; publish(newest()); }   // the report: at most 30 a second
    }

private:
    // ---- models (control side) ----
    void loadA() { std::string e; auto m = model(fileA_.empty() ? nameA_ : fileA_, e); holdA_ = m; mA_.store(m.get(), std::memory_order_release);
        statusA_ = m ? 1 : (e.empty() ? 0 : -1); errA_ = e; publishStatus(); }
    void loadB() { std::string e; auto m = model(fileB_.empty() ? nameB_ : fileB_, e); holdB_ = m; mB_.store(m.get(), std::memory_order_release); }

    void readPar() {
        dirty_ = false; Par& q = par_;
        q.morph = p("morph") / 100; q.oct = std::round(p("oct")); q.tune = p("tune"); q.breath = p("breath"); q.tone = p("tone") / 100;
        q.level = p("level"); q.glide = p("glide"); q.dyn = p("dyn") / 100; q.fshift = p("fshift"); q.vib = p("vib") / 100;
        q.vrate = p("vrate"); q.scoop = p("scoop") / 100; q.human = p("human") / 100; q.voices = (int)clampd(std::lround(p("voices")), 1, kV);
        q.gate = p("gate"); q.snap = p("snap") / 100; q.mix = p("mix") / 100;   // task CX-E2
        q.lh = p("lh"); q.ln = p("ln"); q.hcount = (int)clampd(std::lround(p("hcount")), 8, 64); q.oddeven = p("oddeven") / 100;
    }
    void pushHeld(int pitch) { dropHeld(pitch); if (heldN_ < 16) held_[heldN_++] = pitch; }
    void dropHeld(int pitch) { int w = 0; for (int i = 0; i < heldN_; i++) if (held_[i] != pitch) held_[w++] = held_[i]; heldN_ = w; }
    double hrand() { return xorshift(hrng_); }   // -1..1

    void start(Voice& v, int pitch, double vel, const Model* A) {
        const bool fresh = !v.on;
        v.pitch = pitch; v.vel = vel; v.born = ++born_; v.released = false; v.endAt = -1;
        v.humanCt = par_.human * 6 * hrand(); v.humanDb = par_.human * 2 * hrand();
        v.st = v.glideFrom = pitch; v.glideFrames = 0;
        v.pkDb = -10 + (-60 + 50 * clampd(vel, 0, 1) + 10) * par_.dyn;
        if (fresh) {   // a voice from silence: fresh GRU state, phase and noise (docs/cortex-dsp.md 3: reset on a note from silence)
            v.mA = A; v.mB = nullptr; std::memset(v.hA, 0, sizeof v.hA); std::memset(v.hB, 0, sizeof v.hB);
            v.phi = 0; std::memset(v.ring, 0, sizeof v.ring); v.rng = 0x9E3779B9u ^ (uint32_t)(v.born * 0x2545F491u);
            v.startDb = -100; v.ns = 0; v.k = 0; v.noteFrame = 0; v.on = true;
            frame(v, 0); shift(v); frame(v, 1);
        } else {       // stolen: the note starts again on the voice's own clock, from the level it had
            v.startDb = v.lastDb; v.noteFrame = v.k + 1;
        }
    }
    void legato(Voice& v, int pitch, double vel) {
        (void)vel;
        v.glideFrom = currentSt(v, v.k + 1); v.st = pitch; v.pitch = pitch; v.glideAt = v.k + 1;
        v.glideFrames = (int)std::lround(par_.glide / 1000.0 * kFrameRate);
        v.released = false;
    }
    double currentSt(const Voice& v, long long j) const {
        if (v.glideFrames <= 0 || j >= v.glideAt + v.glideFrames) return v.st;
        const double t = (double)(j - v.glideAt) / v.glideFrames; return v.glideFrom + (v.st - v.glideFrom) * clampd(t, 0, 1);
    }

    // ---- task CX-E2: audio in ----
    // control side: the pipeline for the current rate and modes; L_ = the fixed delay from input to output (reported to delay
    // compensation): one frame (the decoder runs one frame ahead) + the resampler + Studio's look-ahead (10 frames)
    void setupAudio() {
        rs_.make(sr_); tr_.make(lowA_, studioA_);
        if (dry_.size() != (size_t)kDry) dry_.assign((size_t)kDry, 0.f);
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
        rs_.push(x, [this](float y) {
            if (!tr_.push(y)) return;
            const long long k = tr_.frames - 1;
            if (!studioA_) { fq_[k & (kFq - 1)] = tr_.live; fqTop_ = k; }
            else if (tr_.studioNew) { const long long q = k - kLag; fq_[q & (kFq - 1)] = tr_.studio; fqTop_ = q; tr_.studioNew = false; }
        });
    }
    void renderAudio(float* out, int n) {
        if (!pipeOn_) { if (inCnt_ == 0) return; pipeOn_ = true; }
        const long long need = outCnt_ + n - inCnt_;   // no input for this span (the transport stopped, monitoring ended): zeros
        if (need > 0) { for (long long i = 0; i < need; i++) push1(0.f); zeroRun_ += need; }
        if (zeroRun_ > (long long)sr_ && !aud_.on) { stopAudio(); return; }
        if (zeroRun_ > (long long)sr_ && aud_.lastDb <= -99) { stopAudio(); return; }   // 1 s with no input and silent: idle, no cost
        const Model* A = mA_.load(std::memory_order_acquire);
        const long long sp = outCnt_ - L_; const int pre = sp < 0 ? (int)std::min<long long>(n, -sp) : 0;
        if (pre < n && A) {
            if (!aud_.on) startAudio(A);
            renderVoice(aud_, out + pre, n - pre);
        }
        const double g = dbg(par_.level), m = par_.mix;
        for (int i = 0; i < n; i++) {
            const long long d = outCnt_ + i - L_; const float dry = d >= 0 ? dry_[d & (kDry - 1)] : 0.f;
            const float y = (float)(out[i] * g * m + dry * (1 - m)); out[i] = std::isfinite(y) ? y : 0.f;
        }
        outCnt_ += n;
        repAt_ += n;
        if (repAt_ >= sr_ / 30) { repAt_ = 0; repLive_ = true; publish(aud_.on ? &aud_ : nullptr); }
    }
    void startAudio(const Model* A) {
        Voice& v = aud_;
        v.audio = true; v.mA = A; v.mB = nullptr; std::memset(v.hA, 0, sizeof v.hA); std::memset(v.hB, 0, sizeof v.hB);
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
        else if (++gateClosed_ == kFrameRate) { std::memset(v.hA, 0, sizeof v.hA); std::memset(v.hB, 0, sizeof v.hB); }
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

    // control frame j of voice v into slot 1: inputs -> decoder(s) -> controls -> layer gains; then its noise grain into the ring
    void frame(Voice& v, long long j) {
        const Model* A = mA_.load(std::memory_order_acquire); const Model* B = mB_.load(std::memory_order_acquire);
        if (!A) { std::memset(v.H[1], 0, sizeof v.H[1]); std::memset(v.N[1], 0, sizeof v.N[1]); v.endAt = (int)j; return; }
        if (v.mA != A) { v.mA = A; std::memset(v.hA, 0, sizeof v.hA); }
        if (v.mB != B) { v.mB = B; std::memset(v.hB, 0, sizeof v.hB); }
        double f0, ld; float x[5]; bool end = false;
        if (v.audio) audioFrame(v, j, f0, ld, x);
        else {
        const double t = (double)(j - v.noteFrame) / kFrameRate;
        // loudness (dB)
        if (!v.released || j < v.relFrame) {
            const double a = clampd(t / 0.01, 0, 1), dec = v.pkDb + v.humanDb - 6 * clampd(t / 0.3, 0, 1);
            ld = v.startDb + (dec - v.startDb) * a;
        } else ld = v.relDb - 40 * ((double)(j - v.relFrame) / kFrameRate) / 0.15;
        end = v.released && ld <= -100;
        ld = std::max(-100.0, ld);
        // pitch (semitones), then Hz with the wheel's factor
        double st = currentSt(v, j) + 12 * par_.oct + par_.tune + v.humanCt / 100;
        st -= 0.5 * par_.scoop * std::pow(1 - clampd(t / 0.06, 0, 1), 2);
        st += 0.15 * par_.vib * clampd((t - 0.3) / 0.5, 0, 1) * std::sin(kTwoPi * par_.vrate * t);
        f0 = clampd(440.0 * std::pow(2.0, (st - 69) / 12) * pm_, 20, sr_ * 0.49);
        x[0] = (float)((69 + 12 * std::log2(f0 / 440)) / 127); x[1] = (float)clampd((ld + par_.fshift + 100) / 100, 0, 1); x[2] = x[3] = x[4] = 0;
        }
        float* Hh = v.H[1]; float* Nn = v.N[1];
        A->dec.step(v.hA, x, raw_, act_, scr(A));
        controls(raw_, f0, A->bandHz, sr_, A->noiseBias, Hh, Nn);
        double band = A->bandHz, nref = A->noiseRefSr;
        if (B && par_.morph > 0) {
            B->dec.step(v.hB, x, rawB_, nullptr, scr(B));
            float hb[kHarm], nb[kNoise]; controls(rawB_, f0, B->bandHz, sr_, B->noiseBias, hb, nb);
            // Blend (decision of CX-E1, docs/cortex-engine.md): the SHAPE on a log scale (each normalised amplitude and band gain
            // by its geometric mean, so a half-way tone is one sound between the two), the LEVEL linearly (sum of harmonic
            // amplitudes, mean noise gain). A pure log blend of the levels went 20 dB under both models when one of them is
            // nearly silent in a layer (Psy bass has almost no harmonics at middle C: beam 0.25, bass 0.0002 -> 0.007).
            const float m = (float)par_.morph;
            auto blend = [m](float* a, const float* b, int n) {
                double sa = 0, sb = 0, sm = 0;
                for (int k = 0; k < n; k++) { sa += a[k]; sb += b[k]; }
                for (int k = 0; k < n; k++) {
                    const double x = sa > 1e-12 ? a[k] / sa : 0, y = sb > 1e-12 ? b[k] / sb : 0;
                    a[k] = (float)((x == 0 || y == 0) ? (1 - m) * x + m * y : std::exp((1 - m) * std::log(x) + m * std::log(y))); sm += a[k];
                }
                const double lv = (1 - m) * sa + m * sb, r = sm > 1e-12 ? lv / sm : 0;
                for (int k = 0; k < n; k++) a[k] = (float)(a[k] * r);
            };
            blend(Hh, hb, kHarm); blend(Nn, nb, kNoise);
            band = std::min(band, B->bandHz);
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
        if (end) { std::memset(Hh, 0, sizeof v.H[1]); std::memset(Nn, 0, sizeof v.N[1]); v.endAt = (int)j; }
        else { for (int k = 0; k < kHarm; k++) Hh[k] = (float)(Hh[k] * hg); for (int b = 0; b < kNoise; b++) Nn[b] = (float)(Nn[b] * ng); }
        v.f0[1] = f0; v.lastF0 = f0; v.lastDb = ld;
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
    }
    // one scratch for every model size: the padding columns of every matrix are zeros, so what a larger model left beyond
    // H + 5 adds nothing
    Decoder::Scratch& scr(const Model*) { return scr_; }

    void renderVoice(Voice& v, float* out, int n) {
        const double hop = sr_ / kFrameRate;
        int done = 0;
        while (done < n && v.on) {
            const long long end = (long long)std::ceil((v.k + 1) * hop - 1e-9);
            const int m = (int)std::min<long long>(n - done, std::min<long long>(end - v.ns, 64));
            if (m > 0) {
                const int K = topHarm(v.H[0], v.H[1]);
                if (K > 0) harmonics(v.phi, v.f0[0], v.f0[1], v.H[0], v.H[1], K, (v.ns - v.k * hop) / hop, 1.0 / hop, m, sr_, out + done);
                for (int i = 0; i < m; i++) { float& r = v.ring[(v.ns + i) & (kRing - 1)]; out[done + i] += r; r = 0; }
                v.ns += m; done += m;
            }
            if (v.ns >= end) {
                v.k++;
                if (v.endAt >= 0 && v.k >= v.endAt) { v.on = false; break; }
                shift(v); frame(v, v.k + 1);
            }
        }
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
        const Model* B = mB_.load(std::memory_order_relaxed); o[6] = B ? (float)par_.morph : 0.f;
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
        for (int i = 44; i < kDrN; i++) o[i] = 0;
        drSeq_.fetch_add(1, std::memory_order_release);
    }

public:
    Cortex() { scr_.make(kMaxH, 5); loadA(); }   // control side: the default model (Proxima beam) is ready before any setJson

private:
    Voice v_[kV];
    // task CX-E2: audio in
    static constexpr int kDry = 32768, kFq = 64;
    bool audA_ = false, studioA_ = false, lowA_ = false, pipeOn_ = false;
    Voice aud_; Resampler16 rs_; Tracker tr_; Feat fq_[kFq]; long long fqTop_ = 0;
    std::vector<float> dry_; long long inCnt_ = 0, outCnt_ = 0, zeroRun_ = 0; int L_ = 0; double stG_ = -1; int gateClosed_ = 0;
    Par par_; bool dirty_ = true;
    std::string nameA_ = "proxima-beam", nameB_ = "none", fileA_, fileB_, src_ = "MIDI", errA_;
    std::shared_ptr<const Model> holdA_, holdB_;
    std::atomic<const Model*> mA_{nullptr}, mB_{nullptr};
    int statusA_ = 0;
    NoiseShared ns_; std::vector<float> grain_;
    Decoder::Scratch scr_;
    alignas(32) float raw_[136]; alignas(32) float rawB_[136]; alignas(32) float act_[kMaxH];
    long long born_ = 0; uint32_t hrng_ = 0xC0E7E421u;
    int held_[16] = {}; int heldN_ = 0;
    double pm_ = 1; int sub_ = 0; double repAt_ = 0; bool repLive_ = false;
    float drV_[kDrN] = {}; std::atomic<uint32_t> drSeq_{0};
};

}  // namespace
REGISTER_AL_INSTRUMENT("cortex", Cortex);
}  // namespace inst
}  // namespace al
