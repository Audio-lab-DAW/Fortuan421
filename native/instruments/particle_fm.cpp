// Vector FM (preset "vfm") and Orbit (preset "orb"), native (task NI run 7): the app's two FM synthesizers on a field of
// particles. Written in C++ after the app's worklets 'al-vfm' and 'al-orb' (index.html, 'Vector FM (v0.176)', vfCore,
// vfmCore, orbPhys, orbCore); both share one sound engine and differ only in how the particles move:
//   Vector FM  up to 16 particles in a box (X and Y range), pulled by each other's mass (Gravity), as magnets (Magnet),
//              to the middle (Center), slowed by Drag; or carried by a slowly changing stream (Flow, Detail, Drift)
//   Orbit      balls orbit a star in the middle under real gravity (Centre mass x Gravity, velocity Verlet steps). Task ORX
//              (12 Dec 2026, after the app's orbPhys v2): no wall at the rim, a wide ellipse leaves the chart and comes back;
//              Orbit shape is the eccentricity; Precession turns every ellipse (Newton's revolving orbits); Drag is an
//              atmosphere, thick near the star, and a ball that burns up comes back as a new one; balls pull each other
//              with Ball pull. Dust (random hits, more for a fast ball), close passes and Transit (crossing the 0 degree
//              line) are hits: a Click of noise (Grain: its length) and, with Ping, the ball's own tone for a moment;
//              Steady is the level of the tone between hits. Balls the user dropped or threw (I.balls), set masses (I.bm)
//              and the direction (Clockwise) are read from the project
// The field steps every 64 frames and starts again from its Seed when a note begins while nothing sounds; all notes
// share it. Every particle is an FM operator: with Operators at 1 (or One per key) it is a pair, a modulator that bends
// a carrier; with 2 to 4 the particles are joined into chains by the Algorithm (Stack, Fan in, Fan out). Five values of
// a particle (left-right, up-down, distance from the middle, speed, mass) drive what the five Vector menus choose:
// ratio, index, pan, gain, detune, cutoff or pitch (Pitch steps snap it to semitones or a scale). Waves come from tables
// (sine, triangle, saw, square, three versions with fewer overtones for higher notes); a carrier has its own state
// variable filter (low, band, high pass, notch; one that comes in on a held note fades in) and pan.
// Envelope: Attack, Decay, Sustain, then Release (exponential, ends under -80 dB); Env > Index makes the index follow it.
// Up to 24 notes (16 with One per key); one more takes the oldest after a 4-tick fade.
//
// Every knob glides on sounding notes (H20: a 6 ms one-pole at the field's tick, the levels, pans and indexes then
// ramp across each tick). Pitch bend and the mod wheel as the other built-in instruments (instrument.h); velocity
// scales the level; Keys change pitch off plays every key at C3; the track's output trim og (dB).
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include "../dsp/al_dsp.h"
#include "instrument.h"
#include "../engine/core/flock.h"

namespace al {
namespace inst {

namespace {
constexpr int NS = 16, CK = 64, NV = 24, TS = 2048, MAXOP = 32;
constexpr double TAU = 6.283185307179586, PI = 3.141592653589793, EP = .0036;   // EP: Vector FM's softening
constexpr int NW = 5;   // waves: sine, triangle, saw, square, Grit (task ORX)

double hsh(uint32_t s) {
    s = (s + 1) * 2654435761u; s ^= s >> 15; s *= 2246822519u; s ^= s >> 13; return s / 4294967296.0;
}
// the wave tables: sine, triangle, saw, square, Grit (every overtone at a fixed random strength and phase); 48, 16 and 5
// overtones (the app's TB)
struct Tables {
    float t[NW][3][TS + 2];
    Tables() {
        const int H[3] = {48, 16, 5};
        for (int w = 0; w < NW; w++)
            for (int q = 0; q < 3; q++) {
                float* x = t[w][q];
                std::vector<double> acc(TS + 1, 0.0);
                if (w == 0) for (int i = 0; i <= TS; i++) acc[i] = std::sin(TAU * i / TS);
                else {
                    for (int h = 1; h <= H[q]; h++) {
                        if (w != 2 && w != 4 && !(h & 1)) continue;
                        const double sg = PI * h / (H[q] + 1);
                        const double a = (w == 4 ? (.3 + .7 * hsh((uint32_t)(h * 7 + 1))) / std::pow((double)h, .6) : w == 1 ? (((h >> 1) & 1) ? -1.0 : 1.0) / (h * h) : 1.0 / h) * std::sin(sg) / sg;
                        const double po = w == 4 ? TAU * hsh((uint32_t)(h * 13 + 5)) : 0;
                        for (int i = 0; i <= TS; i++) acc[i] += a * std::sin(TAU * h * i / TS + po);
                    }
                    double mx = 0;
                    for (int i = 0; i <= TS; i++) mx = std::max(mx, std::fabs(acc[i]));
                    for (int i = 0; i <= TS; i++) acc[i] /= mx;
                }
                for (int i = 0; i <= TS; i++) x[i] = (float)acc[i];
                x[TS + 1] = x[1];
            }
    }
};
const Tables& tables() { static const Tables T; return T; }

// the app's generators, in 32-bit unsigned arithmetic
struct Rng {
    uint32_t s = 1;
    void seed(uint32_t v) { s = v ? v : 1; }
    double operator()() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s / 4294967296.0; }
};
// the scales of Pitch steps (the app's PBSC)
struct Scale { const char* name; int n; int st[12]; };
const Scale kScales[] = {
    {"semi", 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}}, {"major", 7, {0, 2, 4, 5, 7, 9, 11}}, {"minor", 7, {0, 2, 3, 5, 7, 8, 10}},
    {"dorian", 7, {0, 2, 3, 5, 7, 9, 10}}, {"phrygian", 7, {0, 1, 3, 5, 7, 8, 10}}, {"lydian", 7, {0, 2, 4, 6, 7, 9, 11}},
    {"mixolydian", 7, {0, 2, 4, 5, 7, 9, 10}}, {"harmonic minor", 7, {0, 2, 3, 5, 7, 8, 11}}, {"major pentatonic", 5, {0, 2, 4, 7, 9}},
    {"minor pentatonic", 5, {0, 3, 5, 7, 10}}, {"blues", 6, {0, 3, 5, 6, 7, 10}}, {"whole tone", 6, {0, 2, 4, 6, 8, 10}}};

// the settings one tick works with (the app's vfmPar / orbPar)
struct Par {
    double gain, gg, sc, spd, att, dec, sus, rel, cpit, cfin, rat, idx, xm, ei, cut, q, pan, am[5];
    double mass, rm, grav, mag, cen, drag, flow, det, dri, kick, x0, x1, y0, y1;
    double pre, dust, dsz, clk, png, std_, trn, fb;   // task ORX
    int seed, n, pn, ops, alg, rn, cw, mw, ft, tg[5], mot, rv;
    const Scale* snap;
    // Orbit: balls the user placed (0 none, 1 removed, 2 placed with len values) and set masses
    const int* blK; const double (*blV)[5]; const int* blN; const double* bm; bool hasBl, hasBm;
};

// ---- the particle field ----
struct Field {
    double t = 0, x[NS], y[NS], vx[NS], vy[NS], ax[NS], ay[NS], m[NS], u[NS], q[NS], ph[3];
    uint8_t on[NS], sk[NS], io[NS], nc[NS];
    int16_t ref[NS];
    float imp[NS];   // task ORX: the hit of this step (0 none), io its frame in the tick
    double py[NS];
    Rng r, rd;
    void init(uint32_t seed) {
        Rng r2; r2.seed(seed ^ 0x3c6ef372u);
        t = 0;
        for (int s = 0; s < NS; s++) { x[s] = y[s] = vx[s] = vy[s] = ax[s] = ay[s] = m[s] = u[s] = q[s] = py[s] = 0; on[s] = sk[s] = io[s] = nc[s] = 0; ref[s] = 0; imp[s] = 0; }
        r.seed(seed); rd.seed(seed ^ 0x51ed270bu);
        for (int k = 0; k < 3; k++) ph[k] = r2() * TAU;
    }
};

// Vector FM's motion (vfCore)
struct VecPhys {
    static void spawn(Field& F, const Par& P, int s) {
        const double x = P.x0 + (P.x1 - P.x0) * F.r(), y = P.y0 + (P.y1 - P.y0) * F.r(), a = F.r() * TAU, k = P.kick, d = std::sqrt(x * x + y * y) + 1e-6;
        F.x[s] = x; F.y[s] = y; F.vx[s] = k * (-y / d * .7 + std::cos(a) * .5); F.vy[s] = k * (x / d * .7 + std::sin(a) * .5);
        F.u[s] = F.r(); F.q[s] = (s & 1) ? -1 : 1; F.on[s] = 1;
    }
    static void step(Field& F, const Par& P, double dt) {
        const double cx = (P.x0 + P.x1) * .5, cy = (P.y0 + P.y1) * .5;
        for (int s = 0; s < NS; s++) {
            const bool want = P.pn ? F.ref[s] > 0 : s < P.n;
            if (want && !F.on[s]) spawn(F, P, s); else if (!want) F.on[s] = 0;
            if (F.on[s]) F.m[s] = std::max(.05, P.mass * (1 + P.rm * (F.u[s] * 2 - 1) * .9));
        }
        dt *= P.spd;
        if (!(dt > 0)) return;
        if (P.mot == 2) flock::steer(NS, F.on, F.x, F.y, F.vx, F.vy, F.t, P.x0, P.x1, P.y0, P.y1, (uint32_t)P.seed, flock::steerOf(P.grav, P.mag, P.det, P.dri, P.flow, P.cen), F.ax, F.ay);   // Flock (25 Dec 2026)
        else for (int s = 0; s < NS; s++) {
            if (!F.on[s]) continue;
            const double x = F.x[s], y = F.y[s], m = F.m[s];
            double fx = 0, fy = 0;
            if (P.mot) {
                const double f = 1 + P.det * 7, tt = F.t * P.dri * 2;
                const double a = PI * (std::sin(x * f + F.ph[0] + tt) + std::sin(y * f * 1.31 + F.ph[1] - tt * .8) + std::sin((x - y) * f * .77 + F.ph[2] + tt * .5));
                fx = P.flow * 4 * std::cos(a) / m; fy = P.flow * 4 * std::sin(a) / m;
            } else {
                for (int j = 0; j < NS; j++) {
                    if (j == s || !F.on[j]) continue;
                    const double dx = F.x[j] - x, dy = F.y[j] - y, d2 = dx * dx + dy * dy + .01, iv = 1 / (d2 * std::sqrt(d2)), k = P.grav * 1.2 * F.m[j] - P.mag * 1.2 * F.q[s] * F.q[j] / m;
                    fx += k * dx * iv; fy += k * dy * iv;
                }
                fx -= P.cen * 6 * (x - cx); fy -= P.cen * 6 * (y - cy);
            }
            F.ax[s] = fx; F.ay[s] = fy;
        }
        const double dk = std::exp(-P.drag * 3 * dt);
        for (int s = 0; s < NS; s++) {
            if (!F.on[s]) continue;
            double vx = (F.vx[s] + F.ax[s] * dt) * dk, vy = (F.vy[s] + F.ay[s] * dt) * dk;
            const double v2 = vx * vx + vy * vy;
            if (v2 > 36) { const double c = 6 / std::sqrt(v2); vx *= c; vy *= c; }
            double x = F.x[s] + vx * dt, y = F.y[s] + vy * dt;
            if (x < P.x0) { x = 2 * P.x0 - x; vx = vx < 0 ? -vx : vx; } else if (x > P.x1) { x = 2 * P.x1 - x; vx = vx > 0 ? -vx : vx; }
            if (y < P.y0) { y = 2 * P.y0 - y; vy = vy < 0 ? -vy : vy; } else if (y > P.y1) { y = 2 * P.y1 - y; vy = vy > 0 ? -vy : vy; }
            F.x[s] = x < P.x0 ? P.x0 : x > P.x1 ? P.x1 : x; F.y[s] = y < P.y0 ? P.y0 : y > P.y1 ? P.y1 : y; F.vx[s] = vx; F.vy[s] = vy;
        }
        F.t += dt;
    }
    static void attr(const Field& F, const Par& P, int s, double* o) {
        const double x = F.x[s] * P.sc, y = F.y[s] * P.sc, d = std::sqrt(x * x + y * y), v = std::sqrt(F.vx[s] * F.vx[s] + F.vy[s] * F.vy[s]) * P.spd * .5;
        o[0] = x < -1 ? -1 : x > 1 ? 1 : x; o[1] = y < -1 ? -1 : y > 1 ? 1 : y; o[2] = d > 1 ? 1 : d; o[3] = v > 1 ? 1 : v; o[4] = .5 + (F.u[s] - .5) * P.rm;
    }
};

// Orbit's motion (orbPhys v2, task ORX)
struct OrbPhys {
    static constexpr double EO = .0004, RA = 1.25, RF = 1.3;
    static double gm(const Par& P) { return 4 * P.cen * (P.grav > 0 ? P.grav : 0); }
    static double rs(const Par& P) { return .04 + .06 * P.cen; }   // the star's radius
    static double vc(double G, double d2) { return std::sqrt(G * d2 / std::pow(d2 + EO, 1.5)); }
    static double bm(const Par& P, int s) { return P.hasBm && P.bm[s] > 0 ? P.bm[s] : 1; }
    static double mass(const Field& F, const Par& P, int s) { return std::max(.05, P.mass * (1 + P.rm * (F.u[s] * 2 - 1) * .9)) * bm(P, s); }
    static void acc(Field& F, const Par& P, int s) {
        const double x = F.x[s], y = F.y[s], d2 = x * x + y * y + EO;
        double iv = gm(P) / (d2 * std::sqrt(d2));
        if (P.pre > 0) { const double h = x * F.vy[s] - y * F.vx[s], kp = 1 + P.pre * .25; iv += (1 - 1 / (kp * kp)) * h * h / (d2 * d2); }
        double fx = -x * iv, fy = -y * iv;
        if (P.mag > 0)
            for (int j = 0; j < NS; j++) {
                if (j == s || !F.on[j]) continue;
                const double dx = F.x[j] - x, dy = F.y[j] - y, e2 = dx * dx + dy * dy + .01, k = P.mag * .6 * F.m[j] / (e2 * std::sqrt(e2));
                fx += k * dx; fy += k * dy;
            }
        F.ax[s] = fx; F.ay[s] = fy;
    }
    static void spawn(Field& F, const Par& P, int s) {
        double x, y, u;
        const double G = gm(P);
        const bool b = P.hasBl && P.blK[s] == 2;
        if (b) { x = P.blV[s][0]; y = P.blV[s][1]; u = P.blN[s] > 2 ? P.blV[s][2] : .5; F.r(); F.r(); F.r(); }
        else { const double rad = .25 + .65 * F.r(), a = F.r() * TAU; x = rad * std::cos(a); y = rad * std::sin(a); u = F.r(); }
        const double d2 = x * x + y * y, d = std::sqrt(d2) + 1e-6, RS = rs(P);
        double e = std::fabs(2 * P.kick - 1) * .92, em, v;
        if (P.kick <= .5) { em = (d - RS) / (d + RS); if (em < 0) em = 0; if (e > em) e = em; v = vc(G, d2) * std::sqrt(1 - e); }
        else { em = (RA - d) / (RA + d); if (em < 0) em = 0; if (e > em) e = em; v = vc(G, d2) * std::sqrt(1 + e); }
        v *= 1 + P.pre * .25;
        if (P.rv) v = -v;
        F.x[s] = x; F.y[s] = y;
        if (b && P.blN[s] > 4) { const double tk = std::sqrt(std::max(G, .25)); F.vx[s] = P.blV[s][3] * tk; F.vy[s] = P.blV[s][4] * tk; }
        else { F.vx[s] = -y / d * v; F.vy[s] = x / d * v; }
        F.u[s] = u; F.q[s] = (s & 1) ? -1 : 1; F.on[s] = 1; F.py[s] = y; F.nc[s] = 0;
    }
    static void step(Field& F, const Par& P, double dt) {
        const double G = gm(P);
        const bool ev = P.dust > 0 || P.trn > 0;
        int cnt = 0;
        for (int s = 0; s < NS; s++) {
            bool want;
            F.imp[s] = 0;
            if (P.pn) want = F.ref[s] > 0;
            else if (P.hasBl && P.blK[s] == 1) {
                want = false;
                if (F.on[s]) F.sk[s] = 1; else if (!F.sk[s] && cnt < P.n) { F.sk[s] = 1; F.r(); F.r(); F.r(); }
            } else { want = cnt < P.n; if (want) cnt++; }
            if (want && !F.on[s]) { spawn(F, P, s); F.m[s] = mass(F, P, s); acc(F, P, s); }
            else if (!want) F.on[s] = 0;
            if (F.on[s]) F.m[s] = mass(F, P, s);
        }
        // dust: random hits in real time (also while the balls stand still), more for a fast ball
        if (P.dust > 0 && dt > 0) {
            const double lam = P.dust * P.dust * 160 * dt;
            for (int s = 0; s < NS; s++) {
                if (!F.on[s]) continue;
                double sp = std::sqrt(F.vx[s] * F.vx[s] + F.vy[s] * F.vy[s]) * P.spd * .3;
                if (sp > 1) sp = 1;
                if (F.rd() < lam * (.1 + .9 * sp)) { const double w = F.rd(); F.imp[s] = (float)((.25 + .75 * w * w) * (.45 + .55 * P.dust)); F.io[s] = (uint8_t)(int)(F.rd() * 64); }
            }
        }
        dt *= P.spd;
        if (!(dt > 0)) return;
        for (int s = 0; s < NS; s++) {
            if (!F.on[s]) continue;
            F.vx[s] += F.ax[s] * dt * .5; F.vy[s] += F.ay[s] * dt * .5; F.x[s] += F.vx[s] * dt; F.y[s] += F.vy[s] * dt;
        }
        for (int s = 0; s < NS; s++) if (F.on[s]) acc(F, P, s);
        const double rfar = G > .02 ? RF : 1;
        for (int s = 0; s < NS; s++) {
            if (!F.on[s]) continue;
            const double x = F.x[s], y = F.y[s], d2 = x * x + y * y, d = std::sqrt(d2);
            const double dk = P.drag > 0 ? std::exp(-P.drag * 1.5 * (.3 / (d2 + .05)) * dt / F.m[s]) : 1;
            double vx = (F.vx[s] + F.ax[s] * dt * .5) * dk, vy = (F.vy[s] + F.ay[s] * dt * .5) * dk;
            if (d > rfar) {
                const double nx = x / d, ny = y / d, vr = vx * nx + vy * ny;
                if (vr > 0) {
                    vx -= 2 * vr * nx; vy -= 2 * vr * ny;
                    const double v2 = vx * vx + vy * vy, ve = 1.8 * G / rfar;
                    if (G > .02 && v2 > ve) { const double c = std::sqrt(ve / v2); vx *= c; vy *= c; }
                }
                F.x[s] = nx * rfar; F.y[s] = ny * rfar;
            }
            F.vx[s] = vx; F.vy[s] = vy;
            if (P.drag > 0 && d < rs(P) * .7) { spawn(F, P, s); acc(F, P, s); if (ev) { F.imp[s] = 1; F.io[s] = 0; } continue; }
            if (ev && P.trn > 0 && x > 0 && (F.py[s] < 0) != (y < 0) && P.trn > F.imp[s]) { F.imp[s] = (float)P.trn; F.io[s] = 0; }
            F.py[s] = y;
        }
        if (P.dust > 0)
            for (int s = 0; s < NS; s++) {
                if (!F.on[s]) continue;
                uint8_t close = 0;
                for (int j = 0; j < NS; j++) {
                    if (j == s || !F.on[j]) continue;
                    const double ex = F.x[j] - F.x[s], ey = F.y[j] - F.y[s];
                    if (ex * ex + ey * ey < .0036) { close = 1; break; }
                }
                if (close && !F.nc[s]) { F.imp[s] = 1; F.io[s] = 0; }
                F.nc[s] = close;
            }
        F.t += dt;
    }
    static void attr(const Field& F, const Par& P, int s, double* o) {
        const double x = F.x[s] * P.sc, y = F.y[s] * P.sc, d = std::sqrt(x * x + y * y), v = std::sqrt(F.vx[s] * F.vx[s] + F.vy[s] * F.vy[s]) * P.spd * .3;
        o[0] = x < -1 ? -1 : x > 1 ? 1 : x; o[1] = y < -1 ? -1 : y > 1 ? 1 : y; o[2] = d > 1 ? 1 : d; o[3] = v > 1 ? 1 : v; o[4] = .5 + (F.u[s] - .5) * P.rm;
        if (P.hasBm && P.bm[s] > 0 && P.bm[s] != 1) { const double q = o[4] + std::log2(P.bm[s]) * .25; o[4] = q < 0 ? 0 : q > 1 ? 1 : q; }
    }
};

// what a particle's five values make of one operator (vfmCore.calc): [0] pitch factor, [1] ratio, [2] index, [3] pan,
// [4] gain factor, [5] cutoff
void calc(const Par& P, const double* a, double* o) {
    double mR = 0, mI = 0, mP = 0, mG = 0, mD = 0, mC = 0, mT = 0;
    for (int k = 0; k < 5; k++) {
        const int t = P.tg[k]; double x = P.am[k];
        if (!t || !x) continue;
        x *= a[k];
        if (t == 1) mR += x; else if (t == 2) mI += x; else if (t == 3) mP += x; else if (t == 4) mG += x; else if (t == 5) mD += x; else if (t == 6) mC += x; else mT += x;
    }
    double st = mT * 24;
    if (P.snap) {
        const long p = (long)std::floor(st + .5);   // JS Math.round
        long best = p;
        auto in = [&](long q) { const int m = (int)(((q % 12) + 12) % 12); for (int i = 0; i < P.snap->n; i++) if (P.snap->st[i] == m) return true; return false; };
        bool ok = false;
        for (int d = 0; d < 7 && !ok; d++) { if (in(p - d)) { best = p - d; ok = true; } else if (in(p + d)) { best = p + d; ok = true; } }
        st = (double)best;
    }
    o[0] = std::exp2((P.cpit + st) / 12 + (P.cfin + mD * 100) / 1200);
    double r = P.rat * std::exp2(mR * 2);
    if (P.rn) r = r < .75 ? .5 : std::floor(r + .5);
    o[1] = r < .05 ? .05 : r > 32 ? 32 : r;
    double x = (P.idx + mI * 6) * P.xm; o[2] = x < 0 ? 0 : x > 80 ? 80 : x;
    x = P.pan + mP; o[3] = x < -1 ? -1 : x > 1 ? 1 : x;
    x = 1 + mG; o[4] = x < 0 ? 0 : x > 2 ? 2 : x;
    x = P.cut * std::exp2(mC * 4); o[5] = x < 30 ? 30 : x > 18000 ? 18000 : x;
}
// is operator k of a voice a carrier (vfmCore.car)
bool car(int k, int n, int L, int alg) { const int pos = k % L, b = k - pos, Lc = n - b < L ? n - b : L; return alg == 2 ? (Lc < 2 || pos < Lc - 1) : pos == 0; }

// the knobs (the app's VFMP / ORBP); the smoothed ones are every number but Voices and Seed
const char* kTargets[] = {"", "ratio", "index", "pan", "gain", "detune", "cut", "pitch"};
const char* kTgKeys[5] = {"tx", "ty", "td", "ts", "tm"};
}  // namespace

template <class Phys, bool kOrbit>
class ParticleFM : public Instrument {
public:
    const std::vector<ParamInfo>& params() const override {
        static const std::vector<ParamInfo> P = {
            {"sc", "Scale", "%", 0, 200, 100}, {"spd", "Speed", "%", 0, 400, 100}, {"gain", "Gain", "x%", 0, 1, .6}, {"num", kOrbit ? "Balls" : "Voices", "n", 1, 16, 6},
            {"att", "Attack", "s", .001, 5, .01}, {"dec", "Decay", "s", .005, 8, .6}, {"sus", "Sustain", "x%", 0, 1, .8}, {"rel", "Release", "s", .01, 8, .5},
            {"cpit", "Pitch", "st", -24, 24, 0}, {"cfin", "Fine", "ct", -50, 50, 0}, {"rat", "Ratio", "x", .25, 16, 2}, {"idx", "Index", "", 0, 10, 2},
            {"ei", "Env > Index", "%", 0, 100, 0}, {"cut", "Cutoff", "Hz", 40, 18000, 4000, false}, {"q", "Q", "", .5, 12, .8, false},   // only with a filter type
            {"gpan", "Pan", "", -1, 1, 0}, {"ggn", "Gain", "x%", 0, 1, .8},
            {"ax", "X", "%", -100, 100, 100}, {"ay", "Y", "%", -100, 100, 30},
            {"ad", "Distance", "%", -100, 100, 0, false}, {"as", "Speed", "%", -100, 100, 0, false}, {"am", "Mass", "%", -100, 100, 0, false},   // only with a target
            {"mass", "Mass", "", .2, 5, 1, !kOrbit}, {"rm", "Rnd > Mass", "%", 0, 100, 30, !kOrbit},   // Orbit: only with Magnet or Drag
            {"grav", "Gravity", "%", -100, 100, 30}, {"mag", "Magnet", "%", 0, 100, 0}, {"cen", kOrbit ? "Centre mass" : "Center", "%", 0, 100, 40},
            {"drag", "Drag", "%", 0, 100, 0}, {"flow", "Flow", "%", 0, 100, 50, false}, {"det", "Detail", "%", 0, 100, 30, false},
            {"dri", "Drift", "%", 0, 100, 30, false},   // only with the stream (Vector FM's Motion: flow)
            {"kick", "Start speed", "%", 0, 100, 50}, {"seed", "Seed", "n", 1, 99, 1},
            {"x0", "X from", "", 0, 1, 0, false}, {"x1", "X to", "", 0, 1, 1, false}, {"y0", "Y from", "", 0, 1, 0, false}, {"y1", "Y to", "", 0, 1, 1, false},   // Vector FM's box
            {"og", "Output", "dB", -24, 24, 0, false},
            // task ORX: Orbit's Precession and crackle (Vector FM keeps their rest values), and Feedback
            {"pre", "Precession", "%", 0, 100, 0, kOrbit}, {"dust", "Dust", "%", 0, 100, 0, kOrbit}, {"trn", "Transit", "%", 0, 100, 0, kOrbit},
            {"dsz", "Grain", "%", 0, 100, 30, false}, {"clk", "Click", "%", 0, 100, 60, false}, {"png", "Ping", "%", 0, 100, 0, false},
            {"std", "Steady", "%", 0, 100, 100, false}, {"fb", "Feedback", "%", 0, 100, 0, false}};
        return P;
    }
    void setText(const std::string& key, const std::string& v) override {
        for (int k = 0; k < 5; k++)
            if (key == kTgKeys[k]) { tg_[k] = 0; for (int i = 1; i < 8; i++) if (v == kTargets[i]) tg_[k] = i; return; }
        if (key == "alg") alg_ = v == "i" ? 1 : v == "o" ? 2 : 0;
        else if (key == "ft") ft_ = v == "lp" ? 1 : v == "bp" ? 2 : v == "hp" ? 3 : v == "no" ? 4 : 0;
        else if (key == "snap") { snap_ = nullptr; for (const Scale& s : kScales) if (v == s.name) snap_ = &s; }
        else if (key == "mot") mot_ = v == "w" ? 1 : v == "k" ? 2 : 0;
        else if (key == "cw") cw_ = std::max(0, std::min(NW - 1, std::atoi(v.c_str())));
        else if (key == "mw") mw_ = std::max(0, std::min(NW - 1, std::atoi(v.c_str())));
        else if (key == "ops") ops_ = std::max(1, std::min(4, std::atoi(v.c_str())));
    }
    void setJson(const JValue& o) override {
        if (kOrbit) {
            // I.balls: up to 16 entries, each [x, y, mass value, vx, vy] (dropped or thrown), 0 (removed) or null
            const JValue* b = o.get("balls");
            if (b) {
                hasBl_ = b->t == JValue::Array;
                for (int s = 0; s < NS; s++) {
                    blK_[s] = 0; blN_[s] = 0;
                    if (!hasBl_ || s >= (int)b->a.size()) continue;
                    const JValue& e = b->a[s];
                    if (e.t == JValue::Number && e.n == 0) blK_[s] = 1;
                    else if (e.t == JValue::Array) {
                        blK_[s] = 2; blN_[s] = (int)std::min<size_t>(5, e.a.size());
                        for (int k = 0; k < 5; k++) blV_[s][k] = k < (int)e.a.size() ? e.a[k].num(0) : 0;
                        if (blN_[s] < 3) blV_[s][2] = .5;
                    }
                }
            }
            // I.bm: the masses set by scrolling over a ball (1 = as the Mass knob)
            const JValue* m = o.get("bm");
            if (m) {
                hasBm_ = false;
                for (int s = 0; s < NS; s++) {
                    bm_[s] = 1;
                    if (m->t == JValue::Array && s < (int)m->a.size() && m->a[s].t == JValue::Number && m->a[s].n > 0) bm_[s] = m->a[s].n;
                    if (bm_[s] != 1) hasBm_ = true;
                }
            }
        }
        Instrument::setJson(o);
    }
    // for the device's picture (an instrument of its own, no sound): the field moves on by `seconds`
    void glance(double seconds) { for (int k = (int)(seconds * sr_ / CK); k-- > 0 && nv_;) tick(); }
    // slot, its five values, its place and speed in the field
    template <class F> void eachParticle(F f) const {
        double o[5];
        for (int s = 0; s < NS; s++) if (F_.on[s]) { Phys::attr(F_, par_, s, o); f(s, o, F_.x[s], F_.y[s], F_.vx[s], F_.vy[s]); }
    }
    // the first note's operators in their order: slot, heard or not, Hz, index
    template <class F> void eachOperator(F f) const {
        if (nv_) for (int k = 0; k < vo_[0].n; k++) f(vo_[0].os[k], vo_[0].cr[k] != 0, vo_[0].inc[k] * sr_, (vo_[0].ix[k] + vo_[0].dx[k] * CK) * TAU);
    }

protected:
    void setExtra(const std::string& key, double v) override {
        if (key == "pn") pn_ = v != 0; else if (key == "rn") rn_ = v != 0; else if (key == "x10") x10_ = v != 0;
        else if (key == "kf") kf_ = v != 0; else if (key == "rvs") rv_ = v != 0;
        else if (key == "ops") ops_ = std::max(1, std::min(4, (int)std::lround(v)));
        else if (key == "cw") cw_ = std::max(0, std::min(NW - 1, (int)v));
        else if (key == "mw") mw_ = std::max(0, std::min(NW - 1, (int)v));
    }
    void reset() override {
        (void)tables();   // made here, off the audio thread
        nv_ = 0; ck_ = 0; fieldOn_ = false; cnt_ = 0;
        const auto& P = params();
        nk_ = (int)P.size();
        for (int i = 0; i < nk_; i++) sm_[i] = p(P[i].key);
        const double tick = CK / sr_;
        a_ = 1 - std::exp(-tick / .006);
        pitchModReset();
    }
    void settle() override { const auto& P = params(); for (int i = 0; i < nk_; i++) sm_[i] = p(P[i].key); }

    void onNoteOn(int pitch, double vel) override {
        purge();
        if (!nv_ || !fieldOn_) {   // nothing sounds: the field starts again from its seed, the tick grid at this note
            settle();
            build(par_);
            const uint32_t sd = (uint32_t)(((uint32_t)par_.seed * 7919u + 12345u) ^ 0x2545f491u);
            F_.init(sd); fieldOn_ = true; ck_ = 0;
        }
        const Par& P = par_;
        int act = 0; V* old = nullptr;
        for (int i = 0; i < nv_; i++) { V& v = vo_[i]; if (!v.kill) { act++; if (!old || v.born < old->born) old = &v; } }
        if (act >= (pn_ ? NS : NV) && old) old->kill = true;
        if (nv_ >= NV + 4) return;   // every slot fading out: drop the note
        int sl[NS], ns = 0;
        if (pn_) {
            int s = -1;
            for (int k = 0; k < NS; k++) if (F_.ref[k] <= 0) { s = k; break; }
            if (s < 0) s = old && old->ns ? old->sl[0] : 0;
            F_.ref[s]++; sl[ns++] = s;
        } else for (int s = 0; s < P.n; s++) { F_.ref[s]++; sl[ns++] = s; }
        V& v = vo_[nv_++];
        v = V();
        v.pitch = pitch; v.hz = dsp::mtof(kf_ ? pitch : 60); v.vel = std::max(0.0, std::min(1.5, vel)); v.born = cnt_++;
        v.nz = (uint32_t)pitch * 7919u + (uint32_t)v.born * 104729u + 1u; if (!v.nz) v.nz = 1;
        v.ns = ns; for (int i = 0; i < ns; i++) v.sl[i] = sl[i];
        v.pair = pn_ || P.ops < 2; v.L = v.pair ? 2 : P.ops; v.n = v.pair ? ns * 2 : ns;
        for (int k = 0; k < v.n; k++) { v.os[k] = v.pair ? sl[k >> 1] : sl[k]; v.tb[k] = tables().t[0][0]; v.ph[k] = hsh((uint32_t)(v.os[k] * 2 + (v.pair ? (k & 1) : 0))); }
    }
    void onNoteOff(int pitch) override { for (int i = 0; i < nv_; i++) if (vo_[i].pitch == pitch && !vo_[i].rel) vo_[i].rel = true; }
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
            for (int k = 0; k < nv_; k++) if (vo_[k].go && vo_[k].on) render(vo_[k], m, pm, CK - ck_);
            for (int j = 0; j < m; j++) { L[i + j] = (float)oL_[j]; R[i + j] = (float)oR_[j]; }
            i += m; ck_ -= m;
            if (ck_ <= 0) purge();
        }
    }

private:
    struct V {
        int pitch = 0, ns = 0, n = 0, L = 2, sl[NS] = {}, os[MAXOP] = {};
        bool rel = false, kill = false, go = false, on = false, done = false, pair = true;
        unsigned long born = 0;
        double hz = 440, vel = 1, kg = 1, t = 0, lv = 0, e = 0, de = 0;
        int ft0 = 0; bool fcv = false; int wT = 0;
        uint8_t cr[MAXOP] = {};
        const float* tb[MAXOP] = {};
        double ph[MAXOP] = {}, inc[MAXOP] = {}, ix[MAXOP] = {}, dx[MAXOP] = {}, l[MAXOP] = {}, r[MAXOP] = {}, dl[MAXOP] = {}, dr[MAXOP] = {};
        double s1[MAXOP] = {}, s2[MAXOP] = {}, fa[MAXOP] = {}, fb[MAXOP] = {}, fc[MAXOP] = {}, fk[MAXOP] = {}, fwk[MAXOP] = {};
        // task ORX: hits. nq a click waiting for its frame no, ne its level now, nl its low pass, pl/pr the pan, pe the Ping level
        double nq[MAXOP] = {}, ne[MAXOP] = {}, nl[MAXOP] = {}, pl[MAXOP] = {}, pr[MAXOP] = {}, pe[MAXOP] = {}, fh[MAXOP] = {}, nd = 0, nf = 1;
        uint8_t no[MAXOP] = {};
        uint32_t nz = 1;
        bool dz = false;
    };
    enum { SC, SPD, GAIN, NUM, ATT, DEC, SUS, REL, CPIT, CFIN, RAT, IDX, EI, CUT, Q, GPAN, GGN, AX, AY, AD, AS, AM, MASS, RM, GRAV, MAG, CEN, DRAG, FLOW, DET, DRI, KICK, SEED, X0, X1, Y0, Y1, OG, PRE, DUST, TRN, DSZ, CLK, PNG, STD, FB, kK };

    void purge() {
        int w = 0;
        for (int i = 0; i < nv_; i++) {
            if (vo_[i].done) { for (int k = 0; k < vo_[i].ns; k++) F_.ref[vo_[i].sl[k]]--; continue; }
            if (w != i) vo_[w] = vo_[i];
            w++;
        }
        nv_ = w;
    }
    // the settings of this tick from the smoothed knobs (the app's vfmPar / orbPar)
    void build(Par& P) {
        const double* g = sm_;
        P.gain = g[GAIN] * std::pow(10.0, g[OG] / 20) * .95; P.gg = g[GGN];
        P.seed = (int)std::lround(p("seed")); P.n = (int)std::lround(dsp::clampd(p("num"), 1, 16)); P.pn = pn_; P.ops = pn_ ? 1 : ops_; P.alg = alg_;
        P.sc = g[SC] / 100; P.spd = g[SPD] / 100;
        P.att = std::max(.001, g[ATT]); P.dec = std::max(.005, g[DEC]); P.sus = g[SUS]; P.rel = std::max(.01, g[REL]);
        P.cpit = g[CPIT]; P.cfin = g[CFIN]; P.rat = g[RAT]; P.rn = rn_; P.idx = g[IDX]; P.xm = x10_ ? 10 : 1; P.ei = g[EI] / 100; P.cw = cw_; P.mw = mw_;
        P.ft = ft_; P.cut = g[CUT]; P.q = std::max(.3, g[Q]); P.pan = g[GPAN]; P.snap = snap_;
        for (int k = 0; k < 5; k++) { P.am[k] = g[AX + k] / 100; P.tg[k] = tg_[k]; }
        P.mass = g[MASS]; P.rm = g[RM] / 100; P.mot = mot_; P.grav = g[GRAV] / 100; P.mag = g[MAG] / 100; P.cen = g[CEN] / 100; P.drag = g[DRAG] / 100;
        P.flow = g[FLOW] / 100; P.det = g[DET] / 100; P.dri = g[DRI] / 100; P.kick = g[KICK] / 100;
        const double x0 = dsp::clampd(g[X0], 0, .96), x1 = dsp::clampd(g[X1], x0 + .04, 1), y0 = dsp::clampd(g[Y0], 0, .96), y1 = dsp::clampd(g[Y1], y0 + .04, 1);
        P.x0 = x0 * 2 - 1; P.x1 = x1 * 2 - 1; P.y0 = y0 * 2 - 1; P.y1 = y1 * 2 - 1;
        P.pre = g[PRE] / 100; P.dust = g[DUST] / 100; P.trn = g[TRN] / 100; P.dsz = g[DSZ] / 100; P.clk = g[CLK] / 100; P.png = g[PNG] / 100; P.std_ = g[STD] / 100; P.fb = g[FB] / 100;
        P.rv = rv_; P.blK = blK_; P.blV = blV_; P.blN = blN_; P.bm = bm_; P.hasBl = hasBl_; P.hasBm = hasBm_;
    }

    void tick() {
        const auto& PI_ = params();
        for (int i = 0; i < nk_; i++) { const double t = p(PI_[i].key); sm_[i] += (t - sm_[i]) * a_; if (std::fabs(t - sm_[i]) < 1e-9 * (1 + std::fabs(t))) sm_[i] = t; }
        build(par_);
        const Par& P = par_;
        const double sr = sr_, dt = CK / sr;
        Phys::step(F_, P, dt);
        double av[5], o[6];
        for (int vi = 0; vi < nv_; vi++) {
            V& v = vo_[vi];
            if (!v.go) v.go = true;
            const bool held = !v.rel && !v.kill;
            const int n = v.n, L = v.L, alg = v.pair ? 0 : P.alg;
            double en;
            if (v.kill) { v.kg -= .25; if (v.kg <= 0) { v.kg = 0; v.done = true; } }
            if (held) { v.t += dt; en = v.t < P.att ? v.t / P.att : v.t < P.att + P.dec ? 1 - (1 - P.sus) * (v.t - P.att) / P.dec : P.sus; v.lv = en; }
            else { v.lv *= std::exp(-dt * 5 / P.rel); en = v.lv; if (en < 1e-4) { en = 0; v.lv = 0; v.done = true; } }
            const double sh = 1 - P.ei + P.ei * en;
            en *= v.kg; v.de = (en - v.e) / CK;
            int nc = 0;
            for (int k = 0; k < n; k++) { v.cr[k] = car(k, n, L, alg) ? 1 : 0; nc += v.cr[k]; }
            const double gn = v.vel * P.gain * P.gg / std::sqrt(nc ? nc : 1);
            // task ORX: dust hits and transits
            const bool dz = P.dust > 0 || P.trn > 0;
            const double pdk = dz ? std::exp(-dt / (.004 * std::pow(60.0, P.dsz))) : 0;
            if (dz) { v.dz = true; v.nd = std::exp(-1 / (.00015 * std::pow(200.0, P.dsz) * sr)); v.nf = 1 - .8 * P.dsz; }
            for (int k = 0; k < n; k++) {
                const int s = v.os[k]; const bool cr = v.cr[k];
                double tl = 0, tr = 0, tx = 0;
                if (F_.on[s]) {
                    Phys::attr(F_, P, s, av); calc(P, av, o);
                    double f = v.hz * o[0];
                    if (!cr) f *= o[1];
                    if (f > sr * .45) f = sr * .45;
                    v.inc[k] = f / sr;
                    v.tb[k] = tables().t[cr ? P.cw : P.mw][f < 180 ? 0 : f < 700 ? 1 : 2];
                    if (cr) {
                        double amp = gn * o[4];
                        const double x = (o[3] + 1) * PI / 4, cx = std::cos(x), sx = std::sin(x);
                        if (dz) {
                            const double im = F_.imp[s];
                            double pe = v.pe[k] * pdk;
                            if (im > 0) {
                                if (im > pe) pe = im;
                                if (P.clk > 0) { v.nq[k] = im * P.clk * v.vel * P.gain * P.gg * o[4] * std::sqrt(en) * 1.3; v.no[k] = F_.io[s]; }
                            }
                            v.pe[k] = pe; v.pl[k] = cx; v.pr[k] = sx;
                            amp *= P.std_ + P.png * pe * 2.2;
                        } else amp *= P.std_;
                        tl = amp * cx; tr = amp * sx;
                        if (P.ft) {
                            if (!v.on) v.fwk[k] = 1;
                            v.ft0 = P.ft; v.fcv = true;
                            double fc = o[5]; if (fc > sr * .45) fc = sr * .45;
                            const double g = std::tan(PI * fc / sr), kq = 1 / P.q, a1 = 1 / (1 + g * (g + kq));
                            v.fa[k] = a1; v.fb[k] = g * a1; v.fc[k] = g * g * a1; v.fk[k] = kq;
                        }
                    } else tx = o[2] * (v.pair ? 1 : o[4]) * sh / TAU;
                }
                if (!v.on) { v.l[k] = tl; v.r[k] = tr; v.ix[k] = tx; v.dl[k] = v.dr[k] = v.dx[k] = 0; }
                else { v.dl[k] = (tl - v.l[k]) / CK; v.dr[k] = (tr - v.r[k]) / CK; v.dx[k] = (tx - v.ix[k]) / CK; }
            }
            v.on = true;
        }
    }

    static double look(const float* t, double p) { const double f = p * TS; const int i = (int)f; return t[i] + (t[i + 1] - t[i]) * (f - i); }
    static double wrap(double p) { return p - std::floor(p); }
    // a modulator: its output times its index (ramped across the tick)
    double mo(V& v, int k, double pm, double pmod) {
        const double y = look(v.tb[k], wrap(v.ph[k] + pm));
        double p = v.ph[k] + v.inc[k] * pmod; v.ph[k] = p >= 1 ? p - 1 : p;
        v.ix[k] += v.dx[k]; return y * v.ix[k];
    }
    // a carrier: its own filter, the envelope and its pan
    void ca(V& v, int k, double pm, int ft, double env, int j, double pmod) {
        double y = look(v.tb[k], wrap(v.ph[k] + pm));
        double p = v.ph[k] + v.inc[k] * pmod; v.ph[k] = p >= 1 ? p - 1 : p;
        double fw = v.fwk[k]; const int wT = v.wT;
        if (ft && (wT || fw > 0)) {
            const double kq = v.fk[k], v3 = y - v.s2[k], v1 = v.fa[k] * v.s1[k] + v.fb[k] * v3, v2 = v.s2[k] + v.fb[k] * v1 + v.fc[k] * v3;
            v.s1[k] = 2 * v1 - v.s1[k]; v.s2[k] = 2 * v2 - v.s2[k];
            const double yf = ft == 1 ? v2 : ft == 2 ? kq * v1 : ft == 3 ? y - kq * v1 - v2 : y - kq * v1;
            if (fw == wT) y = yf;
            else { fw += wT > fw ? 1.0 / 160 : -1.0 / 160; fw = fw > 1 ? 1 : fw < 0 ? 0 : fw; v.fwk[k] = fw; y += (yf - y) * fw; }
        }
        y *= env; v.l[k] += v.dl[k]; v.r[k] += v.dr[k]; oL_[j] += y * v.l[k]; oR_[j] += y * v.r[k];
    }
    // task ORX: the click of a hit, a burst of noise through a one-pole low pass, at the carrier's pan
    void nzr(V& v, int k, int n, int tp) {
        const double nd = v.nd, nf = v.nf, pl = v.pl[k], pr = v.pr[k];
        const int no = v.no[k];
        double ne = v.ne[k], nq = v.nq[k], lp = v.nl[k];
        uint32_t z = v.nz;
        for (int j = 0; j < n; j++) {
            if (nq > 0 && tp + j >= no) { ne += nq; nq = 0; }
            z ^= z << 13; z ^= z >> 17; z ^= z << 5;
            lp += ((z / 2147483648.0 - 1) * ne - lp) * nf; ne *= nd;
            oL_[j] += lp * pl; oR_[j] += lp * pr;
        }
        v.ne[k] = ne < 1e-6 ? 0 : ne; v.nq[k] = nq; v.nl[k] = lp; v.nz = z;
    }
    void render(V& v, int n, const double* pmv, int tp) {
        const Par& P = par_;
        const int nn = v.n, L0 = v.L, alg = v.pair ? 0 : P.alg, wT = P.ft && v.fcv ? 1 : 0, ft = (wT ? P.ft : 0) ? P.ft : v.ft0;
        const double e0 = v.e, de = v.de, RW = 1.0 / 160;
        v.wT = wT;
        if (v.pair) {   // the usual case: a modulator and a carrier per particle
            for (int b = 0; b < nn; b += 2) {
                const int m = b + 1;
                const float *tc = v.tb[b], *tm = v.tb[m];
                const double ic = v.inc[b], im = v.inc[m], dx = v.dx[m], dl = v.dl[b], dr = v.dr[b], a1 = v.fa[b], a2 = v.fb[b], a3 = v.fc[b], kq = v.fk[b];
                double pc = v.ph[b], pq = v.ph[m], ix = v.ix[m], l = v.l[b], r = v.r[b], s1 = v.s1[b], s2 = v.s2[b], fw = v.fwk[b];
                const double fq = P.fb * .4;   // Feedback: the modulator bends itself (the app's SND17a)
                double h1 = v.fh[b], h2 = v.fh[m];
                for (int j = 0; j < n; j++) {
                    const double pmj = pmv[j];
                    const double md = fq > 0 ? look(tm, wrap(pq + fq * (h1 + h2) * .5)) : look(tm, pq);
                    h2 = h1; h1 = md;
                    pq += im * pmj; if (pq >= 1) pq -= 1;
                    ix += dx;
                    double y = look(tc, wrap(pc + md * ix));
                    pc += ic * pmj; if (pc >= 1) pc -= 1;
                    if (ft && (wT || fw > 0)) {
                        const double v3 = y - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * v1 + a3 * v3;
                        s1 = 2 * v1 - s1; s2 = 2 * v2 - s2;
                        const double yf = ft == 1 ? v2 : ft == 2 ? kq * v1 : ft == 3 ? y - kq * v1 - v2 : y - kq * v1;
                        if (fw == wT) y = yf;
                        else { fw += wT > fw ? RW : -RW; fw = fw > 1 ? 1 : fw < 0 ? 0 : fw; y += (yf - y) * fw; }
                    }
                    y *= e0 + de * (j + 1); l += dl; r += dr;
                    oL_[j] += y * l; oR_[j] += y * r;
                }
                v.ph[b] = pc; v.ph[m] = pq; v.ix[m] = ix; v.l[b] = l; v.r[b] = r; v.s1[b] = s1; v.s2[b] = s2; v.fwk[b] = fw; v.fh[b] = h1; v.fh[m] = h2;
                if (v.dz && (v.nq[b] > 0 || v.ne[b] > 0)) nzr(v, b, n, tp);
            }
            v.e = e0 + de * n;
            return;
        }
        for (int b = 0; b < nn; b += L0) {
            const int Lc = std::min(L0, nn - b), top = b + Lc - 1;
            for (int j = 0; j < n; j++) {
                const double env = e0 + de * (j + 1), pmj = pmv[j];
                if (alg == 0) { double pm = 0; for (int k = top; k > b; k--) pm = mo(v, k, pm, pmj); ca(v, b, pm, ft, env, j, pmj); }
                else if (alg == 1) { double pm = 0; for (int k = top; k > b; k--) pm += mo(v, k, 0, pmj); ca(v, b, pm, ft, env, j, pmj); }
                else if (Lc < 2) ca(v, b, 0, ft, env, j, pmj);
                else { const double pm = mo(v, top, 0, pmj); for (int k = b; k < top; k++) ca(v, k, pm, ft, env, j, pmj); }
            }
        }
        if (v.dz) for (int k = 0; k < nn; k++) if (v.cr[k] && (v.nq[k] > 0 || v.ne[k] > 0)) nzr(v, k, n, tp);
        v.e = e0 + de * n;
    }

    Field F_;
    bool fieldOn_ = false;
    Par par_{};
    V vo_[NV + 4];
    int nv_ = 0, ck_ = 0, nk_ = 0;
    unsigned long cnt_ = 0;
    double sm_[64] = {}, a_ = .2, oL_[CK] = {}, oR_[CK] = {};
    bool pn_ = false, rn_ = false, x10_ = false, kf_ = true, rv_ = false;
    int ops_ = 1, alg_ = 0, cw_ = 0, mw_ = 0, ft_ = 0, mot_ = 0, tg_[5] = {3, 2, 0, 0, 0};
    const Scale* snap_ = nullptr;
    int blK_[NS] = {}, blN_[NS] = {};
    double blV_[NS][5] = {}, bm_[NS] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    bool hasBl_ = false, hasBm_ = false;
};

using VectorFM = ParticleFM<VecPhys, false>;
using Orbit = ParticleFM<OrbPhys, true>;
REGISTER_AL_INSTRUMENT("vfm", VectorFM);
REGISTER_AL_INSTRUMENT("orb", Orbit);

}  // namespace inst
}  // namespace al
