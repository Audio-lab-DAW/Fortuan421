// The effects written fresh on the shared toolkit (task NB, streamline X1, N1, N6): close to the app's devices in
// level and character, not bit for bit. Each reads the settings the page keeps in f.p (FXDEF / ABXP in index.html).
//   filter  Low-pass filter    freq (Hz), q (the web biquad's resonance in dB)
//   delay   Echo delay         time (s) or sync ('1/8', ..., 'free'), feedback (%), mix (%), lowcut, highcut (Hz), ping
//   duck    Ducker             src (the trigger track), amt (%), th (dB), gain (dB), at, hd, rl (ms), cv (%), la (ms),
//                              ff (Hz), fo ('all', 'low', 'band', 'high', 'spec'), ls (hear the trigger)
//   util    Utility            gain (dB), pan (-1 .. 1), width (%), mono, phl, phr (flip a side's phase); also the
//                              track's own trim, width and phase (mxUtilOff in the app) when the engine plays a song
// Every gain and time moves through a smoother, so turning a knob never clicks. All written for AudioLab, no
// third-party code.
#pragma once
#include "../../dsp/al_biquad.h"
#include "../../dsp/al_fft.h"
#include "device.h"
#include "../../dsp/al_dsp.h"
#include "filter_models.h"

namespace al {
namespace nb {

using namespace al::dsp;

inline double syncBeats(const std::string& s) {
    if (s == "1/2") return 2; if (s == "1/4") return 1; if (s == "1/4 dotted") return 1.5; if (s == "1/4 triplet") return 2.0 / 3;
    if (s == "1/8") return 0.5; if (s == "1/8 dotted") return 0.75; if (s == "1/8 triplet") return 1.0 / 3; if (s == "1/16") return 0.25;
    return 0;   // free
}

// ---- Low-pass filter: a TPT state-variable low pass, cutoff glided on a log scale ----
struct Filter : Processor {
    RenderContext& c; Svf f[2]; Smoother lf, qs; bool first = true;
    explicit Filter(RenderContext& cx) : c(cx) { lf.setTime(15, cx.sampleRate); qs.setTime(15, cx.sampleRate); }
    void targets() {
        const double fr = clampd(p.nnNum("freq", 2500), 20, 20000), qdb = clampd(p.nnNum("q", 1), -10, 30);
        lf.set(std::log(fr));
        qs.set(std::max(0.5, std::pow(10.0, qdb / 20.0)));   // the web lowpass's Q is its peak in dB
        if (first) { lf.snap(std::log(fr)); qs.snap(std::max(0.5, std::pow(10.0, qdb / 20.0))); first = false; }
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        targets();
        const double sr = c.sampleRate;
        for (int i = 0; i < n; i++) {
            if ((i & 15) == 0 || lf.moving() || qs.moving()) {
                const double fr = std::exp(lf.tick()), q = qs.tick();
                f[0].set(fr, q, sr, Svf::LP); f[1].set(fr, q, sr, Svf::LP);
            }
            oL[i] = (float)f[0].tickMode(L[i], Svf::LP);
            oR[i] = (float)f[1].tickMode(R[i], Svf::LP);
        }
    }
    void flushTiny() override {}
};

// ---- Echo delay: stereo or ping-pong, the repeats darkened and thinned by a filter in the loop, a soft limit in
// the loop so 95 % feedback never runs away; the time glides (tape-like) when changed ----
// task NB FX run 40 (3 Dec): lane L's SND-14 Diffusion and Duck on the Echo: per repeat line, after the cuts, a crossfade
// (slewed 0.002 per sample) of the line and four allpasses (g 0.55, 4.1 6.3 9.7 13.9 ms left, 4.7 7.1 10.9 15.1 ms right);
// Duck: a peak follower of the dry input (3 ms attack, 250 ms release) lowers the wet, gain = 1 - duck min(1, 3 env), 2 ms.
struct EchoAp {
    std::vector<double> b[4]; size_t i[4] = {0, 0, 0, 0};
    void init(const double* ms, double sr) { for (int k = 0; k < 4; k++) { b[k].assign((size_t)std::lround(ms[k] * .001 * sr) + 1, 0); i[k] = 0; } }
    void clear() { for (auto& x : b) std::fill(x.begin(), x.end(), 0.0); }
    double tick(double x) {
        for (int k = 0; k < 4; k++) { auto& A = b[k]; const double d = A[i[k]], u = x - .55 * d; x = d + .55 * u; A[i[k]] = flush(u); i[k] = i[k] + 1 >= A.size() ? 0 : i[k] + 1; }
        return x;
    }
};
// The band of the sound that the Echo repeats: a high pass and a low pass, each an elliptic filter of the 6th order (0.1 dB
// ripple inside, 60 dB outside, reached two thirds of an octave away). Three state-variable sections a side with their zeros,
// so an edge can be pulled while it plays. No ring before a hit, as a linear-phase filter of that slope has.
struct EchoBand {
    struct Cut { Svf s[3]; double z[3] = {}, gain = 1; } hp[2], lp[2];
    static constexpr double W[3] = {.5928033164, .8867844712, 1.0490940687}, QF[3] = {.6137826952, 1.5801782647, 6.3316372113}, Z[3] = {5.3016992377, 2.0566596333, 1.5902508092};
    void set(double lo, double hi, double sr) {
        auto one = [](Svf& s, double g, double q) { s.g = g; s.k = 1 / q; s.a1 = 1 / (1 + g * (g + s.k)); s.a2 = g * s.a1; s.a3 = g * s.a2; };
        const double gl = std::tan(3.14159265358979 * clampd(lo, 10, sr * .45) / sr), gh = std::tan(3.14159265358979 * clampd(hi, 20, sr * .45) / sr);
        for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) {
            one(hp[k].s[i], gl / W[i], QF[i]); one(lp[k].s[i], gh * W[i], QF[i]);
            const double r = Z[i] / W[i]; hp[k].z[i] = lp[k].z[i] = 1 / (r * r);
        }
    }
    static constexpr double RIPPLE = .988553095;   // 0.1 dB: an even order starts at the bottom of its ripple
    double tick(int c, double x) {
        for (int i = 0; i < 3; i++) { Svf& s = hp[c].s[i]; s.tick(x); x = s.hp + hp[c].z[i] * s.lp; }
        for (int i = 0; i < 3; i++) { Svf& s = lp[c].s[i]; s.tick(x); x = s.lp + lp[c].z[i] * s.hp; }
        return x * RIPPLE * RIPPLE;
    }
    void clear() { for (auto* c : {hp, lp}) for (int k = 0; k < 2; k++) for (Svf& s : c[k].s) s.reset(); }
    // how late the middle of the band comes, in frames
    double late(double lo, double hi, double sr) const {
        const double w = 2 * 3.14159265358979 * std::sqrt(lo * hi) / sr, d = 1e-4;
        auto arg = [&](double q) {   // the phase, from the sections' analogue form at the warped frequency
            const double t = std::tan(q / 2); double a = 0;
            for (int i = 0; i < 3; i++) { const Svf &h = hp[0].s[i], &l = lp[0].s[i]; a -= std::atan2(h.k * h.g * t, h.g * h.g - t * t) + std::atan2(l.k * l.g * t, l.g * l.g - t * t); }
            return a;
        };
        double g = -(arg(w + d) - arg(w - d)); while (g > 3) g -= 2 * 3.14159265358979; while (g < -3) g += 2 * 3.14159265358979;
        return std::max(0.0, g / (2 * d));
    }
};

struct Echo : Processor {
    RenderContext& c; DelayLine d[2]; Svf hp[2], lp[2]; Smoother tm, fb, wet; double lc = -1, hc = -1; bool first = true;
    EchoAp ap[2]; double da = 0, env = 0, dg = 1;
    // Only a band comes back (25 Dec 2026): what goes in passes the band once, on a line of its own that is read earlier by the
    // time the filter takes, so the repeats stay in time. bm: 0 all of the sound, 1 the band alone
    EchoBand eb; DelayLine bd[2]; Smoother bLo, bHi, lift; double bm = 0, early = 0, earlyTo = 0; int bandTick = 0; long rest = 0; bool fresh = true;
    explicit Echo(RenderContext& cx) : c(cx) {
        for (auto& x : d) x.allocate((size_t)(cx.sampleRate * 4.2));
        for (auto& x : bd) x.allocate((size_t)(cx.sampleRate * 4.2));
        bLo.setTime(15, cx.sampleRate); bHi.setTime(15, cx.sampleRate); lift.setTime(20, cx.sampleRate);
        tm.setTime(60, cx.sampleRate); fb.setTime(20, cx.sampleRate); wet.setTime(20, cx.sampleRate);
        static const double ML[4] = {4.1, 6.3, 9.7, 13.9}, MR[4] = {4.7, 7.1, 10.9, 15.1};
        ap[0].init(ML, cx.sampleRate); ap[1].init(MR, cx.sampleRate);
    }
    bool runsOnSilence() const override { return true; }   // the repeats go on after the input stops
    // asleep once quiet for 3 s past the time between two repeats. At Mix 0 it cannot be heard whether the repeats are over: awake
    double tailSleepSec() const override { return wet.v < 0.01 || first ? 0 : 3 + std::min(4.2, std::max(0.0, tm.v / c.sampleRate)); }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double sr = c.sampleRate;
        const std::string sync = p.at("sync").t == JValue::String ? p.at("sync").s : std::string("free");
        const double beats = syncBeats(sync);
        double secs = beats > 0 ? beats * 60.0 / std::max(20.0, double(c.bpm)) : p.nnNum("time", 0.25);
        secs = clampd(secs, 0.001, 4.0);
        const double f = clampd(p.nnNum("feedback", 40), 0, 99) / 100, w = clampd(p.nnNum("mix", 25), 0, 100) / 100;
        const double nlc = clampd(p.nnNum("lowcut", 150), 10, 5000), nhc = clampd(p.nnNum("highcut", 7000), 200, 22000);
        if (nlc != lc || nhc != hc) { lc = nlc; hc = nhc; for (int k = 0; k < 2; k++) { hp[k].set(lc, 0.707, sr, Svf::HP); lp[k].set(hc, 0.707, sr, Svf::LP); } }
        tm.set(secs * sr); fb.set(f); wet.set(w);
        if (first) { tm.snap(secs * sr); fb.snap(f); wet.snap(w); first = false; }
        const bool ping = p.truthy("ping");
        const bool band = p.at("part").t == JValue::String && p.at("part").s == "band";
        const double b0 = clampd(p.nnNum("blo", 300), 20, 16000), b1 = std::max(b0 * 1.12, clampd(p.nnNum("bhi", 3400), 40, 20000)), bStep = 1 / (.02 * sr);   // never narrower than two semitones
        bLo.set(std::log(b0)); bHi.set(std::log(b1));
        lift.set(std::pow(10, clampd(p.nnNum("blv", 12), 0, 30) / 20));   // a band is a small part of the sound: its echoes are raised, after the loop
        if (band && bm <= 0) { bLo.snap(bLo.target); bHi.snap(bHi.target); lift.snap(lift.target); bandTick = 0; eb.clear(); if (fresh) bm = 1; }
        fresh = false;
        const double dif = clampd(p.nnNum("diff", 0), 0, 100) / 100, duck = clampd(p.nnNum("duck", 0), 0, 100) / 100;
        const double ca = std::exp(-1 / (.003 * sr)), cr = std::exp(-1 / (.25 * sr)), cg = std::exp(-1 / (.002 * sr));
        for (int i = 0; i < n; i++) {
            const double D = tm.tick(), g = fb.tick(), m0 = wet.tick();
            double rl = d[0].read(D), rr = d[1].read(D);
            if (band || bm > 0 || rest > 0) {
                if (bandTick-- <= 0) {
                    const bool moves = bLo.moving() || bHi.moving(); bandTick = moves ? 15 : 255; const double l = std::exp(bLo.tick()), h = std::exp(bHi.tick());
                    if (moves) for (int q = 0; q < 15; q++) { bLo.tick(); bHi.tick(); }
                    eb.set(l, h, sr); earlyTo = eb.late(l, h, sr); if (bm <= 0) early = earlyTo;
                }
                early += clampd(earlyTo - early, -.25, .25);
                rl += bd[0].read(std::max(1.0, D - early)); rr += bd[1].read(std::max(1.0, D - early));
                rest = band || bm > 0 ? (long)(4.2 * sr) : rest - 1;
            }
            double yl = lp[0].tickMode(hp[0].tickMode(rl, Svf::HP), Svf::LP);
            double yr = lp[1].tickMode(hp[1].tickMode(rr, Svf::HP), Svf::LP);
            if (dif > 0 || da > 1e-6) {   // Diffusion (0 and settled: the old path, untouched)
                da += (dif - da) * .002; if (dif == 0 && da < 1e-6) { da = 0; ap[0].clear(); ap[1].clear(); }
                yl = (1 - da) * yl + da * ap[0].tick(yl); yr = (1 - da) * yr + da * ap[1].tick(yr);
            }
            double m = m0;
            if (bm > 0) m *= 1 + (lift.tick() - 1) * bm;
            if (duck > 0 || dg < .99999) {   // Duck on the wet output
                const double pk = std::max(std::fabs((double)L[i]), std::fabs((double)R[i]));
                env = pk > env ? env * ca + pk * (1 - ca) : env * cr + pk * (1 - cr);
                const double t = 1 - duck * std::min(1.0, env * 3); dg = t + (dg - t) * cg; m *= dg;
            } else { env = 0; dg = 1; }
            double inl, inr, xl = L[i], xr = R[i];
            if (band || bm > 0 || rest > 0) {
                bm = clampd(bm + (band ? bStep : -bStep), 0, 1);
                double wl = 0, wr = 0;
                if (bm > 0) { const double q = ping ? .5 * (xl + xr) : xl; wl = bm * eb.tick(0, q); wr = ping ? 0 : bm * eb.tick(1, xr); }
                bd[0].push(sat::soft(wl * 0.8) / 0.8); bd[1].push(sat::soft(wr * 0.8) / 0.8); xl *= 1 - bm; xr *= 1 - bm;
            }
            if (ping) { inl = 0.5 * (xl + xr) + g * yr; inr = g * yl; }       // the repeats bounce left, right, left
            else { inl = xl + g * yl; inr = xr + g * yr; }
            d[0].push(sat::soft(inl * 0.8) / 0.8); d[1].push(sat::soft(inr * 0.8) / 0.8);   // linear below about -2 dBFS
            oL[i] = (float)(L[i] + m * yl);
            oR[i] = (float)(R[i] + m * yr);
        }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"delayFrames", tm.v}}; }
    void flushTiny() override { z(env); }
};

// ---- Ducker: this track gets quieter while the trigger track plays. The key is the trigger track's output this
// block (the bus graph hands it in: keyL/keyR); it is filtered (fo, ff), turned up or down (gain) and measured as a
// fast peak in dB; over the threshold (a 6 dB soft knee) it opens an envelope with attack, hold and release; the
// curve bends the release (positive: comes back late and fast, negative: early and slow); amt is the depth
// (100 % silent, 50 % about -6 dB). la delays this track so the duck starts before the hit (reported as latency).
// bd: only a band around ff goes down (width bq), the rest of the track stays. fo 'spec': 32 bands from 20 Hz to 20 kHz, each
// goes down only as much as the trigger is there; a short-time Fourier transform (Hann in and out, 75 % overlap), unity when
// nothing ducks, one frame of latency (1024 samples, 2048 above 64 kHz). Both as in the web app's worklet.
struct DuckSpec {
    int N, H, p = 0, cnt = 0;
    dsp::ComplexFft<double> fft; std::vector<double> w, iL, iR, iK, oL, oR, re, im, kr, ki; std::vector<uint8_t> band;
    double E[32] = {}, e[32] = {}, hc[32] = {}, g[32];
    explicit DuckSpec(double sr) : N(frame(sr)), H(N / 4) {
        const double PI2 = 6.283185307179586; fft.init((size_t)N);
        for (auto* v : {&w, &iL, &iR, &iK, &oL, &oR, &re, &im, &kr, &ki}) v->assign((size_t)N, 0.0);
        band.resize((size_t)N / 2 + 1);
        for (int j = 0; j < N; j++) w[j] = .5 - .5 * std::cos(PI2 * j / N);
        for (int j = 0; j <= N / 2; j++) { const double f = std::max(1, j) * sr / N; band[j] = (uint8_t)std::max(0, std::min(31, (int)std::floor(32 * std::log(f / 20) / std::log(1000.0)))); }
        for (double& x : g) x = 1;
    }
    static int frame(double sr) { return sr > 64000 ? 2048 : 1024; }
    // one frame; returns the lowest gain
    double run(bool listen, double thL, double amt, double pw, double atS, double hdS, double rlS) {
        const int M = N - 1, h = N / 2; double gm = 1;
        for (int j = 0; j < N; j++) { const int q = (p + j) & M; re[j] = iL[q] * w[j]; im[j] = iR[q] * w[j]; kr[j] = iK[q] * w[j]; ki[j] = 0; }
        fft.run(re.data(), im.data(), false);
        if (!listen) {
            fft.run(kr.data(), ki.data(), false); std::fill(E, E + 32, 0.0);
            for (int j = 1; j < h; j++) E[band[j]] += kr[j] * kr[j] + ki[j] * ki[j];
            const double sc = 32 / (3.0 * N * N);
            for (int b = 0; b < 32; b++) {
                const double A = std::sqrt(E[b] * sc), tr = A > thL ? std::min(1.0, 8.6858896 * std::log(A / thL) / 6) : 0; double v = e[b];
                if (tr > v) { v = std::min(tr, v + H / atS); hc[b] = hdS; } else if (hc[b] > 0) hc[b] -= H; else if (v > tr) v = std::max(tr, v - H / rlS);
                e[b] = v; g[b] = v > 0 ? 1 - amt * std::pow(v, pw) : 1; gm = std::min(gm, g[b]);
            }
            for (int j = 0; j <= h; j++) { const double gb = g[band[j]]; if (gb == 1) continue; re[j] *= gb; im[j] *= gb; if (j > 0 && j < h) { re[N - j] *= gb; im[N - j] *= gb; } }
        }
        fft.run(re.data(), im.data(), true); const double s = 1 / 1.5;
        for (int j = 0; j < N; j++) { const int q = (p + j) & M; oL[q] += re[j] * w[j] * s; oR[q] += im[j] * w[j] * s; }
        return gm;
    }
};
struct Duck : Processor {
    RenderContext& c; Svf kf[2]; Follower det; DelayLine dl[2]; Smoother depth;
    double env = 0, holdLeft = 0, lastFf = -1; std::string lastFo; bool first = true; double gr = 0;
    DuckSpec spec; double bs[4] = {};
    explicit Duck(RenderContext& cx) : c(cx), spec(cx.sampleRate) {
        for (auto& x : dl) x.allocate((size_t)(cx.sampleRate * 0.012) + 8);
        det.set(0.05, 8, cx.sampleRate); depth.setTime(20, cx.sampleRate);
    }
    // the key reads on while this track is silent, until the trigger has been silent for a second and nothing is ducked any more
    bool runsOnSilence() const override {
        if (env > 0 || gr > 0 || keyQuiet < c.sampleRate) return true;
        for (const float* k : {keyL, keyR}) if (k) for (int i = 0; i < c.quantum; i++) if (std::fabs(k[i]) > 1e-9f) return true;
        return false;
    }
    double keyQuiet = 0;   // frames since the trigger's last sound
    void hearKey(const float* kL, const float* kR, int n) {
        bool q = true; for (int i = 0; i < n && q; i++) q = !(kL && std::fabs(kL[i]) > 1e-9f) && !(kR && std::fabs(kR[i]) > 1e-9f);
        keyQuiet = q ? keyQuiet + n : 0;
    }
    int laFrames() const { return (int)std::lround(clampd(p.nnNum("la", 0), 0, 10) * c.sampleRate / 1000); }
    bool spectral() const { return p.at("fo").t == JValue::String && p.at("fo").s == "spec"; }
    int addedLatency() const override { return laFrames() + (spectral() ? spec.N : 0); }
    int maxAddedLatency() const override { return addedLatency(); }
    int lookAhead() const override { return addedLatency(); }
    void processSpec(const float* L, const float* R, float* oL, float* oR, int n) {
        const double sr = c.sampleRate, kg = dbToGain(clampd(p.nnNum("gain", 0), -24, 24)), thL = dbToGain(clampd(p.nnNum("th", -30), -80, 0));
        const double atS = std::max(1.0, clampd(p.nnNum("at", 1), 0, 200) * sr / 1000), hdS = clampd(p.nnNum("hd", 30), 0, 2000) * sr / 1000, rlS = clampd(p.nnNum("rl", 200), 5, 5000) * sr / 1000;
        const double pw = std::exp2(clampd(p.nnNum("cv", 0), -100, 100) / 100 * 1.5), amt = clampd(p.nnNum("amt", 70), 0, 100) / 100;
        const bool listen = p.truthy("ls"); const int la = laFrames(), M = spec.N - 1;
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : nullptr;
        hearKey(kL, kR, n);
        for (int i = 0; i < n; i++) {
            const int q = spec.p; double xl = L[i], xr = R[i];
            const double kv = kL ? (kL[i] + (kR ? kR[i] : kL[i])) * .5 * kg : 0;
            if (la > 0) { dl[0].push(xl); dl[1].push(xr); xl = dl[0].at((size_t)la); xr = dl[1].at((size_t)la); }
            oL[i] = (float)spec.oL[q]; oR[i] = (float)spec.oR[q]; spec.oL[q] = spec.oR[q] = 0;
            spec.iL[q] = listen ? kv : xl; spec.iR[q] = listen ? kv : xr; spec.iK[q] = kv;
            drK = std::max(drK, std::fabs(kv));
            spec.p = (q + 1) & M;
            if (++spec.cnt >= spec.H) { spec.cnt = 0; const double gm = spec.run(listen, thL, amt, pw, atS, hdS, rlS); gr = 1 - gm; drG = std::min(drG, gm); }
            if (++drC >= 512) { drC = 0; drLK = drK; drLG = drG; drK = 0; drG = 1; drSeq++; }
        }
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (spectral()) { processSpec(L, R, oL, oR, n); return; }
        const double sr = c.sampleRate;
        const bool only = p.truthy("bd");   // only the band around ff goes down
        const double bG = std::tan(3.141592653589793 * clampd(p.nnNum("ff", 120), 20, sr * .45) / sr), bK = 1 / std::max(.3, p.nnNum("bq", 4.3)),
                     bA1 = 1 / (1 + bG * (bG + bK)), bA2 = bG * bA1, bA3 = bG * bA2;
        auto band = [&](double x, double* s) { const double w3 = x - s[1], w1 = bA1 * s[0] + bA2 * w3, w2 = s[1] + bA2 * s[0] + bA3 * w3; s[0] = 2 * w1 - s[0]; s[1] = 2 * w2 - s[1]; return bK * w1; };
        const std::string fo = p.at("fo").t == JValue::String ? p.at("fo").s : std::string("all");
        const double ff = clampd(p.nnNum("ff", 120), 20, 16000);
        if (fo != lastFo || ff != lastFf) {
            lastFo = fo; lastFf = ff;
            const Svf::Mode m = fo == "high" ? Svf::HP : fo == "band" ? Svf::BP : Svf::LP;
            for (auto& k : kf) { k.set(ff, fo == "band" ? 2.0 : 0.707, sr, m); }
        }
        const Svf::Mode km = fo == "high" ? Svf::HP : fo == "band" ? Svf::BP : Svf::LP;
        const bool filt = fo != "all";
        const double kg = dbToGain(clampd(p.nnNum("gain", 0), -24, 24)), th = clampd(p.nnNum("th", -30), -80, 0);
        const double atS = clampd(p.nnNum("at", 1), 0, 200) / 1000, hdS = clampd(p.nnNum("hd", 30), 0, 2000) / 1000, rlS = clampd(p.nnNum("rl", 200), 5, 5000) / 1000;
        const double cv = clampd(p.nnNum("cv", 0), -100, 100) / 100, amt = clampd(p.nnNum("amt", 70), 0, 100) / 100;
        const bool listen = p.truthy("ls");
        depth.set(amt); if (first) { depth.snap(amt); first = false; }
        const double up = atS <= 0 ? 1.0 : 1.0 / (atS * sr), down = 1.0 / (rlS * sr);
        const int la = laFrames();
        const float* kL = keyL ? keyL + keyPos : nullptr; const float* kR = keyR ? keyR + keyPos : nullptr;
        hearKey(kL, kR, n);
        double maxGr = 0;
        for (int i = 0; i < n; i++) {
            double xl = kL ? kL[i] : 0.0, xr = kR ? kR[i] : 0.0;
            if (filt) { xl = kf[0].tickMode(xl, km); xr = kf[1].tickMode(xr, km); }
            xl *= kg; xr *= kg;
            const double kpk = det.tickPeak(std::max(std::fabs(xl), std::fabs(xr))), lev = gainToDb(kpk);
            const double target = clampd((lev - th + 3.0) / 6.0, 0, 1);   // 6 dB soft knee around the threshold
            if (target >= env) { env = std::min(target, env + up); holdLeft = hdS * sr; }
            else if (holdLeft > 0) holdLeft--;
            else env = std::max(target, env - down);
            // the release's bend: env^k, k > 1 lets the track back late (curve > 0), k < 1 early
            const double shaped = std::pow(env, std::exp2(cv * 1.5));
            const double g = 1.0 - depth.tick() * shaped;
            maxGr = std::max(maxGr, 1 - g);
            if (kpk > drK) drK = kpk; if (g < drG) drG = g;   // task PW 3b: the display's window (read only, the sound is untouched)
            if (++drC >= 512) { drC = 0; drLK = drK; drLG = drG; drK = 0; drG = 1; drSeq++; }
            double sl = L[i], sr2 = R[i];
            if (la > 0) { dl[0].push(sl); dl[1].push(sr2); sl = dl[0].at((size_t)la); sr2 = dl[1].at((size_t)la); }
            if (listen) { oL[i] = (float)xl; oR[i] = (float)xr; }
            else if (only) { oL[i] = (float)(sl - (1 - g) * band(sl, bs)); oR[i] = (float)(sr2 - (1 - g) * band(sr2, bs + 2)); }
            else { oL[i] = (float)(sl * g); oR[i] = (float)(sr2 * g); }
        }
        gr = maxGr;
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"duck", gr}, {"env", env}}; }
    // task PW 3b (alengine 0.71): what the web Ducker posts for its display every 512 frames: {k: the trigger's peak (linear, after
    // its focus filter and gain), g: the lowest gain of the window}
    double drK = 0, drG = 1, drLK = 0, drLG = 1; int drC = 0; uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)drLK; o[1] = (float)drLG; return 2; }
    void flushTiny() override {}
};

// ---- Utility: gain, pan, stereo width, mono, phase per side; Tone (tone -100 .. 100): vfilt::Tone, not there at 0 ----
struct Util : Processor {
    RenderContext& c; Smoother gl, gr, wd, tn; vfilt::Tone tone; bool first = true;
    // Bass mono (the app's t.bmono, task MX-4): under bmf Hz the side goes away. Side = Linkwitz-Riley high-pass, 48 dB per
    // octave (Butterworth 4, twice); mid = the matching all-pass, so the sum stays flat.
    dsp::Biquad hp[4], ap[2]; double bmF = 0;
    void setBassMono(double f) {
        if (f == bmF) return;
        bmF = f; if (f <= 0) return;
        const double Q[2] = {1.3065629648763766, 0.5411961001461970};
        for (int k = 0; k < 4; k++) hp[k].shape(dsp::Biquad::highpass(f, Q[k & 1], c.sampleRate));
        for (int k = 0; k < 2; k++) ap[k].shape(dsp::Biquad::allpass(f, Q[k], c.sampleRate));
    }
    explicit Util(RenderContext& cx) : c(cx) { gl.setTime(10, cx.sampleRate); gr.setTime(10, cx.sampleRate); wd.setTime(10, cx.sampleRate); tn.setTime(40, cx.sampleRate); }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double g = dbToGain(clampd(p.nnNum("gain", 0), -60, 36));
        const double pan = clampd(p.nnNum("pan", 0), -1, 1);
        double w = clampd(p.nnNum("width", 100), 0, 400) / 100;
        if (p.truthy("mono")) w = 0;
        // balance pan: the side away from the pan comes down, the other stays (0 dB in the centre)
        const double bl = pan > 0 ? 1 - pan : 1, br = pan < 0 ? 1 + pan : 1;
        const double sl = p.truthy("phl") ? -1 : 1, sr2 = p.truthy("phr") ? -1 : 1;
        gl.set(g * bl * sl); gr.set(g * br * sr2); wd.set(w);
        if (first) { gl.snap(g * bl * sl); gr.snap(g * br * sr2); wd.snap(w); }
        tn.set(clampd(p.nnNum("tone", 0), -100, 100) / 100); if (first) { tn.snap(tn.target); first = false; }
        const double bf = p.nnNum("bmf", 0); setBassMono(bf > 0 ? clampd(bf, 50, 500) : 0);
        for (int i = 0; i < n; i++) {
            const double W = wd.tick(); double m = 0.5 * (L[i] + R[i]), s = 0.5 * (L[i] - R[i]) * W;
            if (bmF > 0) { for (auto& q : ap) m = q.run(m); for (auto& q : hp) s = q.run(s); }
            double l = m + s, r = m - s;
            tone.set(tn.tick(), c.sampleRate);
            if (!tone.off()) { l = tone.tick(0, l); r = tone.tick(1, r); }
            oL[i] = (float)(l * gl.tick());
            oR[i] = (float)(r * gr.tick());
        }
    }
    void flushTiny() override { for (auto& q : hp) q.flushState(); for (auto& q : ap) q.flushState(); }
};

}  // namespace nb
}  // namespace al
