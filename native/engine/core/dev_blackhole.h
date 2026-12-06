// Black Hole ('bhole'), task BH2 (lane BH2, the engine side): an effect built only in 421Thalamus (no web version; the web engine
// lets the sound through). It makes long sounds short: each band of the sound falls into the "horizon" after its attack, on its
// own time, so the texture stays while the tail is swallowed. Contract: docs/black-hole-device.md (ids, ranges, defaults in
// section 4). Exact DSP: docs/black-hole-dsp.md (lane BH1; it wins over the contract's starting values).
//
// Steps (docs/lanes/bh2-next.md): E1 (this) the collapse core in Live: the detector ladder (dsp 1.2), the two-pass exact bank
// (1.3), the control law (1.4) with Mass, Depth, Sense, Stable orbit, Texture, Horizon (with sync), Plunge, Edge, Grain, the
// tidal times (1.5); triggers Onsets, Grid, Sidechain (the key input, as the Ducker) and Both; Mix, Level, Listen. Every other id
// of the contract is read and clamped already (S below) and acts from its step on (E2 Redshift, Tidal smear and tear, Spin;
// E3 Photon ring, Disk, Hawking, Orbit, Freeze, White hole; E4 Space; E5 Deep, Morph, the display report).
//
// Real-time rules: no allocation, locks or system calls in process() (all state is fixed arrays sized for 24 bands; settings are
// read only when a new message arrived, pv); every knob moves through a smoother; tiny values are flushed in every recursive state.
#pragma once
#include "device.h"
#include "../../dsp/al_dsp.h"
#include <array>
#include <cstring>

namespace al {
namespace bh2 {

using namespace al::dsp;
constexpr int kMaxK = 24;          // Live: min(Grain, 24) bands (dsp 1.3)
constexpr int kShapeN = 257;       // the fall's shape table (dsp 1.5)

// a 2nd-order Butterworth low or high pass (RBJ, Q = 1/sqrt 2), transposed direct form II, double state
struct Bq {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void make(double f, double sr, bool hp) {
        const double w = kTau * clampd(f, 5.0, sr * 0.45) / sr, cs = std::cos(w), al = std::sin(w) / (2 * 0.70710678118654752);
        const double a0 = 1 + al;
        if (hp) { b0 = (1 + cs) / 2 / a0; b1 = -(1 + cs) / a0; } else { b0 = (1 - cs) / 2 / a0; b1 = (1 - cs) / a0; }
        b2 = b0; a1 = -2 * cs / a0; a2 = (1 - al) / a0;
    }
    void reset() { z1 = z2 = 0; }
    // no flush here: process() runs under flush-to-zero (NodeFloatState), so tiny values cost nothing and end as zero
    double t(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};

// two biquads side by side (two lanes, each with its own coefficients), so the compiler can run both in one SIMD register:
// the two channels of the sound bank (same coefficients), or the low and high pass of one detector stage (same input)
struct Bq2 {
    double b0[2] = {1, 1}, b1[2] = {0, 0}, b2[2] = {0, 0}, a1[2] = {0, 0}, a2[2] = {0, 0}, z1[2] = {0, 0}, z2[2] = {0, 0};
    void make(int l, const Bq& q) { b0[l] = q.b0; b1[l] = q.b1; b2[l] = q.b2; a1[l] = q.a1; a2[l] = q.a2; }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    void t(const double* x, double* y) {
        for (int l = 0; l < 2; l++) { y[l] = b0[l] * x[l] + z1[l]; z1[l] = b1[l] * x[l] - a1[l] * y[l] + z2[l]; z2[l] = b2[l] * x[l] - a2[l] * y[l]; }
    }
};

// the note values of the contract ('1/1' .. '1/64') and the sync kinds, in beats
inline double noteBeats(const JValue& v, double def) {
    if (v.t != JValue::String) return def;
    const std::string& s = v.s;
    if (s == "1/1") return 4; if (s == "1/2") return 2; if (s == "1/4") return 1; if (s == "1/8") return 0.5;
    if (s == "1/16") return 0.25; if (s == "1/32") return 0.125; if (s == "1/64") return 0.0625; return def;
}
inline double syncMul(const JValue& v) {
    if (v.t != JValue::String) return 1;
    const std::string& s = v.s;
    if (s == "Dotted" || s == "dotted") return 1.5; if (s == "Triplet" || s == "triplet") return 2.0 / 3; return 1;
}
inline bool syncFree(const JValue& v, bool def) {
    if (v.t != JValue::String) return def;
    return v.s == "Free" || v.s == "free";
}

// every id of the contract (section 4), clamped to its range; numbers in the contract's own units
struct S {
    // Mass
    double mass = 60, depth = -90, sense = 6, hold = 20, tex = 80;
    // Horizon
    double hor = 180; bool hfree = true; double hbeats = 0.5;
    double plunge = 70, edge = 50;
    int trig = 0;                 // 0 Onsets, 1 Grid, 2 Sidechain, 3 Both (Onsets + Grid)
    double gbeats = 0.5; bool white = false;
    // Freeze
    double hang = -90, linger = 2;
    // Redshift
    double shift = 7, bend = 1.5, dim = 50, dilate = 30; bool blue = false;
    // Tidal
    double tilt = 0, tstr = 1, smear = 20, tear = 0;
    // Spin
    double spin = 0, srate = 0.5; bool sfree = true; double sbeats = 1; double kepler = 50, dopp = 30, swid = 100; int sdir = 1;
    // Disk
    int grain = 32; double heat = 0, turb = 10; bool deep = false;
    // Photon ring
    double ring = 0; int orbits = 0; double pgap = 40, pfade = 12, glow = 0;
    // Hawking
    double hawk = -90, htemp = 50, hdel = 0; bool hdfree = true; double hdbeats = 1; bool hout = false;
    // Orbit
    double cap = 0, oper = 250; bool ofree = false; double obeats = 0.5; double odec = 6, insp = 0;
    // Space
    double sp = 0; int place = 1; double curve = 50, expn = 60, pdel = 0; bool pdfree = true; double pdbeats = 0.5;
    double lo = 0, hi = 0, res = 0, drift = 20, drate = 0.5, loop = 0; bool shold = false, smute = false;
    // Global
    int listen = 0;               // 0 All, 1 Kept, 2 Swallowed
    double mix = 100, level = 0, morph = 0;
};

struct BlackHole : Processor {
    RenderContext& c;
    double sr;
    S s;
    int lastPv = -1;
    // the bank (dsp 1.2 and 1.3)
    int K = 24, Kwant = 24;
    double edges[kMaxK - 1] = {0}, fc[kMaxK] = {0}, pos[kMaxK] = {0};
    Bq2 det[kMaxK - 1][2];                         // the detector ladder (mono, measuring only): lane 0 low pass, lane 1 high pass, two in series
    Bq2 p1[kMaxK - 1], p2[kMaxK - 1];              // the two passes, lane = channel
    // the control law per band (dsp 1.4)
    double cAtt[kMaxK], cRel[kMaxK], cClose[kMaxK];
    double e[kMaxK], sl[kMaxK], pk[kMaxK], gt[kMaxK], qt[kMaxK], q[kMaxK], r[kMaxK], tidal[kMaxK];   // band gain = q^2
    int kCtl = 8, ctl = 0; bool anyTrig = false;   // the control step: every kCtl samples (about 170 us), at once on a trigger
    long long since[kMaxK], tOwn[kMaxK], tTrig[kMaxK], now = 0; bool ext[kMaxK];   // since: counted up; own onset and trigger: the step they came at
    double cUp = 0, cDown = 0, cOpen = 0, thr = 0;
    long lockN = 0, linkWin = 0, spanWin = 0, minPeak = 0; int linkCount = 3, reach = 3;
    // the fall's shape (dsp 1.5): three curves, blended by Plunge
    double tExp[kShapeN], tLin[kShapeN], tFall[kShapeN];
    // smoothed knobs
    Smoother sFloor, sTex, sHold, sHor, sPlunge, sP, sMix, sLevel, sKept, sSwal;
    // the grid and the key
    double gridIdx = NAN; double keyE = 0, keyS = 0, cKeyA = 0, cKeyR = 0; long keyLock = 0;
    // Grain changes: the bank is rebuilt under a short dip (5 ms out, 5 ms in), never a click
    int fadeLeft = 0, fadeLen = 240; bool rebuildPending = false;
    // read-outs (the display report comes with E5)
    long triggers = 0;

    explicit BlackHole(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        buildShape();
        for (Smoother* m : {&sFloor, &sTex, &sPlunge, &sP, &sKept, &sSwal}) m->setTime(10, sr);
        sMix.setTime(5, sr); sLevel.setTime(5, sr); sHold.setTime(20, sr); sHor.setTime(20, sr);
        fadeLen = std::max(16, (int)(0.005 * sr)); kCtl = std::max(1, (int)std::lround(sr / 6000));
        cUp = cof(0.015); cDown = cof(0.100); cKeyA = cof(0.001); cKeyR = cof(0.020); cOpen = cof(0.0005); thr = dbToGain(-66);
        lockN = steps(0.040); linkWin = steps(0.008); spanWin = steps(0.020);
        build(24);
        resetBands();
    }
    double cof(double t) const { return 1 - std::exp(-1 / (t * sr)); }   // dsp 1.4: c(t) = 1 - exp(-1 / (t fs))
    long steps(double secs) const { return std::max(1L, (long)std::lround(secs * sr)); }
    bool runsOnSilence() const override { return keyL != nullptr && s.trig == 2; }   // a key reads on while this track is silent

    // ---- the shape table (dsp 1.5) ----
    void buildShape() {
        const double e5 = std::exp(-5.0);
        for (int i = 0; i < kShapeN; i++) {
            const double u = (double)i / (kShapeN - 1);
            tExp[i] = (std::exp(-5 * u) - e5) / (1 - e5);
            tLin[i] = 1 - u;
            // free fall from rest: u(r) = (2 / pi) (acos(sqrt r) + sqrt(r (1 - r))), falling from u(1) = 0 to u(0) = 1; inverted by bisection
            double a = 0, b = 1;
            for (int it = 0; it < 60; it++) {
                const double m = 0.5 * (a + b), um = (2 / kPi) * (std::acos(std::sqrt(m)) + std::sqrt(m * (1 - m)));
                if (um > u) a = m; else b = m;
            }
            tFall[i] = i == 0 ? 1.0 : i == kShapeN - 1 ? 0.0 : 0.5 * (a + b);
        }
    }
    double shape(double u, double a) const {
        if (u <= 0) return 1; if (u >= 1) return 0;
        const double x = u * (kShapeN - 1); const int i = std::min(kShapeN - 2, (int)x); const double f = x - i;
        auto at = [&](const double* t) { return t[i] + (t[i + 1] - t[i]) * f; };
        return a <= 1 ? (1 - a) * at(tExp) + a * at(tLin) : (2 - a) * at(tLin) + (a - 1) * at(tFall);
    }

    // ---- the bank (dsp 1.2, 1.3): edges on the ERB-rate scale from 70 Hz to 14 kHz ----
    static double erb(double f) { return 21.4 * std::log10(1 + 0.00437 * f); }
    static double erbInv(double E) { return (std::pow(10.0, E / 21.4) - 1) / 0.00437; }
    void build(int k) {
        K = std::max(8, std::min(kMaxK, k));
        const double E0 = erb(70), E1 = erb(std::min(14000.0, sr * 0.45));
        for (int i = 0; i < K - 1; i++) edges[i] = std::min(erbInv(E0 + i * (E1 - E0) / (K - 2)), sr * 0.45);
        for (int b = 0; b < K; b++) {
            const double lo = b == 0 ? 0.6 * edges[0] : edges[b - 1];
            const double hi = b == K - 1 ? std::min(1.3 * edges[K - 2], 0.45 * sr) : edges[b];
            fc[b] = std::sqrt(lo * hi);
            pos[b] = (double)b / (K - 1);
            cAtt[b] = cof(clampd(0.35 / fc[b], 0.0002, 0.004));
            cRel[b] = cof(clampd(3 / fc[b], 0.003, 0.040));
            cClose[b] = cof(clampd(0.5 / fc[b], 0.004, 0.008));
        }
        for (int i = 0; i < K - 1; i++) {
            Bq lp, hp; lp.make(edges[i], sr, false); hp.make(edges[i], sr, true);
            for (int j = 0; j < 2; j++) { det[i][j].make(0, lp); det[i][j].make(1, hp); det[i][j].reset(); }
            for (int ch = 0; ch < 2; ch++) { p1[i].make(ch, lp); p2[i].make(ch, hp); }
            p1[i].reset(); p2[i].reset();
        }
        linkCount = std::max(3, (K + 7) / 8); reach = (int)std::lround(K / 8.0);
        tidalTimes();
    }
    void resetBands() {
        const double d = sFloor.v > 0 ? sFloor.v : 1;   // a band starts swallowed (at the floor)
        for (int b = 0; b < kMaxK; b++) {
            e[b] = sl[b] = pk[b] = 0; gt[b] = d; qt[b] = q[b] = std::sqrt(d); r[b] = 0;
            since[b] = 1LL << 40; tOwn[b] = tTrig[b] = now - (1LL << 40); ext[b] = false;
        }
    }

    // ---- settings: read only when a message arrived (pv) or before the first block ----
    const JValue& at(const char* k) const { return p.at(k); }
    double num(const char* k, double def, double lo, double hi) const {
        const JValue& x = at(k);
        double v = x.t == JValue::Number ? x.n : x.t == JValue::Bool ? (x.b ? 1 : 0) : def;
        if (!std::isfinite(v)) v = def;
        // Morph (E5 completes it): every numeric knob moves toward State B's value
        if (s.morph > 0) { const JValue& b = at("b"); if (b.t == JValue::Object) { const JValue& y = b[k]; if (y.t == JValue::Number && std::isfinite(y.n)) v += (y.n - v) * s.morph / 100; } }
        return clampd(v, lo, hi);
    }
    // a switch: the value of p, or State B's from Morph 50 % on
    const JValue& sw(const char* k) const {
        if (s.morph >= 50) { const JValue& b = at("b"); if (b.t == JValue::Object) { const JValue& y = b[k]; if (y.t != JValue::Undefined && y.t != JValue::Null) return y; } }
        return at(k);
    }
    bool isStr(const char* k, const char* v) const { const JValue& x = sw(k); return x.t == JValue::String && x.s == v; }
    bool flag(const char* k) const { const JValue& x = sw(k); return Params::truthy(x) && !(x.t == JValue::String && (x.s == "0" || x.s == "false")); }

    void readSettings() {
        s.morph = 0; s.morph = num("morph", 0, 0, 100);
        s.mass = num("mass", 60, 0, 150); s.depth = num("depth", -90, -90, -6); s.sense = num("sense", 6, 1, 24);
        s.hold = num("hold", 20, 0, 500); s.tex = num("tex", 80, 0, 100);
        s.hor = num("hor", 180, 5, 4000); s.hfree = syncFree(sw("hsync"), true); s.hbeats = noteBeats(sw("hnote"), 0.5) * syncMul(sw("hsync"));
        s.plunge = num("plunge", 70, 0, 100); s.edge = num("edge", 50, 0, 100);
        s.trig = isStr("trig", "Grid") ? 1 : isStr("trig", "Sidechain") ? 2 : isStr("trig", "Both") ? 3 : 0;
        s.gbeats = noteBeats(sw("gnote"), 0.5) * syncMul(sw("gsync"));
        s.white = isStr("pol", "White");
        s.hang = num("hang", -90, -90, -12); s.linger = num("linger", 2, 0.1, 20);
        s.shift = num("shift", 7, 0, 36); s.bend = num("bend", 1.5, 0.25, 4); s.dim = num("dim", 50, 0, 100);
        s.dilate = num("dilate", 30, 0, 100); s.blue = flag("blue");
        s.tilt = num("tilt", 0, -100, 100); s.tstr = num("tstr", 1, 0, 4); s.smear = num("smear", 20, 0, 100); s.tear = num("tear", 0, 0, 100);
        s.spin = num("spin", 0, 0, 100); s.srate = num("srate", 0.5, 0.05, 12); s.sfree = syncFree(sw("ssync"), true);
        s.sbeats = noteBeats(sw("snote"), 1) * syncMul(sw("ssync")); s.kepler = num("kepler", 50, 0, 100); s.dopp = num("dopp", 30, 0, 100);
        s.swid = num("swid", 100, 0, 200); s.sdir = isStr("sdir", "Left") ? 0 : isStr("sdir", "Both") ? 2 : 1;
        s.grain = (int)std::lround(num("grain", 32, 8, 256)); s.heat = num("heat", 0, 0, 100); s.turb = num("turb", 10, 0, 100);
        s.deep = isStr("q", "Deep");
        s.ring = num("ring", 0, -12, 12); s.orbits = (int)std::lround(num("orbits", 0, 0, 6)); s.pgap = num("pgap", 40, 5, 250);
        s.pfade = num("pfade", 12, 3, 30); s.glow = num("glow", 0, 0, 100);
        s.hawk = num("hawk", -90, -90, 0); s.htemp = num("htemp", 50, 0, 100); s.hdel = num("hdel", 0, 0, 2000);
        s.hdfree = syncFree(sw("hdsync"), true); s.hdbeats = noteBeats(sw("hdnote"), 1) * syncMul(sw("hdsync")); s.hout = flag("hout");
        s.cap = num("cap", 0, 0, 100); s.oper = num("oper", 250, 20, 2000); s.ofree = syncFree(sw("osync"), false);
        s.obeats = noteBeats(sw("onote"), 0.5) * syncMul(sw("osync")); s.odec = num("odec", 6, 1, 24); s.insp = num("insp", 0, 0, 100);
        s.sp = num("sp", 0, 0, 100); s.place = isStr("place", "Before") ? 0 : isStr("place", "Hawking") ? 2 : 1;
        s.curve = num("curve", 50, -100, 100); s.expn = num("exp", 60, 0, 100); s.pdel = num("pdel", 0, 0, 2000);
        s.pdfree = syncFree(sw("pdsync"), true); s.pdbeats = noteBeats(sw("pdnote"), 0.5) * syncMul(sw("pdsync"));
        s.lo = num("lo", 0, -18, 12); s.hi = num("hi", 0, -18, 12); s.res = num("res", 0, 0, 100);
        s.drift = num("drift", 20, 0, 100); s.drate = num("drate", 0.5, 0.05, 10); s.loop = num("loop", 0, 0, 100);
        s.shold = flag("shold"); s.smute = flag("smute");
        s.listen = isStr("listen", "Kept") ? 1 : isStr("listen", "Swallowed") ? 2 : 0;
        s.mix = num("mix", 100, 0, 100); s.level = num("level", 0, -24, 12);
    }
    double bpm() const { const double b = c.bpm; return b > 1 ? b : 120; }
    // the targets of the smoothed knobs (dsp 1.5)
    void targets(bool snap) {
        const double m = s.mass / 100, over = std::max(0.0, m - 1) / 0.5;
        const double d = dbToGain(s.depth * std::min(m, 1.0));
        const double tex = 1 - (1 - s.tex / 100) * std::min(m, 1.0);
        const double horS = s.hfree ? s.hor / 1000 : s.hbeats * 60 / bpm();
        const double T = m <= 0 ? 1e30 : std::max(1.0, horS * sr * (1 - 0.6 * over));
        const double hold = s.hold / 1000 * sr * (1 - over);
        const double pEdge = 1.5 * std::pow(3.0, (50 - s.edge) / 50);
        sFloor.set(d); sTex.set(tex); sHor.set(T); sHold.set(hold); sPlunge.set(s.plunge / 50); sP.set(pEdge);
        sMix.set(s.mix / 100); sLevel.set(dbToGain(s.level));
        sKept.set(s.listen == 2 ? 0 : 1); sSwal.set(s.listen == 2 ? 1 : 0);
        if (snap) for (Smoother* x : {&sFloor, &sTex, &sHor, &sHold, &sPlunge, &sP, &sMix, &sLevel, &sKept, &sSwal}) x->snap(x->target);
        Kwant = std::min(s.grain, kMaxK);
        tidalTimes();
    }

    // dsp 1.5: tidal_k = 2^(-(Tilt / 100) (2 pos_k - 1) Stretch / 2)
    void tidalTimes() { const double tk = s.tilt / 100 * s.tstr / 2; for (int b = 0; b < kMaxK; b++) tidal[b] = std::exp2(-tk * (2 * pos[b] - 1)); }
    void trigger(int b, bool outside) { since[b] = 0; sl[b] = e[b]; pk[b] = e[b]; ext[b] = outside; anyTrig = true; }
    // dsp 1.4 steps 4 and 5: the radius and the target gain of every band (the press of Texture included)
    void control(double d, double tex, double T, double hold, double pa, double pe) {
        for (int b = 0; b < K; b++) {
            const double u = (since[b] - hold) / std::max(1.0, T * tidal[b]);
            const double rr = shape(u, pa);
            r[b] = rr;
            const double g = rr >= 1 ? 1.0 : rr <= 0 ? d : d + (1 - d) * std::pow(rr, pe);
            if (tex >= 1 || pk[b] <= 0) { gt[b] = g; qt[b] = std::sqrt(g); continue; }
            const double gp = e[b] > pk[b] * g ? pk[b] * g / e[b] : 1.0;
            qt[b] = std::sqrt(gt[b] = gp >= 1 ? std::pow(g, tex) : tex <= 0 ? gp : std::exp(tex * std::log(std::max(g, 1e-12)) + (1 - tex) * std::log(std::max(gp, 1e-12))));
        }
    }

    void process(const float* IL, const float* IR, float* oL, float* oR, int n) override {
        NodeFloatState fz;   // flush-to-zero and denormals-are-zero for this call (restored on return): no denormal stalls
        const bool first = lastPv < 0;
        if (pv != lastPv) {
            readSettings(); targets(first); lastPv = pv;
            if (first) { if (Kwant != K) build(Kwant); resetBands(); }
            else if (Kwant != K) { rebuildPending = true; if (fadeLeft <= 0) fadeLeft = 2 * fadeLen; }
        } else if (!s.hfree) targets(false);   // a synced Horizon follows the song's tempo
        const double senseF = dbToGain(s.sense), linkF = dbToGain(s.sense / 4);
        const bool onsets = s.trig == 0 || s.trig == 3 || (s.trig == 2 && !keyL);   // Sidechain with no key connected: own onsets
        const bool grid = s.trig == 1 || s.trig == 3;
        const bool key = s.trig == 2 && keyL;
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : kL;
        const double beatPerFrame = bpm() / 60 / sr, gstep = std::max(1e-6, s.gbeats);
        const long peakN = std::max(minPeak, steps(0.005));
        for (int i = 0; i < n; i++) {
            const double xl = IL[i], xr = IR[i];
            // ---- Grain changed: the bank is rebuilt at the bottom of a 5 ms dip ----
            double dip = 1;
            if (fadeLeft > 0) {
                if (rebuildPending && fadeLeft == fadeLen) { build(Kwant); resetBands(); rebuildPending = false; }
                dip = fadeLeft > fadeLen ? (double)(fadeLeft - fadeLen) / fadeLen : 1 - (double)fadeLeft / fadeLen;
                fadeLeft--;
            }
            // ---- outside triggers: the grid tick, the key's onset ----
            bool outside = false; anyTrig = false; now++;
            if (grid) {
                const double beat = (double)c.beat0 + ((double)c.currentFrame + i) * beatPerFrame;
                const double idx = std::floor(beat / gstep + 1e-9);
                if (std::isnan(gridIdx)) { gridIdx = idx; if (beat / gstep - idx < beatPerFrame / gstep) outside = true; }
                else if (idx != gridIdx) { gridIdx = idx; outside = true; }
            } else gridIdx = NAN;
            if (key) {
                const double a = 0.5 * std::fabs((double)kL[i] + (double)kR[i]);
                keyE += (a - keyE) * (a > keyE ? cKeyA : cKeyR);
                keyS += (keyE - keyS) * (keyE > keyS ? cUp : cDown);
                if (keyLock > 0) keyLock--;
                else if (keyE > thr && keyE > keyS * senseF) { outside = true; keyLock = lockN; keyS = keyE; }
            }
            // ---- the detector ladder on the mono sum (dsp 1.2) ----
            double rest = 0.5 * (xl + xr);
            int nOwn = 0, kmin = kMaxK, kmax = -1;
            for (int b = 0; b < K; b++) {
                double band;
                if (b < K - 1) { double v[2] = {rest, rest}, w[2]; det[b][0].t(v, w); det[b][1].t(w, v); band = v[0]; rest = v[1]; }
                else band = rest;
                const double a = std::fabs(band);
                e[b] += (a - e[b]) * (a > e[b] ? cAtt[b] : cRel[b]);
                sl[b] += (e[b] - sl[b]) * (e[b] > sl[b] ? cUp : cDown);
                if (since[b] < (1LL << 40)) since[b]++;
                // step 1: own onset or an outside trigger
                if (outside) trigger(b, true);
                else if (onsets && since[b] >= lockN && e[b] > thr && e[b] > sl[b] * senseF) { trigger(b, false); tOwn[b] = tTrig[b] = now; triggers++; }
                if (now - tOwn[b] < linkWin) nOwn++;
            }
            // step 2: linked onsets (a broad hit pulls in the bands around it)
            if (onsets && nOwn >= linkCount) {
                for (int b = 0; b < K; b++) if (now - tTrig[b] < spanWin) { kmin = std::min(kmin, b); kmax = std::max(kmax, b); }
                for (int b = 0; b < K; b++) {
                    if (since[b] < lockN || e[b] <= thr) continue;
                    if ((b >= kmin - reach && b <= kmax + reach) || e[b] > sl[b] * linkF) { trigger(b, false); tTrig[b] = now; }
                }
            }
            // steps 3 to 5: follower and peak every sample; radius and target gain every kCtl samples (and at once on any
            // trigger, so attacks stay exact); the smoothed gain moves every sample
            const double d = sFloor.tick(), tex = sTex.tick(), T = sHor.tick(), hold = sHold.tick(), pa = sPlunge.tick(), pe = sP.tick();
            for (int b = 0; b < K; b++) {
                if (since[b] < lockN && e[b] > sl[b]) sl[b] = e[b];
                if (since[b] < hold + peakN && e[b] > pk[b]) pk[b] = e[b];
            }
            if (anyTrig || ++ctl >= kCtl) { ctl = 0; control(d, tex, T, hold, pa, pe); }
            // the smoother runs on q = sqrt(gain), the factor each of the two passes applies (no square root per sample)
            for (int b = 0; b < K; b++) {
                const double cc = qt[b] > q[b] ? (ext[b] ? cClose[b] : cOpen) : cClose[b];
                const double v = q[b] + (qt[b] - q[b]) * cc;
                q[b] = std::fabs(v - qt[b]) < 1e-12 ? qt[b] : v;
            }
            // ---- the two-pass exact bank, both channels together (dsp 1.3) ----
            double y[2];
            const double x[2] = {xl, xr};
            {
                const double xx[2] = {xl, xr};
                double pv[2] = {0, 0}, ac[2] = {0, 0}, v[2];
                for (int k = 0; k < K - 1; k++) { p1[k].t(xx, v); for (int l = 0; l < 2; l++) { ac[l] += q[k] * (v[l] - pv[l]); pv[l] = v[l]; } }
                for (int l = 0; l < 2; l++) ac[l] += q[K - 1] * (xx[l] - pv[l]);
                // pass 2: c_0 = y - H_0, c_i = H_(i-1) - H_i, c_(K-1) = H_(K-2)
                double h[2] = {ac[0], ac[1]}, oo[2] = {0, 0};
                for (int k = 0; k < K - 1; k++) { p2[k].t(ac, v); for (int l = 0; l < 2; l++) { oo[l] += q[k] * (h[l] - v[l]); h[l] = v[l]; } }
                const double ol = oo[0], orr = oo[1], hl = h[0], hr = h[1];
                y[0] = ol + q[K - 1] * hl; y[1] = orr + q[K - 1] * hr;
            }
            // ---- Listen, Mix, Level ----
            const double kept = sKept.tick(), swal = sSwal.tick(), mix = sMix.tick(), lev = sLevel.tick();
            for (int ch = 0; ch < 2; ch++) {
                const double wet = kept * y[ch] + swal * (x[ch] - y[ch]);
                double o = (x[ch] + (wet - x[ch]) * mix) * lev * dip;
                if (!std::isfinite(o)) { o = 0; emergency(); }
                (ch ? oR : oL)[i] = (float)o;
            }
        }
    }
    void emergency() {
        for (int i = 0; i < kMaxK - 1; i++) { det[i][0].reset(); det[i][1].reset(); p1[i].reset(); p2[i].reset(); }
        resetBands();
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"bands", (double)K}, {"triggers", (double)triggers}}; }
    void flushTiny() override {}
};

}  // namespace bh2
}  // namespace al
