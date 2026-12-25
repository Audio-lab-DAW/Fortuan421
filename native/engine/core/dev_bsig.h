// Bad Signal ('bsig', 25 Dec 2026): a broken connection in five parts, one after the other, each doing what the real one does.
//
//   Squeeze     a transform codec with too few bits (poor_codec.h), 128 kbit/s down to 6.
//   Crush       five bad converters at a clock of their own (bad_bits.h). `hop` lets the clock jump on the sixteenths, `flips` turns
//               a bit round for a sixteenth now and then, `comes` says when the crusher is heard: always, on hits, after hits,
//               on the off-beats, or on some sixteenths by luck. Everything below `low` stays clean.
//   Lost        packets of 20 ms go missing, now and then two or three in a row. The gap is filled as phones fill it: the last
//               swing of the voice is repeated, after 10 ms the last two, after 20 ms the last three, and it fades until 60 ms.
//   Jump        the laser slips back one turn of the disc, 130 to 210 ms, and plays it again, one to six times, with the small
//               tick a player leaves after its error correction. Then the music is back where it would have been.
//   Reception   a station that fades: the sides are lost first, then the highs and the lows, a second path combs the sound, and a
//               little noise shaped like FM's comes up (more of it the higher, taken back by the receiver's treble cut), with
//               pops when the station is nearly gone. 100 = perfect.
//
//   When        faults anywhere, or on the beat: a gap then begins on that note value, and a jump goes back to the beat itself, so
//               the hit on it is what comes again, until the next beat. `turn`: one turn of the disc, or a note value.
//   Chance      from the song's place and `seed` alone, so an export is what was heard.
//   Hold still  `hold`: 0 = off, else the number of a bar (1 to 64, counted round): every bar has that bar's faults.
//
// With all five at rest the output is the input, late by the codec's window (21 ms) and the crusher's (1.3 ms), which is reported.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../../dsp/al_smooth.h"
#include "device.h"
#include "bad_bits.h"
#include "poor_codec.h"
#include "tape_read.h"

namespace al {
namespace bsig {

inline uint32_t mixed(uint32_t a, uint32_t b, uint32_t c) {
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
}
inline double chance(uint32_t h) { return (h >> 8) * (1.0 / 16777216); }
inline double soft(double x) { return x * x * (3 - 2 * x); }

struct BadSignal : Processor {
    static constexpr int kBars = 64;
    RenderContext& c; double sr;
    poor::Codec codec; int M; tape::Ring in, line, air;   // what comes in; after the codec; after the gaps
    std::vector<float> outL, outR; int at = 0, warm = 0;                     // the codec's last block
    dsp::Smoother mix, coded, recep, sharp; double sq = 0, lost = 0, jump = 0; uint32_t seed = 1; int hold = 0; double grid = 0, turnB = 0; bool first = true;

    // the crusher
    bits::Crusher crush; dsp::Smoother crushed; std::vector<float> ringL, ringR; size_t ra = 0; double clock = 8000, hop = 0, flips = 0, low = 150, gate = 1, gateK; int comes = 0; long long sixth = INT64_MIN; double slotClock = 8000; int slotFlip = -1; bool slotOn = false; float dirt = 0; bool resting = true;
    // a gap
    struct Gap { bool on = false; double until = 0; int n = 0, period = 1, swings = 1, next = 1, idx = 0, len = 1, look = 1; std::vector<float> l, r; double g = 0; } gap;
    long long pktAt = INT64_MIN;
    // a jump
    double jFrom = 0, jTo = 0, jTurn = 0; long long jSlot = INT64_MIN; int turn = -1, turns = 0; double d0 = 0, d1 = 0, jx = 1, jdx = 1, like = 0; double tick = 0, tickPh = 0, tickAmp = 0;
    // the air
    uint32_t rnd = 1; double ls = 0, env = 0, popAmp = 0, popD; long long rndAt = INT64_MIN;
    struct Two { double a = 0, b = 0; } lpL, lpR, hpL, hpR; double nzL = 0, nzR = 0, deL = 0, deR = 0, deA, hissG;
    double lpG = 0, lpA = 0, hpG = 0, hpA = 1, thin = 0, tThin = 0, side = 1, sig = 1, noise = 0, combD = 20, combM = 0, tSide = 1, tSig = 1, tNoise = 0, tComb = 20, tCombM = 0; int airIn = 0;
    double strength = 1, lastBeat = -1e300;

    explicit BadSignal(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        codec.make(sr); M = codec.M; crush.make(sr); ringL.assign((size_t)crush.late, 0.f); ringR = ringL; gateK = 1 - std::exp(-1 / (.0025 * sr)); in.make(4 * M + 256); line.make(2.2 * sr); air.make(.01 * sr + 256);
        outL.assign((size_t)M, 0.f); outR.assign((size_t)M, 0.f);
        gap.l.assign((size_t)(.085 * sr) + 8, 0.f); gap.r = gap.l;
        for (auto* q : {&mix, &coded, &recep, &crushed}) q->setTime(12, sr);
        sharp.setTime(20, sr); deA = 1 - std::exp(-2 * M_PI * 3183 / sr); popD = std::pow(.55, 48000 / sr); hissG = .75 * std::pow(sr / 48000, 1.5);
        dsp::FracKernel::get();
    }
    int lookAhead() const override { return codec.late() + crush.late; }
    double tailSleepSec() const override { return 3; }
    void read() {
        auto num = [&](const char* k, double d) { const double v = p.nnNum(k, d); return std::isfinite(v) ? v : d; };
        auto part = [&](const char* k, double d) { return tape::clamp(num(k, d) / 100, 0, 1); };
        sq = part("squeeze", 60); lost = part("lost", 25); jump = part("jump", 20); recep.set(part("recep", 85)); mix.set(part("mix", 100));
        coded.set(sq > 0 ? 1 : 0); seed = (uint32_t)std::lround(tape::clamp(num("seed", 1), 1, 99)); hold = (int)std::lround(tape::clamp(num("hold", 0), 0, kBars));
        const std::string w = p.orStr("when", "free"); grid = w == "1/16" ? .25 : w == "1/8" ? .5 : w == "1/4" ? 1 : 0;
        const std::string t = p.orStr("turn", "disc"); const double tb = t == "1/32" ? .125 : t == "1/16" ? .25 : t == "1/8" ? .5 : 0; if (tb != turnB) { turnB = tb; jSlot = INT64_MIN; }
        crush.amount = part("crush", 0); crushed.set(crush.amount > 0 ? 1 : 0); clock = tape::clamp(num("clock", 8000), 500, 24000); hop = part("hop", 0); flips = part("flips", 0); crush.ride = part("ride", 50); low = tape::clamp(num("low", 150), 20, 1000);
        auto pick = [&](const char* k, std::initializer_list<const char*> l) { const std::string v = p.orStr(k, *l.begin()); int i = 0; for (const char* q : l) { if (v == q) return i; i++; } return 0; };
        crush.kind = pick("kind", {"stairs", "phone", "cart", "onebit", "wrong"}); crush.dith = pick("dith", {"plain", "noise", "up", "pattern"}); crush.edge = pick("edge", {"soft", "steps", "fold"}); comes = pick("comes", {"always", "hits", "after", "off", "luck"}); sixth = INT64_MIN;
        if (first) for (auto* q : {&mix, &coded, &recep, &crushed}) q->snap(q->target);
    }
    void set(const JValue& np) override { Processor::set(np); read(); }
    double bpm() const { return double(c.bpm) > 1 ? double(c.bpm) : 120; }

    // ---- the song's place, and chance that belongs to it
    uint32_t barOf(double beat) const { if (hold > 0) return (uint32_t)(hold - 1); const long long b = (long long)std::floor(beat / 4 + 2e-8); return (uint32_t)(((b % kBars) + kBars) % kBars); }
    static double inBar(double beat) { return beat - 4 * std::floor(beat / 4); }
    uint32_t luck(double beat, uint32_t what, uint32_t i) const { return mixed(seed * 131u + what, barOf(beat), i); }
    // a slow line through the song: `per` turns a bar, 0 to 1. In a held bar it closes on itself
    double wander(double beat, uint32_t what, int per) const {
        const double u = inBar(beat) / 4 * per, f = std::floor(u); const int i = (int)f;
        const double a = chance(luck(beat, what, (uint32_t)i)), b = i + 1 < per ? chance(luck(beat, what, (uint32_t)i + 1)) : chance(luck(beat + 4, what, 0));
        return a + (b - a) * soft(u - f);
    }

    // ---- Squeeze
    void block() {
        const double rate = 128 * std::pow(6.0 / 128, sq), cut = std::min(16000.0, 5600 * std::pow(rate / 32, .7));
        codec.block([&](int i, float& l, float& r) { l = in.backL(2 * M - 1 - i); r = in.backR(2 * M - 1 - i); }, [&] { codec.squeeze(rate, cut); }, outL.data(), outR.data());
    }
    // ---- Crush: what belongs to the sixteenth that sounds
    bool lucky(double beat, uint32_t i) const { return chance(luck(beat, 54, i)) < .42; }
    void slot(double beat) {
        const uint32_t i = (uint32_t)(inBar(beat + 1e-7) * 4); static constexpr double kHop[8] = {1, .5, 2, 1, .667, 1.5, .333, .75};
        slotClock = clock * (chance(luck(beat, 51, i)) < hop ? kHop[(int)(7.999 * chance(luck(beat, 52, i)))] : 1);
        const uint32_t h = luck(beat, 53, i); slotFlip = chance(h) < .8 * flips ? 3 + (int)(2.999 * chance(h * 7u + 1)) : -1;
        slotOn = comes != 3 && comes != 4 ? true : comes == 3 ? (i & 3) >= 2 : lucky(beat, i); crush.rnd = luck(beat, 55, i) | 1u;
    }
    // ---- Lost: which 20 ms are gone, and what stands in for them
    bool gone(double beat, double pb) const {
        if (lost <= 0) return false;
        if (grid > 0) {
            const double u = inBar(beat + 1e-7) / grid, f = std::floor(u); const uint32_t h = luck(beat, 11, (uint32_t)f);
            return chance(h) < .7 * lost && (u - f) * grid < std::min(grid, (.02 + .04 * std::floor(3 * chance(h * 7u + 1)) * (.3 + lost)) * bpm() / 60);
        }
        const int k = (int)std::floor(inBar(beat + 1e-7) / pb);
        for (int j = 0; j < 3; j++) { if (k - j < 0) break; const uint32_t h = luck(beat, 11, (uint32_t)(k - j)); if (chance(h) < .02 * std::min(1.0, 8 * lost) + .45 * lost * lost && (int)(3.999 * chance(h * 7u + 1) * (.25 + .75 * lost)) >= j) return true; }
        return false;
    }
    void gapBegins() {      // how long is a swing now? 2.5 to 25 ms (phones stop at 15, and a bass would click), by the best match of the last 15 ms with what was before
        const int a = (int)(.0025 * sr), b = (int)(.025 * sr), n = (int)(.015 * sr), st = std::max(1, (int)(sr / 12000));
        double best = -2; int P = b; auto fit = [&](int d, int step) { double xy = 0, yy = 1e-9; for (int i = 0; i < n; i += step) { const double x = line.backL(i) + line.backR(i), y = line.backL(i + d) + line.backR(i + d); xy += x * y; yy += y * y; } return xy / std::sqrt(yy); };
        for (int d = a; d <= b; d += st) { const double v = fit(d, 2 * st); if (v > best * (best > 0 ? 1.03 : 1)) { best = v; P = d; } }
        best = fit(P, st); for (int way : {1, -1}) for (int d = P + way; d >= a && d <= b; d += way) { const double v = fit(d, st); if (v <= best) break; best = v; P = d; }   // up to the top of the hill
        gap.period = P; gap.look = P / 4; gap.len = std::min((int)gap.l.size() - 1, 3 * P + gap.look);
        for (int i = 0; i < gap.len; i++) { gap.l[(size_t)i] = line.backL(gap.len - 1 - i); gap.r[(size_t)i] = line.backR(gap.len - 1 - i); }   // the oldest first
        gap.on = true; gap.n = 0; gap.swings = gap.next = 1; gap.idx = 0;
    }
    void gapSound(double& l, double& r) {
        const int ms10 = (int)(.010 * sr), P = gap.period, S = gap.swings * P;
        // idx runs over the last S frames; over its last quarter swing it goes over into the frames before the first one of the next round
        const int base = gap.len - S; auto get = [&](int i, double& a, double& b) { const size_t q = (size_t)std::clamp(base + i, 0, gap.len - 1); a = gap.l[q]; b = gap.r[q]; };
        get(gap.idx, l, r);
        const int left = S - gap.idx; if (left <= gap.look) {
            double a, b; if (left == gap.look) gap.next = std::min(gap.swings + 1, gap.n > 2 * ms10 ? 3 : gap.n > ms10 ? 2 : 1);
            const size_t q = (size_t)std::max(0, gap.len - gap.next * P - left); a = gap.l[q]; b = gap.r[q]; const double x = soft(1 - (double)left / (gap.look + 1)); l += x * (a - l); r += x * (b - r); }
        const double t = (double)gap.n / ms10, g = t < 1 ? 1 : std::max(0.0, 1 - (t - 1) / 5); l *= g; r *= g;
        gap.n++;
        if (++gap.idx >= S) { gap.idx = 0; gap.swings = gap.next; }
    }
    // ---- Jump: at most one in two beats
    void jumpPlan(double beat) {
        const long long s = (long long)std::floor(beat / 2 + 1e-7); jSlot = s; jFrom = jTo = 0; turns = 0;
        const uint32_t h = luck(beat, 23, (uint32_t)(inBar(beat + 1e-7) / 2)); if (jump <= 0 || chance(h) >= std::min(1.0, 1.15 * jump)) return;
        const double at = s * 2.0, spb = 60 / bpm();
        double T = turnB, o;
        if (T <= 0 && grid > 0) { T = .25; while (T * spb > .21) T *= .5; while (T * spb < .105) T *= 2; }
        else if (T <= 0) T = (.13 + .08 * chance(h * 3u + 1)) / spb;
        if (grid > 0) { o = (chance(h * 5u + 3) < .5 ? 0 : 1) + T; turns = std::max(1, (int)std::lround(1 / T) - 1); if (chance(h * 9u + 5) < .35) turns = std::max(1, turns / 2); }
        else { o = 1.1 * chance(h * 5u + 3); turns = std::min(1 + (int)(chance(h * 9u + 5) * (1.5 + 5 * jump)), (int)std::floor((1.98 - o) / T)); }
        if (turns < 1) return;
        jFrom = at + o; jTo = jFrom + turns * T; jTurn = T;
    }
    void splice(double to, bool ticks) {
        d0 = d1; d1 = to; jx = 0; jdx = 1 / (.0025 * sr); like = tape::likeness(line, std::max(0.0, d0), std::max(0.0, d1), (int)(.004 * sr));
        if (ticks) { tick = 1; tickPh = 0; tickAmp = .1 * std::min(env, 1.0); }
    }
    double hiss() { rnd ^= rnd << 13; rnd ^= rnd >> 17; rnd ^= rnd << 5; return (int32_t)rnd * (1.0 / 2147483648.0); }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (first) { read(); first = false; tSide = side = 1; }
        const double bpf = bpm() / 60 / sr, begin = double(c.beat0) + (winStart + winOff) * bpf, pb = .02 * bpm() / 60; const int late = 2 * M + crush.late, own = 2 * M;
        if (std::fabs(begin - lastBeat) > .02) { jSlot = sixth = INT64_MIN; pktAt = INT64_MIN; }
        lastBeat = begin + n * bpf;
        const double up = 1 - std::exp(-1 / (.003 * sr)), dn = 1 - std::exp(-1 / (.5 * sr)), glide = 1 - std::exp(-1 / (.012 * sr)), tickW = 2 * M_PI * 2600 / sr, tickD = std::exp(-1 / (.0005 * sr));
        for (int i = 0; i < n; i++) {
            const float il = L[i], ir = R[i]; in.push(il, ir); const double beat = begin + (i - late) * bpf;      // what is heard now went in then
            // the codec works a block at a time; with Squeeze at 0 it sleeps
            const double cx = coded.tick(); const bool works = cx > 0 || coded.target > 0;
            const double dl = in.backL(late), dr = in.backR(late); double l = in.backL(own), r = in.backR(own);
            if (works && warm >= 2) { l += cx * (outL[(size_t)at] - l); r += cx * (outR[(size_t)at] - r); }
            else if (works) coded.v = 0;   // it has to hear two blocks first
            if (++at >= M) { at = 0; if (works) { if (!warm) codec.clear(); block(); if (warm < 2) warm++; } else warm = 0; }

            // Crush works on the frame that is not heard yet
            { const double nl = l, nr = r; l = ringL[ra]; r = ringR[ra]; ringL[ra] = (float)nl; ringR[ra] = (float)nr; if (++ra >= ringL.size()) ra = 0;
              const double k = crushed.tick();
              if (k > 0 || crushed.target > 0) {
                  const long long six = (long long)std::floor(beat * 4 + 1e-7); if (six != sixth) { sixth = six; slot(beat); }
                  double a, b; crush.frame(nl, nr, slotClock, low, slotFlip, a, b);
                  const double h = comes == 1 || comes == 2 ? crush.hit() : 0, want = comes == 1 ? h : comes == 2 ? 1 - h : slotOn ? 1 : 0; gate += gateK * (want - gate);
                  l += k * gate * a; r += k * gate * b; dirt = (float)(k * gate); resting = false;
              } else if (!resting) { crush.clear(); resting = true; dirt = 0; } }

            const double lv = std::max(std::fabs(l), std::fabs(r)); env += (lv > env ? up : dn) * (lv - env);
            // Lost
            if (lost > 0 || gap.on) {
                const bool none = gone(beat, pb);
                if (none && !gap.on) gapBegins();             // a new one only when the last one has faded out
                if (gap.on) {
                    gap.g = none ? std::min(1.0, gap.g + 1 / (.0025 * sr)) : std::max(0.0, gap.g - 1 / (.005 * sr));
                    double a, b; gapSound(a, b); const double g = soft(gap.g); l += g * (a - l); r += g * (b - r); if (gap.g <= 0) gap.on = false;
                }
            }
            line.push((float)l, (float)r);
            // Jump
            if ((long long)std::floor(beat / 2 + 1e-7) != jSlot) jumpPlan(beat);
            const int tn = turns > 0 && beat >= jFrom - 1e-7 && beat < jTo - 1e-7 ? (int)std::floor((beat - jFrom) / jTurn + 1e-6) : -1;
            if (tn != turn && jx >= 1) { turn = tn; splice(tn < 0 ? 0 : std::min((tn + 1) * std::round(jTurn / bpf), line.most() - 8), true); }
            if (d1 > 0 || jx < 1) {
                double a, b; line.read(d1, a, b);
                if (jx < 1) { double g0, g1, p0, p1; jx = std::min(1.0, jx + jdx); tape::spliceGains(jx, like, g0, g1); line.read(d0, p0, p1); a = a * g1 + p0 * g0; b = b * g1 + p1 * g0; }
                l = a; r = b;
            }
            if (tick > 1e-4) { const double t = tick * (1 - tick) * 4 * tickAmp * std::sin(tickPh); tickPh += tickW; tick *= tickD; l += t; r += t; }

            // Reception
            const double q = recep.tick();
            if (q < 1 || recep.target < 1 || sig < .9999) {
                if (--airIn <= 0) { airIn = 32; weather(beat, 1 - q); }
                side += glide * (tSide - side); sig += glide * (tSig - sig); noise += .12 * glide * (tNoise - noise); combD += .15 * glide * (tComb - combD); combM += glide * (tCombM - combM);
                const double m = .5 * (l + r), s = .5 * (l - r) * side; l = m + s; r = m - s;
                air.push((float)l, (float)r);
                if (combM > 1e-4) { double a, b; air.read(combD, a, b); const double k = 1 / std::sqrt(1 + combM * combM); l = (l + combM * a) * k; r = (r + combM * b) * k; }
                const double cut = std::exp(sharp.tick()); if (!(airIn & 7)) { lpG = std::tan(M_PI * std::min(cut, .45 * sr) / sr); lpA = 1 / (1 + lpG * (lpG + M_SQRT2)); hpG = std::tan(M_PI * (12 + 150 * thin * thin) / sr); hpA = 1 / (1 + hpG * (hpG + M_SQRT2)); }
                thin += .3 * glide * (tThin - thin);
                // the noise: white, made steeper by FM, taken back above 3.2 kHz by the receiver
                const double n0 = hiss(), n1 = hiss(), na = n0 - nzL, nb = n1 - nzR; nzL = n0; nzR = n1; deL += deA * (na - deL); deR += deA * (nb - deR);
                double pop = 0; if (strength < .25 && chance(rnd) < (.25 - strength) * 200 / sr) popAmp = (rnd & 1 ? 1 : -1) * (.3 + .7 * chance(rnd * 7u)) / std::pow(sr / 48000, 1.5); popAmp *= popD; pop = popAmp * .6;
                const double lvl = noise * env * hissG, nm = .5 * (deL + deR), nw = std::max(side, .15);
                l = l * sig + lvl * (nm + (deL - nm) * nw + pop); r = r * sig + lvl * (nm + (deR - nm) * nw + pop);
                auto lp = [&](Two& z, double x) { const double hp = (x - (M_SQRT2 + lpG) * z.a - z.b) * lpA, bp = lpG * hp + z.a, y = lpG * bp + z.b; z.a = lpG * hp + bp; z.b = lpG * bp + y; return y; };
                l = lp(lpL, l); r = lp(lpR, r);
                auto hp = [&](Two& z, double x) { const double y = (x - (M_SQRT2 + hpG) * z.a - z.b) * hpA, bp = hpG * y + z.a, lo = hpG * bp + z.b; z.a = hpG * y + bp; z.b = hpG * bp + lo; return y; };
                l = hp(hpL, l); r = hp(hpR, r);
            } else { air.push((float)l, (float)r); sharp.snap(std::log(.44 * sr)); lpL = lpR = hpL = hpR = Two(); thin = 0; strength = 1; }
            const double m = mix.tick(); if (m <= 0) { oL[i] = (float)dl; oR[i] = (float)dr; } else if (m >= 1) { oL[i] = (float)l; oR[i] = (float)r; } else { oL[i] = (float)(dl + m * (l - dl)); oR[i] = (float)(dr + m * (r - dr)); }
        }
        heard = begin - late * bpf; if ((w0 += n) >= 512) { w0 = 0; drSeq++; }
    }
    // how the station comes in now, 32 frames apart
    void weather(double beat, double bad) {
        const long long six = (long long)std::floor(beat * 4 + 1e-7); if (six != rndAt) { rndAt = six; rnd = luck(beat, 41, (uint32_t)(inBar(beat + 1e-7) * 4)) | 1u; }   // the same hiss at the same place
        if (bad <= 0) { tSide = tSig = 1; tNoise = tCombM = tThin = 0; strength = 1; sharp.set(std::log(.44 * sr)); return; }
        const double f = wander(beat, 31, 2) * .7 + wander(beat, 32, 5) * .3, s = strength = tape::clamp(1 - bad * (.35 + .95 * f), 0, 1);
        tSide = tape::clamp((s - .35) / .5, 0, 1); tThin = 1 - s; tSig = .18 + .82 * std::pow(s, .6); tNoise = .9 * std::pow(1 - s, 2.2); { const double up = 1 + .75 * std::pow(1 - s, 1.5); tSig *= up; tNoise *= up; }
        tCombM = .65 * std::min(1.0, 2.5 * bad) * (1 - s * s); tComb = sr * (.00022 + .0009 * wander(beat, 33, 3));
        sharp.set(std::log(std::min(.44 * sr, 2600 * std::pow(6.5, std::min(1.0, 1.15 * s)))));
    }
    int w0 = 0; uint32_t drSeq = 0; double heard = 0;
    // the display report: the song's bar for Hold still (1 to 64), the place in it (beats), kbit/s, the share of silent bands, a gap
    // now, the turn of a jump (0: none), how strong the station is, how loud the input is; then the codec's bands, 0 or 1; then how much the
    // crusher is heard, its clock in kHz, its bits, the bit that is turned round (-1: none), and with `luck` this bar's
    // sixteenths, one bit each
    int drRead(float* o, uint32_t& seq) const override {
        seq = drSeq; const long long b = (long long)std::floor(heard / 4); o[0] = (float)(((b % kBars) + kBars) % kBars + 1); o[1] = (float)inBar(heard);
        o[2] = coded.target > 0 ? (float)codec.kbps : 0; o[3] = codec.all ? 1 - (float)codec.kept / (float)codec.all : 0; o[4] = gap.on; o[5] = (float)(turn + 1); o[6] = (float)strength; o[7] = (float)env;
        const int nb = std::min(codec.nb, 32); for (int k = 0; k < 32; k++) o[8 + k] = k < nb && (coded.target <= 0 || codec.has[k]);
        o[40] = dirt; o[41] = crushed.target > 0 ? (float)(crush.clockNow / 1000) : 0; o[42] = crush.bitsNow; o[43] = crushed.target > 0 ? (float)slotFlip : -1;
        int lit = 0; if (comes == 4) for (uint32_t i = 0; i < 16; i++) if (lucky(heard, i)) lit |= 1 << i;
        o[44] = (float)lit; return 45;
    }
    void flushTiny() override { crush.flushTiny(); for (double* v : {&env, &deL, &deR, &popAmp, &lpL.a, &lpL.b, &lpR.a, &lpR.b, &hpL.a, &hpL.b, &hpR.a, &hpR.b, &tick}) if (std::fabs(*v) < 1e-25) *v = 0; }
};

}  // namespace bsig
}  // namespace al
