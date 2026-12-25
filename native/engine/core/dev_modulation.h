// The modulation and time family of the web engine's worklets, ported statement by statement (task NB-N3c):
//   chorus -> 'al-chorus' (Cho), imager -> 'al-imager' (Img with Sp4), fshift -> 'al-fshift' (FSh),
//   vocoder -> 'al-voc' (Voc), tstop -> 'al-tstop' (Tps)
// Source: WLSRC in index.html (v0.230, the same text as v0.229). Same rules as dev_dynamics.h: JavaScript numbers
// are doubles, Float32Array elements are floats, the JavaScript order of operations, no fused multiply-add.
// flushTiny() lists what the bundle's dnFlush reaches: own numbers, plain number arrays and Float64Arrays up to
// 64 long (nested up to 5 levels); not Float32Arrays and not longer arrays (FSh's 126-long buffers are not reached).
#pragma once
#include <array>
#include <string>
#include <vector>
#include "device.h"
#include "kglide.h"
#include "../../dsp/al_fracdelay.h"
#include "tape_read.h"

namespace al {
namespace mod {
using namespace js;

// ---------- chorus / flanger / ensemble ----------
// the app's SDIV (index.html): a Rate sync note length in beats; 0 = free
inline double cho_sdiv(const std::string& s) {
    static const struct { const char* k; double b; } T[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1.0 / 3}, {"1/8", .5},
        {"1/8 dotted", .75}, {"1/4 triplet", 2.0 / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}};
    for (const auto& t : T) if (s == t.k) return t.b;
    return 0;
}
// task SE1 (23 Dec 2026): written again for the native engine; the settings, the modes and the modulation are the old
// ones, sample for sample in time. What changed:
//   - the delay is read with dsp::fracRead (a 12-tap windowed sinc) in place of a straight line between two samples,
//     which dulled the treble as the delay swept (5 dB at 15 kHz half way between two samples);
//   - Delay, Depth and Feedback glide (20 ms) and so does Width, so a knob or a lane no longer steps the delay time;
//   - the sine of each voice comes from one turning pointer per sample (no sine call per voice and channel), the phases
//     wrap without a division: about a quarter of the processor time;
//   - the lines are sized for the sample rate (8192 frames were 43 ms at 192 kHz, under the 30 ms Delay plus its swing
//     only just) and a mode with fewer voices clears the lines it leaves.
struct Cho : Processor {
    double sr;
    int M = 8192, mask = 8191;
    std::vector<float> ln[4][2];
    int w = 0, lastV = 0;
    double ph = 0, ph2 = 0, fbv[4][2] = {{0, 0}, {0, 0}, {0, 0}, {0, 0}}, hp[2] = {0, 0}, lp[2] = {0, 0}, c = 0;
    KGlide kgM, kgB, kgR, kgF, kgW;   // Mix (10 ms); Delay, its swing, Feedback, Width (20 ms)
    RenderContext& cx;   // task NB (GEM's Chorus note, 8 Dec): Rate sync follows the song's tempo
    const dsp::FracKernel& K;
    explicit Cho(RenderContext& ctx) : sr(ctx.sampleRate), cx(ctx), K(dsp::FracKernel::get()) {
        while (M < (int)(sr * .09) + 64) M <<= 1;   // Delay up to 30 ms plus its swing, with room for the read
        mask = M - 1;
        for (auto& v : ln) for (auto& x : v) x.assign(M, 0.f);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const std::string mode = p.orStr("mode", "chorus");
        const bool fl = mode == "flanger", ens = mode == "ensemble", dim = mode == "dimension";
        const int V = fl ? 1 : ens ? 3 : dim ? 4 : 2;
        if (V != lastV) {   // the lines a mode did not write hold sound from before: silence, not an old echo
            for (int v = lastV ? std::min(V, lastV) : 4; v < 4; v++) for (int ch = 0; ch < 2; ch++) { std::fill(ln[v][ch].begin(), ln[v][ch].end(), 0.f); fbv[v][ch] = 0; }
            lastV = V;
        }
        // task NB (GEM's Chorus note, 8 Dec): a Rate sync other than 'free' sets the rate from the note length and the
        // song's tempo (the page's 1/(SDIV[sync]*60/bpm)), so the synced presets lock to the beat in 421Thalamus too
        const double syb = cho_sdiv(p.orStr("sync", "free")), cbpm = double(cx.bpm) > 1 ? double(cx.bpm) : 120;
        const double rate = syb > 0 ? cbpm / 60 / syb : std::max(.01, p.orNum("rate", .6)), dph = rate / sr, dm = std::max(0.0, p.orNum("depth", 0)) / 100,
                     bdT = std::max(.3, p.orNum("delay", 8)), fbT = p.orNum("fb", 0) / 100 * (fl ? 1 : .5),
                     widT = std::max(0.0, std::min(1.0, p.nnNum("width", 80) / 100)), mixT = p.nnNum("mix", 50) / 100,   // task NB knob glides
                     hpc = 1 - js::exp(-TAU * p.orNum("lowcut", 20) / sr),
                     lpc = 1 - js::exp(-TAU * std::min(sr * .45, p.orNum("highcut", 20000)) / sr);
        const bool tri = p.is("shape", "triangle");
        static const double OE[4] = {0, 1.0 / 3, 2.0 / 3, 0}, OD[4] = {0, .25, .5, .75}, OF[4] = {0, 0, 0, 0}, OC[4] = {0, .5, 0, 0};
        const double* off = ens ? OE : dim ? OD : fl ? OF : OC;
        const double rangeT = fl ? std::min(bdT * .92, bdT * dm) : dim ? bdT * .18 * dm : std::min(bdT * .9, dm * std::min(bdT * .6, 8.0));
        kgM.rate(sr); kgB.rate(sr, 20); kgR.rate(sr, 20); kgF.rate(sr, 20); kgW.rate(sr, 20);
        // the two pointers: (sin, cos) of the phases now, turned by the step every sample (set again each block, so they never drift)
        const double rs = js::sin(TAU * dph), rc = js::cos(TAU * dph), rs2 = js::sin(TAU * dph * .37), rc2 = js::cos(TAU * dph * .37);
        double S = js::sin(TAU * ph), C = js::cos(TAU * ph), S2 = js::sin(TAU * ph2), C2 = js::cos(TAU * ph2);
        // each voice's place on the circle: sin(a + b) = sin a cos b + cos a sin b
        double vc[4], vs[4];
        for (int v = 0; v < V; v++) { vc[v] = js::cos(TAU * off[v]); vs[v] = js::sin(TAU * off[v]); }
        double wc = 1, wsn = 0, wLast = -1;
        const double norm = fl ? 1 : 1 / std::sqrt((double)V), msr = sr / 1000, dMax = (double)(M - 16);
        for (int i = 0; i < n; i++) {
            const double mix = kgM.step(mixT), bd = kgB.step(bdT), range = kgR.step(rangeT), fb = kgF.step(fbT), wid = kgW.step(widT);
            ph += dph; if (ph >= 1) ph -= 1;
            ph2 += dph * .37; if (ph2 >= 1) ph2 -= 1;
            { const double t = S * rc + C * rs; C = C * rc - S * rs; S = t; }
            { const double t = S2 * rc2 + C2 * rs2; C2 = C2 * rc2 - S2 * rs2; S2 = t; }
            if (wid != wLast) { wLast = wid; wc = js::cos(TAU * wid * .5); wsn = js::sin(TAU * wid * .5); }
            const double ins[2] = {(double)L[i], (double)R[i]};
            double o[2] = {0, 0};
            for (int v = 0; v < V; v++) {
                const double sv = S * vc[v] + C * vs[v], cv = C * vc[v] - S * vs[v];   // this voice's sine and cosine, left
                const double s2 = ens ? S2 * vc[v] + C2 * vs[v] : 0;
                for (int ch = 0; ch < 2; ch++) {
                    double s;
                    if (tri) {
                        double pp = ph + off[v] + (ch ? wid * .5 : 0) + .25; pp -= (double)(int)pp;
                        s = 1 - 4 * std::fabs(pp - .5);
                    } else s = ch ? sv * wc + cv * wsn : sv;
                    double d = (bd + range * (s * .75 + s2 * .25)) * msr;
                    if (d > dMax) d = dMax;
                    float* l = ln[v][ch].data();
                    const double in = ins[ch] + fbv[v][ch] * fb;
                    l[w] = (in < 1e-20 && in > -1e-20) ? 0.f : (float)in;   // written first: the newest sample is this one
                    const double y = dsp::fracRead(K, l, mask, w, d);
                    fbv[v][ch] = y;
                    o[ch] += y * norm;
                }
            }
            for (int ch = 0; ch < 2; ch++) {
                hp[ch] += hpc * (o[ch] - hp[ch]);
                double y = o[ch] - hp[ch];
                lp[ch] += lpc * (y - lp[ch]);
                y = lp[ch];
                (ch ? oR : oL)[i] = f32(ins[ch] * (1 - mix * .5) + y * mix);
            }
            w = (w + 1) & mask;
        }
        c += n;
        if (c >= 1024) c = 0;
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"ph", ph}}; }
    void flushTiny() override {
        z(ph); z(ph2); z(c);
        for (auto& a : fbv) { z(a[0]); z(a[1]); }
        z(hp[0]); z(hp[1]); z(lp[0]); z(lp[1]);
    }
};

// ---------- stereo imager: 4-band LR4, per-band width ----------
struct Sp4 {
    struct K { double b0, b1, b2, a1, a2; };
    double z[8][2] = {};
    double lo = 0, hi = 0;
    static K coef(bool t, double f, double sr) {
        const double w = TAU * f / sr, c = js::cos(w), s = js::sin(w), al = s / (2 * .70710678), a0 = 1 + al;
        K k;
        if (t) { k.b0 = (1 + c) / 2 / a0; k.b1 = -(1 + c) / a0; k.b2 = (1 + c) / 2 / a0; }
        else { k.b0 = (1 - c) / 2 / a0; k.b1 = (1 - c) / a0; k.b2 = (1 - c) / 2 / a0; }
        k.a1 = -2 * c / a0;
        k.a2 = (1 - al) / a0;
        return k;
    }
    static double bq(const K& k, double x, double* zz) {
        const double y = k.b0 * x + zz[0];
        zz[0] = k.b1 * x - k.a1 * y + zz[1];
        zz[1] = k.b2 * x - k.a2 * y;
        return y;
    }
    void run(int ch, double x, const K& kl, const K& kh) {
        const int o = ch * 4;
        lo = bq(kl, bq(kl, x, z[o]), z[o + 1]);
        hi = bq(kh, bq(kh, x, z[o + 2]), z[o + 3]);
    }
    double ap(int ch, double x, const K& kl, const K& kh) { run(ch, x, kl, kh); return lo + hi; }
    void flush() { for (auto& a : z) { Processor::z(a[0]); Processor::z(a[1]); } Processor::z(lo); Processor::z(hi); }
};

struct Img : Processor {
    double sr;
    Sp4 s2, s1, s3, a3[2], a1[2];
    bool haveK = false;
    int xp = -1;
    Sp4::K l1, h1, l2, h2, l3, h3;
    double xf[3] = {120, 1000, 6000}, xl[3] = {NAN, NAN, NAN};
    bool xSettled() const { for (int b = 0; b < 3; b++) if (!(xl[b] != xl[b]) && !kgF[b].settled(xl[b])) return false; return true; }
    void xStep() {
        double f[3];
        for (int b = 0; b < 3; b++) {
            kgF[b].rate(sr / 16, 20);
            if (xl[b] != xl[b]) f[b] = xf[b];
            else { const double v = kgF[b].step(xl[b]); f[b] = kgF[b].settled(xl[b]) ? xf[b] : std::exp(v); }
        }
        l1 = Sp4::coef(false, f[0], sr); h1 = Sp4::coef(true, f[0], sr);
        l2 = Sp4::coef(false, f[1], sr); h2 = Sp4::coef(true, f[1], sr);
        l3 = Sp4::coef(false, f[2], sr); h3 = Sp4::coef(true, f[2], sr);
        haveK = true;
    }
    double w[4] = {0, 0, 0, 0}, bl[4] = {0, 0, 0, 0}, br[4] = {0, 0, 0, 0};
    KGlide kgM, kgS, kgO, kgW[4], kgF[3];   // task NB knob glides: mg, sg, out, w1-w4 per sample; x1-x3 per block
    explicit Img(RenderContext& ctx) : sr(ctx.sampleRate) {}
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        // task NB knob glides: the crossovers glide in log frequency (about 20 ms, the coefficients worked out again every 16 frames while they move)
        if (xp != pv || !haveK) {
            xp = pv;
            xf[0] = js::max(30, p.orNum("x1", 120)); xf[1] = js::max(xf[0] * 1.3, p.orNum("x2", 1000)); xf[2] = js::max(xf[1] * 1.3, p.orNum("x3", 6000));
            for (int b = 0; b < 3; b++) xl[b] = std::isfinite(xf[b]) && xf[b] > 0 ? std::log(xf[b]) : NAN;
        }
        if (!haveK) xStep();
        const int sol = js::toInt32(p.num("solo"));
        const double gmT = dB(p.orNum("mg", 0)), gsT = dB(p.orNum("sg", 0)), goT = dB(p.orNum("out", 0));
        double wT[4] = {p.nnNum("w1", 100) / 100, p.nnNum("w2", 100) / 100, p.nnNum("w3", 100) / 100, p.nnNum("w4", 100) / 100};
        if (p.truthy("bmono")) wT[0] = 0;
        kgM.rate(sr); kgS.rate(sr); kgO.rate(sr); for (auto& g : kgW) g.rate(sr);
        for (int i = 0; i < n; i++) {
            if ((i & 15) == 0 && !xSettled()) xStep();
            const double gm = kgM.step(gmT), gs = kgS.step(gsT), go = kgO.step(goT);
            for (int b = 0; b < 4; b++) w[b] = kgW[b].step(wT[b]);
            for (int c = 0; c < 2; c++) {
                const double xx = c ? R[i] : L[i];
                s2.run(c, xx, l2, h2);
                const double lo = s2.lo, hi = s2.hi;
                s1.run(c, lo, l1, h1);
                double b1 = s1.lo, b2 = s1.hi;
                s3.run(c, hi, l3, h3);
                double b3 = s3.lo, b4 = s3.hi;
                b1 = a3[0].ap(c, b1, l3, h3); b2 = a3[1].ap(c, b2, l3, h3); b3 = a1[0].ap(c, b3, l1, h1); b4 = a1[1].ap(c, b4, l1, h1);
                double* t = c ? br : bl;
                t[0] = b1; t[1] = b2; t[2] = b3; t[3] = b4;
            }
            double oL1 = 0, oR1 = 0;
            for (int b = 0; b < 4; b++) {
                const double l = bl[b], r = br[b], m = (l + r) * .5, s = (l - r) * .5;
                if (sol && sol != b + 1) continue;
                const double m2 = m * gm, sv = s * w[b] * gs;
                oL1 += m2 + sv;
                oR1 += m2 - sv;
            }
            oL[i] = f32(oL1 * go); oR[i] = f32(oR1 * go);
        }
        // (the band and output correlation meters of the worklet are not ported yet; they do not touch the sound)
    }
    void flushTiny() override {
        s2.flush(); s1.flush(); s3.flush(); a3[0].flush(); a3[1].flush(); a1[0].flush(); a1[1].flush();
        for (int i = 0; i < 4; i++) { z(w[i]); z(bl[i]); z(br[i]); }
    }
};

// ---------- frequency shifter / ring modulator ----------
struct FSh : Processor {
    double sr;
    static constexpr int N = 63;
    double h[N];
    std::vector<double> buf[2];
    int w = 0;
    double ph = 0, lf = 0, fbv[2] = {0, 0}, c = 0;
    KGlide kgM, kgF, kgO;   // task NB knob glides: Mix, Feedback, Out
    explicit FSh(RenderContext& ctx) : sr(ctx.sampleRate) {
        for (int i = 0; i < N; i++) {
            const double k = i - (N - 1) / 2.0;
            h[i] = (k == 0 || std::fmod(k, 2.0) == 0) ? 0
                 : 2 / (PI * k) * (.42 - .5 * js::cos(TAU * i / (N - 1)) + .08 * js::cos(2 * TAU * i / (N - 1)));
        }
        buf[0].assign(N * 2, 0); buf[1].assign(N * 2, 0);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double mixT = p.nnNum("mix", 100) / 100, fbT = p.orNum("fb", 0) / 100;   // task NB knob glides
        const bool ring = p.is("mode", "ring"), both = p.is("mode", "both"), down = p.is("dir", "down");
        const double goT = dB(p.orNum("out", 0)), lr = p.orNum("lfoRate", 0), ld = p.orNum("lfoDepth", 0), shift = p.orNum("shift", 0);
        const int dly = (N - 1) / 2;
        kgM.rate(sr); kgF.rate(sr); kgO.rate(sr);
        for (int i = 0; i < n; i++) {
            const double mix = kgM.step(mixT), fb = kgF.step(fbT), go = kgO.step(goT);
            lf = std::fmod(lf + lr / sr, 1.0);
            const double sh = shift + js::sin(TAU * lf) * ld;
            ph = std::fmod(ph + sh / sr, 1.0);
            const double cs = js::cos(TAU * ph), sn = js::sin(TAU * ph);
            const double ins[2] = {(double)L[i], (double)R[i]};
            for (int ch = 0; ch < 2; ch++) {
                std::vector<double>& bf = buf[ch];
                const double xin = ins[ch] + fbv[ch] * fb;
                bf[w] = xin; bf[w + N] = xin;
                double im = 0;
                const int base = w + N;
                for (int k = 0; k < N; k++) im += h[k] * bf[base - k];
                const double re = bf[base - dly];
                double y;
                if (ring) y = xin * js::cos(TAU * ph);
                else {
                    y = down ? re * cs + im * sn : re * cs - im * sn;
                    if (both) y = (y + xin * cs) * .7;
                }
                fbv[ch] = y;
                (ch ? oR : oL)[i] = f32((ins[ch] * (1 - mix) + y * mix) * go);
            }
            w = (w + 1) % N;
        }
    }
    void flushTiny() override { for (double& v : h) z(v); z(ph); z(lf); z(fbv[0]); z(fbv[1]); z(c); }
};

// ---------- vocoder ----------
struct Voc : Processor {
    double sr;
    RenderContext* ctx;
    int nb = 0;
    double phArr[6] = {0, 0, 0, 0, 0, 0}, nzField = 0, c = 0, lp = 0, hpz = 0, q = 0;
    std::vector<float> me, ce, gs;
    std::vector<double> fc, mz, cz;
    bool cf = false;
    int ckNb = -1; double ckFsh = NAN, ckBw = NAN;  // this.ck = nb+'|'+fsh+'|'+bw
    std::vector<std::array<double, 4>> mk, ck2;
    int vp = -1;
    bool haveVfr = false;
    std::vector<double> vfr, ph2;
    explicit Voc(RenderContext& cx) : sr(cx.sampleRate), ctx(&cx) { build(16); }
    int lookAhead() const override { return (int)std::lround(.00445 * sr); }   // the filter bank's own delay, as the page measured it
    void build(int n) {
        nb = n;
        me.assign(n, 0.f); ce.assign(n, 0.f); gs.assign(n, 0.f);
        const double lo = 90, hi = js::min(12000, sr * .45);
        fc.clear();
        for (int i = 0; i < n; i++) fc.push_back(lo * js::pow(hi / lo, (double)i / (n - 1)));
        mz.assign((size_t)n * 2, 0); cz.assign((size_t)n * 2, 0);
        q = 0;
    }
    std::array<double, 4> coef(double f, double qq) const {
        const double w = TAU * f / sr, al = js::sin(w) / (2 * qq), a0 = 1 + al;
        return {al / a0, -al / a0, -2 * js::cos(w) / a0, (1 - al) / a0};
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const int nbw = (int)js::max(4, js::min(32, js::round(p.orNum("bands", 16))));
        if (nbw != nb) build(nbw);
        // task NB 1.36 (task GEM's Vocoder note 3): a wider Band width now widens the bands (lower Q); the default 1.2 keeps its Q
        const double fsh = js::pow(2.0, p.orNum("formant", 0) / 12), bw = js::max(.1, p.orNum("bw", 1.2)), qq = js::max(.5, nb * .24 / bw),
                     ca = 1 - js::exp(-1 / (js::max(.2, p.orNum("att", 3)) / 1000 * sr)),
                     cr = 1 - js::exp(-1 / (js::max(1, p.orNum("rel", 40)) / 1000 * sr)),
                     mix = p.nnNum("mix", 100) / 100, go = dB(p.orNum("out", 0)), un = p.orNum("sib", 0) / 100,
                     det = p.orNum("detune", 0), nz = p.orNum("noise", 0) / 100;
        const std::string cm = p.orStr("carrier", "saw");
        const int cmi = cm == "saw" ? 0 : cm == "pulse" ? 1 : cm == "square" ? 2 : 3;
        if (!cf || ckNb != nb || !(ckFsh == fsh) || !(ckBw == bw)) {
            ckNb = nb; ckFsh = fsh; ckBw = bw;
            mk.clear(); ck2.clear();
            for (double f : fc) mk.push_back(coef(f, qq));
            for (double f : fc) ck2.push_back(coef(js::min(sr * .45, f * fsh), qq));
            cf = true;
        }
        if (vp != pv || !haveVfr) {
            vp = pv; haveVfr = true;
            const double pi = p.nnNum("pitch", 48);
            std::vector<double> cc;
            // task NB 1.36 (task GEM's Vocoder note 1): the Chord menu writes only chordName; the page's CHD table decides, as the
            // worklet's x.sp does; the raw 'chord' array only when chordName is missing or unknown
            if (!vocChord(p.orStr("chordName", ""), cc)) {
                const JValue& chv = p.at("chord");
                if (Params::truthy(chv) && chv.t == JValue::Array) for (auto& e : chv.a) cc.push_back(Params::toNumber(e));
            }
            vfr.assign(1 + cc.size(), 0);
            vfr[0] = 440 * js::pow(2.0, (pi - 69) / 12);
            for (size_t j = 0; j < cc.size(); j++) vfr[j + 1] = 440 * js::pow(2.0, (pi + cc[j] - 69) / 12);
        }
        const double oct = p.orNum("oct", 0);
        if (ph2.empty() || ph2.size() != vfr.size()) { ph2.assign(vfr.size(), 0); for (auto& v : ph2) v = ctx->random.next(); }
        const int nv = (int)vfr.size();
        for (int i = 0; i < n; i++) {
            const double m = ((double)L[i] + (double)R[i]) * .5;
            double car = 0;
            for (int v = 0; v < nv; v++) {
                const double f = vfr[v] * js::pow(2.0, oct + (nv == 1 ? 0 : (v % 2 ? det : -det)) / 1200);   // task NB 1.36: one note = no detune
                ph2[v] = std::fmod(ph2[v] + f / sr, 1.0);
                const double ph = ph2[v];
                car += cmi == 0 ? (2 * ph - 1) : cmi == 1 ? (ph < .3 ? 1 : -1) : cmi == 2 ? (ph < .5 ? 1 : -1) : js::sin(TAU * ph);
            }
            car /= js::max(1, nv) * .7;
            const double noi = ctx->random.next() * 2 - 1;
            car = car * (1 - nz) + noi * nz;
            double o = 0, oo = 0;
            for (int b = 0; b < nb; b++) {
                const auto& a = mk[b];
                const auto& a2 = ck2[b];
                const double yb = a[0] * m + mz[b * 2];
                mz[b * 2] = mz[b * 2 + 1] - a[2] * yb;
                mz[b * 2 + 1] = a[1] * m - a[3] * yb;
                const double e = js::abs(yb);
                me[b] = f32((double)me[b] + (e > me[b] ? ca : cr) * (e - (double)me[b]));
                const double yc = a2[0] * car + cz[b * 2];
                cz[b * 2] = cz[b * 2 + 1] - a2[2] * yc;
                cz[b * 2 + 1] = a2[1] * car - a2[3] * yc;
                const double g = (double)me[b] * 3.2;
                o += yc * g * (b % 2 ? .8 : 1);
                oo += yc * g * (b % 2 ? 1 : .8);
            }
            const double hp = m - lp;
            lp += .35 * hp * 0 + (m - lp) * .6;
            const double hf = m - lp, he = js::abs(hf);
            hpz += (he > hpz ? ca : cr) * (he - hpz);
            const double sib = noi * hpz * un * 3;
            oL[i] = f32((double)L[i] * (1 - mix) + (o / nb * 2.2 + sib) * mix * go);
            oR[i] = f32((double)R[i] * (1 - mix) + (oo / nb * 2.2 + sib) * mix * go);
        }
        c += n;
        if (c >= 1024) { c = 0; drSeq++; }   // task NB 1.36: the band report, as often as the worklet posts {b}
    }
    // task NB 1.36 (task GEM's Vocoder note 2): the modulator's band levels for the display (X.m.b), nb numbers (4 to 32)
    uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; for (int b = 0; b < nb && b < DR_MAX; b++) o[b] = me[b]; return std::min(nb, (int)DR_MAX); }
    static bool vocChord(const std::string& k, std::vector<double>& cc) {
        static const struct { const char* k; std::vector<double> v; } T[] = {{"single", {}}, {"oct", {12}}, {"fifth", {7}}, {"power", {7, 12}},
            {"maj", {4, 7}}, {"min", {3, 7}}, {"maj7", {4, 7, 11}}, {"min7", {3, 7, 10}}, {"sus", {5, 7}}, {"maj9", {4, 7, 11, 14}}, {"min9", {3, 7, 10, 14}}};
        for (const auto& t : T) if (k == t.k) { cc = t.v; return true; }
        return false;
    }
    std::vector<std::pair<std::string, double>> meters() const override {
        std::vector<std::pair<std::string, double>> r;
        for (int b = 0; b < nb; b++) r.push_back({"b" + std::to_string(b), me[b]});
        return r;
    }
    void flushTiny() override {
        for (double& v : phArr) z(v);
        z(nzField); z(c); z(lp); z(hpz); z(q);
        for (double& v : fc) z(v);
        for (double& v : mz) z(v);
        for (double& v : cz) z(v);
        for (double& v : ph2) z(v);
        for (double& v : vfr) z(v);
        for (auto& a : mk) for (double& v : a) z(v);
        for (auto& a : ck2) for (double& v : a) z(v);
    }
};

// ---------- tape stop / half-time / stutter / reverse (transport-synced) ----------
struct Tps : Processor {
    double sr;
    RenderContext* ctx;
    int N;
    std::vector<float> b[2];
    int w = 0;
    bool eng = false;
    double rp = 0, sp = 1, lpF = 0, ls = 0, fade = 1, t0 = 0, c = 0, stt = 0, fl = 0, lastL = NAN, lastR = NAN;
    // Reverse that listens (25 Dec 2026): only where the last step has a peak over `hit` dB, and with a speed that changes on
    // the way back (`curve`, tape_read.h; read through the 32-tap sinc, so the fast part does not fold back)
    tape::Peaks loud; double asked = NAN, way0 = 0;
    void sinc(double q, double speed, double& l, double& r) const {
        const dsp::SincBank& S = dsp::sincBank(); constexpr int T = dsp::SincBank::TAPS;
        const double f = std::floor(q); const float* h = S.taps(dsp::SincBank::band(std::fabs(speed)), q - f);
        int j = (int)f - (dsp::SincBank::ZC - 1); j %= N; if (j < 0) j += N;
        float x = 0, y = 0;
        for (int k = 0; k < T; k++) { x += h[k] * b[0][j]; y += h[k] * b[1][j]; if (++j >= N) j = 0; }
        l = x; r = y;
    }
    explicit Tps(RenderContext& cx) : sr(cx.sampleRate), ctx(&cx) {
        N = (int)js::ceil(sr * 4);
        b[0].assign(N, 0.f); b[1].assign(N, 0.f); loud.make(sr * 8);
    }
    bool runsOnSilence() const override { return true; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        // task NB 1.34 (task GEM's Tape Stop note, 9 Dec): the page sends the device's own params (rate '1/4', slen '1/16', no
        // run, bpm or t0); then the steps run on the song's beat line (RenderContext bpm and beat0, tempo map included) and the
        // sizes are note lengths. A numeric rate (the worklet's translated fields) keeps the old path, unchanged.
        const bool pg = p.at("rate").t == JValue::String || p.at("slen").t == JValue::String;
        const double cbpm = double(ctx->bpm) > 1 ? double(ctx->bpm) : 120;
        const double bpm = pg ? cbpm : p.orNum("bpm", 120), spb = 60 / bpm, ms = sr / 1000;
        const double st = pg ? (cho_sdiv(p.orStr("rate", "1/4")) > 0 ? cho_sdiv(p.orStr("rate", "1/4")) : .25) : p.orNum("rate", .25);
        const double lenB = pg ? (cho_sdiv(p.orStr("slen", "1/16")) > 0 ? cho_sdiv(p.orStr("slen", "1/16")) : .25) : p.orNum("len", 1.0 / 8);
        const double b0 = pg ? double(ctx->beat0) : 0, bpf = bpm / (60.0 * sr);
        const JValue& stv = p.at("steps");
        std::vector<double> steps;
        if (Params::truthy(stv) && stv.t == JValue::Array) for (auto& e : stv.a) steps.push_back(Params::truthy(e) ? 1 : 0);
        const std::string fx = p.orStr("fx", "tape");
        const int fxi = fx == "tape" ? 0 : fx == "half" ? 1 : fx == "double" ? 2 : fx == "rev" ? 3 : fx == "stutter" ? 4 : 5;
        const bool run = pg || p.truthy("run"), hold = p.truthy("hold");
        const double pt0 = p.num("t0"), now = winStart / sr;  // currentTime of the 128-frame window
        const double Nd = N;
        const float least = fxi == 3 ? tape::hitLevel(p.nnNum("hit", -60)) : 0;
        const int curve = fxi == 3 ? tape::curveOf(p.orStr("curve", "even")) : 0;
        const double span = js::max(64, st * spb * sr);   // a step in frames
        for (int i = 0; i < n; i++) {
            b[0][w] = L[i]; b[1][w] = R[i];
            const double tm = now + (winOff + i) / sr, beat = pg ? b0 + (winStart + winOff + i) * bpf : run ? (tm - pt0) / spb : -1;
            bool on = hold;
            if (beat >= 0 && !steps.empty()) {
                const double idx = std::floor(beat / st + 1e-6), sl = (double)steps.size();
                const double k = std::fmod(std::fmod(idx, sl) + sl, sl);
                on = on || steps[(size_t)k] != 0;
            }
            if (!on) asked = NAN;
            else if (!eng && least > 0) {   // asked once in every step, until a loud one turns the tape round
                const double step = beat >= 0 ? std::floor(beat / st + 1e-6) : 0;
                if (step == asked) on = false;
                else { asked = step; on = loud.last(span) >= least; }
            }
            loud.push(L[i], R[i]);
            if (on && !eng) {
                way0 = 0;
                eng = true; rp = w; sp = 1; ls = w; stt = 0;
                fl = js::max(64, js::round(lenB * spb * sr));
            } else if (!on && eng) { eng = false; fade = 0; }
            const bool tail = fxi == 3 && !eng && fade < 1;   // a tape that ran backwards goes on while it fades out
            double yl = L[i], yr = R[i];
            if (eng || tail) {
                stt++;
                if (fxi == 0) { const double stopS = js::max(20, p.orNum("stop", 400)) * ms; sp = js::max(0, 1 - stt / stopS); sp = sp * sp; }
                else if (fxi == 1) sp = .5;
                else if (fxi == 2) sp = 2;
                else if (fxi == 3) { sp = -tape::pace(curve, way0); way0 += 1 / span; if (way0 >= 1) way0 -= 1; }
                else if (fxi == 4) sp = 1;
                if (fxi == 4) {
                    rp += 1;
                    if (rp >= ls + 0) rp = ls - fl;
                    if (rp < 0) rp += Nd;
                } else {
                    rp += sp;
                    if (rp >= w + Nd - 1) rp = w + 1;
                }
                double q = rp;
                q = std::fmod(std::fmod(q, Nd) + Nd, Nd);
                const double i0 = std::floor(q), fr = q - i0;
                const int i1 = (int)std::fmod(i0 + 1, Nd);
                const int a0 = (int)std::fmod(std::fmod(i0, Nd) + Nd, Nd);
                yl = (double)b[0][a0] * (1 - fr) + (double)b[0][i1] * fr;
                yr = (double)b[1][a0] * (1 - fr) + (double)b[1][i1] * fr;
                if (curve) { const double ago = std::fmod(w - rp + 2 * Nd, Nd); sinc(rp - js::max(0, 17 - ago), sp, yl, yr); }
                if (tail) { fade = js::min(1, fade + 1.0 / 64); const double f = fade * fade * (3 - 2 * fade); yl = (double)L[i] * f + yl * (1 - f); yr = (double)R[i] * f + yr * (1 - f); }
                else if (stt < 64) { const double f = stt / 64; yl = yl * f + (double)L[i] * (1 - f); yr = yr * f + (double)R[i] * (1 - f); }
                if (fxi == 0 && sp < .02) { yl *= sp * 50; yr *= sp * 50; }
            } else if (fade < 1) {
                fade = js::min(1, fade + 1.0 / 64);
                const double f = fade;
                yl = (double)L[i] * f + lastL * (1 - f);
                yr = (double)R[i] * f + lastR * (1 - f);
            }
            lastL = yl; lastR = yr;
            oL[i] = f32(yl); oR[i] = f32(yr);
            w = (w + 1) % N;
        }
        c += n;
        if (c >= 1024) { c = 0; drSeq++; }   // task NB 1.34: the platter's report about 47 times a second
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"eng", eng ? 1.0 : 0.0}, {"sp", sp}}; }
    // task NB 1.34: the display report ("dr" in the meter line): engaged (0/1) and the playback speed, for the platter
    uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = eng ? 1.f : 0.f; o[1] = (float)(eng ? sp : 1.0); return 2; }
    void flushTiny() override { z(rp); z(sp); z(lpF); z(ls); z(fade); z(t0); z(c); z(stt); z(fl); z(lastL); z(lastR); }
};

}  // namespace mod
}  // namespace al
