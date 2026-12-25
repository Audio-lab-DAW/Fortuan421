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
        int kept = 0;   // how many frames in a row it holds: what is older is silence (gap)
        void make(float to, int n = kRing) { used = true; now = goal = to; if (ring.empty()) { room = n; ring.assign(2 * (size_t)room, 0.f); } }   // never on an audio thread
        void keep(const float* L, const float* R, int n) {
            for (int i = 0; i < n;) {   // to the ring's end in one go
                const int m = std::min(n - i, room - w); float* o = &ring[2 * (size_t)w];
                for (int k = 0; k < m; k++) { o[2 * k] = L[i + k]; o[2 * k + 1] = R[i + k]; }
                i += m; w = (w + m) & (room - 1);
            }
            kept = std::min(room, kept + n);
        }
        void gap() { kept = 0; }   // a block is not kept: nothing of it is asked for
        void read(float* L, float* R, int n, int late) const {   // after keep(): what went in, that much later
            const int back = n + std::max(0, std::min(room - n, late)), none = std::max(0, std::min(n, back - kept));
            int r = (w - back + none) & (room - 1);
            for (int i = 0; i < none; i++) L[i] = R[i] = 0.f;
            for (int i = none; i < n; i++) { L[i] = ring[2 * (size_t)r]; R[i] = ring[2 * (size_t)r + 1]; r = (r + 1) & (room - 1); }
        }
        bool mix(float* L, float* R, int n, int late) {   // after keep(); false: all the device's
            if (now == 1.f && goal == 1.f) return false;
            float x[kMaxBlock], y[kMaxBlock]; read(x, y, n, late); return mix(L, R, x, y, n);
        }
        bool mix(float* L, float* R, const float* xL, const float* xR, int n) {
            if (now == 1.f && goal == 1.f) return false;
            const float d = (goal - now) / (float)n;
            for (int i = 0; i < n; i++) {
                const float g = i == n - 1 ? goal : now + d * (float)(i + 1), x = xL[i], y = xR[i];
                L[i] = g == 0.f ? x : x + (L[i] - x) * g; R[i] = g == 0.f ? y : y + (R[i] - y) * g;
            }
            now = goal; return true;
        }
    };
    Gate gate;
    // The device's Mix (p.omx, 0 to 100 %) for an effect without a dry and wet balance of its own (Chain::blends): what went in, as late
    // as the device is, against what comes out, before its Gain. A number like any other: a dial, a lane and a modulator move it.
    Gate blend;
    // the numbers the chain reads of any device (Chain::withDefaults); "own": the balance a device has itself
    enum { kMix, kLow, kHigh, kPart, kOwn, kNums }; int numIs[kNums] = {-1, -1, -1, -1, -1}; size_t numN = (size_t)-1;
    double num(int k, double rest) {
        static const char* const key[kNums] = {"omx", "olc", "ohc", "oms", "mix"};
        const Processor& pr = dev->proc();
        if (numN != pr.p.v.o.size()) { numN = pr.p.v.o.size(); for (int i = 0; i < kNums; i++) numIs[i] = pr.numIdx(key[i]); if (numIs[kOwn] < 0) numIs[kOwn] = pr.numIdx("blend"); }
        if (numIs[k] < 0 || !pr.numAt(numIs[k], k == kOwn && type == "etape" ? "blend" : key[k])) return rest;
        const double v = pr.numGet(numIs[k]); return std::isfinite(v) ? v : rest;
    }
    float blendGoal() { return (float)(std::max(0.0, std::min(100.0, num(kMix, 100))) / 100); }
    // Works on (p.oms): 0 all of it, 1 the middle, 2 the sides, 3 left, 4 right. The device gets that part alone, on both channels, and
    // the rest goes past it untouched, as late as the device is. A change waits until the device is faded out (process).
    int part = 0, partWait = 0;
    bool blending = false;   // the last block needed the untouched sound
    int partGoal() { return (int)std::max(0.0, std::min(4.0, std::floor(num(kPart, 0) + .5))); }
    static void take(int part, const float* L, const float* R, float* oL, float* oR, int n) {
        for (int i = 0; i < n; i++) oL[i] = oR[i] = part == 1 ? .5f * (L[i] + R[i]) : part == 2 ? .5f * (L[i] - R[i]) : part == 3 ? L[i] : R[i];
    }
    static void giveBack(int part, const float* xL, const float* xR, float* L, float* R, int n) {   // x: what went in; L, R: the device's
        for (int i = 0; i < n; i++) {
            const float a = xL[i], b = xR[i], v = .5f * (L[i] + R[i]);
            if (part == 1) { const float side = .5f * (a - b); L[i] = v + side; R[i] = v - side; }
            else if (part == 2) { const float mid = .5f * (a + b); L[i] = mid + v; R[i] = mid - v; }
            else if (part == 3) R[i] = b;
            else L[i] = a;
        }
    }
    // Low cut and High cut of the effect's sound (p.olc, p.ohc, Hz; 20 and 20000 = none), 24 dB an octave. They cut only what the device
    // gives: past them the untouched sound plays instead, so a bass stays whole under a distortion. Two crossovers (Linkwitz-Riley):
    // the untouched sound beside it (x: for the Mix and for the part Works on leaves out) takes their turn of phase as well, so
    // nothing combs. keep: how much of the untouched sound goes on past the cuts (keepsDry), 0 for a reverb that is all wet.
    struct Cuts {
        double lf[2] = {0, 0}, amt[2] = {0, 0}, keepAt = 1, z[2][2][4][2] = {}; bool on = false, snap = true;   // [low cut, high cut]; z: [cut][channel][filter][state]
        static bool wanted(double lo, double hi) { return lo > 20.5 || hi < 19900; }
        void run(int part, float* L, float* R, float* xL, float* xR, int n, double lo, double hi, double keep, double sr) {
            const bool want[2] = {lo > 20.5, hi < 19900};
            const double top = std::min(20000.0, sr * .45), to[2] = {std::log2(std::max(20.0, std::min(top, lo))), std::log2(std::max(20.0, std::min(top, hi)))};
            if (!on) { on = true; keepAt = keep; for (int k = 0; k < 2; k++) { amt[k] = snap && want[k] ? 1 : 0; lf[k] = to[k]; } }
            const double step = 1 / (.005 * sr), dk = (keep - keepAt) / n, q = 1.4142135623730951;
            for (int k = 0; k < 2; k++) {
                if (!want[k] && amt[k] == 0) continue;
                if (amt[k] == 0) { lf[k] = to[k]; for (auto& c : z[k]) for (auto& f : c) f[0] = f[1] = 0; }
                double keepK = keepAt;
                for (int o = 0; o < n; o += 32) {
                    const int m = std::min(32, n - o);
                    if (want[k]) lf[k] += (to[k] - lf[k]) * (1 - std::exp(-m / (.01 * sr)));
                    const double g = std::tan(3.141592653589793 * std::exp2(lf[k]) / sr), a1 = 1 / (1 + g * (g + q)), a2 = g * a1, a3 = g * a2;
                    double low, band, high;
                    auto split = [&](double* st, double v) {
                        const double v3 = v - st[1], v1 = a1 * st[0] + a2 * v3, v2 = st[1] + a2 * st[0] + a3 * v3;
                        st[0] = 2 * v1 - st[0]; st[1] = 2 * v2 - st[1]; low = v2; band = v1; high = v - q * v1 - v2;
                    };
                    for (int i = o; i < o + m; i++) {
                        keepK += dk;
                        amt[k] = want[k] ? std::min(1.0, amt[k] + step) : std::max(0.0, amt[k] - step);
                        double y[2], past[2], x[2] = {xL[i], xR[i]}; float* const out[2] = {L + i, R + i}; float* const dry[2] = {xL + i, xR + i};
                        for (int c = 0; c < 2; c++) {
                            double (*st)[2] = z[k][c];
                            split(st[0], x[c]); const double turned = x[c] - 2 * q * band; split(st[1], k ? high : low); past[c] = k ? high : low;
                            split(st[2], *out[c]); split(st[3], k ? low : high); y[c] = k ? low : high;
                            *dry[c] = (float)(x[c] + amt[k] * (turned - x[c]));
                        }
                        if (part) past[0] = past[1] = part == 1 ? .5 * (past[0] + past[1]) : part == 2 ? .5 * (past[0] - past[1]) : past[part - 3];
                        for (int c = 0; c < 2; c++) *out[c] = (float)(*out[c] + amt[k] * (y[c] + keepK * past[c] - *out[c]));
                    }
                }
                for (auto& c : z[k]) for (auto& f : c) for (double& v : f) if (!std::isfinite(v) || std::fabs(v) < 1e-25) v = 0;
            }
            keepAt = keep;
            if (!want[0] && !want[1] && amt[0] == 0 && amt[1] == 0) on = false;
        }
    } cuts;
    bool adds = false;   // Chain::adds
    double keepsDry() { return adds ? std::max(0.0, std::min(1.0, 2 - num(kOwn, 0) / 50)) : 1; }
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
    // modulator finds them in a device whose song never touched them. An effect has a Low cut, a High cut and Works on too (parts).
    static JValue withDefaults(const std::string& type, const JValue& params) {
        if (params.t != JValue::Object && params.t != JValue::Undefined && params.t != JValue::Null) return params;
        JValue v = params; if (v.t != JValue::Object) { v = JValue(); v.t = JValue::Object; }
        auto need = [&v](const char* key, double d) {
            for (auto& kv : v.o) if (kv.first == key) return;
            JValue n; n.t = JValue::Number; n.n = d; v.o.emplace_back(key, n);
        };
        for (const FxDefault* d = kFxDefaults; d->type; d++) if (type == d->type) need(d->key, d->v);
        need("og", 0); if (blends(type)) need("omx", 100);
        if (parts(type)) { need("olc", 20); need("ohc", 20000); need("oms", 0); }
        return v;
    }
    // task NB, N4: a device made elsewhere (a VST3 plug-in through plugHooks)
    void addMade(const std::string& type, const JValue& params, std::unique_ptr<Processor> proc) {
        ChainSlot s; s.type = type; s.params = params;
        for (const char* key : {"og", "omx", "olc", "ohc", "oms"})   // the chain's own numbers of a device that is not asked for them (withDefaults)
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
    // the effects that take Low cut, High cut and Works on: all that change the sound (a measuring device does not, Sample Delay moves it in time)
    static bool parts(const std::string& type) {
        static const char* const k[] = {"spec", "loud", "tuner", "measure", "sdly"};
        for (const char* t : k) if (type == t) return false;
        return true;
    }
    // the effects that add a sound of their own to what goes in, so that all wet means none of the untouched sound
    static bool adds(const std::string& type) {
        static const char* const k[] = {"bhole", "kstone", "abac", "serp", "colib", "pcard", "rmat", "fila", "latt", "ceiba"};
        for (const char* t : k) if (type == t) return true;
        return addsSound(type);
    }
    // the line that keeps what goes in, for the Mix, the cuts and Works on (on the loading thread)
    static void common(ChainSlot& s) {
        if (!parts(s.type)) return;
        s.adds = adds(s.type); s.part = s.partGoal();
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
            // The untouched sound is kept while something asks for it, and always where the device is late. At rest a device that is not
            // late needs none of it, and going round the ring (up to 256 KB each) was the dearest part of a light effect.
            bool kept = s.blend.used && (s.blending || std::max(pr.addedLatency(), pr.lookAhead()) > 0);
            if (kept) s.blend.keep(L, R, n);
            Difference* const df = dfAt == (int)si ? dfNow : nullptr;
            if (df) df->in(L, R, n, std::max(pr.lookAhead(), pr.addedLatency()));
            const float *iL = L, *iR = R; float pL[kMaxBlock], pR[kMaxBlock];
            const int part = s.part;
            if (part) { ChainSlot::take(part, L, R, pL, pR, n); iL = pL; iR = pR; }
            if (slotNs && si < nSlotNs) {
                const auto a = std::chrono::steady_clock::now();
                if (s.rampN) ramped(s, iL, iR, tL, tR, n); else
                s.dev->process(iL, iR, tL, tR, n);
                slotNs[si] += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - a).count();
            } else if (s.rampN) ramped(s, iL, iR, tL, tR, n);   // task VE3
            else
            s.dev->process(iL, iR, tL, tR, n);
            if (s.wetTap) s.wetMeasure(iL, iR, tL, tR, n);
            m = pr.worklet() ? false : pr.monoOut;
            int late = 0, want = 0; double lo = 20, hi = 20000; bool cuts = false;
            if (s.blend.used) {   // read after the device: its numbers moved while it ran (ramped)
                late = std::max(pr.addedLatency(), pr.lookAhead()); want = s.partGoal();
                lo = s.num(ChainSlot::kLow, 20); hi = s.num(ChainSlot::kHigh, 20000);
                cuts = s.cuts.on || ChainSlot::Cuts::wanted(lo, hi);
                if (want != part) s.partWait = late + 1; else if (s.partWait > 0) s.partWait -= n;   // the device still gives the other part's sound that long
                s.blend.goal = want != part || s.partWait > 0 ? 0.f : s.blendGoal();
                s.blending = cuts || part || s.blend.now != 1.f || s.blend.goal != 1.f;
                if (!kept) { if (s.blending || late > 0) s.blend.keep(L, R, n); else s.blend.gap(); }   // L and R are still what went in
            }
            for (int i = 0; i < n; i++) { L[i] = tL[i]; R[i] = tR[i]; }
            if (s.blend.used) {
                if (s.blending) {
                    float dL[kMaxBlock], dR[kMaxBlock];
                    s.blend.read(dL, dR, n, late);
                    if (cuts) s.cuts.run(part, L, R, dL, dR, n, lo, hi, s.keepsDry(), ctx_.sampleRate);
                    if (part) ChainSlot::giveBack(part, dL, dR, L, R, n);
                    if (s.blend.mix(L, R, dL, dR, n) || part) m = false;
                }
                s.cuts.snap = false;
                if (want != part && s.blend.now == 0.f) s.part = want;
            }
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
    ChainSlot::Level source;   // and what goes into the first one: the instrument (BusGraph, also in front of an empty chain)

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
