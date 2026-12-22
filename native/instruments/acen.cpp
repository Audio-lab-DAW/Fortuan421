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
// Done: R1, R2, R3, R4a (Transmission and mode Talk, the isotopes Core, Hollow, Prime, Shard, the display report), R4b
// (Morph and State B, Warp's morph over Length), R4c (steal fades, Echo glides), R4d (the sample isotope: 'sample', sstart, ssize).
//
// R3 (dsp doc 2.7, 2.8, 3.5 to 3.8, 4.1): Tick fires exactly Emissions cycles (skipped ones count), Phase lock forced, flat
// level, no DC blocker (a single cycle needs none and the blocker would leave a 12 Hz tail), the crystal fed for at most
// Emissions cycles (n_exc), then the crystal and the comb ring out. Beam: one-shot of exactly Time, the pitch itself swept
// (f0 x 2^(Sweep e^(-3t/Time)), under 0.2 sr), the comb follows it with no sweep of its own, level 0.5 ms up, e^(-3 d t /
// Time) with d = 0.4 / Decay (0.05..4), the last 3 ms down; then the crystal and comb ring out. Warp: Length (ms or sync),
// level (t / Attack)^2 (Attack held to Length), the Abduction settings run by themselves with p = t / Length (pitch and
// Charge); One-shot cuts at Length with 3 ms (crystal and comb too), otherwise it holds and releases. Abduction: one pull
// for the instrument (button 'abd', or the mod wheel with abmw = 1: then the wheel is the pull and no vibrato), Time free or
// synced, Snap, Hold (pressing again lets go); pitch, Charge and the emitters move. The Field (8 lines, Householder, 3
// all-passes, 150 Hz high pass, shimmer one octave up) and the ping-pong Echo, per instrument, fed by the emitters' sends
// (30 % in the centre to 100 % at the rim; the Sub never); skipped while Space and Echo are 0 (then the output is the same
// bits as without them). The Waves (Sine, Triangle, Saw, Square, Flight; free in Hz or synced to w1note/w2note, counted from
// the song's start, or from the note that woke the instrument while the song is stopped) and the second envelope move up
// to three controls each (amount x value x half the range, octaves for Charge, Size, times and rates), worked out every 32
// samples; the second envelope of the newest voice drives its targets.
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
#include <array>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <numeric>
#include <string>
#include <thread>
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
// R4, dsp doc 4.4: the instrument's own four isotopes (Core, Hollow, Prime, Shard), harmonic levels in sine phase, 8 frames
// (p = 0, 1/7 .. 1), mips as the shared tables; made once per process (call_once), off the audio thread on first use
inline std::array<double, wtt::WTH> isoFrame(int which, int f) {
    std::array<double, wtt::WTH> a{}; const double p = f / double(wtt::WTF - 1);
    static const int pr[19] = {1, 2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61};
    if (which == 2) { for (int i = 0; i < 19; i++) a[pr[i]] = (0.5 + 0.5 * (i % 2)) * std::pow((double)pr[i], -(1.6 - 1.1 * p)); return a; }
    for (int k = 1; k < wtt::WTH; k++) {
        if (which == 0) a[k] = k == 1 ? 1.0 : std::pow((double)k, -(1 + 5 * (1 - p) * (1 - p))) * std::min(1.0, 4 * p);
        else if (which == 1) a[k] = (k & 1) ? std::pow((double)k, -(2.2 - 1.4 * p)) : 0.0;
        else { const double c = 3 + 9 * p, z = (k - c) / (0.8 + 0.25 * c); a[k] = std::exp(-0.5 * z * z) + 0.6 / ((double)k * k); }
    }
    return a;
}
inline const wtt::Table* isoTable(int which) {
    static std::once_flag once[4];
    static std::shared_ptr<const wtt::Table> T[4];
    std::call_once(once[which], [which] {
        std::vector<std::array<double, wtt::WTH>> A;
        for (int f = 0; f < wtt::WTF; f++) A.push_back(isoFrame(which, f));
        T[which] = wtt::buildTable(A, nullptr);
    });
    return T[which].get();
}
inline const wtt::Table* tableOf(const std::string& v) {
    static const char* const own[4] = {"core", "hollow", "prime", "shard"};
    std::string l = v; for (char& c : l) c = (char)std::tolower((unsigned char)c);
    for (int i = 0; i < 4; i++) if (l == own[i]) return isoTable(i);
    static const char* const shown[wtt::kNT] = {"Basic shapes", "Analog PWM", "Vowels", "Filter sweep", "Digital bells", "Drawbar organ",
                                                "Metal", "Growl", "Glass", "Strings", "Hard sync", "Digital edge"};
    for (int i = 0; i < wtt::kNT; i++) if (v == wtt::kWtNames[i] || v == shown[i]) return wtt::builtIn(i).get();   // kept for the process: a plain pointer is safe
    return isoTable(0);   // an unknown name: Core (the contract's default)
}

// R4d, dsp doc 1.3 ('a sample slice as the isotope'): the dropped sample's slice (Start, Size) made into a table like the
// others (8 frames x 9 mip levels, so every read path, Sub's 'Same isotope' and the talking included, stays the same).
// Frame f is the slice moved on by f/7 of its Size (Position scans through the sample after Start). Each frame: the slice
// box-averaged (a long slice) or linearly read (a short one) onto 4096 points, both ends faded over 1/16 (raised cosine),
// harmonics 1..255 (the shared tables' top: no DC, nothing above), turned to start at a rising zero crossing (the rise fade
// covers the rest, as the lab says), then the shared mip build (level l keeps harmonics up to 256 >> l, the full frame's
// peak = 1). A slice under -100 dB stays silent instead of being raised to full level. Never on the audio thread.
inline void sliceTable(const std::vector<float>& x, double st, double sz, wtt::Table& out) {
    constexpr int N = 4096, H = wtt::WTH;
    static std::once_flag once; static double cs[N], sn[N];
    std::call_once(once, [] { for (int i = 0; i < N; i++) { cs[i] = std::cos(kTau * i / N); sn[i] = std::sin(kTau * i / N); } });
    const double total = (double)x.size();
    double len = std::max(16.0, std::min(total, total * std::max(0.01, std::min(1.0, sz / 100))));
    const double s0 = total * std::max(0.0, std::min(1.0, st / 100));
    std::vector<std::array<double, H>> A(wtt::WTF), B(wtt::WTF);
    std::vector<double> y(N), w(1024);
    for (int f = 0; f < wtt::WTF; f++) {
        double a0 = std::min(s0 + len * f / (wtt::WTF - 1), std::max(0.0, total - len));
        const double step = len / N;
        for (int i = 0; i < N; i++) {
            if (step >= 1) {   // a box average over the point's span: a gentle low pass before the 4096-point read
                const long b = (long)(a0 + i * step), e = std::max(b + 1, std::min((long)total, (long)(a0 + (i + 1) * step)));
                double s = 0; for (long k = b; k < e; k++) s += x[(size_t)k];
                y[i] = s / (double)(e - b);
            } else {
                const double p = a0 + i * step; const long k = (long)p; const double fr = p - k;
                const float u = x[(size_t)std::min<long>(k, (long)total - 1)], v = x[(size_t)std::min<long>(k + 1, (long)total - 1)];
                y[i] = u + fr * (v - u);
            }
        }
        const int fe = N / 16;
        for (int i = 0; i < fe; i++) { const double g = 0.5 - 0.5 * std::cos(kPi * (i + 0.5) / fe); y[i] *= g; y[N - 1 - i] *= g; }
        auto& a = A[f]; auto& b = B[f]; a.fill(0); b.fill(0);
        double e = 0;
        for (int n = 1; n < H; n++) {
            double re = 0, im = 0;
            for (int i = 0, k = 0; i < N; i++, k = (k + n) & (N - 1)) { re += y[i] * cs[k]; im += y[i] * sn[k]; }
            b[n] = 2 * re / N; a[n] = 2 * im / N; e += a[n] * a[n] + b[n] * b[n];
        }
        if (e < 2e-10) { a.fill(0); b.fill(0); continue; }   // silence (under about -100 dB): stays silent
        // turn the frame to start at a rising zero crossing of the full wave
        for (int k = 0; k < 1024; k++) {
            double v = 0; for (int n = 1; n < H; n++) { const int j = (n * k * 4) & (N - 1); v += a[n] * sn[j] + b[n] * cs[j]; }
            w[k] = v;
        }
        double tau = 0;
        for (int k = 0; k < 1024; k++) { const double u = w[k], v = w[(k + 1) & 1023]; if (u <= 0 && v > 0) { tau = (k + u / (u - v)) / 1024; break; } }
        for (int n = 1; n < H; n++) {
            const double ph = kTau * n * tau, c = std::cos(ph), s = std::sin(ph), an = a[n], bn = b[n];
            a[n] = an * c - bn * s; b[n] = an * s + bn * c;
        }
    }
    const auto T = wtt::buildTable(A, &B);
    std::memcpy(out.d.data(), T->d.data(), sizeof(float) * std::min(out.d.size(), T->d.size()));
}

// the sample isotope's tables: 8 buffers made when the sample arrives (off the audio thread), filled by a small builder thread
// of this instrument when Start or Size move (the audio thread only stores two numbers and a counter). Hand-over without
// locks: the builder publishes a finished buffer in `pub`; the audio thread takes it (taking -> CAS pub to -1 -> cur) at the
// start of a block, and keeps the one it used before 'retired' for 0.25 s (a voice may still read its cycle from it: a cycle
// of a 4 Hz note). The builder writes only into a buffer that is none of pub, cur, taking or the retired ones.
struct SampleIso {
    static constexpr int kBuf = 8, kRet = 4;
    std::shared_ptr<const std::vector<float>> mono;
    std::unique_ptr<wtt::Table> buf[kBuf];
    std::atomic<int> pub{-1}, cur{-1}, taking{-1}, ret[kRet];
    long retLeft[kRet] = {0, 0, 0, 0};
    std::atomic<float> wSt{0}, wSz{10};
    std::atomic<uint32_t> want{0}, done{0};
    std::atomic<bool> stop{false};
    std::thread th;
    SampleIso() { for (auto& r : ret) r.store(-1); }
    ~SampleIso() { halt(); }
    void halt() { if (th.joinable()) { stop.store(true); th.join(); } stop.store(false); }
    std::atomic<bool> has{false};
    bool ready() const { return has.load(std::memory_order_relaxed); }
    int freeBuf() const {
        for (int i = 0; i < kBuf; i++) {
            if (i == pub.load() || i == cur.load() || i == taking.load()) continue;
            bool r = false; for (const auto& x : ret) if (x.load() == i) r = true;
            if (!r) return i;
        }
        return -1;
    }
    void loop() {
        while (!stop.load()) {
            const uint32_t w = want.load();
            if (w != done.load()) {
                const double st = wSt.load(), sz = wSz.load();
                const int i = freeBuf();
                if (i >= 0) { sliceTable(*mono, st, sz, *buf[i]); pub.store(i); done.store(w); continue; }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(4));
        }
    }
    // the audio thread: what the reactor reads from now on (nullptr: nothing new); `n` frames passed since the last call
    const wtt::Table* adopt(int n) {
        bool slot = cur.load() < 0;
        for (int r = 0; r < kRet; r++) if (ret[r].load() >= 0) { retLeft[r] -= n; if (retLeft[r] <= 0) ret[r].store(-1); }
        int p = pub.load();
        if (p < 0) return nullptr;
        int rs = -1; if (!slot) { for (int r = 0; r < kRet; r++) if (ret[r].load() < 0) { rs = r; break; } if (rs < 0) return nullptr; }
        taking.store(p);
        int e = p;
        if (!pub.compare_exchange_strong(e, -1)) { taking.store(-1); return nullptr; }
        const int old = cur.load();
        if (old >= 0 && rs >= 0) { retLeft[rs] = retHold; ret[rs].store(old); }
        cur.store(p); taking.store(-1);
        return buf[p].get();
    }
    long retHold = 12000;
};

// ---- R4, Transmission (dsp doc 3.2 to 3.4; the lab's tools/as-lab/talk.py). Phonemes are single letters: 'S' sh, 'Z' zh,
// '@' the neutral vowel. Fixed arrays only: a syllable is built on the audio thread at a note or a step without allocating.
constexpr double kPhi = 1.6180339887;
struct Syl { char on[8] = {0}, vo[3] = {0}, co[8] = {0}; uint8_t non = 0, nvo = 0, nco = 0; bool rest = false; };
inline const double* vowF(char c) {
    static const double V[6][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}, {500, 1500, 2500}};
    switch (c) { case 'a': return V[0]; case 'e': return V[1]; case 'i': return V[2]; case 'o': return V[3]; case 'u': return V[4]; default: return V[5]; }
}
struct Son { char c; double F[3], G[3], ms; };
inline const Son* sonOf(char c) {
    static const Son S[6] = {{'m', {250, 1000, 2200}, {0.6, 0.10, 0.03}, 55}, {'n', {250, 1500, 2600}, {0.6, 0.10, 0.03}, 55},
                             {'l', {350, 1100, 2700}, {0.7, 0.35, 0.2}, 45}, {'r', {350, 1250, 1600}, {0.7, 0.35, 0.2}, 45},
                             {'w', {300, 650, 2300}, {0.7, 0.35, 0.2}, 45}, {'y', {270, 2250, 3000}, {0.7, 0.35, 0.2}, 45}};
    for (const Son& s : S) if (s.c == c) return &s;
    return nullptr;
}
struct Plo { char c; double F[3], band, closeMs; bool voiced; double gain, tickHz; };
inline const Plo* ploOf(char c) {   // run 4: burst level 0.4 x a gain per place; the alien tick 0.7
    static const Plo P[6] = {{'p', {250, 900, 2200}, 1000, 28, false, 1.25, 2000}, {'b', {250, 900, 2200}, 1000, 14, true, 1.25, 2000},
                             {'t', {250, 1800, 2700}, 4500, 28, false, 0.5, 6000}, {'d', {250, 1800, 2700}, 4500, 14, true, 0.5, 6000},
                             {'k', {250, 2400, 2600}, 2200, 28, false, 1.0, 3500}, {'g', {250, 2400, 2600}, 2200, 14, true, 1.0, 3500}};
    for (const Plo& p : P) if (p.c == c) return &p;
    return nullptr;
}
struct Fri { char c; double f0, q, ms, lv; bool voiced; double ca, cb, cms; };
inline const Fri* friOf(char c) {   // run 4: the hiss levels 5 dB down; the chirp 6.2 x the level
    static const Fri F[7] = {{'s', 6500, 3.0, 70, 0.11, false, 9000, 3000, 45}, {'z', 6500, 3.0, 60, 0.08, true, 2000, 7000, 45},
                             {'S', 3200, 2.5, 70, 0.11, false, 5000, 1500, 45}, {'Z', 3200, 2.5, 60, 0.08, true, 1500, 5000, 45},
                             {'f', 5000, 0.7, 55, 0.056, false, 7000, 5000, 25}, {'v', 5000, 0.7, 50, 0.045, true, 5000, 7000, 25},
                             {'h', 1500, 1.0, 50, 0.068, false, 1200, 2400, 40}};
    for (const Fri& f : F) if (f.c == c) return &f;
    return nullptr;
}
inline bool isVow(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u' || c == '@'; }
// dsp doc 3.2: the human formants pulled toward the alien mouth (Language L 0..1), then Throat; 150 .. 7000 Hz
inline void formants(const double* F, double L, double throat, double out[3]) {
    const double v = clampd(std::log(F[1] / 600.0) / std::log(2500.0 / 600.0), 0, 1), st = std::pow(kPhi, 0.5 + 1.5 * v);
    const double A[3] = {F[0], F[0] * st, F[0] * st * st}, k = std::exp2(throat / 12);
    for (int i = 0; i < 3; i++) out[i] = clampd(std::pow(F[i], 1 - L) * std::pow(A[i], L) * k, 150, 7000);
}
// dsp doc 3.3: letters to phonemes (one word, letters only); returns the length
inline int wordPhonemes(const char* w0, int n0, char* out, int cap) {
    char w[256]; int n = 0;
    for (int i = 0; i < n0 && n < 255; i++) { const unsigned char ch = (unsigned char)w0[i]; if (std::isalpha(ch)) w[n++] = (char)std::tolower(ch); }
    w[n] = 0;
    auto in = [](char c, const char* s) { return c && std::strchr(s, c) != nullptr; };
    if (n > 2 && w[n - 1] == 'e' && !in(w[n - 2], "aeiouy")) { bool other = false; for (int i = 0; i < n - 2; i++) if (in(w[i], "aiouy")) other = true; if (other) w[--n] = 0; }
    static const char* const DI[22][2] = {{"tch", "tS"}, {"sch", "S"}, {"sh", "S"}, {"ch", "tS"}, {"th", "f"}, {"ph", "f"}, {"ng", "n"}, {"qu", "kw"}, {"ck", "k"},
        {"wh", "w"}, {"rh", "r"}, {"oo", "u"}, {"ee", "i"}, {"ea", "i"}, {"ou", "au"}, {"ow", "au"}, {"ai", "ei"}, {"ay", "ei"}, {"oy", "oi"}, {"aa", "a"}, {"uu", "u"}, {"ii", "i"}};
    int o = 0; auto put = [&](const char* s) { for (; *s && o < cap; s++) out[o++] = *s; };
    for (int i = 0; i < n;) {
        bool hit = false;
        for (const auto& d : DI) { const int l = (int)std::strlen(d[0]); if (std::strncmp(w + i, d[0], l) == 0) { put(d[1]); i += l; hit = true; break; } }
        if (hit) continue;
        const char ch = w[i], nx = i + 1 < n ? w[i + 1] : 0;
        if (ch == 'c' && in(nx, "eiy")) put("s");
        else if (ch == 'y') put(nx && in(nx, "aeiou") ? "y" : "i");
        else if (ch == 'c' || ch == 'q') put("k");
        else if (ch == 'x') put("ks");
        else if (ch == 'j') put("dZ");
        else if (in(ch, "aeiou") || sonOf(ch) || ploOf(ch) || friOf(ch)) { const char s[2] = {ch, 0}; put(s); }
        i++;
    }
    return o;
}
// onset, one or two vowels, coda: between two vowels one consonant starts the next syllable; of more, the first closes this one
inline int splitSyl(const char* ph, int n, Syl* out, int cap) {
    int idx[256], ni = 0; for (int i = 0; i < n; i++) if (isVow(ph[i])) idx[ni++] = i;
    auto fill = [](char* d, int dcap, uint8_t& dn, const char* s, int len) { dn = 0; for (int i = 0; i < len && dn < dcap - 1; i++) d[dn++] = s[i]; d[dn] = 0; };
    if (ni == 0) { if (n == 0 || cap < 1) return 0; Syl s; fill(s.on, 8, s.non, ph, n); s.vo[0] = '@'; s.nvo = 1; out[0] = s; return 1; }
    int ga[128], gb[128], ng = 0;
    for (int i = 0; i < ni && ng < 128;) { const int j = (i + 1 < ni && idx[i + 1] == idx[i] + 1) ? i + 1 : i; ga[ng] = idx[i]; gb[ng] = idx[j]; ng++; i = j + 1; }
    int o = 0, start = 0;
    for (int g = 0; g < ng && o < cap; g++) {
        const int a = ga[g], b = gb[g];
        const int bs = b + 1, be = g + 1 < ng ? ga[g + 1] : n, len = be - bs;
        const int ncoda = g + 1 < ng ? (len <= 1 ? 0 : 1) : len;
        Syl s; fill(s.on, 8, s.non, ph + start, a - start); fill(s.vo, 3, s.nvo, ph + a, b - a + 1); fill(s.co, 8, s.nco, ph + bs, ncoda);
        out[o++] = s; start = bs + ncoda;
    }
    return o;
}
// the typed text as syllables; '.', ',' and '-' (as their own words) are rests
inline int textSyllables(const std::string& t, Syl* out, int cap) {
    int o = 0; size_t i = 0; const size_t n = std::min<size_t>(t.size(), 400);
    while (i < n && o < cap) {
        const char c = t[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') { i++; continue; }
        if (c == '.' || c == ',' || c == '-') { Syl r; r.rest = true; out[o++] = r; i++; continue; }
        size_t j = i; while (j < n && !std::strchr(" \t\n\r.,-", t[j])) j++;
        char ph[512]; const int m = wordPhonemes(t.data() + i, (int)(j - i), ph, 511);
        o += splitSyl(ph, m, out + o, cap - o);
        i = j;
    }
    return o;
}
// syllable n of the invented language of this Seed (the pattern of dsp doc 1.5 with key 7)
inline void randomSyl(uint32_t tseed, uint32_t n, Syl& s) {
    static const char* const ON[20] = {"", "", "k", "k", "t", "z", "z", "r", "n", "v", "S", "g", "m", "l", "ks", "kr", "zr", "f", "d", "h"};
    static const char VO[8] = {'a', 'a', 'e', 'i', 'i', 'o', 'u', 'u'};
    static const char* const CO[12] = {"", "", "", "", "", "", "n", "k", "S", "r", "ks", "m"};
    double u[4]; pattern(tseed, 7, n, u);
    s = Syl();
    const char* on = ON[std::min(19, (int)(u[0] * 20))]; for (; *on; on++) s.on[s.non++] = *on;
    s.vo[s.nvo++] = VO[std::min(7, (int)(u[1] * 8))];
    if (u[3] < 0.2) { const char v2 = VO[std::min(7, (int)(u[3] * 5 * 8))]; if (v2 != s.vo[0]) s.vo[s.nvo++] = v2; }
    const char* co = CO[std::min(11, (int)(u[2] * 12))]; for (; *co; co++) s.co[s.nco++] = *co;
}
inline std::string spell(const Syl& s) {
    if (s.rest) return "-";
    std::string r;
    for (const char* p : {(const char*)s.on, (const char*)s.vo, (const char*)s.co})
        for (; *p; p++) r += *p == 'S' ? std::string("sh") : *p == 'Z' ? std::string("zh") : *p == '@' ? std::string("e") : std::string(1, *p);
    return r;
}
// one stretch of the mouth (the formants glide to F; levels G; jump: start from J; hold: stay where the mouth is)
struct Seg { long a = 0; double F[3] = {500, 1500, 2500}, G[3] = {0, 0, 0}, J[3] = {0, 0, 0}; bool jump = false, hold = false; };
// a consonant's spark (dsp doc 3.3): a burst (band-passed noise and the alien tick) or a hiss (noise and the alien chirp)
struct Spk {
    long at = 0, n = 0, m = 0; bool fric = false;
    double hl = 0, al = 0;                        // the human and alien levels (already x cos and sin of pi L / 2)
    double b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0; uint32_t rng = 1;
    double tf = 0, ca = 0, cr = 1, cd = 1, ph = 0, nE = 1, sr = 48000;
    double tick(long t) {
        const long i = t - at;
        if (i < 0 || i >= n) return 0;
        // noise: four uniforms (about normal), restarted from (Seed, syllable, consonant): it repeats
        double u = 0; for (int k = 0; k < 4; k++) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; u += rng / 4294967296.0; }
        const double x = (u - 2) * 1.7320508075688772;
        const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = y;
        double o;
        if (!fric) {
            o = hl * y * std::exp(-3.0 * i / nE) * 2.5;
            if (i < m) { const double p = i * tf / sr, s = std::sin(kPi * std::min(p, 1.0)); o += al * std::sin(kTau * p) * s * s; }
        } else {
            const double f5 = 0.005 * sr, w = std::min(1.0, i / f5) * std::min(1.0, (n - i) / f5);
            o = hl * y * w;
            if (i < m) {
                ph += std::min(ca * std::pow(cr, i / (cd * sr)), 0.2 * sr) / sr;
                o += al * std::sin(kTau * ph) * std::exp(-3.0 * i / (cd * sr)) * std::min(1.0, i / (0.0005 * sr));
            }
        }
        return o;
    }
};
struct Tk {
    bool on = false, has = false; long t = 0; int nSeg = 0, iSeg = 0, nSp = 0;
    Seg seg[30]; Spk sp[16];
    double lf[3] = {0, 0, 0}, tl[3] = {0, 0, 0}, g[3] = {0, 0, 0}, gt[3] = {0, 0, 0}, v1[3] = {500, 1500, 2500}, W = 1;
};
// dsp doc 2.3: the 12 mode ratios of the four crystals (Cubic, Hex, Quasi, Harmonic); the lowest mode is 1
constexpr double kLat[4][12] = {
    {1, 1.4142135623730951, 1.7320508075688772, 2, 2.2360679774997898, 2.4494897427831779, 2.8284271247461903, 3, 3.1622776601683795, 3.3166247903554, 3.4641016151377544, 3.6055512754639891},
    {1, 1.7320508075688772, 2, 2.6457513110645907, 3, 3.4641016151377544, 3.6055512754639891, 4, 4.3588989435406740, 4.5825756949558398, 5, 5.1961524227066320},
    {1, 1.6180339887498949, 2, 2.6180339887498949, 3.2360679774997898, 3.6180339887498949, 4.2360679774997898, 4.6180339887498949, 5.2360679774997898, 5.8541019662496847, 6.2360679774997898, 6.8541019662496847},
    {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12}};
// dsp doc 2.5: Spread 'Interval', semitones by zones of u = 1 - Focus (under 0.2, 0.2, 0.4, 0.6, 0.8 and up)
constexpr double kIvL[5] = {0, 12, 12, 12, 24}, kIvB[5] = {0, 0, 7, 19, 19};
inline std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }

// a two-pole high pass (the coefficients are shared: the 150 Hz Butterworth of dsp doc 2.6 and 3.7), its own state
struct Hp2 {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void clear() { x1 = x2 = y1 = y2 = 0; }
    double run(double x, const double* c) { const double y = c[0] * x + c[1] * x1 + c[2] * x2 - c[3] * y1 - c[4] * y2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
};
inline int pow2At(int n) { int s = 1; while (s < n) s <<= 1; return s; }

// dsp doc 3.7: the Field, one per instrument (stereo in, stereo wet out, already x its wet level)
struct Field {
    static constexpr int NL = 8;
    std::vector<float> line, sh, ap; int lm = 0, sm = 0, am = 0, w = 0, sw = 0;
    int d[NL]; int apd[2][3]; int apW = 0; double apg[3] = {0.6, 0.6, 0.5};
    double g[NL], h[NL], lp[NL], kl = 0.5, shLp = 0, fbs = 0, wg = 0, spaceC = -1, sr = 48000;
    long t = 0, fill = 0; int W = 1, B = 1;   // fill: samples written since the restart (AS3 R4c: older reads give 0)
    Hp2 hp[2];
    // the eight line lengths: 19 ms x 1.618034^(k / 3.5), odd, no common divisor (44.1 kHz: 839 961 1103 1267 1453 1667 1913 2195)
    static void lengths(double rate, int out[NL]) {
        for (int k = 0; k < NL; k++) {
            int x = (int)std::lround(0.019 * rate * std::pow(1.6180339887, k / 3.5)) | 1;
            for (bool clash = true; clash;) { clash = false; for (int j = 0; j < k; j++) if (std::gcd(x, out[j]) > 1) { clash = true; x += 2; break; } }
            out[k] = x;
        }
    }
    void prepare(double rate) {
        sr = rate; lengths(rate, d);
        lm = pow2At(d[NL - 1] + 4); line.assign((size_t)lm * NL, 0.f);
        W = std::max(2, (int)(0.080 * rate)); B = d[0];
        sm = pow2At(W + B + 4); sh.assign(sm, 0.f);
        const double ms[3] = {5.3, 7.9, 3.1};
        for (int c = 0; c < 2; c++) for (int s = 0; s < 3; s++) apd[c][s] = std::max(1, (int)std::lround(ms[s] * (c ? 1.07 : 1.0) * 0.001 * rate));
        am = pow2At(apd[1][1] + 4); ap.assign((size_t)am * 6, 0.f);
        kl = 1 - std::exp(-kTau * 5000 / rate);
        clear();
    }
    void clear() {   // O(1) on the audio thread: the lines are not erased, the reads are gated by fill
        for (int k = 0; k < NL; k++) lp[k] = 0;
        shLp = 0; w = sw = apW = 0; t = 0; fill = 0; hp[0].clear(); hp[1].clear(); spaceC = -1;
    }
    // the loop's numbers for this Space and Shimmer (0..1)
    void set(double space, double shim) {
        if (space != spaceC) {
            spaceC = space;
            const double T60 = 0.3 * std::pow(8.0, space);
            for (int k = 0; k < NL; k++) { g[k] = std::pow(10.0, -3.0 * d[k] / (T60 * sr)); h[k] = std::pow(g[k], 1.0 / 0.6 - 1.0); }
            wg = 0.38 * space * std::pow(8.0, -0.5 * space);   // run 4: the room gets longer, not louder
        }
        fbs = 0.6 * shim * (1 - 0.5 * space);
    }
    void run(double inL, double inR, const double* hc, double& oL, double& oR) {
        double x[2] = {hp[0].run(inL, hc), hp[1].run(inR, hc)};
        for (int c = 0; c < 2; c++) for (int s = 0; s < 3; s++) {   // all-pass: v = x + g v(n - d); y = -g v + v(n - d)
            float* b = ap.data() + (size_t)(c * 3 + s) * am;
            const double vd = apd[c][s] <= fill ? b[(apW - apd[c][s]) & (am - 1)] : 0.f, v = x[c] + apg[s] * vd;
            b[apW] = (float)v; x[c] = -apg[s] * v + vd;
        }
        apW = (apW + 1) & (am - 1);
        double v[NL], sum = 0;
        for (int k = 0; k < NL; k++) {
            const double seg = d[k] <= fill ? line[(size_t)k * lm + ((w - d[k]) & (lm - 1))] : 0.f;
            lp[k] += kl * (seg - lp[k]);
            v[k] = h[k] * seg + (1 - h[k]) * lp[k]; sum += v[k];
        }
        double s = 0;
        if (fbs > 0) {   // the shimmer: two taps of the wet mono, 80 ms sin^2 windows half a window apart, running twice as fast
            for (int o = 0; o < 2; o++) {
                const int ph = (int)((t + (o ? W / 2 : 0)) % W);
                const double wv = std::sin(kPi * ph / W);
                if (B + (W - ph) <= fill) s += sh[(sw - (B + (W - ph))) & (sm - 1)] * wv * wv;
            }
            shLp += kl * (s - shLp); s = shLp;
        } else shLp = 0;
        const double q = 0.25 * sum;
        for (int k = 0; k < NL; k++) line[(size_t)k * lm + w] = (float)(x[k & 1] + fbs * s + g[k] * (v[k] - q));
        const double L = v[0] - v[1] + v[2] - v[3] + v[4] - v[5] + v[6] - v[7], R = v[0] + v[1] - v[2] - v[3] + v[4] + v[5] - v[6] - v[7];
        sh[sw] = (float)(0.25 * (L + R)); sw = (sw + 1) & (sm - 1);
        w = (w + 1) & (lm - 1); t++; if (fill < (1L << 30)) fill++;
        oL = 0.75 * wg * L; oR = 0.75 * wg * R;
    }
};
// dsp doc 3.7: the Echo, ping-pong (repeat r at r x time, Feedback^(r - 1), odd ones left, even ones right, x 1.41), each
// pass through a 6 kHz low pass and a 200 Hz high pass (one pole each)
struct Echo {
    std::vector<float> a, b; int m = 1, w = 0; double kl = 0.5, rh = 0.99, lA = 0, lB = 0, hxA = 0, hyA = 0, hxB = 0, hyB = 0;
    long fill = 0; int Da = -1, Db = 1, xf = 0, xN = 960;   // AS3 R4c: samples written since the restart (older ones read as 0);
                                                           // a new time crossfades from read point Da to Db in 20 ms
    Hp2 hp;
    void prepare(double rate) {
        m = pow2At((int)(4.0 * rate) + 8); a.assign(m, 0.f); b.assign(m, 0.f);
        kl = 1 - std::exp(-kTau * 6000 / rate); rh = std::exp(-kTau * 200 / rate);
        xN = std::max(16, (int)(0.020 * rate));   // a new time or tempo: a 20 ms raised-cosine crossfade (no jump of the read point)
        clear();
    }
    // O(1) on the audio thread: nothing is erased; reads older than the restart give 0 until the line is written again
    void clear() { fill = 0; Da = -1; xf = 0; w = 0; lA = lB = hxA = hyA = hxB = hyB = 0; hp.clear(); }
    int maxD() const { return m - 4; }
    float at(const std::vector<float>& z, int di) const { return di <= fill ? z[(w - di) & (m - 1)] : 0.f; }
    void run(double in, int Dt, double fb, const double* hc, double& oL, double& oR) {
        const double x = hp.run(in, hc);
        Dt = Dt < 1 ? 1 : (Dt > maxD() ? maxD() : Dt);
        if (Da < 0) Da = Dt;
        if (xf == 0 && Dt != Da) { Db = Dt; xf = 1; }   // a change while one runs waits for its end
        double yA = at(a, Da), yB = at(b, Da);
        if (xf > 0) {
            const double c = 0.5 - 0.5 * std::cos(kPi * xf / xN);
            yA += c * (at(a, Db) - yA); yB += c * (at(b, Db) - yB);
            if (++xf > xN) { Da = Db; xf = 0; }
        }
        lA += kl * (yA - lA); { const double y = lA - hxA + rh * hyA; hxA = lA; hyA = y; yA = y; }
        lB += kl * (yB - lB); { const double y = lB - hxB + rh * hyB; hxB = lB; hyB = y; yB = y; }
        a[w] = (float)(x + fb * yB); b[w] = (float)(fb * yA);
        w = (w + 1) & (m - 1); if (fill < m) fill++;
        oL = 1.41 * yA; oR = 1.41 * yB;
    }
};
}  // namespace as3

class ProximaCentauri : public Instrument {
public:
    bool restsExact() const override { return false; }   // its clocks run on while it is silent
    ProximaCentauri() {
        for (const ParamInfo& pi : params()) vals_[pi.key] = pi.def;   // every key exists: a live set() never allocates
        tab_ = as3::tableOf("Core");   // R4: the contract's default isotope (AS1 run 4)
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
            {"level", "Level", "dB", -24, 12, -6}, {"morph", "Morph", "%", 0, 100, 0, false},
            // ---- R4e: AS1 run 4's proposals (contract section 5, dsp doc 4.7)
            {"penv", "Pitch snap", "oct", -4, 4, 0, false}, {"ptime", "Snap time", "ms", 2, 500, 30, false}, {"accent", "Accent", "%", 0, 100, 0, false},
            {"tloop", "Loop", "", 1, 32, 8, false}, {"w1retrig", "Wave 1 restart", "", 0, 1, 0, false}, {"w2retrig", "Wave 2 restart", "", 0, 1, 0, false}};
        return P;
    }

    void setText(const std::string& key, const std::string& v) override {
        if (key == "mode") { const int m = as3::modeOf(v); if (m >= 0) mode_ = m; }
        else if (key == "iso") {   // R4d: 'sample' reads the dropped sample's slice; with no sample yet the table stays
            isoSmp_ = as3::lower(v) == "sample";
            if (!isoSmp_) tab_ = as3::tableOf(v);
            else { const int c = smp_.cur.load(); if (c >= 0) tab_ = smp_.buf[c].get(); }
        }
        // R4: Transmission's text (parsed here, on the control side), Step and its sync
        else if (key == "text") {
            if (v != text_) { text_ = v; nSyl_ = as3::textSyllables(v, syl_, kMaxSyl); sylCtr_ = 0; }
        }
        else if (key == "tstep") tstepBeats_ = as3::noteBeats(v, 0.5);
        else if (key == "tsync") stepNote_ = as3::lower(v) != "free";
        else if (key == "lsync") lsync_ = !as3::isFree(v);
        else if (key == "lnote") lnoteBeats_ = as3::noteBeats(v, 0.25);
        else if (key == "config") { omicron_ = as3::lower(v) == "omicron"; targets(); }
        else if (key == "fshape") { const std::string l = as3::lower(v); spread_ = l == "interval" ? 1 : l == "time" ? 2 : 0; }
        else if (key == "bpol") odd_ = as3::lower(v) == "odd";
        // R3: Abduction, the Echo's time, the Waves and their targets
        else if (key == "abdir") { abSg_ = as3::lower(v) == "down" ? -1 : 1; targets(); }
        else if (key == "absync") { abSync_ = !as3::isFree(v); targets(); }
        else if (key == "abnote") { abBeats_ = as3::noteBeats(v, 4); targets(); }
        else if (key == "enote") eBeats_ = as3::noteBeats(v, 0.75);
        else if (key == "w1sync" || key == "w2sync") wSync_[key[1] - '1'] = !as3::isFree(v);
        else if (key == "w1note" || key == "w2note") wBeats_[key[1] - '1'] = as3::noteBeats(v, 1);   // AS1 run 4's proposal: the synced Wave's note value
        else if (key == "w1shape" || key == "w2shape") {
            static const char* const S[5] = {"sine", "triangle", "saw", "square", "flight"};
            const std::string l = as3::lower(v);
            for (int i = 0; i < 5; i++) if (l == S[i]) wShape_[key[1] - '1'] = i;
        }
        else if (key == "w1to" || key == "w2to" || key == "mto") parseTargets(key == "mto" ? 2 : key[1] - '1', v);
        // the other texts are read from their step on
    }
    // a switch the page may send as a number
    void setExtra(const std::string& key, double v) override {
        if (key == "mode" && v >= 0 && v < 6) mode_ = (int)v;
        else if (key == "lsync") lsync_ = v >= 0.5;
        else if (key == "absync") { abSync_ = v >= 0.5; targets(); }
        else if (key == "abdir") { abSg_ = v < 0.5 ? 1 : -1; targets(); }   // 0 Up, 1 Down
        else if (key == "w1sync") wSync_[0] = v >= 0.5;
        else if (key == "w2sync") wSync_[1] = v >= 0.5;
        else if (key == "w1shape" && v >= 0 && v < 5) wShape_[0] = (int)v;
        else if (key == "w2shape" && v >= 0 && v < 5) wShape_[1] = (int)v;
        else if (key == "config") { omicron_ = v < 0.5; targets(); }   // 0 Omicron, 1 Delta (the menu's order)
        else if (key == "fshape" && v >= 0 && v < 3) spread_ = (int)v;
        else if (key == "bpol") odd_ = v < 0.5;   // 0 Odd, 1 All
        else if (key == "tsync") stepNote_ = v < 0.5;   // 0 Note, 1 Free (the menu's order)
    }

    // R4b: State B ("b", an object of the contract's ids and values): Morph and mode Warp move every continuous control
    // toward it (dsp doc 3.6). Read on the control side into fixed slots (the audio thread only reads them).
    void setJson(const JValue& o) override {
        Instrument::setJson(o);
        const JValue* b = o.get("b");
        if (b && b->t == JValue::Object) { setStateB(*b); settle(); }
    }
    void setStateB(const JValue& b) {
        int n = 0;
        for (const auto& kv : b.o) {
            if (n >= kB) break;
            double v;
            if (kv.second.t == JValue::Number) v = kv.second.n; else if (kv.second.t == JValue::Bool) v = kv.second.b ? 1 : 0; else continue;
            if (kv.first.size() >= sizeof(BK::key) || kv.first == "morph" || kv.first == "level" || noMorph(kv.first.c_str())) continue;
            const ParamInfo* pi = nullptr; for (const ParamInfo& x : params()) if (x.key == kv.first) pi = &x;
            if (!pi) continue;
            BK& e = bk_[n++]; std::strncpy(e.key, kv.first.c_str(), sizeof e.key - 1); e.key[sizeof e.key - 1] = 0;
            e.v = as3::clampd(v, pi->min, pi->max);
            static const char* const lg[] = {"charge", "lring", "btime", "ctime", "lsize"};
            e.log = false; for (const char* x : lg) if (kv.first == x && pi->min > 0) e.log = true;
        }
        nB_ = n;
        targets();
    }
    // the mod wheel is the Abduction's pull while abmw is on (then it gives no vibrato)
    bool control(int kind, int num, double v) override {
        if (kind == 1 && num == 1 && k_.abmw) { abWheel_ = as3::clampd(v, 0, 1); return true; }
        return Instrument::control(kind, num, v);
    }
    void songPos(long frame, double beat0) override { songF_ = frame; beat0_ = beat0; songNew_ = true; }

    // ---- for the checks (native/instruments/tests/acen_check.cpp)
    double abPitch() const { return abP_; }   // the Abduction's pitch offset now (octaves)
    double abPull() const { return abC_; }
    double modValue(const std::string& key) const { return q(key); }   // a control with the Waves and env 2 on it
    static void patternFor(uint32_t seed, uint32_t key, uint32_t n, double u[4]) { as3::pattern(seed, key, n, u); }
    long cyclesFired() const { return fired_; }
    long cyclesAll() const { return cycles_; }
    int voicesOn() const { int k = 0; for (const V& v : v_) if (v.on) k++; return k; }
    long readerSamples() const { return rdN_; }   // reader output samples computed (how many readers ran)
    // R4: the first n syllables of the text (or of the invented language) as letters
    std::string sylSpell(int n) const {
        std::string r;
        for (int i = 0; i < n; i++) {
            as3::Syl s;
            if (k_.rand || nSyl_ == 0) as3::randomSyl(k_.tseed, (uint32_t)i % k_.tloop, s); else { if (i >= nSyl_) break; s = syl_[i]; }
            if (i) r += ' ';
            r += as3::spell(s);
        }
        return r;
    }
    void formantsNow(double o[3]) const { const V* nv = nullptr; for (const V& v : v_) if (v.on && (!nv || v.born > nv->born)) nv = &v; for (int k = 0; k < 3; k++) o[k] = nv ? nv->tF[k] : 0; }

protected:
    void report() {
        int c = 0; const V* nv = nullptr;
        for (const V& v : v_) if (v.on && !v.fade) { c++; if (!nv || v.born > nv->born) nv = &v; }
        for (float& x : drV_) x = -1;
        drV_[0] = (float)c; drV_[1] = (float)(1 - sFocus_.v); drV_[2] = (float)abC_; drV_[11] = (float)sylSpoken_;
        const double gg[3] = {sA1_.v, sA2_.v, sA3_.v};
        for (int a = 0; a < 3; a++) { if (gg[a] > 0) drV_[5 + a] = (float)std::min(1.0, 0.5 * drAmp_[a]); drAmp_[a] = 0; }   // x the instrument's 6 dB of headroom
        if (!nv) { for (int k = 13; k < kDrN; k++) drV_[k] = 0; drSeq_++; return; }
        const V& v = *nv;
        if (v.tk.on && v.tAmt > 0) { drV_[3] = (float)v.tF[0]; drV_[4] = (float)v.tF[1]; }
        const Rd& r = v.rd[0];
        drV_[8] = (float)r.k; drV_[9] = (float)r.hist; drV_[10] = (float)std::min(1.0, v.lvl);
        if (v.kind == as3::Beam) drV_[12] = (float)v.bE;
        // one cycle: P output samples ending where the newest cycle of Bend's reader began (about 10 samples of halfband later)
        const double P = as3::clampd(sr_ / std::max(1.0, v.fPrev), 4, kRing / 2 - 64);
        const double phi = as3::clampd(((double)v.ii - r.tpos) / std::max(1e-9, r.T), 0, 1);
        const double end = (double)drW_ - phi * P - 10;
        for (int i = 0; i < 48; i++) {
            const double x = end - P + P * i / 48.0, fl = std::floor(x); const int i0 = (int)((long)fl & (kRing - 1)), i1 = (i0 + 1) & (kRing - 1);
            const double fr = x - fl;
            drV_[13 + i] = (float)as3::clampd(drRing_[i0] + fr * (drRing_[i1] - drRing_[i0]), -1, 1);
        }
        drSeq_++;
    }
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
            hc_[0] = hb0_; hc_[1] = hb1_; hc_[2] = hb2_; hc_[3] = ha1_; hc_[4] = ha2_;
        }
        // R3: the Field and the Echo (their lines sized here), the Abduction, the Waves' clock
        field_.prepare(sr_); echo_.prepare(sr_); fieldOn_ = echoOn_ = false;
        for (int a = 0; a < 4; a++) { dcut_[a] = dcut1_[a] = 0; } dcutOn_ = false; dcutK_ = std::exp(-1 / (0.0007 * sr_));
        abPrev_ = false; abAct_ = abStuck_ = false; abRel_ = 0; abT_ = 0; abC_ = abW_ = abPh_ = abP_ = abQ_ = 0; abCe_ = -1;
        wclk_ = 0; modCnt_ = 0; songPrev_ = -1; playing_ = false; songNew_ = false;
        kG_ = 1 - std::exp(-1 / (4.0 / 3 * 0.001 * sr_)); std::memset(drRing_, 0, sizeof drRing_); drW_ = 0; drC_ = 0; for (double& x : drAmp_) x = 0; stepIdx_ = -1; prevPlay_ = false; lastHas_ = false; lastEnd_ = -1000000;
        for (double& x : mtOff_) x = 0;
        smp_.retHold = (long)(0.25 * sr_);
        settle();
        pitchModReset();
    }
    void settle() override { targets(); for (as3::Sm* s : smooth()) s->snap(s->t); }
    // R4d: the sample isotope's sample ("sfile": scene_load reads it after setJson, off the audio thread). Both channels to
    // one, the buffers made once, the first slice built here (so a song plays it from its first note), then the builder thread.
    void setSample(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) override {
        if (!L || L->empty()) return;
        smp_.halt();
        auto m = std::make_shared<std::vector<float>>(L->size());
        const bool st2 = R && R->size() == L->size();
        for (size_t i = 0; i < L->size(); i++) (*m)[i] = st2 ? 0.5f * ((*L)[i] + (*R)[i]) : (*L)[i];
        smp_.mono = m;
        const double st = q("sstart"), sz = q("ssize"); reqSt_ = st; reqSz_ = sz;
        if (!smp_.buf[0]) {
            for (auto& b : smp_.buf) { b.reset(new wtt::Table); b->d.assign((size_t)wtt::WTF * wtt::NL * wtt::TW, 0.f); }
            as3::sliceTable(*m, st, sz, *smp_.buf[0]);
            smp_.cur.store(0); smp_.done.store(smp_.want.load());
            if (isoSmp_) tab_ = smp_.buf[0].get();
        } else { smp_.wSt.store((float)st); smp_.wSz.store((float)sz); smp_.want.fetch_add(1); }
        smp_.has.store(true);
        smp_.th = std::thread([this] { smp_.loop(); });
    }
public:
    // for the checks: wait (up to 3 s) until the builder has made the slice of the newest Start and Size
    bool sampleBuilt() { for (int i = 0; i < 3000 && smp_.done.load() != smp_.want.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(1)); return smp_.done.load() == smp_.want.load(); }
protected:
    void changed(const std::string& key) override { (void)key; targets(); }

    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long lenFrames) override {
        const bool mono = p("mono") >= 0.5;
        // the key stack (mono's legato and its return to a held key)
        removeHeld(pitch);
        if (held_ < kHeld) heldK_[held_++] = pitch;
        // the Waves' clock while the song is stopped: from the note that wakes the instrument
        if (!playing_) { bool any = false; for (const V& v : v_) if (v.on) any = true; if (!any) wclk_ = 0; }
        // mono legato (Hover and Talk only: every Pulse, Tick, Beam and Warp note is a new hit): the sounding voice takes the new pitch
        if (mono && legatoMode() && held_ > 1) {
            for (V& v : v_) if (v.on && !v.fade && v.held && !v.rel) {
                v.tgt = pitch; v.key = pitch; v.vel = as3::clampd(vel, 0, 1); accentOf(v);
                if (p("glide") <= 0) v.semi = pitch;
                talkNote(v, lenFrames, true);   // R4: a legato note takes the next syllable; the mouth glides on
                return;
            }
        }
        if (k_.retrig[0] || k_.retrig[1]) {   // R4e: a Wave with Restart starts again with this note; with nothing sounding the
            // glides start from the Waves' first values too, so every hit is the same bits (dsp doc 4.7)
            bool any = false; for (const V& v : v_) if (v.on) any = true;
            rtAt_ = mclk_; modCnt_ = 0;
            if (nMt_ > 0 && !any) { updateMods(playing_ ? (double)songF_ : (double)wclk_, playing_); for (as3::Sm* s : smooth()) s->snap(s->t); }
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
        // every slot busy (task API review): the fading voice nearest its end, else the oldest ringing tail, else the oldest;
        // what it still plays is handed to the steal fade (dcut_), so the cut is never a step
        if (!slot) for (V& v : v_) if (v.on && v.fade > 0 && (!slot || v.fade < slot->fade)) slot = &v;
        if (!slot) for (V& v : v_) if (v.tail && (!slot || v.born < slot->born)) slot = &v;
        if (!slot) for (V& v : v_) if (!slot || v.born < slot->born) slot = &v;
        if (slot->on) { for (int a = 0; a < 4; a++) { dcut_[a] += slot->lo[a]; dcut1_[a] += slot->lo1[a]; } dcutOn_ = true; }
        start(*slot, pitch, vel, lenFrames);
    }
    void onNoteOff(int pitch) override {
        removeHeld(pitch);
        const bool mono = p("mono") >= 0.5;
        for (V& v : v_) {
            if (!v.on || !v.held || v.key != pitch) continue;
            if (mono && legatoMode() && held_ > 0 && !v.win && !v.shot) {   // back to the newest key still held, legato
                v.tgt = v.key = heldK_[held_ - 1];
                if (p("glide") <= 0) v.semi = v.tgt;
                continue;
            }
            v.held = false;
            if (!v.win && !v.shot) release(v);
            else if (v.win || v.shot) {
                v.env2.release(std::max(1L, (long)std::lround(std::max(0.002, p("mr")) * sr_)));
                // task PXH (Ilja, 17 Dec 2026: a short key press held Proxima for its whole Length): a Pulse note with One-shot
                // off ends with the key, fading over the Release time; it never plays past its Length. One-shot on: the whole Length.
                if (v.kind == as3::Pulse && p("shot") < 0.5) gateOff(v);
            }
        }
    }
    void onAllOff() override {
        held_ = 0;
        for (V& v : v_) if (v.on) { v.held = false; if (!v.fade) v.fade = v.fadeN = std::max(1, (int)(.003 * sr_)); }
    }

    void renderSpan(float* L, float* R, int n) override {
        NodeFloatState fz;   // flush-to-zero for the whole call: no denormal stalls in any recursive state
        Fr F; F.h = as3::hbTaps().h;
        if (smp_.ready()) { if (const wtt::Table* t = smp_.adopt(n)) { if (isoSmp_) tab_ = t; } }   // R4d: a new slice, between cycles' reads
        if (songNew_) {   // the song moves: the Waves count from its start; it stands still: from the note that woke the instrument
            songNew_ = false; playing_ = songPrev_ >= 0 && songF_ != songPrev_; songPrev_ = songF_;
        } else playing_ = false;
        if (playing_ && !prevPlay_) sylCtr_ = 0;   // R4: the syllables start again with the transport
        prevPlay_ = playing_;
        const long song0 = songF_;
        for (int j = 0; j < n; j++) {
            if ((modCnt_++ & 31) == 0 && (nMt_ > 0 || modWas_)) updateMods(playing_ ? (double)(song0 + j) : (double)wclk_, playing_);
            if ((modCnt_ & 31) == 5 && nB_ > 0 && (mode_ == as3::Warp || warpOn_)) {   // R4b: mode Warp morphs to State B over Length
                const V* wv = nullptr;
                for (const V& v : v_) if (v.on && !v.fade && !v.tail && v.kind == as3::Warp && (!wv || v.born > wv->born)) wv = &v;
                const double w = wv ? std::min(1.0, (double)wv->nOut / std::max(1L, wv->lenN)) : 0;
                if ((wv != nullptr) != warpOn_ || w != warpW_) { warpOn_ = wv != nullptr; warpW_ = w; targets(); }
            }
            // R4, Step = a note value: syllable = floor(song position / Step), restarted on each step while a note sounds
            if (!stepNote_) {
                curBeat_ = playing_ ? (double)(song0 + j) / sr_ * bpm_ / 60 + beat0_ : (double)wclk_ / sr_ * bpm_ / 60;
                const long idx = (long)std::floor(curBeat_ / std::max(1e-3, tstepBeats_));
                if (idx != stepIdx_) {
                    stepIdx_ = idx;
                    for (V& v : v_) if (v.on && v.tk.on && !v.rel && !v.tail && !v.fade) talkNote(v, -1, true);
                }
            }
            wclk_++; mclk_++;
            abTick();
            F.abP = abP_; F.abC = abQ_;
            if (abC_ != abCe_ && (modCnt_ & 15) == 1) { abCe_ = abC_; emitTargets(); }
            F.pm = pitchMod(sr_);
            F.tamt = sTalk_.tick();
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
            if (dcutOn_) {   // a stolen voice goes on from its last two samples (same value, same slope) and dies in a few ms:
                double mx = 0;   // two equal poles at r, x[n] = 2 r x[n-1] - r^2 x[n-2]
                for (int a = 0; a < 4; a++) {
                    const double x = 2 * dcutK_ * dcut_[a] - dcutK_ * dcutK_ * dcut1_[a];
                    dcut1_[a] = dcut_[a]; dcut_[a] = x; s[a] += x;
                    mx = std::max(mx, std::fabs(x) + std::fabs(dcut1_[a]));
                }
                if (mx < 1e-9) { for (int a = 0; a < 4; a++) dcut_[a] = dcut1_[a] = 0; dcutOn_ = false; }
            }
            for (int a = 0; a < 3; a++) drAmp_[a] = std::max(drAmp_[a], std::fabs(s[a]));   // R4: the display's amplifier levels
            // Focus Time: Lattice later by 45 u^2 ms, Beam by 90 u^2 ms (the lines are always written)
            dl_[0][dw_] = s[1]; dl_[1][dw_] = s[2];
            if (spread_ == 2 && u > 0) { s[1] = dRead(0, 0.045 * u * u * sr_); s[2] = dRead(1, 0.090 * u * u * sr_); }
            dw_ = (dw_ + 1) & (dSize_ - 1);
            // the Emitters (dsp doc 2.6): tilt and pan per amplifier, the Sub in the centre
            double oL = s[3], oR = s[3], snL = 0, snR = 0;
            const double gSp = sSpace_.tick(), gSh = sShim_.tick(), gEc = sEcho_.tick(), gEf = sEfb_.tick();
            const bool fx = gSp > 0 || gEc > 0;
            for (int a = 0; a < 3; a++) {
                double x = s[a];
                const double lo = lp_[a] += kLp_ * (x - lp_[a]);
                const double ty = sTy_[a].tick();
                if (ty != 0) {
                    if (ty != tyC_[a]) { tyC_[a] = ty; const double g0 = std::pow(10.0, -3 * std::fabs(ty) / 20); tyL_[a] = g0 * std::pow(10.0, -9 * ty / 20); tyH_[a] = g0 * std::pow(10.0, 9 * ty / 20); }
                    x = tyL_[a] * lo + tyH_[a] * (x - lo);
                }
                const double pn = as3::clampd(sPan_[a].tick(), -1, 1), snd = sSend_[a].tick();
                if (pn == 0) { oL += x; oR += x; if (fx) { snL += snd * x; snR += snd * x; } }
                else {
                    if (pn != pnC_[a]) { pnC_[a] = pn; pnL_[a] = std::sqrt(2.0) * std::cos((pn + 1) * as3::kPi / 4); pnR_[a] = std::sqrt(2.0) * std::sin((pn + 1) * as3::kPi / 4); }
                    oL += pnL_[a] * x; oR += pnR_[a] * x;
                    if (fx) { snL += snd * pnL_[a] * x; snR += snd * pnR_[a] * x; }
                }
            }
            // Belly first, always on: the side under 150 Hz is removed (one biquad for the instrument)
            const double mid = 0.5 * (oL + oR), side = 0.5 * (oL - oR);
            double sh = 0;
            if (side != 0 || hy1_ != 0 || hy2_ != 0 || hx1_ != 0 || hx2_ != 0) {
                sh = hb0_ * side + hb1_ * hx1_ + hb2_ * hx2_ - ha1_ * hy1_ - ha2_ * hy2_;
                hx2_ = hx1_; hx1_ = side; hy2_ = hy1_; hy1_ = sh;
            }
            double yl = mid + sh, yr = mid - sh;
            if (fx) {   // the Echo, then the Field (it takes 30 % of the Echo's repeats too); both wet, added to the dry sound
                double eL = 0, eR = 0;
                if (gEc > 0) {
                    if (!echoOn_) { echo_.clear(); echoOn_ = true; }
                    const int D = (int)as3::clampd(std::lround(eBeats_ * 60.0 / bpm_ * sr_), 1, echo_.maxD());
                    echo_.run(0.5 * (snL + snR), D, gEf, hc_, eL, eR);
                    eL *= gEc; eR *= gEc;
                } else echoOn_ = false;
                double fL = 0, fR = 0;
                if (gSp > 0) {
                    if (!fieldOn_) { field_.clear(); fieldOn_ = true; }
                    if ((modCnt_ & 31) == 2 || field_.spaceC < 0) field_.set(gSp, gSh);
                    field_.run(snL + 0.3 * eL, snR + 0.3 * eR, hc_, fL, fR);
                } else fieldOn_ = false;
                yl += eL + fL; yr += eR + fR;
            } else fieldOn_ = echoOn_ = false;
            yl *= gLvl; yr *= gLvl;
            if (!std::isfinite(yl) || !std::isfinite(yr)) { yl = yr = 0; panic(); }
            L[j] = (float)yl; R[j] = (float)yr;
            drRing_[drW_] = (float)(0.5 * (yl + yr)); drW_ = (drW_ + 1) & (kRing - 1);
            frame_++;
        }
        drC_ += n;
        if (drC_ >= 2048) { drC_ = 0; report(); }
    }
    // R4: the display report (AS4 C3, alengine 0.79's "di"; the page asks for it only while the panel is shown). 61 numbers:
    // [0] voices sounding, [1] focus error 0..1, [2] abduction 0..1, [3] F1 and [4] F2 in Hz (talking, after Language and
    // Throat), [5..7] Bend, Lattice, Beam levels 0..1, [8] emissions per cycle (Fission), [9] which of the last 16 cycles
    // fired (bits, 1 = the newest), [10] the voice's level 0..1, [11] syllables spoken, [12] the Beam's sweep 1..0, then
    // [13..60] one cycle of the sound as 48 points -1..1 (from the newest cycle start); -1 where a number is not sent
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq_; for (int k = 0; k < kDrN; k++) o[k] = drV_[k]; return kDrN; }
    static constexpr int kDrN = 61;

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
        uint32_t lim = 0; bool done = false; uint32_t hist = 0;   // mode Tick: the reader stops after lim cycles (skipped ones count)
        const float* fa = nullptr; const float* fb = nullptr; double fm = 0;   // the isotope's two frames at the chosen mip level
        float yprev[as3::kG + 1], ycur[as3::kG + 1]; int gNext = 0; double lastPhi = 0, lastY = 0;
        // Bend's warp (dsp doc 2.2), set per cycle: w(phi) = a phi + b wd (atan((phi - x0) / wd) + atan(x0 / wd))
        bool warp = false; double wa = 1, wb = 0, wwd = 1, wx0 = .5, wat0 = 0, pwPrev = 0, fr2 = .01, ff2 = .01, folds = 0;
        as3::Hb hb; double dcx = 0, dcy = 0, out = 0;
        // R4, Transmission (dsp doc 3.2): three formant emissions on this cycle clock: read phase, decay, frames per formant
        double tth[3] = {0, 0, 0}, tdec[3] = {1, 1, 1}, tdecMul[3] = {1, 1, 1}, thalf[3] = {1, 1, 1};
        const float* tfa[3] = {nullptr, nullptr, nullptr}; const float* tfb[3] = {nullptr, nullptr, nullptr};
        void clear() {
            n = 0; slot = -1; decOn = false; theta = 0; fired = true; stale = false; done = false;
            for (int k = 0; k < 3; k++) { tth[k] = 0; tdec[k] = 1; tfa[k] = tfb[k] = nullptr; }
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
        int kind = as3::Pulse; bool win = false;   // the note's mode; win: exactly lenN long (Pulse, Beam, Warp with One-shot)
        long flush = 0;                            // Tick: output samples since every reader stopped
        double bE = 0, bEMul = 1, bD = 1;          // Beam: e^(-3 t / Time), its step, the fade's d
        double wpPh = 0; long attN = 1;            // Warp: the pull's wobble phase, the squared attack's length
        double pE = 0, pEMul = 1, accS = 1, accE = 0;   // R4e: Pitch snap's e^(-3 t / Snap time) and its step; Accent's sweep factor and Element 115 offset
        double cMul = 1;                           // Charge x 2^(the Abduction's and the Warp pull's octaves)
        Env env2;                                  // the second envelope
        int key = 0, fade = 0, fadeN = 1; uint32_t born = 0; double vel = 0;
        double semi = 0, tgt = 0, cGl = 1, fPrev = 0;   // the pitch (semitones), glide's coefficient, the last sample's pitch (Hz)
        long ii = 0;   // inner samples since the note start (the readers' shared clock; not restarted by legato)
        double sw = 1, swMul = 1;   // the Charge sweep: e^(-3 t / Sweep time)
        Rd rd[3]; int src[3] = {0, 0, 0};   // Bend's, Lattice's and Beam's readers; src: the reader whose numbers it uses
        Lat lat; Bm bm;
        double sp = 0;   // the Sub's phase (cycles)
        Env env; long nOut = 0, lenN = 0, upN = 1, dnN = 1;   // Pulse: exactly Length, 0.5 ms up, 4 ms down
        long tailN = 0; double tailMax = 0;   // the ring-out after the envelope (crystal and comb)
        double lo[4] = {0, 0, 0, 0}, lo1[4] = {0, 0, 0, 0};   // this and the last sample's output per amplifier and the Sub (a steal hands them on)
        double drPh = 0, drA = 0, drB = 0; uint32_t drJ = 0; int drKey = 0;   // Hover's Drift walk
        double lvl = 0;   // the amp x velocity now (the display)
        as3::Tk tk; double tAmt = 0, tF[3] = {500, 1500, 2500}, tG[3] = {0, 0, 0}, tSp = 0;   // R4: the mouth of this voice
    };
    struct TkF { double cf[3], G[3], amt, spark; };   // a talking voice's numbers for one output sample (cf: formant / pitch)
    struct Fr {    // the numbers of one output sample, shared by the voices
        const double* h = nullptr;
        double pm = 1, tune = 0, chg = 1, ktr = 1, e115 = 0, gSub = 0, g[3] = {0, 0, 0}, fb = 0, fbN = 1, rL = 1, rB = 1;
        double abP = 0, abC = 0;   // the Abduction's pitch and Charge offsets (octaves)
        double tamt = 0;           // R4: the Talk amount (smoothed)
    };

    std::vector<as3::Sm*> smooth() {
        return {&sTune_, &sCharge_, &sTrack_, &sE115_, &sSub_, &sA1_, &sA2_, &sA3_, &sFb_, &sFocus_, &sLevel_,
                &sTy_[0], &sTy_[1], &sTy_[2], &sPan_[0], &sPan_[1], &sPan_[2], &sSend_[0], &sSend_[1], &sSend_[2],
                &sSpace_, &sShim_, &sEcho_, &sEfb_, &sTalk_};
    }
    // the numbers the audio thread reads, copied here when a knob moves (no map lookups per sample)
    struct K {
        double penv = 0, ptime = 30, accent = 0; uint32_t tloop = 8; bool retrig[2] = {false, false};   // R4e
        double cenv = 3, drift = .2, stab = 1, fiss = 1, half = 1, fus = 0, ipos = 0, subOct = .5, subiso = 0, ctime = 50, ar = .15; uint32_t seed = 115;
        double mass = 0, lens = .5, folds = 0;
        double lsize = 1, lring = .4, tau = .06, invN = 0; bool lfix = false, endless = false; double lr[12], lrT[12], lrG[12];
        double bsweep = 2, btime = .08;
        // R3: Abduction (abd and abmw as switches), the emitters' own places, Length's ms, Emissions, the amp Decay
        bool abd = false, abmw = false, abhold = false; double abdep = 2, abtime = 1, abwob = .4, abrate = 8, absnap = .03;
        double ex[3] = {0, 0, 0}, ey[3] = {0, 0, 0}; bool belly = true; double u = 0;
        double len = .09, ticks = 1, ad = .4, aa = .002;
        double kT = .05, lang = .7, throat = 0; uint32_t tseed = 51; bool rand = true;   // R4: Transmission
    } k_;
    // a control's value with the Waves and env 2 on it (dsp doc 3.8): the target moves by amount x value x half of its
    // range, in octaves for Charge, Size, times and rates, in its own units for the rest, then it is held in its range
    static bool noMorph(const char* k) {   // switches and lists keep the patch's value (dsp doc 3.6)
        static const char* const no[] = {"shot", "voices", "mono", "plock", "belly", "lfix", "subiso", "abhold", "abmw", "rand", "abd", "seed", "tseed", "suboct", "asel", "tloop", "w1retrig", "w2retrig"};
        for (const char* s : no) if (std::strcmp(k, s) == 0) return true;
        return false;
    }
    double q(const char* key) const {
        double b = p(key);
        if (morphW_ > 0 && nB_ > 0) for (int i = 0; i < nB_; i++) if (std::strcmp(bk_[i].key, key) == 0) {   // R4b: Morph toward State B
            const BK& e = bk_[i]; const double w = morphW_;
            b = e.log && b > 0 ? b * std::pow(e.v / b, w) : b + (e.v - b) * w;
            if (w >= 1) b = e.v;
            break;
        }
        if (nMt_ == 0) return b;
        double off = 0; int at = -1;
        for (int i = 0; i < nMt_; i++) if (std::strcmp(mt_[i].key, key) == 0) { off += mtOff_[i]; at = i; }
        if (at < 0) return b;
        const MT& m = mt_[at];
        return m.log ? as3::clampd(b * std::exp2(off), m.lo, m.hi) : as3::clampd(b + off, m.lo, m.hi);
    }
    double q(const std::string& key) const { return q(key.c_str()); }
    void targets() {
        {   // R4b: how far toward State B: the newest Warp note's progress, otherwise Morph (a Wave may move Morph)
            morphW_ = 0;
            const double mk = as3::clampd(q("morph") / 100, 0, 1);
            morphW_ = warpOn_ ? warpW_ : mk;
        }
        k_.cenv = q("cenv"); k_.drift = q("drift") / 100; k_.stab = as3::clampd(q("stab") / 100, 0, 1); k_.fiss = q("fiss");
        k_.half = as3::clampd(q("half") / 100, 0.02, 1); k_.fus = as3::clampd(q("fus") / 100, 0, 1); k_.ipos = as3::clampd(q("ipos") / 100, 0, 1);
        k_.subOct = std::exp2((double)std::lround(p("suboct"))); k_.subiso = p("subiso"); k_.ctime = q("ctime"); k_.ar = q("ar");
        k_.seed = (uint32_t)std::lround(p("seed"));
        k_.penv = q("penv"); k_.ptime = q("ptime"); k_.accent = as3::clampd(q("accent") / 100, 0, 1);   // R4e
        k_.tloop = (uint32_t)as3::clampd((double)std::lround(p("tloop")), 1, 32); k_.retrig[0] = p("w1retrig") >= 0.5; k_.retrig[1] = p("w2retrig") >= 0.5;
        if (smp_.ready()) {   // R4d: Start or Size moved: ask the builder for the new slice (two numbers and a counter)
            const double st = q("sstart"), sz = q("ssize");
            if (st != reqSt_ || sz != reqSz_) { reqSt_ = st; reqSz_ = sz; smp_.wSt.store((float)st); smp_.wSz.store((float)sz); smp_.want.fetch_add(1); }
        }
        // Bend
        k_.mass = as3::clampd(q("a1amt") / 100, 0, 1); k_.lens = as3::clampd(q("lens") / 100, 0, 1); k_.folds = as3::clampd(q("folds"), 0, 8);
        warpKey_ = k_.mass > 0 || k_.folds > 0;
        // Lattice: the ratios of this Shape (a log slide between two neighbours), Ring, Strike's feed time (new numbers only
        // when one of them moved: a Wave on another control does not make every crystal recompute)
        {
            const double lsh = q("lshape"), lsz = q("lsize"), lfx = p("lfix"), lrg = q("lring"), lst = q("a2amt");
            if (lsh != latSig_[0] || lsz != latSig_[1] || lfx != latSig_[2] || lrg != latSig_[3] || lst != latSig_[4] || sr_ != latSig_[5]) {
                latSig_[0] = lsh; latSig_[1] = lsz; latSig_[2] = lfx; latSig_[3] = lrg; latSig_[4] = lst; latSig_[5] = sr_;
                const double sh = as3::clampd(lsh / 100, 0, 1) * 3; const int si = std::min(2, (int)sh); const double t = sh - si;
                for (int k = 0; k < 12; k++) {
                    const double r = std::exp((1 - t) * std::log(as3::kLat[si][k]) + t * std::log(as3::kLat[si + 1][k]));
                    k_.lr[k] = r; k_.lrT[k] = std::pow(r, -0.8); k_.lrG[k] = 1 / std::sqrt(r);
                }
                k_.lsize = as3::clampd(lsz, 0.25, 8); k_.lfix = lfx >= 0.5; k_.lring = as3::clampd(lrg, 10, 8000) * 0.001;
                const double st = as3::clampd(lst / 100, 0, 1);
                k_.endless = st >= 0.98; k_.tau = 0.002 * std::pow(1000.0, st); k_.invN = k_.endless ? 0 : 1 / (k_.tau * sr_);
                gen_++;
            }
        }
        k_.bsweep = q("bsweep"); k_.btime = std::max(0.005, q("btime") * 0.001);
        sTune_.t = q("tune") + q("fine") / 100;
        sCharge_.t = q("charge"); sTrack_.t = q("ctrack") / 100; sE115_.t = q("e115") / 100;
        { const double sb = q("sub"); sSub_.t = sb <= -89.9 ? 0 : dsp::dbToGain(sb); }
        // Delta: all three by their levels; Omicron: only the selected one sounds (the others are not computed)
        const int sel = (int)as3::clampd((double)std::lround(p("asel")), 1, 3);
        as3::Sm* g[3] = {&sA1_, &sA2_, &sA3_}; const char* gk[3] = {"a1", "a2", "a3"};
        for (int a = 0; a < 3; a++) { const double lv = q(gk[a]); g[a]->t = (omicron_ && sel != a + 1) || lv <= -89.9 ? 0 : dsp::dbToGain(lv); }
        sFb_.t = as3::clampd(q("a3amt") / 100, 0, 0.99);
        sFocus_.t = as3::clampd(q("focus") / 100, 0, 1);
        k_.belly = p("belly") >= 0.5; k_.u = 1 - sFocus_.t;
        const char* ex[3] = {"e1x", "e2x", "e3x"}; const char* ey[3] = {"e1y", "e2y", "e3y"};
        for (int a = 0; a < 3; a++) { k_.ex[a] = as3::clampd(q(ex[a]) / 100, -1, 1); k_.ey[a] = as3::clampd(q(ey[a]) / 100, -1, 1); }
        emitTargets();
        sLevel_.t = 0.5 * dsp::dbToGain(q("level"));   // 6 dB of headroom: the DC blocker and the halfband lift an asymmetric emission's peak (the lab has none: its presets play 6.0 dB louder there)
        // R3: the Field, the Echo, the Abduction, the modes' numbers
        sSpace_.t = as3::clampd(q("space") / 100, 0, 1); sShim_.t = as3::clampd(q("shim") / 100, 0, 1);
        sEcho_.t = as3::clampd(q("echo") / 100, 0, 1); sEfb_.t = as3::clampd(q("efb") / 100, 0, 0.9);
        k_.abd = p("abd") >= 0.5; k_.abmw = p("abmw") >= 0.5; k_.abhold = p("abhold") >= 0.5;
        k_.abdep = q("abdep"); k_.abwob = as3::clampd(q("abwob") / 100, 0, 1); k_.abrate = q("abrate"); k_.absnap = q("absnap") * 0.001;
        k_.abtime = abSync_ ? std::max(0.005, abBeats_ * 60.0 / bpm_) : q("abtime") * 0.001;
        k_.len = q("len") * 0.001; k_.ticks = q("ticks"); k_.ad = q("ad"); k_.aa = q("aa");
        // R4: Transmission (the formants glide with time constant Tongue / 3)
        sTalk_.t = as3::clampd(q("talk") / 100, 0, 1);
        k_.kT = 1 - std::exp(-3.0 / (as3::clampd(q("tongue"), 5, 500) * 0.001 * sr_));
        k_.lang = as3::clampd(q("lang") / 100, 0, 1); k_.throat = as3::clampd(q("throat"), -12, 12);
        k_.tseed = (uint32_t)std::lround(p("tseed")); k_.rand = p("rand") >= 0.5;
    }
    // the emitters' targets (dsp doc 2.6 and 3.5): tilt, pan with the Focus fan, the Field send; the Abduction draws them
    // to the top (Up) or the bottom (Down) of the plate and to the centre line
    void emitTargets() {
        const double u = k_.u, c = abC_, fan[3] = {0, -0.7 * u, 0.7 * u};
        for (int a = 0; a < 3; a++) {
            const double x = k_.ex[a] * (1 - c), y = k_.ey[a] + (abSg_ - k_.ey[a]) * c;
            sTy_[a].t = as3::clampd(y, -1, 1);
            sPan_[a].t = k_.belly ? 0 : as3::clampd(x + fan[a], -1, 1);
            sSend_[a].t = 0.3 + 0.7 * std::min(1.0, x * x + y * y);
        }
    }
    bool legatoMode() const { return mode_ == as3::Hover || mode_ == as3::Talk; }
    // the targets of Wave 1, Wave 2 and env 2: a comma list of ids (control side)
    void parseTargets(int src, const std::string& v) {
        MT tmp[9]; int n = 0;
        for (int i = 0; i < nMt_; i++) if (mt_[i].src != src) tmp[n++] = mt_[i];
        size_t a = 0; int added = 0;
        while (a <= v.size() && added < 3) {
            size_t b = v.find(',', a); if (b == std::string::npos) b = v.size();
            std::string k = v.substr(a, b - a);
            while (!k.empty() && k.front() == ' ') k.erase(k.begin());
            while (!k.empty() && k.back() == ' ') k.pop_back();
            static const char* const no[] = {"shot", "voices", "mono", "plock", "belly", "lfix", "subiso", "abhold", "abmw", "rand", "abd", "seed", "tseed", "suboct", "asel", "tloop", "w1retrig", "w2retrig"};
            bool skip = k.empty() || k.size() >= sizeof(MT::key);
            for (const char* s : no) if (k == s) skip = true;
            if (!skip) for (const ParamInfo& pi : params()) if (pi.key == k && n < 9) {
                static const char* const lg[] = {"charge", "lsize", "ctime", "lring", "btime", "len", "abtime", "tongue", "w1rate", "w2rate", "abrate", "ptime"};
                MT m; std::strncpy(m.key, k.c_str(), sizeof m.key - 1); m.key[sizeof m.key - 1] = 0; m.src = src; m.lo = pi.min; m.hi = pi.max; m.log = false;
                for (const char* s : lg) if (k == s && pi.min > 0) m.log = true;
                tmp[n++] = m; added++; break;
            }
            a = b + 1;
        }
        for (int i = 0; i < n; i++) { mt_[i] = tmp[i]; mtOff_[i] = 0; }
        nMt_ = n;
        targets();
    }
    // the Waves (dsp doc 3.8) and env 2, every 32 samples: t is the song's frame (playing) or the clock since the note
    // that woke the instrument
    double waveAt(int w, double t, bool song) const {
        double ph;
        const double sec = t / sr_ + (song ? beat0_ * 60.0 / bpm_ : 0);
        if (wSync_[w]) ph = sec * bpm_ / 60.0 / std::max(1e-3, wBeats_[w]);
        else ph = sec * as3::clampd(q(w ? "w2rate" : "w1rate"), 0.02, 40);
        if (ph < 0) ph = 0;
        const double fl = std::floor(ph), x = ph - fl;
        switch (wShape_[w]) {
            case 1: return x < 0.25 ? 4 * x : x < 0.75 ? 2 - 4 * x : 4 * x - 4;
            case 2: return 1 - 2 * x;
            case 3: return x < 0.5 ? 1 : -1;
            case 4: {   // Flight: a seeded place at every whole phase, joined by half cosines
                const uint32_t j = (uint32_t)fl; double a[4], b[4];
                as3::pattern(k_.seed, 201u + (uint32_t)w, 100000u + j, a); as3::pattern(k_.seed, 201u + (uint32_t)w, 100001u + j, b);
                const double s = 0.5 - 0.5 * std::cos(as3::kPi * x);
                return (2 * a[0] - 1) * (1 - s) + (2 * b[0] - 1) * s;
            }
            default: return std::sin(as3::kTau * x);
        }
    }
    void updateMods(double t, bool song) {
        modWas_ = nMt_ > 0;
        if (nMt_ == 0) { targets(); return; }   // the last targets went: back to the plain values
        double val[3] = {0, 0, 0}, amt[3] = {p("w1amt") / 100, p("w2amt") / 100, p("mamt") / 100};
        bool need[3] = {false, false, false};
        for (int i = 0; i < nMt_; i++) need[mt_[i].src] = true;
        for (int w = 0; w < 2; w++) if (need[w] && amt[w] != 0) val[w] = k_.retrig[w] ? waveAt(w, (double)(mclk_ - rtAt_), false) : waveAt(w, t, song);   // R4e: Restart counts from the last new note
        if (need[2]) { const V* nv = nullptr; for (const V& v : v_) if (v.on && !v.fade && (!nv || v.born > nv->born)) nv = &v; val[2] = nv ? nv->env2.v : 0; }
        for (int i = 0; i < nMt_; i++) {
            const MT& m = mt_[i]; const double x = amt[m.src] * val[m.src];
            mtOff_[i] = m.log ? x * 0.5 * std::log2(m.hi / m.lo) : x * 0.5 * (m.hi - m.lo);
        }
        targets();
    }
    // the Abduction (dsp doc 3.5), one sample: the pull c, the wobble w and its phase; pitch and Charge offsets in octaves
    void abTick() {
        double c = abC_, w = abW_;
        if (k_.abmw) {   // the mod wheel is the pull itself (Time is not used)
            const double pr = abWheel_; c = pr * pr; w = k_.abwob * pr * std::sqrt(pr);
            abAct_ = abStuck_ = false; abRel_ = 0; abPrev_ = false;
            if (c > 0 || w > 0) abPh_ += as3::kTau * k_.abrate * (1 + pr) / sr_;
        } else {
            const bool on = k_.abd;
            if (on && !abPrev_) {
                if (abStuck_) { abStuck_ = false; abAct_ = false; abRel_ = 1; abRelC_ = c; abRelW_ = w; abRelN_ = std::max(1L, (long)(k_.absnap * sr_)); abRelI_ = 0; abIgnore_ = true; }
                else { abAct_ = true; abRel_ = 0; abT_ = 0; abPh_ = 0; abIgnore_ = false; }
            } else if (!on && abPrev_) {
                if (abIgnore_) abIgnore_ = false;
                else if (abAct_) {
                    abAct_ = false; abRelC_ = c; abRelW_ = w; abRelN_ = std::max(1L, (long)(k_.absnap * sr_)); abRelI_ = 0;
                    if (k_.abhold) { abStuck_ = true; abRel_ = 2; } else abRel_ = 1;
                }
            }
            abPrev_ = on;
            double pr = 0;
            if (abAct_) {
                pr = std::min(1.0, (double)(++abT_) / std::max(1.0, k_.abtime * sr_));
                c = pr * pr; w = k_.abwob * pr * std::sqrt(pr);
            } else if (abRel_) {
                const double k = std::max(0.0, 1 - (double)(++abRelI_) / abRelN_);
                w = abRelW_ * k; c = abRel_ == 2 ? abRelC_ : abRelC_ * k;
                if (abRel_ == 1 && k == 0) { abRel_ = 0; c = w = 0; }
                pr = std::sqrt(std::max(0.0, c));
            }
            if (c > 0 || w > 0) abPh_ += as3::kTau * k_.abrate * (1 + pr) / sr_;
        }
        if (c == 0 && w == 0) abPh_ = 0;
        abC_ = c; abW_ = w;
        abP_ = abSg_ * k_.abdep * c + (w > 0 ? 0.25 * w * std::sin(abPh_) : 0);
        abQ_ = abSg_ * 0.5 * k_.abdep * c + (w > 0 ? w * std::sin(abPh_ - 0.5 * as3::kPi) : 0);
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
        fieldOn_ = echoOn_ = false;   // cleared when they start again
        for (int a = 0; a < 4; a++) { dcut_[a] = dcut1_[a] = 0; } dcutOn_ = false;
    }
    // task PXH: the key let go of a Pulse note: its window now ends Release later (never later than Length), with the window's own
    // cosine fade over that time, so the crystal and the comb are cut with it as at Length
    void gateOff(V& v) {
        if (v.rel || v.tail) return;
        v.rel = true;
        const long left = v.lenN - v.nOut;
        if (left <= v.dnN) return;   // already fading out at Length
        const long relN = std::max(v.dnN, (long)std::lround(std::max(0.002, k_.ar) * sr_));
        if (relN >= left) return;    // Length comes first
        v.lenN = v.nOut + relN; v.dnN = relN;
    }
    void release(V& v) {
        if (v.rel) return;
        v.rel = true;
        v.env.release(std::max(1L, (long)std::lround(std::max(0.002, k_.ar) * sr_)));
        v.env2.release(std::max(1L, (long)std::lround(std::max(0.002, p("mr")) * sr_)));
    }
    double dRead(int i, double d) const {
        d = as3::clampd(d, 0, dSize_ - 4); const int di = (int)d; const double fr = d - di;
        const double a = dl_[i][(dw_ - di) & (dSize_ - 1)], b = dl_[i][(dw_ - di - 1) & (dSize_ - 1)];
        return a + fr * (b - a);
    }

    void start(V& v, int pitch, double vel, long lenFrames) {
        const int kind = mode_;
        const bool pulse = kind == as3::Pulse, tick = kind == as3::Tick, beam = kind == as3::Beam, warp = kind == as3::Warp;
        const bool lock = pulse || tick || p("plock") >= 0.5;   // Tick: Phase lock forced on (dsp doc 2.7)
        v.on = true; v.held = true; v.rel = false; v.tail = false; v.fade = 0; v.fadeN = 1; v.tailN = 0; v.tailMax = 0;
        for (int a = 0; a < 4; a++) v.lo[a] = v.lo1[a] = 0;   // a steal before its first sample hands on nothing
        v.key = pitch; v.born = ++age_; v.vel = as3::clampd(vel, 0, 1);
        v.kind = kind; v.pulse = pulse; v.flush = 0; v.cMul = 1; v.wpPh = 0;
        // R4e (dsp doc 4.7): Pitch snap (the pitch starts penv octaves away, e^(-3 t / Snap time)); Accent (g = Accent (2 v - 1):
        // the Charge sweep x (1 + g), Element 115 + 0.30 g)
        v.pE = k_.penv != 0 ? 1 : 0; v.pEMul = std::exp(-3.0 / (std::max(2.0, k_.ptime) * 0.001 * sr_));
        accentOf(v);
        const bool shotOn = p("shot") >= 0.5;
        v.win = pulse || beam || (warp && shotOn);
        v.shot = !pulse && (shotOn || tick || beam);   // Tick and Beam are one-shots: a note off does not end them
        v.drift = kind == as3::Hover;
        v.tgt = v.semi = pitch;
        const double g = p("glide");
        v.cGl = g > 0 ? 1 - std::exp(-1.0 / (g / 3 * 0.001 * sr_)) : 1;   // dsp doc 1.9: a one pole on the pitch, time constant Glide / 3
        v.ii = 0;
        v.sw = kind == as3::Talk ? 0 : 1;   // mode Talk: no Charge sweep (dsp doc 3.4)
        v.swMul = std::exp(-3.0 / (std::max(5.0, k_.ctime) * 0.001 * 2 * sr_));
        // Beam (dsp doc 2.8, 4.1): the pitch starts Sweep octaves away and lands on the note in Time; the fade's d
        v.bE = beam ? 1 : 0; v.bEMul = std::exp(-3.0 / (k_.btime * sr_)); v.bD = as3::clampd(0.4 / std::max(1e-3, k_.ad), 0.05, 4);
        const double f0 = freqOf(v, std::exp2((beam ? k_.bsweep : 0) + k_.penv * v.pE), sTune_.v);
        v.fPrev = f0;
        v.nOut = 0;
        if (pulse || warp) {
            const double sec = lsync_ ? lnoteBeats_ * 60.0 / bpm_ : k_.len;
            v.lenN = std::max(2L, (long)std::lround(as3::clampd(sec, 0.005, warp ? 60 : 8) * sr_));
        } else if (beam) v.lenN = std::max(2L, (long)std::lround(k_.btime * sr_));
        if (pulse) {
            v.upN = std::max(1L, (long)std::lround(0.0005 * sr_)); v.dnN = std::max(1L, (long)std::lround(0.004 * sr_));
            if (v.upN + v.dnN > v.lenN) { v.upN = v.lenN / 4 + 1; v.dnN = v.lenN - v.upN; }
        } else if (beam || warp) {
            v.upN = std::max(1L, (long)std::lround(0.0005 * sr_)); v.dnN = std::max(1L, (long)std::lround(0.003 * sr_));
            if (v.upN + v.dnN > v.lenN) { v.upN = v.lenN / 4 + 1; v.dnN = v.lenN - v.upN; }
            v.attN = std::max(1L, std::min(v.lenN, (long)std::lround(k_.aa * sr_)));   // Warp: (t / Attack)^2, Attack held to Length
            if (warp && !v.win) v.env.start(1, 0, 1, 1);   // held: level 1 until the release (the squared attack on top)
        } else if (!tick) {
            v.env.start((long)std::lround(std::max(0.0005, p("aa")) * sr_), (long)std::lround(p("ah") * sr_),
                        std::max(1L, (long)std::lround(std::max(0.001, p("ad")) * sr_)), p("as") / 100);
        }
        v.env2.start(std::max(1L, (long)std::lround(std::max(0.0005, p("ma")) * sr_)), (long)std::lround(p("mh") * sr_),
                     std::max(1L, (long)std::lround(std::max(0.001, p("md")) * sr_)), p("ms") / 100);
        v.drKey = pitch; v.drJ = 0; v.drPh = 0; v.drA = drTarget(v, 0); v.drB = drTarget(v, 1);
        talkNote(v, lenFrames, false);   // R4: before the readers start (they read the mouth at each cycle)
        // the readers: every state at zero (Phase lock); with Phase lock off the phase keeps running with the instrument's clock.
        // Lattice's and Beam's readers use Bend's numbers while they are the same (one reader for a plain patch)
        v.src[0] = 0;
        v.src[1] = (rL_ == 1 && !warpKey_) ? 0 : 1;
        v.src[2] = (rB_ == 1 && !warpKey_) ? 0 : (v.src[1] == 1 && rB_ == rL_) ? 1 : 2;
        const double ratio[3] = {1, rL_, rB_};
        const uint32_t lim = tick ? (uint32_t)std::lround(as3::clampd(k_.ticks, 1, 32)) : 0;
        for (int i = 0; i < 3; i++) {
            Rd& r = v.rd[i]; r.clear(); r.lim = lim;
            if (v.src[i] != i) continue;
            const double f = std::min(f0 * ratio[i], 0.45 * sr_);
            r.tpos = lock ? 0 : -std::fmod((double)frame_ * f / sr_, 1.0) * 2 * sr_ / f;
            startCycle(v, r, f, sCharge_.v, sTrack_.v, 0, v.sw, i == 0);
        }
        v.sp = lock ? 0 : std::fmod((double)frame_ * f0 * k_.subOct / sr_, 1.0);
        // the crystal and the comb start empty
        v.lat.clear(); v.lat.fe = 1; v.lat.feMul = k_.endless ? 1 : std::exp(-1 / (k_.tau * sr_)); v.lat.gen = -1; v.lat.cnt = 0;
        if (v.bm.dirty) { std::memset(v.bm.buf, 0, sizeof(float) * bSize_); v.bm.dirty = false; }
        // the comb's own sweep (every mode but Beam: in Beam the note's pitch is the sweep and the comb follows it)
        v.bm.w = 0; v.bm.bsw = beam ? 0 : 1; v.bm.bswMul = std::exp(-3 / (k_.btime * sr_)); v.bm.lfOn = false;
    }
    // R4: which syllable a note (or a step) speaks, and how long it is
    void talkNote(V& v, long lenFrames, bool keep) {
        if (v.kind != as3::Talk && sTalk_.t <= 0 && sTalk_.v <= 0) { if (!keep) v.tk.on = false; return; }
        as3::Syl s; uint32_t key = 0; long Ls;
        const bool rnd = k_.rand || nSyl_ == 0;
        if (stepNote_) {   // every note-on takes the next syllable ('.', ',' and '-' are skipped here)
            if (rnd) { as3::randomSyl(k_.tseed, sylCtr_ % k_.tloop, s); key = sylCtr_++ % k_.tloop; }
            else {
                s.rest = true;
                for (int i = 0; i < nSyl_; i++) { const int ix = (int)(sylCtr_++ % (uint32_t)nSyl_); if (!syl_[ix].rest) { s = syl_[ix]; key = (uint32_t)ix; break; } }
            }
            Ls = v.win ? v.lenN : lenFrames > 0 ? lenFrames : (long)std::lround(0.35 * sr_);
        } else {
            const double stB = std::max(1e-3, tstepBeats_);
            const long idx = std::max(0L, (long)std::floor(curBeat_ / stB));
            if (rnd) as3::randomSyl(k_.tseed, (uint32_t)idx % k_.tloop, s); else s = syl_[idx % nSyl_];
            key = (uint32_t)idx;
            Ls = std::max((long)std::lround(0.02 * sr_), (long)std::lround(((idx + 1) * stB - curBeat_) * 60.0 / bpm_ * sr_));
        }
        talkStart(v, s, Ls, key, keep);
    }
    // the mouth's path through one syllable (dsp doc 3.3): segments (where the formants glide to, their levels) and sparks
    void talkStart(V& v, const as3::Syl& s, long Ls, uint32_t key, bool keep) {
        as3::Tk& t = v.tk;
        const bool was = t.on;
        sylSpoken_++;
        t.on = true; t.t = 0; t.nSeg = t.iSeg = 0; t.nSp = 0;
        if (!keep || !was) {
            t.has = false; for (double& g : t.g) g = 0;
            if (lastHas_ && frame_ - lastEnd_ <= (long)std::lround(0.03 * sr_)) { for (int k = 0; k < 3; k++) t.lf[k] = lastLf_[k]; t.has = true; }
        }
        const double L = k_.lang, th = k_.throat, ka = std::exp2(th / 12), al = std::sin(0.5 * as3::kPi * L), hu = std::cos(0.5 * as3::kPi * L);
        t.W = 1 - 0.5 * L;
        static const double VG[3] = {1, 0.5, 0.3}, Z[3] = {0, 0, 0}, VP[3] = {0.25, 0, 0}, VB[3] = {0.3, 0.15, 0.1}, VF[3] = {0.35, 0.12, 0.05};
        auto S = [&](double sec) { return (long)std::lround(sec * sr_); };
        auto seg = [&](double a, const double* F, const double* G, const double* J, bool hold) {
            if (t.nSeg >= 30) return;
            as3::Seg& g = t.seg[t.nSeg++]; g.a = S(a); g.jump = J != nullptr; g.hold = hold;
            for (int k = 0; k < 3; k++) { g.F[k] = F[k]; g.G[k] = G[k]; g.J[k] = J ? J[k] : 0; }
        };
        if (s.rest || s.nvo == 0) { seg(0, t.v1, Z, nullptr, true); talkTick(v, false, false); return; }
        double v1[3], v2[3];
        as3::formants(as3::vowF(s.vo[0]), L, th, v1); for (int k = 0; k < 3; k++) t.v1[k] = v1[k];
        if (s.nvo > 1) as3::formants(as3::vowF(s.vo[1]), L, th, v2);
        auto dur = [](char c) {
            if (const as3::Plo* p = as3::ploOf(c)) return (p->closeMs + 10) * 0.001;
            if (const as3::Fri* f = as3::friOf(c)) return f->ms * 0.001;
            if (const as3::Son* n = as3::sonOf(c)) return n->ms * 0.001;
            return 0.05;
        };
        double sOn = 0, sCo = 0; for (int i = 0; i < s.non; i++) sOn += dur(s.on[i]); for (int i = 0; i < s.nco; i++) sCo += dur(s.co[i]);
        const double Lsec = Ls / sr_, kOn = std::min(1.0, 0.40 * Lsec / std::max(sOn, 1e-9)), kCo = std::min(1.0, 0.35 * Lsec / std::max(sCo, 1e-9));
        auto vowel = [&](double a, double b) { seg(a, v1, VG, nullptr, false); if (s.nvo > 1) seg(a + 0.5 * (b - a), v2, VG, nullptr, false); };
        auto bpf = [&](as3::Spk& k, double f, double Q) {
            const double w = as3::kTau * std::min(f, 0.45 * sr_) / sr_, a = std::sin(w) / (2 * Q), a0 = 1 + a;
            k.b0 = a / a0; k.b2 = -a / a0; k.a1 = -2 * std::cos(w) / a0; k.a2 = (1 - a) / a0;
        };
        double tt = 0;
        const int nc = s.non + s.nco;
        for (int j = 0; j < nc; j++) {
            const bool coda = j >= s.non; const char c = coda ? s.co[j - s.non] : s.on[j];
            if (j == s.non) { const double te = Lsec - sCo * kCo; vowel(tt, te); tt = te; }
            const double d = dur(c) * (coda ? kCo : kOn);
            as3::Spk* k = t.nSp < 16 ? &t.sp[t.nSp] : nullptr;
            if (k) { *k = as3::Spk(); k->sr = sr_; k->rng = as3::mix(k_.tseed * 0x9E3779B1u + key * 0x85EBCA6Bu + (uint32_t)j * 0xC2B2AE35u + 12345u) | 1u; }
            if (const as3::Plo* P = as3::ploOf(c)) {
                double loc[3]; as3::formants(P->F, L, th, loc);
                const double bm = 0.010 * (coda ? kCo : kOn);
                seg(tt, loc, P->voiced ? VP : Z, loc, false);
                seg(tt + d - bm, loc, P->voiced ? VB : Z, nullptr, false);
                if (k) {   // the burst: band-passed noise dying in 10 ms (human), one tick (alien)
                    k->fric = false; k->at = S(tt + d - bm); k->n = S(0.014); k->nE = 0.010 * sr_;
                    k->hl = hu * 0.4 * P->gain; k->al = al * 0.7; bpf(*k, P->band * ka, 1.5);
                    k->tf = std::min(P->tickHz * ka, 0.2 * sr_); k->m = (long)(sr_ / k->tf) + 1; t.nSp++;
                }
            } else if (const as3::Fri* Fq = as3::friOf(c)) {
                seg(tt, v1, Fq->voiced ? VF : Z, nullptr, true);
                if (k) {   // the hiss (human), a small beam chirp (alien)
                    k->fric = true; k->at = S(tt); k->n = std::max(8L, S(d));
                    k->hl = hu * Fq->lv * (Fq->q > 2 ? 2.5 : Fq->q > 0.9 ? 1.6 : 1.0); bpf(*k, Fq->f0 * ka, Fq->q);
                    const double cd = std::min(d, Fq->cms * 0.001);
                    k->cd = std::max(1e-4, cd); k->m = std::max(8L, S(cd)); k->ca = Fq->ca * ka; k->cr = Fq->cb / Fq->ca; k->al = al * Fq->lv * 6.2; t.nSp++;
                }
            } else if (const as3::Son* N = as3::sonOf(c)) {
                double sf[3]; as3::formants(N->F, L, th, sf);
                seg(tt, sf, N->G, nullptr, false);
            }
            tt += d;
        }
        if (s.nco == 0) vowel(tt, Lsec);
        talkTick(v, false, false);   // the mouth's place at the note start (no time passes)
    }
    // one output sample of the mouth: the segments that start now, the glide in log frequency, the levels, the sparks
    void talkTick(V& v, bool sparks, bool advance = true) {
        as3::Tk& t = v.tk;
        while (t.iSeg < t.nSeg && t.seg[t.iSeg].a <= t.t) {
            const as3::Seg& g = t.seg[t.iSeg++];
            if (g.jump) { for (int k = 0; k < 3; k++) t.lf[k] = std::log(g.J[k]); t.has = true; }
            for (int k = 0; k < 3; k++) { t.tl[k] = g.hold && t.has ? t.lf[k] : std::log(g.F[k]); t.gt[k] = g.G[k]; }
            if (!t.has) { for (int k = 0; k < 3; k++) t.lf[k] = t.tl[k]; t.has = true; }
        }
        if (advance) {
            for (int k = 0; k < 3; k++) {
                if (t.lf[k] != t.tl[k]) { t.lf[k] += (t.tl[k] - t.lf[k]) * k_.kT; if (std::fabs(t.lf[k] - t.tl[k]) < 1e-9) t.lf[k] = t.tl[k]; }
                if (t.g[k] != t.gt[k]) { t.g[k] += (t.gt[k] - t.g[k]) * kG_; if (std::fabs(t.g[k] - t.gt[k]) < 1e-9) t.g[k] = t.gt[k]; }
            }
        }
        for (int k = 0; k < 3; k++) { v.tF[k] = std::exp(t.lf[k]); v.tG[k] = t.g[k]; }
        v.tSp = 0;
        if (sparks) for (int i = 0; i < t.nSp; i++) v.tSp += t.sp[i].tick(t.t);
        if (advance) { t.t++; for (int k = 0; k < 3; k++) lastLf_[k] = t.lf[k]; lastEnd_ = frame_; lastHas_ = true; }
    }
    double drTarget(const V& v, uint32_t j) const { double u[4]; as3::pattern(k_.seed, (uint32_t)v.drKey, 100000u + j, u); return 2 * u[0] - 1; }

    void accentOf(V& v) const {   // R4e: velocity 0.5 changes nothing
        const double g = k_.accent * (2 * v.vel - 1); v.accS = 1 + g; v.accE = 0.30 * g;
    }
    double freqOf(const V& v, double pm, double tune) const {
        return as3::clampd(dsp::mtof(v.semi + tune) * pm, 1.0, 0.45 * sr_);
    }
    // dsp doc 1.3a: Charge now (without the cycle's own pattern factor), clamped later
    double chargeNow(const V& v, double f0, double chg, double ktr, double sw) const {
        double c = chg * std::exp2(k_.cenv * v.accS * sw) * v.cMul;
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
        r.hist = ((r.hist << 1) | (r.fired ? 1u : 0u)) & 0xFFFFu;   // R4: the display's 'which fired' (the last 16 cycles)
        r.k = (int)as3::clampd((double)std::lround(k_.fiss), 1, 8);
        const double e = as3::clampd(sE115_.v + v.accE, 0, 1.5), crit = as3::clampd((e - 1) / 0.5, 0, 1);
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
        if (v.tk.on) {   // R4 (dsp doc 3.2): per formant, Half-life from its width (0.2206 x pitch / (W x B)), its own mip level
            static const double Bw[3] = {80, 100, 140};
            const double cl = std::max(1.0, 0.18 * sr_ / f0);
            for (int k = 0; k < 3; k++) {
                r.thalf[k] = as3::clampd(0.2206 * f0 / (v.tk.W * Bw[k]), 0.02, 1) * (1 + 3 * crit * lev);
                r.tdecMul[k] = std::exp2(-1.0 / (r.T * r.thalf[k]));
                const double ck = as3::clampd(v.tF[k] / f0 * r.cmul, 0.25, cl);
                const int mk = (int)std::floor(std::log2(0.5 * sr_ / (ck * f0 * speed * (1 + 1.5 * r.folds))));
                const int lk = (int)as3::clampd(8 - mk, 0, wtt::NL - 1);
                r.tfa[k] = tab_->at(fi, lk) + 1; r.tfb[k] = tab_->at(fi + 1, lk) + 1;
            }
        }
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
                   double lev, double sw, bool bend, const TkF* tk) {
        double phi = (iiNow - r.tpos) / r.T;
        if (r.done) return 0;
        if (phi >= 1) {   // the next cycle starts at its exact (fractional) place, with the pitch read there (dsp doc 2.1)
            endCycle(r);
            if (r.lim && r.n >= r.lim) { r.done = true; return 0; }   // Tick: exactly Emissions cycles, then silence
            r.tpos += r.T;
            const double x = (r.tpos - iiBase) * 0.5;   // in output samples from this one (-1..0: since the last one)
            const double fc = x >= 0 ? f : fp + (f - fp) * (1 + std::max(-1.0, x));
            startCycle(v, r, fc, chg, ktr, lev, sw, bend);
            phi = (iiNow - r.tpos) / r.T;
            if (phi >= 1 || phi < 0) { r.tpos = iiNow; phi = 0; }   // (cannot happen: a cycle is longer than a sample)
        }
        const double c = as3::clampd(cb * r.cmul, 0.25, cMaxF);
        const double pw = r.warp ? r.wa * phi + r.wb * r.wwd * (std::atan((phi - r.wx0) / r.wwd) + r.wat0) : phi;
        double y = 0, yT = 0;
        const double phe = pw - r.jit;
        const bool talk = tk && r.tfa[0];
        if (r.fired && phe >= 0) {
            const int k = r.k;
            int j = (int)(phe * k); if (j > k - 1) j = k - 1;
            const double phl = phe - (double)j / k;
            double ck[3] = {0, 0, 0};
            if (talk) for (int i = 0; i < 3; i++) ck[i] = as3::clampd(tk->cf[i] * r.cmul, 0.25, cMaxF);   // Charge_k = F_k / pitch
            if (j != r.slot) { r.slot = j; r.theta = c * phl; if (talk) for (int i = 0; i < 3; i++) r.tth[i] = ck[i] * phl; }
            else {
                const double inc = r.warp ? pw - r.pwPrev : 1 / r.T;
                r.theta += c * inc;
                if (talk) for (int i = 0; i < 3; i++) r.tth[i] += ck[i] * inc;
            }
            double th = r.theta, push = 0;
            if (r.FUS > 0) {   // dsp doc 1.4: the stored last emission pushes the read phase (the formants take the same push)
                const double q = pw * as3::kG; const int qi = std::min((int)q, as3::kG - 1);
                push = r.FUS * (r.yprev[qi] + (q - qi) * (r.yprev[qi + 1] - r.yprev[qi])); th += push;
            }
            if (r.warp) { r.dec = std::exp2(-phe / r.half); if (talk) for (int i = 0; i < 3; i++) r.tdec[i] = std::exp2(-phe / r.thalf[i]); }
            else if (!r.decOn) {
                r.dec = std::exp2(-phe / r.half); r.decOn = true;
                if (talk) for (int i = 0; i < 3; i++) r.tdec[i] = std::exp2(-phe / r.thalf[i]);
            } else { r.dec *= r.decMul; if (talk) for (int i = 0; i < 3; i++) r.tdec[i] *= r.tdecMul[i]; }
            double wc = r.amp;   // the fades every emission of this cycle shares
            if (pw > 1 - r.te) wc *= 0.5 + 0.5 * std::cos(as3::kPi * (pw - (1 - r.te)) / r.te);
            if (k > 1) { const double x = phl * k; if (x > 1 - r.ts) wc *= 0.5 + 0.5 * std::cos(as3::kPi * (x - (1 - r.ts)) / r.ts); }
            if (r.warp) {   // two more fades on the unwarped phase (dsp doc 2.2)
                if (phi < r.fr2) wc *= 0.5 - 0.5 * std::cos(as3::kPi * phi / r.fr2);
                if (phi > 1 - r.ff2) wc *= 0.5 + 0.5 * std::cos(as3::kPi * (phi - (1 - r.ff2)) / r.ff2);
            }
            auto rise = [&](double cc) { const double rw = std::max(std::min(0.25 / cc, 0.10 / k), 2 * f / 44100); return phl < rw ? 0.5 - 0.5 * std::cos(as3::kPi * phl / rw) : 1.0; };
            auto rd = [&](const float* fa, const float* fb, double x) {
                const double t = (x - std::floor(x)) * wtt::NP; int ti = (int)t; if (ti >= wtt::NP) ti = wtt::NP - 1;
                const double fr = t - ti, a = fa[ti] + fr * (fa[ti + 1] - fa[ti]), b = fb[ti] + fr * (fb[ti + 1] - fb[ti]);
                return a + r.fm * (b - a);
            };
            if (!(talk && tk->amt >= 1 && r.FUS <= 0)) y = wc * r.dec * rise(c) * rd(r.fa, r.fb, th);   // at Talk 100 % the patch's own emission is only needed by Fusion
            if (talk) for (int i = 0; i < 3; i++) if (tk->G[i] > 0) {
                double e = wc * r.tdec[i] * rise(ck[i]) * rd(r.tfa[i], r.tfb[i], r.tth[i] + push);
                if (r.folds > 0) { const double F = r.folds; e += std::min(F, 1.0) * (std::sin(0.5 * as3::kPi * (1 + F) * e) - e); }
                yT += tk->G[i] * e;
            }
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
        if (tk) y = (1 - tk->amt) * y + tk->amt * (0.6 * yT + tk->spark);   // dsp doc 3.1: the Talk amount, before Element 115
        return y;
    }
    // one output sample of a reader: two inner samples, Element 115, the halfband down, the DC blocker
    void rdRun(V& v, Rd& r, double ratio, double f0, double lev, double g, double gn, const Fr& F, bool bend, TkF* tk) {
        const double f = std::min(f0 * ratio, 0.45 * sr_), fp = std::min(v.fPrev * ratio, 0.45 * sr_);
        if (r.stale && r.lim) { r.stale = false; r.done = true; }   // Tick: a reader turned on late does not start a new tick
        if (r.stale) {   // it was not needed for a while: it starts a new cycle now (the emission starts at zero)
            r.clear(); r.tpos = (double)v.ii;
            startCycle(v, r, f, F.chg, F.ktr, lev, v.sw, bend);
        }
        if (tk && !r.tfa[0]) for (int k = 0; k < 3; k++) { r.tfa[k] = r.fa; r.tfb[k] = r.fb; r.thalf[k] = r.half; r.tdecMul[k] = r.decMul; }   // talking began mid-cycle
        const double cMaxF = std::max(1.0, 0.18 * sr_ / f);
        const double cb = chargeNow(v, f, F.chg, F.ktr, v.sw);   // Charge now, once a sample (the sweep moves little in half a sample)
        const double iiBase = (double)v.ii;
        double sw = v.sw;
        if (tk) for (int i = 0; i < 3; i++) tk->cf[i] = v.tF[i] / f;
        for (int s = 0; s < 2; s++) {
            const double y = rdInner(v, r, iiBase + s, iiBase, f, fp, cb, cMaxF, F.chg, F.ktr, lev, sw, bend, tk);
            sw *= v.swMul;
            r.hb.push(as3::tanhC(g * y) * gn);
        }
        const double x = r.hb.out(F.h);
        if (r.lim) { r.out = x; rdN_++; return; }   // Tick: no DC blocker (one cycle; the blocker would leave a 12 Hz tail)
        const double dc = x - r.dcx + dcR_ * r.dcy; r.dcx = x; r.dcy = dc;   // the DC blocker at 12 Hz
        r.out = dc;
        rdN_++;
    }
    // a reader that used another one's numbers goes its own way from here: it takes that reader's state
    void split(V& v, int i, int from) { v.rd[i] = v.rd[from]; v.rd[i].warp = false; v.rd[i].folds = 0; v.src[i] = i; }

    // the crystal's coefficients (dsp doc 2.3) for this base frequency
    void latCoefs(Lat& L, double base, double invN) {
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
        // the amp: a window of exactly lenN (Pulse, Beam, Warp with One-shot), Tick's flat level, the envelope, or the
        // ring-out (a = 0)
        double a, gate = 1;
        if (v.tail) a = 0;
        else if (v.win) {
            const long i = v.nOut;
            if (i >= v.lenN) {
                if (v.kind == as3::Beam && (F.g[1] > 0 || F.g[2] > 0)) { v.tail = true; v.tailN = 0; v.tailMax = 0; a = 0; }   // the zap's comb rings on
                else { v.on = false; return; }
            } else {
                const double dn = i >= v.lenN - v.dnN ? 0.5 - 0.5 * std::cos(as3::kPi * (v.lenN - i - 0.5) / v.dnN) : 1;
                const double up = i < v.upN ? 0.5 - 0.5 * std::cos(as3::kPi * (i + 0.5) / v.upN) : 1;
                if (v.kind == as3::Pulse) { a = up * dn; gate = dn; }
                else if (v.kind == as3::Beam) { a = up * std::pow(std::max(v.bE, 1e-30), v.bD) * dn; }   // e^(-3 d t / Time)
                else { const double x = (double)(i + 1) / v.attN; a = std::min(1.0, x * x) * dn; gate = dn; }   // Warp: (t / Attack)^2, cut with the crystal and the comb
            }
        } else if (v.kind == as3::Tick) a = 1;   // flat: velocity only (dsp doc 4.1)
        else {
            a = v.env.tick();
            if (v.env.st == Env::Done) {
                if (F.g[1] > 0 || F.g[2] > 0) { v.tail = true; v.tailN = 0; v.tailMax = 0; a = 0; }   // the crystal and the comb ring out
                else { v.on = false; return; }
            }
            if (v.kind == as3::Warp && !v.tail) { const double x = (double)(v.nOut + 1) / v.attN; if (x < 1) a *= x * x; }
            if (v.shot && !v.rel && v.env.st == Env::Sus) release(v);
        }
        v.env2.tick();
        v.nOut++;
        if (v.cGl < 1) { v.semi += (v.tgt - v.semi) * v.cGl; if (std::fabs(v.tgt - v.semi) < 1e-9) v.semi = v.tgt; } else v.semi = v.tgt;
        // the pitch's own paths (octaves): the Abduction, Beam's sweep, the Warp pull (dsp doc 2.8, 3.5, 3.6)
        double po = F.abP, co = F.abC;
        if (v.pE != 0) { po += k_.penv * v.pE; v.pE *= v.pEMul; if (v.pE < 1e-7) v.pE = 0; }   // R4e: Pitch snap (not restarted by legato)
        if (v.kind == as3::Beam) { po += k_.bsweep * v.bE; v.bE *= v.bEMul; }
        else if (v.kind == as3::Warp) {
            const double wv = std::min(1.0, (double)v.nOut / v.lenN), c = wv * wv, wb = k_.abwob * wv * std::sqrt(wv);
            v.wpPh += as3::kTau * k_.abrate * (1 + wv) / sr_;
            po += abSg_ * k_.abdep * c + 0.25 * wb * std::sin(v.wpPh);
            co += abSg_ * 0.5 * k_.abdep * c + wb * std::sin(v.wpPh - 0.5 * as3::kPi);
        }
        v.cMul = co != 0 ? std::exp2(co) : 1;
        double f0 = freqOf(v, po != 0 ? F.pm * std::exp2(po) : F.pm, F.tune);
        if (v.kind == as3::Beam) f0 = std::min(f0, 0.2 * sr_);
        const double lev = v.vel * a;
        v.lvl = lev;
        double xr[3] = {0, 0, 0};
        if (!v.tail) {
            // Element 115's drive (dsp doc 1.7): 24 e^2 dB, +6 crit x the note's level
            const double e = as3::clampd(F.e115 + v.accE, 0, 1.5), crit = as3::clampd((e - 1) / 0.5, 0, 1);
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
            // R4: the mouth moves (dsp doc 3.2, 3.3); mode Talk speaks at 100 %, the others at the Talk amount
            TkF tkf; TkF* tkp = nullptr;
            if (v.tk.on) {
                v.tAmt = v.kind == as3::Talk ? 1.0 : F.tamt;
                talkTick(v, v.tAmt > 0);
                if (v.tAmt > 0) { tkp = &tkf; tkf.amt = v.tAmt; tkf.spark = v.tSp; for (int i = 0; i < 3; i++) tkf.G[i] = v.tG[i]; }
            }
            for (int i = 0; i < 3; i++) {
                if (comp[i]) rdRun(v, v.rd[i], ratio[i], f0, lev, g, gn, F, i == 0, tkp);
                else if (v.src[i] == i) v.rd[i].stale = true;
            }
            for (int i = 0; i < 3; i++) xr[i] = v.rd[v.src[i]].out;
            v.ii += 2;
            v.sw *= v.swMul * v.swMul;
            if (v.kind == as3::Tick) {   // every reader has fired its Emissions: 48 more samples empty the halfband (exact zeros)
                bool all = true;
                for (int i = 0; i < 3; i++) if (v.src[i] == i && !v.rd[i].done && !v.rd[i].stale) all = false;
                if (all && ++v.flush > 48) {
                    if (F.g[1] > 0 || F.g[2] > 0) { v.tail = true; v.tailN = 0; v.tailMax = 0; }
                    else { v.on = false; return; }
                }
            }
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
                if (L.gen != gen_ || (--L.cnt <= 0 && std::fabs(base - L.base) > 1e-6 * L.base))   // Tick: fed for at most Emissions cycles (n_exc)
                    latCoefs(L, base, v.kind == as3::Tick ? std::max(k_.invN, f0 / (as3::clampd(k_.ticks, 1, 32) * sr_)) : k_.invN);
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
        for (int a = 0; a < 4; a++) v.lo1[a] = v.lo[a];
        v.lo[0] = oB * fd; v.lo[1] = oL * fd; v.lo[2] = oM * fd; v.lo[3] = sub * fd;   // kept for a steal
        o[0] += v.lo[0]; o[1] += v.lo[1]; o[2] += v.lo[2]; o[3] += v.lo[3];
        if (v.tail) {   // the ring-out ends under -80 dB (checked over 1024 samples), or after 12 s
            v.tailMax = std::max(v.tailMax, std::fabs(oL) + std::fabs(oM));
            if (++v.tailN % 1024 == 0) { if (v.tailMax < 1e-4) v.on = false; v.tailMax = 0; }
            if (v.tailN > (long)(12 * sr_) && !v.fade) v.fade = v.fadeN = std::max(1, (int)(.003 * sr_));
            if (F.g[1] <= 0 && F.g[2] <= 0) v.on = false;
        }
    }

    V v_[as3::kSlots];
    const wtt::Table* tab_ = nullptr;
    as3::SampleIso smp_; bool isoSmp_ = false; double reqSt_ = -1, reqSz_ = -1;   // R4d: the sample isotope
    int mode_ = as3::Pulse; bool lsync_ = false; double lnoteBeats_ = 0.25;
    bool omicron_ = false, odd_ = false, warpKey_ = false; int spread_ = 0; long gen_ = 0;
    as3::Sm sTune_, sCharge_, sTrack_, sE115_, sSub_, sA1_, sA2_, sA3_, sFb_, sFocus_, sLevel_, sTy_[3], sPan_[3];
    double dcR_ = 0.998, kLp_ = 0.1, cB_ = 0.01, rL_ = 1, rB_ = 1;
    double lp_[3] = {0, 0, 0}, tyC_[3] = {0, 0, 0}, tyL_[3] = {1, 1, 1}, tyH_[3] = {1, 1, 1}, pnC_[3] = {0, 0, 0}, pnL_[3] = {1, 1, 1}, pnR_[3] = {1, 1, 1};
    double hb0_ = 1, hb1_ = 0, hb2_ = 0, ha1_ = 0, ha2_ = 0, hx1_ = 0, hx2_ = 0, hy1_ = 0, hy2_ = 0;
    double hc_[5] = {1, 0, 0, 0, 0};   // the 150 Hz high pass's coefficients (the Field's and the Echo's inputs use them too)
    // R3: the Field, the Echo, the Abduction, the Waves and env 2's targets
    double dcut_[4] = {0, 0, 0, 0}, dcut1_[4] = {0, 0, 0, 0}, dcutK_ = 0.97; bool dcutOn_ = false;   // the steal fade (task API review)
    as3::Field field_; as3::Echo echo_; bool fieldOn_ = false, echoOn_ = false; double eBeats_ = 0.75;
    as3::Sm sSend_[3], sSpace_, sShim_, sEcho_, sEfb_;
    double abSg_ = 1, abBeats_ = 4; bool abSync_ = true;   // the contract's defaults: Up, Time synced to 1/1
    bool abPrev_ = false, abAct_ = false, abStuck_ = false, abIgnore_ = false; int abRel_ = 0; long abT_ = 0, abRelN_ = 1, abRelI_ = 0;
    double abC_ = 0, abW_ = 0, abPh_ = 0, abP_ = 0, abQ_ = 0, abCe_ = -1, abRelC_ = 0, abRelW_ = 0, abWheel_ = 0;
    struct MT { char key[12]; int src = 0; double lo = 0, hi = 1; bool log = false; };
    MT mt_[9]; int nMt_ = 0; double mtOff_[9] = {0}; bool modWas_ = false;
    bool wSync_[2] = {false, false}; double wBeats_[2] = {1, 1}; int wShape_[2] = {0, 0};
    long mclk_ = 0, rtAt_ = 0;   // R4e: a clock that never restarts; where the newest non-legato note began (the Waves' Restart)
    long wclk_ = 0, songF_ = 0, songPrev_ = -1; double beat0_ = 0; bool songNew_ = false, playing_ = false; uint32_t modCnt_ = 0;
    double latSig_[6] = {-1, -1, -1, -1, -1, -1};
    std::vector<float> beamBuf_; int bSize_ = 1;
    std::vector<double> dl_[2]; int dSize_ = 1, dw_ = 0;
    long frame_ = 0; uint32_t age_ = 0; long fired_ = 0, cycles_ = 0, rdN_ = 0;
    // R4: Transmission: the text's syllables (parsed on the control side), the counter of Step = Note, the step, the mouth
    // the last talking voice left (a new voice within 30 ms glides from it)
    static constexpr int kMaxSyl = 160;
    as3::Syl syl_[kMaxSyl]; int nSyl_ = 0; std::string text_; uint32_t sylCtr_ = 0;
    bool stepNote_ = true; double tstepBeats_ = 0.5, curBeat_ = 0, kG_ = 0.1; long stepIdx_ = -1; bool prevPlay_ = false;
    double lastLf_[3] = {0, 0, 0}; long lastEnd_ = -1000000; bool lastHas_ = false;
    as3::Sm sTalk_;
    // R4b: State B and how far toward it
    static constexpr int kB = 96;
    struct BK { char key[12]; double v; bool log; };
    BK bk_[kB]; int nB_ = 0; double morphW_ = 0, warpW_ = 0; bool warpOn_ = false;
    static constexpr int kRing = 4096;
    float drRing_[kRing] = {0}; int drW_ = 0; long drC_ = 0; double drAmp_[3] = {0, 0, 0}; float drV_[61] = {0}; uint32_t drSeq_ = 0; long sylSpoken_ = 0;
    int heldK_[kHeld]; int held_ = 0;
};

REGISTER_AL_INSTRUMENT("acen", ProximaCentauri);

// for the checks: the seeded pattern of dsp doc 1.5 and the reactor's cycle counters
void acenPattern(uint32_t seed, uint32_t key, uint32_t n, double u[4]) { as3::pattern(seed, key, n, u); }
long acenReaders(Instrument* I) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? a->readerSamples() : -1; }
double acenAb(Instrument* I, int what) { auto* a = dynamic_cast<ProximaCentauri*>(I); return !a ? 0 : what == 2 ? a->voicesOn() : what ? a->abPull() : a->abPitch(); }
double acenMod(Instrument* I, const std::string& key) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? a->modValue(key) : 0; }
void acenFieldLengths(double rate, int out[8]) { as3::Field::lengths(rate, out); }
std::string acenSpell(Instrument* I, int n) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? a->sylSpell(n) : std::string(); }
void acenFormants(Instrument* I, double o[3]) { auto* a = dynamic_cast<ProximaCentauri*>(I); if (a) a->formantsNow(o); }
bool acenSampleBuilt(Instrument* I) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a && a->sampleBuilt(); }
long acenCycles(Instrument* I, bool fired) { auto* a = dynamic_cast<ProximaCentauri*>(I); return a ? (fired ? a->cyclesFired() : a->cyclesAll()) : -1; }

}  // namespace inst
}  // namespace al
