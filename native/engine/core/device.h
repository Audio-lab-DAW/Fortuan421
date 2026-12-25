// The engine core's device interface (task NB-N3a).
//
// A device takes a stereo block and writes a stereo block. The ported worklet devices are wrapped in
// WorkletShell, which repeats what the web engine's worklet bundle does around every processor (dnGuard and
// dnFlush in WLSRC, index.html):
//   - skip on silence: once the input has been exactly silent for more than 3 seconds the device is not run
//     and outputs zeros, and its state stands still until sound comes back;
//   - every 16 blocks that ran, state values below 1e-30 (in size) are set to exactly zero.
// Both change the bits of the output, so a port that leaves them out cannot match the web engine.
//
// Design rule from the picks (U-questions, NM1): the engine keeps all state and the interface is a view on it.
// So a device exposes its settings (set) and its meter values (meters) and nothing about drawing.
#pragma once
#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>
#include "jsmath.h"
#include "params.h"
#include "apprandom.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif
#include <cstdint>

namespace al {

// The floating-point state Chromium renders its own audio nodes in (task NB-N3e): DenormalDisabler on the audio
// thread, i.e. flush-to-zero and denormals-are-zero on x86 (MXCSR | 0x8040), FZ on ARM64 (FPCR bit 24). Measured:
// without it the Pro EQ differed from the browser only where the test signal's tail falls under 1.2e-38. The
// worklets' JavaScript runs with denormals kept (WebFloatState in graph.h, N3c), so each kind of device gets its own.
struct NodeFloatState {
#if defined(__x86_64__) || defined(_M_X64)
    unsigned int saved;
    NodeFloatState() { saved = _mm_getcsr(); _mm_setcsr((saved | 0x8040u) & ~0x6000u); }
    ~NodeFloatState() { _mm_setcsr(saved); }
#elif defined(__aarch64__)
    uint64_t saved;
    NodeFloatState() { __asm__ volatile("mrs %0, fpcr" : "=r"(saved)); uint64_t v = (saved | (1ull << 24)) & ~(3ull << 22); __asm__ volatile("msr fpcr, %0" : : "r"(v)); }
    ~NodeFloatState() { __asm__ volatile("msr fpcr, %0" : : "r"(saved)); }
#else
    NodeFloatState() {}
#endif
    NodeFloatState(const NodeFloatState&) = delete;
    NodeFloatState& operator=(const NodeFloatState&) = delete;
};

struct RenderContext {
    double sampleRate = 48000;
    WorkletRandom random;  // Math.random of the worklet scope: one per audio context
    // first frame of the block being rendered; currentTime = currentFrame / sampleRate. task NB H26 (two buffers): one value
    // per thread, so the device's thread (the live path) and the playback path's thread each see their own block's frame
    struct ThreadFrame {
        static double& v() { static thread_local double x = 0; return x; }
        operator double() const { return v(); }
        ThreadFrame& operator=(double d) { v() = d; return *this; }
    } currentFrame;
    // task ARA stage 2: whether the block being rendered on this thread is the song playing (false: the transport stands
    // still and only live playing is rendered). Plug-ins that play the song themselves (ARA) read it.
    static bool& rolling() { static thread_local bool x = true; return x; }
    // The web engine's render quantum, the grid its worklet bundle keeps its rules on: 128 while playing,
    // 512 in the app's export (renderSizeHint in renderMix). Up to 4096.
    int quantum = 128;
    // The song's tempo and the beat the render starts at (S.bpm and SIDE_B0 in the app): the devices that run in time
    // with the song read them (the Sidechain device's pump, task NB-N3g).
    // task NB tempo (NP 7's 'NB needs', 5 Dec): with a tempo map the page puts every beat on the engine's straight line at the
    // scene's bpm (the line), and the scene's 'tmap' says where the song really is; each block, the thread that renders it
    // gets the song's own tempo and beat0 here (beat0 + currentFrame x bpm / 60 / rate = the song's beat at the block's
    // start), so tempo-synced devices follow the map. One value per thread (the two buffers' threads render different
    // frames); every other thread, and every song without a map, reads the scene's values (base), unchanged.
    template <int I> struct ThreadTempo {
        double base;
        // task W2-C: the name the threads' values go by. A graph made for an edit takes the name of the one it follows
        // (BusGraph::follow), so a device kept from that one, which reads its own context, hears the tempo of the new one
        const void* as = nullptr;
        const void* me() const { return as ? as : this; }
        ThreadTempo(double d = 0) : base(d) {}
        ThreadTempo& operator=(double d) { base = d; return *this; }
        struct Slot { const void* who = nullptr; double v = 0; };
        static Slot& slot() { static thread_local Slot s; return s; }
        operator double() const { const Slot& s = slot(); return s.who == me() ? s.v : base; }
        void here(double v) { Slot& s = slot(); s.who = me(); s.v = v; }
        void off() { Slot& s = slot(); if (s.who == me()) s.who = nullptr; }
        bool on() const { return slot().who == me(); }
    };
    ThreadTempo<0> bpm = 120;
    ThreadTempo<1> beat0 = 0;
    // the scene's tempo, the line every frame and beat of the engine is counted on (never the per-thread value)
    double lineBpm() const { return bpm.base > 1 ? bpm.base : 120; }
    void tempoHere(double b, double b0) { bpm.here(b); beat0.here(b0); }
    void tempoOff() { bpm.off(); beat0.off(); }
    // this thread renders a song with a tempo map now (bpm and beat0 are the song's own at this block)
    bool tempoMapped() const { return bpm.on(); }
    // The app's RND() (apprandom.h): seeded as the app seeds it for an export or a test, so the devices that draw
    // random numbers when they are made (the Space reverb's impulse, task NB-N3i) draw the same ones in the same
    // order. Null: each such device uses a generator of its own (Math.random's role: any numbers).
    AppRandom* appRandom = nullptr;
    // task NB FX run 47: the playing project's analysis devices hand what passes to the meter thread (dev_tap.h); an export's do not
    bool taps = false;
    double currentTime() const { return currentFrame / sampleRate; }
};

// What a ported processor implements. process() is the body of the worklet's process(); flushTiny() zeroes the
// state values dnFlush would find (own numeric fields, plain number arrays up to 64 long, Float64Arrays up to 64
// long; never Float32Arrays or longer arrays).
struct Processor {
    virtual ~Processor() = default;
    Params p;  // this.p
    int pv = 0;  // this.pv: counts settings that arrived as messages after the device was made
    // processorOptions.p: the settings the worklet is made with (no message, pv stays)
    void init(const JValue& np) { p.assign(np); }
    // task NB FX run 47: called once on the loading thread after init (Chain::add), before the first block
    virtual void ready() {}
    // port.onmessage {p}: Object.assign(this.p, d.p); this.pv++
    virtual void set(const JValue& np) { p.assign(np); pv++; }
    // ---- task VE3 (alengine 1.42): one number by its place in the settings, for the parameter table (param_table.h). The audio
    // thread that owns the device finds the place once (numIdx) and then writes the number where it is: no text, no merge, no
    // allocation. A device with its own set() (a dirty flag, new coefficients) is told through that same set() with an empty
    // object, so setNum(idx, v) does exactly what set({key: v}) does when the settings already hold the key. ----
    int numIdx(const std::string& key) const { for (size_t i = 0; i < p.v.o.size(); i++) if (p.v.o[i].first == key) return (int)i; return -1; }
    bool numAt(int idx, std::string_view key) const { return idx >= 0 && (size_t)idx < p.v.o.size() && p.v.o[(size_t)idx].first == key; }
    double numGet(int idx) const { return Params::toNumber(p.v.o[(size_t)idx].second); }
    static const JValue& noChange() { static const JValue e = [] { JValue j; j.t = JValue::Object; return j; }(); return e; }
    virtual void setNum(int idx, double v) { JValue& x = p.v.o[(size_t)idx].second; x.t = JValue::Number; x.n = v; set(noChange()); }
    // ---- end task VE3 ----
    // true: the device puts its own Gain (p.og, dB) on its output; false: Chain::process does it after the device
    virtual bool ownGain() const { return false; }
    virtual void process(const float* L, const float* R, float* oL, float* oR, int n) = 0;
    virtual void flushTiny() = 0;
    virtual std::vector<std::pair<std::string, double>> meters() const { return {}; }
    // task PW 3 (alengine 0.70): what the page's display of this device reads (the numbers its web worklet posts), for the meter
    // line's "dr". Writes at most DR_MAX numbers into o (alengine 0.81: 64, was 8) and returns how many (0: nothing to report); seq counts the device's report
    // windows (one per window, so the page adds as many history entries as the web worklet would have posted). Read-only, no allocation.
    static constexpr int DR_MAX = 64;   // task NB 0.81 (BH2 E3's 'NB needs': Black Hole's display is 56 numbers)
    virtual int drRead(float* o, uint32_t& seq) const { (void)o; (void)seq; return 0; }
    // A worklet whose dnGuard has run=true (the meter, tape stop) keeps running on silence.
    virtual bool runsOnSilence() const { return false; }
    // task NB 1.21 (perf row 34, API-39's 'NB needs'): a device whose runsOnSilence() is true only for its TAIL (a reverb, a delay,
    // a smear) returns how long (seconds, at least 3) its own output may stay under -140 dB with silent input before the tail is
    // over (its longest delay line, so a repeat after a quiet gap is never lost). The shell then stops calling it, like any other
    // silent device, until sound arrives again. 0: not used (the device runs on silence for as long as it says so).
    virtual double tailSleepSec() const { return 0; }
    // A device the web engine builds from browser nodes (the Pro EQ, task NB-N3e), not an AudioWorklet: the
    // worklet bundle's rules (silence, tiny values, the quantum grid) do not apply, and it keeps a mono input mono.
    virtual bool worklet() const { return true; }
    // Frames the device's output is late beyond what the web engine's node is, because the engine's calls are off the
    // browser's grid (task NB-N3g, dev_shape.h); maxAddedLatency: the most it can be (known before the first call).
    virtual int addedLatency() const { return 0; }
    virtual int maxAddedLatency() const { return 0; }
    // How many frames late the device hands its sound on by design (a look-ahead, a spectral frame, a linear-phase filter), with
    // the settings it holds now: the old app's fxLat. The bus graph's delay compensation counts it on every track, group and
    // return.
    virtual int lookAhead() const { return 0; }
    // The Stage's room (dev_stage.h): how much of this device's output the room's ring gets, 0 or more; -1: not such a device.
    // Read by the bus graph for a scene input with "sp": true, from the thread that sums that input (so: an atomic behind it).
    virtual float stageSend() const { return -1.f; }
    // task W2-C: a device that only stands for something that lives longer (a plug-in): which one. Null for every other device
    virtual const void* shared() const { return nullptr; }
    // The device works in whole blocks (GridDevice): a call must not be cut into smaller pieces, or it has to hold a block back
    virtual bool wholeBlocks() const { return false; }
    bool monoIn = false, monoOut = false;   // channel count in and out of this call (browser-node devices only)
    // A sound of the user's that the device works with (Talavera's own tiles): the scene names the files (p.sfiles), scene_load.h
    // hands them over joined, at the engine's rate, on the loading thread after ready() and before the first block
    virtual void giveSound(const std::vector<float>& l, const std::vector<float>& r) { (void)l; (void)r; }
    // Where the current call sits on the web engine's 128-frame grid (set by WorkletShell before each call):
    // currentTime in the worklet is winStart / sampleRate, and the call's first frame is frame winOff of it.
    double winStart = 0;
    int winOff = 0;
    // A key (sidechain) input for this block (task NB: the Ducker), set by the bus graph: the trigger track's output,
    // keyPos the frame of keyL/keyR that goes with this call's first frame. Devices that read it run on silence.
    const float* keyL = nullptr; const float* keyR = nullptr; int keyPos = 0;
    // task KIN: the newest note played on the track this device takes notes from (MIDI pitch, -1 = none yet), set per block by the bus graph
    int keyNote = -1;
    // ---- task NB 0.84 (BH2 E3's 'NB needs': Hawking's 'hout'): a device's SECOND OUTPUT. The bus graph points auxL/auxR at a
    // quantum-long pair (zeroed before the chain runs) only when a track takes this device's second output (scene "inputs":
    // {"from":"<track>","dev":"<fx id>"}); null otherwise. A device writes (adds) its second output at auxOutL()[i] for the call's
    // frame i (auxPos: the frame of auxL that goes with this call's first frame, set like keyPos); the silent frames a window runs
    // again after a skip write nothing (their output is discarded too). ----
    float* auxL = nullptr; float* auxR = nullptr; int auxPos = 0;
    float* auxOutL() const { return auxL ? auxL + auxPos : nullptr; }
    float* auxOutR() const { return auxR ? auxR + auxPos : nullptr; }
    // ---- end task NB 0.84 ----
    static void z(double& v) { if (v < 1e-30 && v > -1e-30 && v != 0) v = 0; }
};

// WorkletShell runs a ported processor the way the web engine runs the worklet, on the web engine's grid of
// render quanta (128 frames while playing, 512 in the app's export; RenderContext::quantum), whatever the size
// of the calls it is given (task NB-N3c): a call may be 32 or 64 frames
// (the audio device's own buffer) or longer (offline render); the bundle's rules still apply per window:
//   - the silence rule looks at a whole window: when the window can be skipped (more than 3 s of silence before
//     it) and its first frames are silent, they are output as zeros; if sound arrives later in the same window,
//     the silent frames are run through the device first (their output discarded: the web engine computed them,
//     and after 3 s of silence they come out as zeros), so the device's state is exactly the web engine's;
//   - the tiny-value guard runs after every 16th window that ran, at its last frame;
//   - the processor is told where in its window each call starts (Processor::winStart, winOff), for the devices
//     that read currentTime.
// So a call size that is not 128 adds no latency and changes no bits.
class WorkletShell {
public:
    WorkletShell(std::unique_ptr<Processor> proc, const RenderContext& ctx) : p_(std::move(proc)), ctx_(ctx), sr_(ctx.sampleRate) {}
    Processor& proc() { return *p_; }
    void set(const JValue& np) { p_->set(np); }
    // ctx.currentFrame must be the frame of L[0].
    void process(const float* L, const float* R, float* oL, float* oR, int n) {
        if (!p_->worklet()) {
            // task NB 1.21: a browser-node device (Reverb, Convolution) that sleeps after its tail: whole calls only
            const double ts = p_->tailSleepSec();
            bool sil = ts > 0;
            for (int i = 0; i < n && sil; i++) if (L[i] != 0 || R[i] != 0) sil = false;
            if (sil && tq_ > std::max(3.0, ts) * sr_) { for (int i = 0; i < n; i++) { oL[i] = 0; oR[i] = 0; } tq_ += n; return; }
            p_->keyPos = callOff; p_->auxPos = callOff; p_->process(L, R, oL, oR, n);
            if (ts > 0) { if (sil && quiet(oL, oR, n)) tq_ += n; else tq_ = 0; }
            return;
        }
        int done = 0;
        while (done < n) {
            const double frame = ctx_.currentFrame + done;
            const int W = win();
            const int off = (int)std::fmod(frame, (double)W);
            const int m = std::min(n - done, W - off);
            p_->keyPos = callOff + done; p_->auxPos = callOff + done;   // task NB 0.84: the second output too
            piece(L + done, R + done, oL + done, oR + done, m, frame - off, off);
            done += m;
        }
    }
    // task VE3: the frame of the caller's block this call starts at (0 unless the chain runs the block in pieces, Chain::ramped):
    // the key input and the second output are given for the whole block
    int callOff = 0;
    bool skipping() const { return q_ > sr_ * 3; }
    bool tailAsleep() const { const double ts = p_->tailSleepSec(); return ts > 0 && (p_->worklet() ? q_ : tq_) > std::max(3.0, ts) * sr_; }   // task NB 1.21
    long catchUpFrames() const { return catchUp_; }
    long catchUpNonZero() const { return catchUpNZ_; }
    static bool never() { static const bool off = std::getenv("AL_REST_OFF") != nullptr; return off; }   // for the check only: nothing sleeps
    static constexpr int kMaxWin = 4096;
    int win() const { return std::max(1, std::min(kMaxWin, ctx_.quantum)); }

private:
    void piece(const float* L, const float* R, float* oL, float* oR, int m, double winStart, int off) {
        const int W = win();
        if (off == 0) {
            winSilent_ = true; winQuiet_ = true; winRan_ = false; pend_ = 0;
            const bool ros = p_->runsOnSilence(); const double ts = ros ? p_->tailSleepSec() : 0;   // task NB 1.21: a tail that is over sleeps too
            mayskip_ = never() ? false : ts > 0 ? (q_ + W > std::max(3.0, ts) * sr_) : (!ros && (q_ + W > sr_ * 3));
        }
        bool sil = true;
        for (int i = 0; i < m && sil; i++) if (L[i] != 0 || R[i] != 0) sil = false;
        if (!sil) winSilent_ = false;
        if (mayskip_ && winSilent_) {
            for (int i = 0; i < m; i++) { oL[i] = 0; oR[i] = 0; pL_[pend_ + i] = L[i]; pR_[pend_ + i] = R[i]; }
            pend_ += m;
        } else {
            if (pend_ > 0) {  // sound arrived inside a window that started silent: run the silent frames first
                std::vector<float>& tL = tmpL_; std::vector<float>& tR = tmpR_;
                tL.resize(kMaxWin); tR.resize(kMaxWin);
                p_->winStart = winStart; p_->winOff = off - pend_;
                float* const aL = p_->auxL; float* const aR = p_->auxR; p_->auxL = p_->auxR = nullptr;   // task NB 0.84: discarded, as the output
                p_->process(pL_.data(), pR_.data(), tL.data(), tR.data(), pend_);
                p_->auxL = aL; p_->auxR = aR;
                catchUp_ += pend_;
                for (int i = 0; i < pend_; i++) if (tL[i] != 0 || tR[i] != 0) catchUpNZ_++;
                pend_ = 0;
            }
            p_->winStart = winStart; p_->winOff = off;
            p_->process(L, R, oL, oR, m);
            winRan_ = true;
            if (winQuiet_ && !quiet(oL, oR, m)) winQuiet_ = false;
        }
        if (off + m == W) {  // end of the window
            if (!p_->runsOnSilence()) { if (winSilent_) q_ += W; else q_ = 0; }
            else if (p_->tailSleepSec() > 0) { if (winSilent_ && winQuiet_) q_ += W; else q_ = 0; }   // task NB 1.21
            if (winRan_ && ++c_ >= 16) { c_ = 0; p_->flushTiny(); }
        }
    }
    static bool quiet(const float* a, const float* b, int n) {   // task NB 1.21: under -140 dB (below a 24-bit file's last bit)
        for (int i = 0; i < n; i++) if (std::fabs(a[i]) > 1e-7f || std::fabs(b[i]) > 1e-7f) return false;
        return true;
    }
    std::unique_ptr<Processor> p_;
    const RenderContext& ctx_;
    double tq_ = 0;   // task NB 1.21: frames of silent input and quiet output (browser-node devices)
    bool winQuiet_ = true;
    double sr_;
    double q_ = 0;
    int c_ = 0;
    bool winSilent_ = true, winRan_ = false, mayskip_ = false;
    int pend_ = 0;
    std::vector<float> pL_ = std::vector<float>(kMaxWin), pR_ = std::vector<float>(kMaxWin);  // silent frames held back (may be -0)
    std::vector<float> tmpL_, tmpR_;
    long catchUp_ = 0, catchUpNZ_ = 0;
};

// The registry: device type (FXDEF name in the app) -> factory.
using ProcessorFactory = std::function<std::unique_ptr<Processor>(RenderContext&)>;
// A device that works without a processor: Sample Delay moves its whole track in time (the scene's nudgeUs, native/model/scene.h),
// so its slot is left out of the chain and costs nothing.
inline bool timingDevice(const std::string& type) { return type == "sdly"; }

inline std::map<std::string, ProcessorFactory>& deviceRegistry() {
    static std::map<std::string, ProcessorFactory> r;
    return r;
}
struct RegisterDevice {
    RegisterDevice(const char* type, ProcessorFactory f) { deviceRegistry()[type] = std::move(f); }
};

}  // namespace al
