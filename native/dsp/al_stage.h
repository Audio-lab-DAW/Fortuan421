// SPDX-License-Identifier: GPL-3.0-or-later
// The sound of the Mixer's Stage ("Space"): a sound placed in a room (Placer) and the room's long ring (Tail).
// The room's own maths are in al_stage_room.h; the engine's devices around these two are in engine/core/dev_stage.h.
// docs/stage-space.md says why it is built this way and what was measured. Written for Fortuan from published methods,
// no code taken from elsewhere:
//   - Tail: a feedback delay network (Gerzon 1971; Stautner and Puckette 1982; Jot and Chaigne 1991) of 32 delay lines
//     mixed by a Hadamard matrix, each line losing exactly what the room loses per second at low, mid and high
//     frequencies; in front of it a lossless many-channel diffuser (delays and Hadamard mixes in steps) so the ring is
//     dense from its first moment.
//   - Placer: the direct sound, and the first echoes one by one from the room's mirror sources, each with its own
//     delay, wall losses, air, the direction it left the sound in and the direction it reaches the listener from.
//     What the walls scatter goes through a short sparse filter of random signs ("velvet noise", Karjalainen and
//     Jarvelainen 2007), a different one for each ear.
// Float in and out, no allocation and no locks after make(): both may run on the audio thread.
#pragma once
#include <cstdint>
#include <cstring>
#include <vector>
#include "al_stage_room.h"

namespace al { namespace stage {

// How much room is heard, against the plain physics of a sound that sends the same in every direction.
// A voice, an instrument or a loudspeaker faces the listener: less of it goes to the walls (see kDirK), and a mix
// wants its sounds clearer than a seat in the audience. Decibels.
constexpr double kEarlyDb = -7.0;      // the first echoes
constexpr double kLateDb = -7.0;       // the tail (the same: the room's first 30 ms then hold the share of its sound that a real room's do)
// how much of a sound goes sideways and backwards at low, mid, high: 1 - k + k cos(angle); 0 = the same everywhere
constexpr double kDirK[3] = {0.25, 0.5, 0.62};
// echoes that would colour the sound (see Placer::aim): how much of such an echo is scattered at most, and how soon is "soon"
constexpr double kCombShare = 0.65, kCombTime = 0.006, kLowTame = 0.8;

// The direct sound's deepest lows stay whole from here down (a gentle shelf, fitted so that with the ring's and the
// echoes' steeper low cuts the octaves from 31 to 250 Hz come out as loud as they went in).
constexpr double kSubF = 90.0;
// The echoes' own low cut (12 dB an octave). On two loudspeakers the lows of an early echo cannot be heard as space,
// only as a colouring of the bass: so the echoes leave the bass alone, and the ring (from kTailCut up) carries the warmth.
constexpr double kEchoCut = 180.0;
// below this the room is left out: the deepest lows of a sound go straight to the listener and never into the echoes or the ring
constexpr double kTailCut = 100.0;

inline double dbAmp(double db) { return std::pow(10.0, db * 0.05); }

// a small random number maker of its own (the same numbers on every machine and in every run)
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    double uni() { return (double)next() * (1.0 / 4294967296.0); }
    int sign() { return (next() >> 16) & 1 ? 1 : -1; }
};

inline bool isPrime(int n) {
    if (n < 2) return false;
    if (n % 2 == 0) return n == 2;
    for (int d = 3; (long)d * d <= n; d += 2) if (n % d == 0) return false;
    return true;
}

// in-place Hadamard mix of N rows of n samples (N a power of two), scaled so energy is kept. Two of its steps
// in one pass over the rows (half the trips to memory) and the scale in the last one: the same sums in the same order.
inline void hadamardRows(float* const* row, int N, int n) {
    const float k = 1.f / std::sqrt((float)N);
    int h = 1;
    for (; h * 4 <= N; h <<= 2) {
        const bool last = h * 4 == N;
        for (int i = 0; i < N; i += h << 2) for (int j = i; j < i + h; j++) {
            float* a = row[j]; float* b = row[j + h]; float* c = row[j + 2 * h]; float* d = row[j + 3 * h];
            if (last) for (int t = 0; t < n; t++) {
                const float s0 = a[t] + b[t], d0 = a[t] - b[t], s1 = c[t] + d[t], d1 = c[t] - d[t];
                a[t] = (s0 + s1) * k; b[t] = (d0 + d1) * k; c[t] = (s0 - s1) * k; d[t] = (d0 - d1) * k;
            } else for (int t = 0; t < n; t++) {
                const float s0 = a[t] + b[t], d0 = a[t] - b[t], s1 = c[t] + d[t], d1 = c[t] - d[t];
                a[t] = s0 + s1; b[t] = d0 + d1; c[t] = s0 - s1; d[t] = d0 - d1;
            }
        }
    }
    if (h < N) for (int j = 0; j < h; j++) {      // one step of two is left (N = 8, 32)
        float* a = row[j]; float* b = row[j + h];
        for (int t = 0; t < n; t++) { const float x = a[t], y = b[t]; a[t] = (x + y) * k; b[t] = (x - y) * k; }
    }
}

// a delay memory written twice (at i and at i + size), so any run of samples is read in one piece and the taps'
// loops are plain runs the compiler turns into vector code
struct Mirror {
    std::vector<float> buf; int size = 0, w = 0;
    void init(int n) { size = n; buf.assign((size_t)n * 2, 0.f); w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.f); }
    void write(const float* x, int n) {
        const int first = std::min(n, size - w);
        std::memcpy(buf.data() + w, x, (size_t)first * sizeof(float));
        std::memcpy(buf.data() + w + size, x, (size_t)first * sizeof(float));
        if (n > first) {
            std::memcpy(buf.data(), x + first, (size_t)(n - first) * sizeof(float));
            std::memcpy(buf.data() + size, x + first, (size_t)(n - first) * sizeof(float));
        }
        w += n; if (w >= size) w -= size;
    }
    // the run that starts `back` samples before the write point (back from 1 to size)
    const float* past(int back) const { int i = w - back; if (i < 0) i += size; return buf.data() + i; }
};

// The same for a delay that is never read in runs longer than `run`: only the first `run` samples are kept twice (after the
// end, so a run over the seam is still one piece). Half the memory and half the writing of a Mirror.
struct LineMem {
    std::vector<float> buf; int size = 0, w = 0, run = 0;
    void init(int n, int longest) { size = n; run = longest; buf.assign((size_t)n + (size_t)longest, 0.f); w = 0; }
    void clear() { std::fill(buf.begin(), buf.end(), 0.f); }
    void write(const float* x, int n) {
        const int first = std::min(n, size - w);
        put(w, x, first);
        if (n > first) put(0, x + first, n - first);
        w += n; if (w >= size) w -= size;
    }
    // the run (of `run` samples at most) that starts `back` samples before the write point (back from 1 to size)
    const float* past(int back) const { int i = w - back; if (i < 0) i += size; return buf.data() + i; }
  private:
    void put(int at, const float* x, int n) {
        std::memcpy(buf.data() + at, x, (size_t)n * sizeof(float));
        if (at < run) std::memcpy(buf.data() + size + at, x, (size_t)std::min(n, run - at) * sizeof(float));
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// The room's long ring
// ---------------------------------------------------------------------------------------------------------------------
struct TailSet {
    int room = 1, wall = 0;
    double size = 1, tail = 1;     // the room's size and tail length (1 = the room's own)
    double amtDb = 0;              // room amount
    bool headphones = false;
    bool operator==(const TailSet& o) const { return room == o.room && wall == o.wall && size == o.size && tail == o.tail && amtDb == o.amtDb && headphones == o.headphones; }
};

// the share of a facing sound's power that goes everywhere, against a sound that sends its facing level all round
inline double dirPower(int b) { const double k = kDirK[b]; return (1 - k) * (1 - k) + k * k / 3; }

// What the ring is built from for one room at one sample rate: the delay lines' lengths, the diffuser's, the signs,
// and how loud the ring is. The Placer works out the same plan to know how much ring a sound will get.
struct TailPlan {
    static constexpr int kLines = 32, kSide = kLines / 2, kCh = 4, kSteps = 4, kChunk = 64;
    int len[kLines] = {}, outSign[kLines] = {}, inSign[kLines] = {};
    int dlen[2][kSteps][kCh] = {}, dsign[2][kSteps][kCh] = {};
    double tMin = 0.015, tMax = 0.09, sr = 48000;
    double gain = 0;        // on the lines' output, at room amount 0 dB
    double energy = 0;      // the whole ring of a sound 1 m away against its direct sound (mid frequencies, room amount 0 dB)
    double energy3[3] = {}; // the same at low, mid and high (the ring is longer or shorter there, and gets less of the highs)
    double start = 0;       // seconds after the direct sound at which the ring begins

    static double maxLineSec() { return 0.40; }
    static double maxDifSec() { return 0.05; }

    // lengths: from half the time the room needs to turn single echoes into a ring up to several times that, each a
    // prime of its own (no two lines ever line up); they depend on the room's shape alone, so new walls keep what rings
    void lay(const Room& rm, double sampleRate) {
        sr = sampleRate;
        Rng rng(0x5747u + (uint32_t)rm.room * 977u);
        tMin = std::max(0.008, std::min(0.060, 0.50 * rm.tMix));
        tMax = std::min(maxLineSec() - 0.01, 6.5 * tMin);
        int used[kLines]; int nUsed = 0;
        for (int i = 0; i < kLines; i++) {
            // between even and logarithmic spacing: the ring starts level, without a bump
            const double u = (i + 0.15 + 0.7 * rng.uni()) / kLines, lin = tMin + (tMax - tMin) * u, lg = tMin * std::pow(tMax / tMin, u);
            int n = (int)std::lround((0.5 * lin + 0.5 * lg) * sr);
            n = std::max(n, kChunk + 1);
            for (;; n++) { if (!isPrime(n)) continue; bool dup = false; for (int k = 0; k < nUsed; k++) if (used[k] == n) dup = true; if (!dup) break; }
            used[nUsed++] = n;
            // lines 0..15 sound left, 16..31 right: the sorted lengths go left, right, left ... so both sides are alike
            const int at = (i & 1) * kSide + (i >> 1);
            len[at] = n; outSign[at] = rng.sign(); inSign[at] = rng.sign();
        }
        // the diffuser: four steps, each twice as long as the one before
        const double span = std::max(0.006, std::min(maxDifSec() * 0.9, 0.9 * tMin));
        for (int side = 0; side < 2; side++) for (int st = 0; st < kSteps; st++) {
            const double stepSpan = span * (double)(1 << st) / (double)((1 << kSteps) - 1);
            for (int c = 0; c < kCh; c++) {
                dlen[side][st][c] = std::max(0, (int)std::lround(stepSpan * sr * (c + rng.uni() * 0.9) / kCh));
                dsign[side][st][c] = rng.sign();
            }
        }
    }
    // Loudness, from the room's walls and tail length. The ring of a sound 1 m away starts at 16 pi / (0.161 V) x 13.8
    // a second of its direct sound's power and falls from there; a ring that holds the energy E sends E / (all the
    // lines' lengths together) out of each side.
    void level(const Room& rm) {
        if (rm.open) { gain = 0; energy = 0; energy3[0] = energy3[1] = energy3[2] = 0; start = 0; return; }
        long total = 0; for (int n : len) total += n;
        double first = 0; for (auto& st : dlen[0]) { double sum = 0; for (int d : st) sum += d; first += sum / kCh; }
        const double rate = 1 / rm.tAt(1000);
        // the diffuser makes the ring this late: it joins the fall where the fall has got to by then
        const double p0 = 16 * kPi * 13.8155 / (0.161 * rm.V * sr) * std::exp(-13.8155 * first / sr * rate);
        gain = std::sqrt(p0 * (double)total * 0.5 * dirPower(1)) * dbAmp(kLateDb + rm.mixDb);
        // what comes out in all: each trip through a line keeps a share of the energy, the mix spreads it evenly over
        // the lines, and each side hears a sixteenth of what passes through its sixteen lines
        // (what goes in at low and high against the mids: the ring's low cut at 180 Hz, and the highs of a facing sound)
        static const double F[3] = {180, 1000, 6000}; const double in[3] = {1 / (1 + std::pow(kTailCut / F[0], 4)), 1, dirPower(2) / dirPower(1)};
        for (int b = 0; b < 3; b++) {
            const double rt = 1 / rm.tAt(F[b]);
            double keep = 0; for (int n : len) keep += std::exp(-13.8155 * n / sr * rt); keep /= kLines;
            energy3[b] = gain * gain * in[b] * keep / (1 - keep) / kSide;
        }
        energy = energy3[1];
        start = (first + tMin * sr) / sr;
    }
};

// one first-order shelf: its level in decibels at any frequency stays in proportion to its full gain, so delay lines of
// different lengths lose the same decibels a second at every frequency (Jot 1991; Schlecht and Habets 2017)
struct Shelf1 {
    float b0 = 1, b1 = 0, a1 = 0, z = 0;
    // low: gain g below fc, 1 above. high: g above, 1 below. k: a plain gain on top
    void low(double g, double fc, double sr, double k = 1) { const double t = std::tan(kPi * fc / sr), q = std::sqrt(g), a0 = 1 + t / q; b0 = (float)(k * (1 + t * q) / a0); b1 = (float)(k * (t * q - 1) / a0); a1 = (float)((t / q - 1) / a0); }
    void high(double g, double fc, double sr, double k = 1) { const double t = std::tan(kPi * fc / sr), q = std::sqrt(g), a0 = 1 + t * q; b0 = (float)(k * g * (1 + t / q) / a0); b1 = (float)(k * g * (t / q - 1) / a0); a1 = (float)((t * q - 1) / a0); }
    inline float tick(float x) { const float y = b0 * x + z; z = b1 * x - a1 * y; return y; }
};

struct Tail {
    static constexpr int kLines = TailPlan::kLines, kSide = TailPlan::kSide, kCh = TailPlan::kCh, kSteps = TailPlan::kSteps, kChunk = TailPlan::kChunk;
    double sr = 48000;
    Room rm; TailPlan plan;
    TailSet cur; bool made = false, open = false;
    // lo, hi, air, ka: what the line loses on one trip. lo0 ...: the same for the walls it had, while new walls fade in
    struct Line { LineMem m; int len = 0; Shelf1 lo, hi; float air = 0, ka = 1; Shelf1 lo0, hi0; float air0 = 0, ka0 = 1; };
    Line line[kLines];
    struct DLine { LineMem m; int len = 0; float sign = 1; };
    DLine dif[2][kSteps][kCh];
    // the input: a low cut (second order, 100 Hz), and the highs as a sound that faces the listener sends them to the walls
    float hb0 = 1, hb1 = 0, hb2 = 0, ha1 = 0, ha2 = 0, hz1[2] = {}, hz2[2] = {}; Shelf1 inSh[2];
    // the output: gain (glides); on headphones the lows of left and right move together, as they do at two ears (hp glides too)
    float gain = 0, gainTo = 0, gK = 0, hp = 0, hpTo = 0, msK = 0, msM = 0, msS = 0;
    // Nothing changes in a step (a step in a ring is a click that rings):
    //   new walls, tail length: the lines lose the old and the new for kMorph chunks (about 20 ms), the new fading in;
    //     what is asked for meanwhile waits its turn (goal), so a slider that is dragged is a row of such fades;
    //   another room or size (the lines get other lengths): the ring fades out (30 ms), is emptied and rebuilt, and the
    //     sound is let in again softly, so the new room fills as if the sound had just begun.
    static constexpr int kMorph = 16;
    TailSet want, goal; bool pending = false; int morphLeft = 0, fadeLen = 1440, outPos = 0, inPos = 0;   // outPos: samples of the fade out still to go; inPos: of the way in
    // asleep when nothing rings
    long quiet = 0; bool asleep = true; long ringLen = 48000;
    float scr[kLines][kChunk]; float dscr[2][kCh][kChunk];

    void prepare(double sampleRate) {
        sr = sampleRate;
        const int maxLine = (int)(TailPlan::maxLineSec() * sr) + kChunk + 8;
        for (auto& l : line) l.m.init(maxLine, kChunk);
        const int maxDif = (int)(TailPlan::maxDifSec() * sr) + kChunk + 8;
        for (auto& side : dif) for (auto& st : side) for (auto& d : st) d.m.init(maxDif, kChunk);
        msK = (float)(1 - std::exp(-2 * kPi * 480.0 / sr));
        gK = (float)(1 - std::exp(-1 / (0.006 * sr)));
        fadeLen = std::max(kChunk, (int)(0.03 * sr / kChunk) * kChunk);
        const double w = std::tan(kPi * kTailCut / sr), q = 0.70710678, n = 1 / (1 + w / q + w * w);      // Butterworth high pass
        hb0 = (float)n; hb1 = (float)(-2 * n); hb2 = (float)n; ha1 = (float)(2 * (w * w - 1) * n); ha2 = (float)((1 - w / q + w * w) * n);
        for (auto& sh : inSh) sh.high(std::sqrt(dirPower(2) / dirPower(1)), kF2, sr);
    }
    void clear() {
        for (auto& l : line) { l.m.clear(); l.lo.z = l.hi.z = l.air = 0; l.lo0.z = l.hi0.z = l.air0 = 0; }
        morphLeft = 0;
        for (auto& side : dif) for (auto& st : side) for (auto& d : st) d.m.clear();
        hz1[0] = hz1[1] = hz2[0] = hz2[1] = msM = msS = 0; inSh[0].z = inSh[1].z = 0;
    }
    // the first call sets the room at once; later ones move to it without a step (see above)
    void set(const TailSet& s) {
        if (!made) { build(s); made = true; goal = s; gain = gainTo; hp = hpTo; return; }
        if (s == goal) return;
        goal = s;
        if (pending) { want = s; return; }
        if (asleep) { build(s, s.room != cur.room || s.size != cur.size); gain = gainTo; hp = hpTo; return; }
        if (s.room != cur.room || s.size != cur.size) { want = s; pending = true; outPos = fadeLen; }
        else if (morphLeft == 0) morph(s);       // else: when the fade that is running is done (chunk)
    }
    // walls, tail length, amount, headphones: the lines keep their lengths and what rings in them
    void morph(const TailSet& s) {
        const bool loss = s.wall != cur.wall || s.tail != cur.tail;
        if (loss) for (auto& l : line) { l.lo0 = l.lo; l.hi0 = l.hi; l.air0 = l.air; l.ka0 = l.ka; }
        build(s, false);
        if (loss) morphLeft = kMorph;
    }

    void build(const TailSet& s, bool lengths = true) {
        cur = s;
        rm.make(s.room, s.wall, s.size, s.tail);
        open = rm.open;
        if (lengths) {
            plan.lay(rm, sr);
            for (int i = 0; i < kLines; i++) line[i].len = std::min(plan.len[i], line[i].m.size - kChunk - 1);
            for (int a = 0; a < 2; a++) for (int b = 0; b < kSteps; b++) for (int c = 0; c < kCh; c++) { dif[a][b][c].len = std::min(plan.dlen[a][b][c], dif[a][b][c].m.size - kChunk - 1); dif[a][b][c].sign = (float)plan.dsign[a][b][c]; }
        }
        plan.level(rm);
        // what each line loses on one trip: to the walls at low, mid and high (two shelves), and to the air (a low pass that
        // takes at 8 kHz what the air takes there over the line's length; below, its loss falls with the square of the
        // frequency, as the air's does)
        const double ln1000 = 6.907755278982137, f8 = std::min(8000.0, 0.4 * sr), w8 = 2 * kPi * f8 / sr;
        for (auto& l : line) {
            double g[3]; for (int b = 0; b < 3; b++) g[b] = std::exp(-ln1000 * l.len / sr * rm.dec3[b]);
            l.lo.low(g[0] / g[1], kF1, sr, g[1]); l.hi.high(g[2] / g[1], kF2, sr);
            const double want = std::exp(-2 * ln1000 * l.len / sr * Room::airRate(f8));   // power kept at 8 kHz
            double lo = 0.02, hi = 1;          // y += k (x - y): |H|^2 = k^2 / (1 + (1-k)^2 - 2 (1-k) cos w)
            for (int it = 0; it < 40; it++) { const double k = 0.5 * (lo + hi), p = k * k / (1 + (1 - k) * (1 - k) - 2 * (1 - k) * std::cos(w8)); if (p < want) lo = k; else hi = k; }
            l.ka = (float)(0.5 * (lo + hi));
        }
        gainTo = (float)(plan.gain * dbAmp(s.amtDb)); hpTo = s.headphones ? 1.f : 0.f;
        ringLen = (long)((rm.tAt(100) * 1.6 + 0.3) * sr);
    }

    // in: what the sounds send to the room (stereo). out: the ring alone. May work in place.
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        for (int at = 0; at < n; at += kChunk) chunk(inL + at, inR + at, outL + at, outR + at, std::min((int)kChunk, n - at));
    }
    bool sleeping() const { return asleep; }

  private:
    // What a few lines lose on a trip, side by side. Each line's small filters wait for their own last sample, so one line
    // alone leaves the processor idle most of the time; several at once keep it busy. The same sums in the same order as
    // line by line, so not a bit of the sound depends on it.
    static constexpr int kWide = 8;      // two times four
    typedef float V4 __attribute__((vector_size(16)));      // four lines (gcc, clang and clang-cl know the type; every sum is a plain one per line)
    struct Losses {      // one set of filters for each of the lines
        V4 ka[2], e[2], lb0[2], lb1[2], la1[2], lz[2], hb0[2], hb1[2], ha1[2], hz[2];
        void get(int k, const Shelf1& lo, const Shelf1& hi, float air, float ka_) {
            const int j = k >> 2, m = k & 3;
            ka[j][m] = ka_; e[j][m] = air; lb0[j][m] = lo.b0; lb1[j][m] = lo.b1; la1[j][m] = lo.a1; lz[j][m] = lo.z; hb0[j][m] = hi.b0; hb1[j][m] = hi.b1; ha1[j][m] = hi.a1; hz[j][m] = hi.z;
        }
        inline V4 tick(int j, V4 u) {
            e[j] += ka[j] * (u - e[j]);
            const V4 w = lb0[j] * e[j] + lz[j]; lz[j] = lb1[j] * e[j] - la1[j] * w;
            const V4 v = hb0[j] * w + hz[j]; hz[j] = hb1[j] * w - ha1[j] * v;
            return v;
        }
    };
    void lose(int i, float* const* row, int n) {
        const float* r[kWide]; float* y[kWide]; Losses a = {};
        for (int k = 0; k < kWide; k++) { const Line& l = line[i + k]; r[k] = l.m.past(l.len); y[k] = row[i + k]; a.get(k, l.lo, l.hi, l.air, l.ka); }
        if (morphLeft > 0) {
            // new walls fade in over the old ones
            Losses b = {}; for (int k = 0; k < kWide; k++) { const Line& l = line[i + k]; b.get(k, l.lo0, l.hi0, l.air0, l.ka0); }
            const float f0 = (float)(kMorph - morphLeft) / (float)kMorph, df = 1.f / (float)(kMorph * kChunk);
            for (int t = 0; t < n; t++) {
                const V4 f = V4{} + (f0 + df * (float)(t + 1));
                for (int j = 0; j < 2; j++) {
                    const float* const* q = r + 4 * j; float* const* o = y + 4 * j;
                    const V4 u = {q[0][t], q[1][t], q[2][t], q[3][t]}, v0 = b.tick(j, u), v = v0 + (a.tick(j, u) - v0) * f;
                    o[0][t] = v[0]; o[1][t] = v[1]; o[2][t] = v[2]; o[3][t] = v[3];
                }
            }
            for (int k = 0; k < kWide; k++) { Line& l = line[i + k]; l.air0 = b.e[k >> 2][k & 3]; l.lo0.z = b.lz[k >> 2][k & 3]; l.hi0.z = b.hz[k >> 2][k & 3]; }
        } else for (int t = 0; t < n; t++) for (int j = 0; j < 2; j++) {
            const float* const* q = r + 4 * j; float* const* o = y + 4 * j;
            const V4 v = a.tick(j, V4{q[0][t], q[1][t], q[2][t], q[3][t]});
            o[0][t] = v[0]; o[1][t] = v[1]; o[2][t] = v[2]; o[3][t] = v[3];
        }
        for (int k = 0; k < kWide; k++) { Line& l = line[i + k]; l.air = a.e[k >> 2][k & 3]; l.lo.z = a.lz[k >> 2][k & 3]; l.hi.z = a.hz[k >> 2][k & 3]; }
    }

    void chunk(const float* inL, const float* inR, float* outL, float* outR, int n) {
        float peak = 0; for (int t = 0; t < n; t++) peak = std::max(peak, std::max(std::fabs(inL[t]), std::fabs(inR[t])));
        if (peak > 1e-7f) { quiet = 0; asleep = false; }
        if (asleep || open) {
            if (pending) { clear(); build(want); pending = false; outPos = inPos = 0; }
            if (!asleep) { clear(); asleep = true; }
            gain = gainTo; hp = hpTo;
            for (int t = 0; t < n; t++) outL[t] = outR[t] = 0;
            return;
        }
        // the input: low cut, then the highs as a facing sound sends them to the walls
        float x[2][kChunk];
        for (int ch = 0; ch < 2; ch++) {
            const float* in = ch ? inR : inL; float z1 = hz1[ch], z2 = hz2[ch]; Shelf1& sh = inSh[ch];
            for (int t = 0; t < n; t++) {
                const float v = in[t], y = hb0 * v + z1; z1 = hb1 * v - ha1 * y + z2; z2 = hb2 * v - ha2 * y;
                x[ch][t] = sh.tick(y);
            }
            hz1[ch] = z1; hz2[ch] = z2;
        }
        if (inPos > 0) {      // the way in after a new room: softly
            for (int t = 0; t < n; t++) { const float g = inPos > 0 ? 0.5f + 0.5f * std::cos((float)kPi * (float)inPos / (float)fadeLen) : 1.f; x[0][t] *= g; x[1][t] *= g; if (inPos > 0) inPos--; }
        }
        // the diffuser, each side on its own: four channels through four steps of delays and mixes
        for (int side = 0; side < 2; side++) {
            float* row[kCh];
            for (int c = 0; c < kCh; c++) { row[c] = dscr[side][c]; for (int t = 0; t < n; t++) row[c][t] = x[side][t] * 0.5f; }
            for (int st = 0; st < kSteps; st++) {
                for (int c = 0; c < kCh; c++) {
                    DLine& d = dif[side][st][c];
                    d.m.write(row[c], n);
                    const float* r = d.m.past(n + d.len); const float sg = d.sign;
                    for (int t = 0; t < n; t++) row[c][t] = r[t] * sg;
                }
                hadamardRows(row, kCh, n);
            }
        }
        // the lines: read, lose what the room loses, sound, mix, take the new sound in, write
        float* row[kLines];
        for (int i = 0; i < kLines; i++) row[i] = scr[i];
        for (int i = 0; i < kLines; i += kWide) lose(i, row, n);
        if (morphLeft > 0 && --morphLeft == 0 && !pending && !(goal == cur)) morph(goal);
        float oL[kChunk], oR[kChunk];
        for (int t = 0; t < n; t++) oL[t] = oR[t] = 0;
        for (int i = 0; i < kSide; i++) {
            const float sl = (float)plan.outSign[i] * 0.25f, sr_ = (float)plan.outSign[i + kSide] * 0.25f; const float* a = row[i]; const float* b = row[i + kSide];
            for (int t = 0; t < n; t++) { oL[t] += sl * a[t]; oR[t] += sr_ * b[t]; }
        }
        hadamardRows(row, kLines, n);
        for (int i = 0; i < kLines; i++) {
            const float* src = dscr[i / kSide][i & 3]; const float g = 0.5f * (float)plan.inSign[i];
            float* y = row[i];
            for (int t = 0; t < n; t++) y[t] += g * src[t];
            line[i].m.write(y, n);
        }
        // out: the gain glides; before another room the ring fades out
        float outPeak = 0; const bool ears = hp > 1e-4f || hpTo > 0;
        if (std::fabs(gainTo - gain) < 1e-7f * (1 + std::fabs(gainTo))) gain = gainTo;
        if (std::fabs(hpTo - hp) < 1e-4f) hp = hpTo;
        for (int t = 0; t < n; t++) {
            gain += gK * (gainTo - gain);
            float fade = 1;
            if (pending) { if (outPos > 0) outPos--; fade = 0.5f - 0.5f * std::cos((float)kPi * (float)outPos / (float)fadeLen); }
            float l = oL[t] * gain * fade, r = oR[t] * gain * fade;
            if (ears) {
                // two ears are close together: below about 500 Hz they hear a room's ring nearly alike
                hp += gK * (hpTo - hp);
                const float m = 0.5f * (l + r), s = 0.5f * (l - r);
                msM += msK * (m - msM); msS += msK * (s - msS);
                const float m2 = m + hp * 0.41421356f * msM, s2 = s - hp * msS;
                l = m2 + s2; r = m2 - s2;
            }
            outL[t] = l; outR[t] = r; outPeak = std::max(outPeak, std::max(std::fabs(oL[t]), std::fabs(oR[t])));
        }
        if (pending && outPos <= 0) { clear(); build(want); pending = false; inPos = fadeLen; }     // want is the last room asked for
        if (peak <= 1e-7f && outPeak < 1e-7f) { if (quiet <= ringLen) quiet += n; if (quiet > ringLen && !asleep) { clear(); asleep = true; } } else quiet = 0;
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// One sound in the room: its direct sound and its first echoes
// ---------------------------------------------------------------------------------------------------------------------
struct PlaceSet {
    // the room (the same for every sound)
    int room = 1, wall = 0;
    double size = 1, tail = 1, roomAmtDb = 0;
    bool headphones = false;
    // this sound: metres from the listener's ears (x right, y front, z up), how wide it stays (0 a point, 1 its own
    // stereo width), and its own room amount
    double x = 0, y = 2, z = 0, width = 1, amtDb = 0;
    bool sameRoom(const PlaceSet& o) const { return room == o.room && wall == o.wall && size == o.size && tail == o.tail; }
};

// The listener's ears for the direct sound on headphones: a pair of short filters and delays for a direction.
// Filled in by al_stage_ears.h (measured ears); without it the head is a plain ball (see Placer::ballEars).
struct EarPair { static constexpr int kTaps = 128; float h[2][kTaps]; int taps = 0; int delay[2] = {0, 0}; };
typedef void (*EarsFn)(double sr, double x, double y, double z, EarPair& out);   // direction: x right, y front, z up (unit length)

struct Placer {
    static constexpr int kChunk = 64, kVel = 12;
    static constexpr double kHead = 0.0875;          // the head's radius in metres
    static constexpr double kPairGap = 0.0005;       // speakers: an echo from one side reaches the other channel this much later, at most
    double sr = 48000;
    Room rm; TailPlan plan;
    PlaceSet cur; bool made = false, dirty = true;
    EarsFn ears = nullptr;
    // where the sound is now (it glides to where it is put: no jumps, so no clicks)
    Vec pos, posTo; bool moving = false;
    // the delay memories: the sound for the echoes whole, below 400 Hz, below 3.2 kHz, and what the walls scatter; the
    // scatter of each ear; and on headphones the sound for the ears' filters
    Mirror m0, m1, m2, md, bus[2], mm;
    float hpZ = 0, hp2Z = 0, lp1Z = 0, lp2Z = 0, hpK = 0, subK = 0, k1 = 0, k2 = 0;
    // for the lows' balance (aim): the echoes' low cut at 100, 125 ... 400 Hz, as complex numbers
    static constexpr int kProbe = 13; static constexpr double kProbeHz = 100.0, kProbeStep = 25.0;
    double heRe[kProbe] = {}, heIm[kProbe] = {};
    struct Tap { int d = 0; float c0 = 0, c1 = 0, c2 = 0, cs = 0; bool on() const { return c0 != 0 || c1 != 0 || c2 != 0 || cs != 0; } };
    Tap now[kMaxImages][2], nxt[kMaxImages][2]; int nImg = 0;
    int velD[2][kVel] = {}; float velG[2][kVel] = {};
    // the direct sound: on speakers a 2 x 2 mix of left and right, and a shelf for the air (and for behind)
    // Then three gentle shelves keep the sound's balance of lows, mids and highs: below 100 Hz (where no room is added)
    // whole, the lows and the highs by as much as the room adds less or more of them than of the mids (see aim).
    float mix[4] = {1, 0, 0, 1}, mixTo[4] = {1, 0, 0, 1}, shG = 1, shGTo = 1, shZ[2] = {0, 0};
    float subG = 1, subGTo = 1, lowG = 1, lowGTo = 1, subZ[2] = {0, 0}, lowZ[2] = {0, 0};
    // on headphones: the mid through the ears' filters, the side straight to the ears
    EarPair earNow, earNxt; bool earMove = false; float sideG = 0, sideGTo = 0, dirG = 1, dirGTo = 1;
    // what the room does with this sound (for the engine and for tests)
    double late = 0;        // how much of this sound's output the tail gets (the engine's send level)
    double direct = 1;      // the direct sound's gain
    double early = 0, lateE = 0;   // the first echoes' and the tail's energy against the direct sound
    double early3[3] = {0, 0, 0};  // the echoes' at low, mid, high (the lows' can be below 0: echoes that take away)
    float ramp[kChunk]; int rampN = 0;
    double headNorm[3] = {1, 1, 1};

    void prepare(double sampleRate, EarsFn earsFn = nullptr) {
        sr = sampleRate; ears = earsFn;
        const int n = (int)(0.26 * sr) + kChunk + 16;
        m0.init(n); m1.init(n); m2.init(n); md.init(n);
        const int nb = (int)(0.03 * sr) + kChunk + 16; bus[0].init(nb); bus[1].init(nb);
        mm.init((int)(0.004 * sr) + EarPair::kTaps + kChunk + 16);
        hpK = (float)(1 - std::exp(-2 * kPi * kEchoCut / sr));
        for (int k = 0; k < kProbe; k++) {      // (j f / (j f + fc)) squared
            const double q = (kProbeHz + kProbeStep * k) / kEchoCut, re = q * q / (1 + q * q), im = q / (1 + q * q);
            heRe[k] = re * re - im * im; heIm[k] = 2 * re * im;
        }
        subK = (float)(1 - std::exp(-2 * kPi * kSubF / sr)); k1 = (float)(1 - std::exp(-2 * kPi * kF1 / sr)); k2 = (float)(1 - std::exp(-2 * kPi * kF2 / sr));
        // the ball head's level over all directions, per band (so echoes on headphones are as loud as on speakers)
        for (int b = 0; b < 3; b++) { double sum = 0; const int N = 180; for (int i = 0; i < N; i++) { const double th = (i + 0.5) * kPi / N, g = ballGain(th, b); sum += g * g * std::sin(th); } headNorm[b] = 1 / std::sqrt(sum * kPi / N / 2); }
    }
    void clear() { m0.clear(); m1.clear(); m2.clear(); md.clear(); bus[0].clear(); bus[1].clear(); mm.clear(); hpZ = hp2Z = lp1Z = lp2Z = shZ[0] = shZ[1] = subZ[0] = subZ[1] = lowZ[0] = lowZ[1] = 0; }

    void set(const PlaceSet& s) {
        const bool first = !made, roomNew = first || !s.sameRoom(cur);
        cur = s;
        if (roomNew) {
            rm.make(s.room, s.wall, s.size, s.tail); plan.lay(rm, sr); plan.level(rm);
            velvet();
        }
        posTo = {s.x, s.y, s.z};
        if (first) { pos = posTo; made = true; aim(); now_from_next(); }
        dirty = true;
    }

    // The sound is where it was put, at once and without a glide. Only for when nothing of it rings any more (after a
    // silence longer than the echoes' memory): a lane that moved it while it was silent must not be heard as a slide.
    void jump() { if (!made) return; pos = posTo; moving = false; aim(); now_from_next(); dirty = false; }

    // in: the sound (stereo). out: the sound in the room, without the tail. May work in place.
    void process(const float* inL, const float* inR, float* outL, float* outR, int n) {
        for (int at = 0; at < n; at += kChunk) chunk(inL + at, inR + at, outL + at, outR + at, std::min((int)kChunk, n - at));
    }

    // a ball for a head (Brown and Duda 1998): an ear's level for a sound `th` radians away from that ear's side
    static double ballGain(double th, int band) {
        const double a = 1.05 + 0.95 * std::cos(std::min(kPi, th * 1.2));     // the highs: +6 dB facing the ear, -20 dB behind the head
        if (band == 2) return a;
        if (band == 0) return 1 + (a - 1) * 0.03;
        const double q = 0.777;      // (1.1 kHz / the ball's corner at 1.25 kHz) squared
        return std::sqrt((q * a * a + 1) / (q + 1));
    }

  private:
    void now_from_next() {
        for (int i = 0; i < kMaxImages; i++) { now[i][0] = nxt[i][0]; now[i][1] = nxt[i][1]; }
        for (int k = 0; k < 4; k++) mix[k] = mixTo[k];
        shG = shGTo; subG = subGTo; lowG = lowGTo; sideG = sideGTo; dirG = dirGTo; earNow = earNxt; earMove = false;
    }
    // the scatter filter: a few taps of random sign, one in each stretch of a few milliseconds, fading; one set per ear
    void velvet() {
        Rng rng(0xC0FFEEu + (uint32_t)rm.room);
        const double span = std::max(0.004, std::min(0.02, 0.3 * rm.tMix));
        for (int e = 0; e < 2; e++) {
            double sum = 0;
            for (int k = 0; k < kVel; k++) {
                const double at = 0.0003 + span * (k + rng.uni()) / kVel;
                velD[e][k] = (int)std::lround(at * sr);
                velG[e][k] = (float)(rng.sign() * std::exp(-1.8 * at / span)); sum += velG[e][k] * velG[e][k];
            }
            for (int k = 0; k < kVel; k++) velG[e][k] = (float)(velG[e][k] / std::sqrt(sum));
        }
    }

    // the echoes fade as the tail takes over: whole until the tail begins, gone a little more than twice as late
    double window(double tau) const {
        if (rm.open) return 1;
        const double t1 = plan.start, t2 = 2.2 * plan.start;
        if (tau <= t1) return 1;
        if (tau >= t2) return 0;
        return std::cos(0.5 * kPi * (tau - t1) / (t2 - t1));
    }

    // where everything should be for the sound's place now: the echoes' delays and levels, the direct sound's gains
    void aim() {
        const Vec p = rm.inside(pos); const double r = len(p);
        Image img[kMaxImages]; nImg = rm.images(p, kMaxOrder, img);
        const double A = dbAmp(kEarlyDb + rm.mixDb + cur.roomAmtDb + cur.amtDb);
        double eEr3[3] = {0, 0, 0};
        // the lows: the sound and its echoes as waves in each channel (or ear), at the probe frequencies; the direct sound
        // is there with its channel's level (and on headphones the far ear's delay)
        double sumRe[2][kProbe], sumIm[2][kProbe], powLate = 0, dE[2], dDl[2] = {0, 0};
        {
            const double px = p.x / r;
            if (!cur.headphones) { const double ang = (px + 1) * kPi / 4; dE[0] = 1.41421356 * std::cos(ang); dE[1] = 1.41421356 * std::sin(ang); }
            else {
                const double th = std::asin(std::max(-1.0, std::min(1.0, px))), itd = kHead / kSpeed * (std::fabs(th) + std::sin(std::fabs(th)));
                dE[0] = ballGain(std::acos(std::max(-1.0, std::min(1.0, -px))), 0) * headNorm[0]; dE[1] = ballGain(std::acos(std::max(-1.0, std::min(1.0, px))), 0) * headNorm[0];
                dDl[0] = px > 0 ? itd : 0; dDl[1] = px < 0 ? itd : 0;
            }
            for (int e = 0; e < 2; e++) for (int k = 0; k < kProbe; k++) { sumRe[e][k] = dE[e]; sumIm[e][k] = 0; }
        }
        struct Raw { double spec[3], scat, tau, eg[2][3], dl[2]; Vec v; bool on; } raw[kMaxImages];
        for (int i = 0; i < nImg; i++) {
            const Image& im = img[i]; Raw& q = raw[i];
            q.tau = (im.dist - r) / kSpeed; const double win = window(q.tau);
            q.on = win > 0; if (!q.on) continue;
            const double geo = r / im.dist;
            const double cosT = (im.at.x * im.flip[0] * p.x + im.at.y * im.flip[1] * p.y + im.at.z * im.flip[2] * p.z) / (im.dist * r);
            double keepMid = 1, wallMid = 1;
            for (int b = 0; b < 3; b++) {
                double wall = 1, keep = 1;
                for (int w = 0; w < 6; w++) for (int h = 0; h < im.hit[w]; h++) { wall *= rm.refl[w][b]; keep *= 1 - rm.sc3[w][b]; }
                const double air = std::pow(10.0, -kAir3[b] * (im.dist - r) / 20), dir = std::max(0.1, 1 - kDirK[b] + kDirK[b] * cosT);
                const double all = A * geo * wall * air * dir * win;
                q.spec[b] = all * std::sqrt(keep);
                if (b == 1) { keepMid = keep; wallMid = all; }
            }
            q.scat = wallMid * std::sqrt(1 - keepMid);
            q.v = {im.at.x / im.dist, im.at.y / im.dist, im.at.z / im.dist};
            // An echo that comes a few milliseconds after the direct sound and from its side colours the sound (a comb)
            // without widening it: the floor between a far sound and the listener, the wall right behind a sound. A good
            // room has those spots treated with diffusers; so here: such an echo keeps its energy but most of it is
            // scattered. Echoes from other sides and later ones stay as they are (they are what makes the room wide).
            {
                const double same = std::max(0.0, 1 - std::fabs(q.v.x - p.x / r) * 2), soon = std::exp(-q.tau / kCombTime);
                const double keepAmp = 1 - kCombShare * same * soon;
                double moved = 0;
                for (int b = 1; b < 3; b++) { if (b == 1) moved = q.spec[b] * q.spec[b] * (1 - keepAmp * keepAmp); q.spec[b] *= keepAmp; }
                q.scat = std::sqrt(q.scat * q.scat + moved);
                // The lows cannot be scattered (long waves do not see a rough wall). But an echo within a few
                // milliseconds, from whichever side, digs wide holes into the lows of the sound (a wall 15 cm behind it:
                // 6 dB at 280 Hz), which is heard as a hollow tone, not as a room. Such echoes keep little of their
                // lows; from 10 ms on, where the holes are too narrow to hear as a colour, they keep them.
                q.spec[0] *= 1 - kLowTame * std::exp(-q.tau / kCombTime);
            }
            // how each channel (or ear) gets it
            if (!cur.headphones) {
                // two channels as a pair of microphones a hand apart would hear it: level by direction, the far one a touch later
                const double ang = (q.v.x + 1) * kPi / 4, rear = std::max(0.0, -q.v.y);
                const double g[2] = {1.41421356 * std::cos(ang), 1.41421356 * std::sin(ang)};
                for (int e = 0; e < 2; e++) { q.eg[e][0] = g[e]; q.eg[e][1] = g[e] * (1 - 0.12 * rear); q.eg[e][2] = g[e] * (1 - 0.30 * rear); }
                q.dl[0] = q.tau + kPairGap * std::max(0.0, q.v.x); q.dl[1] = q.tau + kPairGap * std::max(0.0, -q.v.x);
            } else {
                // two ears on a ball: the far ear later (Woodworth) and duller (Brown and Duda)
                const double th = std::asin(std::max(-1.0, std::min(1.0, q.v.x))), itd = kHead / kSpeed * (std::fabs(th) + std::sin(std::fabs(th)));
                const double toEar[2] = {std::acos(std::max(-1.0, std::min(1.0, -q.v.x))), std::acos(std::max(-1.0, std::min(1.0, q.v.x)))};
                for (int e = 0; e < 2; e++) for (int b = 0; b < 3; b++) q.eg[e][b] = ballGain(toEar[e], b) * headNorm[b];
                q.dl[0] = q.tau + (q.v.x > 0 ? itd : 0); q.dl[1] = q.tau + (q.v.x < 0 ? itd : 0);
            }
            // The lows. An echo that follows the sound within a few milliseconds does not just add its power there: its
            // waves still line up with the sound's own and with the other early echoes (the floor under a far sound
            // lifts it around 200 Hz, a floor 2 m under a near one takes some away). So the early ones are added as
            // waves, in each channel, at thirteen frequencies from 100 to 400 Hz, and the later ones as power.
            for (int e = 0; e < 2; e++) {
                const double g = q.spec[0] * q.eg[e][0];
                if (q.tau < 0.012) {
                    // the echo's turn at the first probe frequency, and by how much it turns on from one to the next
                    const double t = q.dl[e] - dDl[e], th0 = 2 * kPi * kProbeHz * t, th1 = 2 * kPi * kProbeStep * t;
                    const double c1 = std::cos(th1), s1 = std::sin(th1); double c = std::cos(th0), sn = std::sin(th0);
                    for (int k = 0; k < kProbe; k++) {
                        // He e^(-j th) = (heRe + j heIm)(c - j sn)
                        sumRe[e][k] += g * (heRe[k] * c + heIm[k] * sn); sumIm[e][k] += g * (heIm[k] * c - heRe[k] * sn);
                        const double cn = c * c1 - sn * s1; sn = sn * c1 + c * s1; c = cn;
                    }
                } else for (int k = 0; k < kProbe; k++) powLate += g * g * (heRe[k] * heRe[k] + heIm[k] * heIm[k]);
            }
            eEr3[1] += q.spec[1] * q.spec[1] + q.scat * q.scat;
            eEr3[2] += q.spec[2] * q.spec[2] + q.scat * q.scat;
        }
        // Loudness and tone: the direct sound, the echoes and the tail together are as loud as the sound was, at low, mid
        // and high each. The ring gets `late` of what this sound puts out (the engine's send), so of a band's output
        // (1 + its echoes) it adds eLate / (1 + the mids' echoes) on top. Below 100 Hz there is no room: whole.
        {
            double m = powLate; for (int e = 0; e < 2; e++) for (int k = 0; k < kProbe; k++) m += sumRe[e][k] * sumRe[e][k] + sumIm[e][k] * sumIm[e][k];
            eEr3[0] = m / (kProbe * (dE[0] * dE[0] + dE[1] * dE[1])) - 1;
        }
        const double amt = dbAmp(cur.roomAmtDb + cur.amtDb), eEr = eEr3[1], eLate = plan.energy * amt * amt * r * r;
        double D3[3];
        for (int b = 0; b < 3; b++) D3[b] = 1 / std::sqrt(std::max(0.25, 1 + eEr3[b]) * (1 + plan.energy3[b] * amt * amt * r * r / (1 + eEr)));
        const double D = D3[1];
        // what a sound's left and right do not share has no echoes of its own: it gives up only what the ring adds to it
        const double Dside = 1 / std::sqrt(1 + eLate / (1 + eEr));
        direct = D; early = eEr; lateE = eLate; for (int b = 0; b < 3; b++) early3[b] = eEr3[b];
        late = rm.open ? 0 : r * dbAmp(cur.amtDb) / std::sqrt(1 + eEr);
        for (int i = 0; i < kMaxImages; i++) {
            Tap* t = nxt[i];
            if (i >= nImg || !raw[i].on) { t[0] = Tap(); t[1] = Tap(); t[0].d = now[i][0].d; t[1].d = now[i][1].d; continue; }
            const Raw& q = raw[i];
            for (int e = 0; e < 2; e++) {
                const double gl = D3[0] * q.spec[0] * q.eg[e][0], gm = D * q.spec[1] * q.eg[e][1], gh = D3[2] * q.spec[2] * q.eg[e][2];
                t[e].d = std::max(0, std::min(m0.size - 2 * kChunk, (int)std::lround(q.dl[e] * sr)));
                t[e].c0 = (float)gh; t[e].c2 = (float)(gm - gh); t[e].c1 = (float)(gl - gm); t[e].cs = (float)(D * q.scat * q.eg[e][1]);
                if (std::fabs(gl) + std::fabs(gm) + std::fabs(gh) + std::fabs(t[e].cs) < 2e-5) { t[e].c0 = t[e].c1 = t[e].c2 = t[e].cs = 0; }
            }
        }
        // the direct sound
        const double px = p.x / r, py = p.y / r, pz = p.z / r, w = std::max(0.0, std::min(1.0, cur.width));
        const double airHigh = std::pow(10.0, -kAir3[2] * r / 20);
        // A sound's own width closes as it goes to one side, with the cosine of its angle: a wide sound far to one side
        // is a point there. What its left and right had in common keeps its loudness exactly; what they did not share
        // folds with the width (at most 3 dB less for a sound whose sides have nothing in common, as under any pan).
        const double sideFade = std::sqrt(std::max(0.0, 1 - px * px));
        if (!cur.headphones) {
            const double ang = (px + 1) * kPi / 4, a = 1.41421356 * std::cos(ang), c = 1.41421356 * std::sin(ang), b = w * sideFade;
            const double bs = b * Dside;
            mixTo[0] = (float)((D * a + bs) / 2); mixTo[1] = (float)((D * a - bs) / 2);      // left out: from left in, from right in
            mixTo[2] = (float)((D * c - bs) / 2); mixTo[3] = (float)((D * c + bs) / 2);      // right out
            shGTo = (float)(D3[2] / D * airHigh * (1 - 0.2 * std::max(0.0, -py)));
        } else {
            if (ears) ears(sr, px, py, pz, earNxt); else ballEars(px, earNxt);
            earMove = true; dirGTo = (float)D; sideGTo = (float)(Dside * w * sideFade); shGTo = (float)(D3[2] / D * airHigh);
        }
        subGTo = (float)(1 / D); lowGTo = (float)(D3[0] / D);
    }
    // without measured ears: the ball head for the direct sound too (two taps a side: a level and a shelf)
    void ballEars(double px, EarPair& o) {
        const double th = std::asin(std::max(-1.0, std::min(1.0, px))), itd = kHead / kSpeed * (std::fabs(th) + std::sin(std::fabs(th)));
        const double toEar[2] = {std::acos(std::max(-1.0, std::min(1.0, -px))), std::acos(std::max(-1.0, std::min(1.0, px)))};
        o.taps = 8;
        for (int e = 0; e < 2; e++) {
            const double a = ballGain(toEar[e], 2) * headNorm[2], lo = ballGain(toEar[e], 0) * headNorm[0];
            // a first-order shelf from `lo` to `a` around 1.25 kHz, as a short run of taps
            const double k = 1 - std::exp(-2 * kPi * 1250.0 / sr); double v = 0;
            for (int i = 0; i < o.taps; i++) { const double x = i == 0 ? 1 : 0; v += k * (x - v); o.h[e][i] = (float)(a * x + (lo - a) * v); }
            for (int i = o.taps; i < EarPair::kTaps; i++) o.h[e][i] = 0;
        }
        o.delay[0] = px > 0 ? (int)std::lround(itd * sr) : 0; o.delay[1] = px < 0 ? (int)std::lround(itd * sr) : 0;
    }

    static inline void add(float* out, const float* r, float g0, float g1, const float* ramp, int n) {
        if (g0 == g1) { if (g0 == 0) return; for (int t = 0; t < n; t++) out[t] += g0 * r[t]; }
        else { const float dg = g1 - g0; for (int t = 0; t < n; t++) out[t] += (g0 + dg * ramp[t]) * r[t]; }
    }

    void chunk(const float* inL, const float* inR, float* outL, float* outR, int n) {
        if (rampN != n) { for (int t = 0; t < n; t++) ramp[t] = (float)(t + 1) / (float)n; rampN = n; }
        // glide to where the sound is put: quick, but never faster than 40 m a second
        bool fresh = false;
        if (dirty || moving) {
            const double dx = posTo.x - pos.x, dy = posTo.y - pos.y, dz = posTo.z - pos.z, dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (dist < 1e-4) { pos = posTo; moving = false; }
            else {
                const double step = std::min(dist * (1 - std::exp(-(double)n / (0.04 * sr))), 40.0 * n / sr), k = step / dist;
                pos.x += dx * k; pos.y += dy * k; pos.z += dz * k; moving = true;
            }
            aim(); dirty = false; fresh = true;
        }
        // the sound for the echoes: mono, without its deepest lows, and its bands
        float x0[kChunk], x1[kChunk], x2[kChunk], xd[kChunk], mid[kChunk], side[kChunk];
        {
            float h = hpZ, h2 = hp2Z, a = lp1Z, b = lp2Z;
            for (int t = 0; t < n; t++) {
                const float m = 0.5f * (inL[t] + inR[t]); mid[t] = m; side[t] = 0.5f * (inL[t] - inR[t]);
                h += hpK * (m - h); const float v1 = m - h;            // the echoes' low cut, twice: 12 dB an octave
                h2 += hpK * (v1 - h2); const float v = v1 - h2;
                a += k1 * (v - a); b += k2 * (v - b);
                x0[t] = v; x1[t] = a; x2[t] = b; xd[t] = v - a;
            }
            hpZ = h; hp2Z = h2; lp1Z = a; lp2Z = b;
        }
        m0.write(x0, n); m1.write(x1, n); m2.write(x2, n); md.write(xd, n);
        mm.write(mid, n);      // for the ears' filters on headphones: always kept, so headphones can come in at any moment
        float acc[2][kChunk], sc[2][kChunk];
        for (int e = 0; e < 2; e++) for (int t = 0; t < n; t++) acc[e][t] = sc[e][t] = 0;
        // the echoes
        for (int i = 0; i < kMaxImages; i++) for (int e = 0; e < 2; e++) {
            const Tap& A = now[i][e]; const Tap& B = fresh ? nxt[i][e] : A;
            const bool aOn = A.on(), bOn = B.on();
            if (!aOn && !bOn) continue;
            if (A.d == B.d || !aOn || !bOn) {
                const int d = bOn ? B.d : A.d;
                const Tap z; const Tap& a = aOn ? A : z; const Tap& b = bOn ? B : z;
                add(acc[e], m0.past(n + d), a.c0, b.c0, ramp, n); add(acc[e], m1.past(n + d), a.c1, b.c1, ramp, n);
                add(acc[e], m2.past(n + d), a.c2, b.c2, ramp, n); add(sc[e], md.past(n + d), a.cs, b.cs, ramp, n);
            } else {
                // the echo's delay moved: the old one fades out as the new one fades in
                add(acc[e], m0.past(n + A.d), A.c0, 0, ramp, n); add(acc[e], m1.past(n + A.d), A.c1, 0, ramp, n);
                add(acc[e], m2.past(n + A.d), A.c2, 0, ramp, n); add(sc[e], md.past(n + A.d), A.cs, 0, ramp, n);
                add(acc[e], m0.past(n + B.d), 0, B.c0, ramp, n); add(acc[e], m1.past(n + B.d), 0, B.c1, ramp, n);
                add(acc[e], m2.past(n + B.d), 0, B.c2, ramp, n); add(sc[e], md.past(n + B.d), 0, B.cs, ramp, n);
            }
        }
        // what the walls scatter: through each ear's sparse filter
        for (int e = 0; e < 2; e++) {
            bus[e].write(sc[e], n);
            for (int k = 0; k < kVel; k++) { const float* r = bus[e].past(n + velD[e][k]); const float g = velG[e][k]; for (int t = 0; t < n; t++) acc[e][t] += g * r[t]; }
        }
        // the direct sound
        float dL[kChunk], dR[kChunk];
        if (!cur.headphones) {
            const float* to = fresh ? mixTo : mix;
            for (int t = 0; t < n; t++) {
                const float f = ramp[t], l = inL[t], r = inR[t];
                dL[t] = (mix[0] + (to[0] - mix[0]) * f) * l + (mix[1] + (to[1] - mix[1]) * f) * r;
                dR[t] = (mix[2] + (to[2] - mix[2]) * f) * l + (mix[3] + (to[3] - mix[3]) * f) * r;
            }
        } else {
            for (int t = 0; t < n; t++) dL[t] = dR[t] = 0;
            const float g0 = dirG, g1 = fresh ? dirGTo : dirG;
            for (int e = 0; e < 2; e++) {
                float* o = e ? dR : dL;
                if (fresh && earMove) {
                    for (int k = 0; k < earNow.taps; k++) add(o, mm.past(n + earNow.delay[e] + k), earNow.h[e][k] * g0, 0, ramp, n);
                    for (int k = 0; k < earNxt.taps; k++) add(o, mm.past(n + earNxt.delay[e] + k), 0, earNxt.h[e][k] * g1, ramp, n);
                } else {
                    for (int k = 0; k < earNow.taps; k++) { const float g = earNow.h[e][k] * g0; if (g != 0) { const float* r = mm.past(n + earNow.delay[e] + k); for (int t = 0; t < n; t++) o[t] += g * r[t]; } }
                }
            }
            const float s0 = sideG, s1 = fresh ? sideGTo : sideG;
            for (int t = 0; t < n; t++) { const float s = (s0 + (s1 - s0) * ramp[t]) * side[t]; dL[t] += s; dR[t] -= s; }
        }
        // the direct sound's balance: its deepest lows whole, its lows and highs as the room leaves them room (see aim);
        // the air between the sound and the listener takes a little of the highs (and so does a sound from behind, on speakers)
        {
            const float g0 = shG, g1 = fresh ? shGTo : shG, s0 = subG, s1 = fresh ? subGTo : subG, l0 = lowG, l1 = fresh ? lowGTo : lowG;
            for (int e = 0; e < 2; e++) {
                float* d = e ? dR : dL; float z = shZ[e], u = subZ[e], y = lowZ[e]; float* out = e ? outR : outL;
                for (int t = 0; t < n; t++) {
                    const float x = d[t], f = ramp[t];
                    u += subK * (x - u); y += k1 * (x - y); z += k2 * (x - z);
                    out[t] = (s0 + (s1 - s0) * f) * u + (l0 + (l1 - l0) * f) * (y - u) + (z - y) + (g0 + (g1 - g0) * f) * (x - z) + acc[e][t];
                }
                shZ[e] = z; subZ[e] = u; lowZ[e] = y;
            }
        }
        if (fresh) now_from_next();
    }
};


// A placed sound as the engine plays it: the Placer, and what happens when its room changes while it sounds. A new place
// glides (the Placer does that). Another room, another size, or speakers against headphones cannot glide: the sound fades
// out (about 12 ms, an S curve), the room is changed while one block is silent, and it fades in again. After a silence
// longer than the echoes remember, everything is where it was put at once, without a slide into the next note.
struct PlacedSound {
    static constexpr int kBlock = 64;
    Placer pl;
    PlaceSet cur, want;
    bool made = false, pending = false;
    int fadeLen = 576, fadePos = 576, fadeDir = 0, hold = 0;
    int quiet = 0, mem = 0;                     // frames of silence in (counted to just past mem), and how long the echoes remember

    void prepare(double sr, EarsFn ears = nullptr) {
        pl.prepare(sr, ears);
        mem = (int)(0.3 * sr);
        fadeLen = fadePos = std::max(2, (int)std::lround(0.012 * sr / kBlock)) * kBlock;
    }
    void set(const PlaceSet& s) {
        if (!made) { pl.set(s); cur = s; made = true; return; }
        if (pending) { want = s; return; }
        const bool shape = s.room != cur.room || s.size != cur.size || s.headphones != cur.headphones;
        if (shape && quiet <= mem) { want = s; pending = true; fadeDir = -1; return; }   // something rings: out, change, in
        pl.set(s); cur = s;
        if (quiet > mem) pl.jump();             // nothing rings: it stands there at once
    }
    double late() const { return pl.late; }     // how much of what comes out the room's ring gets
    // in: the sound (stereo). out: the sound in the room, without the ring. Not in place.
    void process(const float* L, const float* R, float* oL, float* oR, int n) {
        for (int at = 0; at < n; at += kBlock) {
            const int m = std::min((int)kBlock, n - at);
            float a[kBlock], b[kBlock], pk = 0;
            for (int i = 0; i < m; i++) { a[i] = L[at + i]; b[i] = R[at + i]; pk = std::max(pk, std::max(std::fabs(a[i]), std::fabs(b[i]))); }
            if (pk > 1e-9f) quiet = 0; else if (quiet <= mem) quiet += m;
            float* xl = oL + at; float* xr = oR + at;
            pl.process(a, b, xl, xr, m);
            if (hold > 0) {                     // the silent block in which the room was changed
                for (int i = 0; i < m; i++) xl[i] = xr[i] = 0;
                if (--hold == 0) fadeDir = pending ? -1 : 1;
            } else if (fadeDir != 0) {
                for (int i = 0; i < m; i++) {
                    fadePos = std::max(0, std::min(fadeLen, fadePos + fadeDir));
                    const float g = 0.5f - 0.5f * std::cos(3.14159265f * (float)fadePos / (float)fadeLen);
                    xl[i] *= g; xr[i] *= g;
                }
                if (fadeDir < 0 && fadePos <= 0) { pl.set(want); cur = want; pending = false; fadeDir = 0; hold = 1; }
                else if (fadeDir > 0 && fadePos >= fadeLen) fadeDir = 0;
            }
        }
    }
};

}}  // namespace al::stage
