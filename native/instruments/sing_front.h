// task SNG3 (alengine 1.54): the Sing device's front in 421Thalamus. The monitored input of a track whose chain holds an on
// Sing device ('sing', dev_midi.h) goes through this before the track's instrument renders: resampled to 16 kHz (Cortex's
// Resampler16), the Cortex Live tracker (NSDF / MPM, 4 ms frames, octave guard) and the note finder of the page's sngCore
// (tools/edits/sng1/sng_core.js: mkTrk/trkPush/mkSeg/segFrame), ported line by line so the page and the engine find the same
// notes (tools/sing/sing_ref.js writes the page's events, tests/sing_check.cpp compares). Out come note on / off at the input
// sample where they were found, and the Glide slide (semitones) the instrument follows. Nothing allocates after make();
// process() runs on the audio thread. docs/sing/sing-plan.md stage 3.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "cortex_feat.h"

namespace al {
namespace sng {

constexpr int kFs = 16000, kHop = 64, kTMin = 8, kTMax = 320, kTLow = 107, kWMin = 48, kGuard = 3;
constexpr double kVoiced = 0.60, kPick = 0.90, kGateDb = -60;

inline double jsRound(double x) { return std::floor(x + 0.5); }   // JavaScript's Math.round

// The Live tracker exactly as sngCore's mkTrk / trkPush / trkFrame (the level is the RMS of the last 10 ms, high-passed).
struct Tracker {
    double x[1024] = {}; long long n = 0; double hpA = 0, hpX = 0, hpY = 0; int tmax = kTMax;
    double ns[kTMax + 2] = {}, ct[64] = {}, cv[64] = {};
    double lastF = 0, lastTau = 0; long long gap = 1000000000LL; int pend = 0;
    double f0 = 0, per = 0, db = -100, win = 0; bool voiced = false;
    void make(bool low) { hpA = std::exp(-2 * M_PI * 40.0 / kFs); reset(); setLow(low); }
    void setLow(bool low) { tmax = low ? kTMax : kTLow; }
    void reset() {
        std::memset(x, 0, sizeof x); n = 0; hpX = hpY = 0; std::memset(ns, 0, sizeof ns);
        lastF = lastTau = 0; gap = 1000000000LL; pend = 0; f0 = per = win = 0; db = -100; voiced = false;
    }
    double at(long long i) const { return x[i & 1023]; }
    bool push(double s) {
        const double y = hpA * (hpY + s - hpX); hpX = s; hpY = y; x[n & 1023] = y; n++;
        if (n % kHop) return false;
        frame(n); return true;
    }
    static void parab(const double* nv, int L, int i, double& t, double& v) {
        if (i <= 0 || i >= L - 1) { t = i; v = nv[i]; return; }
        const double a = nv[i - 1], b = nv[i], c = nv[i + 1], d = a - 2 * b + c;
        if (std::fabs(d) < 1e-12) { t = i; v = b; return; }
        const double s = 0.5 * (a - c) / d; t = i + s; v = b - 0.25 * (a - c) * s;
    }
    void frame(long long nn) {
        double e = 0; for (int j = 1; j <= 160; j++) { const double a = nn - j >= 0 ? at(nn - j) : 0; e += a * a; }
        db = 10 * std::log10(e / 160 + 1e-10);
        const int tm = tmax;
        for (int tau = kTMin; tau <= tm; tau++) {
            const int W = tau > kWMin ? tau : kWMin;
            if (nn < W + tau) { ns[tau] = 0; continue; }
            double r = 0, m = 0;
            for (int j = 1; j <= W; j++) { const double a = at(nn - j), b = at(nn - j - tau); r += a * b; m += a * a + b * b; }
            ns[tau] = m > 1e-12 ? 2 * r / m : 0;
        }
        const int L = tm - kTMin + 1; const double* nv = ns + kTMin; int i = 0, c = 0; double best = 0, pt, pv;
        while (i < L && nv[i] > 0) i++;
        while (i < L) {
            while (i < L && nv[i] <= 0) i++;
            if (i >= L) break;
            int bi = i; while (i < L && nv[i] > 0) { if (nv[i] > nv[bi]) bi = i; i++; }
            if (i < L || bi < L - 1) { parab(nv, L, bi, pt, pv); if (c < 64) { ct[c] = kTMin + pt; cv[c] = std::min(pv, 1.0); if (cv[c] > best) best = cv[c]; c++; } }
        }
        int pk = -1;
        if (c && best >= kVoiced && db > kGateDb) for (i = 0; i < c; i++) if (cv[i] >= kPick * best) { pk = i; break; }
        if (pk >= 0) {
            double t = ct[pk], v = cv[pk];
            if (lastF > 0 && gap == 0) {
                const double cents = 1200 * std::log2((kFs / t) / lastF);
                if (std::fabs(std::fabs(cents) - 1200) < 60 && pend < kGuard) {
                    const int k = (int)jsRound(lastTau - kTMin);
                    if (k >= 0 && k < L && nv[k] >= v - 0.10) { parab(nv, L, k, pt, pv); t = pt + kTMin; v = std::min(pv, 1.0); pend++; }
                } else pend = 0;
            }
            f0 = kFs / t; voiced = true; per = v; lastF = f0; lastTau = t; gap = 0; win = (std::max(t, (double)kWMin) + t) / kFs;
        } else { per = std::max(0.0, best); gap++; f0 = lastF; voiced = false; }
    }
};

// The note finder's settings (sngCore mkSeg's o) and the key (Stay in key: project key root + scale as a 12-bit mask).
struct SegOpts {
    int on = 2, ch = 4, rel = 12, scoop = 18; double gate = -48, dev = .62, dip = 12, back = .75;
    bool snap = false; int root = 0; uint16_t mask = 0;
};

struct Ev { int k = 0; int p = 0, pw = 0, from = 0; double db = 0; };   // k: 0 on, 1 off, 2 retune (p, from)

// sngCore's mkSeg / segFrame / segClose / segNote, without allocation (bounded buffers; the page's lists never grow past them
// in practice: candidates are capped at 256 pitches, the note body at the last 600 as in the page).
struct Seg {
    static constexpr int kCand = 256, kBody = 600;
    SegOpts o;
    bool has = false; int cp = 0, cn = 0, csc = 0; double cc = 0;   // the sounding note: p, n frames, scoop count, centre
    double cr[5]; int crN = 0;                                       // its last five pitches
    double cb[kBody]; int cbN = 0, cbW = 0;                          // its body (after the scoop), ring
    bool kh = false; double kms[kCand]; int kN = 0; double kdb = 0;  // the candidate
    int unv = 0; double peak = -100, H[10]; int hN = 0; double tune = 0;
    Ev ev[4]; int evN = 0;
    double tmp[kBody > kCand ? kBody : kCand];

    void reset() { has = false; kh = false; kN = 0; unv = 0; peak = -100; hN = 0; tune = 0; evN = 0; crN = cbN = cbW = 0; csc = 0; }
    double med(const double* a, int n) {
        if (!n) return 0;
        std::memcpy(tmp, a, sizeof(double) * (size_t)n); std::sort(tmp, tmp + n);
        return (n & 1) ? tmp[n >> 1] : (tmp[n / 2 - 1] + tmp[n / 2]) / 2;
    }
    double medBody() {   // the ring in order does not matter for a median
        return med(cb, cbN);
    }
    bool inScale(int k) const { const int pc = (((k - o.root) % 12) + 12) % 12; return (o.mask >> pc) & 1; }
    int snapNote(double m, int prev) const {   // VXC.snap(m, root, scale, prev, .2)
        const double base = jsRound(m); double best = m, bd = 99;
        for (int k = (int)base - 7; k <= (int)base + 7; k++) if (inScale(k)) { const double dd = std::fabs(k - m); if (dd < bd) { bd = dd; best = k; } }
        if (prev > 0 && best != prev && inScale(prev) && std::fabs(m - prev) < 0.5 + 0.2) return prev;
        return (int)best;
    }
    int note(double m, int prev) const { m -= tune; return (o.snap && o.mask) ? snapNote(m, prev) : (int)jsRound(m); }
    void push(Ev e) { if (evN < 4) ev[evN++] = e; }
    void close() {
        if (!has) return;
        Ev e; e.k = 1; e.p = cp; e.pw = cbN >= 8 ? note(medBody(), cp) : cp; push(e);
        if (cn >= 25) {
            const double d = cc - tune - cp;
            if (std::fabs(d) < 0.5) tune += (cc - cp - tune) * 0.3;
            tune = std::max(-0.45, std::min(0.45, tune));
        }
        has = false;
    }
    void start(int p, double c, int n, const double* ms, int msN, bool body) {
        has = true; cp = p; cc = c; cn = n; csc = 0;
        crN = 0; for (int i = std::max(0, msN - 5); i < msN; i++) cr[crN++] = ms[i];
        cbN = cbW = 0; if (body) for (int i = std::max(0, msN - kBody); i < msN; i++) addBody(ms[i]);
    }
    void addBody(double m) { cb[cbW] = m; cbW = (cbW + 1) % kBody; if (cbN < kBody) cbN++; }
    void candNew(double m, double db) { kh = true; kN = 0; kms[kN++] = m; kdb = db; }
    void candAdd(double m) { if (kN < kCand) kms[kN++] = m; else { std::memmove(kms, kms + 1, sizeof(double) * (kCand - 1)); kms[kCand - 1] = m; } }
    // one 4 ms frame: m = the pitch (midi, 0 none), v voiced, db the level. Events in ev[0..evN).
    void frame(double m, bool v, double db) {
        evN = 0;
        const bool vo = v && db > o.gate && m > 0;
        if (vo) {
            const int gap = unv; unv = 0;
            if (hN == 10) { std::memmove(H, H + 1, sizeof(double) * 9); hN = 9; }
            H[hN++] = db;
            if (has) {
                double mn = H[0]; for (int i = 1; i < hN; i++) mn = std::min(mn, H[i]);
                peak = std::max(peak - 0.05, db);
                if ((gap >= 3 && cn >= o.on) || (db - mn >= o.dip && peak - mn >= o.dip && cn > 30)) { close(); peak = db; hN = 0; H[hN++] = db; }
            }
            if (!has) {
                if (kh && std::fabs(m - med(kms, kN)) <= 0.6) { candAdd(m); kdb = std::max(kdb, db); } else candNew(m, db);
                if (kN >= o.on) {
                    const double mk = med(kms, kN); const int p = note(mk, 0);
                    start(p, mk, kN, kms, kN, false); kh = false; peak = std::max(peak, db);
                    Ev e; e.k = 0; e.p = p; e.db = kdb; push(e);
                }
            } else {
                cn++; const double a = cn < 20 ? 1.0 / cn : 0.035; cc += (m - cc) * a;
                if (crN == 5) { std::memmove(cr, cr + 1, sizeof(double) * 4); crN = 4; }
                cr[crN++] = m;
                if (cn > o.scoop) addBody(m);
                if (cn <= o.scoop + o.ch) {   // a scoop: retune once the last 20 ms agree on another note
                    const double mr = med(cr, crN); const int rp = note(mr, cp);
                    if (rp != cp && std::fabs(mr - tune - rp) < 0.4) {
                        if (++csc >= o.ch) { Ev e; e.k = 2; e.p = rp; e.from = cp; push(e); cp = rp; cc = mr; csc = 0; }
                    } else csc = 0;
                    kh = false;
                } else if (std::fabs(m - cc) > o.dev) {
                    if (kh && std::fabs(m - med(kms, kN)) <= 0.5) candAdd(m); else candNew(m, db);
                    const double mm = med(kms, kN); const int np = note(mm, cp);
                    const int need = (std::abs(np - cp) % 12 == 0) ? o.ch * 2 : o.ch;
                    if (np != cp && kN >= need) {
                        if (cn - kN < o.scoop) { Ev e; e.k = 2; e.p = np; e.from = cp; push(e); cp = np; cc = mm; cn = kN; }
                        else { close(); start(np, mm, kN, kms, kN, true); Ev e; e.k = 0; e.p = np; e.db = db; push(e); }
                        kh = false;
                    }
                } else kh = false;
            }
        } else {
            kh = false; unv++;
            if (has && unv >= o.rel) { close(); peak = -100; hN = 0; }
        }
    }
    void end() { evN = 0; close(); kh = false; }
};

// The whole front: input samples in, notes and the Glide slide out.
struct Front {
    crx::Resampler16 rs; Tracker tr; Seg seg;
    bool low = true; double glide = 0, vel = 100; int oct = 0;
    int curP = -1, curQ = -1; double bend = 0; bool active = false;
    long long frames = 0; double sr = 0;
    void make(double rate) { sr = rate; rs.make(rate); tr.make(low); seg.reset(); }
    // new note finder settings (a changed Response, Gate, Release, key or Voice): what sounds ends first (emit)
    template <class E> void settings(const SegOpts& so, bool lowNotes, E&& emit, int off) {
        allOff(emit, off); seg.o = so; seg.reset(); if (lowNotes != low) { low = lowNotes; tr.setLow(low); }
    }
    double velOf(double db) const {   // sgdVel
        const double a = vel / 100;
        return std::max(.05, std::min(1.0, .85 * (1 - a) + a * std::max(.3, std::min(1.0, (db + 50) / 40))));
    }
    // emit(off, kind, pitch, value): kind 0 on (value = velocity 0..1), 1 off, 2 slide (value = semitones)
    template <class E> void noteOn(E& emit, int off, int p, double db) {
        const int q = std::max(0, std::min(127, p + 12 * oct));
        emit(off, 0, q, velOf(db)); curP = p; curQ = q; setBend(emit, off, 0, true);
    }
    template <class E> void noteOff(E& emit, int off) { if (curQ >= 0) emit(off, 1, curQ, 0.0); curP = curQ = -1; }
    template <class E> void setBend(E& emit, int off, double st, bool force) {
        st = std::max(-48.0, std::min(48.0, st));
        if (!force && std::fabs(st - bend) < .02) return;
        bend = st; emit(off, 2, 0, st);
    }
    template <class E> void allOff(E& emit, int off) { if (curQ >= 0) noteOff(emit, off); if (bend != 0) setBend(emit, off, 0, true); }
    // n input samples (mono, at the engine's rate)
    template <class E> void process(const float* x, int n, E&& emit) {
        active = true;
        for (int i = 0; i < n; i++) {
            rs.push(x[i], [&](float y) {
                if (!tr.push(y)) return;
                frames++;
                const double m = tr.voiced ? 69 + 12 * std::log2(tr.f0 / 440) : 0;
                seg.frame(m, tr.voiced, tr.db);
                for (int k = 0; k < seg.evN; k++) {
                    const Ev& e = seg.ev[k];
                    if (e.k == 0) noteOn(emit, i, e.p, e.db);
                    else if (e.k == 1) noteOff(emit, i);
                    else { noteOff(emit, i); noteOn(emit, i, e.p, tr.db); }
                }
                if (curQ >= 0 && tr.voiced && glide > 0) setBend(emit, i, (m - seg.tune - curP) * (glide / 100), false);
            });
        }
    }
    // the input stopped (Listen off, monitoring ended): everything off, ready to start clean
    template <class E> void stop(E&& emit) {
        allOff(emit, 0); rs.reset(); tr.reset(); seg.reset(); active = false; frames = 0;
    }
};

}  // namespace sng
}  // namespace al
