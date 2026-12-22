// Emit (preset "emit"), native (task NI run 9): a granular instrument. The picture is the spectrogram of a sample (time
// from left to right, pitch from bottom to top); one or two emitters shoot particles across it. Every particle is a small
// voice that plays the spot of the sample it is over: a stream of overlapping Hann grains (so its speed never changes the
// pitch; it reads backwards while it moves left), then a high cut and a low cut around its height (Flt width octaves, Q),
// or, with "height pans", a pan by its height. Written in C++ after the app's worklet 'al-emit' (index.html, emCore and
// EWLB, v0.174 and H21c):
//   per emitter  Angle, Width (the spread around it), both ways, Force, Friction, Rate (shots a second), Burst
//                (particles a shot), Spread (spaces a burst out), Grains (the most alive at once), Lifetime, Pitch, Glide
//                (how slowly the sound follows its particle), Blur (grain length), Flt width, Q, Level, its region (rx ry rw
//                rh) and edges (bounce or wrap)
//   movement     two sources (8 shapes) on Angle, Width, Force, Friction, Rate, Lifetime, Pitch, Filter width, left-right,
//                up-down, of emitter 1, 2 or both
//   whole        Level, Output (og), Seed, Key follow (kf), 12 notes, 192 particles in all
// Improvements on the web version (the user's N6): a sounding particle follows Pitch, pitch bend and the mod wheel at once
// (the web kept a grain's speed until its next grain); the sample is read with a 4-point cubic (the web's Hi-Fi read);
// knobs read on the 64-frame tick of each note glide there as in the app (Level, Flt width, Q: about 4 ms).
// The particles run on each note's own 64-frame tick from its exact start frame, so the output does not depend on the
// block size. The sample: the app's built-in ones ('@choir', '@glass', '@rain') or the user's own (setSample, "sfile"),
// both channels mixed to one as the app does.
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "builtin_samples.h"
#include "instrument.h"
#include "../dsp/al_sincread.h"

namespace al {
namespace inst {

namespace {
constexpr int CK = 64, NVX = 12, NPX = 192, SLOTS = 24, SN = 2048;
constexpr double TAU = 6.283185307179586, PI = 3.141592653589793, AR = 2;
using Mono = std::shared_ptr<const std::vector<float>>;

double cl(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
struct Rng32 {   // the app's xorshift generator, 32-bit unsigned
    uint32_t s = 1;
    void seed(uint32_t v) { s = v ? v : 1; }
    double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; }
};

// the knobs of one emitter, read from the instrument's values
struct Em {
    int on = 0, bip = 0, ym = 0, bur = 1, grn = 16;
    double x = .1, y = .35, w = .1, h = .3, ang = 0, wid = 30, frc = .4, fri = .1, rate = 6, spr = 0, life = 1.5, pit = 0, gl = 0, blur = 0, fw = 2, fq = .9, gn = 0;
};
struct Mod { int sh = 0, tg = 0, to = 0; double rate = .5, amt = 0; };
struct Par { Em em[2]; Mod mod[2]; double gain = 2.4; int ex = 0, ey = 0, kf = 1; uint32_t seed = 1; };

struct Grain { int on = 0, i = 0, n = 1; double pos = 0, inc = 0, dir = 1; };
struct Part {
    int e = 0, wr = 0, au = 0, wj = 0, nf = 0, hc = 0, w = 0, gl = 2048;
    double x = 0, y = 0, vx = 0, vy = 0, age = 0, life = 1, po = 0;
    // the sound of the particle
    double xs = 0, ys = 0, en = 0, de = 0, amp = 0, da = 0, aT = 0, pn = 0, pl = .7, pr = .7, inc = 1, jit = 0, fwS = 2, fqS = .9;
    double h0 = 1, h1 = 0, h2 = 0, ha1 = 0, ha2 = 0, l0 = 1, l1 = 0, l2 = 0, la1 = 0, la2 = 0, z1 = 0, z2 = 0, z3 = 0, z4 = 0;
    int am0 = 0;
    Grain g0, g1;
};
struct EmState { double tn = 0, bt = 0, bs = 0; int bl = 0, n = 0; };
struct Lfo { long ci = -1; double rv = 0; };
struct Motion { double ang = 0, wid = 0, x = 0, y = 0, fw = 0, pit = 0, frc = 0, fri = 0; };

struct Voice {
    int used = 0, pitch = 0, held = 1, kill = 0, kz = 0, ck = 0;
    long born = 0;
    double t = 0, rate = 1, vel = 1, kg = 1;
    Rng32 r, ar;
    EmState em[2];
    Lfo lf[2];
    Motion mo[2];
    uint32_t bornId = 0;
    Mono buf;
    std::vector<Part> ps;
};
}  // namespace

class Emit : public Instrument {
public:
    Emit() {
        for (int i = 0; i <= SN; i++) { const double s = std::sin(PI * i / SN); win_[i] = s * s; }
        for (Voice& v : vo_) v.ps.reserve(NPX + 8);
        order_.reserve(SLOTS);
    }
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = [] {
            std::vector<ParamInfo> p;
            for (int k = 1; k <= 2; k++) {
                const std::string s = std::to_string(k);
                const bool m = k == 1;   // emitter 2 is off by default: its knobs are fine ones for the checks
                p.push_back({"ang" + s, "Angle", "deg", 0, 360, k == 1 ? 0.0 : 180.0, false});   // its two ends are one direction
                p.push_back({"wid" + s, "Width", "deg", 0, 360, 30, m});
                p.push_back({"frc" + s, "Force", "%", 0, 100, 40, m});
                p.push_back({"fri" + s, "Friction", "%", 0, 100, 10, m});
                p.push_back({"rate" + s, "Rate", "Hz", .2, 40, 6, m});
                p.push_back({"bur" + s, "Burst", "", 1, 12, 1, m});
                p.push_back({"spr" + s, "Spread", "%", 0, 100, 0, false});   // needs Burst above 1
                p.push_back({"grn" + s, "Grains", "", 1, 48, 16, m});
                p.push_back({"life" + s, "Lifetime", "s", .05, 8, 1.5, m});
                p.push_back({"pit" + s, "Pitch", "st", -24, 24, 0, m});
                p.push_back({"gl" + s, "Glide", "s", 0, 2, 0, m});
                p.push_back({"blur" + s, "Blur", "%", 0, 100, 0, m});
                p.push_back({"fw" + s, "Flt width", "oct", .2, 8, 2, m});
                p.push_back({"fq" + s, "Q", "", .5, 12, .9, m});
                p.push_back({"lv" + s, "Level", "x%", 0, 1, .7, m});
                p.push_back({"rx" + s, "Region x", "x%", 0, 1, k == 1 ? .1 : .7, false});
                p.push_back({"ry" + s, "Region y", "x%", 0, 1, .35, false});
                p.push_back({"rw" + s, "Region width", "x%", .005, 1, .1, false});
                p.push_back({"rh" + s, "Region height", "x%", .005, 1, .3, false});
                p.push_back({"mr" + s, "Movement rate", "Hz", .02, 20, .5, false});   // need an Amount and a target
                p.push_back({"ma" + s, "Movement amount", "%", -100, 100, 0, false});
                p.push_back({"me" + s, "Movement of", "", 0, 2, 0, false});
            }
            p.push_back({"seed", "Seed", "", 1, 99, 1, true});
            p.push_back({"gain", "Level", "x%", 0, 1, .6, true});
            p.push_back({"og", "Output", "dB", -24, 12, 0, false});
            return p;
        }();
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "buf") { bufId_ = v; if (!v.empty() && v[0] == '@') useBuiltIn(); else if (!user_) mono_.reset(); }
        else if (key == "ms1" || key == "ms2") { static const char* S[] = {"sine", "tri", "up", "down", "sq", "rnd", "fall", "rise"}; int i = 0; for (int k = 0; k < 8; k++) if (v == S[k]) i = k; sh_[key[2] - '1'] = i; cache(); }
        else if (key == "mt1" || key == "mt2") { static const char* T[] = {"", "ang", "wid", "frc", "fri", "rate", "life", "pit", "fw", "x", "y"}; int i = 0; for (int k = 0; k < 11; k++) if (v == T[k]) i = k; tg_[key[2] - '1'] = i; cache(); }
    }
    void setJson(const JValue& o) override {
        const int F[9] = {1, 0, 0, 0, 0, 0, 0, 0, 1};   // on1 and Key follow on, the rest off, unless the project says otherwise
        std::memcpy(flags_, F, sizeof F);
        sh_[0] = sh_[1] = tg_[0] = tg_[1] = 0;
        Instrument::setJson(o);
        cache();
    }
    void setSample(std::shared_ptr<const std::vector<float>> L, std::shared_ptr<const std::vector<float>> R) override {
        if (!L || L->empty()) return;
        auto m = std::make_shared<std::vector<float>>(L->size());
        const bool st = R && R->size() == L->size();
        for (size_t i = 0; i < L->size(); i++) (*m)[i] = st ? .5f * ((*L)[i] + (*R)[i]) : (*L)[i];
        mono_ = m; user_ = true;
    }
    // for the device's picture (an instrument of its own, no sound): the particles move on by `seconds`
    void glance(double seconds) {
        for (int k = (int)(seconds * sr_ / CK); k-- > 0 && !order_.empty();) { for (int s : order_) tick(vo_[s]); sweep(); }
    }
    template <class F> void eachParticle(F f) const { for (int s : order_) for (const Part& a : vo_[s].ps) f(a.e, a.x, a.y, a.en + a.de * CK); }

protected:
    // booleans and switches: on1 on2 bip1 bip2 ym1 ym2 edx edy kf
    void setExtra(const std::string& key, double v) override {
        static const char* K[] = {"on1", "on2", "bip1", "bip2", "ym1", "ym2", "edx", "edy", "kf"};
        for (int i = 0; i < 9; i++) if (key == K[i]) { flags_[i] = v != 0; cache(); return; }
    }
    void changed(const std::string& key) override { (void)key; cache(); }
    void reset() override {
        for (Voice& v : vo_) { v.used = 0; v.ps.clear(); }
        order_.clear();
        np_ = 0; cnt_ = 0;
        if (!bufId_.empty() && bufId_[0] == '@' && !user_) useBuiltIn();
        if (!mono_) useBuiltIn();
        pitchModReset();
        cache();
    }
    void onNoteOn(int pitch, double vel) override { start(pitch, vel); }
    void onNoteOff(int pitch) override { for (int s : order_) { Voice& v = vo_[s]; if (v.pitch == pitch && v.held && !v.kill) { v.held = 0; break; } } }
    void onAllOff() override { for (int s : order_) vo_[s].kill = 1; }

    // the notes tick in time order (each on its own 64-frame grid from its exact start), so how many particles may
    // still be made (192 in all) does not depend on the block size
    void renderSpan(float* L, float* R, int n) override {
        while (n > kSpan) { renderSpan(L, R, kSpan); L += kSpan; R += kSpan; n -= kSpan; }
        for (int i = 0; i < n; i++) { L[i] = 0; R[i] = 0; pm_[i] = (float)pitchMod(sr_); }
        int i = 0;
        while (i < n && !order_.empty()) {
            for (int s : order_) { Voice& v = vo_[s]; if (v.ck <= 0) { tick(v); v.ck = CK; } }
            sweep();
            int m = n - i;
            for (int s : order_) m = std::min(m, vo_[s].ck);
            for (int s : order_) { draw(vo_[s], L, R, i, m); vo_[s].ck -= m; }
            i += m;
        }
    }

private:
    static constexpr int kSpan = 4096;
    bool gone(const Voice& v) const { return (v.kill && v.kz) || (!v.held && v.ps.empty()); }
    void drop(int k) { Voice& v = vo_[order_[k]]; np_ -= (int)v.ps.size(); v.ps.clear(); v.used = 0; order_.erase(order_.begin() + k); }
    void sweep() { for (size_t k = order_.size(); k-- > 0;) if (gone(vo_[order_[k]])) drop((int)k); }
    void useBuiltIn() {
        const std::string id = bufId_ == "@glass" || bufId_ == "@rain" ? bufId_ : std::string("@choir");
        const smp::Buf b = smp::builtIn(id, sr_);
        auto m = std::make_shared<std::vector<float>>(b.L->size());
        for (size_t i = 0; i < m->size(); i++) (*m)[i] = .5f * ((*b.L)[i] + (*b.R)[i]);
        mono_ = m; user_ = false;
    }
    // the knobs as the app's emPar works them out
    void cache() {
        Par P;
        for (int k = 0; k < 2; k++) {
            const std::string s = std::to_string(k + 1);
            Em& E = P.em[k];
            E.w = cl(p("rw" + s), .005, 1); E.h = cl(p("rh" + s), .005, 1);
            E.x = cl(p("rx" + s), 0, 1 - E.w); E.y = cl(p("ry" + s), 0, 1 - E.h);
            E.on = flags_[k]; E.bip = flags_[2 + k]; E.ym = flags_[4 + k];
            E.ang = p("ang" + s); E.wid = p("wid" + s); E.frc = p("frc" + s) / 100; E.fri = p("fri" + s) / 100;
            E.rate = p("rate" + s); E.bur = (int)std::lround(p("bur" + s)); E.spr = p("spr" + s) / 100; E.grn = (int)std::lround(p("grn" + s));
            E.life = p("life" + s); E.pit = p("pit" + s); E.gl = p("gl" + s); E.blur = p("blur" + s) / 100; E.fw = p("fw" + s); E.fq = p("fq" + s);
            E.gn = p("lv" + s) / std::sqrt(std::max(1.0, std::min((double)E.grn, E.rate * E.bur * E.life))) * (E.ym ? 1 : 1 + 2.2 / (.5 + E.fw));
            Mod& M = P.mod[k];
            M.sh = sh_[k]; M.tg = tg_[k]; M.rate = p("mr" + s); M.amt = p("ma" + s) / 100; M.to = (int)std::lround(p("me" + s));
        }
        P.gain = p("gain") * std::pow(10.0, p("og") / 20) * 4;
        P.seed = (uint32_t)std::lround(p("seed"));
        P.ex = flags_[6]; P.ey = flags_[7]; P.kf = flags_[8];
        P_ = P;
    }
    void start(int pitch, double vel) {
        if (!mono_) return;
        sweep();
        int act = 0, old = -1;
        for (int s : order_) { Voice& v = vo_[s]; if (!v.kill) { act++; if (old < 0 || v.born < vo_[old].born) old = s; } }
        if (act >= NVX && old >= 0) vo_[old].kill = 1;
        int slot = -1;
        for (int s = 0; s < SLOTS; s++) if (!vo_[s].used) { slot = s; break; }
        if (slot < 0) {   // every slot busy (fast notes while old ones fade): the oldest goes at once
            size_t k = 0;
            for (size_t j = 1; j < order_.size(); j++) if (vo_[order_[j]].born < vo_[order_[k]].born) k = j;
            slot = order_[k]; drop((int)k);
        }
        Voice& v = vo_[slot];
        const uint32_t seed = ((P_.seed * 7919u + (uint32_t)pitch * 104729u + 12345u) ^ 0x2545f491u);
        v.r.seed(seed); v.ar.seed(seed ^ 0x5bd1e995u);
        v.used = 1; v.pitch = pitch; v.held = 1; v.kill = 0; v.kz = 0; v.ck = 0; v.born = cnt_++; v.t = 0;
        v.rate = P_.kf ? std::exp2((pitch - 60) / 12.0) : 1; v.vel = cl(vel, 0, 1.5); v.kg = 1; v.bornId = 0;
        for (EmState& e : v.em) e = EmState();
        for (Lfo& l : v.lf) l = Lfo();
        for (Motion& m : v.mo) m = Motion();
        v.buf = mono_;
        v.ps.clear();
        order_.push_back(slot);
    }
    // one step of the particles (the app's emCore step): new ones while held, movement, edges
    int step(Voice& V, const Par& P, double dt, bool held, int room) {
        double md[2][10] = {{0}}, fk[2] = {1, 1};
        int made = 0;
        for (int k = 0; k < 2; k++) {
            const Mod& m = P.mod[k];
            if (!m.tg || !m.amt) continue;
            const double ph = V.t * m.rate, fr = ph - std::floor(ph);
            double o = 0;
            switch (m.sh) {
            case 0: o = .5 * std::sin(TAU * ph); break;
            case 1: o = (fr < .5 ? fr * 2 : 2 - fr * 2) - .5; break;
            case 2: o = fr; break;
            case 3: o = 1 - fr; break;
            case 4: o = fr < .5 ? .5 : -.5; break;
            case 5: { const long ci = (long)std::floor(ph); if (ci != V.lf[k].ci) { V.lf[k].ci = ci; V.lf[k].rv = V.r() - .5; } o = V.lf[k].rv; break; }
            case 6: o = ph < 1 ? 1 - ph : 0; break;
            default: o = ph < 1 ? ph : 1;
            }
            o *= m.amt;
            for (int e = 0; e < 2; e++) if (m.to == 2 || m.to == e) md[e][m.tg - 1] += o;
        }
        for (int e = 0; e < 2; e++) {
            const Em& E = P.em[e]; EmState& S = V.em[e]; Motion& M = V.mo[e]; const double* d = md[e];
            M.ang = E.ang + d[0] * 360; M.wid = cl(E.wid + d[1] * 360, 0, 360); M.frc = cl(E.frc + d[2], 0, 1); M.fri = cl(E.fri + d[3], 0, 1);
            M.pit = d[6] * 24; M.fw = d[7] * 8;
            M.x = cl(E.x + d[8], -E.w * .5, 1 - E.w * .5); M.y = cl(E.y + d[9], -E.h * .5, 1 - E.h * .5);
            fk[e] = std::exp(-M.fri * M.fri * 10 * dt);
            if (!E.on || !held) { S.bl = 0; if (S.tn < V.t) S.tn = V.t; continue; }
            const double T = 1 / std::max(.05, E.rate * std::exp2(d[4] * 4)), life = cl(E.life * std::exp2(d[5] * 4), .03, 12);
            if (V.t - S.tn > T) S.tn = V.t;
            for (int g = 0; g < 64; g++) {
                if (S.bl > 0 && V.t >= S.bt) {
                    S.bl--; S.bt += S.bs;
                    if (S.n < E.grn && room - made > 0 && (int)V.ps.size() < NPX) {
                        double a = (M.ang + (V.r() - .5) * M.wid) * TAU / 360;
                        const double fl = V.r(), sp = M.frc * M.frc * 1.6;
                        if (E.bip && fl < .5) a += PI;
                        Part q;
                        q.e = e; q.x = cl(M.x + V.r() * E.w, 0, 1); q.y = cl(M.y + V.r() * E.h, 0, 1);
                        q.vx = sp * std::cos(a); q.vy = sp * std::sin(a) * AR; q.life = life; q.po = M.pit;
                        V.ps.push_back(q); S.n++; made++;
                    }
                    continue;
                }
                if (V.t >= S.tn) { S.bl = E.bur; S.bt = S.tn; S.bs = E.spr * T / E.bur; S.tn += T; continue; }
                break;
            }
        }
        for (size_t i = V.ps.size(); i-- > 0;) {
            Part& q = V.ps[i]; const double f = fk[q.e];
            q.age += dt;
            if (q.age >= q.life) { V.em[q.e].n--; np_--; V.ps.erase(V.ps.begin() + (long)i); continue; }
            q.x += q.vx * dt; q.y += q.vy * dt; q.vx *= f; q.vy *= f;
            if (P.ex) { if (q.x < 0 || q.x >= 1) { q.x -= std::floor(q.x); q.wr = 1; } }
            else if (q.x < 0) { q.x = -q.x; q.vx = -q.vx; } else if (q.x > 1) { q.x = 2 - q.x; q.vx = -q.vx; }
            if (P.ey) { if (q.y < 0 || q.y >= 1) { q.y -= std::floor(q.y); q.wr = 1; } }
            else if (q.y < 0) { q.y = -q.y; q.vy = -q.vy; } else if (q.y > 1) { q.y = 2 - q.y; q.vy = -q.vy; }
            q.x = cl(q.x, 0, 1); q.y = cl(q.y, 0, 1);
        }
        V.t += dt;
        return made;
    }
    // every 64 frames of a note: the particles move, and each one's sound follows (envelope, level, filter, pan)
    void tick(Voice& v) {
        const double sr = sr_, dt = CK / sr, nyq = sr * .45;
        const Par& P = P_;
        if (v.kill) { if (v.kg <= 0) v.kz = 1; v.kg -= .2; if (v.kg < 0) v.kg = 0; }
        const bool held = v.held && !v.kill;
        np_ += step(v, P, dt, held, NPX - np_);
        if (np_ < 0) np_ = 0;
        for (Part& a : v.ps) {
            const Em& E = P.em[a.e]; const Motion& M = v.mo[a.e];
            if (!a.au) { a.au = 1; a.pn = (v.ar() - .5) * .7; a.xs = a.x; a.ys = a.y; a.fwS = E.fw; a.fqS = E.fq; }
            if (a.wr) { a.wr = 0; a.wj = 1; a.de = -a.en / CK; continue; }
            if (a.wj) { a.wj = 0; a.xs = a.x; a.ys = a.y; a.z1 = a.z2 = a.z3 = a.z4 = 0; a.g0.on = a.g1.on = 0; a.hc = 0; a.en = 0; }
            else if (E.gl > .002) { const double kg = 1 - std::exp(-dt / E.gl); a.xs += (a.x - a.xs) * kg; a.ys += (a.y - a.ys) * kg; }
            else { a.xs = a.x; a.ys = a.y; }
            const double fo = std::min(.25, a.life * .4), ag = a.age + dt;
            const double en = std::min(1.0, ag / .012) * cl((a.life - ag) / fo, 0, 1) * v.kg;
            a.de = (en - a.en) / CK;
            a.aT = v.vel * P.gain * E.gn;
            if (!a.am0) { a.amp = a.aT; a.am0 = 1; }
            a.da = (a.aT - a.amp) * .3 / CK;
            // Flt width and Q glide (about 8 ms; a wide jump moves the filter at most a quarter octave a tick, so the
            // coefficients that change every 64 frames never kick the filter)
            a.fwS += cl((E.fw - a.fwS) * .15, -.25, .25); a.fqS += (E.fq - a.fqS) * .15;
            a.inc = v.rate * std::exp2((E.pit + a.po) / 12);
            a.gl = std::max(64, (int)std::lround(sr * (.06 + .25 * E.blur)));
            a.jit = a.gl * a.inc;
            const double dir = a.vx < 0 ? -1 : 1;
            a.g0.dir = a.g0.on ? a.g0.dir : dir; a.g1.dir = a.g1.on ? a.g1.dir : dir;
            a.g0.inc = a.g0.dir * a.inc; a.g1.inc = a.g1.dir * a.inc;   // a sounding grain follows Pitch at once
            double pan;
            if (E.ym) { pan = a.ys * 2 - 1; a.nf = 1; }
            else {
                pan = a.pn; a.nf = 0;
                const double fc = 40 * std::pow(400.0, a.ys), wd = cl(a.fwS + M.fw, .1, 10), q = a.fqS;
                double f1 = fc * std::exp2(-wd * .5), f2 = fc * std::exp2(wd * .5);
                f1 = cl(f1, 16, nyq); f2 = cl(f2, 30, nyq);
                double w = TAU * f1 / sr, cs = std::cos(w), al = std::sin(w) / (2 * q), ia = 1 / (1 + al);
                a.h0 = (1 + cs) * .5 * ia; a.h1 = -(1 + cs) * ia; a.h2 = a.h0; a.ha1 = -2 * cs * ia; a.ha2 = (1 - al) * ia;
                w = TAU * f2 / sr; cs = std::cos(w); al = std::sin(w) / (2 * q); ia = 1 / (1 + al);
                a.l1 = (1 - cs) * ia; a.l0 = a.l1 * .5; a.l2 = a.l0; a.la1 = -2 * cs * ia; a.la2 = (1 - al) * ia;
            }
            const double x = (pan + 1) * PI / 4;
            a.pl = std::cos(x); a.pr = std::sin(x);
            for (double* z : {&a.z1, &a.z2, &a.z3, &a.z4}) if (std::fabs(*z) < 1e-30) *z = 0;
        }
    }
    // 4-point cubic (Hermite); pitched up (speed above 1) with up to 32 particles: the band-limited read of
    // dsp/al_sincread.h (task NB, 8 Dec: lane N's SQRD, the web's Hi-Fi rule), so high notes do not fold back
    double read(const std::vector<float>& c, double x, double speed) const {
        const long N = (long)c.size(), i = (long)x; const double f = x - (double)i;
        auto at = [&](long k) -> double { return k < 0 || k >= N ? 0.0 : (double)c[k]; };
        if (np_ <= 32 && std::fabs(speed) > 1.0001) return dsp::sincRead(sb_, at, x, speed);
        const double y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
        const double c1 = .5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2 * y2 - .5 * y3, c3 = .5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    void draw(Voice& v, float* L, float* R, int i0, int n) {
        const std::vector<float>& c = *v.buf;
        const double len = (double)c.size() - 1;
        for (Part& a : v.ps) {
            if (!a.au) continue;
            double amp = a.amp, e = a.en, z1 = a.z1, z2 = a.z2, z3 = a.z3, z4 = a.z4;
            int hc = a.hc;
            for (int j = 0; j < n; j++) {
                const double pm = pm_[i0 + j];
                if (hc <= 0) {
                    Grain& g = a.w ? a.g1 : a.g0; a.w ^= 1;
                    const int G = a.gl; const double dir = a.vx < 0 ? -1 : 1;
                    g.dir = dir; g.inc = dir * a.inc;
                    g.pos = a.xs * len + (a.jit > 0 ? (v.ar() - .5) * a.jit : 0) - g.inc * G * .5;
                    g.i = 0; g.n = G; g.on = 1; hc = G >> 1;
                }
                hc--;
                double x = 0;
                for (Grain* g : {&a.g0, &a.g1}) {
                    if (!g->on) continue;
                    if (g->pos >= 0 && g->pos < len) x += read(c, g->pos, g->inc * pm) * win_[(int)((long)g->i * SN / g->n)];
                    g->pos += g->inc * pm;
                    if (++g->i >= g->n) g->on = 0;
                }
                if (!a.nf) {
                    const double y = a.h0 * x + z1; z1 = a.h1 * x - a.ha1 * y + z2; z2 = a.h2 * x - a.ha2 * y;
                    x = a.l0 * y + z3; z3 = a.l1 * y - a.la1 * x + z4; z4 = a.l2 * y - a.la2 * x;
                }
                e += a.de;
                const double s = x * e * amp;
                amp += a.da;
                L[i0 + j] += (float)(s * a.pl); R[i0 + j] += (float)(s * a.pr);
            }
            a.amp = amp; a.en = e; a.hc = hc; a.z1 = z1; a.z2 = z2; a.z3 = z3; a.z4 = z4;
        }
    }

    Voice vo_[SLOTS];
    std::vector<int> order_;   // the sounding notes, oldest first
    Par P_;
    Mono mono_;
    std::string bufId_ = "@choir";
    bool user_ = false;
    int flags_[9] = {1, 0, 0, 0, 0, 0, 0, 0, 1};
    int sh_[2] = {0, 0}, tg_[2] = {0, 0};
    int np_ = 0;
    const dsp::SincBank& sb_ = dsp::sincBank();   // built with the instrument, off the audio thread
    long cnt_ = 0;
    float win_[SN + 1];
    float pm_[kSpan];
};

REGISTER_AL_INSTRUMENT("emit", Emit);

}  // namespace inst
}  // namespace al
