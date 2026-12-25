// Vector Grain (preset "vgrain"), native (task NI run 10): a granular looper on a field of particles. Up to 16
// particles move in a box (pulled by each other's mass, as magnets, to the middle, slowed by Drag; or carried by a slowly
// changing stream); every particle loops one piece of the sample. Five values of a particle (left-right, up-down,
// distance from the middle, speed, mass) drive what the five Vector menus choose: start, size, pan, pitch, gain, fade or
// reverse. Written in C++ after the app's worklet 'al-vgrain' (index.html, 'Vector devices (v0.175)', vfCore, VGWLB):
//   knobs     Scale, Speed, Gain, Grains (num), Attack, Decay, Sustain, Release; Start, Size (or Sync with a note value),
//             Fade, Fade center, Pan, Gain, Pitch; the five Vector amounts and their targets; Mass, Rnd > Mass, Gravity,
//             Magnet, Center, Drag or Flow, Detail, Drift; Start speed, Seed; the X and Y range; Output (og)
//   switches  One per key (pn), Reverse, Sync, Keys change pitch (kf); Lock is the page's (live keys only while playing)
// The field steps every 64 frames and starts again from its seed when a note begins while nothing sounds; all notes
// share it. Start, Size, Fade and Reverse are taken over at the start of every pass through a loop (so they never click);
// pitch, pan and gain follow the particle all the time.
// Improvements on the web version (the user's N6): every number knob glides (H20: a 6 ms one-pole at the field's tick,
// the levels and pans then ramp across each tick); a sounding loop follows Pitch, pitch bend and the mod wheel at once;
// the sample is read with a 4-point cubic (the web's Hi-Fi read). The sample: the app's built-in ones ('@choir', '@glass',
// '@rain') or the user's own (setSample, "sfile"; the page's NI_SMPI sends it), both channels mixed to one as the app does.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "../dsp/al_dsp.h"
#include "builtin_samples.h"
#include "instrument.h"
#include "../engine/core/flock.h"
#include "../dsp/al_sincread.h"

namespace al {
namespace inst {

namespace {
constexpr int NS = 16, CK = 64, NV = 24, NSLOT = NV + 8;
constexpr double TAU = 6.283185307179586, PI = 3.141592653589793;
using Mono = std::shared_ptr<const std::vector<float>>;

struct Rng {   // the app's xorshift generator, 32-bit unsigned
    uint32_t s = 1;
    void seed(uint32_t v) { s = v ? v : 1; }
    double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; }
};

// the settings one tick works with (the app's vgPar)
struct Par {
    double gain, gn, sc, spd, att, dec, sus, rel, st, sz, fd, fcr, pan, gg, pit, am[5];
    double mass, rm, grav, mag, cen, drag, flow, det, dri, kick, x0, x1, y0, y1;
    int seed, n, pn, rev, mot, tg[5];
};

// the particle field (the app's vfCore)
struct Field {
    double t = 0, x[NS], y[NS], vx[NS], vy[NS], ax[NS], ay[NS], m[NS], u[NS], q[NS], ph[3];
    uint8_t on[NS];
    int16_t ref[NS];
    Rng r;
    void init(uint32_t seed) {
        Rng r2; r2.seed(seed ^ 0x3c6ef372u);
        t = 0;
        for (int s = 0; s < NS; s++) { x[s] = y[s] = vx[s] = vy[s] = ax[s] = ay[s] = m[s] = u[s] = q[s] = 0; on[s] = 0; ref[s] = 0; }
        r.seed(seed);
        for (int k = 0; k < 3; k++) ph[k] = r2() * TAU;
    }
    void spawn(const Par& P, int s) {
        const double px = P.x0 + (P.x1 - P.x0) * r(), py = P.y0 + (P.y1 - P.y0) * r(), a = r() * TAU, k = P.kick, d = std::sqrt(px * px + py * py) + 1e-6;
        x[s] = px; y[s] = py; vx[s] = k * (-py / d * .7 + std::cos(a) * .5); vy[s] = k * (px / d * .7 + std::sin(a) * .5);
        u[s] = r(); q[s] = (s & 1) ? -1 : 1; on[s] = 1;
    }
    void step(const Par& P, double dt) {
        const double cx = (P.x0 + P.x1) * .5, cy = (P.y0 + P.y1) * .5;
        for (int s = 0; s < NS; s++) {
            const bool want = P.pn ? ref[s] > 0 : s < P.n;
            if (want && !on[s]) spawn(P, s); else if (!want) on[s] = 0;
            if (on[s]) m[s] = std::max(.05, P.mass * (1 + P.rm * (u[s] * 2 - 1) * .9));
        }
        dt *= P.spd;
        if (!(dt > 0)) return;
        if (P.mot == 2) flock::steer(NS, on, x, y, vx, vy, t, P.x0, P.x1, P.y0, P.y1, (uint32_t)P.seed, flock::steerOf(P.grav, P.mag, P.det, P.dri, P.flow, P.cen), ax, ay);   // Flock (25 Dec 2026)
        else for (int s = 0; s < NS; s++) {
            if (!on[s]) continue;
            const double px = x[s], py = y[s], ms = m[s];
            double fx = 0, fy = 0;
            if (P.mot) {
                const double f = 1 + P.det * 7, tt = t * P.dri * 2;
                const double a = PI * (std::sin(px * f + ph[0] + tt) + std::sin(py * f * 1.31 + ph[1] - tt * .8) + std::sin((px - py) * f * .77 + ph[2] + tt * .5));
                fx = P.flow * 4 * std::cos(a) / ms; fy = P.flow * 4 * std::sin(a) / ms;
            } else {
                for (int j = 0; j < NS; j++) {
                    if (j == s || !on[j]) continue;
                    const double dx = x[j] - px, dy = y[j] - py, d2 = dx * dx + dy * dy + .01, iv = 1 / (d2 * std::sqrt(d2));
                    const double k = P.grav * 1.2 * m[j] - P.mag * 1.2 * q[s] * q[j] / ms;
                    fx += k * dx * iv; fy += k * dy * iv;
                }
                fx -= P.cen * 6 * (px - cx); fy -= P.cen * 6 * (py - cy);
            }
            ax[s] = fx; ay[s] = fy;
        }
        const double dk = std::exp(-P.drag * 3 * dt);
        for (int s = 0; s < NS; s++) {
            if (!on[s]) continue;
            double wx = (vx[s] + ax[s] * dt) * dk, wy = (vy[s] + ay[s] * dt) * dk;
            const double v2 = wx * wx + wy * wy;
            if (v2 > 36) { const double c = 6 / std::sqrt(v2); wx *= c; wy *= c; }
            double nx = x[s] + wx * dt, ny = y[s] + wy * dt;
            if (nx < P.x0) { nx = 2 * P.x0 - nx; wx = wx < 0 ? -wx : wx; } else if (nx > P.x1) { nx = 2 * P.x1 - nx; wx = wx > 0 ? -wx : wx; }
            if (ny < P.y0) { ny = 2 * P.y0 - ny; wy = wy < 0 ? -wy : wy; } else if (ny > P.y1) { ny = 2 * P.y1 - ny; wy = wy > 0 ? -wy : wy; }
            x[s] = nx < P.x0 ? P.x0 : nx > P.x1 ? P.x1 : nx; y[s] = ny < P.y0 ? P.y0 : ny > P.y1 ? P.y1 : ny; vx[s] = wx; vy[s] = wy;
        }
        t += dt;
    }
    // left-right, up-down (-1 to 1), distance from the middle, speed, mass (0 to 1)
    void attr(const Par& P, int s, double* o) const {
        const double px = x[s] * P.sc, py = y[s] * P.sc, d = std::sqrt(px * px + py * py), v = std::sqrt(vx[s] * vx[s] + vy[s] * vy[s]) * P.spd * .5;
        o[0] = px < -1 ? -1 : px > 1 ? 1 : px; o[1] = py < -1 ? -1 : py > 1 ? 1 : py; o[2] = d > 1 ? 1 : d; o[3] = v > 1 ? 1 : v; o[4] = .5 + (u[s] - .5) * P.rm;
    }
};

const char* kTargets[] = {"", "start", "size", "pan", "pitch", "gain", "fade", "rev"};
const char* kTgKeys[5] = {"tx", "ty", "td", "ts", "tm"};
}  // namespace

class VectorGrain : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"sc", "Scale", "%", 0, 200, 100}, {"spd", "Speed", "%", 0, 400, 100}, {"gain", "Gain", "x%", 0, 1, .6}, {"num", "Grains", "n", 1, 16, 6},
            {"att", "Attack", "s", .001, 5, .02}, {"dec", "Decay", "s", .005, 5, .4, false},   // needs Sustain under 100 %
            {"sus", "Sustain", "x%", 0, 1, 1}, {"rel", "Release", "s", .01, 8, .5},
            {"gst", "Start", "%", 0, 100, 20}, {"gsz", "Size", "ms", 5, 2000, 220}, {"gfd", "Fade", "%", 0, 100, 30}, {"gfc", "Fade center", "%", -100, 100, 0},
            {"gpan", "Pan", "", -1, 1, 0}, {"ggn", "Gain", "x%", 0, 1, .8}, {"gpit", "Pitch", "st", -24, 24, 0},
            {"ax", "X", "%", -100, 100, 100}, {"ay", "Y", "%", -100, 100, 30},
            {"ad", "Distance", "%", -100, 100, 0, false}, {"as", "Speed", "%", -100, 100, 0, false}, {"am", "Mass", "%", -100, 100, 0, false},   // only with a target
            {"mass", "Mass", "", .2, 5, 1}, {"rm", "Rnd > Mass", "%", 0, 100, 30}, {"grav", "Gravity", "%", -100, 100, 30}, {"mag", "Magnet", "%", 0, 100, 0},
            {"cen", "Center", "%", 0, 100, 40}, {"drag", "Drag", "%", 0, 100, 0},
            {"flow", "Flow", "%", 0, 100, 50, false}, {"det", "Detail", "%", 0, 100, 30, false}, {"dri", "Drift", "%", 0, 100, 30, false},   // only with Motion: Flow
            {"kick", "Start speed", "%", 0, 100, 50}, {"seed", "Seed", "n", 1, 99, 1},
            {"x0", "X from", "", 0, 1, 0, false}, {"x1", "X to", "", 0, 1, 1, false}, {"y0", "Y from", "", 0, 1, 0, false}, {"y1", "Y to", "", 0, 1, 1, false},
            {"og", "Output", "dB", -24, 24, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        for (int k = 0; k < 5; k++)
            if (key == kTgKeys[k]) { tg_[k] = 0; for (int i = 1; i < 8; i++) if (v == kTargets[i]) tg_[k] = i; return; }
        if (key == "mot") mot_ = v == "w" ? 1 : v == "k" ? 2 : 0;
        else if (key == "div") { const double d = std::atof(v.c_str()); div_ = d > 0 ? d : .5; }
        else if (key == "buf") { bufId_ = v; if (!v.empty() && v[0] == '@') useBuiltIn(); else if (!user_) mono_.reset(); }
    }
    void setJson(const JValue& o) override {
        tg_[0] = 3; tg_[1] = 1; tg_[2] = tg_[3] = tg_[4] = 0;   // the app's defaults: X to pan, Y to start
        pn_ = rev_ = sync_ = false; kf_ = true; mot_ = 0; div_ = .5;
        Instrument::setJson(o);
    }
    void setSample(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) override {
        if (!L || L->empty()) return;
        auto m = std::make_shared<std::vector<float>>(L->size());
        const bool st = R && R->size() == L->size();
        for (size_t i = 0; i < L->size(); i++) (*m)[i] = st ? .5f * ((*L)[i] + (*R)[i]) : (*L)[i];
        mono_ = m; user_ = true;
    }
    // for the device's picture (an instrument of its own, no sound): the field moves on by `seconds`
    void glance(double seconds) { for (int k = (int)(seconds * sr_ / CK); k-- > 0 && nv_;) tick(); }
    // slot, its five values, where its loop starts and how long it is (parts of the sample)
    template <class F> void eachParticle(F f) const {
        double o[5];
        for (int i = 0; i < nv_; i++)
            for (int k = 0; k < vo_[i].ng; k++) {
                const Grain& g = vo_[i].g[k];
                if (!F_.on[g.s]) continue;
                F_.attr(par_, g.s, o);
                f(g.s, o, g.nSt, g.nLen / (double)vo_[i].buf->size());
            }
    }

protected:
    void setExtra(const std::string& key, double v) override {
        if (key == "pn") pn_ = v != 0; else if (key == "rev") rev_ = v != 0; else if (key == "sync") sync_ = v != 0;
        else if (key == "kf") kf_ = v != 0;
        else if (key == "div") div_ = v > 0 ? v : .5;
    }
    void reset() override {
        nv_ = 0; ck_ = 0; fieldOn_ = false; cnt_ = 0;
        if (!mono_ || (!bufId_.empty() && bufId_[0] == '@' && !user_)) useBuiltIn();
        const auto& P = params();
        nk_ = (int)P.size();
        for (int i = 0; i < nk_; i++) sm_[i] = p(P[i].key);
        a_ = 1 - std::exp(-(CK / sr_) / .006);
        pitchModReset();
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < nk_; i++) sm_[i] = p(P[i].key); }

    void onNoteOn(int pitch, double vel) override {
        if (!mono_ || mono_->size() < 64) return;
        purge();
        if (!nv_ || !fieldOn_) {   // nothing sounds: the field starts again from its seed, the tick grid at this note
            settle();
            build(par_);
            F_.init((uint32_t)(((uint32_t)par_.seed * 7919u + 12345u) ^ 0x2545f491u)); fieldOn_ = true; ck_ = 0;
        }
        const Par& P = par_;
        int act = 0; V* old = nullptr;
        for (int i = 0; i < nv_; i++) { V& v = vo_[i]; if (!v.kill) { act++; if (!old || v.born < old->born) old = &v; } }
        if (act >= (pn_ ? NS : NV) && old) old->kill = true;
        if (nv_ >= NSLOT) return;   // every slot fading out: drop the note
        V& v = vo_[nv_];
        v = V();
        if (pn_) {
            int s = -1;
            for (int k = 0; k < NS; k++) if (F_.ref[k] <= 0) { s = k; break; }
            if (s < 0) s = old && old->ng ? old->g[0].s : 0;
            F_.ref[s]++; v.g[v.ng++].s = s;
        } else for (int s = 0; s < P.n; s++) { F_.ref[s]++; v.g[v.ng++].s = s; }
        nv_++;
        v.pitch = pitch; v.rate = kf_ ? std::exp2((pitch - 60) / 12.0) : 1; v.vel = std::max(0.0, std::min(1.5, vel)); v.born = cnt_++;
        v.buf = mono_;
    }
    void onNoteOff(int pitch) override { for (int i = 0; i < nv_; i++) if (vo_[i].pitch == pitch && !vo_[i].rel) { vo_[i].rel = true; break; } }
    void onAllOff() override { for (int i = 0; i < nv_; i++) vo_[i].kill = true; }

    void renderSpan(float* L, float* R, int n) override {
        int i = 0;
        while (i < n) {
            if (!nv_) {   // nothing sounds: the field and the tick grid wait (the app's worklet)
                for (; i < n; i++) { L[i] = R[i] = 0; pitchMod(sr_); }
                return;
            }
            if (ck_ <= 0) { tick(); ck_ = CK; }
            const int m = std::min(n - i, ck_);
            double pm[CK];
            for (int j = 0; j < m; j++) { pm[j] = pitchMod(sr_); oL_[j] = oR_[j] = 0; }
            int ng = 0; for (int k = 0; k < nv_; k++) if (vo_[k].go) ng += vo_[k].ng;
            hq_ = ng <= 32;   // task NB (8 Dec): the band-limited read up to 32 grains at once (the web's Hi-Fi rule)
            for (int k = 0; k < nv_; k++) if (vo_[k].go) render(vo_[k], m, pm);
            for (int j = 0; j < m; j++) { L[i + j] = (float)oL_[j]; R[i + j] = (float)oR_[j]; }
            i += m; ck_ -= m;
            if (ck_ <= 0) purge();
        }
    }

private:
    struct Grain {
        int s = 0, on = 0, rv = 0, nRv = 0;
        double tr = 0, sl = 0, st = 0, fi = .1, fo = .1, inc = 1, l = 0, r = 0, dl = 0, dr = 0, nSt = 0, nLen = 64, nFd = 0;
    };
    struct V {
        int pitch = 0, ng = 0;
        bool rel = false, kill = false, go = false, done = false;
        unsigned long born = 0;
        double rate = 1, vel = 1, kg = 1, t = 0, lv = 0, e = 0, de = 0;
        Mono buf;
        Grain g[NS];
    };
    enum { SC, SPD, GAIN, NUM, ATT, DEC, SUS, REL, GST, GSZ, GFD, GFC, GPAN, GGN, GPIT, AX, AY, AD, AS, AM, MASS, RM, GRAV, MAG, CEN, DRAG, FLOW, DET, DRI, KICK, SEED, X0, X1, Y0, Y1, OG, kK };

    void useBuiltIn() {
        const std::string id = bufId_ == "@glass" || bufId_ == "@rain" ? bufId_ : std::string("@choir");
        const smp::Buf b = smp::builtIn(id, sr_);
        auto m = std::make_shared<std::vector<float>>(b.L->size());
        for (size_t i = 0; i < m->size(); i++) (*m)[i] = .5f * ((*b.L)[i] + (*b.R)[i]);
        mono_ = m; user_ = false;
    }
    void purge() {
        int w = 0;
        for (int i = 0; i < nv_; i++) {
            if (vo_[i].done) { for (int k = 0; k < vo_[i].ng; k++) F_.ref[vo_[i].g[k].s]--; vo_[i].buf.reset(); continue; }
            if (w != i) { vo_[w] = vo_[i]; vo_[i].buf.reset(); }
            w++;
        }
        nv_ = w;
    }
    // the settings of this tick from the smoothed knobs (the app's vgPar)
    void build(Par& P) {
        const double* g = sm_;
        P.pn = pn_; P.n = (int)std::lround(dsp::clampd(p("num"), 1, 16)); P.seed = (int)std::lround(p("seed"));
        P.gain = g[GAIN] * std::pow(10.0, g[OG] / 20) * 3.2; P.gn = 1 / std::sqrt(pn_ ? 1.0 : (double)P.n);
        P.sc = g[SC] / 100; P.spd = g[SPD] / 100;
        P.att = std::max(.001, g[ATT]); P.dec = std::max(.005, g[DEC]); P.sus = g[SUS]; P.rel = std::max(.01, g[REL]);
        P.st = g[GST] / 100; P.sz = sync_ ? div_ * 60 / bpm_ : g[GSZ] / 1000; P.fd = g[GFD] / 100; P.fcr = (g[GFC] + 100) / 200;
        P.pan = g[GPAN]; P.gg = g[GGN]; P.pit = g[GPIT]; P.rev = rev_;
        for (int k = 0; k < 5; k++) { P.am[k] = g[AX + k] / 100; P.tg[k] = tg_[k]; }
        P.mass = g[MASS]; P.rm = g[RM] / 100; P.mot = mot_; P.grav = g[GRAV] / 100; P.mag = g[MAG] / 100; P.cen = g[CEN] / 100; P.drag = g[DRAG] / 100;
        P.flow = g[FLOW] / 100; P.det = g[DET] / 100; P.dri = g[DRI] / 100; P.kick = g[KICK] / 100;
        const double x0 = dsp::clampd(g[X0], 0, .96), x1 = dsp::clampd(g[X1], x0 + .04, 1), y0 = dsp::clampd(g[Y0], 0, .96), y1 = dsp::clampd(g[Y1], y0 + .04, 1);
        P.x0 = x0 * 2 - 1; P.x1 = x1 * 2 - 1; P.y0 = y0 * 2 - 1; P.y1 = y1 * 2 - 1;
    }
    // every 64 frames: the knobs glide, the field moves, every note's envelope and every loop's pitch, pan and level
    void tick() {
        const auto& PI_ = params();
        for (int i = 0; i < nk_; i++) { const double t = p(PI_[i].key); sm_[i] += (t - sm_[i]) * a_; if (std::fabs(t - sm_[i]) < 1e-9 * (1 + std::fabs(t))) sm_[i] = t; }
        build(par_);
        const Par& P = par_;
        const double sr = sr_, dt = CK / sr;
        F_.step(P, dt);
        double av[5];
        for (int vi = 0; vi < nv_; vi++) {
            V& v = vo_[vi];
            v.go = true;
            const double len = (double)v.buf->size();
            double en;
            if (v.kill) { v.kg -= .25; if (v.kg <= 0) { v.kg = 0; v.done = true; } }
            if (!v.rel && !v.kill) { v.t += dt; en = v.t < P.att ? v.t / P.att : v.t < P.att + P.dec ? 1 - (1 - P.sus) * (v.t - P.att) / P.dec : P.sus; v.lv = en; }
            else { v.lv *= std::exp(-dt * 5 / P.rel); en = v.lv; if (en < 1e-4) { en = 0; v.lv = 0; v.done = true; } }
            en *= v.kg; v.de = (en - v.e) / CK;
            for (int k = 0; k < v.ng; k++) {
                Grain& g = v.g[k];
                const int s = g.s;
                double amp = 0, pan = 0;
                if (F_.on[s]) {
                    F_.attr(P, s, av);
                    double mS = 0, mZ = 0, mP = 0, mT = 0, mG = 0, mF = 0, mR = 0;
                    for (int q = 0; q < 5; q++) {
                        const int tg = P.tg[q]; const double a = P.am[q];
                        if (!tg || !a) continue;
                        const double x = av[q] * a;
                        switch (tg) { case 1: mS += x; break; case 2: mZ += x; break; case 3: mP += x; break; case 4: mT += x; break; case 5: mG += x; break; case 6: mF += x; break; default: mR += x; }
                    }
                    double st = P.st + mS; st -= std::floor(st); g.nSt = st;
                    double sl = P.sz * sr * std::exp2(mZ * 3); if (sl < 32) sl = 32; if (sl > len) sl = len; g.nLen = sl;
                    const double fd = P.fd + mF; g.nFd = fd < 0 ? 0 : fd > 1 ? 1 : fd; g.nRv = (P.rev + mR) > .5 ? 1 : 0;
                    g.inc = v.rate * std::exp2((P.pit + mT * 24) / 12);
                    pan = dsp::clampd(P.pan + mP, -1, 1);
                    const double gg = dsp::clampd(P.gg * (1 + mG), 0, 2);
                    amp = v.vel * P.gain * gg * P.gn;
                }
                const double x = (pan + 1) * PI / 4, tl = amp * std::cos(x), tr = amp * std::sin(x);
                if (!g.on) { g.on = 1; g.l = tl; g.r = tr; g.dl = g.dr = 0; g.tr = 0; g.sl = 0; }
                else { g.dl = (tl - g.l) / CK; g.dr = (tr - g.r) / CK; }
            }
        }
    }
    // 4-point cubic (Hermite), around the loop of the whole sample; pitched up (speed above 1, up to 32 grains): the
    // band-limited read of dsp/al_sincread.h (task NB, 8 Dec: lane N's SQRD), so high notes do not fold back
    double read(const std::vector<float>& c, double x, double speed) const {
        const long N = (long)c.size(), i = (long)x; const double f = x - (double)i;
        auto at = [&](long k) -> double { k %= N; if (k < 0) k += N; return (double)c[(size_t)k]; };
        if (hq_ && std::fabs(speed) > 1.0001) return dsp::sincRead(sb_, at, x, speed);
        const double y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
        const double c1 = .5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - .5 * y3, c3 = .5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    void render(V& v, int n, const double* pmv) {
        const std::vector<float>& c = *v.buf;
        const double len = (double)c.size(), fcr = par_.fcr, de = v.de, e0 = v.e;
        for (int k = 0; k < v.ng; k++) {
            Grain& g = v.g[k];
            if (!g.on) continue;
            double tr = g.tr, sl = g.sl, st = g.st, fi = g.fi, fo = g.fo, l = g.l, r = g.r;
            int rv = g.rv;
            const double inc = g.inc, dl = g.dl, dr = g.dr;
            for (int j = 0; j < n; j++) {
                if (tr >= sl) {   // a new pass through the loop takes Start, Size, Fade and Reverse
                    tr = 0; sl = g.nLen; st = g.nSt * len; rv = g.nRv;
                    const double mf = std::min(.45, .002 * sr_ / sl);
                    fi = g.nFd * fcr; fo = g.nFd * (1 - fcr); if (fi < mf) fi = mf; if (fo < mf) fo = mf;
                }
                const double f = tr / sl;
                double w = f < fi ? f / fi : f > 1 - fo ? (1 - f) / fo : 1;
                if (w < 1) w = w * w * (3 - 2 * w);
                double pos = st + (rv ? sl - tr : tr);
                if (pos >= len) pos -= len;
                if (pos >= len || pos < 0) pos = 0;
                const double y = read(c, pos, inc * pmv[j]) * w * (e0 + de * (j + 1));
                tr += inc * pmv[j]; l += dl; r += dr;
                oL_[j] += y * l; oR_[j] += y * r;
            }
            g.tr = tr; g.sl = sl; g.st = st; g.rv = rv; g.fi = fi; g.fo = fo; g.l = l; g.r = r;
        }
        v.e = e0 + de * n;
    }

    const dsp::SincBank& sb_ = dsp::sincBank();   // built with the instrument, off the audio thread
    bool hq_ = true;
    Field F_;
    bool fieldOn_ = false;
    Par par_{};
    V vo_[NSLOT];
    int nv_ = 0, ck_ = 0, nk_ = 0;
    unsigned long cnt_ = 0;
    double sm_[64] = {}, a_ = .2, oL_[CK] = {}, oR_[CK] = {}, div_ = .5;
    bool pn_ = false, rev_ = false, sync_ = false, kf_ = true;
    int mot_ = 0, tg_[5] = {3, 1, 0, 0, 0};
    Mono mono_;
    std::string bufId_ = "@choir";
    bool user_ = false;
};

REGISTER_AL_INSTRUMENT("vgrain", VectorGrain);

}  // namespace inst
}  // namespace al
