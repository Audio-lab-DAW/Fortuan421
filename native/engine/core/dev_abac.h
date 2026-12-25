// Abacus ('abac', 25 Dec 2026): eight rods from bass to air; a bead pushed up its rod makes that part of the sound come later by
// as many steps. The kick stays, the hats move, and a loop is a new rhythm.
//
//   The split   band_split.h: "Even" (late by 23 ms, reported; no turn of phase, the bands add up to the input) or "Quick" (not
//               late, for playing live). What comes out is the sound itself plus, for every band that has moved, its later self
//               minus its present self: with all beads down nothing is added, and the output is the input bit for bit.
//   The beads   b0 to b7, 0 to 7 steps of `step`; `slide` pushes all of them up together. They step in time: a bead that is
//               moved while the song plays lands on the next 1/32 note, and the change from the old place to the new one is
//               finished when that note is heard, so a hit on it is whole. The change is a splice whose gains follow how alike
//               the two are (tape_read.h). Never a sweep: nothing changes its pitch. Only a tempo that moves glides.
//   Repeats     every rod has its own echo, `rep` into itself, inside its band. The more they repeat the softer each one is, so a
//               full sound keeps its loudness.
//   Width       the moved bands go to the two sides in turn, the bass stays in the middle.
#pragma once
#include <array>
#include <cmath>
#include <vector>
#include "../../dsp/al_smooth.h"
#include "band_split.h"
#include "device.h"
#include "tape_read.h"

namespace al {
namespace abac {

using dsp::V2; using dsp::v2;
constexpr int B = split8::B;

inline double stepBeats(const std::string& s) { return s == "1/32" ? .125 : s == "1/8" ? .5 : s == "1/8T" ? 1.0 / 3 : s == "1/16T" ? 1.0 / 6 : .25; }

struct Abacus : Processor {
    static constexpr int kMax = 4096;
    // how long a splice takes, bass to air: about one swing of the band, always under the split's lateness
    static constexpr double kSideDb = .85, kSideDbQuick = 1.3;
    static constexpr double kFadeMs[B] = {16, 13, 10, 8, 6, 5, 4, 3.5};
    RenderContext& c; double sr;
    split8::Even even; split8::Quick quick; bool isQuick = false;
    tape::Ring mem[B];
    // one read of a band's memory: how late, where it stands left to right
    struct Read { double d = 0, want = 0, pl = 1, pr = 1, tl = 1, tr = 1; };   // tl, tr: where pl and pr glide to
    struct Rod { Read a, b; int len = 1, at = 0; double like = 0; bool fades = false; int arm = -1; float peak = 0, shown = 0; } rod[B];
    dsp::Smoother mix, rep;
    double beat[B] = {0}, slide = 1, wide = .5, step = .25; bool first = true;
    double base = 0;       // Quick: the share of the turned sound in what the output stands on
    long long grid = -1;
    bool swap = false; double hush = 1; int hold = 0;   // Even to Quick and back: a short gap while the split changes
    std::vector<double> bandL[B], bandR[B], dryL, dryR, outL, outR, mixV, repV, evenV;

    explicit Abacus(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        even.make(sr); quick.make(sr);
        for (auto& m : mem) m.make(5.4 * sr);   // seven 1/8 notes down to 40 BPM; a slower song stops at the most a rod holds
        mix.setTime(12, sr); rep.setTime(12, sr);
        for (auto& v : bandL) v.assign(kMax, 0); for (auto& v : bandR) v.assign(kMax, 0);
        for (auto* v : {&dryL, &dryR, &outL, &outR, &mixV, &repV, &evenV}) v->assign(kMax, 0);
        dsp::FracKernel::get();
    }
    void read() {
        static const char* const K[B] = {"b0", "b1", "b2", "b3", "b4", "b5", "b6", "b7"};
        auto num = [&](const char* k, double d) { const double v = p.nnNum(k, d); return std::isfinite(v) ? v : d; };
        for (int k = 0; k < B; k++) beat[k] = tape::clamp(num(K[k], 0), 0, 7);
        slide = tape::clamp(num("slide", 100) / 100, 0, 1);
        wide = tape::clamp(num("width", 50) / 100, 0, 1);
        step = stepBeats(p.orStr("step", "1/16"));
        mix.set(tape::clamp(num("mix", 100) / 100, 0, 1));
        rep.set(.93 * tape::clamp(num("rep", 0) / 100, 0, 1));
        const bool q = p.is("split", "quick");
        if (first) { isQuick = q; mix.snap(mix.target); rep.snap(rep.target); }
        swap = q != isQuick;
    }
    void set(const JValue& np) override { Processor::set(np); read(); }
    int steps(int k) const { return (int)std::lround(beat[k] * slide); }
    int lateNow() const { return isQuick ? 0 : even.late; }
    int lookAhead() const override { return p.is("split", "quick") ? 0 : even.late; }
    Read target(int k) const {
        Read r; const int s = steps(k);
        if (!s) return r;
        const double bpm = double(c.bpm) > 1 ? double(c.bpm) : 120;
        const double one = step * 60 / bpm * sr;
        r.d = r.want = std::min((double)std::lround(s * one), std::floor(mem[k].most() / one) * one);
        // the two sides in turn, the two lowest rods stay in the middle; both together keep the band's level
        const double x = k < 2 ? 0 : (k & 1 ? 1 : -1) * wide * .85, a = (x + 1) * M_PI / 4;
        // two bands that meet add up in level where they overlap, but only while both are equally late: apart they lose a part
        // of their power there, and the moved one brings it back
        int apart = 0; if (k > 0) apart += steps(k - 1) != s; if (k < B - 1) apart += steps(k + 1) != s;
        const double g = std::pow(10.0, apart * (isQuick ? kSideDbQuick : kSideDb) / 20);
        r.pl = r.tl = std::cos(a) * M_SQRT2 * g; r.pr = r.tr = std::sin(a) * M_SQRT2 * g;
        return r;
    }
    static bool same(const Read& a, const Read& b) { return a.want == b.want; }
    // the same steps, only the tempo or the side has moved a little: the read follows without a splice
    bool drift(const Read& a, const Read& b) const { return a.want > 0 && b.want > 0 && std::fabs(a.want - b.want) < .004 * sr; }

    void begin(int k) {   // the bead's new place is taken now
        Rod& q = rod[k];
        if (q.fades) { q.arm = 0; return; }   // the last change is not done: right after it
        q.arm = -1;
        const Read t = target(k);
        if (same(q.a, t)) return;
        q.b = t; q.at = 0; q.fades = true;
        q.len = std::max(1, (int)std::lround(kFadeMs[k] * .001 * sr));
        // the present band as a read of 0 frames ago holds no echoes; the memory does, and is near enough to weigh by
        q.like = tape::likeness(mem[k], q.a.d, t.d, std::min(q.len * 2, 2048));
    }
    void get(int k, const Read& r, double bl, double br, double& l, double& rr) const {
        if (r.want <= 0) { l = bl; rr = br; return; }   // down: the band as it is
        mem[k].read(r.d - 1, l, rr);                    // the memory's newest frame is the one before this
    }
    static void glide(Read& r) {   // after a tempo that moves, .02 frames per frame at the most
        const double e = r.want - r.d;
        if (std::fabs(e) < 1e-3) { r.d = r.want; return; }
        const double s = tape::clamp(e * .001, -.02, .02);
        r.d += std::fabs(s) < 5e-4 ? std::copysign(std::min(5e-4, std::fabs(e)), e) : s;
    }
    template <class S> void split(S& s, const float* L, const float* R, int n) {
        for (int i = 0; i < n; i++) {
            V2 d, o[B]; s.tick(v2((double)L[i], (double)R[i]), d, o);
            dryL[i] = d[0]; dryR[i] = d[1];
            for (int k = 0; k < B; k++) { bandL[k][i] = o[k][0]; bandR[k][i] = o[k][1]; }
            if (swap) hush = std::max(0.0, hush - 1 / (.006 * sr));
            else if (hold > 0) hold--;
            else if (hush < 1) hush = std::min(1.0, hush + 1 / (.006 * sr));
            if (hush < 1) {   // what the beads hold back already goes on; only the present goes out and comes in again
                const double g = hush * hush * (3 - 2 * hush);
                dryL[i] *= g; dryR[i] *= g; for (int k = 0; k < B; k++) { bandL[k][i] *= g; bandR[k][i] *= g; }
            }
        }
    }
    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (first) { read(); first = false; for (int k = 0; k < B; k++) rod[k].a = target(k); }
        while (n > kMax) { process(L, R, oL, oR, kMax); L += kMax; R += kMax; oL += kMax; oR += kMax; n -= kMax; }
        const double bpm = double(c.bpm) > 1 ? double(c.bpm) : 120, bpf = bpm / 60 / sr, at = double(c.beat0) + (winStart + winOff) * bpf;
        const bool plays = RenderContext::rolling();
        if (isQuick) split(quick, L, R, n); else split(even, L, R, n);

        // where in this call a 1/32 note starts, and what stands still or drifts meanwhile
        int note = -1;
        const long long g = (long long)std::floor((at + (n - 1) * bpf) / .125 + 1e-7);
        if (g != grid) { const double f = (double)g * .125; note = (int)tape::clamp(std::ceil((f - at) / bpf - 1e-6), 0, n - 1); grid = g; }
        for (int k = 0; k < B; k++) {
            Rod& q = rod[k]; const Read t = target(k);
            if (!q.fades && drift(q.a, t)) { q.a.want = t.want; q.a.tl = t.pl; q.a.tr = t.pr; }
            else if (!q.fades && q.arm < 0 && !same(q.a, t)) {
                if (!plays) q.arm = 0;
                else if (note >= 0) {   // finished when the note is heard
                    const int len = (int)std::lround(kFadeMs[k] * .001 * sr);
                    q.arm = note + std::max((int)(.003 * sr), lateNow() - len);
                }
            }
        }
        for (int i = 0; i < n; i++) { mixV[i] = mix.tick(); repV[i] = rep.tick(); evenV[i] = std::sqrt(1 - repV[i] * repV[i]); outL[i] = outR[i] = 0; }

        const double side = 1 - std::exp(-1 / (.015 * sr));
        bool moved = false;
        for (int k = 0; k < B; k++) {
            Rod& q = rod[k]; tape::Ring& m = mem[k];
            const double* bl = bandL[k].data(); const double* br = bandR[k].data();
            float pk = 0;
            for (int i = 0; i < n; i++) {
                if (q.arm >= 0 && q.arm-- == 0) begin(k);
                if (q.a.want <= 0 && !q.fades) {   // at rest: the memory goes on, nothing is added
                    m.push((float)bl[i], (float)br[i]);
                    const float v = (float)std::fabs(bl[i] + br[i]); if (v > pk) pk = v;
                    continue;
                }
                moved = true;
                if (q.a.d != q.a.want) glide(q.a);
                q.a.pl += side * (q.a.tl - q.a.pl); q.a.pr += side * (q.a.tr - q.a.pr);
                double l, r, el = 0, er = 0;
                get(k, q.a, bl[i], br[i], l, r);
                double yl, yr;
                if (q.fades) {
                    double l1, r1, g0, g1;
                    get(k, q.b, bl[i], br[i], l1, r1);
                    tape::spliceGains((double)(q.at + 1) / (q.len + 1), q.like, g0, g1);
                    const double e0 = q.a.want > 0 ? evenV[i] * g0 : g0, e1 = q.b.want > 0 ? evenV[i] * g1 : g1;
                    yl = l * q.a.pl * e0 + l1 * q.b.pl * e1; yr = r * q.a.pr * e0 + r1 * q.b.pr * e1;
                    if (q.a.want > 0) { el += l * g0; er += r * g0; }
                    if (q.b.want > 0) { el += l1 * g1; er += r1 * g1; }
                    if (++q.at >= q.len) { q.a = q.b; q.fades = false; }
                } else { yl = l * q.a.pl * evenV[i]; yr = r * q.a.pr * evenV[i]; el = l; er = r; }
                m.push((float)(bl[i] + el * repV[i]), (float)(br[i] + er * repV[i]));
                outL[i] += yl - bl[i]; outR[i] += yr - br[i];
                const float v = (float)std::fabs(yl + yr); if (v > pk) pk = v;
            }
            if (pk > q.peak) q.peak = pk;
        }

        const double fade = 1 / (.02 * sr);
        for (int i = 0; i < n; i++) {
            double dl = dryL[i], dr = dryR[i];
            if (isQuick) {   // the bands are turned in phase: the sound they stand on turns with them while one is up
                const double to = moved && mixV[i] > 0 ? 1 : 0;
                if (base != to) base = to > base ? std::min(1.0, base + fade) : std::max(0.0, base - fade);
                if (base > 0) { double tl = 0, tr = 0; for (int k = 0; k < B; k++) { tl += bandL[k][i]; tr += bandR[k][i]; } const double t = base * base * (3 - 2 * base); dl += t * (tl - dl); dr += t * (tr - dr); }
            }
            double yl = dl + mixV[i] * outL[i], yr = dr + mixV[i] * outR[i];
            oL[i] = (float)yl; oR[i] = (float)yr;
        }
        if (swap && hush <= 0) {   // the other split starts from nothing, and is heard once its window is full
            swap = false; isQuick = !isQuick; base = 0;
            if (isQuick) quick.make(sr); else even.make(sr);
            hold = lateNow();
        }
        if (w0 += n; w0 >= 512) { w0 = 0; drSeq++; for (auto& q : rod) { q.shown = q.peak; q.peak = 0; } }
    }
    int w0 = 0;

    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { double d = 0; for (auto& q : rod) d = std::max(d, std::max(q.a.want, q.b.want)); return std::max(3.0, d / sr + .1); }
    // the display report: each rod's loudness now (dB) and the step it plays at
    uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override {
        seq = drSeq;
        for (int k = 0; k < B; k++) { o[k] = rod[k].shown > 1e-5f ? 20 * std::log10(rod[k].shown * .5f) : -100.f; o[B + k] = (float)(rod[k].fades ? rod[k].b.want > 0 : rod[k].a.want > 0); }
        return 2 * B;
    }
    void flushTiny() override { even.flushTiny(); quick.flushTiny(); z(hush); }
};

}  // namespace abac
}  // namespace al
