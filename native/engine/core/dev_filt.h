// Filter v2 ('filter2') and the Auto Filter ('afilt') in the native engine (task NB FX, 2 Dec, run 39).
//
// Written fresh on the shared toolkit (native/dsp, streamline N1 N6) from the web versions (lane L's SND-1 sndFltCore and
// the Auto Filter's ND('afilt') in index.html): the same sound design, not bit for bit (N5: 'does it work' checks only).
// One core (FCore) runs both devices: models Ladder 24 (the toolkit's ZDF ladder, drive inside), Diode 24 (four one-poles
// with an asymmetric, high-passed feedback: thinner bass, squelchy resonance, 303 style), MS-20 12 (an SVF whose band
// state is soft-limited, so high resonance screams but stays bounded), SVF 12 and SVF 24 (Butterworth at resonance 0;
// low, band, high pass, notch, peak), Comb (a damped feedback delay at the cutoff's period, negative for 'notch'),
// Formant (five band passes on the classic vowel table, the cutoff shifts them) and Bell (+12 dB, the Auto Filter's Peak).
// Drive is a tanh in front (inside the ladders), its level made up by sqrt(2 d). 2x oversampling by a polyphase IIR
// halfband (the same coefficients as the web kit's HB2): no latency to report. Every knob glides (8 ms; cutoff on a log
// scale). The Auto Filter adds its LFO (sine, triangle, saw, square; free or synced: a synced LFO's phase comes from the
// song position, so a bounce and playback sweep alike) and its envelope follower, both in cents on the cutoff, and maps
// its types and Q onto the core as the web's sndAfMap does; Hi-Fi off (q 'classic' or none) runs the core at 1x.
// Four models more since 25 Dec 2026 (filter_models.h says what they are): One dial (one Type from low to notch, 'ty'; the Auto
// Filter has it too), Crunch and Switched ('dirt') and Ring in key ('mat', and the song's notes: song_notes.h). Their Drive is
// anti-aliased, "clean" (p._sq) runs them at 4x, and with Mix at 0 they hand on the sound untouched. The models before them give
// the same bits as before.
#pragma once
#include <cmath>
#include <string>
#include "../../dsp/al_dsp.h"
#include "../../dsp/al_halfband.h"   // Half, HalfLite, Os24
#include "device.h"
#include "filter_models.h"

namespace al {
namespace flt {

using namespace al::dsp;

// ---- Diode 24: four TPT one-poles, the feedback taken one sample late through a high pass and an asymmetric shaper ----
struct Diode {
    OnePole st[4]; OnePole hp; double y = 0, k = 0, drive = 0.5;
    void set(double fc, double res, double sr) {
        for (int i = 0; i < 4; i++) st[i].set(fc * (i == 0 ? 1.3 : 1.0), sr);   // the first pole a little higher: the diode ladder's uneven poles
        k = 4.6 * clampd(res, 0, 1.05);
        hp.set(120, sr);
    }
    void reset() { for (auto& s : st) s.reset(); hp.reset(); y = 0; }
    double tick(double x) {
        hp.tick(y);
        const double fb = sat::asym(k * hp.hp * 0.5, 0.2) * 2;
        double v = std::tanh((x - fb) * drive) / drive;
        for (auto& s : st) v = s.tick(v);
        return y = flush(v);
    }
};

// the five vowel formants (A E I O U): frequency, level dB, bandwidth (the classic table the web kit uses)
static const double kVow[5][15] = {
    {600, 1040, 2250, 2450, 2750, 0, -7, -9, -9, -20, 60, 70, 110, 120, 130},
    {400, 1620, 2400, 2800, 3100, 0, -12, -9, -12, -18, 40, 80, 100, 120, 120},
    {250, 1750, 2600, 3050, 3340, 0, -30, -16, -22, -28, 60, 90, 100, 120, 120},
    {400, 750, 2400, 2600, 2900, 0, -11, -21, -20, -40, 40, 80, 100, 120, 120},
    {350, 600, 2400, 2675, 2950, 0, -20, -32, -28, -36, 40, 80, 100, 120, 120}};

enum Model { Ladder24 = 0, Diode24, Ms20, Svf12, Svf24, Comb, Formant, Bell, OneDial, Crunched, Switched, RingKey };
enum Shape { LP = 0, BP, HP, Notch, Peak };

inline Svf::Mode svfMode(int m) { return m == BP ? Svf::BP : m == HP ? Svf::HP : m == Notch ? Svf::Notch : m == Peak ? Svf::Peak : Svf::LP; }
inline void copyCoef(Svf& d, const Svf& s) { d.g = s.g; d.k = s.k; d.a1 = s.a1; d.a2 = s.a2; d.a3 = s.a3; d.A = s.A; }

struct Chan {
    Ladder lad; Diode dio; Svf a, b, fm[5]; DelayLine cb; OnePole damp; Half up, dn;
    double fmg[5] = {0};
    // the models of 25 Dec 2026
    vfilt::Morph mo; vfilt::Crunch cr; vfilt::Switched sw; AdState ad; AdaaFlat fl; Os24 os; double late[8] = {};
    void fresh() { mo.reset(); cr.reset(); sw.reset(); ad = {}; fl.reset(); os.reset(); for (double& v : late) v = 0; }
    void reset() { fresh(); lad.reset(); dio.reset(); a.reset(); b.reset(); for (auto& f : fm) f.reset(); cb.reset(); damp.reset(); up.reset(); dn.reset(); }
};

// The core: set the targets (set*), then run(L, R, oL, oR, n, det) where det[i] is the cutoff's offset in cents (or null).
struct FCore {
    double sr, R = 0; int os = 2, model = Ladder24, mode = LP;
    Chan ch[2];
    Smoother lf, rs, dr, mx, og, vw;
    double cfc = -1, cr = -1, cv = -1, cdr = -1, comp = 1, cn = 1, d = 0.5, mu = 1, dw = 0;
    bool first = true;
    Smoother ty, di; vfilt::Morph::Coef cMo; vfilt::Crunch::Coef cCr; vfilt::Switched::Coef cSw; double cx = -1; int lateAt = 0;   // Type, Dirt
    explicit FCore(double s) : sr(s) {
        for (Smoother* m : {&lf, &rs, &dr, &mx, &og, &vw}) m->setTime(8, sr);
        ty.setTime(25, sr); di.setTime(25, sr);
        for (auto& c : ch) { c.cb.allocate((size_t)(2 * sr / 20 + 16)); c.damp.set(12000, 2 * sr); }
        setOs(2);
    }
    void setOs(int o) {
        o = o == 1 ? 1 : o == 4 && model >= OneDial ? 4 : 2;
        if (model >= OneDial && sr > 80000) o = std::max(1, o / 2);   // the song itself runs twice as fast
        if (o == os && R > 0) return;
        os = o; R = sr * os; for (auto& c : ch) { c.reset(); c.damp.set(12000, R); }
        cfc = -1; cdr = -1;
    }
    void setModel(int m, int md) {
        if (m != model) { model = m; for (auto& c : ch) { c.lad.reset(); c.dio.reset(); c.a.reset(); c.b.reset(); for (auto& f : c.fm) f.reset(); c.cb.reset(); c.fresh(); } cfc = -1; }
        if (md != mode) { mode = md; cfc = -1; }
    }
    // freq Hz, res 0 .. 1.2, drive 0 .. 1, mix 0 .. 1, out dB, vowel 0 .. 4
    void targets(double freq, double res, double drive, double mix, double outDb, double vowel, double type = 0, double dirt = 0) {
        const double v[6] = {std::log(clampd(freq, 5, 24000)), clampd(res, 0, 1.2), clampd(drive, 0, 1), clampd(mix, 0, 1), dbToGain(clampd(outDb, -48, 48)), clampd(vowel, 0, 4)};
        Smoother* s[6] = {&lf, &rs, &dr, &mx, &og, &vw};
        for (int i = 0; i < 6; i++) { if (first) s[i]->snap(v[i]); else s[i]->set(v[i]); }
        if (first) { ty.snap(clampd(type, 0, 1)); di.snap(clampd(dirt, 0, 1)); } else { ty.set(clampd(type, 0, 1)); di.set(clampd(dirt, 0, 1)); }
        first = false;
    }
    void coef(double fc, double r, double vw) {
        Chan& c0 = ch[0]; Chan& c1 = ch[1];
        switch (model) {
            case Ladder24: c0.lad.set(fc, r, R); c0.lad.comp = 1; c1.lad.G = c0.lad.G; c1.lad.g = c0.lad.g; c1.lad.k = c0.lad.k; c1.lad.comp = 1; break;
            case Diode24: c0.dio.set(fc, r, R); c1.dio.set(fc, r, R); comp = 1; break;   // the high-passed feedback keeps the bass: no make-up
            case Ms20: c0.a.set(fc, 0.5 * std::exp(r * std::log(40.0)), R); copyCoef(c1.a, c0.a); break;
            case Svf12: c0.a.set(fc, 0.5 * std::exp(r * std::log(50.0)), R); copyCoef(c1.a, c0.a); break;
            case Bell: c0.a.set(fc, 0.5 * std::exp(r * std::log(50.0)), R, Svf::Bell, 12); copyCoef(c1.a, c0.a); break;
            case Svf24:
                c0.a.set(fc, 0.5411961001461969, R); copyCoef(c1.a, c0.a);
                c0.b.set(fc, 1.3065629648763766 * std::exp(r * std::log(20.0)), R); copyCoef(c1.b, c0.b); break;
            case Comb: { const double fb = (mode == Notch ? -0.98 : 0.98) * std::min(r, 1.0); cn = 1 - std::fabs(fb); comp = fb; break; }
            case Formant: {
                const double sh = fc / 1000; int i = (int)std::floor(vw); if (i > 3) i = 3; const double t = vw - i;
                const double* A = kVow[i]; const double* B = kVow[i + 1];
                for (int j = 0; j < 5; j++) {
                    const double fq = (A[j] + (B[j] - A[j]) * t) * sh, dbv = A[j + 5] + (B[j + 5] - A[j + 5]) * t, bw = (A[j + 10] + (B[j + 10] - A[j + 10]) * t) * sh;
                    c0.fm[j].set(fq, fq / std::max(1.0, bw), R); copyCoef(c1.fm[j], c0.fm[j]);
                    c0.fmg[j] = c1.fmg[j] = dbToGain(dbv) * 1.6;
                }
                break;
            }
        }
    }
    double pre(double x) const { return dw > 0 ? x + dw * (std::tanh(d * x) / d - x) : x; }
    double tick1(Chan& c, double x, double fc) {
        switch (model) {
            case Ladder24: return c.lad.tick(x);
            case Diode24: return c.dio.tick(x) * comp;
            case Ms20: {
                c.a.tick(pre(x)); c.a.ic1 = 2 * std::tanh(0.5 * c.a.ic1);   // the band state soft-limited: the scream stays bounded
                return mode == BP ? c.a.bp * c.a.k : c.a.lp;
            }
            case Svf12: return c.a.tickMode(pre(x), svfMode(mode));
            case Svf24: { const Svf::Mode m = svfMode(mode); return c.b.tickMode(c.a.tickMode(pre(x), m), m); }
            case Bell: return c.a.tickMode(pre(x), Svf::Bell);
            case Comb: {
                const double D = clampd(R / std::max(20.0, fc), 2.0, (double)(c.cb.mask - 4));
                const double y = pre(x) + comp * c.damp.tick(c.cb.read(D));
                c.cb.push(sat::soft(y * 0.5) * 2);
                return y * cn;
            }
            case Formant: { const double xs = pre(x); double y = 0; for (int j = 0; j < 5; j++) y += c.fmg[j] * c.fm[j].tickMode(xs, Svf::BP); return y; }
        }
        return x;
    }
    void run(const float* L, const float* Rin, float* oL, float* oR, int n, const double* det) {
        if (model >= OneDial) { runNew(L, Rin, oL, oR, n, det); return; }
        const bool o2 = os == 2;
        for (int i = 0; i < n; i++) {
            const double l = lf.tick(), r0 = rs.tick(), dv = dr.tick(), m = mx.tick(), g = og.tick(), vw = vw_tick();
            double fc = std::exp(det ? l + det[i] * (0.6931471805599453 / 1200) : l);
            fc = clampd(fc, 5, std::min(R * 0.45, 20000.0));
            // resonance fades above 12 kHz (to a quarter at 20 kHz): a peak swept to the top of the band does not scream
            const double r = fc > 12000 ? r0 * std::max(0.25, (20000 - fc) / 8000) : r0;
            if (dv != cdr) {
                cdr = dv; d = 0.5 + 7.5 * dv; dw = std::min(1.0, dv * 20); mu = dw > 0 ? 1 + dw * (std::sqrt(d + d) - 1) : 1;
                const double ld = dw > 0 ? d : 0.5;
                for (auto& c : ch) { c.lad.setDrive(ld); c.dio.drive = ld; }
            }
            // the coefficients follow the cutoff every frame while it moves; the formant bank every 8th frame
            if (fc != cfc || r != cr || vw != cv) {
                if (model != Formant || cfc < 0 || (i & 7) == 0) { cfc = fc; cr = r; cv = vw; coef(fc, r, vw); }
            }
            const double in[2] = {L[i], Rin ? Rin[i] : L[i]};
            double y[2];
            for (int k = 0; k < 2; k++) {
                Chan& c = ch[k];
                if (o2) {
                    double a, b; c.up.up(in[k], a, b);
                    a = m * tick1(c, a, fc) + (1 - m) * a;
                    b = m * tick1(c, b, fc) + (1 - m) * b;
                    y[k] = c.dn.down(a, b);
                } else
                    y[k] = m * tick1(c, in[k], fc) + (1 - m) * in[k];
            }
            const double gm = g * mu;
            oL[i] = (float)(y[0] * gm); oR[i] = (float)(y[1] * gm);
        }
    }
    // the models of 25 Dec 2026
    void runNew(const float* L, const float* Rin, float* oL, float* oR, int n, const double* det) {
        const AdCurve& bend = vfilt::Curves::get().bend;
        for (int i = 0; i < n; i++) {
            const double l = lf.tick(), r = rs.tick(), dv = dr.tick(), m = mx.tick(), gm = og.tick(), x = model == OneDial ? ty.tick() : di.tick();
            const double fc = clampd(std::exp(det ? l + det[i] * (0.6931471805599453 / 1200) : l), 20, std::min(R * 0.45, 20000.0));
            if (dv != cdr) { cdr = dv; d = 0.5 + 7.5 * dv; dw = std::min(1.0, dv * 5); mu = dw > 0 ? 1 + dw * (std::sqrt(d + d) - 1) : 1; }
            if (fc != cfc || r != cr || x != cx) {
                if (model == OneDial) { const double q = vfilt::qOf(r); if (fc != cfc || r != cr) cMo.tune(fc, q, R); cMo.type(x, q); }
                else if (model == Crunched) cCr.set(fc, r, x, R);
                else cSw.set(fc, r, x, R);
                cfc = fc; cr = r; cx = x;
            }
            const double in[2] = {L[i], Rin ? Rin[i] : L[i]};
            const double raw = m < .02 ? 1 - m * 50 : 0;   // close to Mix 0 the dry side is the sound itself, not the one that went up and down
            for (int k = 0; k < 2; k++) {
                Chan& c = ch[k]; double b[4]; c.os.up(os, in[k], b);
                for (int j = 0; j < os; j++) {
                    double v = b[j], dry = v;
                    if (dw > 0) { v += dw * (c.fl.tick(bend.tick(c.ad, d * v)) / d - v); }
                    if (model == Switched) { const int a = (lateAt + j) & 7; const double old = c.late[(a + 8 - vfilt::Switched::kLate) & 7]; c.late[a] = dry; dry = old; }   // as late as the steps are
                    v = model == OneDial ? c.mo.tick(cMo, v) : model == Crunched ? c.cr.tick(cCr, v) : c.sw.tick(cSw, v);
                    b[j] = m * v * mu + (1 - m) * dry;
                }
                double y = c.os.down(os, b);
                if (raw > 0) y += raw * (in[k] - y);
                (k ? oR : oL)[i] = (float)(y * gm);
            }
            lateAt = (lateAt + os) & 7;
        }
    }
    double vw_tick() { return vw.tick(); }
    void flushTiny() { for (auto& c : ch) { c.up.flushAll(); c.dn.flushAll(); c.os.flushAll(); c.fl.flushAll(); } }
};

inline int modelOf(const std::string& s) {
    if (s == "diode") return Diode24; if (s == "ms20") return Ms20; if (s == "svf12") return Svf12; if (s == "svf24") return Svf24;
    if (s == "comb") return Comb; if (s == "formant") return Formant; if (s == "bell") return Bell;
    if (s == "dial") return OneDial; if (s == "crunch") return Crunched; if (s == "switched") return Switched; if (s == "ring") return RingKey; return Ladder24;
}
inline int shapeOf(const std::string& s) { if (s == "bp") return BP; if (s == "hp") return HP; if (s == "notch") return Notch; if (s == "peak") return Peak; return LP; }
inline std::string strOf(const Params& p, const char* k, const char* d) { const JValue& v = p.at(k); return v.t == JValue::String ? v.s : std::string(d); }

// ---- Filter v2 ----
struct Filter2 : Processor {
    RenderContext& cx; FCore core; bool dirty = true;
    // Ring in key
    vfilt::Ring ring[2]; SongNotes key; double rg = -1, mt = 0; int notes = -1, pos = 0; bool freeKey = false;
    explicit Filter2(RenderContext& c) : cx(c), core(c.sampleRate) { vfilt::Curves::get(); vfilt::Switched::Table::get(); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void targets() {
        const int m = modelOf(strOf(p, "model", "ladder")); const std::string sq = strOf(p, "_sq", "");
        if (m == RingKey && core.model != RingKey) { for (auto& r : ring) r.reset(); pos = 0; notes = -1; }
        if (m == RingKey) { key.read(p); freeKey = strOf(p, "src", "song") == "off"; }
        core.setModel(m, shapeOf(strOf(p, "mode", "lp")));
        core.setOs(strOf(p, "os", "2x") == "1x" ? 1 : m >= OneDial && (sq == "classic" || sq == "eco") ? 1 : sq == "clean" ? 4 : 2);
        core.targets(p.nnNum("freq", 1200), p.nnNum("res", 25) / 100, p.nnNum("drive", 0) / 100, p.nnNum("mix", 100) / 100, p.nnNum("out", 0), p.nnNum("vowel", 0), p.nnNum("ty", 0) / 100, p.nnNum("dirt", 50) / 100);
    }
    // the plate rings at the song's rate: nothing in it bends the sound
    void ringOn(const float* L, const float* R, float* oL, float* oR, int n) {
        constexpr int kStep = vfilt::Ring::kStep; const double sr = cx.sampleRate;
        const double bps = (double(cx.bpm) > 1 ? double(cx.bpm) : 120) / (60 * sr), beat = double(cx.beat0) + (winStart + winOff) * bps;
        for (int i = 0; i < n;) {
            if (pos == 0) {
                const double rTo = clampd(p.nnNum("res", 25) / 100, 0, 1), mTo = clampd(p.nnNum("mat", 0) / 100, 0, 1), c = 1 - std::exp(-kStep / (.015 * sr));
                bool moved = rg < 0; if (rg < 0) { rg = rTo; mt = mTo; }
                if (rg != rTo) { rg = std::fabs(rTo - rg) < 1e-4 ? rTo : rg + (rTo - rg) * c; moved = true; }
                if (mt != mTo) { mt = std::fabs(mTo - mt) < 1e-4 ? mTo : mt + (mTo - mt) * c; moved = true; }
                if (notes < 0 || RenderContext::rolling()) notes = key.at(beat + i * bps);   // standing still it keeps the last chord
                for (auto& r : ring) r.tune(std::exp(core.lf.v), rg, mt, (uint16_t)notes, freeKey, sr, moved);
                tell();
            }
            const int m = std::min(n - i, kStep - pos); double a[kStep], w[2][kStep] = {}, no[kStep] = {};
            for (int k = 0; k < 2; k++) { const float* s = k && R ? R : L; for (int j = 0; j < m; j++) a[j] = s[i + j]; ring[k].run(a, w[k], no, m, kStep - pos); }
            for (int j = 0; j < m; j++) {
                core.lf.tick(); const double x = core.mx.tick(), g = core.og.tick(), l = L[i + j], r = R ? R[i + j] : L[i + j];
                oL[i + j] = (float)((x * w[0][j] + (1 - x) * l) * g); oR[i + j] = (float)((x * w[1][j] + (1 - x) * r) * g);
            }
            i += m; pos = (pos + m) % kStep;
        }
    }
    // what the picture shows of the plate: its 32 notes (MIDI), then how loud each one sounds
    float rep[2 * vfilt::Ring::kTones] = {}; uint32_t reps = 0; double since = 0;
    int drRead(float* o, uint32_t& seq) const override {
        if (core.model != RingKey) return 0;
        seq = reps; for (int i = 0; i < 2 * vfilt::Ring::kTones; i++) o[i] = rep[i];
        return 2 * vfilt::Ring::kTones;
    }
    void tell() {
        if ((since += vfilt::Ring::kStep) < cx.sampleRate / 60) return;
        since = 0; reps++;
        for (int i = 0; i < vfilt::Ring::kTones; i++) { rep[i] = (float)ring[0].at[i]; rep[vfilt::Ring::kTones + i] = (float)std::sqrt(std::max(ring[0].loud(i), ring[1].loud(i))); }
    }
    bool runsOnSilence() const override { return core.model == RingKey; }   // it rings on
    double tailSleepSec() const override { return core.model == RingKey ? 3 : 0; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty) { targets(); dirty = false; }
        if (core.model == RingKey) ringOn(L, R, oL, oR, n);
        else core.run(L, R, oL, oR, n, nullptr);
    }
    void flushTiny() override { core.flushTiny(); }
};

// the note lengths of the app's rate sync (SDIV in index.html), in beats; 0 = free
inline double syncBeats(const std::string& s) {
    static const struct { const char* k; double v; } T[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1.0 / 3}, {"1/8", .5},
        {"1/8 dotted", .75}, {"1/4 triplet", 2.0 / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}};
    for (auto& t : T) if (s == t.k) return t.v;
    return 0;
}

// ---- Auto Filter ----
struct AutoFilter : Processor {
    RenderContext& cx; FCore core; Svf envLp; Smoother la, ea; std::vector<double> det;
    double ph = 0, rate = .5, beats = 0, envF = -1, lastCents = 0, dsm = 0, dsk = 0; int shape = 0; bool dirty = true, firstPh = true;
    explicit AutoFilter(RenderContext& c) : cx(c), core(c.sampleRate) { vfilt::Curves::get(); la.setTime(8, c.sampleRate); ea.setTime(8, c.sampleRate); det.assign(4096, 0); dsk = std::exp(-1 / (0.002 * c.sampleRate)); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    bool runsOnSilence() const override { return true; }   // the comb rings on, and a synced LFO keeps its place
    void targets() {
        const std::string ty = strOf(p, "type", "lp24");
        static const struct { const char* k; int m, md; } T[] = {{"lp12", Svf12, LP}, {"lp24", Svf24, LP}, {"hp12", Svf12, HP}, {"hp24", Svf24, HP}, {"bp", Svf12, BP},
            {"notch", Svf12, Notch}, {"peak", Bell, LP}, {"formant", Formant, LP}, {"comb", Comb, LP}, {"ladder", Ladder24, LP}, {"diode", Diode24, LP}, {"ms20", Ms20, LP}, {"dial", OneDial, LP}};
        int m = Svf24, md = LP; for (auto& t : T) if (ty == t.k) { m = t.m; md = t.md; }
        const double q = p.nnNum("res", 1.2); double r, fr = p.nnNum("freq", 1200);
        if (m == Comb) { const double g = clampd(q, -.95, .95); r = std::fabs(g) / .98; md = g < 0 ? Notch : LP; }
        else r = clampd(std::log(std::max(.5, q) / .5) / std::log(50.0), 0, 1);
        if (m == Formant) fr = fr * 1000 / 1200;
        // 2x is the standard, as in the Filter v2 (task SE2, 24 Dec 2026: the driven models fold back 50 dB less); the sample
        // rate only for light devices (p._sq 'classic' or 'eco', or an old song's own q 'classic')
        { const std::string sq = strOf(p, "_sq", ""); core.setOs(sq == "classic" || sq == "eco" || (sq.empty() && strOf(p, "q", "") == "classic") ? 1 : sq == "clean" ? 4 : 2); }
        core.setModel(m, md);
        core.targets(fr, r, p.nnNum("drive", 0) / 100, p.nnNum("mix", 100) / 100, p.nnNum("out", 0), p.nnNum("vowel", 1), p.nnNum("ty", 0) / 100);
        const double lamt = clampd(p.nnNum("lamt", 0), 0, 100) / 100 * 4800, env = clampd(p.nnNum("env", 0), -100, 100) / 100 * 4800 * 3.5;
        if (firstPh) { la.snap(lamt); ea.snap(env); } else { la.set(lamt); ea.set(env); }
        beats = syncBeats(strOf(p, "lsync", "free"));
        rate = clampd(p.nnNum("lrate", .5), .001, 40);
        const std::string sh = strOf(p, "lshape", "sine");
        shape = sh == "triangle" ? 1 : sh == "sawtooth" ? 2 : sh == "square" ? 3 : 0;
        const double fe = clampd(700 / std::max(10.0, p.nnNum("erel", 120)) * 10, 1, 80);
        if (fe != envF) { envF = fe; envLp.set(fe, .7071, cx.sampleRate); }
    }
    double lfoAt(double x) const {
        switch (shape) {
            case 1: return 1 - 4 * std::fabs(x + .25 - std::floor(x + .25) - .5);   // triangle, in phase with the sine
            case 2: return 2 * x - 1;                                              // saw up
            case 3: return x < .5 ? 1 : -1;                                        // square
        }
        return std::sin(kTau * x);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty) { targets(); dirty = false; }
        const double sr = cx.sampleRate;
        if ((int)det.size() < n) det.assign(n, 0);   // only for calls longer than 4096 (offline renders)
        const double bpm = std::max(20.0, double(cx.bpm));
        if (beats > 0) {   // synced: the phase is the song position over the note length
            const double b = double(cx.beat0) + ((double)cx.currentFrame) / sr * bpm / 60;
            ph = b / beats - std::floor(b / beats);
        } else if (firstPh) ph = std::fmod(cx.currentTime() * rate, 1.0);
        firstPh = false;
        const double inc = beats > 0 ? bpm / 60 / beats / sr : rate / sr;
        for (int i = 0; i < n; i++) {
            const double lv = lfoAt(ph); ph += inc; if (ph >= 1) ph -= 1;
            const double e = envLp.tickMode(0.5 * (std::fabs(L[i]) + std::fabs(R ? R[i] : L[i])), Svf::LP);
            dsm = dsk * dsm + (1 - dsk) * clampd(lv * la.tick() + e * ea.tick(), -12000, 12000);   // 2 ms: square and saw edges do not click
            det[i] = dsm;
        }
        lastCents = n ? det[n - 1] : lastCents;
        core.run(L, R, oL, oR, n, det.data());
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"ph", ph}, {"cents", lastCents}}; }
    void flushTiny() override { core.flushTiny(); }
};

}  // namespace flt
}  // namespace al
