// SPDX-License-Identifier: GPL-3.0-or-later
// Throat as an effect ('thrt', 25 Dec 2026; the instrument is native/instruments/thrt.cpp): any sound goes in where the vocal folds would be, and
// comes out at the lips. A chord says "yeah", a drum loop chats, a bass opens its mouth when it is loud.
//
//   The tube     tract.h, one for each side, run at its own clock: the sound is read into that clock and back out of it with windowed sincs
//                (al_widesinc.h), so a throat of any length is exact and may change while it plays
//   The mouth    the dials; a word on top (mouth_words.h), in time with the song or on every hit; loudness opens it; or it copies a singer: the track
//                picked under Sidechain, or without one the sound itself (singer_ear.h)
//   Drive        a soft curve on what goes in, for sounds with too few overtones to speak; at four times the rate and with its slope worked out
//                between the samples, so that nothing folds back; everything after it is linear
//   Low end      a throat lets little through under 100 Hz: that part of the sound itself can stay
//   Breath       air as loud as what goes in, so that an s has something to hiss with
//   The level    follows from the shape of the tube, not from the sound: nothing pumps (response() in tract.h)
// In time: one latency for every size (1.8 ms), and the dry sound waits as long.
#pragma once
#include <array>
#include "../../dsp/al_halfband.h"
#include "../../dsp/al_smooth.h"
#include "../../dsp/al_widesinc.h"
#include "device.h"
#include "mouth_words.h"
#include "singer_ear.h"

namespace al {
namespace thrtfx {

struct Throat : Processor {
    static constexpr int RN = 2048, FH = 28; static constexpr double kQuiet = 1e-5;
    enum D { FRONT, OPEN, LIPS, TIP, NOSE, SQZ, SIZE, WALLS, SLIDE, TALK, TRATE, HITS, COPY, DYN, DRIVE, BREATH, LOWS, WIDE, MIX, OUT, kN };
    static const char* key(int i) { static const char* const K[kN] = {"front", "open", "lips", "tip", "nose", "sqz", "size", "walls", "slide", "talk", "trate", "loud", "copy", "dyn", "drive", "breath", "lows", "wide", "mix", "gain"}; return K[i]; }
    static double def(int i) { static const double V[kN] = {15, 90, 60, 0, 0, 0, 16.9, 15, 40, 0, 1, 0, 0, 0, 20, 10, 60, 20, 100, 0}; return V[i]; }

    // the top is taken off before the tube's clock reads the sound: an elliptic low-pass of eighth order, flat within .1 dB, 84 dB down half as far up again
    struct Top {
        double s[4][2][2] = {};
        struct C { double g[4], a1[4], a2[4], a3[4], k[4], h[4]; };
        static C at(double fc, double sr) {
            static const double W[4] = {.46210670, .72496776, .93179904, 1.02884111}, Q[4] = {.59497138, 1.28237861, 3.02905131, 10.95145016}, Z[4] = {6.56889484, 2.40573411, 1.70070783, 1.49748293}; C c; const double t = std::tan(3.14159265358979 * fc / sr);
            for (int i = 0; i < 4; i++) { c.g[i] = t * W[i]; c.k[i] = 1 / Q[i]; c.a1[i] = 1 / (1 + c.g[i] * (c.g[i] + c.k[i])); c.a2[i] = c.g[i] * c.a1[i]; c.a3[i] = c.g[i] * c.a2[i]; c.h[i] = W[i] * W[i] / (Z[i] * Z[i]); } return c;
        }
        double tick(const C& c, int ch, double x) { for (int i = 0; i < 4; i++) { double* q = s[i][ch]; const double v3 = x - q[1], v1 = c.a1[i] * q[0] + c.a2[i] * v3, v2 = q[1] + c.a2[i] * q[0] + c.a3[i] * v3; q[0] = 2 * v1 - q[0]; q[1] = 2 * v2 - q[1]; x = v2 + c.h[i] * (x - c.k[i] * v1 - v2); } return x; }
    } top; Top::C topC;
    // the soft curve of one side
    struct Push { dsp::Os24 os; double x1 = 0, F1 = 1; } push[2]; double pushA = 0, pushG = 1, pushAT = 0, pushGT = 1; int over = 4;

    // a tube with its two filters and the ring its sound is read from; two of them, so that a much longer throat (more pieces) can take over softly
    struct Side { tract::Tube tube; dsp::Half up, down; float ring[RN] = {}; float lp = 0, hp = 0; };
    struct Pipe { Side s[2]; int sect = tract::NS; long made = 0; double at = 0, inc = 0, dInc = 0; double T[RN] = {}; std::array<double, 9> shape{}; double cm = 0; int same = 0; bool on = false; } pipe[2];

    RenderContext& c; double sr; int ct, reads, late, now = 0, left = 0; double fade = 1, fadeStep, part; long n0 = 0;
    double v[kN], t[kN]; bool first = true; int word = 0; bool once = false, onHit = false; double wordB = 1;
    tract::Limbs limbs; tract::SingerEar ear; tract::Mouth copyAt; double copyLoud = 0, copyHiss = 0;
    float in[2][RN] = {}, dryIn[2][RN] = {}; uint32_t rnd = 0x9e3779b9u, seed = 7;
    double envF = 0, envS = 0, envA = 0, sinceHit = 1e9, hush = 0, ownX = 0, x = 0, comp = 1, compT = 1, dynG = 1, lastEnv = 0, air = 0; int compAt = 0; double size = 16.9;
    float shown[12] = {}; uint32_t seqNo = 0; long say = 0; double peak = 0;

    // the two reads and the way through a man's throat: the dry sound meets the wet one there
    static int readsAt(double sr) { return 17 + (int)std::ceil(24 * sr / 44100 * 1.35); }
    static int filtersAt(double sr) { return sr > 65000 ? 12 : 9; }   // the most the curve's and the top's filters may hold the sound back
    static int lateAt(double sr) { return readsAt(sr) + filtersAt(sr) + (int)std::lround(.00055 * sr); }
    explicit Throat(RenderContext& cx) : c(cx), sr(cx.sampleRate), ct(sr > 130000 ? 128 : sr > 65000 ? 64 : 32), reads(readsAt(sr)), late(lateAt(sr)), fadeStep(1 / (.02 * sr)), part(.00055 * sr - std::lround(.00055 * sr)) {
        (void)dsp::WideKernel::get(); ear.make(sr); topC = Top::at(.4 * sr, sr); for (int i = 0; i < kN; i++) v[i] = t[i] = def(i);
    }
    void read() {
        for (int i = 0; i < kN; i++) { const double q = p.nnNum(key(i), def(i)); t[i] = std::isfinite(q) ? q : def(i); }
        int n; const tract::Word* W = tract::words(n); const std::string s = p.orStr("word", "yeah"); for (int i = 0; i < n; i++) if (s == W[i].id) word = i;
        once = p.is("once", "once"); onHit = p.is("start", "hits");
        const std::string b = p.orStr("tsync", "1"); static const char* const K[] = {"off", "4", "2", "1", "1/2", "1/4", "1/8", "1/16"}; static const double Bt[] = {0, 16, 8, 4, 2, 1, .5, .25}; for (int i = 0; i < 8; i++) if (b == K[i]) wordB = Bt[i];
        const JValue& sq = p.at("_sq"); over = sq.t == JValue::String && (sq.s == "classic" || sq.s == "eco") ? 2 : 4;
        if (first) for (int i = 0; i < kN; i++) v[i] = t[i];
    }
    void set(const JValue& np) override { Processor::set(np); read(); }
    int lookAhead() const override { return late; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 3; }
    // the tube's clock gets slower as it gets longer: with more pieces it goes on carrying all that can be heard (its work grows with their square)
    static int pieces(double cm) { return cm > 22.3 ? tract::NS * 2 : cm > 15.3 ? 64 : tract::NS; }

    void start(Pipe& q, int sections) { q.sect = sections; q.same = 0; q.shape.fill(-1); q.made = 0; q.at = 0; q.inc = q.dInc = 0; q.on = true; for (double& d : q.T) d = 0; for (Side& s : q.s) { s.tube.begin(sections); s.up.reset(); s.down.reset(); std::memset(s.ring, 0, sizeof s.ring); s.lp = s.hp = 0; } }

    double hissA = 0; float br = 0;

    // where the mouth goes in the next piece, and the tubes' shapes for it
    void tick(double beat, bool plays) {
        const double dt = ct / sr, k = std::exp(-dt / .012); for (int i = 0; i < kN; i++) { v[i] = t[i] + (v[i] - t[i]) * k; if (std::fabs(v[i] - t[i]) < 1e-9) v[i] = t[i]; }
        // a hit: the quick level well above the slow one
        const bool hit = envF > 1.8 * envS + 1e-3 && envF > lastEnv * 1.02 && sinceHit > .06; lastEnv = envF; sinceHit = hit ? 0 : sinceHit + dt; if (hit) seed = seed * 16807u + 1;
        const double sec = wordB > 0 ? wordB * 60 / (double(c.bpm) > 1 ? double(c.bpm) : 120) : std::max(.05, v[TRATE]);
        if (onHit) x = sinceHit / sec; else if (plays && wordB > 0) x = beat / wordB + 1e-7; else x += dt / sec;
        double sx = x; if (once && onHit) sx = std::min(sx, .7999); if (x > 1e6) x = 0;
        tract::Mouth to; to.front = v[FRONT] / 100; to.open = v[OPEN] / 100; to.lips = v[LIPS] / 100; to.tip = v[TIP] / 100; to.nose = v[NOSE] / 100; to.squeeze = v[SQZ] / 100; double vo = 1;
        auto mixTo = [](double& a, double b, double q) { a += (b - a) * q; };
        if (const double q = v[TALK] / 100; q > 0) { tract::Mouth m; double mv = 1; tract::say(word, std::max(0., sx), onHit ? seed : 7, m, mv); mixTo(to.front, m.front, q); mixTo(to.open, m.open, q); mixTo(to.lips, m.lips, q); to.tip = std::max(to.tip, m.tip * q); to.nose = std::max(to.nose, m.nose * q); vo = 1 + (mv - 1) * q; }
        if (const double q = v[HITS] / 100; q != 0) { const double e = tract::ease(-42, -9, 20 * std::log10(envA + 1e-9)); if (q > 0) { mixTo(to.open, e, q); mixTo(to.lips, .12 + .6 * e, q); } else { mixTo(to.open, 1 - e, -q); mixTo(to.lips, .72 - .6 * e, -q); } }
        double slow = .1 + 1.8 * std::pow(v[SLIDE] / 100, 1.5) * 1.6;
        const double cp = v[COPY] / 100; if (cp > 0) { mixTo(to.front, copyAt.front, cp); mixTo(to.open, copyAt.open, cp); mixTo(to.lips, copyAt.lips, cp); mixTo(to.squeeze, copyAt.squeeze, cp); to.tip *= 1 - cp; slow += (.16 - slow) * cp; }
        limbs.go(to, vo, slow, dt);
        const double sz = std::min(60., std::max(4., v[SIZE] * std::pow(ear.longer, cp * .9))); size += (sz - size) * (1 - std::exp(-dt / .02));
        air = limbs.voice < 1 ? 1 - limbs.voice : 0; air = std::max(air, cp * copyHiss);
        // more pieces for a long throat: a second tube takes over in 20 ms
        const int more = pieces(size), want = more < pipe[now].sect ? std::min(pipe[now].sect, pieces(size * 1.06)) : more; if (want != pipe[now].sect && fade >= 1) { now ^= 1; start(pipe[now], want); fade = 0; }
        const std::array<double, 9> shapeNow = {limbs.at.front, limbs.at.open, limbs.at.lips, limbs.at.tip, limbs.at.nose, limbs.at.squeeze, size, v[WIDE], v[WALLS]};
        for (Pipe& q : pipe) if (q.on) {
            bool like = true; for (size_t i = 0; i < 9; i++) like &= std::fabs(shapeNow[i] - q.shape[i]) < 1e-5;
            if (!like) { q.shape = shapeNow; q.same = 0; } else if (q.same < 9) q.same++;
            const bool still = q.same >= 9 && !(q.s[0].tube.nose && limbs.at.nose < 1e-3);   // nothing moves: the tubes are as they should be
            if (still) { q.dInc = 0; for (Side& a : q.s) a.tube.hold(); }
            else {
                double w[tract::MAXS]; const double len = tract::widths(limbs.at, w, q.sect), cm = q.cm = size * len, wd = v[WIDE] / 100 * .035, r = tract::rateOf(q.sect) * tract::kCm / cm / 2 / sr;
                const double di = q.inc == 0 ? 0 : (r - q.inc) / ct; if (q.inc == 0) q.inc = r; q.dInc = di;
                for (int s = 0; s < 2; s++) {   // the right throat is a little wider at the back and narrower in front than the left: the two never part in time
                    double ws[tract::MAXS]; const double e = (s ? 1 : -1) * wd * 3; for (int i = 0; i < q.sect; i++) ws[i] = w[i] * (1 + e * std::sin(6.283185307179586 * 2 * (i + .5) / q.sect) * .5); q.s[s].tube.shape(ws, limbs.at.nose, v[WALLS] / 100, (int)std::ceil(2 * r * ct));
                }
            }
            if (&q == &pipe[now]) {
                const double A = q.s[0].tube.narrowA, tight = std::min(1., std::max(0., (.13 - A) / .08)) * std::min(1., std::max(0., (A - .008) / .03)); hissA = tight * tight * std::max(air, .5 * std::sqrt(v[BREATH] / 100));
                if (!still && --compAt <= 0) {   // how loud this shape is for music (as much in every octave), 100 Hz to 7 kHz
                    compAt = 6; static const auto hz = [] { std::array<double, FH> a; for (int i = 0; i < FH; i++) a[(size_t)i] = 90 * std::pow(1.175, i); return a; }(); double h[FH], w2[tract::NS / 2], sum = 0; tract::widths(limbs.at, w2, tract::NS / 2);
                    tract::response(w2, tract::NS / 2, q.cm, v[WALLS] / 100, hz.data(), h, FH); for (double y : h) sum += y * y;
                    if (limbs.at.nose > .02) sum += FH * .15 * limbs.at.nose; compT = std::min(4.5, .86 * std::pow(sum / FH, -.42)); if (first) comp = compT;
                }
            }
        }
        comp += (compT - comp) * (1 - std::exp(-dt / (compT < comp ? .0015 : limbs.at.lips < .2 ? .25 : .03)));   // a mouth that opens is not still turned up, and the b in a word is a silence
        const double want2 = cp * v[DYN] / 100; dynTo = want2 > 0 ? 1 + (std::min(2., copyLoud / .11) - 1) * want2 : 1;
        const double dv = v[DRIVE] / 100; pushAT = std::pow(40., dv) - 1; pushGT = std::pow(1 + pushAT, .42); if (first) { pushA = pushAT; pushG = pushGT; }
        const double ring = pipe[now].inc > 0 ? pipe[now].inc * sr : sr; topC = Top::at(std::min(std::min(.43 * sr, 20000.), .42 * ring), sr); br = (float)(std::pow(v[BREATH] / 100, 1.5) * .8);
        // what the filters hold back, in samples, is taken off, so that the wet sound meets the dry one at the same moment at every rate
        double held = over == 2 ? 4.51 : 5.49; for (int i = 0; i < 4; i++) held += topC.k[i] / (2 * topC.g[i]);
        const double to2 = reads - 17 + filtersAt(sr) - held - part; if (first) ago = to2; dAgo = (to2 - ago) / ct;
    }
    double dynTo = 1, ago = 0, dAgo = 0;   // ago: how many samples back the tube's sound is read

    // one frame of the tube's own clock at half its rate, both sides: `tm` is when it is, in frames of the song counted back from the newest input
    void frame(Pipe& q, int wAt, double behind, double sizeRate) {
        const auto& K = dsp::WideKernel::get(); const float nz = (float)std::sqrt(sizeRate * 2 * sr / 90600); const double lpC = 1 - std::exp(-6.2831853 * 7000 / (sizeRate * 2 * sr)), hpC = 1 - std::exp(-6.2831853 * 350 / (sizeRate * 2 * sr));
        rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; const float n1 = (float)(int32_t)rnd * 4.6566e-10f; rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; const float n2 = (float)(int32_t)rnd * 4.6566e-10f;
        q.made++;
        for (int s = 0; s < 2; s++) {
            Side& a = q.s[s]; const double u = K.read(in[s], RN - 1, wAt, behind); double o[2]; a.up.up(u, o[0], o[1]); float y[2];
            const float no[2] = {s ? n2 : n1, s ? n1 : -n2}, e = (float)envA * 1.2f, br2 = br + (float)air * .5f;
            for (int j = 0; j < 2; j++) {
                a.lp += (no[j] - a.lp) * (float)lpC; a.hp += (a.lp - a.hp) * (float)hpC; const float wind = (a.lp - a.hp) * nz * e;
                y[j] = a.tube.step((float)o[j] * (float)(1 - .92 * air) + wind * br2, .95f, (float)hissA * wind);
            }
            a.ring[q.made & (RN - 1)] = (float)a.down.down(y[0], y[1]);
        }
    }
    // x / sqrt(1 + (a x)^2), averaged over the way from the last sample to this one
    double soft(int s, double x) {
        Push& q = push[s]; double o[4]; q.os.up(over, x, o); const double a = std::max(1e-3, pushA), a2 = a * a;
        for (int i = 0; i < over; i++) { const double X = o[i], F = std::sqrt(1 + a2 * X * X), F1 = std::sqrt(1 + a2 * q.x1 * q.x1); o[i] = pushG * (X + q.x1) / (F + F1); q.x1 = X; }   // (F - F1) / (a2 (X - x1)), without the difference of two like numbers
        return q.os.down(over, o);
    }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        const double bpm = double(c.bpm) > 1 ? double(c.bpm) : 120, bpf = bpm / 60 / sr, beat0 = double(c.beat0) + (winStart + winOff) * bpf; const bool plays = RenderContext::rolling();
        if (first) { read(); size = v[SIZE]; envF = envS = envA = 0; start(pipe[0], pieces(size)); pipe[1].on = false; now = 0; fade = 1; mixV = t[MIX] / 100; outV = std::pow(10., t[OUT] / 20); lowV = t[LOWS] / 100; lowG = std::tan(3.14159265 * 150 / sr); }
        const float *kl = keyL ? keyL + keyPos : nullptr, *kr = keyR ? keyR + keyPos : nullptr; const double aF = 1 - std::exp(-1 / (.002 * sr)), rF = 1 - std::exp(-1 / (.03 * sr)), aS = 1 - std::exp(-1 / (.09 * sr)), kA = 1 - std::exp(-1 / (.006 * sr)), rA = 1 - std::exp(-1 / (.07 * sr)), kG = 1 - std::exp(-1 / (.008 * sr));
        const auto& K = dsp::WideKernel::get(); const double topIn = std::exp(-1 / (.5 * sr)), topOut = std::exp(-1 / (.06 * sr)), giveDown = 1 - std::exp(-1 / (.0012 * sr)), giveUp = 1 - std::exp(-1 / (.08 * sr));
        for (int i = 0; i < n; i++) {
            if (left-- <= 0) { tick(beat0 + i * bpf, plays); left = ct - 1; if (first) { compV = comp; dynG = dynTo; } first = false; }
            const int w = (int)(n0 & (RN - 1)); const double l = L[i], r = R[i]; dryIn[0][w] = (float)l; dryIn[1][w] = (float)r; pushA += (pushAT - pushA) * kG; pushG += (pushGT - pushG) * kG;
            in[0][w] = (float)top.tick(topC, 0, soft(0, l)); in[1][w] = (float)top.tick(topC, 1, soft(1, r));
            const double lv = std::max(std::fabs(l), std::fabs(r)); envF += (lv - envF) * (lv > envF ? aF : rF); envS += (lv - envS) * aS; envA += (lv - envA) * (lv > envA ? kA : rA);
            if (v[COPY] > 0 || t[COPY] > 0) if (ear.push(kl ? .5 * ((double)kl[i] + (kr ? kr[i] : kl[i])) : .5 * (l + r))) { copyAt = ear.at; copyLoud = ear.speaks ? ear.loud : 0; copyHiss = ear.speaks ? ear.hiss : 0; }
            double s[2] = {0, 0}; ago += dAgo;
            for (int q = 0; q < 2; q++) if (Pipe& P = pipe[q]; P.on) {
                // the clock: how many frames the tube has gone through by now, and where it was `late` minus the read's own length ago
                P.inc += P.dInc; P.at += P.inc; P.T[w] = P.at;
                while (P.made + 1 <= P.at) frame(P, w, 17 + (P.at - (double)(P.made + 1)) / P.inc, P.inc);
                const int back = (int)ago; const double backU = ago - back;
                const double t0 = P.T[(n0 - back) & (RN - 1)], t1 = P.T[(n0 - back - 1) & (RN - 1)], pos = t0 + (t1 - t0) * backU, d = (double)P.made - pos; double g = q == now ? fade : 1 - fade; g = g * g * (3 - 2 * g);
                if (g > 0 && d >= 16 && d < RN - 40) for (int j = 0; j < 2; j++) s[j] += g * K.read(P.s[j].ring, RN - 1, (int)(P.made & (RN - 1)), d);
            }
            if (fade < 1) { fade = std::min(1., fade + fadeStep); if (fade >= 1) pipe[now ^ 1].on = false; }
            dynG += (dynTo - dynG) * kG; mixV += (t[MIX] / 100 - mixV) * kG; outV += (std::pow(10., t[OUT] / 20) - outV) * kG; compV += (comp - compV) * kG;
            lowV += (t[LOWS] / 100 - lowV) * kG;
            const int dw = (int)((n0 - late) & (RN - 1)); 
            // a tone that meets the mouth's own is up to 20 dB louder than the rest: the mouth gives way, and nothing comes out more than 6 dB over what goes in
            inTop = std::max(lv, inTop * topIn); outTop = std::max(std::max(std::fabs(s[0]), std::fabs(s[1])) * compV, outTop * topOut);
            const double may = outTop > 2 * inTop && inTop > 1e-6 ? 2 * inTop / outTop : 1; give += (may - give) * (may < give ? giveDown : giveUp);
            const double lev = compV * dynG * outV * give;
            for (int j = 0; j < 2; j++) {
                const double d = dryIn[j][dw]; double y = s[j] * lev, z = d * outV - y;   // under 150 Hz: the sound itself in place of what the throat left of it
                { const double a = 1 / (1 + lowG * (lowG + 1.4142136)), v3 = z - low[j][1], v1 = a * (low[j][0] + lowG * v3), v2 = low[j][1] + lowG * v1; low[j][0] = 2 * v1 - low[j][0]; low[j][1] = 2 * v2 - low[j][1]; z = v2; }
                y += lowV * z; const double o = d + (y - d) * mixV; (j ? oR : oL)[i] = (float)(t[MIX] <= 0 && mixV < 1e-6 ? d : o);
            }
            peak = std::max(peak * .9997, std::max(std::fabs(s[0]), std::fabs(s[1])) * compV); n0++;
        }
        if ((say -= n) <= 0) {
            say = (long)(sr / 40); const tract::Mouth& m = limbs.at; const float q[11] = {(float)peak, (float)m.front, (float)m.open, (float)m.lips, (float)m.tip, (float)m.nose, (float)m.squeeze, (float)size, 0, (float)(1 - air), (float)(v[COPY] > 0 ? (ear.speaks ? 1 : .5) : 0)}; std::memcpy(shown, q, sizeof q); seqNo++;
        }
    }
    double inTop = 0, outTop = 0, give = 1, mixV = 1, outV = 1, compV = 1, lowV = 0, lowG = 0, low[2][2] = {};
    int drRead(float* o, uint32_t& seq) const override { if (!seqNo) return 0; seq = seqNo; std::memcpy(o, shown, sizeof(float) * 11); return 11; }
    void flushTiny() override { ear.flushTiny(); z(envF); z(envS); z(envA); z(peak); z(inTop); z(outTop); for (auto& a : low) for (double& q : a) z(q); for (Push& q : push) q.os.flushAll(); for (auto& a : top.s) for (auto& b : a) for (double& q : b) z(q); for (Pipe& q : pipe) for (Side& s : q.s) { s.up.flushAll(); s.down.flushAll(); } }
};

}  // namespace thrtfx
}  // namespace al
