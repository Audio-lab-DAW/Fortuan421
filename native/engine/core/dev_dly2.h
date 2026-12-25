// Bounce Delay ('bdelay') and Vector Delay ('vdelay') in the native engine (task NB FX, 3 Dec, run 42).
//
// Written fresh on the shared toolkit (native/dsp, streamline N1 N6) from the web versions (bdTaps / BDelay and
// vdlCore / VDelay in index.html): the same ideas, not bit for bit (N5: 'does it work' checks only).
//
// Bounce Delay: the taps of a bouncing ball. For a first gap T (ms or a note length at the song's tempo) and a
//   bounciness e, the gaps are T, T e, T e^2 ... ('round': scaled so all of them add up to T; 'slower': reversed;
//   'steady': e = 1). Each tap is softer by the Fade and panned along the Pan sweep (equal power). The last tap can
//   be fed back (soft-limited, cannot run away), the repeats go through a one-pole low pass (Tone). A change of the
//   taps crossfades the old set into the new one over 30 ms; feedback, tone and mix glide (8 ms). Tempo changes
//   re-time the taps the same way.
// Vector Delay: up to 16 particles move in a 2D field (gravity, centre pull, magnet towards their mean, charge
//   pushing them apart, drag, drift, a swirl or a flow field, walls at the range bars), simulated every 64 frames
//   from the seed, so a render from the same place is the same. Each particle is its own stereo delay line; its
//   place (X, Y, distance), speed and mass bend that line's time, pitch, pan, gain or filter as the five
//   'Vector' rows say. A line reads with two crossfaded heads (sin^2 windows), which also make the pitch shift and
//   reverse, and makes time changes click-free (a new time is taken when a head restarts at zero gain; with Glide
//   the time slides instead). Feedback through the line's filter, a DC block, optional damping and a soft limit;
//   Recycle feeds the shifted sound back (shimmer). The emitter launches bursts of particles on the beat that
//   live for a number of beats and fade. Lines are allocated the first time a particle uses them.
// Neither looks ahead: no latency to report.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "../../dsp/al_dsp.h"
#include "device.h"
#include "flock.h"

namespace al {
namespace dly2 {

using namespace al::dsp;

// the app's SDIV: a note length in beats (0: free)
inline double sdiv(const std::string& s) {
    static const struct { const char* k; double b; } T[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1.0 / 3}, {"1/8", .5},
        {"1/8 dotted", .75}, {"1/4 triplet", 2.0 / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}};
    for (const auto& t : T) if (s == t.k) return t.b;
    return 0;
}
inline std::string pstr(const Params& p, const char* k, const char* d) { const JValue& x = p.at(k); return x.t == JValue::String ? x.s : std::string(d); }
inline double pnum(const Params& p, const char* k, double d) { const JValue& x = p.at(k); if (x.t == JValue::Undefined || x.t == JValue::Null) return d; if (x.t == JValue::String && x.s.empty()) return d; const double v = Params::toNumber(x); return std::isfinite(v) ? v : d; }

// a plain stereo line with linear reads (cheap: the Vector Delay reads up to 64 heads a frame)
struct Line {
    std::vector<float> l, r; size_t M = 0;
    bool ok() const { return !l.empty(); }
    void alloc(size_t n) { size_t N = 8; while (N < n) N <<= 1; l.assign(N, 0.f); r.assign(N, 0.f); M = N - 1; }
    double rd(const std::vector<float>& b, size_t w, double d) const {
        double p = (double)w - d; const double Nn = (double)(M + 1); while (p < 0) p += Nn;
        const size_t i = (size_t)p; const double f = p - (double)i;
        const double a = b[i & M], c = b[(i + 1) & M]; return a + (c - a) * f;
    }
};

struct BounceDelay : Processor {
    RenderContext& c; const double sr;
    std::vector<float> bl, br; size_t M = 0, w = 0;
    struct Set { int n = 0; int d[24]; double l[24], r[24]; int fd = 1; };
    Set P, Q; int xf = 0, xn = 1; bool have = false, dirty = true;
    Smoother fbS, dryS, wetS, kdS; double lp[2] = {0, 0}, lastBpm = 0;
    explicit BounceDelay(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        size_t N = 8; while (N < (size_t)(sr * 13)) N <<= 1; bl.assign(N, 0.f); br.assign(N, 0.f); M = N - 1;
        for (Smoother* s : {&fbS, &dryS, &wetS, &kdS}) s->setTime(8, sr);
        xn = (int)std::lround(.03 * sr);
    }
    bool runsOnSilence() const override { return true; }   // the repeats ring on after the input stops
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    Set taps() const {
        Set s; const int n = (int)std::lround(clampd(pnum(p, "taps", 10), 2, 24));
        const std::string shape = pstr(p, "shape", "faster"), sync = pstr(p, "sync", "1/4"), fit = pstr(p, "fit", "first");
        const double e = shape == "steady" ? 1 : clampd(pnum(p, "bounce", 70) / 100, .2, .97), b = sync != "free" ? sdiv(sync) : 0;
        const double T = clampd(b > 0 ? b * 60 / std::max(20.0, double(c.bpm)) : pnum(p, "time", 500) / 1000, .01, 6);
        double d0 = T; if (fit == "round") { double sum = 0; for (int k = 0; k < n; k++) sum += std::pow(e, k); d0 = T / sum; }
        double gaps[24]; for (int k = 0; k < n; k++) gaps[k] = d0 * std::pow(e, k);
        if (shape == "slower") for (int k = 0; k < n / 2; k++) std::swap(gaps[k], gaps[n - 1 - k]);
        const double dec = clampd(pnum(p, "decay", 22), 0, 60) / 100, ps = clampd(pnum(p, "pan", 60), -100, 100) / 100;
        double t = 0; s.n = n;
        for (int k = 0; k < n; k++) {
            t += gaps[k]; const double f = n > 1 ? (double)k / (n - 1) : 0;
            const double g = std::pow(1 - dec * .9, shape == "slower" ? n - 1 - k : k);
            double gl, gr; panGains(ps * (f * 2 - 1), gl, gr);
            s.d[k] = (int)clampd(std::round(t * sr), 1, (double)M - 2); s.l[k] = g * gl * 1.41421356; s.r[k] = g * gr * 1.41421356;
        }
        s.fd = s.d[n - 1];
        return s;
    }
    static bool same(const Set& a, const Set& b) {
        if (a.n != b.n) return false;
        for (int k = 0; k < a.n; k++) if (a.d[k] != b.d[k] || std::fabs(a.l[k] - b.l[k]) > 1e-9 || std::fabs(a.r[k] - b.r[k]) > 1e-9) return false;
        return true;
    }
    void targets() {
        const Set s = taps();
        if (!have) { P = s; have = true; }
        else if (!same(s, P)) { if (xf <= 0) Q = P; P = s; xf = xn; }   // a crossfade in flight keeps its old side
        const double mix = clampd(pnum(p, "mix", 35), 0, 100) / 100, fb = clampd(pnum(p, "fb", 0), 0, 80) / 100;
        const double kd = 1 - std::exp(-kTau * clampd(pnum(p, "tone", 9000), 400, 18000) / sr);
        auto to = [&](Smoother& m, double v) { if (lastBpm == 0) m.snap(v); else m.set(v); };
        to(fbS, fb); to(dryS, mix < .5 ? 1 : 2 * (1 - mix)); to(wetS, mix < .5 ? 2 * mix : 1); to(kdS, kd);
        lastBpm = double(c.bpm);
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty || double(c.bpm) != lastBpm) { targets(); dirty = false; }
        for (int i = 0; i < n; i++) {
            const double xl = L[i], xr = R ? R[i] : L[i], fb = fbS.tick(), dry = dryS.tick(), wet = wetS.tick(), kd = kdS.tick();
            double sl = 0, sr2 = 0;
            for (int k = 0; k < P.n; k++) { const size_t j = (w - P.d[k]) & M; sl += bl[j] * P.l[k]; sr2 += br[j] * P.r[k]; }
            double fl = bl[(w - P.fd) & M], fr = br[(w - P.fd) & M];
            if (xf > 0) {
                const double a = (double)xf / xn; double ql = 0, qr = 0;
                for (int k = 0; k < Q.n; k++) { const size_t j = (w - Q.d[k]) & M; ql += bl[j] * Q.l[k]; qr += br[j] * Q.r[k]; }
                sl = sl * (1 - a) + ql * a; sr2 = sr2 * (1 - a) + qr * a;
                fl = fl * (1 - a) + bl[(w - Q.fd) & M] * a; fr = fr * (1 - a) + br[(w - Q.fd) & M] * a; xf--;
            }
            lp[0] = flush(lp[0] + (sl - lp[0]) * kd); lp[1] = flush(lp[1] + (sr2 - lp[1]) * kd);
            bl[w] = (float)flush(xl + sat::soft(fl * fb)); br[w] = (float)flush(xr + sat::soft(fr * fb));
            oL[i] = (float)(xl * dry + lp[0] * wet); oR[i] = (float)(xr * dry + lp[1] * wet);
            w = (w + 1) & M;
        }
    }
    void flushTiny() override { z(lp[0]); z(lp[1]); }
};

struct VectorDelay : Processor {
    RenderContext& c; const double sr;
    static constexpr int NS = 16, BLK = 64;
    enum Tg { OFF, TIME, PITCH, PAN, GAIN, CUT };
    // settings, read in targets()
    struct S {
        int n = 6, mot = 0, ft = 1, tg[5] = {PAN, CUT, TIME, OFF, OFF}, psc = 0; std::vector<int> scl;
        double sc = 1, spd = 1, mass = 1, rm = .3, grav = .3, mag = 0, cen = .4, drag = 0, flow = .5, det = .3, dri = .3, kick = .5, chg = .5;
        double x0 = -1, x1 = 1, y0 = -1, y1 = 1, am[5] = {1, .5, .35, 0, 0};
        double time = .25, glide = 0, fb = .45, pit = 0, pan = 0, gain = .8, cut = 7000, q = .7, dry = 1, wet = .7;
        bool damp = true, rec = false, rev = false, em = false;
        double ex = 0, ey = 0, ea = 1.5708, ew = 1.047, rate = 1, life = 2, skip = 0, fade = .5, fsh = 0; int burst = 1; uint32_t seed = 1;
    } s;
    struct V {
        double x = 0, y = 0, vx = 0, vy = 0, m = 1; bool on = false, live = false; double age = 0, life = 0, env = 0;
        Line ln; size_t w = 0;
        double ph = 0, wn = 2400; int bq = 0; double hd[2] = {0, 0}, ha[2] = {0, 0}, hb[2] = {0, 0}, hu[2] = {0, 0}, t[2] = {0, 0}, ds = 0;
        double dT = 0, aT = 0, gl = 0, gr = 0, tl = 0, tr = 0, fc = 7000;
        Svf f[2], fu[2]; DcBlock dc[2]; double dl[2] = {0, 0}, dh[2] = {0, 0};
    } v[NS];
    // the knobs that act on the sound glide at control rate (about 8 ms): gain, pan, filter, feedback, dry, wet
    struct Gl { double v = 0; bool set = false; double step(double tgt, double a) { if (!set) { v = tgt; set = true; } else v += (tgt - v) * a; return v; } } gG, gP, gC, gF, gD, gW;
    double kGain = .8, kPan = 0, kCut = 7000, kFb = .45, kDry = 1, kWet = .7;
    Noise rnd; double nrm = -1, simT = 0; double lastF = -1; double nextBurst = -1; int slot = 0; bool dirty = true, first = true;
    uint32_t seedNow = 0; std::string motKey;
    std::vector<double> wl, wr;
    explicit VectorDelay(RenderContext& cx) : c(cx), sr(cx.sampleRate), wl(BLK), wr(BLK) {}
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 3 + (std::isfinite(s.time) ? std::min(std::max(s.time, 0.0), 4.0) : 4.0); }   // task NB 1.21: quiet 3 s past the delay time (at most 4 s)
    void set(const JValue& np) override { Processor::set(np); dirty = true; }
    static int tgOf(const std::string& k) { const char* T[] = {"off", "time", "pitch", "pan", "gain", "cut"}; for (int i = 0; i < 6; i++) if (k == T[i]) return i; return OFF; }
    void targets() {
        S& q = s;
        q.n = (int)std::lround(clampd(pnum(p, "num", 6), 1, 16)); q.sc = clampd(pnum(p, "sc", 100), 0, 200) / 100; q.spd = clampd(pnum(p, "spd", 100), 0, 400) / 100;
        const double mix = clampd(pnum(p, "mix", 35), 0, 100) / 100; kDry = mix < .5 ? 1 : 2 * (1 - mix); kWet = mix < .5 ? 2 * mix : 1;
        const std::string sync = pstr(p, "sync", "1/8 dotted"); const double b = sync != "free" ? sdiv(sync) : 0;
        q.time = clampd(b > 0 ? b * 60 / std::max(20.0, double(c.bpm)) : pnum(p, "time", 250) / 1000, .001, 4);
        q.glide = clampd(pnum(p, "glide", 0), 0, 500) / 1000; kFb = clampd(pnum(p, "fb", 45), 0, 100) / 100 * .98;
        q.pit = clampd(pnum(p, "pitch", 0), -24, 24) + clampd(pnum(p, "fine", 0), -100, 100) / 100;
        kPan = clampd(pnum(p, "pan", 0), -1, 1); kGain = clampd(pnum(p, "gain", 80), 0, 100) / 100; kCut = std::log(clampd(pnum(p, "cut", 7000), 40, 18000)); q.q = clampd(pnum(p, "q", .7), .5, 12);
        { const std::string f = pstr(p, "ft", "lp"); const char* F[] = {"off", "lp", "bp", "hp", "no"}; q.ft = 1; for (int i = 0; i < 5; i++) if (f == F[i]) q.ft = i; }
        q.damp = p.at("damp").t == JValue::Undefined ? true : p.truthy("damp"); q.rec = p.truthy("rec"); q.rev = p.truthy("rev");
        const char* TK[5] = {"tx", "ty", "td", "ts", "tm"}, *AK[5] = {"ax", "ay", "ad", "as", "am"}; const int TD[5] = {PAN, CUT, TIME, OFF, OFF}; const double AD[5] = {100, 50, 35, 0, 0};
        for (int k = 0; k < 5; k++) { const JValue& x = p.at(TK[k]); q.tg[k] = x.t == JValue::String ? tgOf(x.s) : TD[k]; q.am[k] = clampd(pnum(p, AK[k], AD[k]), -100, 100) / 100; }
        { const std::string ps = pstr(p, "psc", "free"); q.psc = ps == "free" ? 0 : 1; q.scl.clear();
          static const struct { const char* k; std::vector<int> s; } SC[] = {{"major", {0, 2, 4, 5, 7, 9, 11}}, {"minor", {0, 2, 3, 5, 7, 8, 10}}, {"dorian", {0, 2, 3, 5, 7, 9, 10}},
              {"phrygian", {0, 1, 3, 5, 7, 8, 10}}, {"lydian", {0, 2, 4, 6, 7, 9, 11}}, {"mixolydian", {0, 2, 4, 5, 7, 9, 10}}, {"harmonic minor", {0, 2, 3, 5, 7, 8, 11}},
              {"major pentatonic", {0, 2, 4, 7, 9}}, {"minor pentatonic", {0, 3, 5, 7, 10}}, {"blues", {0, 3, 5, 6, 7, 10}}, {"whole tone", {0, 2, 4, 6, 8, 10}}};
          for (const auto& e : SC) if (ps == e.k) q.scl = e.s; }
        { const std::string mo = pstr(p, "mot", "f"); q.mot = mo == "w" ? 1 : mo == "k" ? 2 : 0; }
        q.grav = clampd(pnum(p, "grav", 30), -100, 100) / 100; q.mag = clampd(pnum(p, "mag", 0), 0, 100) / 100; q.cen = clampd(pnum(p, "cen", 40), 0, 100) / 100;
        q.drag = clampd(pnum(p, "drag", 0), 0, 100) / 100; q.flow = clampd(pnum(p, "flow", 50), 0, 100) / 100; q.det = clampd(pnum(p, "det", 30), 0, 100) / 100;
        q.dri = clampd(pnum(p, "dri", 30), 0, 100) / 100; q.mass = clampd(pnum(p, "mass", 1), .2, 5); q.rm = clampd(pnum(p, "rm", 30), 0, 100) / 100;
        q.chg = clampd(pnum(p, "chg", 50), 0, 100) / 100; q.kick = clampd(pnum(p, "kick", 50), 0, 100) / 100;
        q.seed = (uint32_t)(((uint32_t)std::lround(clampd(pnum(p, "seed", 1), 1, 99)) * 7919u + 4421u) ^ 0x1b873593u);
        const double X0 = clampd(pnum(p, "x0", 0), 0, .96), X1 = clampd(pnum(p, "x1", 1), X0 + .04, 1), Y0 = clampd(pnum(p, "y0", 0), 0, .96), Y1 = clampd(pnum(p, "y1", 1), Y0 + .04, 1);
        q.x0 = X0 * 2 - 1; q.x1 = X1 * 2 - 1; q.y0 = Y0 * 2 - 1; q.y1 = Y1 * 2 - 1;
        q.em = p.truthy("em"); q.ex = clampd(clampd(pnum(p, "ex", 0), -1, 1), q.x0, q.x1); q.ey = clampd(clampd(pnum(p, "ey", 0), -1, 1), q.y0, q.y1);
        q.ea = pnum(p, "ea", 90) * kPi / 180; q.ew = clampd(pnum(p, "ew", 60), 0, 360) * kPi / 180;
        { const double r = sdiv(pstr(p, "erate", "1/4")); q.rate = r > 0 ? r : 1; }
        q.burst = (int)std::lround(clampd(pnum(p, "burst", 1), 1, 8)); q.life = std::max(.05, pnum(p, "life", 2)); q.skip = clampd(pnum(p, "skip", 0), 0, 100) / 100;
        q.fade = clampd(pnum(p, "fade", 50), 0, 100) / 100; q.fsh = clampd(pnum(p, "fsh", 0), -100, 100) / 100;
        // what moves the particles: a change restarts them from the seed (as the web's save points do)
        const std::string key = std::to_string(q.seed) + "," + std::to_string(q.n) + "," + std::to_string(q.em) + "," + std::to_string(q.mass) + "," + std::to_string(q.rm) + "," + std::to_string(q.kick);
        if (key != motKey) { motKey = key; spawnAll(); }
        for (int i = 0; i < NS; i++) if (!s.em && i < s.n && !v[i].ln.ok()) allocLine(v[i]);
    }
    void allocLine(V& u) { u.ln.alloc((size_t)(sr * 4.4) + 64); u.w = 0; }
    double rnd01() { return (rnd.next() + 1) * .5; }
    void launch(V& u, double x, double y, double ang, double spd) {
        u.x = x; u.y = y; u.vx = std::cos(ang) * spd; u.vy = std::sin(ang) * spd;
        u.m = s.mass * (1 + s.rm * (rnd01() * 2 - 1) * .8);
    }
    void spawnAll() {
        rnd.seed(s.seed); nextBurst = -1; slot = 0;
        for (int i = 0; i < NS; i++) {
            V& u = v[i];
            const double x = s.x0 + (s.x1 - s.x0) * rnd01(), y = s.y0 + (s.y1 - s.y0) * rnd01();
            launch(u, x, y, rnd01() * kTau, s.kick * 1.5 * (.5 + rnd01()));
            u.live = !s.em && i < s.n; u.age = 0; u.life = 1e9;
        }
    }
    // one control step of dt seconds of particle time
    void sim(double dt) {
        if (dt <= 0) return;
        double mx = 0, my = 0; int na = 0;
        for (int i = 0; i < NS; i++) if (v[i].live) { mx += v[i].x; my += v[i].y; na++; }
        if (na) { mx /= na; my /= na; }
        const double fq = 1.5 + s.det * 6, t = simT;
        if (s.mot == 2) {   // Flock (25 Dec 2026): engine/core/flock.h
            double x[NS], y[NS], vx[NS], vy[NS], ax[NS], ay[NS]; uint8_t on[NS];
            for (int i = 0; i < NS; i++) { x[i] = v[i].x; y[i] = v[i].y; vx[i] = v[i].vx; vy[i] = v[i].vy; on[i] = v[i].live; ax[i] = ay[i] = 0; }
            flock::steer(NS, on, x, y, vx, vy, t, s.x0, s.x1, s.y0, s.y1, (uint32_t)s.seed, flock::steerOf(s.grav, s.mag, s.det, s.dri, s.flow, s.cen), ax, ay);
            for (int i = 0; i < NS; i++) if (v[i].live) { v[i].vx += ax[i] * dt; v[i].vy += ay[i] * dt; }
        }
        for (int i = 0; i < NS; i++) {
            V& u = v[i]; if (!u.live) continue;
            double fx = 0, fy = -s.grav * 2;
            fx -= s.cen * 3 * u.x; fy -= s.cen * 3 * u.y;
            fx += s.mag * 4 * (mx - u.x); fy += s.mag * 4 * (my - u.y);
            if (s.chg > 0) for (int j = 0; j < NS; j++) {
                if (j == i || !v[j].live) continue;
                const double dx = u.x - v[j].x, dy = u.y - v[j].y, d2 = dx * dx + dy * dy + .01;
                const double k = s.chg * .06 / (d2 * std::sqrt(d2)); fx += dx * k; fy += dy * k;
            }
            if (s.mot == 2) fx = fy = 0;                      // the flock has pushed it already
            else { fx += s.dri * 3 * rnd.next(); fy += s.dri * 3 * rnd.next(); }
            if (s.mot == 0) { fx += -u.y * s.flow * 1.5; fy += u.x * s.flow * 1.5; }   // a swirl around the centre
            const double im = 1 / std::max(.05, u.m);
            u.vx += fx * im * dt; u.vy += fy * im * dt;
            if (s.mot == 1) {   // flow: the velocity is pulled towards a slowly turning field
                const double ax = std::sin(fq * u.y + t * .7) + .5 * std::sin(2.3 * fq * u.y - t * .4), ay = std::cos(fq * u.x - t * .5) + .5 * std::cos(1.7 * fq * u.x + t * .3);
                const double k = std::min(1.0, dt * 6); u.vx += (ax * s.flow * 1.5 - u.vx) * k; u.vy += (ay * s.flow * 1.5 - u.vy) * k;
            }
            const double dg = std::max(0.0, 1 - s.drag * 4 * dt); u.vx *= dg; u.vy *= dg;
            const double sp = std::hypot(u.vx, u.vy); if (sp > 4) { u.vx *= 4 / sp; u.vy *= 4 / sp; }
            u.x += u.vx * dt; u.y += u.vy * dt;
            if (u.x < s.x0) { u.x = s.x0 + (s.x0 - u.x); u.vx = std::fabs(u.vx) * .9; } if (u.x > s.x1) { u.x = s.x1 - (u.x - s.x1); u.vx = -std::fabs(u.vx) * .9; }
            if (u.y < s.y0) { u.y = s.y0 + (s.y0 - u.y); u.vy = std::fabs(u.vy) * .9; } if (u.y > s.y1) { u.y = s.y1 - (u.y - s.y1); u.vy = -std::fabs(u.vy) * .9; }
            u.x = clampd(u.x, s.x0, s.x1); u.y = clampd(u.y, s.y0, s.y1);
        }
        simT += dt;
    }
    // the emitter: bursts on the song's beat grid
    void emit(double beat, double beats) {
        if (!s.em) return;
        if (nextBurst < 0) nextBurst = std::ceil(beat / s.rate - 1e-9) * s.rate;
        while (nextBurst < beat + beats) {
            if (rnd01() >= s.skip) for (int b = 0; b < s.burst; b++) {
                int k = -1; for (int i = 0; i < s.n; i++) if (!v[i].live) { k = i; break; }
                if (k < 0) { k = slot % s.n; slot++; }
                V& u = v[k]; if (!u.ln.ok()) allocLine(u);
                launch(u, s.ex, s.ey, s.ea + (rnd01() - .5) * s.ew, s.kick * 2.5 * (.6 + .4 * rnd01()));
                u.live = true; u.age = 0; u.life = s.life;
            }
            nextBurst += s.rate;
        }
        for (int i = 0; i < NS; i++) { V& u = v[i]; if (!u.live) continue; u.age += beats; if (u.age >= u.life || i >= s.n) u.live = false; }
    }
    double envOf(const V& u) const {
        if (!s.em) return 1;
        const double fr = std::max(1e-6, s.fade), x = u.age / std::max(1e-6, u.life); if (x >= 1) return 0;
        if (x < 1 - fr) return 1; double y = (1 - x) / fr; return std::pow(y, std::exp2(s.fsh * 2));   // fade shape: concave to convex
    }
    double quant(double st) const {
        if (!s.psc) return st;
        if (s.scl.empty()) return std::round(st);
        const double oc = std::floor(st / 12), pc = st - oc * 12; double best = s.scl[0], bd = 99;
        for (int d : s.scl) for (int o = 0; o < 2; o++) { const double c2 = d + 12 * o, dd = std::fabs(c2 - pc); if (dd < bd) { bd = dd; best = c2; } }
        return oc * 12 + best;
    }
    // the line's settings for this block, from the particle
    void control(V& u, int i) {
        const bool want = u.live && i < s.n;
        const double env = envOf(u);
        if (!want && !u.on) return;
        double val[5];
        val[0] = clampd(u.x * s.sc, -1, 1); val[1] = clampd(u.y * s.sc, -1, 1);
        val[2] = clampd(std::hypot(u.x, u.y) * s.sc / 1.41421356, 0, 1) * 2 - 1;
        val[3] = clampd(std::hypot(u.vx, u.vy) / 2, 0, 1) * 2 - 1;
        val[4] = clampd((u.m / s.mass - 1) / .8, -1, 1);
        double mt = 0, mp = 0, mpan = 0, mg = 0, mc = 0;
        for (int k = 0; k < 5; k++) { const double a = s.am[k] * val[k]; switch (s.tg[k]) { case TIME: mt += a; break; case PITCH: mp += a; break; case PAN: mpan += a; break; case GAIN: mg += a; break; case CUT: mc += a; break; default: break; } }
        const double st = quant(s.pit + 12 * mp), r = std::exp2(st / 12), N = (double)(u.ln.M + 1);
        double d = s.time * std::exp2(mt) * sr; const double dm = s.rev ? (N - 400) / (1 + r) : N * .5 - 400;
        u.dT = clampd(d, 8, dm); u.aT = s.rev ? 1 + r : 1 - r;
        double gl, gr; panGains(s.pan + mpan, gl, gr);
        const double g = want ? s.gain * clampd(1 + mg, 0, 2) * env : 0;
        u.tl = g * gl * 1.41421356; u.tr = g * gr * 1.41421356;
        u.fc = clampd(s.cut * std::exp2(4 * mc), 30, sr * .45);
        if (!u.on && want) {   // a line starts: its heads latch now, its gain comes up from zero
            u.on = true; u.gl = u.gr = 0; u.ds = u.dT; u.ph = (double)i * .381966; u.ph -= std::floor(u.ph);
            u.wn = s.rev ? std::max(.03 * sr, u.dT) : .05 * sr; u.bq = u.ph >= .5;
            for (int h = 0; h < 2; h++) latch(u, h);
            u.t[0] = u.ph * u.wn; u.t[1] = std::fmod(u.ph + .5, 1.0) * u.wn;
            for (int c2 = 0; c2 < 2; c2++) { u.f[c2].reset(); u.fu[c2].reset(); u.dc[c2].reset(); u.dl[c2] = u.dh[c2] = 0; }
        }
        if (u.on && !want && std::fabs(u.gl) + std::fabs(u.gr) < 1e-6) u.on = false;
        for (int c2 = 0; c2 < 2; c2++) { u.f[c2].set(u.fc, s.q, sr, mode()); u.fu[c2].set(u.fc, s.q, sr, mode()); }
    }
    void latch(V& u, int h) {
        const double a = u.aT; u.hd[h] = u.dT; u.ha[h] = a; u.hb[h] = a < 0 ? -a * u.wn : 0; u.hu[h] = u.dT; u.t[h] = 0;
    }
    Svf::Mode mode() const { return s.ft == 2 ? Svf::BP : s.ft == 3 ? Svf::HP : s.ft == 4 ? Svf::Notch : Svf::LP; }
    void tap(V& u, const float* L, const float* R, int i0, int m) {
        Line& ln = u.ln; const double fb = s.fb, kg = s.glide > 0 ? 1 - std::exp(-1 / (s.glide * sr)) : 1; const bool gm = s.glide > 0 && !s.rev;
        const bool needU = !s.rec && (s.rev || std::fabs(u.aT) > 1e-9), filt = s.ft != 0; const Svf::Mode md = mode();
        const double kl = 1 - std::exp(-kTau * 6500 / sr), kh = 1 - std::exp(-kTau * 140 / sr);
        const double dgl = (u.tl - u.gl) / m, dgr = (u.tr - u.gr) / m;
        for (int j = 0; j < m; j++) {
            if (u.ph >= 1) { u.ph -= 1; u.bq = 0; u.wn = s.rev ? std::max(.03 * sr, u.dT) : .05 * sr; latch(u, 0); }
            if (!u.bq && u.ph >= .5) { u.bq = 1; latch(u, 1); }
            u.ds = gm ? u.ds + (u.dT - u.ds) * kg : u.dT;
            const double sA = std::sin(kPi * u.ph), gA = sA * sA, gB = 1 - gA;
            const double dA = std::max(2.0, (gm ? u.ds : u.hd[0]) + u.hb[0] + u.ha[0] * u.t[0]);
            const double dB = std::max(2.0, (gm ? u.ds : u.hd[1]) + u.hb[1] + u.ha[1] * u.t[1]);
            double xl = ln.rd(ln.l, u.w, dA) * gA + ln.rd(ln.l, u.w, dB) * gB, xr = ln.rd(ln.r, u.w, dA) * gA + ln.rd(ln.r, u.w, dB) * gB;
            if (filt) { xl = u.f[0].tickMode(xl, md); xr = u.f[1].tickMode(xr, md); }
            wl[j] += xl * u.gl; wr[j] += xr * u.gr;
            double a = xl, b = xr;
            if (needU) {
                const double uA = std::max(2.0, gm ? u.ds : u.hu[0]), uB = std::max(2.0, gm ? u.ds : u.hu[1]);
                a = ln.rd(ln.l, u.w, uA) * gA + ln.rd(ln.l, u.w, uB) * gB; b = ln.rd(ln.r, u.w, uA) * gA + ln.rd(ln.r, u.w, uB) * gB;
                if (filt) { a = u.fu[0].tickMode(a, md); b = u.fu[1].tickMode(b, md); }
            }
            a = u.dc[0].tick(a * fb); b = u.dc[1].tick(b * fb);
            if (s.damp) { u.dl[0] += (a - u.dl[0]) * kl; a = u.dl[0]; u.dh[0] += (a - u.dh[0]) * kh; a -= u.dh[0]; u.dl[1] += (b - u.dl[1]) * kl; b = u.dl[1]; u.dh[1] += (b - u.dh[1]) * kh; b -= u.dh[1]; }
            const double inl = L[i0 + j], inr = R ? R[i0 + j] : inl;
            ln.l[u.w] = (float)flush(inl + sat::soft(a)); ln.r[u.w] = (float)flush(inr + sat::soft(b));
            u.w = (u.w + 1) & ln.M;
            u.t[0]++; u.t[1]++; u.ph += 1 / u.wn; u.gl += dgl; u.gr += dgr;
        }
        u.gl = u.tl; u.gr = u.tr;
        for (int c2 = 0; c2 < 2; c2++) if (!std::isfinite(u.f[c2].ic1 + u.f[c2].ic2 + u.fu[c2].ic1 + u.fu[c2].ic2 + u.dl[c2] + u.dh[c2])) { u.f[c2].reset(); u.fu[c2].reset(); u.dl[c2] = u.dh[c2] = 0; u.dc[c2].reset(); }
    }
    // a line no particle uses keeps taking the input (so a new particle's first echo is the real past), without feedback
    void feed(V& u, const float* L, const float* R, int i0, int m) {
        Line& ln = u.ln;
        for (int j = 0; j < m; j++) { ln.l[u.w] = L[i0 + j]; ln.r[u.w] = R ? R[i0 + j] : L[i0 + j]; u.w = (u.w + 1) & ln.M; }
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (dirty || first) { if (first) { first = false; } targets(); dirty = false; }
        for (int i0 = 0; i0 < n; i0 += BLK) {
            const int m = std::min(BLK, n - i0);
            const double F = (double)c.currentFrame + i0, bps = std::max(20.0, double(c.bpm)) / 60;
            if (lastF >= 0 && std::fabs(F - lastF) > .5) nextBurst = -1;   // the song jumped (loop, locate): the emitter takes the grid from there
            lastF = F + m;
            const double beat = double(c.beat0) + F / sr * bps, beats = (double)m / sr * bps;
            const double a = 1 - std::exp(-(double)m / (.008 * sr));
            const double dry0 = gD.set ? gD.v : kDry, wet0 = gW.set ? gW.v : kWet;   // task NB knob glides: Mix moves per sample inside the block
            s.gain = gG.step(kGain, a); s.pan = gP.step(kPan, a); s.cut = std::exp(gC.step(kCut, a)); s.fb = gF.step(kFb, a); s.dry = gD.step(kDry, a); s.wet = gW.step(kWet, a);
            emit(beat, beats);
            sim((double)m / sr * s.spd);
            int na = 0; double d0 = 1e18, d1 = 0;
            for (int i = 0; i < NS; i++) { control(v[i], i); if (v[i].on) { na++; d0 = std::min(d0, v[i].dT); d1 = std::max(d1, v[i].dT); } }
            double nt = 1; if (na > 1) { const double sp = std::min(1.0, (d1 - d0) / (d0 + 1) / .1); nt = std::pow((double)na, -(1 - .5 * sp)); }
            nrm = nrm < 0 ? nt : nrm + (nt - nrm) * .1;
            for (int j = 0; j < m; j++) wl[j] = wr[j] = 0;
            for (int i = 0; i < NS; i++) { V& u = v[i]; if (!u.ln.ok()) continue; if (u.on) tap(u, L, R, i0, m); else feed(u, L, R, i0, m); }
            const double wg = s.wet * nrm;
            if (dry0 == s.dry && wet0 == s.wet) {
                for (int j = 0; j < m; j++) {
                    const double xl = L[i0 + j], xr = R ? R[i0 + j] : xl;
                    oL[i0 + j] = (float)(xl * s.dry + wl[j] * wg); oR[i0 + j] = (float)(xr * s.dry + wr[j] * wg);
                }
            } else {   // task NB knob glides: from the last block's dry and wet to this block's, sample by sample
                for (int j = 0; j < m; j++) {
                    const double t = (double)(j + 1) / m, dr = dry0 + (s.dry - dry0) * t, wt = (wet0 + (s.wet - wet0) * t) * nrm;
                    const double xl = L[i0 + j], xr = R ? R[i0 + j] : xl;
                    oL[i0 + j] = (float)(xl * dr + wl[j] * wt); oR[i0 + j] = (float)(xr * dr + wr[j] * wt);
                }
            }
        }
    }
    std::vector<std::pair<std::string, double>> meters() const override { int k = 0; for (const V& u : v) k += u.on; return {{"lines", (double)k}}; }
    void flushTiny() override {}
};

}  // namespace dly2
}  // namespace al
