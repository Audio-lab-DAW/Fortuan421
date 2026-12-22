// The spectral effects in the native engine (task NB FX run 45, 3 Dec): Resonance Suppressor ('reson'), Pitch Shifter
// ('pshift') and Pitch Correction ('pcorr'), on one short-time Fourier transform base (the web's 'ST' worklet class).
//
// Written fresh in C++ (streamline N1 N5 N6) from the web versions (al-reson and al-pshift in WLSRC): the same designs, not
// bit for bit. The base: N = 2048, 4x overlap (hop 512), Hann window in and out, overlap-add scaled by 1/1.5. The output is
// exactly 2048 frames late at every rate, dry and wet alike: the page's fxLat already sends 2048 for these three types as
// the track's delay compensation, so addedLatency stays 0 here (reporting it too would hold the other tracks twice).
//   Resonance Suppressor: each bin's level against a smoothed spectrum (a centred moving average over +-3 x Sharpness
//     bins: exact here, the web strided it); what pokes out by more than 0.35/Selectivity octaves of level is pulled
//     down by 2^(-excess x Depth x 2.2) (Soft mode x 0.6), never more than Max reduction, only between Low and High
//     limit; each bin's gain moves at Attack going down and Release coming back.
//   Pitch Shifter: a phase vocoder (true bin frequencies from the phase advance, bins moved by the ratio, phases summed
//     per bin) with Preserve formants (the spectrum's envelope, a moving average over N/72 bins, is divided out before
//     the move and put back after, shifted by Formant semitones). Better than the web: the summed phases wrap (the web's
//     grow without end and lose precision after minutes), Mix from the presets works (the web never sent it), the ratio
//     glides in the log domain (8 ms) instead of stepping.
//   Pitch Correction: the same shifter with a YIN pitch detector (70 Hz to 1 kHz, threshold 0.15, parabolic) on the
//     mono sum; the nearest note of the scale (Key and Scale, or the custom notes) plus Tuning offset is the target,
//     reached at Retune speed (1 ms = at once), by Correction amount. No pitch found: back to no shift at that speed.
// Every knob takes effect at the next hop and is crossfaded by the four overlapping windows (about 10 ms a step);
// Mix glides per sample (8 ms). Automation and bypass come through the chain as for every device; offline renders run
// the same code, so a bounce equals playback.
#pragma once
#include <cmath>
#include <cstring>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "device.h"

namespace al {
namespace stft {

using namespace al::dsp;

// radix-2 complex FFT, in place, tables made once
struct Fft {
    int N = 0;
    std::vector<int> rev;
    std::vector<double> cs, sn;
    void init(int n) {
        N = n; rev.assign(n, 0); cs.resize(n / 2); sn.resize(n / 2);
        int b = 0; while ((1 << b) < n) b++;
        for (int i = 0; i < n; i++) { int r = 0; for (int j = 0; j < b; j++) if (i & (1 << j)) r |= 1 << (b - 1 - j); rev[i] = r; }
        for (int i = 0; i < n / 2; i++) { cs[i] = std::cos(kTau * i / n); sn[i] = -std::sin(kTau * i / n); }
    }
    void run(double* re, double* im, bool inv) const {
        for (int i = 0; i < N; i++) { const int j = rev[i]; if (j > i) { std::swap(re[i], re[j]); std::swap(im[i], im[j]); } }
        for (int s = 2; s <= N; s <<= 1) {
            const int h = s >> 1, st = N / s;
            for (int i = 0; i < N; i += s)
                for (int k = 0; k < h; k++) {
                    const double c = cs[k * st], sg = inv ? -sn[k * st] : sn[k * st];
                    const int a = i + k, d = a + h;
                    const double tr = re[d] * c - im[d] * sg, ti = re[d] * sg + im[d] * c;
                    re[d] = re[a] - tr; im[d] = im[a] - ti; re[a] += tr; im[a] += ti;
                }
        }
        if (inv) { const double g = 1.0 / N; for (int i = 0; i < N; i++) { re[i] *= g; im[i] *= g; } }
    }
};

struct Stft : Processor {
    static constexpr int N = 2048, OS = 4, H = N / OS, NH = N / 2 + 1;
    const double sr;
    Fft fft;
    std::vector<double> win, inb[2], outb[2], re, im;
    int wp = 0, cnt = 0;
    Smoother mixS;
    bool first = true, dirty = true;
    explicit Stft(RenderContext& c) : sr(c.sampleRate) {
        fft.init(N); win.resize(N);
        for (int i = 0; i < N; i++) win[i] = .5 - .5 * std::cos(kTau * i / N);
        for (int c2 = 0; c2 < 2; c2++) { inb[c2].assign(N, 0); outb[c2].assign(N, 0); }
        re.assign(N, 0); im.assign(N, 0);
        mixS.setTime(8, sr);
    }
    int lookAhead() const override { return N; }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    virtual void params() {}          // read the knobs (at most once per hop)
    virtual void hop() {}             // once per hop, before the two channels
    virtual void spectrum(int c) = 0; // change re/im of channel c (bins 0..N/2; the mirror is made after)
    virtual void sample(double, double) {}
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty || first) {
            const double m = clampd(p.nnNum("mix", 100), 0, 100) / 100;
            if (first) mixS.snap(m); else mixS.set(m);
            params(); first = false; dirty = false;
        }
        const double g = 1.0 / (OS * .375);
        for (int i = 0; i < n; i++) {
            const double in[2] = {L[i], R ? R[i] : L[i]}, m = mixS.tick();
            sample(in[0], in[1]);
            for (int c = 0; c < 2; c++) {
                const double dry = inb[c][wp];
                inb[c][wp] = in[c];
                (c ? oR : oL)[i] = (float)(dry * (1 - m) + outb[c][wp] * g * m);
                outb[c][wp] = 0;
            }
            wp = (wp + 1) & (N - 1);
            if (++cnt >= H) { cnt = 0; frames(); }
        }
    }
    void frames() {
        hop();
        for (int c = 0; c < 2; c++) {
            const double* ib = inb[c].data();
            for (int i = 0; i < N; i++) { re[i] = ib[(wp + i) & (N - 1)] * win[i]; im[i] = 0; }
            fft.run(re.data(), im.data(), false);
            spectrum(c);
            for (int k = 1; k < N / 2; k++) { re[N - k] = re[k]; im[N - k] = -im[k]; }
            im[0] = 0; im[N / 2] = 0;
            fft.run(re.data(), im.data(), true);
            double* ob = outb[c].data();
            for (int i = 0; i < N; i++) ob[(wp + i) & (N - 1)] += re[i] * win[i];
        }
    }
    void flushTiny() override {}
};

// ---------- Resonance Suppressor ----------
// task ASG2 (14 Dec): a key input (lane K's sidechain row, f.p.sc, as the web's al-asgreson). With a key, a bin is pulled down
// where the KEY pokes out of this sound's smoothed spectrum (key level / smoothed input level, the same threshold and
// curve), so the sound makes room exactly at the key's partials (soothe2's sidechain style). The key is buffered and
// windowed like the input, so both stay aligned. No key: the code path and every number are as before.
struct Reson : Stft {
    std::vector<double> gr[2], mag, sm, pre;
    std::vector<double> kin[2], kre, kim, kmag;   // task ASG2
    const float* kL = nullptr; const float* kR = nullptr; int ki = 0; bool kOn = false;
    double depth = .5, sel = 1, lo = 80, hi = 12000, att = .5, rel = .1, floorG = .125, soft = 1, grAvg = 0, grMax = 0, grA0 = 0, grM0 = 0;
    int w = 24;
    explicit Reson(RenderContext& c) : Stft(c) {
        for (auto& g : gr) g.assign(NH, 1.0);
        mag.assign(NH, 0); sm.assign(NH, 0); pre.assign(NH + 1, 0);
        for (auto& k : kin) k.assign(N, 0);
        kre.assign(N, 0); kim.assign(N, 0); kmag.assign(NH, 0);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        kL = keyL ? keyL + keyPos : nullptr; kR = keyR ? keyR + keyPos : kL; ki = 0; kOn = kL != nullptr;
        Stft::process(L, R, oL, oR, n);
    }
    void sample(double, double) override { if (kL) { kin[0][wp] = kL[ki]; kin[1][wp] = kR[ki]; ki++; } }
    void params() override {
        depth = clampd(p.nnNum("depth", 50), 0, 100) / 100;
        sel = std::max(.2, p.nnNum("sel", 1));
        const double shp = clampd(p.nnNum("sharp", 8), 1, 40);
        w = std::max(2, (int)std::lround(shp * 3));
        lo = clampd(p.orNum("lo", 80), 10, 22000); hi = clampd(p.orNum("hi", 12000), 10, 24000);
        const double hs = (double)H / sr;
        att = 1 - std::exp(-hs / std::max(.001, clampd(p.orNum("att", 10), .1, 1000) / 1000));
        rel = 1 - std::exp(-hs / std::max(.001, clampd(p.orNum("rel", 120), 1, 5000) / 1000));
        floorG = dbToGain(-clampd(p.nnNum("max", 18), 0, 60));
        soft = p.is("mode", "soft") ? .6 : 1;
    }
    void spectrum(int c) override {
        const double fpb = sr / N;
        for (int k = 0; k < NH; k++) mag[k] = std::hypot(re[k], im[k]);
        if (kOn) {   // task ASG2: the key's spectrum, same window and frame
            const double* kb = kin[c].data();
            for (int i = 0; i < N; i++) { kre[i] = kb[(wp + i) & (N - 1)] * win[i]; kim[i] = 0; }
            fft.run(kre.data(), kim.data(), false);
            for (int k = 0; k < NH; k++) kmag[k] = std::hypot(kre[k], kim[k]);
        }
        const double* dm = kOn ? kmag.data() : mag.data();
        pre[0] = 0; for (int k = 0; k < NH; k++) pre[k + 1] = pre[k] + mag[k];
        for (int k = 0; k < NH; k++) { const int a = std::max(0, k - w), b = std::min(NH - 1, k + w); sm[k] = (pre[b + 1] - pre[a]) / (b - a + 1) + 1e-9; }
        std::vector<double>& g = gr[c];
        const double th = .35 / sel, amt = depth * 2.2 * soft;
        double sum = 0, mx = 1; int nb = 0;
        for (int k = 1; k < NH - 1; k++) {
            const double f = k * fpb;
            double t = 1;
            if (f >= lo && f <= hi) {
                const double over = std::max(0.0, std::log2(dm[k] / sm[k] + 1e-30) - th);
                if (over > 0) t = std::exp2(-over * amt);
            }
            const double tg = std::max(floorG, t), g0 = g[k];
            g[k] = g0 + (tg - g0) * (tg < g0 ? att : rel);
            re[k] *= g[k]; im[k] *= g[k];
            if (f >= lo && f <= hi) { sum += g[k]; nb++; mx = std::min(mx, g[k]); }
        }
        // task NB (GEM note, 9 Dec): both channels are read; the meters show the channel with more reduction, so a
        // right-panned sound no longer reads as flat (the left channel is held until the right one of the same hop).
        const double av = gainToDb(nb ? sum / nb : 1), mxd = gainToDb(mx);
        if (c == 0) { grA0 = av; grM0 = mxd; }
        else { grAvg = std::min(grA0, av); grMax = std::min(grM0, mxd); }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"grAvgDb", grAvg}, {"grMaxDb", grMax}}; }
};

// ---------- Pitch Shifter (and, with auto, Pitch Correction) ----------
struct PShift : Stft {
    const bool autoTune;
    std::vector<double> lastP[2], sumP[2], mag, fr, smg, sf, env, pre;
    double lr = 0, lrT = 0, rr = 1, fShift = 1, f0 = 0, tg = 0, rShow = 1, r = 1;
    bool keep = true, mask[12];
    double speed = 20, amount = 1, tune = 0;
    // YIN: the last N mono samples
    std::vector<float> dc, yd;
    std::vector<double> yr, yi, zr, zi, pre2;
    int dw = 0;
    PShift(RenderContext& c, bool a) : Stft(c), autoTune(a) {
        for (int i = 0; i < 2; i++) { lastP[i].assign(NH, 0); sumP[i].assign(NH, 0); }
        mag.assign(NH, 0); fr.assign(NH, 0); smg.assign(NH, 0); sf.assign(NH, 0); env.assign(NH, 1); pre.assign(NH + 1, 0);
        dc.assign(N, 0); yd.assign(N / 2 + 2, 0);
        yr.assign(N, 0); yi.assign(N, 0); zr.assign(N, 0); zi.assign(N, 0); pre2.assign(N + 1, 0);
        for (bool& m : mask) m = true;
    }
    void params() override {
        if (!autoTune) {
            lrT = clampd(p.orNum("pitch", 0), -48, 48) / 12 + clampd(p.orNum("fine", 0), -100, 100) / 1200;
            fShift = std::exp2(clampd(p.orNum("formant", 0), -24, 24) / 12);
        } else {
            lrT = 0; fShift = 1;
            speed = clampd(p.nnNum("speed", 20), 0, 1000); amount = clampd(p.nnNum("amount", 100), 0, 100) / 100; tune = clampd(p.orNum("tune", 0), -100, 100);
            // the scale: the custom notes, else the named scale moved to the key (the page's pcMask)
            const JValue& mk = p.at("mask");
            bool any = false;
            if (p.truthy("cus") && mk.t == JValue::Array && mk.a.size() >= 12) {
                for (int i = 0; i < 12; i++) { const JValue& v = mk.a[i]; mask[i] = v.t == JValue::Bool ? v.b : (v.t == JValue::Number && v.n != 0); any |= mask[i]; }
            } else {
                static const struct { const char* n; int s[12]; int k; } SC[] = {
                    {"chrom", {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}, 12}, {"major", {0, 2, 4, 5, 7, 9, 11}, 7}, {"minor", {0, 2, 3, 5, 7, 8, 10}, 7},
                    {"pentmaj", {0, 2, 4, 7, 9}, 5}, {"pentmin", {0, 3, 5, 7, 10}, 5}, {"harm", {0, 2, 3, 5, 7, 8, 11}, 7},
                    {"dorian", {0, 2, 3, 5, 7, 9, 10}, 7}, {"blues", {0, 3, 5, 6, 7, 10}, 6}};
                const std::string sn = p.orStr("scaleN", "chrom");
                int si = 0; for (int i = 0; i < 8; i++) if (sn == SC[i].n) si = i;
                const int key = ((int)p.orNum("key", 0) % 12 + 12) % 12;
                for (bool& m : mask) m = false;
                for (int j = 0; j < SC[si].k; j++) mask[(SC[si].s[j] + key) % 12] = true;
                any = true;
            }
            if (!any) for (bool& m : mask) m = true;
        }
        keep = p.notFalse("keep");
        if (first) lr = lrT;
    }
    void sample(double l, double r2) override { dc[dw] = (float)((l + r2) * .5); dw = (dw + 1) & (N - 1); }
    // YIN's difference function from one correlation by FFT (d(t) = e(a) + e(b_t) - 2 r(t)): 3 FFTs a hop instead of
    // the web's 640 x 760 products (6 % of a core per instance in the first version)
    double yin() {
        const int W = 1400, maxL = std::min((int)(sr / 70), 640), minL = (int)(sr / 1000);
        if (maxL >= W) return 0;
        const int J = W - maxL;
        double* xr = yr.data(); double* xi = yi.data(); double* ar = zr.data(); double* ai = zi.data();
        for (int i = 0; i < N; i++) { const double v = i < W ? (double)dc[(dw + i) & (N - 1)] : 0.0; xr[i] = v; xi[i] = 0; ar[i] = i < J ? v : 0.0; ai[i] = 0; }
        double ea = 0; for (int j = 0; j < J; j++) ea += ar[j] * ar[j];
        if (ea < 1e-8 * J) return 0;   // task NB 1.35: silence (under -80 dBFS rms) has no pitch (it read 1000 Hz)
        std::vector<double>& pb = pre2; pb[0] = 0; for (int i = 0; i < W; i++) pb[i + 1] = pb[i] + xr[i] * xr[i];
        fft.run(xr, xi, false); fft.run(ar, ai, false);
        for (int k = 0; k < N; k++) { const double r2 = ar[k] * xr[k] + ai[k] * xi[k], i2 = ar[k] * xi[k] - ai[k] * xr[k]; xr[k] = r2; xi[k] = i2; }
        fft.run(xr, xi, true);   // xr[t] = sum a[j] x[j + t]
        double run = 0;
        for (int t = 1; t <= maxL; t++) {
            const double s = std::max(0.0, ea + (pb[t + J] - pb[t]) - 2 * xr[t]);
            run += s;
            yd[t] = (float)(s * t / std::max(1e-12, run));
        }
        int best = -1;
        for (int t = minL; t < maxL; t++) if (yd[t] < .15f) { while (t + 1 < maxL && yd[t + 1] < yd[t]) t++; best = t; break; }
        if (best < 1) return 0;
        const double a = yd[best - 1], b = yd[best], c = yd[best + 1], den = a - 2 * b + c, sh = den != 0 ? .5 * (a - c) / den : 0;
        return sr / (best + sh);
    }
    void hop() override {
        const double hs = (double)H / sr;
        lr += (lrT - lr) * (1 - std::exp(-hs / .008));
        if (std::fabs(lr - lrT) < 1e-7) lr = lrT;
        r = std::exp2(lr);
        if (autoTune) {
            double raw = 1;
            f0 = yin();
            if (f0 > 0) {
                const double midi = 69 + 12 * std::log2(f0 / 440);
                double best = midi, bd = 99;
                const int base = (int)std::lround(midi);
                for (int m = base - 7; m <= base + 7; m++) if (mask[((m % 12) + 12) % 12]) { const double d = std::fabs(m - midi); if (d < bd) { bd = d; best = m; } }
                tg = best + tune / 100;
                raw = std::pow(std::exp2((tg - midi) / 12), amount);
            } else tg = 0;
            const double a = speed <= 1 ? 1 : 1 - std::exp(-hs * 1000 / speed);
            rr += (raw - rr) * a;
            r *= rr;
        } else if (hc % 3 == 2) {   // task NB 1.35: the Pitch Shifter's keyboard shows the detected note (display only)
            f0 = yin(); tg = f0 > 0 ? 69 + 12 * std::log2(f0 / 440) + 12 * lr : 0;
        }
        rShow = r;
        if (++hc % 3 == 0) drSeq++;   // task NB 1.35: one report every 3 hops, as the web worklet posts
    }
    void spectrum(int c) override {
        const double fpb = sr / N, ex = kTau * H / N;
        std::vector<double>& lp = lastP[c]; std::vector<double>& sp = sumP[c];
        for (int k = 0; k < NH; k++) {
            const double m = std::hypot(re[k], im[k]), ph = std::atan2(im[k], re[k]);
            double t = ph - lp[k]; lp[k] = ph;
            t -= k * ex; t -= kTau * std::nearbyint(t / kTau);
            mag[k] = m; fr[k] = (k + OS * t / kTau) * fpb;
        }
        if (keep) {   // the envelope: a moving average over 2 x wd + 1 bins, centred
            const int wd = std::max(2, N / 72);
            pre[0] = 0; for (int k = 0; k < NH; k++) pre[k + 1] = pre[k] + mag[k];
            for (int k = 0; k < NH; k++) { const int a = std::max(0, k - wd), b = std::min(NH - 1, k + wd); env[k] = (pre[b + 1] - pre[a]) / (b - a + 1) + 1e-9; }
        }
        std::fill(smg.begin(), smg.end(), 0.0); std::fill(sf.begin(), sf.end(), 0.0);
        for (int k = 0; k < NH; k++) {
            const int j = (int)std::floor(k * r + .5);
            if (j < NH) { smg[j] += (keep ? mag[k] / env[k] : mag[k]) * r; sf[j] = fr[k] * r; }
        }
        if (keep) for (int j = 0; j < NH; j++) {
            const double sk = j / fShift; const int i0 = (int)sk; const double f2 = sk - i0;
            const double e = i0 + 1 < NH ? env[i0] * (1 - f2) + env[i0 + 1] * f2 : env[std::min(NH - 1, i0)];
            smg[j] *= e;
        }
        for (int k = 0; k < NH; k++) {
            double t = (sf[k] - k * fpb) / fpb; t = kTau * t / OS; t += k * ex;
            double s = sp[k] + t; s -= kTau * std::nearbyint(s / kTau); sp[k] = s;
            re[k] = smg[k] * std::cos(s); im[k] = smg[k] * std::sin(s);
        }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"f0", f0}, {"tg", tg}, {"r", rShow}}; }
    // task NB 1.35 (task GEM's notes): the display report ("dr" in the meter line): f0 in Hz (0 = no pitch), tg the target
    // note (MIDI, cents as fractions; the Pitch Shifter: the shifted note) and r the ratio, for the keyboard and the pitch lines
    uint32_t drSeq = 0; int hc = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)f0; o[1] = (float)tg; o[2] = (float)rShow; return 3; }
};

struct PitchShifter : PShift { explicit PitchShifter(RenderContext& c) : PShift(c, false) {} };
struct PitchCorrect : PShift { explicit PitchCorrect(RenderContext& c) : PShift(c, true) {} };

}  // namespace stft
}  // namespace al
