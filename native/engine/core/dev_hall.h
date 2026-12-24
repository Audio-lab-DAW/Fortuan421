// Hall reverb ('hall'): the lush one, with Size, Modulation, Shimmer and Freeze. Rebuilt on the ring the Mixer's
// Stage taught (dsp/al_ring.h, docs/reverb-ring.md). Ilja, 24 Dec 2026: "use what you learned here to implement it
// into other devices like Reverb and other appropriate devices".
//
// Before, it was eight delay lines with four all-passes a side in front: for its first tenth of a second one heard
// single echoes (a third of the density of a real room's sound), a plate rang on few notes, Shimmer was thin, and a
// Size move bent the pitch of what rang. Now it is the ring: 32 lines (16 in the light form) behind the lossless
// diffuser, so it is dense from its first moment; Hall and Plate keep the old lines' span (35 to 115 ms and 8 to 23 ms,
// times Size), so the sound still begins when it did.
// Kept from the old device, so every preset and every song stays what it was:
//   - how long it rings at every frequency: Decay at the bottom, and the highs dying as the old device's made them
//     die: its one-pole low pass at Damp once per trip, and what its straight-line reads between the samples lost at
//     the very top, both as loss per second, so they hold for lines of any length;
//   - its tone: the output hears the lines before their losses, as the old one did (a bright first sound, then the
//     tail darkens);
//   - its loudness: the wet sound holds the energy the old eight lines gave for the same Decay, Size and mode;
//   - pre-delay, the one-pole Low cut, Duck (5 ms up, 300 ms down), Width as mid and side, Mix as a crossfade with
//     the wet gain of 1.3, the output gain.
// Better: Diffusion is the length of the diffuser's smear (Plate never under 60 %, as before); Modulation swings every
// fourth line three times as far as the old one swung all of them, read through twelve samples so no top is lost and
// a frozen sound never grows; Shimmer moves a share of four lines an octave up, band-limited, with the lows kept out
// and nothing lost on the way (the old one threw away up to half of what went round, so a shimmering plate set to
// seven seconds was gone after two), and the knob now says how fast the sound climbs per second: a plate, whose
// lines are a fifth as long, climbs as slowly as a hall, and Size does not change it; Freeze loses nothing and lets nothing in; a new Size or Diffusion fades from the old lines to the new ones
// in 43 ms (no pitch bend, no click), a new Decay or Damp in 21 ms. No latency.
// _sq (the song's High quality / Eco): "classic" or "eco" is the light form (16 lines).
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "../../dsp/al_ring.h"
#include "device.h"

namespace al {
namespace hall {

using namespace al::dsp;

// the old device's eight lines, in samples at 44.1 kHz: its span, its loudness and its damping come from them
constexpr int kOldHall[8] = {1553, 1867, 2237, 2677, 3187, 3733, 4339, 5051};
constexpr int kOldPlate[8] = {353, 419, 503, 577, 673, 761, 853, 1013};

// What the knobs ask of the ring, and how loud it must be for the old device's level
struct HallPlan {
    ring::Set set; double tOld = 0.07, keepOld = 0.5, trim = 1;
    static constexpr double kHallT = 24644 / 8.0 / 44100.0;      // the hall's mean line at Size 1 (seconds)
    void make(bool plate, bool light, double size, double decay, double damp, double diff, double mod, double rate, double shim, bool freeze) {
        const int* L = plate ? kOldPlate : kOldHall;
        tOld = 0; keepOld = 0;
        for (int i = 0; i < 8; i++) { const double t = L[i] / 44100.0 * size; tOld += t / 8; keepOld += std::exp(-13.815510557964274 * t / decay) / 8; }
        ring::Set& s = set;
        s.lines = light ? 16 : 32; s.seed = plate ? 30 : 37;      // the evenest of forty layouts each (every octave within 0.8 dB at three sizes)
        s.tMin = L[0] / 44100.0 * size; s.tMax = L[7] / 44100.0 * size;
        s.dif = (0.05 + 0.95 * (plate ? std::max(diff, 0.6) : diff)) * (plate ? 0.020 : 0.040);
        // the highs: on top of Decay's loss, what the old device's one-pole at Damp took on each trip round its lines,
        // and what its straight-line reads between the samples took at the very top (0.79 dB at 8 kHz per trip at
        // 48 kHz, whatever Damp said: a plate, with five times as many trips a second, lost its top five times as fast)
        s.rt[0] = s.rt[1] = s.rt[2] = decay; s.f1 = 400; s.pole = damp; s.poleT = tOld; s.top8 = 0.79 / tOld;
        s.air = 0; s.hold = freeze; s.rawOut = true;
        s.mod = mod * (plate ? 10 : 16) / 44100.0 * 3; s.rate = rate;
        // Shimmer: the share of a shimmer line that goes up per trip is the knob's share at the hall's Size 1 and
        // follows the lines' length from there, so the climb takes the same time in every mode and size
        const double sh = std::sin(std::min(1.0, std::max(0.0, shim)) * 1.5707963267948966);
        s.shim = std::asin(std::sqrt(std::min(1.0, sh * sh * tOld / kHallT))) / 1.5707963267948966;
        // measured on all presets with music's spectrum through a loudness meter's curve: the old plate rang on few
        // notes and was 1 dB louder than its lines' energy says
        trim = plate ? 1.1220185 : 1;
    }
    // the gain on the ring's output: the old lines' energy (half an impulse into four of eight lines per side, heard
    // before their losses) over this ring's
    double gain(const ring::Plan& p, double sr) const { return trim * std::sqrt(0.5 / std::max(1e-9, 1 - keepOld) / std::max(1e-9, p.energy(set, sr, 1))); }
};

struct Hall : Processor {
    static constexpr double WG = 1.3;
    static constexpr int kChunk = 64;
    const double sr;
    ring::Ring rg;
    stage::Mirror pre[2];
    // what the knobs ask (read when something changed)
    bool dirty = true, first = true, plate = false, light = false, freeze = false;
    double size = 1, decay = 2.8, damp = 7000, diff = 0.7, mod = 0.35, rate = 0.6, shim = 0;
    double gWet = 1; float gW = 1, gK = 0;      // the ring's gain, and where it is on its way there
    Smoother lcS, duckS, widS, mixS, outS;
    double hpL = 0, hpR = 0, tpL = 0, tpR = 0, kTop = 1, e = 0;
    int pd = 0, pdOld = 0, pdWant = 0; double pdX = 1, pdStep = 0;
    long quiet = 0; bool asleep = true;

    explicit Hall(RenderContext& c) : sr(c.sampleRate) {
        rg.prepare(sr, 0.24, 0.045, 0.0012);
        for (auto& m : pre) m.init((int)(0.51 * sr) + kChunk + 8);
        for (Smoother* s : {&lcS, &duckS, &widS, &mixS, &outS}) s->setTime(8, sr);
        gK = (float)(1 - std::exp(-1 / (0.010 * sr))); pdStep = 1 / (0.03 * sr);
        // the old device read its lines between the samples by a straight line, which took 0.79 dB at 8 kHz (3 dB at
        // 16 kHz) on every trip, the first one too: the first sound's share of that is taken here, the rest in the ring
        kTop = ring::poleFor(std::pow(10.0, -0.079), 2 * stage::kPi * std::min(8000.0, 0.4 * sr) / sr);
    }
    bool runsOnSilence() const override { return true; }      // the tail (and Freeze) rings on after the input stops
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void flushTiny() override { z(hpL); z(hpR); z(tpL); z(tpR); z(e); }

    void targets() {
        auto to = [&](Smoother& s, double v) { if (first) s.snap(v); else s.set(v); };
        auto num = [&](const char* k, double d, double lo, double hi) { const double v = p.nnNum(k, d); return std::isfinite(v) ? clampd(v, lo, hi) : d; };
        const bool pl = p.is("mode", "plate"), fzz = p.truthy("freeze");
        const JValue& q = p.at("_sq"); const bool lt = q.t == JValue::String && (q.s == "classic" || q.s == "eco");
        const double sz = num("size", 1, .5, 2), dec = num("decay", 2.8, .2, 30), dmp = num("damp", 7000, 500, 20000), dif = num("diff", 70, 0, 100) / 100,
                     md = num("mod", 35, 0, 100) / 100, rt = num("rate", .6, .05, 3), sh = num("shim", 0, 0, 100) / 100;
        pdWant = (int)std::lround(num("pdl", 20, 0, 500) * .001 * sr);
        to(lcS, num("lowcut", 80, 20, 1000)); to(duckS, num("duck", 0, 0, 100) / 100); to(widS, num("width", 100, 0, 200) / 100);
        to(mixS, num("mix", 30, 0, 100) / 100); to(outS, num("out", 0, -24, 24));
        if (first || pl != plate || lt != light || fzz != freeze || sz != size || dec != decay || dmp != damp || dif != diff || md != mod || rt != rate || sh != shim) {
            plate = pl; light = lt; freeze = fzz; size = sz; decay = dec; damp = dmp; diff = dif; mod = md; rate = rt; shim = sh;
            HallPlan h; h.make(plate, light, size, decay, damp, diff, mod, rate, shim, freeze);
            rg.set(h.set);
            // while frozen the level stays what it was
            if (!freeze || first) { ring::Set s = h.set; s.hold = false; gWet = h.gain(rg.planOf(s), sr); }
            if (first || asleep) gW = (float)gWet;
        }
        first = false;
    }

    void process(const float* iL, const float* iR, float* oL, float* oR, int n) override {
        NodeFloatState fz_;
        if (dirty || first) { targets(); dirty = false; }
        if (!iR) iR = iL;
        for (int at = 0; at < n; at += kChunk) chunk(iL + at, iR + at, oL + at, oR + at, std::min((int)kChunk, n - at));
    }

  private:
    void chunk(const float* iL, const float* iR, float* oL, float* oR, int n) {
        float peak = 0; for (int t = 0; t < n; t++) peak = std::max(peak, std::max(std::fabs(iL[t]), std::fabs(iR[t])));
        if (asleep) { pd = pdOld = pdWant; pdX = 1; gW = (float)gWet; }      // nothing rings: every knob is where it is asked
        if (peak > 1e-7f && !freeze) { quiet = 0; asleep = false; }
        if (asleep) {      // the dry sound alone (a frozen ring with nothing in it stays silent)
            for (int t = 0; t < n; t++) {
                lcS.tick(); duckS.tick(); widS.tick();
                const double g = (1 - mixS.tick()) * dbToGain(outS.tick());
                oL[t] = (float)(iL[t] * g); oR[t] = (float)(iR[t] * g);
            }
            return;
        }
        // pre-delay (a new length fades in over 30 ms), then the low cut (6 dB an octave)
        float x[2][kChunk];
        if (pdX >= 1 && pd != pdWant) { pdOld = pd; pd = pdWant; pdX = 0; }
        pre[0].write(iL, n); pre[1].write(iR, n);
        {
            const float* a0 = pre[0].past(n + pd); const float* a1 = pre[1].past(n + pd);
            const float* b0 = pre[0].past(n + pdOld); const float* b1 = pre[1].past(n + pdOld);
            double xf = pdX;
            for (int t = 0; t < n; t++) {
                double vl = a0[t], vr = a1[t];
                if (xf < 1) { xf = std::min(1.0, xf + pdStep); vl = b0[t] + (vl - b0[t]) * xf; vr = b1[t] + (vr - b1[t]) * xf; }
                const double ahp = 1 - std::exp(-kTau * lcS.tick() / sr);
                hpL += ahp * (vl - hpL); hpR += ahp * (vr - hpR);
                tpL += kTop * (vl - hpL - tpL); tpR += kTop * (vr - hpR - tpR);
                x[0][t] = (float)tpL; x[1][t] = (float)tpR;
            }
            pdX = xf;
        }
        float wl[kChunk], wr[kChunk];
        rg.process(x[0], x[1], wl, wr, n);
        // out: the wet sound's level, its width, the duck, the mix
        const double ca = std::exp(-1 / (.005 * sr)), cr = std::exp(-1 / (.3 * sr));
        float outPeak = 0;
        for (int t = 0; t < n; t++) {
            gW += gK * ((float)gWet - gW);
            const double xl = iL[t], xr = iR[t], pk = std::max(std::fabs(xl), std::fabs(xr));
            e = pk > e ? e + (pk - e) * (1 - ca) : e + (pk - e) * (1 - cr);
            const double tl = (double)wl[t] * gW, tr = (double)wr[t] * gW;
            const double M = (tl + tr) * .5, S = (tl - tr) * .5 * widS.tick(), gd = 1 - duckS.tick() * std::min(1.0, e * 3);
            const double yl = (M + S) * gd, yr = (M - S) * gd, mix = mixS.tick(), og = dbToGain(outS.tick());
            outPeak = std::max(outPeak, (float)std::max(std::fabs(yl), std::fabs(yr)));
            oL[t] = (float)(xl * (1 - mix) * og + yl * mix * WG * og); oR[t] = (float)(xr * (1 - mix) * og + yr * mix * WG * og);
        }
        // a second of nothing in and nothing out (under -140 dB): sleep. A frozen sound never gets there.
        if (peak <= 1e-7f && outPeak < 1e-7f) {
            quiet += n;
            if (quiet >= (long)sr + pd) {
                asleep = true; quiet = 0; rg.rest();
                for (auto& m : pre) m.clear();
                hpL = hpR = tpL = tpR = e = 0;
            }
        } else quiet = 0;
    }
};

}  // namespace hall
}  // namespace al
