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
#pragma once
#include <cmath>
#include <string>
#include "../../dsp/al_dsp.h"
#include "device.h"

namespace al {
namespace flt {

using namespace al::dsp;

// ---- 2x up and down with a polyphase IIR halfband (two chains of first-order allpasses) ----
struct ApChain {
    double c[6] = {0}, x[6] = {0}, y[6] = {0}; int n = 0;
    double tick(double v) { for (int i = 0; i < n; i++) { const double o = c[i] * (v - y[i]) + x[i]; x[i] = v; y[i] = o; v = o; } return v; }
    void reset() { for (int i = 0; i < 6; i++) x[i] = y[i] = 0; }
    void flushAll() { for (int i = 0; i < n; i++) { x[i] = flush(x[i]); y[i] = flush(y[i]); } }
};
struct Half {
    ApChain a0, a1;
    Half() {
        static const double HB2[12] = {0.024632766055914156, 0.0939079931803703, 0.19572860180114765, 0.3147561373767702, 0.43678913138537423, 0.5515004677868941,
                                       0.6531485656966076, 0.7399029427099999, 0.8126528761623639, 0.873903643889726, 0.9270206247169374, 0.9758592958305158};
        for (int i = 0; i < 12; i++) { ApChain& a = i & 1 ? a1 : a0; a.c[a.n++] = HB2[i]; }
    }
    Half(const double* co, int nco) { for (int i = 0; i < nco && i < 12; i++) { ApChain& a = i & 1 ? a1 : a0; a.c[a.n++] = co[i]; } }
    void up(double x, double& o0, double& o1) { o0 = a0.tick(x); o1 = a1.tick(x); }
    double down(double a, double b) { return 0.5 * (a0.tick(b) + a1.tick(a)); }
    void reset() { a0.reset(); a1.reset(); }
    void flushAll() { a0.flushAll(); a1.flushAll(); }
};

// The halfband for the outer stage of 4x (task SE1, 23 Dec 2026): between 2x and 4x the sound sits in the lowest quarter
// of the band, so the filter may take half the band to fall: four all-passes in place of twelve, 116 dB down from 0.375 of
// the 4x rate (the part that would fold onto the sound), flat below 0.125. An elliptic polyphase pair after Valenzuela
// and Constantinides (1983), transition width 0.25.
struct HalfLite : Half {
    static const double* co() { static const double c[4] = {0.042454709865, 0.170739850497, 0.39331989319, 0.74571358872}; return c; }
    HalfLite() : Half(co(), 4) {}
};

// One sound up to 2x or 4x and down again, and the same turn of phase for a sound that stays at the sample rate (the dry
// side of a part-wet mix): the Saturate's scheme (task SE1) as one part, for the Drum Bus and the Glue's soft clip (task
// SE3). os is 1, 2 or 4; up() fills os samples, oldest first; down() takes them back; phase() is up and straight down.
struct Os24 {
    Half u, d, pu, pd; HalfLite u2, d2, pd2;
    void up(int os, double x, double* o) {
        if (os == 1) { o[0] = x; return; }
        double a, b; u.up(x, a, b);
        if (os == 2) { o[0] = a; o[1] = b; return; }
        u2.up(a, o[0], o[1]); u2.up(b, o[2], o[3]);
    }
    double down(int os, const double* o) {
        if (os == 1) return o[0];
        if (os == 2) return d.down(o[0], o[1]);
        const double q0 = d2.down(o[0], o[1]), q1 = d2.down(o[2], o[3]); return d.down(q0, q1);
    }
    double phase(int os, double x) {
        if (os == 1) return x;
        if (os == 2) return pd.a1.tick(pd.a0.tick(x));
        double a, b; pu.up(x, a, b);
        a = pd2.a1.tick(pd2.a0.tick(a)); b = pd2.a1.tick(pd2.a0.tick(b));
        return pd.down(a, b);
    }
    void reset() { u.reset(); d.reset(); pu.reset(); pd.reset(); u2.reset(); d2.reset(); pd2.reset(); }
    void flushAll() { u.flushAll(); d.flushAll(); pu.flushAll(); pd.flushAll(); u2.flushAll(); d2.flushAll(); pd2.flushAll(); }
};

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

enum Model { Ladder24 = 0, Diode24, Ms20, Svf12, Svf24, Comb, Formant, Bell };
enum Shape { LP = 0, BP, HP, Notch, Peak };

inline Svf::Mode svfMode(int m) { return m == BP ? Svf::BP : m == HP ? Svf::HP : m == Notch ? Svf::Notch : m == Peak ? Svf::Peak : Svf::LP; }
inline void copyCoef(Svf& d, const Svf& s) { d.g = s.g; d.k = s.k; d.a1 = s.a1; d.a2 = s.a2; d.a3 = s.a3; d.A = s.A; }

struct Chan {
    Ladder lad; Diode dio; Svf a, b, fm[5]; DelayLine cb; OnePole damp; Half up, dn;
    double fmg[5] = {0};
    void reset() { lad.reset(); dio.reset(); a.reset(); b.reset(); for (auto& f : fm) f.reset(); cb.reset(); damp.reset(); up.reset(); dn.reset(); }
};

// The core: set the targets (set*), then run(L, R, oL, oR, n, det) where det[i] is the cutoff's offset in cents (or null).
struct FCore {
    double sr, R = 0; int os = 2, model = Ladder24, mode = LP;
    Chan ch[2];
    Smoother lf, rs, dr, mx, og, vw;
    double cfc = -1, cr = -1, cv = -1, cdr = -1, comp = 1, cn = 1, d = 0.5, mu = 1, dw = 0;
    bool first = true;
    explicit FCore(double s) : sr(s) {
        for (Smoother* m : {&lf, &rs, &dr, &mx, &og, &vw}) m->setTime(8, sr);
        for (auto& c : ch) { c.cb.allocate((size_t)(2 * sr / 20 + 16)); c.damp.set(12000, 2 * sr); }
        setOs(2);
    }
    void setOs(int o) {
        o = o == 1 ? 1 : 2; if (o == os && R > 0) return;
        os = o; R = sr * os; for (auto& c : ch) { c.reset(); c.damp.set(12000, R); }
        cfc = -1; cdr = -1;
    }
    void setModel(int m, int md) {
        if (m != model) { model = m; for (auto& c : ch) { c.lad.reset(); c.dio.reset(); c.a.reset(); c.b.reset(); for (auto& f : c.fm) f.reset(); c.cb.reset(); } cfc = -1; }
        if (md != mode) { mode = md; cfc = -1; }
    }
    // freq Hz, res 0 .. 1.2, drive 0 .. 1, mix 0 .. 1, out dB, vowel 0 .. 4
    void targets(double freq, double res, double drive, double mix, double outDb, double vowel) {
        const double v[6] = {std::log(clampd(freq, 5, 24000)), clampd(res, 0, 1.2), clampd(drive, 0, 1), clampd(mix, 0, 1), dbToGain(clampd(outDb, -48, 48)), clampd(vowel, 0, 4)};
        Smoother* s[6] = {&lf, &rs, &dr, &mx, &og, &vw};
        for (int i = 0; i < 6; i++) { if (first) s[i]->snap(v[i]); else s[i]->set(v[i]); }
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
    double vw_tick() { return vw.tick(); }
    void flushTiny() { for (auto& c : ch) { c.up.flushAll(); c.dn.flushAll(); } }
};

inline int modelOf(const std::string& s) {
    if (s == "diode") return Diode24; if (s == "ms20") return Ms20; if (s == "svf12") return Svf12; if (s == "svf24") return Svf24;
    if (s == "comb") return Comb; if (s == "formant") return Formant; if (s == "bell") return Bell; return Ladder24;
}
inline int shapeOf(const std::string& s) { if (s == "bp") return BP; if (s == "hp") return HP; if (s == "notch") return Notch; if (s == "peak") return Peak; return LP; }
inline std::string strOf(const Params& p, const char* k, const char* d) { const JValue& v = p.at(k); return v.t == JValue::String ? v.s : std::string(d); }

// ---- Filter v2 ----
struct Filter2 : Processor {
    FCore core; bool dirty = true;
    explicit Filter2(RenderContext& c) : core(c.sampleRate) {}
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void targets() {
        core.setOs(strOf(p, "os", "2x") == "1x" ? 1 : 2);
        core.setModel(modelOf(strOf(p, "model", "ladder")), shapeOf(strOf(p, "mode", "lp")));
        core.targets(p.nnNum("freq", 1200), p.nnNum("res", 25) / 100, p.nnNum("drive", 0) / 100, p.nnNum("mix", 100) / 100, p.nnNum("out", 0), p.nnNum("vowel", 0));
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty) { targets(); dirty = false; }
        core.run(L, R, oL, oR, n, nullptr);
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
    explicit AutoFilter(RenderContext& c) : cx(c), core(c.sampleRate) { la.setTime(8, c.sampleRate); ea.setTime(8, c.sampleRate); det.assign(4096, 0); dsk = std::exp(-1 / (0.002 * c.sampleRate)); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    bool runsOnSilence() const override { return true; }   // the comb rings on, and a synced LFO keeps its place
    void targets() {
        const std::string ty = strOf(p, "type", "lp24");
        static const struct { const char* k; int m, md; } T[] = {{"lp12", Svf12, LP}, {"lp24", Svf24, LP}, {"hp12", Svf12, HP}, {"hp24", Svf24, HP}, {"bp", Svf12, BP},
            {"notch", Svf12, Notch}, {"peak", Bell, LP}, {"formant", Formant, LP}, {"comb", Comb, LP}, {"ladder", Ladder24, LP}, {"diode", Diode24, LP}, {"ms20", Ms20, LP}};
        int m = Svf24, md = LP; for (auto& t : T) if (ty == t.k) { m = t.m; md = t.md; }
        const double q = p.nnNum("res", 1.2); double r, fr = p.nnNum("freq", 1200);
        if (m == Comb) { const double g = clampd(q, -.95, .95); r = std::fabs(g) / .98; md = g < 0 ? Notch : LP; }
        else r = clampd(std::log(std::max(.5, q) / .5) / std::log(50.0), 0, 1);
        if (m == Formant) fr = fr * 1000 / 1200;
        // 2x is the standard, as in the Filter v2 (task SE2, 24 Dec 2026: the driven models fold back 50 dB less); the sample
        // rate only for light devices (p._sq 'classic' or 'eco', or an old song's own q 'classic')
        { const std::string sq = strOf(p, "_sq", ""); core.setOs(sq == "classic" || sq == "eco" || (sq.empty() && strOf(p, "q", "") == "classic") ? 1 : 2); }
        core.setModel(m, md);
        core.targets(fr, r, p.nnNum("drive", 0) / 100, p.nnNum("mix", 100) / 100, 0, p.nnNum("vowel", 1));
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
