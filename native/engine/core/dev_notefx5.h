// Note devices that make their own notes (25 Dec 2026): Colony, Habit, Metro, Fireflies, Answer. They follow the song's beat
// and the song's notes (core/song_notes.h), stand in the chain like every note device (dev_midifx.h), and every choice by
// chance comes from a seed and the step it is made at, never from a clock: playback, an export and a start in the middle give
// the same notes. Where a device remembers (Habit, Metro), it works its past out again after a jump.
//   Colony ('colny')     a grid of cells that live by the Game of Life; a line reads the living ones as notes
//   Habit ('nhab')       a ring of notes by chance that are kept, or thrown away, once a round
//   Metro ('nmet')       trains on a drawn map: a station is a note, the way between two is the time
//   Fireflies ('nffl')   up to 16 blinking at their own speed until they hear each other (Kuramoto's coupled oscillators)
//   Answer ('nans')      listens to a phrase and plays one back that fits
#pragma once
#include <array>
#include <memory>
#include "dev_midifx.h"
#include "dev_notefx4.h"
#include "song_notes.h"

namespace al {
namespace midi {

// What they share: the notes they may use, a grid of steps with swing, and when they play. "play" = "song": as long as the song
// runs (a key that is held moves everything to that key); "keys": only while a key is held. While the song stands, a key starts them.
struct Player : NoteFx {
    explicit Player(RenderContext& c) : NoteFx(c), song(std::make_unique<SongNotes>()) {}
    void reset() override { NoteFx::reset(); next = LLONG_MIN; last = LLONG_MIN; lastKey = 60; }
    bool busy() const override { return NoteFx::busy() || (c.rolling && withSong); }
    long memory(const Ctx& x) const override { return (long)(rate * 4 / x.bpf) + 1; }

 protected:
    std::unique_ptr<SongNotes> song;
    double rate = .25, swing = 0, gate = .8, level = 1; int oct = 0, seed = 1, lastKey = 60; double lastVel = .8; bool withSong = true;
    long long next = LLONG_MIN, last = LLONG_MIN;   // the step to come; the one played last (LLONG_MIN: none, or the song jumped)

    virtual void settings() = 0;
    virtual void step(long t, long long k, bool again) = 0;   // step k of the grid; again: not the one after the last one
    void parse() override {
        song->read(p); withSong = text("play", "song") != "keys";
        const double r = noteBeats(text("rate", "1/16")); if (r > 0 && r != rate) { rate = r; next = last = LLONG_MIN; }
        swing = num("swing", 0, 0, 75) / 100; gate = num("gate", 80, 5, 400) / 100; oct = whole("oct", 0, -3, 3); seed = whole("seed", 1, 1, 999); level = num("vel", 80, 1, 100) / 100;
        settings();
    }
    bool active() const { return nHeld > 0 || (c.rolling && withSong); }
    int base() const { return (nHeld > 0 ? lastKey : 60) + 12 * oct; }   // middle C, or the key that is held
    // the notes at a beat. A song without a key would be all twelve, which no melody by itself should use: the white keys then
    uint16_t notes(double beat) const { const uint16_t m = song->at(beat); return m == 0xFFF && p.at("src").str("song") != "off" ? 0xAB5 : m; }
    int degree(double beat, int deg) const { int q = SongNotes::walk(base(), deg, notes(beat)); while (q > 120) q -= 12; while (q < 12) q += 12; return q; }

    void keyOn(long t, int k, double v, long) override { lastKey = k; lastVel = v; if (nHeld == 1 && !withSong) while (next != LLONG_MIN && stepAt(next) < t) next++; }
    void keyOff(long, int k) override { if (k == lastKey) for (int i = 127; i >= 0; i--) if (cnt[i] > 0) { lastKey = i; break; } }
    void freeStart() override { next = 0; last = LLONG_MIN; }
    long stepAt(long long k) const { return (long)std::ceil(timeOf((double)k * rate + ((k & 1) ? swing * rate * .5 : 0)) - 1e-3) + 1; }
    void blockStart() override {
        const long long now = (long long)std::floor(beatAt(clock) / rate + 1e-7);
        if (next == LLONG_MIN || next < now || next > now + 2) { next = now; last = LLONG_MIN; if (stepAt(next) < clock - 4) next++; }
    }
    long nextOwn() override { return active() ? stepAt(next) : kNever; }
    void own(long t) override { const long long k = next++; const bool again = last == LLONG_MIN || k != last + 1; last = k; if (k >= 0) step(t, k, again); }
    double beatOf(long long k) const { return (double)k * rate; }
    void hit(long t, int q, double v, double beats) { sound(t, q, std::max(.05, std::min(1.0, v * level * 1.25 * (nHeld > 0 ? .4 + .75 * lastVel : 1))), frames(std::max(.02, beats)), -1); }
};

// ---------------------------------------------------------------------------------------------- Colony
struct Colony : Player {
    static constexpr int W = 16, H = 12;
    using Cells = std::array<uint16_t, H>;   // a row a number, bit x: the cell in column x lives; row 0 is the lowest
    explicit Colony(RenderContext& c) : Player(c) {}
    // one generation on a world without edges (for the picture too)
    static Cells life(const Cells& a) {
        Cells o{};
        for (int y = 0; y < H; y++) {
            uint16_t s0 = 0, s1 = 0, s2 = 0;   // how many neighbours, bit by bit; from four on s2 stays set
            for (int d = -1; d <= 1; d++) {
                const uint16_t r = a[(size_t)((y + d + H) % H)], l = (uint16_t)(r << 1 | r >> 15), g = (uint16_t)(r >> 1 | r << 15);
                for (uint16_t n : {l, g, d ? r : (uint16_t)0}) { const uint16_t c0 = s0 & n; s0 ^= n; const uint16_t c1 = s1 & c0; s1 ^= c0; s2 |= c1; }
            }
            o[(size_t)y] = (uint16_t)(~s2 & s1 & (s0 | a[(size_t)y]));
        }
        return o;
    }
    static int count(const Cells& a) { int n = 0; for (uint16_t r : a) for (; r; r &= (uint16_t)(r - 1)) n++; return n; }
    // the drawing as the song keeps it: 16 numbers, a column each, bit 0 its lowest cell
    static Cells read(const std::vector<JValue>& a) { Cells o{}; for (size_t x = 0; x < W && x < a.size(); x++) { const int c = (int)a[x].num(); for (int y = 0; y < H; y++) if (c >> y & 1) o[(size_t)y] |= (uint16_t)(1u << x); } return o; }

    // for the picture: [0] the column that plays (-1: none), [1] the generation, [2..13] the living, [14..25] those born last
    int drRead(float* o, uint32_t& seq) const override {
        seq = ++told; o[0] = active() && last != LLONG_MIN ? (float)col : -1; o[1] = (float)gen;
        for (size_t y = 0; y < H; y++) { o[2 + y] = now[y]; o[14 + y] = born[y]; }
        return 26;
    }

 protected:
    Cells seedCells{}, now{}, born{}, old{}; int len = 16, dir = 0, per = 8, ret = 4, voices = 3, by = 2, col = -1; double fade = .5; bool tie = false; long long gen = -1; mutable uint32_t told = 0;
    void settings() override {
        const Cells s = read(p.at("cells").a); if (s != seedCells) { seedCells = s; gen = -1; }
        const std::string l = text("life", "slow"), r = text("ret", "4"), d = text("dir", "fwd");
        const int p1 = l == "off" ? 0 : l == "norm" ? 8 : l == "fast" ? 4 : 16, r1 = r == "never" ? 0 : std::max(1, std::atoi(r.c_str()));
        if (p1 != per || r1 != ret) { per = p1; ret = r1; gen = -1; }
        len = whole("len", 16, 1, W); dir = d == "back" ? 1 : d == "pend" ? 2 : d == "rand" ? 3 : 0;
        voices = whole("voices", 3, 1, 6); by = whole("by", 2, 1, 4); fade = num("fade", 50, 0, 100) / 100; tie = flag("tie");
    }
    void grow() { const Cells n = life(now); gen++; if (count(n) < 3) { old = born = Cells{}; now = seedCells; born = now; return; } for (size_t y = 0; y < H; y++) { old[y] = (uint16_t)(n[y] & now[y] & ~born[y]); born[y] = (uint16_t)(n[y] & ~now[y]); } now = n; }
    void step(long t, long long k, bool) override {
        // which generation belongs to this step: it follows from the step alone
        const long long in = ret ? k % ((long long)len * ret) : k, g = per ? std::min(in / per, 20000LL) : 0;
        if (gen < 0 || g < gen) { gen = 0; now = born = seedCells; old = Cells{}; }
        while (gen < g) grow();
        col = StepSeq::stepOf(k, len, dir); const uint16_t bit = (uint16_t)(1u << col), before = (uint16_t)(1u << ((col + W - 1) % W));
        int left = voices; const double beat = beatOf(k);
        for (int pass = 0; pass < 2 && left > 0; pass++) for (int y = 0; y < H && left > 0; y++) {   // the newborn first
            const uint16_t r = now[(size_t)y]; const bool young = born[(size_t)y] & bit;
            if (!(r & bit) || young == (pass == 1)) continue;
            int run = 1;
            if (tie && dir == 0) { if (col > 0 && (r & before) && last == k && gen == lastGen) continue; while (col + run < len && (r >> (col + run) & 1)) run++; }
            hit(t, degree(beat, (y - 4) * by), young ? .95 : (old[(size_t)y] & bit ? .8 - .55 * fade : .85 - .3 * fade), rate * (run - 1 + gate)); left--;
        }
        lastGen = gen;
    }
    long long lastGen = -1;
};

// ---------------------------------------------------------------------------------------------- Habit
struct Habit : Player {
    static constexpr int kMax = 16;
    explicit Habit(RenderContext& c) : Player(c) {}
    // what the dice of step k say: the note (0..1 of the range), whether it rests, how hard, how long
    struct Dice { double u, rest, v, l, chord; };
    static Dice dice(int seed, long long k) { NoteRnd R((uint32_t)seed * 7919u, (uint32_t)k, 17); const double a = R.next(), b = R.next(); Dice d; d.u = (a + b) / 2; d.rest = R.next(); d.v = R.next(); d.l = R.next(); d.chord = R.next(); return d; }
    static bool fresh(int seed, long long k, double keep) { NoteRnd R((uint32_t)seed * 7919u, (uint32_t)k, 23); return R.next() >= keep; }
    // the height of a slot in steps of the scale; every fourth one likes the chord's notes
    static int degOf(const Dice& d, int slot, int range) {
        int g = (int)std::lround((d.u - .5) * 2 * range);
        if (slot % 4 == 0 && d.chord < .75) { const int o = (int)std::floor(g / 7.0), r = g - o * 7; g = o * 7 + (r < 2 ? 0 : r < 3 ? 2 : r < 6 ? 4 : 7); }
        return g;
    }
    // for the picture: [0] the slot that plays, [1] how many, then for each: 200 + its height (0: a rest) + 1000 * rounds kept
    int drRead(float* o, uint32_t& seq) const override {
        seq = ++told; o[0] = active() && last != LLONG_MIN ? (float)slot : -1; o[1] = (float)n;
        for (int i = 0; i < n; i++) { bool rest; const int g = what(i, rest); o[2 + i] = (float)((rest ? 0 : 200 + g) + 1000 * std::min(99, age[i])); }
        return 2 + n;
    }

 protected:
    int n = 8, range = 5, slot = 0, age[kMax] = {}, pin[kMax] = {}; long long from[kMax] = {}; double keep = .8, rests = .2, longs = 0; mutable uint32_t told = 0; bool made = false;
    void settings() override {
        const int m = whole("steps", 8, 2, kMax); if (m != n) { n = m; made = false; }
        const double h = num("habit", 80, 0, 100) / 100; keep = h >= .995 ? 2 : h <= .005 ? -1 : std::pow(h, .45);   // most of the dial is where it slowly learns
        rests = num("rests", 20, 0, 100) / 100; range = whole("range", 5, 1, 14); longs = num("long", 0, 0, 100) / 100;
        const auto& a = p.at("pins").a; for (int i = 0; i < kMax; i++) pin[i] = (size_t)i < a.size() ? (int)a[(size_t)i].num() : 0;   // 0: free, 999: a rest, else 200 + the height
        if (lastSeed != seed) { lastSeed = seed; made = false; }
    }
    int lastSeed = 1;
    int what(int i, bool& rest) const {
        if (pin[i]) { rest = pin[i] == 999; return rest ? 0 : pin[i] - 200; }
        const Dice d = dice(seed, from[i]); rest = d.rest < rests; return degOf(d, i, range);
    }
    void reset() override { Player::reset(); made = false; }
    void freeStart() override { Player::freeStart(); made = false; }
    void step(long t, long long k, bool again) override {
        if (again || !made) {   // the ring as it stands here: when was each slot thrown last?
            for (int i = 0; i < n; i++) {
                long long j = k - 1 - (((k - 1 - i) % n) + n) % n; int a = 0;
                if (keep > 1) { a = j >= 0 ? (int)std::min<long long>(99, j / n) : 0; j = i; }
                else for (int g = 0; g < 4096 && j >= n && !fresh(seed, j, keep); g++) { j -= n; a++; }
                from[i] = j < 0 ? i : j; age[i] = a;
            }
            made = true;
        }
        slot = (int)(k % n);
        if (k >= n && fresh(seed, k, keep) && !pin[slot]) { from[slot] = k; age[slot] = 0; } else if (k >= n) age[slot]++;
        bool rest; const int g = what(slot, rest); if (rest) return;
        const Dice d = dice(seed, from[slot]);
        hit(t, degree(beatOf(k), g), (slot % 4 == 0 ? .8 : .55) + .2 * d.v, rate * gate * (d.l < longs ? 2.6 : 1));
    }
};

// ---------------------------------------------------------------------------------------------- Metro
struct Metro : Player {
    static constexpr int kStations = 24, kLines = 48, kTrains = 4;
    struct Station { double x = 0, y = 0; int deg = 0; }; struct Line { int a = 0, b = 0, col = 0, len = 1; };
    explicit Metro(RenderContext& c) : Player(c) {}
    // how many steps a line takes; the picture is twice as wide as it is high (for the picture too)
    static int ways(double x0, double y0, double x1, double y1) { return std::max(1, (int)std::lround(std::hypot((x1 - x0) * 2, y1 - y0) * 5.5)); }
    // for the picture: [0] how many trains, then for each: from, to, how far (0..1), its colour
    int drRead(float* o, uint32_t& seq) const override {
        seq = ++told; const bool on = active() && last != LLONG_MIN; o[0] = on ? (float)trains : 0; const double at = std::max(0.0, beatAt(clock) / rate);
        for (int i = 0; i < kTrains; i++) { const Train& r = tr[i]; const double L = (double)std::max(1LL, r.at - r.left); o[1 + i * 4] = (float)r.from; o[2 + i * 4] = (float)r.to; o[3 + i * 4] = (float)std::max(0.0, std::min(1.0, (at - (double)r.left) / L)); o[4 + i * 4] = (float)r.col; }
        return 17;
    }

 protected:
    struct Train { int from = 0, to = 0, col = 0, hops = 0; long long left = 0, at = 0; };
    std::array<Station, kStations> st; std::array<Line, kLines> ln; int nS = 0, nL = 0, trains = 2, spread = 0, restart = 4; double changes = .4; bool open[4] = {true, true, true, true}; Train tr[kTrains]; long long epoch = -1, seen = -1; mutable uint32_t told = 0;
    void settings() override {
        const auto &a = p.at("stations").a, &b = p.at("lines").a; const int s0 = nS, l0 = nL; bool moved = false; nS = nL = 0;
        for (size_t i = 0; i + 2 < a.size() && nS < kStations; i += 3) { Station s{a[i].num(), a[i + 1].num(), (int)a[i + 2].num()}; Station& o = st[(size_t)nS++]; moved |= s.x != o.x || s.y != o.y; o = s; }
        for (size_t i = 0; i + 2 < b.size() && nL < kLines; i += 3) { Line l{(int)b[i].num(), (int)b[i + 1].num(), std::max(0, std::min(3, (int)b[i + 2].num())), 1}; if (l.a < 0 || l.b < 0 || l.a >= nS || l.b >= nS || l.a == l.b) continue;
            const Station &A = st[(size_t)l.a], &B = st[(size_t)l.b]; l.len = ways(A.x, A.y, B.x, B.y); Line& o = ln[(size_t)nL++]; moved |= l.a != o.a || l.b != o.b || l.col != o.col || l.len != o.len; o = l; }
        const int t0 = trains, r0 = restart; trains = whole("trains", 2, 1, kTrains); changes = num("chg", 40, 0, 100) / 100; spread = whole("spread", 0, 0, 2);
        for (int i = 0; i < 4; i++) { const char k[3] = {'l', (char)('1' + i), 0}; open[i] = !p.at(k).t || flag(k); }
        const std::string r = text("again", "4"); restart = r == "never" ? 0 : std::max(1, std::atoi(r.c_str()));
        if (moved || s0 != nS || l0 != nL || t0 != trains || r0 != restart) epoch = -1;
    }
    void depart(Train& r, int i, long long k) {   // at station r.to at step k: which way now?
        const int here = r.to, was = r.from; NoteRnd R((uint32_t)seed * 31u + (uint32_t)i, (uint32_t)r.hops, 41); r.hops++;
        int pick[3][kLines], n[3] = {0, 0, 0};   // the same line onward, any other way, back
        for (int j = 0; j < nL; j++) { const Line& l = ln[(size_t)j]; if (!open[l.col] || (l.a != here && l.b != here)) continue; const int o = l.a == here ? l.b : l.a; const int c = o == was ? 2 : l.col == r.col ? 0 : 1; pick[c][n[c]++] = j; }
        const bool change = R.next() < changes; const int c = n[0] && !(change && n[1]) ? 0 : n[1] ? 1 : 2;
        r.from = here; r.left = k;
        if (!n[c]) { r.at = k + 4; return; }   // every line closed: it waits
        const Line& l = ln[(size_t)pick[c][std::min(n[c] - 1, (int)(R.next() * n[c]))]]; r.to = l.a == here ? l.b : l.a; r.col = l.col; r.at = k + l.len;
    }
    // the trains up to step k; those that arrive at k are told by `hits`
    unsigned drive(long long k) {
        unsigned hits = 0;
        for (int i = 0; i < trains; i++) while (tr[i].at <= k) { const bool stood = tr[i].from == tr[i].to; if (tr[i].at == k && !(stood && tr[i].hops)) hits |= 1u << i; depart(tr[i], i, tr[i].at); }
        return hits;
    }
    void step(long t, long long k, bool again) override {
        if (!nS || !nL) return;
        const long long R = restart ? std::max(1LL, std::llround(restart * 4 / rate)) : 0, e = R ? k / R * R : 0;
        if (e != epoch || (again && k <= seen)) { epoch = e; for (int i = 0; i < kTrains; i++) { tr[i] = Train(); tr[i].from = tr[i].to = i * 3 % nS; tr[i].col = i % 3; tr[i].at = e; tr[i].hops = 0; } }
        seen = k; if (k > e) drive(k - 1);
        int at[kTrains]; for (int i = 0; i < kTrains; i++) at[i] = tr[i].to;   // where they arrive now
        const unsigned h = drive(k);
        for (int i = 0; i < trains; i++) if (h >> i & 1) {
            const Station& s = st[(size_t)at[i]]; int ways = 0; for (int j = 0; j < nL; j++) ways += ln[(size_t)j].a == at[i] || ln[(size_t)j].b == at[i];
            const int up = spread == 1 ? (i & 1 ? 12 : 0) : spread == 2 ? 12 * (i - 1) : 0;
            hit(t, std::max(12, std::min(120, degree(beatOf(k), s.deg) + up)), ways > 2 ? .9 : .7, rate * gate * std::max(1, (int)std::min(8LL, tr[i].at - tr[i].left)));
        }
    }
};

// ---------------------------------------------------------------------------------------------- Fireflies
struct Fireflies : Player {
    static constexpr int kMax = 16, kTick = 24;   // steps of the reckoning in a beat
    // who they are: a drum of the kit (General MIDI, so every kit has it), where in the beat it wants to be, how hard it is hit
    struct Kind { int pad; double place, v; };
    static const Kind& kind(int i) { static const Kind K[kMax] = {{36, 0, .95}, {42, .5, .5}, {38, 0, .7}, {42, .25, .35}, {37, .75, .5}, {46, .5, .4}, {45, .25, .55}, {39, 0, .5}, {42, .75, .3}, {36, .5, .6}, {44, 0, .35}, {47, .75, .5}, {37, .25, .35}, {50, .5, .45}, {42, 0, .4}, {41, .75, .55}}; return K[i & 15]; }
    explicit Fireflies(RenderContext& c) : Player(c) {}
    void reset() override { Player::reset(); tick = LLONG_MIN; }
    // for the picture: [0] how many, [1] how much they agree (0..1), [2..17] where each is in its round (0: it blinks)
    int drRead(float* o, uint32_t& seq) const override { seq = ++told; const bool on = active() && tick != LLONG_MIN; o[0] = on ? (float)n : 0; o[1] = (float)agree; for (int i = 0; i < kMax; i++) o[2 + i] = (float)(ph[i] - std::floor(ph[i])); return 2 + kMax; }

 protected:
    int n = 10; double together = .3, diff = .5, speed = 1, ph[kMax] = {}, agree = 0; bool drums = true, spreadOut = true; long long tick = LLONG_MIN; mutable uint32_t told = 0;
    void settings() override {
        n = whole("num", 10, 2, kMax); together = num("tog", 30, 0, 100) / 100; diff = num("diff", 50, 0, 100) / 100; drums = text("kit", "drums") != "notes"; spreadOut = text("place", "beat") != "one";
        const double s = 1 / std::max(.125, noteBeats(text("rate", "1/4"))); if (s != speed) { speed = s; tick = LLONG_MIN; }
    }
    double own1(int i) const { NoteRnd R((uint32_t)seed, (uint32_t)i, 53); return R.next() * 2 - 1; }
    double first(int i) const { NoteRnd R((uint32_t)seed, (uint32_t)i, 59); return R.next(); }
    double place(int i) const { return spreadOut ? kind(i).place : 0; }
    double omega(int i) const { return speed * (1 + own1(i) * .22 * diff); }   // rounds a beat
    void scatter(long long k) { for (int i = 0; i < kMax; i++) { ph[i] = first(i) + omega(i) * (double)k / kTick; ph[i] -= std::floor(ph[i]); } }
    // one tick; told(i, part of the tick) for everyone that blinks in it
    template <class F> void go(long long k, F&& blinks) {
        double cs = 0, sn = 0, a[kMax]; for (int i = 0; i < n; i++) { a[i] = (ph[i] - place(i)) * 6.283185307179586; cs += std::cos(a[i]); sn += std::sin(a[i]); }
        agree = std::hypot(cs, sn) / n; const double psi = std::atan2(sn, cs), beat = (double)k / kTick * speed, dt = 1.0 / kTick;
        // below K = 4 d / pi (d: the widest difference in speed) they never agree, above it a common beat appears: the dial's middle
        const double wide = .22 * diff * speed * 6.283185307179586, K = (wide * 1.273 + .15 * speed) * 4.4 * together * together, grid = together > .55 ? (together - .55) / .45 : 0;
        const double even = 1 - std::max(0.0, (together - .85) / .15);   // at the very end every difference in speed is gone
        for (int i = 0; i < n; i++) {
            const double w = speed + (omega(i) - speed) * even, pull = (K * agree * std::sin(psi - a[i]) + grid * grid * 9 * speed * std::sin(beat * 6.283185307179586 - a[i])) / 6.283185307179586;
            const double d = std::max(0.0, (w + pull) * dt), was = ph[i]; ph[i] += d;
            if (ph[i] >= 1) { blinks(i, d > 1e-9 ? (1 - was) / d : 0); ph[i] -= std::floor(ph[i]); }
        }
    }
    long nextOwn() override { return kNever; }
    void step(long, long long, bool) override {}
    void own(long) override {}
    void blockStart() override {
        if (!active()) { tick = LLONG_MIN; return; }
        const double b = beatAt(clock), z = b + (double)c.Q * c.bpf; const long long from = (long long)std::floor(b * kTick), to = (long long)std::ceil(z * kTick);
        if (tick == LLONG_MIN || tick < from - 1 || tick > to + 1) {   // a start or a jump: from up to eight beats before
            tick = std::max(0LL, from - 8 * kTick); scatter(tick); while (tick < from) { go(tick, [](int, double) {}); tick++; }
        }
        for (; tick < to; tick++) go(tick, [&](int i, double part) {
            const double at = (((double)tick + part) / kTick); const long f = std::max(clock, (long)std::llround(timeOf(at)));
            NoteRnd R((uint32_t)seed, (uint32_t)i, (uint32_t)(long long)std::floor(at * 4)); const double v = kind(i).v * (.85 + .3 * R.next()) * level * 1.25 * (nHeld > 0 ? .4 + .75 * lastVel : 1);
            const int q = drums ? kind(i).pad + 12 * oct : degree(at, i * 2 - 4); later(f, clock, q, std::max(.05, std::min(1.0, v)), frames(std::max(.05, (drums ? .25 : 1 / speed) * gate)), -1, 0, -1, true);
        });
    }
};

// ---------------------------------------------------------------------------------------------- Answer
struct Answer : Player {
    static constexpr int kNotes = 64, kPage = 28;
    struct N { double s = 0, l = .25; int p = 60; double v = .8; };
    explicit Answer(RenderContext& c) : Player(c) {}
    void reset() override { Player::reset(); nq0 = na = 0; win = LLONG_MIN; done = -1e18; ansAt = 1e18; quiet = 0; }
    long memory(const Ctx& x) const override { return (long)(2 * turn / x.bpf) + 1; }
    bool busy() const override { return NoteFx::busy() || na || nq0 || (c.rolling && other); }

    // The answer to a phrase of P beats: free 0..1 (0: the same again), more -1..1 (fewer or more notes). `mask`: the notes it may
    // use where it is played. Nothing here is learned from anyone's music: turn the melody round, move it, shift its rhythm,
    // leave notes out or fill in the steps between, and end on a note that rests. a has room for kNotes. (For the tests too.)
    template <class M> static int compose(const N* q, int nq, double P, double freedom, double more, int up, uint32_t seed, uint32_t turnNo, M&& mask, N* a) {
        if (!nq) return 0;
        NoteRnd R(seed * 101u, turnNo, 67); const double f = std::max(0.0, std::min(1.0, freedom)); int n = 0; double mid = 0; for (int i = 0; i < nq; i++) mid += q[i].p; mid /= nq;
        const double how = R.next(), much = R.next(), late = R.next(); const bool turnRound = much < f * .9 && how < .4, backward = much < f * .9 && how >= .4 && how < .65;
        const int move = f > .15 ? (int)std::lround((R.next() * 6 - 3) * f) : 0; const double shift = late < f * .5 ? (R.next() < .5 ? .5 : -.5) : 0;
        for (int i = 0; i < nq && n < kNotes; i++) {
            const double strong = std::fabs(q[i].s - std::round(q[i].s)) < .07 ? 1 : 0, r1 = R.next(), r2 = R.next(), r3 = R.next(), r4 = R.next();
            if (more < 0 && i && r1 < -more * (strong > 0 ? .45 : .95)) continue;
            N x = q[i]; int from = backward ? q[nq - 1 - i].p : q[i].p; if (turnRound) from = (int)std::lround(2 * mid - from);
            x.s += shift; if (x.s < 0) x.s += P; if (x.s >= P - 1e-6) x.s -= P; x.l = std::min(x.l, P - x.s);
            const uint16_t m = mask(x.s); x.p = SongNotes::walk(from, move + (r2 < f * .45 ? (r3 < .5 ? -1 : 1) * (r4 < .3 ? 2 : 1) : 0), m) + up; x.v = std::max(.2, std::min(1.0, x.v * (.92 + .16 * r4)));
            if (f < .02 && !up) x.p = q[i].p;
            a[n++] = x;
            if (more > 0 && r1 < more * .8 && x.l > .2 && n < kNotes) {   // a long note becomes two: a step beside it, on the half
                N y = x; const double half = std::max(.125, std::round(x.l * 2) / 4); if (half < x.l - .06) { a[n - 1].l = half; y.s += half; y.l = x.l - half; y.p = SongNotes::walk(x.p, r3 < .5 ? 1 : -1, mask(y.s)); y.v *= .85; a[n++] = y; }
            }
        }
        std::sort(a, a + n, [](const N& x, const N& y) { return x.s != y.s ? x.s < y.s : x.p < y.p; });
        for (int i = 0; i + 1 < n;) { if (std::fabs(a[i].s - a[i + 1].s) < 1e-6 && a[i].p == a[i + 1].p) { a[i].l = std::max(a[i].l, a[i + 1].l); for (int j = i + 1; j + 1 < n; j++) a[j] = a[j + 1]; n--; } else i++; }
        if (n && f > .05) {   // it ends on a note that rests: the root or the fifth of the key or the chord, held a little
            N& e = a[n - 1]; const uint16_t m = mask(e.s); const int r = mask.root(e.s); int best = e.p, off = 99;
            for (int d = -7; d <= 7; d++) { const int t = e.p + d, pc = ((t - r) % 12 + 12) % 12; if (SongNotes::in(m, t) && (pc == 0 || pc == 7) && std::abs(d) + (pc == 7) < off) { off = std::abs(d) + (pc == 7); best = t; } }
            e.p = best; e.l = std::min(P - e.s, e.l + .5 * f);
        }
        for (int i = 0; i < n; i++) { while (a[i].p > 120) a[i].p -= 12; while (a[i].p < 12) a[i].p += 12; }
        return n;
    }
    // for the picture: [0] beats of a turn, [1] where it is in the two turns (0..2, -1: at rest), [2] how many notes the question
    // has, [3] the answer, [4] the first one of this page, then the start and (pitch * 1024 + length * 32) of each, both in a row
    int drRead(float* o, uint32_t& seq) const override {
        seq = ++told; o[0] = (float)turn; o[1] = busy() && (c.rolling || nHeld || na || nq0) ? (float)where : -1; o[2] = (float)nShow; o[3] = (float)nShowA; const int all = nShow + nShowA, pages = std::max(1, (all + kPage - 1) / kPage), at = (int)(told % (uint32_t)pages) * kPage; o[4] = (float)at; int k = 5;
        for (int i = at; i < all && i < at + kPage; i++) { const N& x = i < nShow ? show[i] : ans[i - nShow]; o[k++] = (float)x.s; o[k++] = (float)(x.p * 1024 + std::min(1023, (int)std::lround(x.l * 32))); }
        return k;
    }

 protected:
    N que[kNotes], show[kNotes], ans[kNotes]; double held[128] = {}; int nq0 = 0, nShow = 0, nShowA = 0, na = 0, up = 0; long long win = LLONG_MIN; double turn = 4, freedom = .4, more = 0, done = -1e18, ansAt = 1e18, ansEnd = 0, where = 0, askAt = 0, quiet = 0; bool other = false, pause = false, thru = true; uint32_t turns = 0; mutable uint32_t told = 0;
    struct Mask { const Answer& a; double from; uint16_t operator()(double s) const { return a.notes(from + s); } int root(double s) const { const uint16_t m = a.notes(from + s); if (a.song->stepAt(from + s) >= 0 || a.song->root < 0) { for (int q = 0; q < 12; q++) if (SongNotes::in(m, q) && SongNotes::in(m, q + 7)) return q; return 0; } return a.song->root; } };

    void settings() override {
        const double b = noteBeats(text("turn", "1 bar")); if (b > 0 && b != turn) { turn = b; win = LLONG_MIN; nq0 = 0; }
        freedom = num("free", 40, 0, 100) / 100; more = num("more", 0, -100, 100) / 100; up = whole("up", 0, -36, 36); other = text("from", "own") == "track"; pause = text("when", "turns") == "pause"; thru = !p.at("thru").t || flag("thru");
    }
    void freeStart() override { Player::freeStart(); nq0 = na = 0; win = LLONG_MIN; done = -1e18; ansAt = 1e18; }
    bool startsOver() const override { return !nq0 && !na; }
    void keyOn(long t, int k, double v, long len) override {
        if (thru) sound(t, k, v, len, k, 0, k);
        if (other) return;
        const double b = beatAt(t); const long long w = (long long)std::floor((b + .12) / turn);   // a little before the line counts for the turn to come
        if (!pause && (w & 1)) return;
        if (pause && na) { na = 0; ansAt = 1e18; }   // whoever plays into the answer takes the word back
        if (!nq0) askAt = pause ? std::floor(b * 4 + .02) / 4 : (double)w * turn;
        if (nq0 < kNotes) que[nq0++] = {std::max(0.0, b - askAt), -1, k, v}; quiet = b;
    }
    void keyOff(long t, int k) override { release(t, k); const double b = beatAt(t); if (!other) for (int i = nq0; i-- > 0;) if (que[i].p == k && que[i].l < 0) { que[i].l = std::max(.05, b - askAt - que[i].s); break; } quiet = b; }
    void fromTrack(double a, double z) {   // the notes of another track's clips between two beats ("cn", model/scene.h canonNotes)
        nq0 = 0; askAt = a; const JValue& cn = p.at("cn"); const auto &g = cn["sg"].a, &f = cn["ph"].a;
        for (size_t i = 0; i + 2 < g.size(); i += 3) {
            const double s = g[i].num(), e = s + g[i + 1].num(); const size_t w = (size_t)g[i + 2].num(); if (e <= a || s >= z || w >= f.size() || f[w].a.empty()) continue;
            const auto& n = f[w].a; const double P = std::max(.25, n[0].num(4));
            for (double r = s + std::floor((std::max(a, s) - s) / P) * P; r < std::min(z, e); r += P) for (size_t j = 1; j + 3 < n.size() && nq0 < kNotes; j += 4) { const double at = r + n[j].num(); if (at >= a - 1e-6 && at < std::min(z, e) - 1e-6) que[nq0++] = {std::max(0.0, at - a), std::min(n[j + 1].num(), z - at), (int)n[j + 2].num(60), n[j + 3].num(.8)}; }
        }
        std::sort(que, que + nq0, [](const N& x, const N& y) { return x.s != y.s ? x.s < y.s : x.p < y.p; });
    }
    void reply(double at, double P, uint32_t no) {
        for (int i = 0; i < nq0; i++) if (que[i].l < 0) que[i].l = std::max(.05, P - que[i].s);
        na = nq0 ? compose(que, nq0, P, freedom, more, up + 12 * oct, (uint32_t)seed, no, Mask{*this, at}, ans) : 0; std::copy(que, que + nq0, show); nShow = nq0; nShowA = na; nq0 = 0; ansAt = at; ansEnd = at + P;
    }
    void step(long, long long, bool) override {}
    // the line between two turns, at its own frame: the question ends and the answer begins, or it listens again
    bool byTurns() const { return !pause || other; }
    long nextOwn() override { return byTurns() && win != LLONG_MIN ? (long)std::ceil(timeOf((double)(win + 1) * turn) - 1e-3) : kNever; }
    void own(long) override { win++; newTurn(true); play((double)win * turn - 1e-7, end); }
    void newTurn(bool heard) {
        const double at = (double)win * turn;
        if (win & 1) { if (other && c.rolling && win > 0) fromTrack(at - turn, at); if (heard || other) reply(at, turn, (uint32_t)(win / 2)); else nq0 = 0; }
        else { na = 0; if (askAt < at - 1e-6) nq0 = 0; }
    }
    void play(double a, double z) {
        for (int i = 0; i < na; i++) { const double at = ansAt + ans[i].s; if (at >= a && at < z) later(std::max(clock, (long)std::ceil(timeOf(at) - 1e-3)), clock, ans[i].p, ans[i].v * level * 1.25, frames(std::max(.03, ans[i].l * gate * 1.25)), -1, 0, -1, true); }
    }
    double end = 0;
    void blockStart() override {
        const double b = beatAt(clock); double a = b - 1e-7; const double z = b + (double)c.Q * c.bpf - 1e-7; const bool on = done > a - .02 && done < a + .02; if (on) a = done;
        done = end = z; if (a >= z) return;
        if (byTurns()) {
            const long long w = (long long)std::floor(b / turn + 1e-7); if (win == LLONG_MIN || (!on && w != win)) { win = w; newTurn(false); }   // a start or a jump; else own() does it
            where = b / turn - (double)(w - (w & 1)); play(a, std::min(z, (double)(win + 1) * turn - 1e-7));
        } else {
            if (na && b >= ansEnd) { na = 0; ansAt = 1e18; }
            if (nq0 && nHeld == 0 && b - quiet >= .9) {   // a beat of silence: its turn, on the next beat
                const double at = std::ceil(b - 1e-6), P = std::max(1.0, std::min(turn * 2, std::ceil(quiet - askAt - 1e-6))); reply(at, P, turns++);
            }
            where = na ? (b < ansAt ? 1 : 1 + (b - ansAt) / std::max(.25, ansEnd - ansAt)) : nq0 ? std::min(1.0, (b - askAt) / turn) : 0; play(a, z);
        }
    }
};

}  // namespace midi
}  // namespace al
