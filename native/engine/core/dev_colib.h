// Colibri ('colib', 25 Dec 2026): one to four birds that drink tiny loops from what was just played. A bird picks a flower, one
// sixteenth of the last two bars, repeats what sounded there in note values for a few beats, slower, as it is or an octave up,
// and flies on.
//
//   The garden   the last two bars, 32 sixteenths by their place in the song. Each knows the frame it began at, how loud it was
//                and where in it a hit starts (the jump of the energy over the top of the sound, 0.7 ms apart).
//   A sip        starts on the hit, 1.5 ms before it, and that hit lands exactly on the note value. Where a flower has no hit
//                (a held chord, a voice) the loop has no beginning to keep: it goes on where the wave fits best, up to 6 ms
//                beside, so a held note stays a held note. The splice's gains follow how alike the two sides are (tape_read.h).
//   The speed    a read of the memory with a 32-tap sinc; an octave up loses what would fold back before it is read.
//   The flight   which flower, which speed, a rest: from the song's place and `seed` alone, so an export is what was heard. A
//                bird only goes where there was sound.
//   A held bird  p1 to p4: the flower it stays on (0 to 31). It keeps the sound of it for itself; when the flower sounds again
//                two bars later it takes the new one, and when it is silent then it keeps the old. It sings while the song runs.
//   When         always; when I stop: the birds are quiet while something louder than a tenth of the last peaks comes in; or
//                between the notes: they already come when a note has fallen to a third of them.
//   Low cut      the birds leave the bass to what is played.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../../dsp/al_smooth.h"
#include "device.h"
#include "tape_read.h"

namespace al {
namespace colib {

constexpr int kBirds = 4, kSlots = 32;
constexpr double kTail = .03;   // seconds after a sip that its splice may still read: 10 ms at double speed, begun up to 6 ms beside
inline uint32_t mixed(uint32_t a, uint32_t b, uint32_t c) {   // a number by chance for a place
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu ^ (c + 0x165667B1u) * 0xC2B2AE35u;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15; return h;
}
inline double chance(uint32_t h) { return (h >> 8) * (1.0 / 16777216); }
inline double sipBeats(const std::string& s) { return s == "1/32" ? .125 : s == "1/16T" ? 1.0 / 6 : s == "1/8" ? .5 : s == "1/8T" ? 1.0 / 3 : s == "1/4" ? 1 : .25; }

struct Colibri : Processor {
    RenderContext& c; double sr;
    tape::Ring mem; long long now = 0;                      // now: frames written, the newest one's number (mem.w runs along)
    struct Slot { long long at = -1; float sum = 0, level = 0; int n = 0; } slot[kSlots]; int sl = -1;
    std::vector<float> hop; int hopLen, hopN = 0; float hopE = 0, dl = 0, dr = 0; long long hops = 0;   // the energy of the top, 32 frames each
    struct Read { double pos = 0, speed = 1, g = 0; bool own = false; };
    struct Bird {
        Read a, b; double x = 1, dx = 1, like = 0; bool on = false, was = false;    // a goes out while b comes in
        long long start = 0; double len = 0, speed = 1, level = 1; bool hit = false, back = false; int slotAt = -1;
        double next = -1e300; long long stay = INT64_MIN;
        tape::Ring keep; long long copy = 0, copyEnd = 0; int copyIn = 0; bool kept = false;
        float peak = 0, shown = 0;
    } bird[kBirds];
    dsp::Smoother mix, pan[kBirds], in[kBirds];
    int birds = 2, pin[kBirds]; double sip = .25, stay = 1, oct = .5, rev = 0; uint32_t seed = 1; int when = 0, how = 0; bool first = true;
    double lastBeat = -1e300, env = 0, top = 0, open = 1, slow = 1e-6;
    double s1[2] = {0, 0}, s2[2] = {0, 0}, hg = 0, hk = 1.4142135623730951, ha = 1; dsp::Smoother cut; int cutIn = 0;   // the wet sound's low cut

    explicit Colibri(RenderContext& cx) : c(cx), sr(cx.sampleRate) {
        mem.make(19.6 * sr);                                 // two bars, four beats of flight and one of a sip at 40 BPM
        for (auto& b : bird) b.keep.make(3.2 * sr);
        hopLen = sr > 70000 ? 64 : 32; hop.assign((size_t)(mem.size() / hopLen), 0.f);
        mix.setTime(12, sr); cut.setTime(20, sr); for (auto& q : pan) q.setTime(30, sr); for (auto& q : in) q.setTime(12, sr);
        for (int& q : pin) q = -1;
        dsp::FracKernel::get(); dsp::sincBank();
    }
    void read() {
        auto num = [&](const char* k, double d) { const double v = p.nnNum(k, d); return std::isfinite(v) ? v : d; };
        birds = (int)std::lround(tape::clamp(num("birds", 2), 1, kBirds));
        const double s = sipBeats(p.orStr("sip", "1/16")), q = tape::clamp(std::atof(p.orStr("stay", "2").c_str()), .5, 4);
        if (s != sip || q != stay) { sip = s; stay = q; for (auto& b : bird) b.next = -1e300; }   // every bird looks again where it is in its stay
        oct = tape::clamp(num("oct", 50) / 100, 0, 1); rev = tape::clamp(num("rev", 0) / 100, 0, 1);
        seed = (uint32_t)std::lround(tape::clamp(num("seed", 1), 1, 99)); when = p.is("when", "gaps") ? 1 : p.is("when", "between") ? 2 : 0; how = p.is("how", "up") ? 1 : p.is("how", "down") ? 2 : 0;
        cut.set(std::log(tape::clamp(num("lo", 90), 40, 1500)));
        mix.set(tape::clamp(num("mix", 45) / 100, 0, 1));
        const double w = tape::clamp(num("width", 70) / 100, 0, 1); static const double P[kBirds] = {-.75, .75, -.3, .4};
        static const char* const K[kBirds] = {"p1", "p2", "p3", "p4"};
        for (int k = 0; k < kBirds; k++) {
            pan[k].set(P[k] * w); in[k].set(k < birds);
            const int to = (int)std::lround(tape::clamp(num(K[k], 0), 0, kSlots)) - 1;      // 0: free, 1 to 32: the flower it stays on
            if (to != pin[k]) { pin[k] = to; bird[k].stay = INT64_MIN; bird[k].next = -1e300; bird[k].kept = false; }
        }
        if (first) { mix.snap(mix.target); cut.snap(cut.target); for (int k = 0; k < kBirds; k++) { pan[k].snap(pan[k].target); in[k].snap(in[k].target); } }
    }
    void set(const JValue& np) override { Processor::set(np); read(); }
    bool runsOnSilence() const override { return true; }
    double tailSleepSec() const override { return 14 * 60 / std::max(20.0, double(c.bpm)); }

    float hopAt(long long h) const { return h < 0 || h >= hops || hops - h >= (long long)hop.size() ? 0.f : hop[(size_t)(h % (long long)hop.size())]; }
    // the strongest hit from frame a to frame b, or -1
    long long hitIn(long long a, long long b) const {
        long long best = -1; float most = 2.5f;              // at least 4 dB over all of the 13 ms before: more than the swing of a deep tone
        auto before = [&](long long h) { float m = 1e-9f; for (int k = 1; k <= 20; k++) m = std::max(m, hopAt(h - k)); return m; };
        float loud = 1e-9f; for (long long h = a / hopLen; h <= b / hopLen + 24; h++) loud = std::max(loud, hopAt(h));
        for (long long h = a / hopLen; h <= b / hopLen; h++) {
            const float e = std::max(hopAt(h), hopAt(h + 1)), was = before(h);
            if (e > .06f * loud && e / was > most && hopAt(h) > 1.6f * was) { most = std::min(e / was, 400.f) * 1.5f; best = h; }   // a later one only where it is clearly stronger
        }
        if (best < 0) return -1;
        // and in there the frame where it leaves the ground
        auto rise = [&](long long i) { const unsigned u = (unsigned)i & (unsigned)mem.mask, w = (u - 1) & (unsigned)mem.mask; return std::fabs(mem.l[u] - mem.l[w]) + std::fabs(mem.r[u] - mem.r[w]); };
        const long long x0 = std::max<long long>(1, best * hopLen - hopLen), x1 = std::min(now, best * hopLen + 2 * hopLen);
        float m = 0; for (long long i = x0; i < x1; i++) m = std::max(m, rise(i));
        for (long long i = x0; i < x1; i++) if (rise(i) >= .2f * m) return i;
        return best * hopLen;
    }
    double rmsOf(long long a, double len) const {
        double e = 0; const int step = std::max(1, (int)(len / 256)); int n = 0;
        for (int i = 0; i < (int)len; i += step, n++) { const unsigned q = (unsigned)(a + i) & (unsigned)mem.mask; e += (double)mem.l[q] * mem.l[q] + (double)mem.r[q] * mem.r[q]; }
        return std::sqrt(e / std::max(1, 2 * n));
    }
    // is there a sound at flower s that a bird can drink, `need` frames long, now?
    bool ripe(int s, double need) const {
        const Slot& q = slot[s]; const double age = (double)(now - q.at);
        return q.at >= 0 && age > need + kTail * sr && age + (stay + 1) * 60 / bpm() * sr < mem.most() && age < 9 * 60 / bpm() * sr;
    }
    double bpm() const { return double(c.bpm) > 1 ? double(c.bpm) : 120; }

    void choose(int k, long long at) {    // a new stay begins: where to?
        Bird& b = bird[k]; const double beat = 60 / bpm() * sr;
        float loud = 0; for (auto& q : slot) loud = std::max(loud, q.level);
        const uint32_t h = mixed(seed * 7u + (uint32_t)k, (uint32_t)at, (uint32_t)k);
        const double r = chance(h), sp = chance(mixed(h, 1, 2)), v = how == 1 ? (r < oct ? 2 : 1) : how == 2 ? (r < oct ? .5 : 1) : r < oct * .4 ? 2 : r < oct * .75 ? .5 : 1;
        const double len = std::min(sip * beat * v, 2.9 * sr); const float least = std::max(.003f, loud * .06f);
        int to = -1;
        if (pin[k] >= 0) {
            if (ripe(pin[k], len) && slot[pin[k]].level > least) to = pin[k];
            else if (b.slotAt == pin[k] && b.kept && b.b.g > 0 && RenderContext::rolling()) { b.back = false; return; }   // silent now: it keeps what it has
        } else if (birds < 2 || chance(mixed(h, 5, 6)) > .14) {
            long long hitAt = -1;
            for (uint32_t i = 0; i < 10; i++) {
                const int s = (int)(mixed(h, 11 + i, 3) % kSlots); if (!ripe(s, len) || slot[s].level < least) continue;
                const long long f = hitIn(slot[s].at - (long long)(.03 * beat), slot[s].at + (long long)(.14 * beat));
                if (to < 0 || (f >= 0 && hitAt < 0)) { to = s; hitAt = f; }
                if (hitAt >= 0) break;
            }
        }
        b.slotAt = to; b.kept = false; b.copyIn = 0;
        if (to < 0) { b.len = 0; return; }
        const long long f = hitIn(slot[to].at - (long long)(.03 * beat), slot[to].at + (long long)(.14 * beat));
        b.hit = f >= 0; b.start = b.hit ? f : slot[to].at;
        if ((double)(now - b.start) < len + kTail * sr) b.start = now - (long long)(len + kTail * sr);
        b.speed = v; b.len = len; b.back = sp < rev * .5;
        const double is = rmsOf(b.start, len) + 1e-6; b.level = tape::clamp(std::sqrt(slow / is), .5, 2.2) * (v == 2 ? .8 : 1);
        if (pin[k] >= 0) { b.copy = b.start - (long long)(.02 * sr); b.copyEnd = b.start + (long long)(len + kTail * sr); b.copyIn = (int)(.03 * sr); }
    }
    const tape::Ring& of(int k, const Read& q) const { return q.own ? bird[k].keep : mem; }
    void sipOn(int k, long long at, int nth, double through) {   // the loop begins again
        Bird& b = bird[k];
        if (b.len <= 0) {         // it rests: the last sip ends softly
            if (!b.on || b.b.g <= 0) { b.on = false; return; }
            b.a = b.b; b.b.g = 0; b.was = true; b.like = 0; b.x = 0; b.dx = 1 / (.012 * sr); return;
        }
        const uint32_t h = mixed(seed + 77u * (uint32_t)k, (uint32_t)at, (uint32_t)nth);
        b.a = b.b; Read n; n.g = b.level * (nth ? .7 + .3 * chance(h) : 1) * (1 - .3 * through); n.speed = b.back ? -b.speed : b.speed; n.own = b.kept;
        n.pos = b.back ? (double)b.start + b.len : (double)b.start - (b.hit ? .0015 * sr * b.speed : 0);
        b.like = 0; b.was = b.on; double ms = 4;
        if (b.on && !b.hit) {     // where the wave goes on best, 6 ms around
            const tape::Ring& A = of(k, b.a); const tape::Ring& N = of(k, n);
            const int look = (int)(.006 * sr), len = (int)(.010 * sr), step = std::max(1, len / 80), dir = b.back ? -1 : 1; const long long p0 = (long long)b.a.pos;
            auto fits = [&](int d) { double xy = 0, yy = 1e-12, xx = 1e-12; const long long q0 = (long long)n.pos + d;
                for (int i = 0; i < len; i += step) { const unsigned u = (unsigned)(p0 + dir * i) & (unsigned)A.mask, w = (unsigned)(q0 + dir * i) & (unsigned)N.mask; const double x = A.l[u] + A.r[u], y = N.l[w] + N.r[w]; xy += x * y; xx += x * x; yy += y * y; }
                return xy / std::sqrt(xx * yy); };
            if ((b.a.speed < 0) == b.back) {
                int best = 0; double m = -2; for (int d = -look; d <= look; d += 6) { const double v = fits(d); if (v > m) { m = v; best = d; } }
                const int mid = best; for (int d = mid - 5; d <= mid + 5; d++) { const double v = fits(d); if (v > m) { m = v; best = d; } }
                n.pos += best; b.like = m; ms = 10;
            }
        }
        if (b.hit && b.back) ms = 6;
        b.b = n; b.on = true; b.x = 0; b.dx = 1 / std::max(8.0, std::min(ms * .001 * sr, .4 * sip * 60 / bpm() * sr));
    }
    void step(Read& q) { q.pos += q.speed; }
    void get(int k, const Read& q, double& l, double& r) const {
        const double f = std::floor(q.pos); of(k, q).readAt((unsigned)(long long)f, q.pos - f, q.speed, l, r);
    }

    void process(const float* L, const float* R, float* oL, float* oR, int n) override {
        if (first) { read(); first = false; }
        const double bpf = bpm() / 60 / sr, at = double(c.beat0) + (winStart + winOff) * bpf, pre = .0015 * sr * bpf;
        if (std::fabs(at - lastBeat) > .02) { sl = -1; for (auto& b : bird) b.next = -1e300; }   // the song went elsewhere
        lastBeat = at + n * bpf;
        const double fast = 1 - std::exp(-1 / (.004 * sr)), rel = 1 - std::exp(-1 / ((when == 2 ? .04 : .12) * sr)), forget = std::exp(-1 / (4 * sr));
        const double hush = when == 2 ? .33 : .1, op = 1 - std::exp(-1 / ((when == 2 ? .04 : .12) * sr)), cl = 1 - std::exp(-1 / (.03 * sr)), avg = 1 - std::exp(-1 / (1.5 * sr));
        for (int i = 0; i < n; i++) {
            const float il = L[i], ir = R[i]; const double beat = at + i * bpf;
            mem.push(il, ir); now++;
            // the garden
            const long long six = (long long)std::floor(beat * 4 + 1e-6); const int s = (int)(((six % kSlots) + kSlots) % kSlots);
            if (s != sl) { sl = s; slot[s].at = now; slot[s].sum = 0; slot[s].n = 0; slot[s].level = 0; }
            { Slot& q = slot[s]; q.sum += il * il + ir * ir; if (++q.n % 256 == 0) q.level = std::sqrt(q.sum / (2.f * (float)q.n)); }
            const float a = il - dl, d = ir - dr; dl = il; dr = ir; hopE += a * a + d * d;
            if (++hopN >= hopLen) { hop[(size_t)(now / hopLen % (long long)hop.size())] = hopE; hops = now / hopLen + 1; hopE = 0; hopN = (int)(now % hopLen); }
            const double lv = std::max(std::fabs((double)il), std::fabs((double)ir));
            env += (lv > env ? fast : rel) * (lv - env); top = std::max(top * forget, env);
            const double pw = .5 * ((double)il * il + (double)ir * ir); if (pw > 1e-7) slow += avg * (std::sqrt(pw) - slow);
            const double want = !when || env < 1e-3 || env < hush * top ? 1 : 0; open += (want > open ? op : cl) * (want - open);

            double wl = 0, wr = 0, there = 0;
            for (int k = 0; k < kBirds; k++) {
                Bird& b = bird[k]; const double here = in[k].tick(), pn = pan[k].tick(); there += here;
                if (k >= birds && here < 1e-4) { b.on = false; b.stay = INT64_MIN; b.next = -1e300; continue; }
                if (b.x >= 1 && (beat + pre >= b.next - 1e-9 || b.next - beat > 8)) {   // never into a splice: after a jump of the song it waits for its end
                    const double off = std::floor(k * stay / birds / sip) * sip, u = beat + pre + off; const long long st = (long long)std::floor(u / stay + 1e-7);
                    const double into = std::max(0.0, u - st * stay); const int nth = (int)std::floor(into / sip + 1e-6);
                    if (st != b.stay) { b.stay = st; choose(k, st); }
                    sipOn(k, st, nth, into / stay);
                    b.next = std::min((st + 1) * stay, st * stay + (nth + 1) * sip) - off;
                }
                if (b.copyIn > 0 && --b.copyIn == 0) b.copyIn = -1;
                if (b.copyIn < 0) {                         // a held bird takes its sound along, four frames at a time
                    for (int q = 0; q < 4 && b.copy < b.copyEnd; q++, b.copy++) { const unsigned u = (unsigned)b.copy; b.keep.l[u & (unsigned)b.keep.mask] = mem.l[u & (unsigned)mem.mask]; b.keep.r[u & (unsigned)b.keep.mask] = mem.r[u & (unsigned)mem.mask]; }
                    if (b.copy >= b.copyEnd) { b.copyIn = 0; b.kept = true; }
                }
                if (!b.on) continue;
                double l, r; get(k, b.b, l, r); step(b.b); l *= b.b.g; r *= b.b.g;
                if (b.x < 1) {
                    double g0, g1; b.x = std::min(1.0, b.x + b.dx); tape::spliceGains(b.x, b.like, g0, g1);
                    double l0 = 0, r0 = 0; if (b.was) { get(k, b.a, l0, r0); step(b.a); l0 *= b.a.g; r0 *= b.a.g; }
                    l = l * g1 + l0 * g0; r = r * g1 + r0 * g0; if (b.x >= 1 && b.b.g <= 0) b.on = false;
                }
                const double g = here, x = (pn + 1) * M_PI / 4, gl = std::cos(x) * M_SQRT2 * g, gr = std::sin(x) * M_SQRT2 * g;
                // a bird sits at one place: its two sides come together as far as it is to the side
                const double m = .5 * (l + r), t = std::fabs(pn); l += t * (m - l); r += t * (m - r);
                wl += l * gl; wr += r * gr;
                const float pk = (float)(g * open * std::max(std::fabs(l), std::fabs(r))); if (pk > b.peak) b.peak = pk;
            }
            const double crowd = open / std::sqrt(std::max(1.0, there)); wl *= crowd; wr *= crowd;   // four birds are as loud as one
            const double at1 = cut.tick(); if (--cutIn <= 0) { cutIn = 16; hg = std::tan(M_PI * std::exp(at1) / sr); ha = 1 / (1 + hg * (hg + hk)); }
            double* W[2] = {&wl, &wr};
            for (int q = 0; q < 2; q++) { const double v = *W[q], hp = (v - (hk + hg) * s1[q] - s2[q]) * ha, bp = hg * hp + s1[q], lp = hg * bp + s2[q]; s1[q] = hg * hp + bp; s2[q] = hg * bp + lp; *W[q] = hp; }
            const double m = mix.tick();
            if (m <= 0) { oL[i] = il; oR[i] = ir; continue; }
            const double dry = m <= .5 ? 1 : 2 - 2 * m, wet = m <= .5 ? 1.8 * m : .9 * (.5 + m);   // alone the birds are half as loud again
            oL[i] = (float)(il * dry + wl * wet); oR[i] = (float)(ir * dry + wr * wet);
        }
        if (w0 += n; w0 >= 1024) { w0 = 0; drSeq++; for (auto& b : bird) { b.shown = b.peak; b.peak = 0; } }
    }
    int w0 = 0;
    // the display report: the 32 flowers' levels, the sixteenth the song is at, then for each bird its flower (-1: none), its
    // speed (minus: backwards) and how loud it sings
    uint32_t drSeq = 0;
    int drRead(float* o, uint32_t& seq) const override {
        seq = drSeq; for (int k = 0; k < kSlots; k++) o[k] = slot[k].level; o[kSlots] = (float)sl;
        for (int k = 0; k < kBirds; k++) { const Bird& b = bird[k]; float* q = o + kSlots + 1 + 3 * k; q[0] = k < birds && b.on ? (float)b.slotAt : -1.f; q[1] = (float)(b.back ? -b.speed : b.speed); q[2] = b.shown; }
        return kSlots + 1 + 3 * kBirds;
    }
    void flushTiny() override { for (double* v : {&s1[0], &s1[1], &s2[0], &s2[1], &env, &top}) if (std::fabs(*v) < 1e-25) *v = 0; }
};

}  // namespace colib
}  // namespace al
