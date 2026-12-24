// task NB FX run 48: the Comb and Resonator ('comb', lane L's SND-18a, v0.552) in the native engine, written from lane L's notes
// (tools/engine-lab/snd/snd18_src.js, sndCmbCore): per side up to four tuned delay lines (the Chord menu's notes), each a
// feedback comb (Resonator: y = x + g LP(y[n-D])) or a feed-forward one (Notch: y = x + g LP(x[n-D])), g = 0.99 x Feedback;
// D = sr / f minus the loop low pass's own delay (the pitch stays exact), read by 4-point Lagrange (the standard since task SE2; p._sq 'classic' or 'eco': a straight line)
// or linearly; Spread tunes the sides up to 20 cents apart, Motion moves D with a slow sine (opposite on the sides), Drive bends
// the loop with tanh and leaves small signals alone; the wet sound x sqrt(1 - g^2) (Resonator) or 1 / sqrt(1 + g^2) (Notch),
// each note at 1 / sqrt(notes). Every knob glides per sample (10 ms; the delay 20 ms), so automation and turned knobs never
// click and the sound is the same at every block size. The ring goes on after the input stops; after 1 s of silence in and
// a ring under -200 dB the device sleeps (its lines cleared) until sound comes again. AudioLab's own code.
#pragma once
#include <cmath>
#include <cstring>
#include <vector>
#include "device.h"

namespace al {
namespace cmb {

struct Comb : Processor {
    static constexpr double PI = 3.141592653589793, LN2 = 0.6931471805599453, DBG = 0.11512925464970229;
    const double sr; int M = 0; double sm, sd, R;
    struct Line { std::vector<double> b; int wp = 0; double lp = 0, D = 0; bool on = false; };
    struct Side { double hx = 0, hy = 0; Line ln[4]; } ch[2];
    struct C { double g = 0, a = 0, dr = 0, mix = 0, out = 1, nr = 1, md = 0; } c, T;
    double W[4] = {0, 0, 0, 0}, tw[4] = {0, 0, 0, 0}, Db[2][4] = {{0}};
    int usedKN = -2; double ph = 0, rate = 0; bool hq = true, notch = false, first = true, dirty = true, sleeping = false; long quiet = 0; int cnt = 0;
    explicit Comb(RenderContext& cx) : sr(cx.sampleRate) {
        int n = 1; while (n < sr / 18 + 16) n *= 2; M = n - 1;
        for (auto& s : ch) for (auto& l : s.ln) l.b.assign((size_t)n, 0.0);
        sm = 1 - std::exp(-1 / (sr * .01)); sd = 1 - std::exp(-1 / (sr * .02)); R = 1 - 2 * PI * 10 / sr;
    }
    bool runsOnSilence() const override { return true; }   // the ring goes on after the input stops
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    static int chordOf(const JValue& v) {
        static const char* K[10] = {"single", "oct", "fifth", "power", "maj", "min", "sus", "min7", "maj7", "stack"};
        if (v.t == JValue::String) for (int i = 0; i < 10; i++) if (v.s == K[i]) return i;
        return 0;
    }
    void targets() {
        static const int CH[10][4] = {{0}, {0, 12}, {0, 7}, {0, 7, 12}, {0, 4, 7}, {0, 3, 7}, {0, 5, 7}, {0, 3, 7, 10}, {0, 4, 7, 11}, {0, 7, 12, 19}};
        static const int NV[10] = {1, 2, 2, 3, 3, 3, 3, 4, 4, 4};
        const auto cl = [](double v, double a, double b, double d) { return std::isfinite(v) ? std::max(a, std::min(b, v)) : d; };
        const JValue& q = p.at("_sq"); hq = !(q.t == JValue::String && (q.s == "classic" || q.s == "eco"));   // Lagrange is the standard (task SE2, 24 Dec 2026); a straight line only for light devices (p._sq 'classic' or 'eco')
        notch = p.is("mode", "notch");
        const int ci = chordOf(p.at("chord")), nv = NV[ci];
        const double g = cl(p.nnNum("fb", 85), -100, 100, 85) / 100 * .99, damp = cl(p.nnNum("damp", 8000), 200, 20000, 8000);
        const double a = 1 - std::exp(-2 * PI * damp / sr), comp = (1 - a) / a;
        T.g = g; T.a = a; T.dr = cl(p.nnNum("drive", 0), 0, 100, 0) / 100; T.mix = cl(p.nnNum("mix", 50), 0, 100, 50) / 100;
        T.out = std::exp(cl(p.nnNum("out", 0), -24, 24, 0) * DBG); T.nr = notch ? 1 / std::sqrt(1 + g * g) : std::sqrt(1 - g * g);
        T.md = cl(p.nnNum("mod", 0), 0, 100, 0) / 100 * .03;
        double frq = cl(p.nnNum("freq", 220), 20, 5000, 220); if (p.is("psrc", "notes") && keyNote >= 0) frq = cl(440 * std::exp((keyNote - 69) * LN2 / 12), 20, 5000, 220);
        const double det = cl(p.nnNum("spread", 20), 0, 100, 20) / 100 * 20 * LN2 / 1200;
        rate = cl(p.nnNum("rate", .5), .05, 8, .5) / sr;
        for (int k = 0; k < 4; k++) {
            tw[k] = k < nv ? 1 / std::sqrt((double)nv) : 0;
            if (k < nv) { const double f0 = frq * std::exp(CH[ci][k] * LN2 / 12);
                for (int s = 0; s < 2; s++) { double f = f0 * std::exp(s ? det : -det); if (f > .45 * sr) f = .45 * sr; const double d = sr / f - comp; Db[s][k] = d < 2 ? 2 : d; } }
        }
        if (first) { c = T; for (int k = 0; k < 4; k++) W[k] = tw[k]; first = false; }
        dirty = false;
    }
    void clearAll() { for (auto& s : ch) { s.hx = s.hy = 0; for (auto& l : s.ln) { std::fill(l.b.begin(), l.b.end(), 0.0); l.lp = 0; l.on = false; l.wp = 0; } } }
    void process(const float* iL, const float* iR, float* oL, float* oR, int n) override {
        if (keyNote != usedKN && p.is("psrc", "notes")) { usedKN = keyNote; dirty = true; }   // task KIN: Pitch from played notes
        if (dirty) targets();
        bool silentIn = true; for (int i = 0; i < n && silentIn; i++) if (iL[i] != 0 || iR[i] != 0) silentIn = false;
        if (sleeping) { if (silentIn) { for (int i = 0; i < n; i++) oL[i] = oR[i] = 0.f; return; } sleeping = false; }
        double peak = 0;
        for (int i = 0; i < n; i++) {
            c.g += (T.g - c.g) * sm; c.a += (T.a - c.a) * sm; c.dr += (T.dr - c.dr) * sm; c.mix += (T.mix - c.mix) * sm; c.out += (T.out - c.out) * sm; c.nr += (T.nr - c.nr) * sm; c.md += (T.md - c.md) * sm;
            for (int k = 0; k < 4; k++) W[k] += (tw[k] - W[k]) * sm;
            const double lfo = std::sin(2 * PI * ph); ph += rate; if (ph >= 1) ph -= 1;
            for (int s = 0; s < 2; s++) {
                const double x = s ? iR[i] : iL[i]; Side& S = ch[s];
                const double hy = R * (S.hy + x - S.hx); S.hx = x; S.hy = hy; double wet = 0;
                for (int k = 0; k < 4; k++) {
                    Line& L = S.ln[k]; const double wq = W[k];
                    if (tw[k] == 0 && wq < 1e-6) { if (L.on) { std::fill(L.b.begin(), L.b.end(), 0.0); L.lp = 0; L.on = false; } continue; }
                    const double Dt = Db[s][k] * (1 + (s ? -lfo : lfo) * c.md);
                    if (!L.on) { L.on = true; L.D = Dt; } else L.D += (Dt - L.D) * sd;
                    const double d = L.D; const int i0 = (int)std::floor(d); const double fr = d - i0, xx = 1 - fr; const int b = L.wp - i0; double r;
                    if (hq) { const double s0 = L.b[(b - 2) & M], s1 = L.b[(b - 1) & M], s2 = L.b[b & M], s3 = L.b[(b + 1) & M];
                        r = s0 * (-xx * (xx - 1) * (xx - 2) * (1.0 / 6)) + s1 * ((xx + 1) * (xx - 1) * (xx - 2) * .5) + s2 * (-(xx + 1) * xx * (xx - 2) * .5) + s3 * ((xx + 1) * xx * (xx - 1) * (1.0 / 6)); }
                    else { const double s1 = L.b[(b - 1) & M], s2 = L.b[b & M]; r = s1 + xx * (s2 - s1); }
                    L.lp += c.a * (r - L.lp); double y = hy + c.g * L.lp;
                    if (c.dr > .0001) y += c.dr * (std::tanh(2 * y) * .5 - y);
                    double wv = notch ? hy : y; if (wv < 1e-30 && wv > -1e-30) wv = 0;
                    L.b[L.wp] = wv; L.wp = (L.wp + 1) & M; wet += wq * y;
                    const double ay = std::fabs(L.lp); if (ay > peak) peak = ay;
                }
                const double o = (x * (1 - c.mix) + wet * c.nr * c.mix) * c.out;
                (s ? oR : oL)[i] = (float)o;
            }
        }
        if ((++cnt & 15) == 0) flushTiny();
        if (silentIn && peak < 1e-10) { quiet += n; if (quiet >= (long)sr) { sleeping = true; quiet = 0; clearAll(); } } else quiet = 0;
    }
    void flushTiny() override { for (auto& S : ch) { z(S.hx); z(S.hy); for (auto& L : S.ln) z(L.lp); } }
};

}  // namespace cmb
}  // namespace al
