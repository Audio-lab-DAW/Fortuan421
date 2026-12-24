// task NB FX run 48: the LFO Shaper ('shaper') in the native engine, written fresh from the page's device (ND('shaper'), shEval,
// shCyc). A drawn curve (p.pts: {x, y, c}, c bends a segment; p.smooth: cosine segments) repeats once per cycle (p.rsync: a note
// length on the song's tempo, or 'free': 1 / p.rate seconds) from the song's start, shifted by p.phase %, and moves one target:
//   vol    the gain: 1 - depth + depth x curve
//   filter a low pass (Q 1.4 dB, as the page's BiquadFilter) at fbase x 2^((curve - 1) x depth x 7200 cents / 1200)
//   pan    an equal-power stereo pan of (2 x curve - 1) x depth (the browser's StereoPanner on a stereo input)
// Better than the web (N6): the curve is computed at every sample from the song position (the page plays it from an 8 kHz table
// on a looping buffer started near the play time), depth and cutoff glide (6 ms), and the curve's own steps get a 0.5 ms edge,
// so a gate never clicks yet stays tight. Automation and bounce read the same song position, so both match playback.
// AudioLab's own code.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "../../dsp/al_biquad.h"
#include "device.h"

namespace al {
namespace lfosh {

struct Shaper : Processor {
    static constexpr double PI = 3.141592653589793;
    RenderContext& cx; const double sr;
    struct Pt { double x, y, c; };
    std::vector<Pt> pts;
    int tg = 0;            // 0 vol, 1 filter, 2 pan
    bool smooth = false, dirty = true, first = true, vInit = false;
    double cycBeats = 0, cycSec = 1, ph0 = 0, dT = 1, dC = 1, fT = 16000, fC = 16000, val = 0, kG, kE;
    double z1[2] = {0, 0}, z2[2] = {0, 0};
    explicit Shaper(RenderContext& c) : cx(c), sr(c.sampleRate) { pts.reserve(512); kG = 1 - std::exp(-1 / (.006 * sr)); kE = 1 - std::exp(-1 / (.0005 * sr)); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    static double noteBeats(const std::string& s) {
        static const char* K[] = {"1/32", "1/16", "1/16 dotted", "1/8 triplet", "1/8", "1/8 dotted", "1/4 triplet", "1/4", "1/4 dotted", "1/2", "1 bar", "2 bars", "4 bars"};
        static const double V[] = {.125, .25, .375, 1.0 / 3, .5, .75, 2.0 / 3, 1, 1.5, 2, 4, 8, 16};
        for (int i = 0; i < 13; i++) if (s == K[i]) return V[i];
        return 0;
    }
    void targets() {
        const JValue& t = p.at("tgt"); tg = (t.t == JValue::String && t.s == "filter") ? 1 : (t.t == JValue::String && t.s == "pan") ? 2 : 0;
        smooth = p.truthy("smooth");
        const JValue& rs = p.at("rsync");
        cycBeats = (rs.t == JValue::String && rs.s != "free") ? noteBeats(rs.s) : 0;
        if (rs.t == JValue::String && rs.s != "free" && cycBeats == 0) cycBeats = .5;   // an unknown length: the page's own default (1/8)
        const double r = p.nnNum("rate", 1); cycSec = 1 / std::max(.02, std::isfinite(r) ? r : 1);
        const double ph = p.orNum("phase", 0); ph0 = std::isfinite(ph) ? ph / 100 : 0;
        const double d = p.nnNum("depth", 100); dT = std::isfinite(d) ? std::max(0.0, std::min(1.0, d / 100)) : 1;
        const double fb = p.orNum("fbase", 16000); fT = std::isfinite(fb) ? std::max(200.0, std::min(20000.0, fb)) : 16000;
        pts.clear();
        const JValue& a = p.at("pts");
        if (a.t == JValue::Array) for (auto& q : a.a) {
            if (pts.size() >= 512) break;
            const double x = Params::toNumber(q["x"]), y = Params::toNumber(q["y"]); double c = Params::toNumber(q["c"]);
            if (!std::isfinite(x) || !std::isfinite(y)) continue;
            if (!std::isfinite(c)) c = 0;   // a.c||0
            pts.push_back({x, y, c});
        }
        if (first) { dC = dT; fC = fT; first = false; }
        dirty = false;
    }
    double shEval(double x) const {   // the page's shEval
        x = std::fmod(std::fmod(x, 1.0) + 1, 1.0);
        const size_t n = pts.size(); size_t i = 0;
        while (i + 2 < n && pts[i + 1].x <= x) i++;
        const Pt& a = pts[i]; const Pt& b = pts[std::min(n - 1, i + 1)];
        const double dx = std::max(1e-6, b.x - a.x);
        double t = std::max(0.0, std::min(1.0, (x - a.x) / dx));
        if (smooth) t = (1 - std::cos(PI * t)) / 2;
        const double c = a.c;
        t = c >= 0 ? std::pow(t, 1 + c * 3) : 1 - std::pow(1 - t, 1 - c * 3);
        return a.y + (b.y - a.y) * t;
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty) targets();
        if (pts.size() < 2) { for (int i = 0; i < n; i++) { oL[i] = L[i]; oR[i] = R[i]; } return; }
        const double bpm = double(cx.bpm) > 1 ? double(cx.bpm) : 120, F0 = winStart + winOff;
        const double cyc = cycBeats > 0 ? cycBeats * 60 / bpm : cycSec;   // seconds per cycle
        for (int i = 0; i < n; i++) {
            const double sec = double(cx.beat0) * 60 / bpm + (F0 + i) / sr;   // the song's time
            const double v = shEval(sec / cyc + ph0);
            if (!vInit) { val = v; vInit = true; } else val += (v - val) * kE;
            dC += (dT - dC) * kG; fC += (fT - fC) * kG;
            const double x = L[i], y = R[i];
            if (tg == 0) { const double g = 1 - dC + dC * val; oL[i] = (float)(x * g); oR[i] = (float)(y * g); if (g < drWin) drWin = g; }
            else if (tg == 2) {
                const double pan = std::max(-1.0, std::min(1.0, (2 * val - 1) * dC));
                if (pan <= 0) { const double a = (pan + 1) * PI / 2; oL[i] = (float)(x + y * std::cos(a)); oR[i] = (float)(y * std::sin(a)); }
                else { const double a = pan * PI / 2; oL[i] = (float)(x * std::cos(a)); oR[i] = (float)(y + x * std::sin(a)); }
                drMove = std::max(drMove, std::fabs(pan));
            } else {
                const double f = std::max(10.0, std::min(.49 * sr, fC * std::exp2((val - 1) * dC * 7200 / 1200)));
                static const double kQ = std::pow(10.0, 1.4 / 20);
                const auto q = dsp::Biquad::lowpass(f, kQ, sr);
                const double in[2] = {x, y}; double o[2];
                for (int s = 0; s < 2; s++) { o[s] = q.b0 * in[s] + z1[s]; z1[s] = q.b1 * in[s] - q.a1 * o[s] + z2[s]; z2[s] = q.b2 * in[s] - q.a2 * o[s]; }
                oL[i] = (float)o[0]; oR[i] = (float)o[1];
                drMove = std::max(drMove, (1 - val) * dC);
            }
        }
        if ((drCnt += n) >= 512) { drCnt = 0; drLow = drWin; drFar = drMove; drWin = 1; drMove = 0; drSeq++; }
    }
    // the display report (the Mixer's live sign), of the last 512 frames: the lowest gain (Volume), and how far the curve moved
    // the filter or the pan away from rest, 0 to 1
    double drWin = 1, drLow = 1, drMove = 0, drFar = 0; int drCnt = 0; uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override { seq = drSeq; o[0] = (float)drLow; o[1] = (float)drFar; return 2; }
    void flushTiny() override { for (int s = 0; s < 2; s++) { z(z1[s]); z(z2[s]); } }
};


// task NB FX run 48: the Phase Rotate ('ftrot', lane C's FT-F18b): one all-pass biquad (Q 0.5) whose centre gives a phase lag of
// Shift (p.deg, 0 to 355 degrees) at Reference (p.hz); the level stays. The centre is the page's ftRotF0 (bisection on the analog
// prototype); it glides in log frequency over about 8 ms (the page: 30 ms), so turning Shift never clicks.
struct PhaseRot : Processor {
    static constexpr double PI = 3.141592653589793, Q = .5;
    const double sr; double fT = 0, lf = 0, x1[2] = {0, 0}, x2[2] = {0, 0}, y1[2] = {0, 0}, y2[2] = {0, 0}, b0 = 0, b1 = 0, kG; bool dirty = true, first = true, glide = true;
    explicit PhaseRot(RenderContext& c) : sr(c.sampleRate) { kG = 1 - std::exp(-1 / (.008 * sr)); }
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    static double f0(double deg, double hz, double sr) {
        const double d = std::max(0.0, std::min(355.0, std::isfinite(deg) ? deg : 0)), f = std::max(10.0, std::min(1000.0, (std::isfinite(hz) && hz) ? hz : 50)), nyq = sr * .45;
        if (d < .5) return nyq;
        const double psi = d / 2 * PI / 180; double lo = -9, hi = 9;
        for (int i = 0; i < 60; i++) { const double m = (lo + hi) / 2, r = std::exp(m); if (std::atan2(r / Q, 1 - r * r) < psi) lo = m; else hi = m; }
        return std::max(1.0, std::min(nyq, f / std::exp((lo + hi) / 2)));
    }
    void coef() { const auto q = dsp::Biquad::allpass(std::exp(lf), Q, sr); b0 = q.b0; b1 = q.b1; }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty) { fT = std::log(f0(p.orNum("deg", 0), p.orNum("hz", 50), sr)); dirty = false; if (first) { lf = fT; first = false; coef(); } glide = true; }
        for (int i = 0; i < n; i++) {
            if (glide) { lf += (fT - lf) * kG; if (std::fabs(fT - lf) < 1e-9) { lf = fT; glide = false; } coef(); }
            const double in[2] = {L[i], R[i]};
            for (int s = 0; s < 2; s++) {   // all-pass: b2 = 1, a1 = b1, a2 = b0
                const double v = in[s], o = b0 * v + b1 * x1[s] + x2[s] - b1 * y1[s] - b0 * y2[s];
                x2[s] = x1[s]; x1[s] = v; y2[s] = y1[s]; y1[s] = o;
            }
            oL[i] = (float)y1[0]; oR[i] = (float)y1[1];
        }
    }
    void flushTiny() override { for (int s = 0; s < 2; s++) { z(x1[s]); z(x2[s]); z(y1[s]); z(y2[s]); } }
};

}  // namespace lfosh
}  // namespace al
