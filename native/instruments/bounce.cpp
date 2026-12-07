// Bounce (preset "bball"), native (task NI run 8): every note drops a ball, and every landing strikes wood, glass,
// metal, a string or a drum skin. Written in C++ after the app's worklet 'al-bbi' (index.html, 'AudioLab Bounce engine
// (v0.189)', bbiCore and BbiV):
//   the ball   free fall under Gravity, losing speed by Friction (heavier balls lose less), or in time with the song:
//              Rhythm sets the first gap and Bounce how the gaps change (by friction, steady, halving, two thirds, a
//              whole round in the note's length); Speed plays it faster or slower, Lifetime ends it, Vel > Height drops
//              softer notes from lower down, Wander lets it drift sideways (seeded), Voices how many bounce at once
//   the sound  a bank of decaying modes per ball (the material's mode ratios and levels; a string's 24 partials), each
//              a complex rotation; a landing adds energy to the modes, as loud as the impact (Dynamics) and as bright
//              (Hardness, Brightness follows the impact), with a short filtered noise contact (Click); Decay, Damping
//              (higher modes die faster), Tune and Fine, Key spread (pan by key, plus the drift)
//   held keys  Ball stops "at note end" stops the landings at the key's release (the ring goes on); Auto drops a new
//              ball every chosen length while a key is held
// Improvements on the web version (the user's N6: simpler and better, it need not match): Decay, Damping, Tune, Fine
// and Key spread glide on balls that already ring (the web fixed them at the drop); pitch bend and the mod wheel bend
// the ringing modes; a ball that needs a bank while all are busy fades the quietest out over 5 ms (the web cut it).
// Hardness, Brightness, Dynamics and Click shape each landing, so they act from the next landing; the ball's motion
// (Gravity, Mass, Friction, Speed, Lifetime, Vel > Height, Wander, Seed, Rhythm, Bounce) from the next note, as the app.
// Everything runs on the engine's frame count (landings on their exact frame, coefficients on a 16-frame grid), so the
// output does not depend on the block size.
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "instrument.h"
#include "../engine/core/device.h"   // NodeFloatState (task NB 1.22)

namespace al {
namespace inst {

namespace {
constexpr int NBK = 32, NM = 24, MAXL = 240, NBALL = 64, NGEN = 32, GRID = 16, SPARE = 4;
constexpr long NEVER = LONG_MAX;
constexpr double TAU = 6.283185307179586, PI = 3.141592653589793, PBG = 20, BIG = 1e30;

double cl(double v, double a, double b) { return std::max(a, std::min(b, v)); }
// the app's xorshift generator, in 32-bit unsigned arithmetic
struct Rng32 {
    uint32_t s;
    explicit Rng32(uint32_t v) : s(v ? v : 1) {}
    double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; }
};
double refl(double x, double lo, double hi) {
    const double w = hi - lo;
    if (!(w > 0)) return lo;
    double u = std::fmod(x - lo, 2 * w);
    if (u < 0) u += 2 * w;
    return lo + (u > w ? 2 * w - u : u);
}

// the materials: mode ratios against the note, levels, how much faster the higher modes die (dx), key tracking of the
// decay (kt); the string (3) has 24 slightly stretched partials, made in modes()
struct Mat { int n; double r[10], a[10], dx, kt; };
const Mat kMat[5] = {
    {5, {1, 3.984, 9.2, 15.75, 23.1}, {1, .42, .2, .1, .05}, 1.7, .3},
    {6, {1, 2.32, 4.25, 6.63, 9.38, 12.6}, {1, .62, .42, .3, .2, .12}, .55, .2},
    {6, {1, 2.756, 5.404, 8.933, 13.34, 18.64}, {1, .75, .52, .36, .24, .15}, .4, .2},
    {0, {}, {}, 0, .4},
    {10, {1, 1.594, 2.136, 2.296, 2.653, 2.918, 3.156, 3.501, 3.6, 3.652}, {1, .75, .6, .5, .42, .36, .3, .26, .22, .2}, 1.2, .3}};
// levels: one hard hit on middle C peaks at about -14 dBFS for every material
const double kMG[5] = {1.19, .785, .56, .417, .407};

// a rhythm's length in beats (the app's SDIV)
double sdiv(const std::string& k) {
    static const std::pair<const char*, double> T[] = {{"1/32", .125}, {"1/16", .25}, {"1/16 dotted", .375}, {"1/8 triplet", 1.0 / 3},
        {"1/8", .5}, {"1/8 dotted", .75}, {"1/4 triplet", 2.0 / 3}, {"1/4", 1}, {"1/4 dotted", 1.5}, {"1/2", 2}, {"1 bar", 4}, {"2 bars", 8}, {"4 bars", 16}};
    for (auto& e : T) if (k == e.first) return e.second;
    return 0;
}

// the ball's path (the app's ball()): landing times tk (seconds at speed 1) and the speed at each landing vk
struct Path { double h0, g, e, sp, mass, end; int n; double tk[MAXL], vk[MAXL]; };
enum BMode { BM_FREE, BM_STEADY, BM_HALF, BM_THIRD, BM_ROUND };
struct Motion { double grav, mass, fric, speed, life, vh, rdir, sy, bpm; int bm, seed; };
void makePath(const Motion& P, double vel, Path& B) {
    const double g = PBG * cl(P.grav, .05, 8), mass = cl(P.mass, .25, 4), e = cl(1 - P.fric / 100 / std::sqrt(mass), .04, .975),
                 sp = cl(P.speed, .1, 8), life = cl(P.life, .2, 60), h0 = cl(1 - P.vh / 100 * (1 - vel), .06, 1), spb = 60 / P.bpm;
    double gb = g, eb = e, t, v;
    bool rest = false;
    if (P.sy > 0) {
        eb = P.bm == BM_STEADY ? 1 : P.bm == BM_HALF ? .5 : P.bm == BM_THIRD ? 2.0 / 3 : e;
        const double Ts = P.sy * spb * sp, d0 = P.bm == BM_ROUND && eb < .999 ? Ts * (1 - eb) : Ts;
        gb = 8 * h0 / (d0 * d0); t = 0; v = gb * d0 / 2 / eb;
    } else { const double v0 = std::sqrt(2 * g * h0); t = v0 / g; v = v0; }
    B.n = 0;
    for (int k = 0; k < MAXL; k++) {
        if (t > life) break;
        B.tk[B.n] = t; B.vk[B.n] = v; B.n++;
        v *= eb;
        const double dt = 2 * v / gb;
        if (dt < .03) { rest = true; break; }
        t += dt;
    }
    B.h0 = h0; B.g = gb; B.e = eb; B.sp = sp; B.mass = mass;
    B.end = rest && B.n ? std::min(life, B.tk[B.n - 1] + .25) : life;
}
// sideways speed (keys per second at speed 1): the same for the same key and velocity, as the app's picture
double wander(const Motion& P, int p, double vel) {
    if (!(P.rdir > 0)) return 0;
    Rng32 r((uint32_t)((int64_t)P.seed * 7919 + 17 + p * 131 + (int64_t)std::llround(vel * 127) * 7));
    r();
    return (r() * 2 - 1) * P.rdir / 100 * 16 / cl(P.mass, .25, 4);
}

struct Bank {
    bool on = false, str = false;
    int n = 0, mat = 0, pitch = 60, fd = 0, fdn = 1, nz = 0, nzl = 1, ball = -1;
    long seq = -1;
    double re[NM], im[NM], ca[NM], sa[NM], rad[NM], rat[NM], a[NM], dk[NM];
    double f = 261.6, gl = 1, gr = 1, tl = 1, tr = 1, wand = 0, nzk = 0, nzy = 0, nzg = 0;
    double apDec = -1, apDmp = -1, apTune = -1e9, apPm = -1;
    uint32_t ns = 1;
    bool fresh = true;
};
struct Ball {
    bool used = false, hold = false, held = false;
    long seq = 0, nf = NEVER;
    int k = 0, p = 60, bank = -1;
    double w = 0, eT = 0, ne = BIG, v = 0, vx = 0;
    Path B;
};
struct Gen { bool used = false, held = false; double t = 0, iv = 1, e = BIG, v = 0; long nf = NEVER; int p = 60; };
}  // namespace

class Bounce : public Instrument {
public:
    Bounce() : balls_(NBALL), bk_(NBK), gens_(NGEN) {}
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"hard", "Hardness", "%", 0, 100, 55}, {"bfol", "Brightness", "%", 0, 100, 60}, {"dyn", "Dynamics", "%", 0, 100, 50},
            {"dec", "Decay", "s", .05, 12, 1.2}, {"dmp", "Damping", "%", 0, 100, 50}, {"clk", "Click", "%", 0, 100, 15},
            {"tune", "Tune", "st", -24, 24, 0}, {"fine", "Fine", "ct", -50, 50, 0}, {"spr", "Key spread", "%", 0, 100, 30},
            {"grav", "Gravity", "", .2, 4, 1}, {"mass", "Mass", "", .5, 3, 1}, {"fric", "Friction", "%", 0, 90, 20},
            {"speed", "Speed", "", .25, 4, 1}, {"life", "Lifetime", "s", .5, 30, 8}, {"vh", "Vel > Height", "%", 0, 100, 50},
            {"voices", "Voices", "n", 1, 16, 8}, {"rdir", "Wander", "%", 0, 100, 0},
            {"seed", "Seed", "n", 1, 99, 1, false},   // only with Wander
            {"og", "Output", "dB", -24, 24, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        if (key == "mat") { const char* M = "wgmsd"; mat_ = 0; for (int i = 0; i < 5; i++) if (v.size() == 1 && v[0] == M[i]) mat_ = i; }
        else if (key == "sync") sy_ = v == "off" ? 0 : sdiv(v);
        else if (key == "bmode") bm_ = v == "steady" ? BM_STEADY : v == "half" ? BM_HALF : v == "third" ? BM_THIRD : v == "round" ? BM_ROUND : BM_FREE;
        else if (key == "hold") hold_ = v == "n";
        else if (key == "ivl") { const double d = sdiv(v); ivl_ = d > 0 ? d : 1; }
    }

protected:
    void setExtra(const std::string& key, double v) override {
        if (key == "auto") auto_ = v != 0;
        else if (key == "hold") hold_ = v != 0;
    }
    void reset() override {
        fr_ = 0; seq_ = 0; hits_ = 0; lastTick_ = -1;
        for (Ball& b : balls_) b.used = false;
        for (Gen& g : gens_) g.used = false;
        for (Bank& k : bk_) clearBank(k);
        pitchModReset();
        settle();
    }
    // the knobs read on the audio thread, kept as numbers (no map look-ups there)
    void changed(const std::string& key) override { (void)key; cache(); }
    void cache() {
        decT_ = p("dec"); dmpT_ = p("dmp") / 50; tuneT_ = std::lround(p("tune")) + p("fine") / 100; sprT_ = p("spr") / 100;
        gT_ = .32 * std::pow(10.0, p("og") / 20); dyn_ = p("dyn") / 100; hard_ = p("hard") / 100; bfol_ = p("bfol") / 100; clk_ = p("clk") / 100;
        voices_ = (int)std::lround(cl(p("voices"), 1, 16));
    }
    void settle() override {
        cache();
        decS_ = decT_; dmpS_ = dmpT_; tuneS_ = tuneT_; sprS_ = sprT_; g_ = gT_;
    }
    void onNoteOn(int pitch, double vel) override { onNoteOnLen(pitch, vel, -1); }
    void onNoteOnLen(int pitch, double vel, long len) override {
        const double w = fr_ / sr_, e = len >= 0 ? (fr_ + len) / sr_ : BIG, v = cl(vel, 0, 1.5);
        drop(w, pitch, v, e, true);
        if (auto_ && ivl_ > 0) {
            const double iv = ivl_ * 60 / bpm_, t = w + iv;
            if (t < e - 1e-6 * iv) {
                Gen* g = nullptr;
                for (Gen& q : gens_) if (!q.used) { g = &q; break; }
                if (g) { g->used = true; g->held = true; g->t = t; g->iv = iv; g->e = e; g->v = v; g->p = pitch; g->nf = std::llround(t * sr_); }
            }
        }
    }
    void onNoteOff(int pitch) override {
        const double now = fr_ / sr_;
        for (Gen& g : gens_) if (g.used && g.held && g.p == pitch) { g.held = false; g.e = std::min(g.e, now); }
        for (Ball& b : balls_)
            if (b.used && b.held && b.p == pitch) { b.held = false; if (b.hold) { b.ne = std::min(b.ne, now); next(b); } }
    }
    void onAllOff() override {
        for (Gen& g : gens_) g.used = false;
        for (Ball& b : balls_) { b.used = false; }
        for (Bank& k : bk_) if (k.on) choke(k, .005);
    }

    void renderSpan(float* L, float* R, int n) override {
        NodeFloatState fz_;   // task NB 1.22 (API's 'NB needs'): flush-to-zero for the call, no denormal tail on x86
        std::fill(L, L + n, 0.f); std::fill(R, R + n, 0.f);
        int i = 0;
        while (i < n) {
            const long fr = fr_ + i;
            events(fr);
            if (fr % GRID == 0 && fr != lastTick_) { tick(fr); lastTick_ = fr; }
            long nx = (fr / GRID + 1) * GRID;
            for (const Gen& g : gens_) if (g.used && g.nf > fr && g.nf < nx) nx = g.nf;
            for (const Ball& b : balls_) if (b.used && b.nf > fr && b.nf < nx) nx = b.nf;
            const int end = (int)std::min<long>(n, i + (nx - fr));
            renderBanks(L + i, R + i, end - i);
            i = end;
        }
        fr_ += n;
    }

private:
    Motion motion() const {
        Motion m;
        m.grav = p("grav"); m.mass = p("mass"); m.fric = p("fric"); m.speed = p("speed"); m.life = p("life"); m.vh = p("vh");
        m.rdir = p("rdir"); m.sy = sy_; m.bpm = bpm_; m.bm = bm_; m.seed = (int)std::lround(p("seed"));
        return m;
    }
    static void clearBank(Bank& k) {
        k.on = false; k.n = 0; k.fd = 0; k.nz = 0; k.nzy = 0; k.ball = -1; k.seq = -1; k.fresh = true;
        for (int m = 0; m < NM; m++) { k.re[m] = 0; k.im[m] = 0; }
    }
    bool pending(const Bank& k) const {
        if (k.ball < 0) return false;
        const Ball& b = balls_[k.ball];
        return b.used && b.seq == k.seq && b.nf != NEVER;
    }
    void choke(Bank& k, double t) {
        if (k.fd > 0) return;
        k.fdn = std::max(1, (int)std::lround(t * sr_)); k.fd = k.fdn; k.ball = -1; k.seq = -1;
    }
    double energy(const Bank& k) const { double e = 0; for (int m = 0; m < k.n; m++) e += std::fabs(k.re[m]) + std::fabs(k.im[m]); return e; }
    // a bank for a new ball: a free one; when fewer than SPARE stay free, the quietest ringing one fades out over 5 ms
    // (it is free again 5 ms later); only with none free at all the quietest is taken at once (the web's way)
    int takeBank() {
        int fr = -1, nFree = 0;
        for (int i = 0; i < NBK; i++) { const Bank& q = bk_[i]; if (!q.on && !q.fd && !pending(q)) { nFree++; if (fr < 0) fr = i; } }
        if (nFree <= SPARE) {
            int qi = -1; double best = BIG;
            for (int i = 0; i < NBK; i++) { const Bank& q = bk_[i]; if (q.on && q.fd == 0 && !pending(q)) { const double e = energy(q); if (e < best) { best = e; qi = i; } } }
            if (qi >= 0) choke(bk_[qi], .005);
        }
        if (fr < 0) {
            double best = BIG;
            for (int i = 0; i < NBK; i++) { const Bank& q = bk_[i]; double e = energy(q) + (pending(q) ? 1e3 : 0); if (e < best) { best = e; fr = i; } }
        }
        clearBank(bk_[fr]);
        return fr;
    }
    // the modes of a bank for its note (frequency ratios, levels, how each one's decay follows Damping)
    void modes(Bank& k) {
        const double f = 440 * std::exp2((k.pitch + tuneS_ - 69) / 12.0);
        k.n = 0; k.str = k.mat == 3;
        const double mg = kMG[k.mat];
        if (k.str) {
            const double nm = std::sin(PI * .13);
            for (int q = 1; q <= 24 && k.n < NM; q++) {
                const double r = q * std::sqrt(1 + .00012 * q * q);
                if (f * r >= .45 * sr_) break;
                k.rat[k.n] = r; k.a[k.n] = std::fabs(std::sin(q * PI * .13)) / q / nm * mg; k.dk[k.n] = .18 * (q - 1); k.n++;
            }
        } else {
            const Mat& M = kMat[k.mat];
            for (int q = 0; q < M.n && k.n < NM; q++) {
                if (f * M.r[q] >= .45 * sr_) break;
                k.rat[k.n] = M.r[q]; k.a[k.n] = M.a[q] * mg; k.dk[k.n] = std::log(M.r[q]) * M.dx; k.n++;
            }
        }
        k.apDec = -1;
        coef(k);
    }
    // rotation coefficients from the gliding Decay, Damping, Tune and the pitch bend
    void coef(Bank& k) {
        const double f = 440 * std::exp2((k.pitch + tuneS_ - 69) / 12.0), kt = k.str ? .4 : kMat[k.mat].kt;
        const bool rOnly = k.apDec == decS_ && k.apDmp == dmpS_ && k.apTune == tuneS_;
        k.f = f;
        const double T = decS_ * std::pow(262 / f, kt), fp = f * pm_;
        for (int m = 0; m < k.n; m++) {
            double r;
            if (rOnly) r = k.rad[m];
            else {
                const double t6 = T / (k.str ? 1 + k.dk[m] * dmpS_ : std::exp(k.dk[m] * dmpS_));
                r = k.rad[m] = std::exp(-6.907755 / (std::max(.005, t6) * sr_));
            }
            const double w = std::min(TAU * fp * k.rat[m] / sr_, .95 * PI);
            k.ca[m] = r * std::cos(w); k.sa[m] = r * std::sin(w);
        }
        k.apDec = decS_; k.apDmp = dmpS_; k.apTune = tuneS_; k.apPm = pm_;
    }
    void panTarget(Bank& k) {
        const double pn = cl(sprS_ * (k.pitch - 60) / 24 + k.wand, -1, 1), an = (pn + 1) * PI / 4;
        k.tl = std::cos(an) * 1.4142135623730951; k.tr = std::sin(an) * 1.4142135623730951;
    }
    // the next landing that is still allowed: before the ball ends (Lifetime, or taken by a newer ball) and, with
    // "at note end", before the key's release
    void next(Ball& b) {
        while (b.k < b.B.n) {
            const double t = b.w + b.B.tk[b.k] / b.B.sp;
            if (t >= b.eT - 1e-9 || t >= b.ne - 1e-9) break;
            b.nf = std::llround(t * sr_);
            return;
        }
        b.k = b.B.n; b.nf = NEVER;
    }
    void drop(double w, int p, double v, double e, bool held) {
        const Motion P = motion();
        // Voices: the oldest balls still alive stop landing (they ring on)
        for (;;) {
            int alive = 0, oi = -1; long os = LONG_MAX;
            for (int i = 0; i < NBALL; i++) { const Ball& q = balls_[i]; if (q.used && q.eT > w + 1e-9) { alive++; if (q.seq < os) { os = q.seq; oi = i; } } }
            if (alive < voices_ || oi < 0) break;
            Ball& o = balls_[oi]; o.eT = w;
            if (o.nf != NEVER && o.nf >= std::llround(w * sr_)) o.nf = NEVER;
        }
        int bi = -1;
        for (int i = 0; i < NBALL; i++) if (!balls_[i].used) { bi = i; break; }
        if (bi < 0) {   // the pool is full: the oldest ball goes
            long os = LONG_MAX;
            for (int i = 0; i < NBALL; i++) if (balls_[i].seq < os) { os = balls_[i].seq; bi = i; }
        }
        Ball& b = balls_[bi];
        makePath(P, v, b.B);
        const int ki = takeBank();
        Bank& k = bk_[ki];
        k.mat = mat_; k.pitch = p; k.ball = bi; k.seq = ++seq_;
        modes(k);
        b.used = true; b.seq = k.seq; b.w = w; b.k = 0; b.eT = w + b.B.end / b.B.sp; b.hold = hold_; b.held = held;
        b.ne = hold_ ? e : BIG; b.p = p; b.v = v; b.vx = wander(P, p, v); b.bank = ki; b.nf = NEVER;
        next(b);
        const long tol = std::lround(.03 * sr_), now = (long)std::llround(w * sr_);
        while (b.nf != NEVER && b.nf < now - tol) { b.k++; next(b); }   // a drop from Auto that is late: past landings skipped
    }
    // a landing: loudness from the impact's speed (Dynamics), brightness from it too (Hardness, Brightness), the contact
    void strike(Ball& b) {
        if (b.bank < 0) return;
        Bank& k = bk_[b.bank];
        if (k.seq != b.seq) return;
        const double imp = b.B.vk[b.k] / b.B.vk[0], amp = b.v * std::pow(imp, 2 * dyn_),
                     hx = hard_ * std::pow(imp, 1.5 * bfol_), sc = std::exp2(-(.5 + 8.5 * hx));
        for (int m = 0; m < k.n; m++) { const double x = k.rat[m] * sc, x2 = x * x; k.re[m] += amp * k.a[m] / std::sqrt(1 + x2 * x2); }
        const double clk = clk_;
        if (clk > 0) {
            hits_++;
            k.ns = ((uint32_t)hits_ * 2654435761u) ^ 0x9e3779b9u; if (!k.ns) k.ns = 1;
            k.nzl = std::max(8, (int)std::lround((.0015 + .004 * (1 - hx)) * sr_)); k.nz = k.nzl; k.nzg = clk * amp * .55;
            k.nzk = 1 - std::exp(-TAU * std::min(.45 * sr_, 1500 * std::exp2(3.5 * hx)) / sr_);
        }
        const double x = refl(b.p + b.vx * b.B.tk[b.k], b.p - 12, b.p + 12);
        k.wand = (x - b.p) / 12;
        panTarget(k);
        if (k.fresh) { k.gl = k.tl; k.gr = k.tr; k.fresh = false; }
        k.on = true;
    }
    void events(long fr) {
        for (Gen& g : gens_) {
            if (!g.used) continue;
            while (g.nf <= fr) {
                if (g.t < g.e - 1e-6 * g.iv) {
                    drop(g.t, g.p, g.v, g.e, g.held);
                    g.t += g.iv; g.nf = std::llround(g.t * sr_);
                } else { g.used = false; break; }
            }
        }
        for (Ball& b : balls_) {
            if (!b.used) continue;
            while (b.nf <= fr) { strike(b); b.k++; next(b); }
        }
    }
    // every 16 frames: the gliding knobs (6 ms), coefficients when they or the bend moved, pans, banks that went quiet
    void tick(long fr) {
        const double a = 1 - std::exp(-GRID / (.006 * sr_));
        auto glide = [&](double& x, double t, double eps) { x += (t - x) * a; if (std::fabs(t - x) < eps) x = t; };
        glide(decS_, decT_, 1e-6); glide(dmpS_, dmpT_, 1e-6); glide(tuneS_, tuneT_, 1e-6); const double spr0 = sprS_; glide(sprS_, sprT_, 1e-6); const bool sprMoved = sprS_ != spr0;
        const double now = fr / sr_;
        for (Bank& k : bk_) {
            if (k.fd < 0) { clearBank(k); continue; }
            if (!k.on && !pending(k)) continue;
            if (k.n && (k.apDec != decS_ || k.apDmp != dmpS_ || k.apTune != tuneS_ || k.apPm != pm_)) coef(k);
            if (k.on) {
                if (sprMoved) panTarget(k);
                double mx = 0;
                for (int m = 0; m < k.n; m++) mx = std::max(mx, std::fabs(k.re[m]) + std::fabs(k.im[m]));
                if (mx * std::max(g_, gT_) < 1e-6 && k.nz <= 0 && !pending(k)) clearBank(k);   // under -120 dBFS: done
            }
        }
        for (Ball& b : balls_) if (b.used && b.nf == NEVER && b.eT <= now) b.used = false;
    }
    void renderBanks(float* L, float* R, int n) {
        if (n <= 0) return;
        const double kp = 1 - std::exp(-1 / (.02 * sr_)), kg = 1 - std::exp(-1 / (.005 * sr_)), tg = gT_;
        double g = g_;
        for (int j = 0; j < n; j++) { pm_ = pitchMod(sr_); g += (tg - g) * kg; gb_[j] = g; }
        g_ = g;
        for (Bank& k : bk_) {
            if (!k.on) continue;
            double* buf = buf_;
            std::fill(buf, buf + n, 0.0);
            int m = 0;
            for (; m + 1 < k.n; m += 2) {   // two modes at once: two independent chains
                double r0 = k.re[m], i0 = k.im[m], r1 = k.re[m + 1], i1 = k.im[m + 1];
                const double c0 = k.ca[m], s0 = k.sa[m], c1 = k.ca[m + 1], s1 = k.sa[m + 1];
                for (int j = 0; j < n; j++) {
                    const double x0 = r0 * c0 - i0 * s0, x1 = r1 * c1 - i1 * s1;
                    i0 = r0 * s0 + i0 * c0; i1 = r1 * s1 + i1 * c1; r0 = x0; r1 = x1;
                    buf[j] += i0 + i1;
                }
                k.re[m] = r0; k.im[m] = i0; k.re[m + 1] = r1; k.im[m + 1] = i1;
            }
            for (; m < k.n; m++) {
                double re = k.re[m], im = k.im[m];
                const double ca = k.ca[m], sa = k.sa[m];
                for (int j = 0; j < n; j++) { const double x = re * ca - im * sa; im = re * sa + im * ca; re = x; buf[j] += im; }
                k.re[m] = re; k.im[m] = im;
            }
            if (k.nz > 0) {
                double y = k.nzy; uint32_t s = k.ns;
                for (int j = 0; j < n && k.nz > 0; j++) {
                    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
                    y += ((s / 2147483648.0 - 1) - y) * k.nzk; buf[j] += y * k.nzg * ((double)k.nz / k.nzl); k.nz--;
                }
                k.nzy = y; k.ns = s;
            }
            double gl = k.gl, gr = k.gr;
            const double tl = k.tl, tr = k.tr;
            for (int j = 0; j < n; j++) {
                double x = buf[j] * gb_[j];
                if (k.fd > 0) { x *= (double)k.fd / k.fdn; if (--k.fd <= 0) k.fd = -1; }
                else if (k.fd < 0) x = 0;
                gl += (tl - gl) * kp; gr += (tr - gr) * kp;
                L[j] += (float)(x * gl); R[j] += (float)(x * gr);
            }
            k.gl = gl; k.gr = gr;
        }
    }

    std::vector<Ball> balls_;
    std::vector<Bank> bk_;
    std::vector<Gen> gens_;
    long fr_ = 0, seq_ = 0, lastTick_ = -1;
    uint32_t hits_ = 0;
    int mat_ = 0, bm_ = BM_FREE;
    double sy_ = 0, ivl_ = 1;
    bool hold_ = false, auto_ = false;
    double decT_ = 1.2, dmpT_ = 1, tuneT_ = 0, sprT_ = .3, gT_ = .32, dyn_ = .5, hard_ = .55, bfol_ = .6, clk_ = .15;
    int voices_ = 8;
    double decS_ = 1.2, dmpS_ = 1, tuneS_ = 0, sprS_ = .3, pm_ = 1, g_ = .32;
    double buf_[GRID], gb_[GRID];
};

REGISTER_AL_INSTRUMENT("bball", Bounce);

}  // namespace inst
}  // namespace al
