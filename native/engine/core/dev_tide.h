// Tide ('tide'), 25 Dec 2026: the sound lies under moving water, and the height of the water opens and closes it. Built only in
// 421Thalamus. The water itself is core/water.h, shared with Tide Notes, the Tide modulator and the pictures.
//
// Three ways to use the surface (mode):
//   filter  8 to 32 narrow bands between two banks (lo, hi); each is as loud as the water is high at its place
//   pan     the same bands, each keeps its loudness and leans to the side the water pushes it to
//   boat    the whole sound above lo is one boat: its place on the water sets the left and the right volume
// Below lo and above hi is dry land: the sound passes as it came (land: how loud), so a bass keeps its weight.
//
// The water: Swell runs with the song (closed form of the song's beat: the same bar is the same water, also in an export). Stones
// are thrown in by the sound: in every 64-sample block the bands are watched, and the one that jumps the most, when it jumps enough,
// throws one in at its own place. So a hat ripples the right bank and a tom the left one.
// Bands in key (tune): evenly spread, or on the notes of the song's key, of the chord lane or of a MIDI track (kp and tl, worked out
// by model/scene.h as for Keystone), gliding to a new chord. ring: from bands that just touch to bands that sing on their note.
//
// A band is a second-order band pass run twice (12 dB per octave, both sides), in the trapezoid form, which stays calm while it is
// retuned. Neighbours are added with turned signs: where two of them meet they then add up instead of cancelling (flat within about
// 2 dB, up to 5 at the banks). Latency 0. Settings are read when a message arrived (pv) and glide 20 ms (the bands to a new place 45 ms); gains go in straight lines
// over 64 samples. No allocation, lock or system call in process().
// Display report (drRead, 57 numbers): level in and out in dB, the water's time in cycles, the boat's place, 8 stones (where, how far
// its ring has run, how high), 28 band levels in dB from bank to bank, how many bands sound.
#pragma once
#include "device.h"
#include "water.h"
#include "../../instruments/phy_kit.h"
#include <cstring>

namespace al {
namespace tide {

using namespace al::phy;
constexpr int kMax = 32;
constexpr int kBlk = 64;
constexpr int kDrN = 57;

// the lengths of a cycle, in beats of a 4/4 bar; 0 = in Hz
inline const char* const* syncNames() {
    static const char* const n[] = {"free", "1/16", "1/8 triplet", "1/8", "1/8 dotted", "1/4 triplet", "1/4", "1/4 dotted", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars"};
    return n;
}
constexpr double kBeats[] = {0, 0.25, 1.0 / 3, 0.5, 0.75, 2.0 / 3, 1, 1.5, 2, 4, 8, 16, 32, 64};
constexpr int kSyncs = 14;

struct Bank {   // the bands of one channel
    alignas(32) float a1[kMax] = {}, a2[kMax] = {}, a3[kMax] = {}, b[kMax] = {};
    alignas(32) float s1[kMax] = {}, s2[kMax] = {}, s3[kMax] = {}, s4[kMax] = {};
    alignas(32) float g[kMax] = {}, dg[kMax] = {}, sum[kMax] = {};
    void reset() { for (float* a : {s1, s2, s3, s4}) std::memset(a, 0, sizeof s1); }
    static void small(float* a) { for (int k = 0; k < kMax; k++) a[k] = (a[k] + 1e-15f) - 1e-15f; }
    void calm() { small(s1); small(s2); small(s3); small(s4); }
    inline float run(float x, int n) {   // n: a multiple of 8
        alignas(32) float y[kMax];
        for (int k = 0; k < n; k++) {
            const float v3 = x - s2[k], v1 = a1[k] * s1[k] + a2[k] * v3, v2 = s2[k] + a2[k] * s1[k] + a3[k] * v3;
            s1[k] = 2 * v1 - s1[k]; s2[k] = 2 * v2 - s2[k];
            const float m = b[k] * v1, w3 = m - s4[k], w1 = a1[k] * s3[k] + a2[k] * w3, w2 = s4[k] + a2[k] * s3[k] + a3[k] * w3;
            s3[k] = 2 * w1 - s3[k]; s4[k] = 2 * w2 - s4[k];
            const float o = b[k] * w1;
            sum[k] += std::fabs(o);
            y[k] = o * g[k];
            g[k] += dg[k];
        }
        float t[8] = {};
        for (int k = 0; k < n; k += 8) for (int j = 0; j < 8; j++) t[j] += y[k + j];
        return ((t[0] + t[1]) + (t[2] + t[3])) + ((t[4] + t[5]) + (t[6] + t[7]));
    }
};

// one side of a Linkwitz-Riley crossover (24 dB per octave) in the trapezoid form: it may be moved while it sounds
struct Cross {
    double a1 = 0, a2 = 0, a3 = 0, s[4] = {}; bool up = false;
    void make(double f, double sr, bool hp) { const double g = std::tan(kPi * std::min(f / sr, 0.47)); a1 = 1 / (1 + g * (g + kK)); a2 = g * a1; a3 = g * a2; up = hp; }
    static constexpr double kK = 1.4142135623730951;
    inline double half(double x, double& p, double& q) const {
        const double v3 = x - q, v1 = a1 * p + a2 * v3, v2 = q + a2 * p + a3 * v3;
        p = 2 * v1 - p; q = 2 * v2 - q;
        return up ? x - kK * v1 - v2 : v2;
    }
    inline double tick(double x) { return half(half(x, s[0], s[1]), s[2], s[3]); }
    void calm() { for (double& v : s) flush(v); }
    void reset() { for (double& v : s) v = 0; }
};

struct Tide : Processor {
    enum { AMT, LEVEL, EDGE, WAVES, RIPPLE, DEEP, REFLECT, START, WIDTH, BOAT, DRIFT, LO, HI, RING, LAND, RATE, STONES, SPEED, CALM, NG };
    RenderContext& c;
    double sr;
    int mode = 0, sync = 9, stereo = 0, tune = 0, want = 24, kp = 4095; bool left = false, hold = false;
    double T[NG], C[NG]; bool moving = true;
    double mixT = 1, outT = 1;
    double tl[2048]; int tn = 0, ti = 0;
    int lastPv = -1; bool started = false;
    // the water
    water::Swell swell; water::Stones stones;
    double phase = 0, secs = 0, lastBeat = 0, boat = 0.5; bool havePhase = false; int rest = 0, falls = 0;
    // the bands
    Bank bank[2];
    int bands = 24, run = 24, mask = -1; bool placed = false;
    double lnT[kMax] = {}, lnC[kMax] = {}, onT[kMax] = {}, at[kMax] = {}, wide[kMax] = {}, sign[kMax] = {}, amp[kMax] = {};
    bool tuning = true;
    double fast[kMax] = {}, slow[kMax] = {}, lev[kMax] = {};
    double gS[2][kMax] = {}, landG[2] = {-1, 1};
    Cross low[2], high[2]; double madeLo = 0, madeHi = 0;
    Ramp mixR, outR, landLo, landHi, boatG[2];
    double gl = 0.06, glide = 0.03, lag = 0.3, opens = 0.7, kF = 0, kS = 0;
    int blk = 0;
    float drV[kDrN] = {}; uint32_t drSeq = 0; long drWin = 1000, drN = 0; double drIn = 0, drOut = 0;

    explicit Tide(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        gl = 1 - std::exp(-kBlk / (0.020 * sr)); glide = 1 - std::exp(-kBlk / (0.045 * sr));
        lag = 1 - std::exp(-kBlk / (0.003 * sr)); opens = 1 - std::exp(-kBlk / (0.001 * sr));   // a hit is let through at once, the water closes softly
        kF = std::exp(-kBlk / (0.030 * sr)); kS = 1 - std::exp(-kBlk / (0.120 * sr));
        drWin = std::max(64L, (long)std::lround(sr / 48));
        for (int k = 0; k < kMax; k++) sign[k] = k & 1 ? -1 : 1;
        snapAll();
    }
    void snapAll() {
        readP(); lastPv = pv;
        std::copy(T, T + NG, C); moving = true; placed = false; tuning = true; mask = -1; havePhase = false;
        mixR.snap(mixT); outR.snap(outT);
        started = true;
        blockStart(0, true);
    }
    void ready() override { snapAll(); }

    // ---- settings ----
    double num(const char* k, double def, double lo, double hi) const {
        const JValue& x = p.at(k); double v = def;
        if (x.t == JValue::Number) v = x.n;
        else if (x.t == JValue::String && !x.s.empty()) { char* e = nullptr; const double d = std::strtod(x.s.c_str(), &e); if (e && *e == 0) v = d; }
        if (!std::isfinite(v)) v = def;
        return clampd(v, lo, hi);
    }
    int sw(const char* k, const char* const* names, int n, int def) const {
        const JValue& x = p.at(k);
        if (x.t == JValue::String) { for (int i = 0; i < n; i++) if (x.s == names[i]) return i; return def; }
        if (x.t == JValue::Number && std::isfinite(x.n)) return (int)clampd(std::floor(x.n), 0, n - 1);
        return def;
    }
    bool flag(const char* k) const { const JValue& x = p.at(k); return (x.t == JValue::Bool && x.b) || (x.t == JValue::String && (x.s == "true" || x.s == "1")) || (x.t == JValue::Number && x.n == 1); }
    void readP() {
        static const char* const MODE[] = {"filter", "pan", "boat"};
        static const char* const ST[] = {"shift", "mirror", "weave"};
        static const char* const TUNE[] = {"even", "key", "chords", "track"};
        static const char* const DIR[] = {"right", "left"};
        mode = sw("mode", MODE, 3, 0); sync = sw("sync", syncNames(), kSyncs, 9); stereo = sw("st", ST, 3, 0); tune = sw("src", TUNE, 4, 0);
        left = sw("dir", DIR, 2, 0) == 1; hold = flag("hold");
        want = (int)std::lround(num("bands", 24, 8, 32) / 8) * 8;
        T[AMT] = num("amt", 30, 0, 72); T[LEVEL] = num("level", 0, -100, 100) / 100; T[EDGE] = num("edge", 30, 0, 100) / 100;
        T[WAVES] = num("waves", 1.5, 0.25, 8); T[RIPPLE] = num("ripple", 30, 0, 100) / 100; T[DEEP] = num("deep", 50, 0, 100) / 100;
        T[REFLECT] = num("refl", 0, 0, 100) / 100; T[START] = num("start", 0, 0, 360) / 360; T[WIDTH] = num("width", 40, 0, 100) / 100;
        T[BOAT] = num("boat", 50, 0, 100) / 100; T[DRIFT] = num("drift", 0, 0, 2);
        T[LO] = std::log(num("lo", 120, 20, 1000)); T[HI] = std::log(num("hi", 12000, 1500, 20000)); T[RING] = num("ring", 0, 0, 100) / 100;
        T[LAND] = num("land", 0, -48, 6); T[LAND] = T[LAND] <= -47.9 ? 0 : dbToGain(T[LAND]);
        T[RATE] = num("rate", 0.25, 0.01, 8);
        T[STONES] = num("stones", 0, 0, 100) / 100; T[SPEED] = num("speed", 0.8, 0.05, 4); T[CALM] = num("calm", 1.2, 0.1, 10);
        mixT = num("mix", 100, 0, 100) / 100; outT = dbToGain(num("out", 0, -24, 24));
        kp = (int)num("kp", 4095, 0, 4095); if (!kp) kp = 4095;
        const JValue& tv = p.at("tl"); tn = 0;
        if (tv.t == JValue::Array) {
            const int n = std::min(1024, (int)(tv.a.size() / 2));
            for (int i = 0; i < 2 * n; i++) { const double v = Params::toNumber(tv.a[(size_t)i]); tl[i] = std::isfinite(v) ? v : 0; }
            tn = n;
        }
        placed = false;   // the bands are placed again
    }
    // ---- where the bands stand ----
    int maskAt(double beat) {
        if (tune == 0) return 0;
        if (tune == 1 || tn < 1) return kp;
        ti = std::min(ti, tn - 1);
        while (ti + 1 < tn && beat >= tl[2 * ti + 2]) ti++;
        while (ti > 0 && beat < tl[2 * ti]) ti--;
        for (int i = ti; i >= 0 && beat >= tl[0]; i--) if (((int)tl[2 * i + 1]) & 4095) return ((int)tl[2 * i + 1]) & 4095;   // a gap keeps the last chord
        return kp;
    }
    void place() {
        const double lo = T[LO], hi = std::max(T[HI], lo + 0.4);
        bands = want;
        if (tune == 0) for (int k = 0; k < kMax; k++) { lnT[k] = lo + (hi - lo) * (std::min(k, bands - 1) + 0.5) / bands; onT[k] = k < bands ? 1 : 0; }
        else {
            const double semi = std::log(2.0) / 12, a4 = std::log(440.0);
            int note[128], m = 0;
            for (int n = (int)std::ceil(69 + (lo - a4) / semi - 1e-6); n <= 69 + (hi - a4) / semi && m < 128; n++) if (mask >> (((n % 12) + 12) % 12) & 1) note[m++] = n;
            if (!m) note[m++] = (int)std::lround(69 + ((lo + hi) / 2 - a4) / semi);
            const int used = std::min(m, bands);
            for (int k = 0; k < kMax; k++) {
                const int j = std::min(k, used - 1), i = used > 1 ? (int)std::lround((double)j * (m - 1) / (used - 1)) : 0;
                lnT[k] = a4 + (note[i] - 69) * semi; onT[k] = k < used ? 1 : 0;
            }
            bands = used;
        }
        placed = true; tuning = true;
    }
    void shapeBands() {
        bool still = true; double w[kMax];
        for (int k = 0; k < kMax; k++) {
            lnC[k] += glide * (lnT[k] - lnC[k]);
            if (std::fabs(lnC[k] - lnT[k]) < 1e-6) lnC[k] = lnT[k]; else still = false;
            w[k] = std::tan(kPi * std::min(std::exp(lnC[k]) / sr, 0.47));
        }
        const double lo = C[LO], span = std::max(C[HI] - C[LO], 0.4);
        for (int k = 0; k < kMax; k++) {
            const int a = std::max(0, std::min(k, bands - 1) - 1), b = std::min(bands - 1, a + (k > 0 && k < bands - 1 ? 2 : 1));
            const double gap = b > a ? clampd(std::log(w[b] / w[a]) / (b - a), 0.02, 1.2) : 0.6, f = std::exp(lnC[k]);
            const double open = 1.15 * gap, ringing = std::min(open, clampd(1.0 / 60 * std::sqrt(500 / f), 1.0 / 250, 1.0 / 20));
            const double q = open * std::pow(ringing / open, C[RING]);
            wide[k] = q; at[k] = clampd((lnC[k] - lo) / span, 0, 1);
            amp[k] = f < 0.45 * sr ? 0.93 * std::pow(open / q, 0.42) * (k == 0 || k == bands - 1 ? 1 - 0.4 * (1 - C[RING]) : 1) : 0;
            const float g = (float)w[k], d = (float)q, a1 = 1 / (1 + g * (g + d)), a2 = g * a1;
            for (Bank& B : bank) { B.a1[k] = a1; B.a2[k] = a2; B.a3[k] = g * a2; B.b[k] = d; }
        }
        if (still && !moving) tuning = false;
        swell.most = mode == 2 ? 1e9 : bands / 2.0;
    }
    // ---- the start of a block of 64 ----
    void blockStart(int i, bool snap = false) {
        const double bpm = (double)c.bpm > 1 ? (double)c.bpm : 120, dt = kBlk / sr;
        const double beat = (double)c.beat0 + (winStart + winOff + i) * bpm / 60 / sr;
        if (moving) {
            bool still = true;
            for (int k = 0; k < NG; k++) { C[k] += snap ? T[k] - C[k] : gl * (T[k] - C[k]); if (std::fabs(C[k] - T[k]) < 1e-6 * (1 + std::fabs(T[k]))) C[k] = T[k]; else still = false; }
            swell.waves = C[WAVES]; swell.ripple = C[RIPPLE]; swell.deep = C[DEEP]; swell.reflect = C[REFLECT];
            tuning = true;
            if (still) moving = false;
        }
        const int m = maskAt(beat);
        if (m != mask || !placed) { mask = m; place(); if (snap) std::copy(lnT, lnT + kMax, lnC); }
        if (tuning) { shapeBands(); swell.ready(); }
        if (madeLo != C[LO]) { madeLo = C[LO]; for (Cross& f : low) f.make(std::exp(madeLo) * 1.2, sr, false); }
        const double top = mode == 2 ? std::exp(C[LO]) * 1.2 : std::min(std::exp(C[HI]) / 1.2, 0.45 * sr);   // the boat floats on all that is above lo
        if (madeHi != top) { madeHi = top; for (Cross& f : high) f.make(top, sr, true); }
        // the water's time: from the song's place, so it is the same at every play; a new speed goes on from where the water is
        const bool jumped = !havePhase || std::fabs(beat - lastBeat - dt * bpm / 60) > 1e-3;
        lastBeat = beat;
        if (jumped) secs = beat * 60 / bpm; else secs += dt;
        if (!hold) {
            if (sync > 0) phase = beat / kBeats[sync];
            else if (jumped) phase = secs * C[RATE];
            else phase += C[RATE] * dt;
        } else if (!havePhase) phase = 0;
        havePhase = true;
        if (T[DRIFT] == 0) boat = C[BOAT];
        else { double q = std::fmod(C[BOAT] + secs * C[DRIFT], 2); if (q < 0) q += 2; boat = q > 1 ? 2 - q : q; }
        // stones
        const bool listens = C[STONES] > 0.001;
        stones.run(dt, C[SPEED], C[CALM]);
        if (rest > 0) rest--;
        if (mode != 2 || listens) {
            int best = 0; double most = 0; bool hit = false;
            for (int k = 0; k < run; k++) {
                const double e = (bank[0].sum[k] + bank[1].sum[k]) / kBlk;
                bank[0].sum[k] = bank[1].sum[k] = 0; lev[k] = std::max(e, lev[k] * kF);
                fast[k] = std::max(e, fast[k] * kF);
                if (listens && k < bands && fast[k] > 0.0015 && fast[k] - slow[k] > most) { most = fast[k] - slow[k]; best = k; hit = hit || fast[k] > 2.2 * slow[k]; }
                slow[k] += kS * (fast[k] - slow[k]); flush(slow[k]); flush(fast[k]); flush(lev[k]);
            }
            if (falls == 0 && rest == 0 && hit) falls = 3;   // a hit begins in all bands at once: two blocks later it shows where it is
            if (falls > 0 && --falls == 0) {
                stones.fall(at[best], C[STONES] * 3.2 * clampd(std::log2(fast[best] / (slow[best] + 1e-4)) / 3, 0.35, 1));   // the water opens where the sound is, and the opening runs on
                rest = (int)(0.07 * sr / kBlk);
            }
        }
        // bands that are no longer wanted fade out before they stop
        const int need = (std::max(bands, want) + 7) / 8 * 8;
        if (need >= run) run = need;
        else {
            bool gone = true;
            for (int k = need; k < run; k++) gone = gone && std::fabs(gS[0][k]) < 1e-5 && std::fabs(gS[1][k]) < 1e-5;
            if (gone) { for (Bank& B : bank) for (int k = need; k < run; k++) B.s1[k] = B.s2[k] = B.s3[k] = B.s4[k] = B.g[k] = B.dg[k] = B.sum[k] = 0; run = need; }
        }
        gains(snap);
        mixR.to(mixT, kBlk); outR.to(outT, kBlk);
        const double k = snap ? 1 : lag;
        landG[0] += k * (-C[LAND] - landG[0]); landG[1] += k * (-sign[bands - 1] * C[LAND] - landG[1]);
        landLo.to(landG[0], kBlk); landHi.to(landG[1], kBlk);
        for (Bank& B : bank) B.calm();
        for (int ch = 0; ch < 2; ch++) { low[ch].calm(); high[ch].calm(); }
    }
    double time() const { return (left ? -phase : phase) + C[START]; }
    double openAt(double u, double t) const { return water::open(swell.at(u, t) + stones.at(u, C[REFLECT]), C[LEVEL], C[EDGE]); }
    double down(double s) const { return std::exp(-0.11512925464970229 * C[AMT] * (1 - s)); }
    void gains(bool snap) {
        const double t = time(), w = C[WIDTH], k1 = snap ? 1 : lag;
        if (mode == 2) {
            // two volumes, read where the boat is: with full Width the right one stands half a wave on, so one side opens as the other closes
            for (int ch = 0; ch < 2; ch++) {
                double& g = gS[ch][0]; g += k1 * (down(openAt(boat, t + (ch ? 0.5 * w : 0))) - g);
                boatG[ch].to(g, kBlk);
            }
            for (Bank& B : bank) for (int k = 0; k < kMax; k++) B.g[k] = B.dg[k] = 0;
            return;
        }
        for (int k = 0; k < run; k++) {
            double g[2] = {0, 0};
            if (onT[k] > 0) {
                const double u = at[k], a = openAt(u, t);
                if (mode == 1) {
                    const double lean = (2 * a - 1) * w * (1 - std::exp(-0.11512925464970229 * C[AMT])), th = kPi / 4 * (1 + lean);
                    g[0] = 1.4142135623730951 * std::cos(th); g[1] = 1.4142135623730951 * std::sin(th);
                } else {
                    double b = a;
                    if (stereo == 0 && w > 0) b = openAt(u, t + 0.5 * w);
                    else if (stereo == 1) b = a + w * (openAt(1 - u, t) - a);
                    g[0] = down(a); g[1] = down(b);
                    if (stereo == 2) { g[k & 1] *= 1 - w; g[1 - (k & 1)] *= 1 + 0.41 * w; }
                }
            }
            for (int ch = 0; ch < 2; ch++) {
                double& s = gS[ch][k]; const double to = g[ch] * amp[k] * sign[k];
                s += (snap || std::fabs(to) <= std::fabs(s) ? k1 : opens) * (to - s);
                Bank& B = bank[ch];
                if (snap) B.g[k] = (float)s;
                B.dg[k] = ((float)s - B.g[k]) / kBlk;
            }
        }
        if (snap) for (Ramp& r : boatG) r.snap(1);
    }
    void process(const float* IL, const float* IR, float* oL, float* oR, int n) override {
        if (!started) snapAll();
        if (pv != lastPv) { readP(); lastPv = pv; moving = true; }
        const float* in[2] = {IL, IR}; float* out[2] = {oL, oR};
        for (int i = 0; i < n; i++) {
            if (blk == 0) blockStart(i);
            const double mix = mixR.next(), og = outR.next(), ll = landLo.next(), lh = landHi.next();
            const bool heard = mode != 2 || C[STONES] > 0.001;
            for (int ch = 0; ch < 2; ch++) {
                double x = in[ch][i]; const double l = low[ch].tick(x), h = high[ch].tick(x);
                double wet = heard ? bank[ch].run((float)x, run) : 0;
                drIn += x * x;
                if (mode == 2) { x = l + h; wet = boatG[ch].next() * h - ll * l; }   // both sides of one crossover: together as loud as before
                else wet += ll * l + lh * h;
                if (!std::isfinite(wet)) { emergency(); wet = 0; }
                const double y = (x + mix * (wet - x)) * og;
                out[ch][i] = (float)y;
                drOut += y * y;
            }
            if (++blk == kBlk) blk = 0;
            if (++drN >= drWin) report();
        }
    }
    void report() {
        drV[0] = (float)gainToDb(std::sqrt(drIn / (2.0 * drN))); drV[1] = (float)gainToDb(std::sqrt(drOut / (2.0 * drN)));
        const double t = time(); drV[2] = (float)(t - std::floor(t)); drV[3] = (float)boat;
        for (int i = 0; i < water::Stones::kN; i++) { const auto& s = stones.s[i]; drV[4 + 3 * i] = (float)s.u; drV[5 + 3 * i] = (float)s.gone; drV[6 + 3 * i] = (float)s.amp; }
        for (int j = 0, k = 0; j < 28; j++) {
            const double u = (j + 0.5) / 28;
            while (k + 1 < bands && std::fabs(at[k + 1] - u) <= std::fabs(at[k] - u)) k++;
            const double g = mode == 2 ? 1 : std::max(std::fabs(gS[0][k]), std::fabs(gS[1][k]));
            drV[28 + j] = (float)gainToDb(lev[k] * g);
        }
        drV[56] = (float)bands;
        drIn = drOut = 0; drN = 0; drSeq++;
    }
    int drRead(float* o, uint32_t& seq) const override {
        if (drSeq == 0) return 0;
        seq = drSeq; std::copy(drV, drV + kDrN, o); return kDrN;
    }
    void emergency() {
        for (Bank& B : bank) B.reset();
        for (int ch = 0; ch < 2; ch++) { low[ch].reset(); high[ch].reset(); }
        stones.clear();
    }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 3; }
    void flushTiny() override {}
};

}  // namespace tide
}  // namespace al
