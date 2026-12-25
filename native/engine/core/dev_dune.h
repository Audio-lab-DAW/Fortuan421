// Dune ('dune'), 25 Dec 2026: the sound as sand. Every line of its spectrum is a grain that can be sifted out, blown, left to trail
// and sorted by a landslide.
//
// A frame every 11 ms, read in 85 ms (at 48 kHz) and laid in 43: lines that lie close come apart, and a hit does not smear far. In it
// each line (a peak with the bins around it, both channels) is one lump; a lump is followed from frame to frame as a Grain.
//   Sift    what does not stand out is taken down, block by block; from half way on only the strongest 256 down to 4 grains sound.
//           Compared on three tones in noise at the same calm of what is left (kurtosis): blocks clean 3 dB more than the ranking
//           alone and 3 dB more than a threshold per bin
//   Trails  a grain that gets quieter goes on by itself: a pure tone, at the pitch its phase told, that takes over in phase and dies
//           away in the set time (all the way up: never). Compared on a chord, a bell and noise that stop (pull request of 25 Dec
//           2026) with holding each bin and with phase-gradient heap integration: all three are calm, but only this one keeps the
//           exact pitch (68 dB on a bell; heap integration 17), and only this one can move on its own
//   Drift   the trails sink or rise while they die away
//   Wind    every grain moved by as many Hz, whole, with its phase running on at the new place; what would fall below 20 Hz is gone
//   Landslide  the grains change places until the strongest lies lowest; each one slides to its place in its own time
//   Glitter (after Ilja's first marks, 25 Dec 2026) the held grains stop humming and flash up one after another, on the song's beat:
//           a short plucked tone each, three at a time and five on a beat, never the same one twice within four steps, as loud as its
//           grain was in proportion, at its own pitch or the nearest note in key. The trails fade as Glitter comes up
//   Width   every trail and every flash has its own place between left and right
//   Keep lows  below it the sound itself passes
//   Hits    how much of the sound's own hits stands in front of the sand
// With all of it at rest the sound comes back as it was (the lumps lie where they were, and add up to it).
// Late by 64 ms, "quick" 32 ms. Real-time rules: process() does not allocate or lock.
// Report (drRead): see report().
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include "../../dsp/al_biquad.h"
#include "../../dsp/al_fft.h"
#include "../../dsp/al_loudness.h"
#include "device.h"
#include "song_notes.h"
#include "spectral_kit.h"

namespace al {
namespace dune {

using spk::cl;
constexpr double kPi = 3.14159265358979323846;
inline double wrap(double x) { return x - 2 * kPi * std::floor(x * (.5 / kPi) + .5); }
inline float ln(float x) {   // the natural logarithm to 1e-4
    uint32_t u; std::memcpy(&u, &x, 4); const int e = (int)(u >> 23) - 127; u = (u & 0x7fffffu) | 0x3f800000u; float m; std::memcpy(&m, &u, 4); const float t = (m - 1) / (m + 1), q = t * t;
    return (float)e * .69314718f + 2 * t * (1 + q * (.3333333f + q * (.2f + q * (.1428571f + q * .1111111f))));
}
inline double angle(double y, double x) {   // atan2 to 2e-6
    const double a = std::fabs(x), b = std::fabs(y), hi = std::max(a, b); if (hi < 1e-30) return 0; const bool half = std::min(a, b) > .41421356 * hi; double z = std::min(a, b) / hi; if (half) z = (z - 1) / (z + 1);
    const double q = z * z; double v = z * (1 - q * (.33333333 - q * (.2 - q * (.14285714 - q * (.11111 - q * .0796))))); if (half) v += kPi / 4; if (b > a) v = kPi / 2 - v; if (x < 0) v = kPi - v; return y < 0 ? -v : v;
}

struct Dune : Processor {
    static constexpr int kMax = 1024, kTrail = 256, kRidge = 48, kSparks = 40;
    RenderContext& ctx; double sr;
    int V = 4096, W = 2048, H = 512, NV = 2048, S = 1024, lat = 3072, M = 0;   // window that is read, that is laid, hop, bins, how much earlier the first begins, delay, ring
    dsp::ComplexFft<float> fft; std::vector<float> winV, outV, aR, aI, yR, yI, lr, li, rr, ri, P, blk, rnd, uR, uI, vR, vI, dec; double decT = -1, decD = -1; std::vector<double> run;
    std::vector<float> inL, inR, oL_, oR_; long long now = 0;
    // a grain: a line that sounds now, or one that goes on after it
    struct Grain {
        double f = 0, out = 0, hf = 0, ph = 0, turn = 0;   // where it is and where it is laid (bins); where it was at its loudest: there its own tone stands, and that tone's phase; how far its lump is turned
        float l = 0, r = 0, pan = 0, hl = 0, hr = 0, gate = 0, tone = 0;   // the live line left and right; what is held; its gate; how much of its own tone sounds
        int a = 0, b = 0, p = 0; bool live = false, open = false; bool had = false; float rank = 0; int place = -1; long long lit = -100; double back = 0, in = 0; bool fresh = false;   // its lump; the phase between right and left; its own phase as it came in; it is as loud as ever
    };
    std::vector<Grain> g, was; int n = 0, nWas = 0; std::vector<int> order, byF; std::vector<double> places; double windTurn = 0;
    spk::Hits hitF; struct Hit { long long at, told; } hits[8]; int hitN = 0; double hitG = 0, wetG = 1;
    // a flash: a plucked tone, five partials that turn and die away
    static constexpr int kParts = 5; struct Spark { float c[kParts] = {}, s[kParts] = {}, rc[kParts] = {}, rs[kParts] = {}, l = 0, r = 0; int age = 0, wait = 0; bool on = false; }; std::vector<float> tmp; float glitWas = 0, attack = .01f; Spark sparks[kSparks]; SongNotes notes; long long step = -1; uint32_t seed = 1; double beatNow = 0, bps = 0; int sparkN = 0;
    double glit = 0, glitS = 0, width = 0, keep = 0, pitch = 0, every = .25; bool inKey = false;
    // settings
    double sift = 0, trails = 0, wind = 0, slide = 0, drift = 0, damp = 0, hit = 0, mix = 1; bool hold = false; int lastPv = -1;
    double windS = 0, slideS = 0, siftS = 0, mixS = 1, hitS = 0, sm = 0; double apart = 0, level = 1, eIn = 0, eOut = 0, sec = 0, inPk = 0, cap = 1, capTo = 1, capStep = 0; float hopPk[8] = {};   // as loud as what comes in, in the long run
    dsp::Biquad kA[4], kB[4];
    float ear[4100] = {}; float rep[64] = {}; uint32_t rs = 0; double pkO = 0;

    explicit Dune(RenderContext& c) : ctx(c), sr(c.sampleRate) {}
    static double num(const Params& p, const char* k, double d) { const double x = p.num(k); return std::isfinite(x) ? x : d; }
    int lookAhead() const override { return lat; }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return hold || trails >= .995 ? 0 : 1 + 1.3 * held() + (glit > 0 ? 2 : 0); }
    double held() const { return glit > 0 ? std::max(seconds(), .8) : seconds(); }   // glitter needs something to pick from
    double seconds() const { return trails <= 0 ? 0 : .12 * std::pow(250.0, trails); }   // to -60 dB: 0.12 to 30 s

    void ready() override {
        const bool quick = p.orStr("resp", "best") == "quick"; V = spk::sized(quick ? 2048 : 4096, sr); W = V / 2; H = V / 8; NV = V / 2; S = V / 4; lat = S + W;
        fft.init((size_t)V); winV.resize((size_t)V); outV.resize((size_t)W); for (int i = 0; i < V; i++) winV[(size_t)i] = (float)(.5 - .5 * std::cos(2 * kPi * i / V));
        for (int i = 0; i < W; i++) { const double h = .5 - .5 * std::cos(2 * kPi * i / W); outV[(size_t)i] = (float)(h * h / (1.5 * winV[(size_t)(i + S)])); }
        for (auto* v : {&aR, &aI, &yR, &yI}) v->assign((size_t)V, 0.f); for (auto* v : {&lr, &li, &rr, &ri, &P, &blk, &rnd, &uR, &uI, &vR, &vI, &dec}) v->assign((size_t)NV + 8, 0.f); decT = decD = -1; run.assign((size_t)NV + 8, 0.0);
        M = 1; while (M < lat + 2 * V + 4096) M <<= 1; for (auto* v : {&inL, &inR, &oL_, &oR_}) v->assign((size_t)M, 0.f);
        g.resize((size_t)(kMax + kTrail)); was = g; order.resize(g.size()); byF = order; places.resize(g.size());
        hitF.init(sr); for (Hit& h : hits) h = {-1000000000, 0}; sm = 1 - std::exp(-1 / (.02 * sr)); for (dsp::Biquad* k : {kA, kA + 2, kB, kB + 2}) dsp::kWeighting(sr, k[0], k[1]);
        for (int k = 0; k <= NV; k++) { const double f = std::max(1.0, k * sr / V), q = f * f; const double w = 148693636.0 * q * q / ((q + 424.36) * std::sqrt((q + 11599.29) * (q + 544496.41)) * (q + 148693636.0)); ear[k] = (float)std::sqrt(w + .02); }   // the ear's weight, a gentle one
        tmp.assign((size_t)H, 0.f); attack = (float)(1 / (.0015 * sr)); apply(true);
    }
    void apply(bool first = false) {
        lastPv = pv; auto pct = [&](const char* k, double d) { return cl(num(p, k, d), 0, 100) / 100; };
        sift = pct("sift", 0); trails = pct("trails", 0); slide = pct("slide", 0); hit = pct("hits", 0); damp = pct("damp", 30); mix = pct("mix", 100); glit = pct("glit", 0); width = pct("width", 0); keep = cl(num(p, "keep", 0), 0, 600); pitch = cl(num(p, "pitch", 0), -24, 24); inKey = p.orStr("tune", "off") == "key"; notes.read(p);
        { const std::string b = p.orStr("beat", "1/16"); every = b == "1/32" ? .125 : b == "1/24" ? 1 / 6. : b == "1/12" ? 1 / 3. : b == "1/8" ? .5 : b == "1/4" ? 1 : .25; }
        wind = cl(num(p, "wind", 0), -800, 800); drift = cl(num(p, "drift", 0), -12, 12); hold = p.truthy("hold");
        if (first) { siftS = sift; slideS = slide; windS = wind; mixS = mix; hitS = hit; glitS = glit; }
    }

    // ---- one frame
    static double lobe(double d) { const double a = std::fabs(d); if (a < 1e-6) return 1; if (std::fabs(a - 1) < 1e-4) return .5; return a >= 4 ? 0 : std::sin(kPi * d) / (kPi * d * (1 - d * d)); }   // a pure tone's shape in the window
    void frame() {
        const int mask = M - 1; const long long s0 = now - V; const double adv = 2 * kPi * H / V, dt = H / sr;
        for (int i = 0; i < V; i++) { const size_t w = (size_t)((s0 + i) & mask), c = (size_t)i; aR[c] = inL[w] * winV[c]; aI[c] = inR[w] * winV[c]; }
        const double fs = 1 - std::exp(-dt / .025); auto go = [&](double& s, double t) { s += (t - s) * fs; if (std::fabs(t - s) < 1e-4) s = t; };
        go(siftS, sift); go(glitS, glit); go(slideS, slide); go(windS, wind);
        fft.run(aR.data(), aI.data(), false); const float nn = 2.f / (float)V;   // a full-scale sine is a line of 1
        for (int k = 0; k <= NV; k++) { const size_t c = (size_t)k, q = k ? (size_t)(V - k) : 0; const float s = (k & 1 ? -.5f : .5f) * nn * 2; lr[c] = s * (aR[c] + aR[q]); li[c] = s * (aI[c] - aI[q]); rr[c] = s * (aI[c] + aI[q]); ri[c] = s * (aR[q] - aR[c]); P[c] = .5f * (lr[c] * lr[c] + li[c] * li[c] + rr[c] * rr[c] + ri[c] * ri[c]); }
        run[0] = 0; for (int k = 0; k <= NV; k++) run[(size_t)k + 1] = run[(size_t)k] + P[(size_t)k];
        std::swap(g, was); nWas = n; n = 0;
        // the lines that sound
        const float* q = P.data(); float mx = 0; for (int k = 1; k < NV; k++) mx = std::max(mx, q[k]); const float least = std::max(1e-13f, mx * 1e-8f); int from = 0;
        for (int k = 1; k < NV - 2 && n < kMax; k++) if (q[k] > q[k - 1] && q[k] >= q[k + 1] && (k < 2 || q[k] > q[k - 2]) && q[k] > q[k + 2] && q[k] > least) {
            if (n) { Grain& o = g[(size_t)n - 1]; int v = o.p; for (int j = o.p; j <= k; j++) if (q[j] < q[v]) v = j; o.b = from = v; }
            Grain& o = g[(size_t)n++]; o = Grain(); o.live = true; o.a = from; o.b = NV; o.p = k;
        }
        for (int i = 0; i < nWas; i++) byF[(size_t)i] = i; std::sort(byF.begin(), byF.begin() + nWas, [&](int a, int b) { return was[(size_t)a].f < was[(size_t)b].f; });
        const int live = n; for (int i = 0, w = 0; i < live; i++) meet(g[(size_t)i], w, adv);
        choose(live, dt);
        // what goes on after its line: every grain of before that no line took over
        const double t60 = held(); int c0 = 0; auto high = [&](int a) { return was[(size_t)a].hl + was[(size_t)a].hr; };
        for (int i = 0; i < nWas; i++) if (was[(size_t)i].p >= 0 && high(i) > 4e-5f) order[(size_t)c0++] = i;
        if (c0 > kTrail) { std::nth_element(order.begin(), order.begin() + kTrail, order.begin() + c0, [&](int a, int b) { return high(a) > high(b); }); c0 = kTrail; }
        for (int i = 0; i < c0 && n < (int)g.size(); i++) { Grain& t = g[(size_t)n++]; t = was[(size_t)order[(size_t)i]]; t.live = false; t.open = true; t.l = t.r = 0; t.out += t.hf - t.f; t.f = t.hf; }
        fade(live, t60, dt);
        places_(live, dt);
        for (auto* v : {&uR, &uI, &vR, &vI}) std::fill(v->begin(), v->end(), 0.f);
        const bool still = windS == 0 && slideS == 0;
        for (int i = 0; i < n; i++) {
            Grain& o = g[(size_t)i]; const double d = o.out - o.f; if (o.out < 20 * V / sr || o.out > NV - 6) { if (!(still && o.live)) continue; }
            if (o.live) { if (o.gate > 1e-4f) put(o, d, windTurn + o.turn, o.gate); }
            if (o.tone > 5e-4f && o.hl + o.hr > 3e-6f && glitS < 1) tone(o, o.hf + d, o.tone * (1 - glitS));
        }
        if (glitS > 0 || sparkN > 0) glitter(s0 + S + H, dt);   // one hop ahead, so the peak keeper below sees a flash before it is heard
        if (keep > 0) { const double kb = keep * V / sr, un1 = lowShare() / std::max(.25, level); for (int k = 0; k < kb + 2; k++) { const float w = (float)cl((kb + 1.5 - k) / 3, 0, 1), y = 1 - w, z = (float)(w * un1); const size_t c = (size_t)k; uR[c] = uR[c] * y + lr[c] * z; uI[c] = uI[c] * y + li[c] * z; vR[c] = vR[c] * y + rr[c] * z; vI[c] = vI[c] * y + ri[c] * z; } }
        yR[0] = yI[0] = yR[(size_t)NV] = yI[(size_t)NV] = 0; const float un = .5f * (float)V * .5f;
        for (int k = 0; k < NV; k++) { const size_t c = (size_t)k, z = (size_t)(V - k); const float s = (k & 1 ? -un : un), a = uR[c] * s, b = uI[c] * s, x = vR[c] * s, y = vI[c] * s; if (!k) { yR[0] = a; yI[0] = x; continue; } yR[c] = a - y; yI[c] = b + x; yR[z] = a + y; yI[z] = x - b; }
        fft.run(yR.data(), yI.data(), true);
        for (int i = 0; i < W; i++) { const size_t w = (size_t)((s0 + S + i) & mask), c = (size_t)(i + S); oL_[w] += yR[c] * outV[(size_t)i]; oR_[w] += yI[c] * outV[(size_t)i]; }
        report();
    }
    // a line finds the grain it was in the frame before
    void meet(Grain& o, int& w, double adv) {
        const size_t c = (size_t)o.p; o.l = std::sqrt(lr[c] * lr[c] + li[c] * li[c]); o.r = std::sqrt(rr[c] * rr[c] + ri[c] * ri[c]); const bool left = o.l >= o.r;
        const double here = left ? angle(li[c], lr[c]) : angle(ri[c], rr[c]), other = left ? angle(ri[c], rr[c]) : angle(li[c], lr[c]);
        // its place: the top of the parabola through three bins, then finer by its phase
        const double x = ln(P[c - 1] + 1e-30f), y = ln(P[c] + 1e-30f), z = ln(P[c + 1] + 1e-30f), e = x - 2 * y + z; o.f = o.p + (e < -1e-9 ? cl(.5 * (x - z) / e, -.5, .5) : 0);
        const float up = (float)(1 / std::max(.5, lobe(o.f - o.p))); o.l *= up; o.r *= up; o.back = other - here;   // the line's real height
        auto old = [&](int k) -> Grain& { return was[(size_t)byF[(size_t)k]]; }; while (w + 1 < nWas && std::fabs(old(w + 1).f - o.f) <= std::fabs(old(w).f - o.f)) w++;
        o.ph = here; o.hf = o.f; o.turn = 0; o.out = o.f + windBins(); int best = -1; double bd = 1.6;
        for (int k = std::max(0, w - 2); k <= std::min(nWas - 1, w + 2); k++) if (old(k).p >= 0) { const double d = std::fabs(old(k).f - o.f) + (old(k).live ? 0 : .6); if (d < bd) { bd = d; best = k; } }
        if (best >= 0) {
            Grain& b = old(best); if (b.live) { const double f = o.p + wrap(here - b.in - adv * o.p) / adv; if (std::fabs(f - o.f) < .4) o.f = f; }
            o.gate = b.gate; o.open = b.open; o.rank = b.rank; o.out = o.f + (b.out - b.f); o.hl = b.hl; o.hr = b.hr; o.turn = b.turn; o.tone = b.tone; o.ph = b.ph; o.hf = b.hf; o.pan = b.pan; o.lit = b.lit; o.had = true; b.p = -1;
        }
        else o.pan = chance() * 2 - 1;
        o.in = here;
    }
    // what the lows and the hits need so that the balance of Mix (below) leaves them as loud as they came in
    double balance() const { return mixS == 1 || mixS == 0 || apart == 0 ? 1 : 1 + apart * (1 / std::sqrt(mixS * mixS + (1 - mixS) * (1 - mixS)) - 1); }
    double lowShare() const { const double c = balance(); return c == 1 || mixS < .02 ? 1 : (1 / c - (1 - mixS)) / mixS; }
    float chance() { seed = seed * 1664525u + 1013904223u; return (float)(seed >> 8) / 16777216.f; }
    double windBins() const { return windS * V / sr; }
    // which grains may sound. Each line's block (three bins over the last 40 ms) is set against what lies around it (+-0.5 kHz over
    // 130 ms), and what does not stand out is taken down in proportion, not cut: block thresholding (Yu, Mallat and Bacry, 2008).
    // From half way on only so many of the strongest go on
    void choose(int live, double dt) {
        const float fast = (float)(1 - std::exp(-dt / .022)), slow = (float)(1 - std::exp(-dt / .065)); const int w = (int)std::lround(480 * V / sr);
        for (int k = 0; k <= NV; k++) { const int a = std::max(0, k - w), b = std::min(NV, k + w); const size_t c = (size_t)k; blk[c] += (P[c] - blk[c]) * fast; rnd[c] += ((float)((run[(size_t)b + 1] - run[(size_t)a]) / (b - a + 1)) - rnd[c]) * slow; }
        const double up = 1 - std::exp(-dt / .012), dn = 1 - std::exp(-dt / .06), th = siftS <= .5 ? 3 * siftS : 1.5 + 5 * (siftS - .5), keep = siftS <= .5 ? 1e9 : 4 * std::pow(64.0, 2 * (1 - siftS));
        const bool few = keep < live;
        if (few) {
            for (int i = 0; i < live; i++) { Grain& o = g[(size_t)i]; const double v = ln(P[(size_t)o.p] * ear[o.p] * ear[o.p] + 1e-20f) + (o.open ? 1.4 : 0); o.rank = (float)(o.rank == 0 ? v : o.rank + (v - o.rank) * .35); order[(size_t)i] = i; }
            const int k = std::max(1, (int)std::lround(keep)); std::nth_element(order.begin(), order.begin() + k, order.begin() + live, [&](int a, int b) { return g[(size_t)a].rank > g[(size_t)b].rank; });
            for (int i = 0; i < live; i++) g[(size_t)order[(size_t)i]].open = i < k;
        }
        for (int i = 0; i < live; i++) {
            Grain& o = g[(size_t)i]; if (!few) o.open = true; const size_t c = (size_t)o.p; if (siftS <= 0) { o.gate = o.had ? o.gate + (1 - o.gate) * (float)up : 1; if (o.gate > .999f) o.gate = 1; continue; }
            const float b = (blk[c - (c > 0)] + blk[c] + blk[c + 1]) * (1 / 3.f), t = o.open ? std::max(0.f, 1 - (float)th * rnd[c] / (b + 1e-20f)) : 0.f;
            o.gate += (t - o.gate) * (float)(t > o.gate ? up : dn);
        }
    }
    // what is held, and how much of a grain's own tone it takes to get there
    void fade(int live, double t60, double dt) {
        const double tt = hold || trails >= .995 ? 1e9 : t60;
        if (tt != decT || damp != decD) { decT = tt; decD = damp; for (int k = 0; k <= NV; k++) dec[(size_t)k] = tt > 0 ? (float)std::exp(-6.9078 * dt / tt * (tt > 1e8 ? 1 : 1 + damp * damp * 1.5 * std::max(0.0, std::log2(std::max(k * sr / V, 250.0) / 250)))) : 0.f; }
        for (int i = 0; i < n; i++) {
            Grain& o = g[(size_t)i]; const float k = dec[(size_t)cl(o.f, 0, NV)]; o.hl *= k; o.hr *= k;
            const float l = o.l * o.gate, r = o.r * o.gate; float want = 0; o.fresh = false;
            if (k > 0) { if (o.live && l * l + r * r >= o.hl * o.hl + o.hr * o.hr) { o.hl = l; o.hr = r; o.fresh = true; } else { const float h = std::sqrt(o.hl * o.hl + o.hr * o.hr), m = std::sqrt(l * l + r * r); want = h > 1e-9f ? 1 - m / h : 0; } }
            else want = 0;
            if (!o.live && k == 0) { o.hl *= .5f; o.hr *= .5f; want = o.tone; }
            o.tone += (want - o.tone) * .5f; 
        }
    }
    // where each grain is laid
    void places_(int live, double dt) {
        const double wb = windBins(), adv = 2 * kPi * H / V, slow = 1 - std::exp(-dt / .07), sink = std::exp2(drift * dt / 12); int m = 0;
        windTurn = wrap(windTurn + adv * wb); if (wb == 0 && windTurn != 0) { windTurn *= .8; if (std::fabs(windTurn) < 1e-3) windTurn = 0; }   // all lumps blow as one, so they stay one sound
        if (slideS > 0) {   // the strongest lies lowest: its place is that of the lowest grain that sounds
            for (int i = 0; i < n; i++) { const Grain& o = g[(size_t)i]; if (o.gate > .05f || !o.live) if (std::max(o.l * o.gate, o.hl) + std::max(o.r * o.gate, o.hr) > 3e-4f && m < (int)order.size()) { order[(size_t)m] = i; places[(size_t)m++] = o.f; } }
            std::sort(places.begin(), places.begin() + m); std::sort(order.begin(), order.begin() + m, [&](int a, int b) { const Grain &x = g[(size_t)a], &y = g[(size_t)b]; const float s = std::max(x.l * x.gate, x.hl) + std::max(x.r * x.gate, x.hr), t = std::max(y.l * y.gate, y.hl) + std::max(y.r * y.gate, y.hr); return s != t ? s > t : x.f < y.f; });
        }
        for (int i = 0; i < n; i++) g[(size_t)i].place = -1; for (int i = 0; i < m; i++) g[(size_t)order[(size_t)i]].place = i;
        for (int i = 0; i < n; i++) {
            Grain& o = g[(size_t)i]; double f = o.f; if (!o.live && drift != 0) { o.f = o.hf = cl(o.f * sink, 1, NV - 4); f = o.f; o.out *= sink; }
            if (o.place >= 0 && slideS > 0) f = std::exp((1 - slideS) * std::log(o.f) + slideS * std::log(places[(size_t)o.place]));
            const double t = f + wb; if (slideS == 0 && (o.live ? std::fabs(o.out - t) < 1.5 : std::fabs(o.out - t) < 1e-3)) o.out = t; else o.out += (t - o.out) * slow;
            const double d = o.out - o.f;
            if (o.live) {   // the lump is turned as far as its new place runs ahead of the old one
                if (o.had) o.turn += adv * (d - wb); if (slideS == 0 && o.turn != 0) { o.turn = wrap(o.turn) * .8; if (std::fabs(o.turn) < 1e-3) o.turn = 0; } else o.turn = wrap(o.turn);
                if (o.fresh || !o.had) { o.ph = o.in + windTurn + o.turn; o.hf = o.had ? o.hf + (o.f - o.hf) * .15 : o.f; if (std::fabs(o.f - o.hf) > 1) o.hf = o.f; } else o.ph += adv * (o.hf + d);
            } else o.ph += adv * o.out;
            o.ph = wrap(o.ph); 
        }
    }
    void put(const Grain& o, double d, double turn, double gain) {   // a lump moved by d bins (cubic) and turned
        const float c = (float)(gain * std::cos(turn)), e = (float)(gain * std::sin(turn));
        if (d == 0) { for (int k = o.a; k < o.b; k++) { const size_t q = (size_t)k; uR[q] += c * lr[q] - e * li[q]; uI[q] += e * lr[q] + c * li[q]; vR[q] += c * rr[q] - e * ri[q]; vI[q] += e * rr[q] + c * ri[q]; } return; }
        const int di = (int)std::floor(-d); const float u = (float)(-d - di), w0 = u * (-.5f + u * (1 - .5f * u)), w1 = 1 + u * u * (-2.5f + 1.5f * u), w2 = u * (.5f + u * (2 - 1.5f * u)), w3 = u * u * (-.5f + .5f * u);
        const int a = std::max(std::max(1, 1 - di), (int)std::ceil(o.a + d)), b = std::min(std::min(NV - 1, NV - 1 - di), (int)std::ceil(o.b + d));
        auto at = [&](const std::vector<float>& x, int q) { const float* z = &x[(size_t)(q - 1)]; return w0 * z[0] + w1 * z[1] + w2 * z[2] + w3 * z[3]; };
        for (int k = a; k < b; k++) { const int q = k + di; const float x = at(lr, q), y = at(li, q), z = at(rr, q), w = at(ri, q); uR[(size_t)k] += c * x - e * y; uI[(size_t)k] += e * x + c * y; vR[(size_t)k] += c * z - e * w; vI[(size_t)k] += e * z + c * w; }
    }
    // the flashes: at every step the ones that stand out among the held grains, with luck, but none again so soon. They are laid
    // sample by sample, not in the frames, so each one starts on its beat and with an edge
    void glitter(long long from, double dt) {
        const double b0 = beatNow - (double)(now - from) * bps; const long long st = (long long)std::floor((b0 + H * bps) / every - 1e-9);
        if (st < step || st > step + 8) { for (int i = 0; i < n; i++) g[(size_t)i].lit = st - 100; step = st - 1; }   // the song was moved, or it begins
        if (st > step) { step = st; const double at = ((double)st * every - b0) / bps; if (glitS > .01) flash(st, (int)cl(std::lround(at), 0, H - 1)); }
        const int mask = M - 1; sparkN = 0; const float g0 = glitWas, g1 = (float)(glitS / std::max(.25, level)); glitWas = g1;
        for (Spark& x : sparks) if (x.on) {
            float top = 0;
            for (int h = 0; h < kParts; h++) {
                float c = x.c[h], d = x.s[h]; const float rc = x.rc[h], rs_ = x.rs[h]; if (rc == 0 && rs_ == 0) continue;
                for (int i = x.wait; i < H; i++) { const float e = c * rc - d * rs_; d = c * rs_ + d * rc; c = e; tmp[(size_t)i] += d; }
                const float e = c * c + d * d; if (e < 1e-8f) x.rc[h] = x.rs[h] = 0; x.c[h] = c; x.s[h] = d; top = std::max(top, e);
            }
            for (int i = x.wait; i < H; i++) { const float v = tmp[(size_t)i] * (g0 + (g1 - g0) * (float)i / (float)H) * std::min(1.f, (float)(++x.age) * attack); tmp[(size_t)i] = 0; const size_t w = (size_t)((from + i) & mask); oL_[w] += v * x.l; oR_[w] += v * x.r; }
            x.wait = 0; if (top < 1e-8f) x.on = false; else sparkN++;
        }
        (void)dt;
    }
    void flash(long long st, int wait) {
        seed = (uint32_t)(st & 31) * 2654435761u + 77u; chance(); const double b = (double)st * every; const bool on = std::fabs(b - std::round(b)) < 1e-6;
        auto of = [&](const Grain& o) { return std::sqrt(o.hl * o.hl + o.hr * o.hr) * ear[(int)cl(o.f, 0, NV)]; }; const double lo = std::max(keep, 90.0) * V / sr, hi = 7000 * V / sr;
        float mx = 0; for (int i = 0; i < n; i++) if (g[(size_t)i].f > lo && g[(size_t)i].f < hi) mx = std::max(mx, of(g[(size_t)i]));
        if (mx < 2e-4f) return;
        const uint16_t in = inKey ? notes.at(b) : 0xFFF; double had[5]; int got = 0; const int many = on ? 5 : 3;
        for (int i = 0; i < n; i++) { Grain& o = g[(size_t)i]; const float v = of(o); o.rank = o.f > lo && o.f < hi && v > mx * .004f ? ln(v / mx) * .5f + 2.2f * chance() - (st - o.lit < 4 ? 5 : 0) : -1e9f; }
        for (int tries = 0; got < many && tries < 24; tries++) {
            int best = -1; for (int i = 0; i < n; i++) if (g[(size_t)i].rank > -1e8f && (best < 0 || g[(size_t)i].rank > g[(size_t)best].rank)) best = i;
            if (best < 0) break;
            Grain& o = g[(size_t)best]; o.rank = -1e9f; double m = 69 + 12 * std::log2(o.f * sr / V / 440) + pitch; if (in != 0xFFF) m = SongNotes::snap((int)std::lround(m), in); while (m > 105) m -= 12;
            bool twice = false; for (int j = 0; j < got; j++) if (std::fabs(had[j] - m) < .8) twice = true;
            if (twice) continue;
            had[got++] = m; o.lit = st; const double f = 440 * std::exp2((m - 69) / 12); const float e = ear[(int)cl(f * V / sr, 0, NV)], a = std::pow(of(o), .45f) * std::pow(mx, .55f) / std::max(.35f, e) * (on ? 1.f : .6f + .35f * chance());
            Spark* w = sparks; auto size = [](const Spark& x) { return x.on ? x.c[0] * x.c[0] + x.s[0] * x.s[0] : -1.f; }; for (Spark& x : sparks) if (size(x) < size(*w)) w = &x;
            const double turn = (.5 + .5 * width * (chance() * 2 - 1)) * kPi / 2, ring = (.07 + .6 * trails * trails) * std::sqrt(std::min(1.5, 700 / f)); static constexpr float kLoud[kParts] = {1, .5f, .3f, .16f, .09f};
            *w = Spark(); w->on = true; w->wait = wait; w->l = (float)std::cos(turn); w->r = (float)std::sin(turn);
            for (int h = 0; h < kParts; h++) { const double fh = f * (h + 1) * (1 + .0004 * h * h), k = std::exp(-1 / (ring / (1 + .8 * h) * sr)); if (fh > .42 * sr || fh > 15000) break; w->c[h] = a * 2.3f * kLoud[h]; w->s[h] = 0; w->rc[h] = (float)(k * std::cos(2 * kPi * fh / sr)); w->rs[h] = (float)(k * std::sin(2 * kPi * fh / sr)); }
        }
    }
    void tone(const Grain& o, double at, double gain) {   // a grain's own tone: the shape a pure tone has in the window
        float hl = o.hl, hr = o.hr; if (width > 0) { const float m = std::sqrt(hl * hl + hr * hr), t = (float)((.5 + .5 * o.pan) * kPi / 2), w = (float)width; hl += (m * std::cos(t) - hl) * w; hr += (m * std::sin(t) - hr) * w; }
        const bool left = o.hl >= o.hr; const double pl = left ? o.ph : o.ph + o.back, pr = left ? o.ph + o.back : o.ph; const float a = (float)(gain * hl * std::cos(pl)), b = (float)(gain * hl * std::sin(pl)), c = (float)(gain * hr * std::cos(pr)), d = (float)(gain * hr * std::sin(pr));
        const int k0 = std::max(1, (int)std::ceil(at) - 4), k1 = std::min(NV - 1, (int)std::floor(at) + 4); const double s = std::sin(kPi * (k0 - at)); double sg = 1;
        for (int k = k0; k <= k1; k++, sg = -sg) { const double x = k - at, ax = std::fabs(x); const float w = (float)(ax < 1e-6 ? 1 : std::fabs(ax - 1) < 1e-4 ? .5 : sg * s / (kPi * x * (1 - x * x))); const size_t q = (size_t)k; uR[q] += a * w; uI[q] += b * w; vR[q] += c * w; vI[q] += d * w; }
    }

    // ---- time
    static double heard(dsp::Biquad* k, double l, double r) { const double a = k[1].run(k[0].run(l)), b = k[3].run(k[2].run(r)); return a * a + b * b; }
    void process(const float* L, const float* R, float* oL, float* oR, int cnt) override {
        if (lastPv != pv) apply();
        bps = std::max(1.0, (double)ctx.bpm) / 60 / sr; const double b0 = (double)ctx.beat0 + (double)ctx.currentFrame * bps;
        for (int d = 0; d < cnt;) { const int m = std::min(cnt - d, H - (int)(now % H)); beatNow = b0 + (d + m) * bps; part(L + d, R + d, oL + d, oR + d, m); d += m; }
    }
    void part(const float* L, const float* R, float* oL, float* oR, int m) {
        const int mask = M - 1; const long long first = now; const double pkDn = 1 / (.25 * sr);
        for (int i = 0; i < m; i++) { const size_t w = (size_t)(now & mask); const float l = std::isfinite(L[i]) ? L[i] : 0.f, r = std::isfinite(R[i]) ? R[i] : 0.f; inL[w] = l; inR[w] = r; const double a = std::max(std::fabs(l), std::fabs(r)); if (a > inPk) inPk = a; else if (a > .03 * inPk) inPk -= inPk * pkDn; if (a > hopPk[0]) hopPk[0] = (float)a; int at = 0; if (hitF.feed(.5f * (l + r), at)) { hits[hitN] = {now + 1 - at - std::lround(.0015 * sr), now}; hitN = (hitN + 1) & 7; } now++; }
        double pk = 0; const double up = 1 - std::exp(-1 / (.0004 * sr)), dn = 1 - std::exp(-1 / (.018 * sr)); const long long body = std::lround(.018 * sr); const double apartTo = std::min(1.0, std::fabs(windS) / 4 + 2 * slideS);   // moved sand and the sound itself add up as strangers do
        const double levelK = 1 - std::exp(-32 / (.2 * sr));
        for (int i = 0; i < m; i++) {
            const long long d = first + i - lat; float x = 0, z = 0; double wl = 0, wr = 0; if (d >= 0) { const size_t q = (size_t)(d & mask); x = inL[q]; z = inR[q]; wl = oL_[q]; wr = oR_[q]; }
            const double ei = heard(kA, x, z), eo = heard(kB, wl, wr); if (ei > 1e-7 || sec > 0) { const double a = sec < 3 ? 1 / ((sec += 1 / sr) * sr) : 1 / (3 * sr); if (ei > 1e-3 * eIn) { eIn += (ei - eIn) * a; eOut += (eo - eOut) * a; } }
            cap = std::fabs(capTo - cap) <= std::fabs(capStep) ? capTo : cap + capStep; wl *= level * cap; wr *= level * cap;
            mixS += (mix - mixS) * sm; apart += (apartTo - apart) * sm; if (std::fabs(apartTo - apart) < 1e-6) apart = apartTo; if (std::fabs(mix - mixS) < 1e-5) mixS = mix; hitS += (hit - hitS) * sm; if (std::fabs(hit - hitS) < 1e-5) hitS = hit;
            bool in = false; if (hitS > 0) for (const Hit& h : hits) if (h.told <= d + lat && d >= h.at && d < h.at + body) in = true;
            hitG += ((in ? 1.0 : 0.0) - hitG) * (in ? up : dn); if (hitG < 1e-6) hitG = 0;
            const double h = hitG * hitS; if (h > 0) { wl = wl * (1 - h) + x * h; wr = wr * (1 - h) + z * h; }
            pk = std::max(pk, std::max(std::fabs(wl), std::fabs(wr)));
            if (!((d) & 31)) { const double to = eOut > 1e-9 && sec > .05 ? cl(std::sqrt(eIn / eOut), .25, 4) : 1; level += (to - level) * levelK; }
            if (mixS == 0) { oL[i] = x; oR[i] = z; } else { const double c = 1 + (balance() - 1) * (1 - h); oL[i] = (float)(c * (x + mixS * (wl - x))); oR[i] = (float)(c * (z + mixS * (wr - z))); }
        }
        pkO = std::max(pkO * std::exp(-m / (.15 * sr)), pk);
        if (now % H == 0) { 
            frame();
            // no peak much higher than the sound itself had: the piece that is heard next is ready, the one after it almost
            float a = 0, b = 0; for (int q = 0; q < H; q++) { const size_t u = (size_t)((now - lat + q) & mask), w = (size_t)((now - lat + H + q) & mask); a = std::max(a, std::max(std::fabs(oL_[u]), std::fabs(oR_[u]))); b = std::max(b, std::max(std::fabs(oL_[w]), std::fabs(oR_[w]))); }
            for (float v : hopPk) inPk = std::max(inPk, (double)v); std::memmove(hopPk + 1, hopPk, sizeof hopPk - sizeof(float)); hopPk[0] = 0;
            const double most = 1.1 * inPk, x = std::max(a, b) * level; const double want = x > most ? most / x : 1; capTo = want < cap ? want : cap + (want - cap) * .12; if (capTo > .9999) capTo = 1; capStep = (capTo - cap) / (want < cap ? H / 4 : H);
            for (int q = 0; q < H; q++) { const size_t w = (size_t)((now + q) & mask); oL_[w] = oR_[w] = 0; }
        }
    }
    void flushTiny() override { for (dsp::Biquad* k : {kA, kB}) for (int i = 0; i < 4; i++) k[i].flushState(); }
    // the ridges: 48 bands from 40 Hz to 16 kHz of what is laid, in dB, then the output's peak, how many grains sound, how many trail
    void report() {
        rs++; const double lo = 40 * V / sr, step = std::pow(400.0, 1.0 / kRidge); double a = lo; int gs = 0, ts = 0; for (int i = 0; i < n; i++) { const Grain& o = g[(size_t)i]; if (o.live && o.gate > .3f && o.l + o.r > 1e-3f) gs++; if (o.tone > .3f) ts++; }
        for (int i = 0; i < kRidge; i++) { const double b = a * step; float mxx = 0; for (int k = (int)a; k <= (int)b && k < NV; k++) mxx = std::max(mxx, uR[(size_t)k] * uR[(size_t)k] + uI[(size_t)k] * uI[(size_t)k] + vR[(size_t)k] * vR[(size_t)k] + vI[(size_t)k] * vI[(size_t)k]); rep[i] = (float)(10 * std::log10(mxx * .5 + 1e-10)); a = b; }
        rep[49] = (float)gs; rep[50] = (float)ts;
    }
    int drRead(float* o, uint32_t& seq) const override { std::memcpy(o, rep, sizeof(float) * 51); o[48] = (float)pkO; seq = rs; return 51; }
};

}  // namespace dune
}  // namespace al
