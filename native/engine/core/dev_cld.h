// task NB FX run 51: Clouds ('clouds', lane L's SND-19, v0.566) in the native engine, written from lane L's notes
// (tools/engine-lab/snd/snd19_src.js, sndCldCore): the input (10 Hz DC blocker) goes into a ring of about 5 s per side; up to
// 64 grains read it, each with its own start (Position back in time, moved by Scatter), length (Size), speed (Pitch, moved by
// Pitch random, within +-24 st), direction (Reverse chance), stereo place (Spread) and a window whose edges go from short and
// hard to a full Hann (Smooth); grains start at Density per second, evenly (Timing 0) to at random (Timing 100 %). Freeze stops
// the writing (30 ms fade) and the grains go on playing the ring; Feedback sends tanh(grain sound) back into the ring. A grain
// never reads closer to the write head than its own length x speed. Level: grains x (overlap x 0.45)^-(0.5 .. 1).
// Hermite reading (the standard since task SE2; linear for light devices, p._sq 'classic' or 'eco'). Feedback, mix, output, level and the window edge glide per sample
// (10 ms); position, size, pitch, scatter and spread take effect on the next grain (grains already sounding keep theirs), so a
// turned knob never clicks. One random stream per device, seeded from the page's device id (p._nbid): playback and bounce of the
// same song make the same grains. The cloud goes on after the input stops; unfrozen, after a ring length (about 5 s) of silence in and out the device
// sleeps (ring cleared) until sound comes again; frozen it keeps playing. A cloud that is frozen while its ring holds nothing yet
// (a preset with Freeze on at the start of a song) first takes in as much sound as its grains reach back, then freezes: the same
// as in Keystone, where Freeze pressed while nothing rang holds the first sound. AudioLab's own code.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "device.h"

namespace al {
namespace cld {

struct Clouds : Processor {
    static constexpr double PI = 3.141592653589793, LN2 = 0.6931471805599453, DBG = 0.11512925464970229;
    static constexpr int NE = 1024, NG = 64;
    const double sr; int64_t M = 0, Lb = 0; double sm, sf, R; double EDGE[NE + 2];
    std::vector<double> b[2]; double hx[2] = {0, 0}, hy[2] = {0, 0};
    int64_t wn = 0, heard = 0; bool held = false;   // samples in the ring since the first sound; frozen, with something in it
    double gw = 1, cd = 0; uint32_t s = 1; int cnt = 0;
    struct Grain { bool on = false, rev = false; double A = 0, r = 1, il = 1, cl = 1, cr = 1; int64_t len = 1, t = 0; } G[NG];
    struct Tg { double pos = 400, size = 120, pitch = 0, scat = .3, pj = 0, rev = 0, spread = .7, fb = .2, mix = .5, out = 1, dens = 20, chaos = .5, edge = .404, nrm = 1; bool fz = false; } T;
    struct Cur { double fb = 0, mix = 0, out = 1, nrm = 1, edge = .4; } c;
    bool hq = true, first = true, dirty = true, sleeping = false, seeded = false; long quiet = 0;
    explicit Clouds(RenderContext& cx) : sr(cx.sampleRate) {
        int64_t n = 1; while (n < sr * 3.2 + 16) n *= 2; M = n - 1; Lb = n;
        b[0].assign((size_t)n, 0.0); b[1].assign((size_t)n, 0.0);
        sm = 1 - std::exp(-1 / (sr * .01)); sf = 1 - std::exp(-1 / (sr * .03)); R = 1 - 2 * PI * 10 / sr;
        for (int i = 0; i < NE + 2; i++) EDGE[i] = .5 - .5 * std::cos(PI * (i < NE ? i : NE) / NE);
    }
    bool runsOnSilence() const override { return true; }   // the cloud (and a frozen drone) goes on after the input stops
    void set(const JValue& np) override { Processor::set(np); dirty = true; sleeping = false; }
    void seed() {   // FNV-1a of the page's device id; no id: a fixed seed (still the same for playback and bounce)
        uint32_t h = 2166136261u; const JValue& id = p.at("_nbid");
        if (id.t == JValue::String) for (unsigned char ch : id.s) { h ^= ch; h *= 16777619u; }
        s = h ? h : 1; seeded = true;
    }
    double rnd() {   // mulberry32, as the worklet's
        s += 0x6D2B79F5u; uint32_t t = s;
        t = (uint32_t)((uint64_t)(t ^ (t >> 15)) * (t | 1u));
        t ^= t + (uint32_t)((uint64_t)(t ^ (t >> 7)) * (t | 61u));
        return (double)(t ^ (t >> 14)) / 4294967296.0;
    }
    void targets() {
        const auto cl = [](double v, double a, double b, double d) { return std::isfinite(v) ? std::max(a, std::min(b, v)) : d; };
        const JValue& q = p.at("_sq"); hq = !(q.t == JValue::String && (q.s == "classic" || q.s == "eco"));   // Hermite is the standard (task SE2, 24 Dec 2026); a straight line only for light devices (p._sq 'classic' or 'eco')
        T.pos = cl(p.nnNum("pos", 400), 0, 2000, 400); T.size = cl(p.nnNum("size", 120), 10, 500, 120); T.dens = cl(p.nnNum("dens", 20), 1, 100, 20);
        T.pitch = cl(p.nnNum("pitch", 0), -24, 24, 0); T.scat = cl(p.nnNum("scat", 30), 0, 100, 30) / 100; T.pj = cl(p.nnNum("pj", 0), 0, 100, 0) / 100;
        T.rev = cl(p.nnNum("rev", 0), 0, 100, 0) / 100; T.edge = .02 + .48 * cl(p.nnNum("smooth", 80), 0, 100, 80) / 100;
        T.chaos = cl(p.nnNum("chaos", 50), 0, 100, 50) / 100; T.spread = cl(p.nnNum("spread", 70), 0, 100, 70) / 100;
        T.fb = cl(p.nnNum("fb", 20), 0, 95, 20) / 100; T.mix = cl(p.nnNum("mix", 50), 0, 100, 50) / 100; T.out = std::exp(cl(p.nnNum("out", 0), -24, 24, 0) * DBG);
        T.fz = p.truthy("freeze");
        const double ov = std::max(1.0, T.size * .001 * T.dens * .45), coh = std::max(0.0, 1 - 3 * (T.scat + T.pj + T.chaos));
        T.nrm = std::exp(-(.5 + .5 * coh) * std::log(ov));
        if (first) { c.fb = T.fb; c.mix = T.mix; c.out = T.out; c.nrm = T.nrm; c.edge = T.edge; first = false; }
        dirty = false;
    }
    void spawn() {
        const double u1 = rnd(), u2 = rnd(), u3 = rnd(), u4 = rnd();
        Grain* g = nullptr; for (int i = 0; i < NG; i++) if (!G[i].on) { g = &G[i]; break; }
        if (!g) return;
        const int64_t len = std::max<int64_t>(16, (int64_t)std::floor(T.size * sr * .001 + .5));
        double st = T.pitch + (u2 * 2 - 1) * T.pj * 12; if (st > 24) st = 24; if (st < -24) st = -24;
        const double r = std::exp(st * LN2 / 12);
        double d0 = T.pos * sr * .001 + (u1 * 2 - 1) * T.scat * .5 * sr; const double dmin = 4 + len * r, dmax = (double)Lb - 8;
        if (d0 < dmin) d0 = dmin + (dmin - d0); if (d0 > dmax) d0 = dmax - (d0 - dmax); if (d0 < dmin) d0 = dmin; if (d0 > dmax) d0 = dmax;
        const double pan = (u4 * 2 - 1) * T.spread;
        g->on = true; g->A = (double)wn - d0; g->r = r; g->len = len; g->il = 1.0 / len; g->t = 0; g->rev = u3 < T.rev;
        g->cl = pan > 0 ? 1 - pan : 1; g->cr = pan < 0 ? 1 + pan : 1;
    }
    inline double rd(const std::vector<double>& B, double pp) const {
        const double fi = std::floor(pp); const int64_t i = (int64_t)fi; const double f = pp - fi;
        if (hq) { const double xm = B[(size_t)((i - 1) & M)], x0 = B[(size_t)(i & M)], x1 = B[(size_t)((i + 1) & M)], x2 = B[(size_t)((i + 2) & M)];
            const double c1 = .5 * (x1 - xm), c2 = xm - 2.5 * x0 + 2 * x1 - .5 * x2, c3 = .5 * (x2 - xm) + 1.5 * (x0 - x1); return ((c3 * f + c2) * f + c1) * f + x0; }
        const double x0 = B[(size_t)(i & M)], x1 = B[(size_t)((i + 1) & M)]; return x0 + f * (x1 - x0);
    }
    void clearAll() {
        std::fill(b[0].begin(), b[0].end(), 0.0); std::fill(b[1].begin(), b[1].end(), 0.0);
        heard = 0; held = false; for (auto& g : G) g.on = false; hx[0] = hx[1] = hy[0] = hy[1] = 0; cd = 0;
    }
    int64_t reach() const {   // how far back the grains read, in samples
        const double r = std::exp(std::min(24.0, T.pitch + T.pj * 12) * LN2 / 12);
        return (int64_t)std::min((double)Lb - 8, std::max((T.pos * .001 + T.scat * .5) * sr, 4 + T.size * .001 * sr * r)) + (int64_t)(.05 * sr);
    }
    void process(const float* iL, const float* iR, float* oL, float* oR, int n) override {
        if (!seeded) seed();
        if (dirty) targets();
        bool silentIn = true; for (int i = 0; i < n && silentIn; i++) if (iL[i] != 0 || iR[i] != 0) silentIn = false;
        if (sleeping) { if (silentIn && !held) { for (int i = 0; i < n; i++) oL[i] = oR[i] = 0.f; return; } sleeping = false; }
        if (!T.fz) held = false;
        const int64_t need = T.fz ? reach() : 0;
        const double base = sr / T.dens; double peak = 0;
        for (int i = 0; i < n; i++) {
            c.fb += (T.fb - c.fb) * sm; c.mix += (T.mix - c.mix) * sm; c.out += (T.out - c.out) * sm; c.nrm += (T.nrm - c.nrm) * sm; c.edge += (T.edge - c.edge) * sm;
            if (T.fz && !held && heard >= need) held = true;
            if (heard < Lb && (heard > 0 || iL[i] != 0 || iR[i] != 0)) heard++;
            gw += ((held ? 0 : 1) - gw) * sf;
            cd -= 1; for (int q = 0; q < 2 && cd <= 0; q++) { spawn(); cd += base * (1 - T.chaos + 2 * T.chaos * rnd()); }
            double wl = 0, wr = 0; const double edge = c.edge;
            for (int k = 0; k < NG; k++) {
                Grain& g = G[k]; if (!g.on) continue;
                const double u = g.t * g.il; double w;
                if (u < edge) { const double x = u / edge * NE; const int j = (int)x; w = EDGE[j] + (EDGE[j + 1] - EDGE[j]) * (x - j); }
                else if (u > 1 - edge) { double x = (1 - u) / edge * NE; if (x < 0) x = 0; const int j = (int)x; w = EDGE[j] + (EDGE[j + 1] - EDGE[j]) * (x - j); }
                else w = 1;
                const double pp = g.rev ? g.A + (double)(g.len - g.t) * g.r : g.A + (double)g.t * g.r, a = w * c.nrm;
                wl += a * g.cl * rd(b[0], pp); wr += a * g.cr * rd(b[1], pp);
                if (++g.t >= g.len) g.on = false;
            }
            for (int ch = 0; ch < 2; ch++) {
                const double x = ch ? iR[i] : iL[i], y = R * (hy[ch] + x - hx[ch]); hx[ch] = x; hy[ch] = y;
                const double wv = ch ? wr : wl;
                if (gw > 1e-4) { double v = (y + c.fb * std::tanh(wv)) * gw; if (v < 1e-30 && v > -1e-30) v = 0; b[ch][(size_t)(wn & M)] = v; }
                const double o = (x * (1 - c.mix) + wv * c.mix) * c.out;
                (ch ? oR : oL)[i] = (float)o;
                const double ao = std::fabs(wv); if (ao > peak) peak = ao;
            }
            if (gw > 1e-4) wn++;
        }
        if ((++cnt & 15) == 0) flushTiny();
        if (silentIn && !held && peak < 1e-10) { quiet += n; if (quiet >= (long)Lb) { sleeping = true; quiet = 0; clearAll(); } } else quiet = 0;
    }
    void flushTiny() override { z(hx[0]); z(hx[1]); z(hy[0]); z(hy[1]); }
};

}  // namespace cld
}  // namespace al
