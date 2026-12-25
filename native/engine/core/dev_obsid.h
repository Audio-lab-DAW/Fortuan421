// Crystal ('obsid'; called Obsidian while it was built): a plate of glass that breaks when it is hit (25 Dec 2026). Built only in 421Thalamus.
//
// Quiet sound goes through untouched, bit for bit. The start of a hit is found by how fast the level rises over what it just was
// (a third of a millisecond at a time, in three bands, so a held bass does not hide a pluck), and how hard the hit is by comparing it with the loudest of the last seconds, so a quiet
// track breaks as well as a loud one. A hit throws a crack: up to eight pieces at shrinking distances, as splinters rattle. A
// piece is a short stretch of the sound in which
//   - the wave is folded over (a sine of the wave, up to eleven turns; its highs over 12 kHz / sqrt(turns) go around the fold),
//     and unfolds again while the piece lasts: the plate heals;
//   - or it stands still in steps: the folded wave is read at the rate of a note of the chord and held, so what a sample-and-hold
//     adds stands around that note; the edges stay inside the band (band_step.h);
//   - and it may freeze: it goes round in one short stretch (Turn), as long as swings of one of the chord's notes.
// Where a piece stands, the sound under it is taken away (above Whole; the bass below it stays whole).
// How the steps were chosen: rounding the wave to 6 or 16 levels (a smooth staircase, antiderivative, 4x) left what folds back at
// -55 to -69 dB, at 8x still only -71 to -81 dB of a 6.3 kHz tone. Steps in time have only as many edges as the note has swings,
// and each edge is put in place exactly. The fold alone needs 2x: under -140 dB.
// Each piece also strikes a splinter of glass: eight tones in the ratios of a free glass plate of its own shape (glass_modes.h,
// worked out, not taken from anywhere), the lowest tuned to a note of the chord. A splinter that still rings is struck again as
// it is. One piece of a hard hit flies off into a room (the Hall's ring), if Fly is up.
// What is left to chance comes from the song's beat (chance.h). No latency: a crack starts 2 ms after its hit, the attack is
// the dry one. Display report: [in, hits so far, how hard the last one was, its pieces, the glass, how much is taken away].
#pragma once
#include <cmath>
#include <cstring>
#include "../../dsp/al_dsp_base.h"
#include "../../dsp/al_fracdelay.h"
#include "../../dsp/al_halfband.h"
#include "band_step.h"
#include "chance.h"
#include "dev_hall.h"
#include "device.h"
#include "glass_modes.h"
#include "ring_bank.h"
#include "song_notes.h"

namespace al {
namespace obsid {

inline double lim(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double numOf(const Params& p, const char* k, double d, double a, double b) { const double v = p.num(k); return std::isfinite(v) ? lim(v, a, b) : d; }
inline double ease(double t) { return t <= 0 ? 0 : t >= 1 ? 1 : t * t * (3 - 2 * t); }

// sin(u) of a line drawn between the last u and this one, on average: what a sine of the wave would fold back is much weaker
struct SinAd { double x = 0, F = -1; double tick(double u) { const double c = -std::cos(u), d = u - x, y = std::fabs(d) > 1e-4 ? (c - F) / d : std::sin(.5 * (u + x)); x = u; F = c; return y; } };

struct Obsidian : Processor {
    static constexpr int kPieces = 12, kVoices = 10, kLine = 1 << 17, kMaxStep = 80, kWait = 16;
    RenderContext& ctx; const double sr; const int kStep;   // a third of a millisecond at every rate
    double force = .6, brittle = .6, shards = .09, pieces = 5, freeze = .4, turn = .01, steps = .3, ring = .35, ringT = .6, spread = .7, fly = 0, flyT = 2; int glass = 90; double mix = 1, whole = 110, out = 1; bool hand = false;
    bool light = false;
    SongNotes key; int notes = 4095;
    // ---- the hit finder
    double fast = 0, loudDb = -50, best = 0, pkB[3] = {}, fastB[3] = {}, ctxB[3] = {-90, -90, -90}, topS[2][2] = {}; int pending = 0, rest = 0;
    // ---- one piece
    struct Piece {
        bool on = false, frozen = false, stepped = false;
        long long born = 0; double len = 0, fold = 1, level = 0, amp = 1, gl = 1, gr = 1, al = .5, ar = .5, x0 = 0; int per = 0, join = 1;
        double s1 = 0, s2 = 0, w = 0, q = 1;   // the split at which the highs go around the fold
        dsp::Half up, dn, same; SinAd a;
        double phase = 0, rate = 0, held = 0, edge[64] = {}, plain[64] = {};
        bool flies = false;
    };
    Piece P[kPieces];
    struct Due { double in = -1, v = 0; unsigned seed = 0; int k = 0, of = 1; double part = 1; };   // pieces of a crack that are still to come (in: samples)
    Due due[16]; double hitLevel = 0;
    std::vector<float> lineL, lineR; long long now = 0;
    double lowS[2][2] = {}, lowG = 0, lowGo = 0;
    // ---- the glass
    struct Voice { ringb::Group g[2]; double knock[8] = {}; double pan = 0; bool flies = false, tuned = false; };
    Voice V[kVoices];
    double glassAt = 0;
    hall::Hall room; float rIL[kMaxStep], rIR[kMaxStep], rOL[kMaxStep], rOR[kMaxStep]; double roomQuiet = 1e9;
    int roomDecay = -1;
    // ----
    double bufL[kMaxStep], bufR[kMaxStep], taken[kMaxStep];
    int pos = 0; int lastPv = -1; double lastFrame = 0; bool first = true; double mixAt = 1, outAt = 1, env = 0, pk = 0;
    float rep[6] = {}; uint32_t reps = 0; double repIn = 0, repT = 0, repDuck = 0; int hits = 0;
    const dsp::FracKernel& K; const BandStep& E;

    explicit Obsidian(RenderContext& c) : ctx(c), sr(c.sampleRate), kStep((int)lim(std::round(c.sampleRate / 3000), 8, kMaxStep)), lineL((size_t)kLine), lineR((size_t)kLine), room(c), K(dsp::FracKernel::get()), E(BandStep::get()) {
        JValue s, e; std::string err; parseJson("{\"mode\":\"hall\",\"size\":1.1,\"decay\":2,\"pdl\":12,\"damp\":7500,\"lowcut\":250,\"diff\":85,\"mod\":35,\"rate\":0.5,\"shim\":0,\"duck\":0,\"width\":120,\"mix\":100,\"out\":0}", s, err); room.init(s); room.ready();
        roomDecay = room.numIdx("decay");
    }
    void apply() {
        force = numOf(p, "force", 60, 0, 100) / 100; brittle = numOf(p, "brittle", 60, 0, 100) / 100; shards = numOf(p, "shards", 90, 10, 400) * .001; pieces = numOf(p, "pieces", 5, 1, 8);
        freeze = numOf(p, "freeze", 40, 0, 100) / 100; turn = numOf(p, "turn", 10, 3, 100) * .001; steps = numOf(p, "steps", 30, 0, 100) / 100; ring = numOf(p, "ring", 35, 0, 100) / 100; ringT = numOf(p, "ringt", .6, .03, 8);
        glass = (int)std::lround(numOf(p, "glass", 90, 48, 110)); spread = numOf(p, "spread", 70, 0, 100) / 100; fly = numOf(p, "fly", 0, 0, 100) / 100;
        const double ft = numOf(p, "flyt", 2, .3, 12); if (ft != flyT || first) { flyT = ft; if (roomDecay >= 0) room.setNum(roomDecay, ft); }
        whole = numOf(p, "whole", 110, 20, 1000); mix = numOf(p, "mix", 100, 0, 100) / 100; out = std::pow(10, numOf(p, "out", 0, -24, 24) / 20);
        lowGo = std::tan(dsp::kPi * std::min(.4, whole / sr));
        const JValue& q = p.at("_sq"); light = q.t == JValue::String && (q.s == "classic" || q.s == "eco");
        key.read(p);
        const bool b = p.truthy("brk"); if (b && !hand && !first && ctx.currentFrame - lastFrame < .2 * sr) best = 2;   // broken by hand
        hand = b;
        if (first) { mixAt = mix; outAt = out; lowG = lowGo; }
    }
    void ready() override { apply(); lastPv = pv; }

    int note(int from) const { return SongNotes::snap(from, (uint16_t)notes); }
    static double hz(double n) { return 440 * std::exp2((n - 69) / 12); }

    // the length nearest to sec that is one, two, four ... swings of a note of the chord (or of the octaves over it)
    double around(double sec) const { const int q = (int)std::lround(69 - 12 * std::log2(440 * sec)), n = note(q + 48) - 48; return 1 / hz(n); }

    // a hit of strength v (0..1): when its pieces come
    void crack(double v, double beat) {
        const unsigned seed = (unsigned)(long long)std::floor(beat * 48); hits++; rep[2] = (float)v;   // a hit on the grid is found 2 to 3 ms after it: well inside its 1/48
        const double many = 1 + (pieces - 1) * (.35 + .65 * v); const int n = std::max(1, (int)std::ceil(many - .02)); rep[3] = (float)n;   // the last piece comes in by and by: a hit a hair harder does not make a leap
        double t = 0, gap = shards * .55;
        for (int k = 0; k < n; k++) {
            for (Due& d : due) if (d.in < 0) { d = Due{t * sr, v, seed, k, n, lim(many - k, 0, 1)}; break; }
            t += gap * (.55 + .9 * chance(seed, 40 + (unsigned)k)); gap *= .74;
        }
    }
    void start(const Due& d) {
        auto c = [&](unsigned i) { return chance(d.seed * 16 + (unsigned)d.k, i); };
        const double amp = d.part * std::pow(.9, d.k) * (.45 + .55 * d.v), pan = d.k == 0 ? (c(1) - .5) * .5 * spread : (c(1) * 2 - 1) * spread;
        const bool flies = fly > 0 && d.v > .55 && d.k == (d.of > 1 ? 1 : 0);
        Piece* p1 = nullptr; for (Piece& q : P) if (!q.on) { p1 = &q; break; }
        if (p1 && hitLevel > 1e-6) {
            Piece& y = *p1; y = Piece{}; y.on = true; y.born = now; y.flies = flies;
            y.len = std::max(.008, shards * (.5 + .8 * c(2)) * std::pow(.86, d.k)) * sr;
            y.fold = 1 + 10 * force * force * (.45 + .55 * d.v) * (.65 + .7 * c(3));
            y.level = hitLevel; y.amp = amp;
            const double th = (lim(pan, -1, 1) + 1) * .25 * dsp::kPi; y.gl = std::cos(th) * 1.41421356; y.gr = std::sin(th) * 1.41421356; y.al = .5 - .5 * pan; y.ar = .5 + .5 * pan;
            y.frozen = c(4) < freeze * 1.05; y.per = std::max(24, (int)std::lround(around(turn * std::exp2(1.2 * (c(5) - .5))) * sr)); y.frozen = y.frozen && y.len > 1.6 * y.per; y.join = std::min(y.per / 3, (int)(.0016 * sr));
            y.w = std::tan(dsp::kPi * std::min(.42, 12000 / std::sqrt(y.fold) / sr)); y.q = 1 / (1 + y.w * (y.w + 1.4142135623730951));
            y.stepped = c(6) < steps * 1.6;
            if (y.stepped) { y.rate = std::min(.45, hz(note((int)std::lround(121 - 58 * steps + 14 * (c(7) - .5)))) / sr); y.phase = 1; }
        }
        // the glass
        if (ring > 0 && (d.k == 0 || c(8) < .8)) strike(d.v * amp * hitLevel, d.k == 0 ? glass : glass + 2 + (int)(c(9) * 13), (int)(c(10) * glass::kShapes) % glass::kShapes, pan, flies, c(11));
    }
    void strike(double a, int n, int shape, double pan, bool flies, double chanceOf) {
        int at = 0; double low = 1e30;
        for (int i = 0; i < kVoices; i++) { const double e = V[i].tuned ? V[i].g[0].loudest() + V[i].g[1].loudest() : 0; if (e < low) { low = e; at = i; } }
        Voice& v = V[at];
        if (low < std::max(1e-12, a * a * 1e-5)) {   // silent, or 50 dB under this strike: it becomes another splinter
            v = Voice{}; v.tuned = true; v.pan = pan; v.flies = flies;
            const double f0 = hz(note(n));
            for (int k = 0; k < 8; k++) {
                const double f = f0 * glass::kRatio[shape][k]; ringb::Group& g = v.g[k >> 2]; const int i = k & 3;
                const bool there = f < 19000 && g.set(i, f, ringT * std::pow(2000 / std::max(f, 500.0), .75), sr);
                const double q = (lim(pan + .35 * spread * ((k * 5 % 8) / 3.5 - 1), -1, 1) + 1) * .25 * dsp::kPi, r2 = g.c1[i] * g.c1[i] + g.s1[i] * g.s1[i];
                v.knock[k] = there ? glass::kKnock[shape][k] / (1 + .3 * k) : 0; if (!there) { g.c1[i] = 0; g.s1[i] = 0; }
                g.give(i, there ? std::cos(q) : 0, there ? std::sin(q) : 0);
                const double take = there ? .5 * std::sqrt(std::max(0.0, 1 - r2) * 48000 / sr) * glass::kKnock[shape][k] : 0; g.take(i, take * (1 - pan), take * (1 + pan));
            }
            for (ringb::Group& g : v.g) g.jump();
        }
        for (int k = 0; k < 8; k++) { v.g[k >> 2].x[k & 3] += a * v.knock[k] * (.8 + .4 * chanceOf); }   // a push where the wave stands at 0: no step
        for (ringb::Group& g : v.g) g.asleep = false;
    }

    // what a step decides: is there a hit, which pieces start
    void step(double beat, bool rolling) {
        const double dt = kStep / sr;
        if (rolling || first) notes = key.at(beat);
        fast = std::max(pk, fast * std::exp(-dt / .06)); pk = 0;
        const double f = fast > 1e-6 ? 20 * std::log10(fast) : -120; double rise = 0;   // the most any of the three bands rises, if it is not lost under the others
        for (int i = 0; i < 3; i++) {
            fastB[i] = std::max(pkB[i], fastB[i] * std::exp(-dt / .06)); pkB[i] = 0;
            const double q = fastB[i] > 1e-6 ? 20 * std::log10(fastB[i]) : -120; if (q > f - 22) rise = std::max(rise, q - ctxB[i]);
            if (rest > 0) ctxB[i] = std::max(ctxB[i], q);   // what still rises belongs to the hit that was
            ctxB[i] = std::max(-72.0, ctxB[i] + (q - ctxB[i]) * (1 - std::exp(-dt / (q > ctxB[i] ? .04 : .12))));
        }
        loudDb = std::max(loudDb - 1.5 * dt, std::max(f, -50.0));
        if (rest > 0) rest--;
        double v = -1;
        if (best >= 2) { v = 1; hitLevel = std::max(fast, std::max(.05, .5 * std::pow(10, loudDb / 20))); best = 0; pending = 0; }
        else if (pending > 0) {
            best = std::max(best, fast);
            if (--pending == 0) { const double h = 20 * std::log10(best); v = 1 - (loudDb - h) / (3 + 27 * brittle); hitLevel = best; best = 0; rest = (int)(.045 / dt); }
        } else if (rest == 0 && f > -56 && rise > 9 - 5 * brittle && brittle > 0) { pending = std::max(1, (int)std::lround(.0017 / dt)); best = fast; }
        if (v > 0) crack(lim(.2 + .8 * v, 0, 1), beat);
        for (Due& d : due) if (d.in >= 0) { d.in -= kStep; if (d.in < 0) { const Due q = d; d.in = -1; start(q); } }
        first = false;
    }

    double read(const Piece& y, long long at) const { const size_t i = (size_t)(at & (kLine - 1)); return y.al * lineL[i] + y.ar * lineR[i]; }
    // the sound a piece reads at its place u (samples since it began); frozen: it goes round in one stretch, joined over its end
    double source(const Piece& y, long long u) const {
        const long long from = y.born - 8;
        if (!y.frozen || u < y.per - y.join) return read(y, from + u);
        const long long m = u % y.per; const double v = read(y, from + m);
        if (m < y.per - y.join) return v;
        const double x = ease((double)(m - (y.per - y.join) + 1) / y.join); return v + (read(y, from + m - y.per) - v) * x;
    }
    double sourceAt(const Piece& y, double u) const { const long long i = (long long)std::floor(u); const double f = u - i;   // between the samples: a cubic, the hold behind it is coarser by far
        const double a = source(y, i - 1), b = source(y, i), c = source(y, i + 1), d = source(y, i + 2);
        return b + f * (.5 * (c - a) + f * (a - 2.5 * b + 2 * c - .5 * d + f * (.5 * (d - a) + 1.5 * (b - c)))); }

    void piece(Piece& y, int n) {
        const double ln = y.len, inN = .0012 * sr, half = .5 * dsp::kPi, lev = y.level, even = std::pow(y.fold, -.2);
        for (int i = 0; i < n; i++) {
            const long long u = now + i - y.born; if (u >= ln) { y.on = false; break; }
            const double w = ease(u / inN) * ease((ln - u) / (.45 * ln)), heal = std::pow(1 - u / ln, .6), k = 1 + (y.fold - 1) * heal; double v;
            const double body = 1.15 * envs[i] * even, inv = 1 / std::max(1e-9, std::max(.3 * lev, 1.6 * envs[i]));   // as loud as the sound it stands for, and it fades with it
            if (y.stepped) {
                y.phase += y.rate; const int at = (int)(u & 63);
                if (y.phase >= 1) {
                    y.phase -= 1; const double ago = std::min(.999, y.phase / y.rate), x = std::sin(half * k * sourceAt(y, std::max(1.0, u - ago)) * inv);
                    E.step(y.edge, 63, at, ago, x - y.held); y.held = x;
                }
                y.plain[at] = y.held; const int late = (at - BandStep::kLate) & 63;
                v = (y.plain[late] + y.edge[at]) * body; y.edge[at] = 0;
            } else {
                const double x = source(y, u) * inv, hp = (x - (y.w + 1.4142135623730951) * y.s1 - y.s2) * y.q, bp = y.w * hp + y.s1, lp = y.w * bp + y.s2; y.s1 = y.w * hp + bp; y.s2 = y.w * bp + lp;
                double top = x - lp;
                if (light) v = std::sin(half * k * lp); else { double a, b; y.up.up(lp, a, b); a = y.a.tick(half * k * a); b = y.a.tick(half * k * b); v = y.dn.down(a, b); top = y.same.a1.tick(y.same.a0.tick(top)); }   // the highs turn as the fold's filters turn
                v = v * body + top / inv * .7;
            }
            v *= w * y.amp; taken[i] *= 1 - w; stand[i] += w * w; bufL[i] += v * y.gl; bufR[i] += v * y.gr;
            if (y.flies) { rIL[i] += (float)(v * y.gl); rIR[i] += (float)(v * y.gr); }
        }
    }
    double envs[kMaxStep], stand[kMaxStep];

    void run(const float* L, const float* R, float* oL, float* oR, int n, double mixTo) {
        for (int i = 0; i < n; i++) { bufL[i] = bufR[i] = 0; taken[i] = 1; stand[i] = 0; rIL[i] = rIR[i] = 0; }
        double hiL[kMaxStep], hiR[kMaxStep]; const double eC = 1 - std::exp(-1 / (.012 * sr)), topC = 1 - std::exp(-6.2831853 * 2500 / sr), deepC = 1 - std::exp(-6.2831853 * 150 / sr), gc = 1 - std::exp(-1 / (.02 * sr));
        for (int i = 0; i < n; i++) {
            lowG += (lowGo - lowG) * gc; const double g = lowG, q = 1 / (1 + g * (g + 1.4142135623730951));
            for (int c = 0; c < 2; c++) {
                const double x = c ? R[i] : L[i], h = (x - (g + 1.4142135623730951) * lowS[c][0] - lowS[c][1]) * q, b = g * h + lowS[c][0], l = g * b + lowS[c][1]; lowS[c][0] = g * h + b; lowS[c][1] = g * b + l;
                (c ? hiR : hiL)[i] = x - l;
            }
            const size_t at = (size_t)((now + i) & (kLine - 1)); lineL[at] = (float)hiL[i]; lineR[at] = (float)hiR[i];
            const double a = std::max(std::fabs((double)L[i]), std::fabs((double)R[i])); pk = std::max(pk, a);
            const double l = L[i], r = R[i];   // the three bands of the hit finder stay where they are when Whole moves
            topS[0][0] += (l - topS[0][0]) * deepC; topS[1][0] += (r - topS[1][0]) * deepC; topS[0][1] += (l - topS[0][1]) * topC; topS[1][1] += (r - topS[1][1]) * topC;
            pkB[0] = std::max(pkB[0], std::max(std::fabs(topS[0][0]), std::fabs(topS[1][0]))); pkB[1] = std::max(pkB[1], std::max(std::fabs(topS[0][1] - topS[0][0]), std::fabs(topS[1][1] - topS[1][0])));
            pkB[2] = std::max(pkB[2], std::max(std::fabs(l - topS[0][1]), std::fabs(r - topS[1][1])));
            repIn = std::max(repIn, a);
            env += (.5 * (hiL[i] * hiL[i] + hiR[i] * hiR[i]) - env) * eC; envs[i] = std::sqrt(env);
        }
        bool some = false; for (Piece& y : P) if (y.on) { some = true; piece(y, n); }
        if (some) for (int i = 0; i < n; i++) if (stand[i] > 1) { const double g = 1 / std::sqrt(stand[i]); bufL[i] *= g; bufR[i] *= g; rIL[i] *= (float)g; rIR[i] *= (float)g; }   // many pieces at once are as loud as one
        // the glass hears the pieces and rings on
        double gl[kMaxStep] = {}, gr[kMaxStep] = {}, peak = 0; bool rings = false;
        if (ring > 0 || glassAt > 0) {
            double fL[kMaxStep] = {}, fR[kMaxStep] = {}, in[2][kMaxStep]; for (int i = 0; i < n; i++) { in[0][i] = bufL[i] * .5; in[1][i] = bufR[i] * .5; }
            for (Voice& v : V) for (ringb::Group& g : v.g) if (!g.asleep) { rings = true; g.run(some ? in[0] : nullptr, some ? in[1] : nullptr, v.flies ? fL : gl, v.flies ? fR : gr, n, n); }
            const double to = .6 * ring * ring + .12 * ring;
            for (int i = 0; i < n; i++) {
                glassAt += (to - glassAt) * gc; const double a = (gl[i] + fL[i]) * glassAt, b = (gr[i] + fR[i]) * glassAt; rIL[i] += (float)(fL[i] * glassAt); rIR[i] += (float)(fR[i] * glassAt);
                bufL[i] += a; bufR[i] += b; peak = std::max(peak, std::fabs(a) + std::fabs(b));
            }
            if (ring <= 0 && glassAt < 1e-6) { glassAt = 0; for (Voice& v : V) v = Voice{}; }
        }
        rep[4] = std::max(rep[4], (float)peak);
        // the room a piece flies into
        bool feeds = false; for (int i = 0; i < n; i++) if (rIL[i] != 0 || rIR[i] != 0) { feeds = true; break; }
        roomQuiet = feeds ? 0 : roomQuiet + n; bool roomOn = roomQuiet < (flyT * 1.7 + .5) * sr;
        if (roomOn) { room.process(rIL, rIR, rOL, rOR, n); for (int i = 0; i < n; i++) { bufL[i] += rOL[i] * flyAt; bufR[i] += rOR[i] * flyAt; flyAt += (fly * 1.6 - flyAt) * gc; } } else flyAt = fly * 1.6;
        some = some || rings || roomOn;
        for (int i = 0; i < n; i++) {
            mixAt += (mixTo - mixAt) * gc; outAt += (out - outAt) * gc; if (std::fabs(mixTo - mixAt) < 1e-6) mixAt = mixTo; if (std::fabs(out - outAt) < 1e-7) outAt = out;
            double l = L[i], r = R[i];
            if (some && mixAt > 0) { bufL[i] *= outAt; bufR[i] *= outAt; const double t = (1 - taken[i]) * mixAt; l += bufL[i] * mixAt - t * hiL[i]; r += bufR[i] * mixAt - t * hiR[i]; repDuck = std::max(repDuck, 1 - taken[i]); }
            oL[i] = (float)l; oR[i] = (float)r;
        }
        now += n;
        repT += n; if (repT >= sr / 50) { repT = 0; rep[0] = (float)repIn; rep[1] = (float)(hits & 0xFFFFF); rep[5] = (float)repDuck; std::memcpy(said, rep, sizeof rep); repIn = repDuck = 0; rep[4] = 0; reps++; }
    }
    double flyAt = 0; float said[6] = {};

    void process(const float* L, const float* R_, float* oL, float* oR, int n) override {
        if (lastPv != pv) { apply(); lastPv = pv; }
        lastFrame = ctx.currentFrame;
        const float* R = R_ ? R_ : L;
        const double bps = (double(ctx.bpm) > 1 ? double(ctx.bpm) : 120) / (60 * sr), beat = double(ctx.beat0) + (winStart + winOff) * bps; const bool rolling = RenderContext::rolling();
        for (int i = 0; i < n;) {
            if (pos == 0) step(beat + i * bps, rolling);
            const int m = std::min(n - i, kStep - pos); run(L + i, R + i, oL + i, oR + i, m, mix);
            i += m; pos += m; if (pos == kStep) pos = 0;
        }
    }
    int drRead(float* o, uint32_t& seq) const override { seq = reps; std::memcpy(o, said, sizeof said); return 6; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 3; }
    void flushTiny() override {}
};

}  // namespace obsid
}  // namespace al
