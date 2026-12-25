// The engine core's graph, first part (task NB-N3a): a chain of devices run block by block, the way the web
// engine runs a track's effects (in series, 128-frame render quanta). Tracks, the mixer (gains, pans, sends,
// groups, returns) and the master come in the next parts; they are browser nodes in the web engine and are
// ported from Chromium's arithmetic (plan section 4.2).
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "device.h"
#include "difference.h"
#include "fx_defaults.h"
#if defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
#endif

namespace al {

void registerCoreDevices();

// The floating-point state the web engine's devices are computed with: round to nearest, denormal numbers kept
// (Chromium's worklet thread does not flush them; measured in N3c: flushing breaks every device). A plug-in may
// leave flush-to-zero on (review RN5, A7), so every chain sets the state at its start and puts the caller's back.
struct WebFloatState {
#if defined(__x86_64__) || defined(_M_X64)
    unsigned int saved;
    WebFloatState() { saved = _mm_getcsr(); _mm_setcsr((saved & ~0x8040u & ~0x6000u)); }  // FTZ, DAZ off; nearest
    ~WebFloatState() { _mm_setcsr(saved); }
#elif defined(__aarch64__)
    uint64_t saved;
    WebFloatState() { __asm__ volatile("mrs %0, fpcr" : "=r"(saved)); uint64_t v = saved & ~((1ull << 24) | (1ull << 19) | (3ull << 22)); __asm__ volatile("msr fpcr, %0" : : "r"(v)); }  // FZ, FZ16 off; nearest
    ~WebFloatState() { __asm__ volatile("msr fpcr, %0" : : "r"(saved)); }
#else
    WebFloatState() {}
#endif
    WebFloatState(const WebFloatState&) = delete;
    WebFloatState& operator=(const WebFloatState&) = delete;
};


constexpr int kQuantum = 128;  // the web engine's render quantum
constexpr int kMaxBlock = 4096;

struct ChainSlot {
    std::shared_ptr<void> hold;             // task W2-C: a device kept from an earlier graph reads that graph's RenderContext: kept alive as long as the device (declared first, let go last)
    std::string type;
    bool on = true;
    std::unique_ptr<WorkletShell> dev;
    JValue params;                           // the settings it was made with (the scene loader reads the Ducker's src)
    // task VE3 (alengine 1.42): numbers on their way to a new value. The audio thread that owns the chain adds them before the
    // block (rampAdd) and Chain::process takes them: the block runs in four pieces and the number moves a quarter of the way
    // before each, so a device with no smoothing of its own hears a knob in steps of 32 frames, not one step.
    struct NumRamp { int idx; double from, to; };
    static constexpr int kRamps = 4;
    NumRamp ramp[kRamps]; int rampN = 0;
    // the device's own Gain fader (p.og, -24..+24 dB), after the device; it glides over a block, so a drag never clicks
    float ogC = 1.f; bool ogOn = false; int ogAt = -1; size_t ogN = 0;
    // The Mixer's live sign of an effect that adds sound of its own (delays, reverbs): how loud is what it adds now. The chain
    // measures it for them, as the peak of what comes out minus what went in, per window of 512 frames (wetLast; wetSeq
    // counts the windows). The device is not asked and its sound is not touched. A device that hands its sound on late
    // (GridDevice off the grid) is compared with what went in that much earlier (wetRing).
    // inLast is the peak of what went in, falling by 3 dB a window: a picture that asks 30 times a second misses no hit.
    bool wetTap = false; float wetWin = 0.f, wetLast = 0.f, inWin = 0.f, inLast = 0.f; int wetCnt = 0; uint32_t wetSeq = 0;
    static constexpr int kWetRing = 4096;   // frames, a power of two
    std::vector<float> wetRing; int wetW = 0;
    void wetMeasure(const float* L, const float* R, const float* oL, const float* oR, int n) {
        float pk = wetWin;
        for (int i = 0; i < n; i++) inWin = std::max(inWin, std::max(std::fabs(L[i]), std::fabs(R[i])));
        const int lat = dev->proc().addedLatency();
        if (lat <= 0 || lat >= kWetRing) {
            for (int i = 0; i < n; i++) { const float a = std::fabs(oL[i] - L[i]), b = std::fabs(oR[i] - R[i]); if (a > pk) pk = a; if (b > pk) pk = b; }
        } else {
            if (wetRing.empty()) return;
            for (int i = 0; i < n; i++) {
                wetRing[2 * (size_t)wetW] = L[i]; wetRing[2 * (size_t)wetW + 1] = R[i];
                const size_t r = (size_t)((wetW - lat) & (kWetRing - 1));
                const float a = std::fabs(oL[i] - wetRing[2 * r]), b = std::fabs(oR[i] - wetRing[2 * r + 1]); if (a > pk) pk = a; if (b > pk) pk = b;
                wetW = (wetW + 1) & (kWetRing - 1);
            }
        }
        wetWin = pk; wetCnt += n;
        if (wetCnt >= 512) { wetCnt = 0; wetLast = std::isfinite(pk) ? pk : 0.f; wetWin = 0.f; inLast = std::max(std::isfinite(inWin) ? inWin : 0.f, inLast * .7f); inWin = 0.f; wetSeq++; }
    }
    // A switch the engine turns while it plays (a section's mix has the effect off, another one on: the scene's "gate", the knob
    // "@on"). The device always runs; off, what went in goes past it, as late as the device hands its sound on, so nothing in the
    // song's timing moves. It glides over a block. Not switched: every sample is the device's own.
    struct Gate {
        static constexpr int kRing = 1 << 15;   // frames, a power of two
        int room = kRing;   // how many of them this one has
        bool used = false; float now = 1.f, goal = 1.f; std::vector<float> ring; int w = 0;
        void make(float to, int n = kRing) { used = true; now = goal = to; if (ring.empty()) { room = n; ring.assign(2 * (size_t)room, 0.f); } }   // never on an audio thread
        void keep(const float* L, const float* R, int n) {
            for (int i = 0; i < n; i++) { ring[2 * (size_t)w] = L[i]; ring[2 * (size_t)w + 1] = R[i]; w = (w + 1) & (room - 1); }
        }
        bool mix(float* L, float* R, int n, int late) {   // after keep(); false: all the device's
            if (now == 1.f && goal == 1.f) return false;
            late = std::max(0, std::min(room - n, late));
            const float d = (goal - now) / (float)n; int r = (w - n - late) & (room - 1);
            for (int i = 0; i < n; i++) {
                const float g = i == n - 1 ? goal : now + d * (float)(i + 1), x = ring[2 * (size_t)r], y = ring[2 * (size_t)r + 1];
                L[i] = g == 0.f ? x : x + (L[i] - x) * g; R[i] = g == 0.f ? y : y + (R[i] - y) * g; r = (r + 1) & (room - 1);
            }
            now = goal; return true;
        }
    };
    Gate gate;
    // The device's Mix (p.omx, 0 to 100 %) for an effect without a dry and wet balance of its own (Chain::blends): what went in, as late
    // as the device is, against what comes out, before its Gain. A number like any other: a dial, a lane and a modulator move it.
    Gate blend; int omxAt = -1; size_t omxN = (size_t)-1;
    float blendGoal() {
        const Processor& pr = dev->proc();
        if (omxN != pr.p.v.o.size()) { omxN = pr.p.v.o.size(); omxAt = pr.numIdx("omx"); }
        if (!pr.numAt(omxAt, "omx")) return 1.f;
        const double v = pr.numGet(omxAt);
        return std::isfinite(v) ? (float)(std::max(0.0, std::min(100.0, v)) / 100) : 1.f;
    }
    // How loud the sound goes in and comes out, for the level line at the device (Chain::levels, only on the track in sight): the peak
    // of what comes out, falling by 3 dB a window of 512 frames, and the energy of both over about a second (what the device makes louder).
    struct Level {
        float pk = 0.f, pkWin = 0.f; double in = 0, out = 0, inWin = 0, outWin = 0; int cnt = 0; uint32_t seq = 0;
        static double sum(const float* L, const float* R, int n) { double s = 0; for (int i = 0; i < n; i++) s += (double)L[i] * L[i] + (double)R[i] * R[i]; return s; }
        void before(const float* L, const float* R, int n) { inWin += sum(L, R, n); }
        void after(const float* L, const float* R, int n) {
            outWin += sum(L, R, n);
            for (int i = 0; i < n; i++) pkWin = std::max(pkWin, std::max(std::fabs(L[i]), std::fabs(R[i])));
            if ((cnt += n) < 512) return;
            const double k = std::min(1.0, cnt / 48000.0), a = inWin / (2 * cnt), b = outWin / (2 * cnt);
            if (std::isfinite(a) && std::isfinite(b)) { in += (a - in) * k; out += (b - out) * k; }
            pk = std::max(std::isfinite(pkWin) ? pkWin : 0.f, pk * .7f); pkWin = 0.f; inWin = outWin = 0; cnt = 0; seq++;
        }
        void start() { const uint32_t s = seq; *this = Level(); seq = s; }
    } level;
    // values for the device, on the thread that owns it; "@on" is the gate's
    void take(const JValue& p) {
        if (gate.used) for (auto& kv : p.o) if (kv.first == "@on" && kv.second.t == JValue::Number) gate.goal = (float)std::max(0.0, std::min(1.0, kv.second.n));
        if (p.o.size() == 1 && p.o[0].first == "@on") return;
        dev->proc().set(p);
    }
    float ogGoal() {
        const Processor& pr = dev->proc();
        if (pr.ownGain()) return 1.f;
        if (ogN != pr.p.v.o.size()) { ogN = pr.p.v.o.size(); ogAt = pr.numIdx("og"); }
        if (!pr.numAt(ogAt, "og")) return 1.f;
        const double db = pr.numGet(ogAt);
        return std::isfinite(db) && db != 0 ? (float)std::pow(10.0, std::max(-24.0, std::min(24.0, db)) / 20) : 1.f;
    }
    int cut = 0;   // 1: the device fades out over this block, 2: it is silent and fades in over this one: a choice changes in between (thalamus/parts/modgraph.inc, pickNow)
    void gain(float* L, float* R, int n) {
        float g = ogGoal(); if (cut == 1) { cut = 2; g = 0.f; } else cut = 0;
        if (!ogOn) { ogOn = true; ogC = g; }
        if (g == 1.f && ogC == 1.f) return;
        const float d = (g - ogC) / (float)n;
        for (int i = 0; i < n; i++) { const float k = i == n - 1 ? g : ogC + d * (float)(i + 1); L[i] *= k; R[i] *= k; }
        ogC = g;
    }
    bool rampAdd(int idx, double from, double to) {
        for (int i = 0; i < rampN; i++) if (ramp[i].idx == idx) { ramp[i].to = to; return true; }   // still waiting: only the goal moves
        if (rampN >= kRamps || !std::isfinite(from) || !std::isfinite(to)) return false;
        ramp[rampN].idx = idx; ramp[rampN].from = from; ramp[rampN].to = to; rampN++; return true;
    }
};

class Chain {
public:
    explicit Chain(RenderContext& ctx) : ctx_(ctx) {}
    // Adds a device by its type in the app (FXDEF name). Returns false if the engine has no port of it yet.
    bool add(const std::string& type, const JValue& params, std::string& err) {
        registerCoreDevices();
        auto it = deviceRegistry().find(type);
        if (it == deviceRegistry().end()) { err = "no native port of device '" + type + "' yet"; return false; }
        ChainSlot s; s.type = type; s.params = withDefaults(type, params);
        s.dev.reset(new WorkletShell(it->second(ctx_), ctx_));
        // processorOptions.p: the settings the worklet is created with
        if (s.params.t == JValue::Object) s.dev->proc().init(s.params);
        s.dev->proc().ready();   // task NB FX run 47
        common(s);
        s.wetTap = addsSound(type);
        if (s.wetTap && s.dev->proc().maxAddedLatency() > 0) s.wetRing.assign(2 * (size_t)ChainSlot::kWetRing, 0.f);
        slots_.push_back(std::move(s));
        return true;
    }
    // the effects whose live sign is what they add (ChainSlot::wetTap): the delays and the reverbs without a display report of their own
    static bool addsSound(const std::string& type) {
        static const char* const k[] = {"delay", "tdelay", "bdelay", "vdelay", "etape", "reverb", "hall", "conv", "clouds", "blur"};
        for (const char* t : k) if (type == t) return true;
        return false;
    }
    // task NB defaults (4 Dec, NP 5's 'NB needs' 2): a knob the scene leaves out gets the page's default (FXDEF, generated into
    // fx_defaults.h), so a device given only some knobs plays as the page would show it, never NaN or a crash. Knobs the
    // scene gives (null included) are kept as they are; a device the table does not know gets its settings unchanged.
    // Every device also has a Gain (og, dB) and, when it needs one (blends), a Mix (omx, %): always there as numbers, so that a lane or a
    // modulator finds them in a device whose song never touched them.
    static JValue withDefaults(const std::string& type, const JValue& params) {
        if (params.t != JValue::Object && params.t != JValue::Undefined && params.t != JValue::Null) return params;
        JValue v = params; if (v.t != JValue::Object) { v = JValue(); v.t = JValue::Object; }
        auto need = [&v](const char* key, double d) {
            for (auto& kv : v.o) if (kv.first == key) return;
            JValue n; n.t = JValue::Number; n.n = d; v.o.emplace_back(key, n);
        };
        for (const FxDefault* d = kFxDefaults; d->type; d++) if (type == d->type) need(d->key, d->v);
        need("og", 0); if (blends(type)) need("omx", 100);
        return v;
    }
    // task NB, N4: a device made elsewhere (a VST3 plug-in through plugHooks)
    void addMade(const std::string& type, const JValue& params, std::unique_ptr<Processor> proc) {
        ChainSlot s; s.type = type; s.params = params;
        for (const char* key : {"og", "omx"})   // the chain's own numbers of a device that is not asked for them (withDefaults)
            if (proc->numIdx(key) < 0 && params[key].t == JValue::Number) { if (proc->p.v.t != JValue::Object) { proc->p.v = JValue(); proc->p.v.t = JValue::Object; } proc->p.v.o.emplace_back(key, params[key]); }
        s.dev.reset(new WorkletShell(std::move(proc), ctx_));
        common(s);
        slots_.push_back(std::move(s));
    }
    // the effects that get their Mix here, because they have no dry and wet balance of their own. Not the measuring devices (they
    // change nothing) and not Sample Delay (it moves the track in time)
    static bool blends(const std::string& type) {
        static const char* const k[] = {"eq", "filter", "side", "ott", "limit", "gate", "shaper", "ftvs", "ftms", "ftsf", "ftrot", "ftrack", "util", "imager", "mband", "deess", "tstop", "duck", "vst3"};
        for (const char* t : k) if (type == t) return true;
        return false;
    }
    // the line that keeps what goes in, for the Mix (on the loading thread)
    static void common(ChainSlot& s) {
        if (!blends(s.type)) return;
        Processor& pr = s.dev->proc();
        int room = 2 * kMaxBlock; const int late = std::max(pr.maxAddedLatency(), pr.lookAhead());
        while (room < ChainSlot::Gate::kRing && room < late + 2 * kMaxBlock) room *= 2;
        // a device whose lateness can grow while it plays gets all the room there is
        s.blend.make(s.blendGoal(), s.type == "vst3" || s.type == "eq" || s.type == "limit" || s.type == "ftrack" ? ChainSlot::Gate::kRing : room);
    }
    size_t size() const { return slots_.size(); }
    RenderContext& ctx() { return ctx_; }
    ChainSlot& slot(size_t i) { return slots_[i]; }
    // One block in place (n <= kMaxBlock). mono (optional): in, whether the block has one channel (L, with R a
    // copy); out, whether it still has one. A worklet device always gives two channels; a browser-node device (the
    // Pro EQ) keeps one channel one, as the web engine's nodes do.
    // task NB costs (UF, FT-F37): slotNs (optional, nSlotNs long): each slot's render time in ns is added to it; the
    // samples are the same with or without it
    void process(float* L, float* R, int n, bool* mono = nullptr, uint64_t* slotNs = nullptr, size_t nSlotNs = 0) {
        WebFloatState fp;
        float tL[kMaxBlock], tR[kMaxBlock];
        bool m = mono && *mono;
        const bool lv = levels.load(std::memory_order_relaxed);
        Difference* const dfNow = diff.load(std::memory_order_acquire); const int dfAt = dfNow ? dfNow->slot : -1;
        for (size_t si = 0; si < slots_.size(); si++) {
            auto& s = slots_[si];
            if (!s.on) { if (s.rampN) rampEnd(s); continue; }   // task VE3: a device that is off takes its waiting numbers at once
            Processor& pr = s.dev->proc();
            pr.monoIn = m;
            const bool heard = watch.load(std::memory_order_relaxed) == (int)si;
            if (heard) watchAdd(watchIn, L, R, n);
            if (lv) { if (!levelsWas) s.level.start(); s.level.before(L, R, n); }
            if (s.gate.used) s.gate.keep(L, R, n);
            if (s.blend.used) s.blend.keep(L, R, n);
            Difference* const df = dfAt == (int)si ? dfNow : nullptr;
            if (df) df->in(L, R, n, std::max(pr.lookAhead(), pr.addedLatency()));
            if (slotNs && si < nSlotNs) {
                const auto a = std::chrono::steady_clock::now();
                if (s.rampN) ramped(s, L, R, tL, tR, n); else
                s.dev->process(L, R, tL, tR, n);
                slotNs[si] += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - a).count();
            } else if (s.rampN) ramped(s, L, R, tL, tR, n);   // task VE3
            else
            s.dev->process(L, R, tL, tR, n);
            if (s.wetTap) s.wetMeasure(L, R, tL, tR, n);
            m = pr.worklet() ? false : pr.monoOut;
            for (int i = 0; i < n; i++) { L[i] = tL[i]; R[i] = tR[i]; }
            if (s.blend.used) { s.blend.goal = s.blendGoal(); if (s.blend.mix(L, R, n, std::max(pr.addedLatency(), pr.lookAhead()))) m = false; }
            s.gain(L, R, n);
            if (s.gate.used && s.gate.mix(L, R, n, std::max(pr.addedLatency(), pr.lookAhead()))) m = false;
            if (heard) watchAdd(watchOut, L, R, n);
            if (lv) s.level.after(L, R, n);
            if (df) df->out(L, R);
            if (tap) tap->slot(si, L, R, n);
        }
        levelsWas = lv;
        if (mono) *mono = m;
    }
    // the devices of this chain are in sight: each one's level is measured (ChainSlot::level; parts/levels.inc)
    std::atomic<bool> levels{false}; bool levelsWas = false;

    // task W1-E: what every device gives, for the measuring export (never set on the playing project)
    struct Tap { virtual ~Tap() {} virtual void slot(size_t i, const float* L, const float* R, int n) = 0; };
    Tap* tap = nullptr;

    // task W1-E (fair compare): one device of the playing project is listened to: the energy going into it and coming out of
    // it, L and R summed, over the frames since the watch began. Written by the audio thread only; -1 = nobody asks.
    std::atomic<int> watch{-1}; std::atomic<double> watchIn{0}, watchOut{0};
    static void watchAdd(std::atomic<double>& a, const float* L, const float* R, int n) {
        double s = 0; for (int i = 0; i < n; i++) s += (double)L[i] * L[i] + (double)R[i] * R[i];
        a.store(a.load(std::memory_order_relaxed) + s, std::memory_order_relaxed);
    }

    // the device whose difference is listened to (difference.h); null = none. Set by the command thread, never on an export's graph
    std::atomic<Difference*> diff{nullptr};

    // task VE3: how many pieces a block with waiting numbers ran in, in all (the engine's status counts them)
    uint64_t rampPieces = 0;
private:
    // task VE3: a slot's waiting numbers (ChainSlot::ramp). The block in four pieces (the shell keeps the web engine's grid
    // whatever the size of its calls, so the pieces change no bit by themselves); before each piece the numbers move on.
    static void rampEnd(ChainSlot& s) { Processor& pr = s.dev->proc(); for (int r = 0; r < s.rampN; r++) pr.setNum(s.ramp[r].idx, s.ramp[r].to); s.rampN = 0; }
    void ramped(ChainSlot& s, const float* L, const float* R, float* oL, float* oR, int n) {
        Processor& pr = s.dev->proc();
        const int K = n >= 32 && !pr.wholeBlocks() ? 4 : 1;   // a device that works in whole blocks takes the last numbers at once
        const double f0 = ctx_.currentFrame;
        for (int j = 0, o = 0; j < K; j++) {
            const int len = j == K - 1 ? n - o : n / K;
            for (int r = 0; r < s.rampN; r++) { const auto& q = s.ramp[r]; pr.setNum(q.idx, j == K - 1 ? q.to : q.from + (q.to - q.from) * ((double)(j + 1) / K)); }
            ctx_.currentFrame = f0 + o; s.dev->callOff = o;
            s.dev->process(L + o, R + o, oL + o, oR + o, len);
            o += len; rampPieces++;
        }
        ctx_.currentFrame = f0; s.dev->callOff = 0; s.rampN = 0;
    }
    RenderContext& ctx_;
    std::vector<ChainSlot> slots_;
};

// Offline render of planar stereo through a chain, in whole blocks (like an OfflineAudioContext, the last
// block is padded with silence and the output cut to the input's length). The web engine always uses 128;
// other sizes are for the block-size test (task NB-N3c): a device that gives the same bits at 32, 64 and 512
// can run at the audio device's own buffer with no 128-frame adapter.
inline void renderChain(Chain& ch, const std::vector<float>& inL, const std::vector<float>& inR, std::vector<float>& outL, std::vector<float>& outR, int block = kQuantum) {
    const size_t N = inL.size();
    if (block < 1) block = 1;
    if (block > kMaxBlock) block = kMaxBlock;
    // A device whose calls are off the browser's grid gives the browser's output some frames later (task NB-N3g,
    // addedLatency): render that much further and drop it from the start, as delay compensation would.
    size_t pad = 0;
    for (size_t k = 0; k < ch.size(); k++) pad += (size_t)ch.slot(k).dev->proc().maxAddedLatency();
    const size_t T = N + pad;
    std::vector<float> rL(T, 0), rR(T, 0);
    std::vector<float> Lv(block), Rv(block);
    float* L = Lv.data(); float* R = Rv.data();
    for (size_t pos = 0; pos < T; pos += block) {
        const size_t m = std::min((size_t)block, T - pos);
        for (size_t i = 0; i < (size_t)block; i++) { const size_t j = pos + i; L[i] = j < N ? inL[j] : 0.f; R[i] = j < N ? inR[j] : 0.f; }
        ch.ctx().currentFrame = (double)pos;
        ch.process(L, R, block);
        for (size_t i = 0; i < m; i++) { rL[pos + i] = L[i]; rR[pos + i] = R[i]; }
    }
    size_t D = 0;
    for (size_t k = 0; k < ch.size(); k++) D += (size_t)ch.slot(k).dev->proc().addedLatency();
    outL.assign(rL.begin() + D, rL.begin() + D + N); outR.assign(rR.begin() + D, rR.begin() + D + N);
}

}  // namespace al
