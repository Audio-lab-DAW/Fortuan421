// Phaser ('phaser') and Blur ('blur') in the native engine (task NB FX, 2 Dec, run 38).
//
// Written fresh on the shared toolkit (native/dsp, streamline N1 N6) from the web versions (mkPhaser and mkFx2's
// 'blur' in index.html): the same sound design, not bit for bit (N5: 'does it work' checks only).
// Phaser: six allpass stages (TPT SVF allpass, Q 0.6) swept by a sine LFO around 900 Hz (+-700 Hz at depth 100),
//   the last stage fed back into the first (fb x 0.85), dry (1 - mix/2) plus wet (mix). Both channels share the LFO.
// Blur: four delay lines per channel at size x (1 + (R - 1) x spread) with R = 1, 1.31, 1.73, 2.07, each wobbled
//   +-2.5 ms by a 0.23 Hz LFO (alternate signs); their sum x hold/4 goes through a low pass (tone) back into the
//   lines; lines 1 and 3 (folded to mono) make the left wet, 2 and 4 the right; out = dry + wet x mix x 1.4.
//   Better than the web: the loop's low pass has no resonant peak (Q 0.707) and a soft limit keeps hold 99 % from
//   running away; small changes of the lines' times glide like the web's setTargetAtTime (50 ms), a jump of more than
//   40 ms crossfades from the old tap to the new one over 30 ms (the web sweeps the tape there: a loud swoop).
// Every knob glides on sounding audio (8 ms; the blur's times 50 ms). No look-ahead: no latency to report.
#pragma once
#include <cmath>
#include "../../dsp/al_dsp.h"
#include "device.h"

namespace al {
namespace fx2 {

using namespace al::dsp;

struct Phaser : Processor {
    const double sr;
    Svf st[2][6];
    Smoother rateS, depS, fbS, mixS;
    double ph = 0, last[2] = {0, 0};
    int cnt = 0; bool first = true, dirty = true;
    explicit Phaser(RenderContext& c) : sr(c.sampleRate) { for (Smoother* s : {&rateS, &depS, &fbS, &mixS}) s->setTime(8, sr); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void targets() {
        auto to = [&](Smoother& s, double v) { if (first) s.snap(v); else s.set(v); };
        to(rateS, clampd(p.nnNum("rate", .35), .02, 8));
        to(depS, clampd(p.nnNum("depth", 70), 0, 100) / 100);
        to(fbS, clampd(p.nnNum("fb", 45), 0, 90) / 100 * .85);
        to(mixS, clampd(p.nnNum("mix", 50), 0, 100) / 100);
        first = false;
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty || first) { targets(); dirty = false; }
        for (int i = 0; i < n; i++) {
            const double rate = rateS.tick(), dep = depS.tick(), fb = fbS.tick(), mix = mixS.tick();
            ph += rate / sr; if (ph >= 1) ph -= 1;
            if ((cnt++ & 3) == 0) {   // the sweep moves the stages every 4 frames (smooth: under 1 Hz of step at 8 Hz rate)
                const double f = std::max(20.0, 900 + 700 * dep * std::sin(kTau * ph));
                for (auto& ch : st) for (Svf& s : ch) s.set(f, .6, sr);
            }
            const double in[2] = {L[i], R ? R[i] : L[i]};
            for (int c = 0; c < 2; c++) {
                double x = in[c] + fb * last[c];
                for (Svf& s : st[c]) x = s.tickMode(x, Svf::AllPass);
                last[c] = flush(x);
                (c ? oR : oL)[i] = (float)(in[c] * (1 - mix * .5) + x * mix);
            }
        }
    }
    std::vector<std::pair<std::string, double>> meters() const override { return {{"ph", ph}}; }
    void flushTiny() override { z(last[0]); z(last[1]); }
};

struct Blur : Processor {
    const double sr;
    static constexpr double RT[4] = {1, 1.31, 1.73, 2.07};
    DelayLine d[4][2];
    Svf lp[2];
    Smoother tS[4], holdS, mixS, toneS;
    Lfo lfo;
    double fbk[2] = {0, 0}, oldD[4] = {0, 0, 0, 0}, xf[4] = {1, 1, 1, 1}, xstep = 0;
    int cnt = 0; bool first = true, dirty = true;
    explicit Blur(RenderContext& c) : sr(c.sampleRate) {
        for (auto& a : d) for (auto& x : a) x.allocate((size_t)(sr * 3.3));   // 1.5 s x 2.07 + the wobble
        for (auto& s : tS) s.setTime(50, sr);
        for (Smoother* s : {&holdS, &mixS, &toneS}) s->setTime(8, sr);
        lfo.setRate(.23, sr);
        xstep = 1.0 / (0.03 * sr);
    }
    bool runsOnSilence() const override { return true; }   // the smear rings on after the input stops
    double tailSleepSec() const override { return 3.5; }   // task NB 1.21: the lines are 3.3 s
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    void targets() {
        auto to = [&](Smoother& s, double v) { if (first) s.snap(v); else s.set(v); };
        const double size = clampd(p.nnNum("size", .35), .03, 1.5), sp = .25 + clampd(p.nnNum("blur", 70), 0, 100) / 100 * .75;
        for (int j = 0; j < 4; j++) {
            const double nd = size * (1 + (RT[j] - 1) * sp) * sr;
            if (!first && std::fabs(nd - tS[j].v) > .04 * sr) { oldD[j] = xf[j] < .5 ? oldD[j] : tS[j].v; xf[j] = 0; tS[j].snap(nd); }
            else to(tS[j], nd);
        }
        to(holdS, clampd(p.nnNum("hold", 40), 0, 99) / 100 * .25);
        to(mixS, clampd(p.nnNum("mix", 40), 0, 100) / 100 * 1.4);
        to(toneS, std::log(clampd(p.nnNum("tone", 5000), 500, 16000)));
        if (first) { const double f = std::exp(toneS.v); lp[0].set(f, .7071, sr); lp[1].set(f, .7071, sr); }
        first = false;
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty || first) { targets(); dirty = false; }
        for (int i = 0; i < n; i++) {
            const double wob = lfo.tick(Lfo::Sine) * .0025 * sr, h = holdS.tick(), m = mixS.tick();
            if (toneS.moving()) { toneS.tick(); if ((cnt & 15) == 0 || !toneS.moving()) { const double f = std::exp(toneS.v); lp[0].set(f, .7071, sr); lp[1].set(f, .7071, sr); } }
            cnt++;
            const double in[2] = {L[i], R ? R[i] : L[i]};
            double y[4][2], wet[2] = {0, 0}, bus[2] = {0, 0};
            for (int j = 0; j < 4; j++) {
                const double w = j & 1 ? wob : -wob, D = std::max(1.0, tS[j].tick() + w);
                if (xf[j] < 1) {   // crossfading from the old tap (equal power)
                    xf[j] = std::min(1.0, xf[j] + xstep);
                    const double a = std::sin(xf[j] * kPi * .5), b = std::cos(xf[j] * kPi * .5), Do = std::max(1.0, oldD[j] + w);
                    for (int c = 0; c < 2; c++) { y[j][c] = a * d[j][c].read(D) + b * d[j][c].read(Do); bus[c] += y[j][c]; }
                } else
                    for (int c = 0; c < 2; c++) { y[j][c] = d[j][c].read(D); bus[c] += y[j][c]; }
                wet[j & 1] += .5 * (y[j][0] + y[j][1]);   // the web's channel merger folds each line to mono
            }
            for (int c = 0; c < 2; c++) {
                fbk[c] = lp[c].tickMode(bus[c] * h, Svf::LP);
                const double x = in[c] + fbk[c];
                const double s = sat::soft(x * .5) * 2;   // linear to about -6 dBFS, then a soft ceiling: hold 99 % cannot run away
                for (int j = 0; j < 4; j++) d[j][c].push(s);
            }
            oL[i] = (float)(in[0] + wet[0] * m);
            oR[i] = (float)(in[1] + wet[1] * m);
        }
    }
    void flushTiny() override { z(fbk[0]); z(fbk[1]); }
};

}  // namespace fx2
}  // namespace al
