// The engine's modulation graph (task VE7, 14 Dec 2026; design: docs/perf/value-engine-design.md, 1.2). The successor of the
// automation set (task NB 'auto', task SLF's modulators): everything that moves a parameter by itself lives here, beside the
// parameter table (param_table.h) that holds what the hand set.
//
//   targets  a parameter the graph gives its value: an automation lane, modulation routes, a macro's drive, or any mix of them
//   sources  LFO, Random, Steps (the page's modVal, the same numbers as task SLF) and external ones ('px': a number the editor
//            sends, smoothed over 20 ms; Vector Map and whatever is not ported yet)
//   routes   source -> target with a depth
//   dials    a source's own dials can be targets too (25 Dec 2026): its lane, and the sources that move it. Those belong to the one
//            source and stand before it in the list
//   controls a handle of kind CTL (a macro): a value of its own (base, lane, modulators) that drives other targets
//
// THE VALUE LAW, per quantum, on the audio thread that owns the target's node (the same law in an export):
//
//   base  = the hand holds it, or it has no lane, or the song stands ? the table's base : lane(beat)   automation is the base
//   base  = driven by a control and not held ? a + (b - a) * value(control) : base                      a macro drives
//   value = clamp(base + sum(depth_i * source_i), 0, 1)                                                 modulation adds
//   raw   = scale(value) -> the device;   out = value (what task VE8 reports)
//
// So a modulated knob the hand moves keeps its modulation around the new place, and a held knob is never pulled back by its lane.
//
// Threads: the command thread builds a graph ('pgraph', or 'auto' converted) and hands it over by one pointer, as the automation
// set was; it never changes a graph an audio thread may read, except the two mailboxes below. Each audio thread evaluates only
// the targets and sources of the nodes it owns. What another thread (or the command thread, for the carry-over into the next
// graph) may read is kept in atomics: a source's restart time and external value, a control's value, a target's last base.
// Nothing here takes a lock, allocates or reads text on an audio thread.
//
// This header knows nothing about the engine's graph of tracks: the engine walks the targets and puts the values into the sound
// (engine_main.cpp, 'task VE7'). The numbers (lane, curve, scale, sources) are all here, so a native editor or a test can use them.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "json_value.h"
#include "jsmath.h"
#include "lfo_shop.h"
#include "mod_watch.h"
#include "morph.h"
#include "param_table.h"
#include "rand_range.h"
#include "sigil.h"
#include "song_notes.h"
#include "tide_mod.h"
#include "vector_map.h"
#include "weather.h"
#include "web.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace al {

struct ModGraph {
    struct Route { int src = -1; double d = 0; bool key = false; };   // key: what it adds goes in steps of the song's notes (Lane::ky)
    // In key: a knob that moves a pitch, and which notes it may stand on. A frequency (abs) stands on the notes themselves; a transpose
    // of an instrument moves the note that was played last, and that one has to land on them
    struct InKey {
        bool abs = false, whole = false; double lo = 0, span = 0; SongNotes notes;   // lo: where the knob begins, a note's number or semitones; span: its range in semitones; whole: it only knows whole ones
        double nearest(double q, uint16_t mask) const {
            const int r = (int)std::lround(q); double best = q, off = 99;
            for (int k = r - 12; k <= r + 12; k++) if (SongNotes::in(mask, k) && std::fabs(k - q) < off - 1e-9) { off = std::fabs(k - q); best = k; }
            return best;
        }
        // base: the knob without them, 0..1; move: what they add; note: the one played last, -1: none yet. Returns what they add in key
        double move(double base, double m, double beat, int note) const {
            const uint16_t mask = notes.at(beat); const double at = lo + base * span;
            if (abs) return (nearest(at + m * span, mask) - lo) / span - base;
            const double n = note >= 0 ? note : 60 + std::max(0, notes.root), fine = at - std::floor(at + .5);   // a fine tuning stays
            return (nearest(n + at - fine + m * span, mask) - n + (whole ? 0 : fine) - at) / span;
        }
    };
    // ---- a target (called a lane since task NB; a control is one too) ----
    struct Lane {
        int node = -1, kind = 0, slot = -1; std::string key;
        std::vector<double> b, v, c, map;   // the lane's points (beat, value 0..1, curve), empty: no lane; the knob's scale
        std::vector<RandPt> rnd; uint32_t salt = 0;   // its dots' random ranges (rand_range.h), one entry per dot; empty: none has one
        JValue obj;                          // an effect's {key: number} for a target without a handle (the 'auto' way in)
        int h = -1; ParamTable::Ent* ent = nullptr;   // its handle in the parameter table (the hand's base, hold, out), or none
        // the song's parts for the sources that go by them, while Live is off: from beat s to e, laps of `len` beats counted from beat o,
        // the lap that begins there is the round `r`. In the order of s
        struct Span { double s = 0, e = 0, o = 0, len = 0; uint32_t r = 1; };
        std::vector<Span> sp;
        void spanAt(double beat, double& a, double& len, uint32_t& round) const {
            auto i = std::upper_bound(sp.begin(), sp.end(), beat, [](double b, const Span& q) { return b < q.s; });
            if (i == sp.begin()) return;
            const Span& q = *--i; if (beat >= q.e || !(q.len > 0)) return;
            const double k = std::floor((beat - q.o) / q.len + 1e-9); a = q.o + k * q.len; len = q.len; round = (uint32_t)std::max(1.0, q.r + k);
        }
        bool viaTab = false;                 // put into the sound the table's way (by place, ramped where the handle asks): 'pgraph' targets
        bool hasB = false;                   // 'auto' "b": the list brought the knob's own value (its base while no lane rules)
        bool part = false;                   // 'auto' "part":1: its values belong to the parts of Live: they glide when a part takes over
        bool ctl = false;                    // a control: its value is published, nothing goes into the sound
        int drv = -1; double da = 0, db = 1; bool dinv = false;   // driven by control `drv` (an index in lanes, always before this one)
        std::vector<JValue> picks;      // a choice: {key: text, number or bool} for each dot of a Morph, its only route
        std::shared_ptr<const InKey> ky;                          // null: none of its modulators goes in key
        std::vector<Route> routes; int r0 = 0;                    // its modulation; r0: its first place in the graph's route state
        // owner only (the audio thread that owns the node)
        double last = NAN; uint64_t parSeen = 0; uint32_t curSeen = 0; bool wasHeld = false;
        std::shared_ptr<ModWatch> watch;                          // the sum of its modulation, for the dial that shows it
    };
    // ---- a source ----
    // Envelope (ENV) and Sidechain (SIDE) run here too (22 Dec 2026, Fortuan Native): their value is a state that goes on quantum by
    // quantum (SrcSt::lv), followed by the thread that owns the source.
    // Vector Map (VMAP): one value of one particle, read from a track of the field worked out when the graph is built (vector_map.h).
    // Tide (TIDE): water with floats (tide_mod.h), each route a float; notes or a sound throw stones in, whose rings are state (SrcSt::wu ...).
    // Pass (PASS): how many times the part that plays in Live has come round: 0 the first time, 1 at the n-th; then it stays (mode 0) or
    // starts again (mode 1). Without Live the song's own parts count (Lane::sp), 0 where there are none (alengine 1.85).
    // Sigil (SIGIL): a dot on a shape (sigil.h), one value of it per route.
    // Weather (WEATHER): a small sky (weather.h), one of its values per route. Web (WEB): knots on elastic threads (web.h), one knot per route.
    // Pressure (PRESS): how hard a pad or key of the track is pressed (the live 'press'), with a dead zone, a curve and a smoothing.
    // Morph (MORPH): a finger between up to five settings (morph.h): what it adds to one knob, or (val 1) the number of the closest one.
    enum { LFO = 0, RND = 1, STEPS = 2, EXT = 3, ENV = 4, SIDE = 5, VMAP = 6, SIGIL = 7, TIDE = 8, WEATHER = 9, WEB = 10, PASS = 11, MORPH = 12, PRESS = 13, TYPES = 14 };
    // a source's dials that a lane or other sources move, in the order of dialNames()
    enum { D_HZ, D_PER, D_PH, D_AMT, D_GL, D_N, D_A, D_DC, D_SU, D_RL, D_AT, D_TH, D_OD, D_OC, D_AH, D_TU, D_PU, D_ANG, D_SIZE, D_STR, D_RO, D_RE, D_MO, D_SK,
           D_STO, D_RN, D_GU, D_DL, D_PX, D_PY, D_SW, D_HO, D_WI, D_PL, D_GK, D_GX, D_GY,
           D_WA, D_WR, D_WD, D_WB, D_WL, D_WQ, D_WS, D_WP, D_WV, D_WC,
           D_SA, D_V1, D_V2, D_LA, D_COUNT };
    struct Moved {
        int dial = 0; Lane L; double b = 0;            // L: its lane's points and its routes; b: where the hand has it, 0..1
        double lo = 0, hi = 1; bool log = false; std::vector<double> list;   // its scale; a list: whole steps from one to the next (note lengths)
        double real(double v) const {
            v = std::max(0.0, std::min(1.0, v));
            if (!list.empty()) return list[(size_t)std::lround(v * (double)(list.size() - 1))];
            return log ? lo * std::pow(hi / lo, v) : lo + (hi - lo) * v;
        }
    };
    // A source whose speed is moved: how far it has come by each beat, added up ahead from the song's start with everything that is a
    // pure function of the song (lanes, LFOs in time ...), so the same bar is the same movement again. Notes and sound come on top (SrcSt::lx).
    struct Way {
        double step = 1 / 32.0; std::vector<double> x[2]; double r0[2] = {}, r1[2] = {};
        double at(double b, int c) const {
            const std::vector<double>& v = x[c]; if (v.size() < 2) return 0;
            if (b <= 0) return b * r0[c];
            const double k = b / step; const size_t i = (size_t)k;
            if (i + 1 >= v.size()) return v.back() + (b - (double)(v.size() - 1) * step) * r1[c];
            return v[i] + (v[i + 1] - v[i]) * (k - (double)i);
        }
    };
    struct Src {
        int type = LFO, sh = 0, mode = 0, rt = 0, sd = 0;   // rt: 0 Song (the beat), 1 Note (restarts at the track's newest note), 2 Free, 3 Part (restarts with the part that plays in Live; per 0: once a part)
        double n = 16, per = 0, hz = 1, ph = 0, amt = 1, gl = 0; bool uni = false, bi = false, hzr = false;   // hzr: rt 3 at a rate in Hz, not once a part
        double st[16] = {};
        // the workshop behind an LFO, Random or Steps (lfo_shop.h): sp its two tools, sa the Shape amount of the newer shapes
        shop::Par sp; double sa = shop::kShape; shop::Shop shp;
        // a copy of another modulator: fast times as fast, la * lk later (cycles; seconds for Envelope, Sidechain and Pressure), up: upside down
        double fast = 1, la = 0, lk = 1; bool up = false;
        struct Late {   // what a source with a state was a moment ago
            static constexpr int kN = 2048; float v[kN] = {}; long long n = 0;
            void put(double x) { v[n++ & (kN - 1)] = (float)x; }
            double at(double back) const { back = std::max(0.0, std::min((double)kN - 3, back)); const long long k = (long long)back; const double f = back - (double)k; auto o = [&](long long i) { return n > i ? (double)v[(n - 1 - i) & (kN - 1)] : 0.0; }; return o(k) + (o(k + 1) - o(k)) * f; }
        };
        std::shared_ptr<Late> late; double tick = 0;   // tick: seconds a quantum
        int loop = 0;         // ENV: 0 once, 1 attack, decay and release again and again while the note is held, 2 attack and decay down to nothing
        int node = -1;        // the track whose notes restart it (rt 1); the audio thread that owns that node keeps its state
        int x = -1;           // EXT: its number in 'px'
        double a = 10, dc = 200, su = .6, rl = 300;   // ENV: attack, decay (ms), sustain 0..1, release (ms)
        double at = 5, th = -40; bool inv = true;      // SIDE: attack (ms; release = rl), threshold dB, inv: loud = down (ducking)
        int key = -1;         // SIDE: the track it listens to
        vmap::Par vp; std::shared_ptr<const vmap::Track> vt; int pt = 0, at5 = 0;   // VMAP: the field, its track, the particle, which of its values
        double od = 1, oc = 0;                       // how far it moves the knob (a depth that is moved itself), and a shift
        // SIGIL: the shapes, how they are looked at; turns of the shape in 4 bars (free: in 8 s); the push of a sound; direction;
        // this route's value, how many times faster it goes, how far ahead of the dot it is
        sigil::Look look; std::shared_ptr<const sigil::Path> pa, pb; double tu = 0, pu = 0, mul = 1, ah = 0; int dir = 0, val = 0;
        int push = -1;                               // SIGIL, TIDE, WEB: the Sidechain source that hears the push or the hits
        // WEATHER: the sky (sd: its number), how it is looked at; its drops: the grid they fall on (beats), how long one rings (beats), not quite on the grid
        weather::Look wx; std::shared_ptr<const weather::Track> wt; double dg = .25, dl = .5; bool loose = false;
        // WEB: the net, how it moves, the recorded hand (gk: the knot from 1, 0 none), plucks: every so many beats, which knot (-1: in turn); this route's knot
        web::Look wb; std::shared_ptr<web::Run> run; std::shared_ptr<const web::Net> net; std::string web; double gk = 0, gx = 0, gy = 0, pg = 0; int pk = -1, kn = 0;
        morph::Pad pad; double mv[morph::MOST] = {}, mo = 0;   // MORPH: the dots, this knob in each of them, and its own value they count from (the finger: wx.px, wx.py)
        // TIDE: the water; ah is the float's place, dir 1: it runs to the left, val: which value; hits: a sound throws the stones, not
        // the notes; span, scale: In key (tidemod::inKey)
        tidemod::Sea sea; bool hits = false; double span = 0; int scale = 0;
        bool stony() const { bool s = sea.stones > 0; for (auto& D : moved) s = s || D.dial == D_WS; return type == TIDE && s; }
        bool notes() const { return rt == 1 || type == ENV || (!hits && stony()); }   // it needs to know when a note begins
        std::vector<Moved> moved; bool pure = false, runs = false;   // pure: a function of the song alone; runs: its speed is moved
        std::shared_ptr<const Way> way; std::shared_ptr<ModWatch> watch;
        int own = -3;         // the node whose thread keeps its state (an 'auto' lane's source belongs to the lane's target); -3: node
        int owner() const { return own != -3 ? own : node; }
        std::string id;       // the editor's name for it: its state goes on into the next graph under the same id
    };
    // a source's state. trig, fLast and ons: written by the audio thread that owns the source's node. x: the command thread ('px').
    struct SrcSt { std::atomic<double> trig{-1}, fLast{-1}; std::atomic<uint32_t> ons{0xFFFFFFFFu}; std::atomic<float> x{0};
        // ENV, SIDE: the value now; ENV: stage (0 off, 1 attack, 2 decay, 3 sustain, 4 release), the frame its last note ends, the frame after the last quantum; SIDE: the smoothed power
        std::atomic<double> lv{0}, pw{0}; std::atomic<int> stg{0}; std::atomic<long long> gate{-1}, next{-1};
        // a source whose speed is moved: how far it has come (what the way ahead does not know, or all of it), the Free clock then, the restart it counts from
        std::atomic<double> lx{0}, ly{0}, lf{-1}, lt{-1};
        // TIDE: its stones (water::Stones): where each fell, how far its ring is, how high; the sound's slow level; the Free clock then
        std::atomic<double> wu[water::Stones::kN] = {}, wg[water::Stones::kN] = {}, wa[water::Stones::kN] = {}, wl{0}, wf{-1}, wt{-2}; };
    // a target's state other threads may read. base: the base it last used. laneN: the table's count of values taken when the lane
    // last ruled (a value from the hand counts as the base only when it came after that). mid, end: a control's value at the
    // quantum's middle and end (effects and instruments take the middle, volume, pan, sends and the master glide to the end).
    struct LaneSt { std::atomic<double> base{NAN}, mid{0}, end{0}, hand{NAN}; std::atomic<uint32_t> laneN{0};
        std::atomic<double> from{NAN}; std::atomic<long long> jumped{-1}; };   // a part's value glides: from here, since that jump

    const void* g = nullptr;        // the graph of tracks it was resolved against
    ParamTable* tab = nullptr;      // the table its handles are in (never freed before this graph: both go at a project load)
    uint64_t gen = 0;
    bool idle = false;              // 'pgraph' "idle":1: sources and routes also run while the song stands (live playing with the transport stopped)
    bool standWork = false;         // something to do while the song stands: a handle (the hand's base), a control's drive, or idle
    // two buffers: when node `a` is on the live path, node `b` must be too (a Sidechain source's track and its target; a target
    // on another track and the track whose notes play its Envelope), so nobody reads a node the other thread is rendering
    std::vector<std::pair<int, int>> ties;
    std::vector<Lane> lanes;        // a control stands before the targets it drives (the one who builds the graph sees to it)
    std::vector<Src> src;
    std::unique_ptr<SrcSt[]> ss;    // per source
    std::unique_ptr<LaneSt[]> ls;   // per target
    std::unique_ptr<std::atomic<double>[]> rs;   // per route: an external source's smoothed value at this target (NAN: not started)
    int routesN = 0, lanesWithPts = 0, ctlN = 0;
    std::vector<int> xsrc;          // px number -> source, -1: none

    // after lanes and src are filled (command thread, before the graph is handed over)
    void seal() {
        ss.reset(new SrcSt[src.size() ? src.size() : 1]); ls.reset(new LaneSt[lanes.size() ? lanes.size() : 1]);
        routesN = 0; lanesWithPts = 0; ctlN = 0; standWork = idle;
        for (auto& L : lanes) { L.r0 = routesN; routesN += (int)L.routes.size(); if (!L.b.empty()) lanesWithPts++; if (L.ctl) ctlN++; if (L.ent || L.drv >= 0) standWork = true; }
        rs.reset(new std::atomic<double>[(size_t)routesN ? (size_t)routesN : 1]);
        for (int i = 0; i < routesN; i++) rs[i].store(NAN);
        xsrc.clear();
        for (size_t i = 0; i < src.size(); i++) if (src[i].type == EXT && src[i].x >= 0 && src[i].x < 4096) { if ((size_t)src[i].x >= xsrc.size()) xsrc.resize((size_t)src[i].x + 1, -1); xsrc[(size_t)src[i].x] = (int)i; }
    }
    // the same target in another graph (the same place in the sound): -1 none
    int findLane(const Lane& K) const {
        for (size_t i = 0; i < lanes.size(); i++) { const Lane& L = lanes[i]; if (L.node == K.node && L.kind == K.kind && L.slot == K.slot && L.ctl == K.ctl && L.key == K.key) return (int)i; }
        return -1;
    }
    int findSrc(const std::string& id) const { if (id.empty()) return -1; for (size_t i = 0; i < src.size(); i++) if (src[i].id == id) return (int)i; return -1; }
    // the state of graph O goes on in this one (command thread, before this graph is handed over): a source under the same id
    // (where a Note LFO stands, an external value), a target's last base, an external value's smoothing. So an edit does not click.
    void carryFrom(const ModGraph& O, bool targets = true) {
        for (size_t i = 0; i < src.size(); i++) {
            const int k = O.findSrc(src[i].id); if (k < 0 || O.src[(size_t)k].type != src[i].type) continue;
            ss[i].trig.store(O.ss[k].trig.load()); ss[i].fLast.store(O.ss[k].fLast.load()); ss[i].ons.store(O.ss[k].ons.load()); ss[i].x.store(O.ss[k].x.load());
            ss[i].lv.store(O.ss[k].lv.load()); ss[i].pw.store(O.ss[k].pw.load()); ss[i].stg.store(O.ss[k].stg.load()); ss[i].gate.store(O.ss[k].gate.load()); ss[i].next.store(O.ss[k].next.load());
            if (src[i].late && O.src[(size_t)k].late) src[i].late = O.src[(size_t)k].late;
            if (src[i].run && O.src[(size_t)k].run && src[i].web == O.src[(size_t)k].web) src[i].run = O.src[(size_t)k].run;   // (only audio threads look inside)
            ss[i].lx.store(O.ss[k].lx.load()); ss[i].ly.store(O.ss[k].ly.load()); ss[i].lf.store(O.ss[k].lf.load()); ss[i].lt.store(O.ss[k].lt.load());
            if (src[i].type == TIDE) {
                for (int s = 0; s < water::Stones::kN; s++) { ss[i].wu[s].store(O.ss[k].wu[s].load()); ss[i].wg[s].store(O.ss[k].wg[s].load()); ss[i].wa[s].store(O.ss[k].wa[s].load()); }
                ss[i].wl.store(O.ss[k].wl.load()); ss[i].wf.store(O.ss[k].wf.load()); ss[i].wt.store(O.ss[k].wt.load());
            }
        }
        if (targets) for (size_t i = 0; i < lanes.size(); i++) {
            Lane& L = lanes[i]; const int k = O.findLane(L); if (k < 0) continue;
            const Lane& K = O.lanes[(size_t)k];
            if (!L.hasB) ls[i].base.store(O.ls[k].base.load());   // (else: the base that came with the list is the newest)
            ls[i].from.store(O.ls[k].from.load()); ls[i].jumped.store(O.ls[k].jumped.load()); ls[i].mid.store(O.ls[k].mid.load()); ls[i].end.store(O.ls[k].end.load());
            if (K.ent == L.ent) ls[i].laneN.store(O.ls[k].laneN.load());
            for (size_t r = 0; r < L.routes.size(); r++) { const std::string& id = src[(size_t)L.routes[r].src].id; if (id.empty()) continue;
                for (size_t q = 0; q < K.routes.size(); q++) if (O.src[(size_t)K.routes[q].src].id == id) { rs[L.r0 + (int)r].store(O.rs[K.r0 + (int)q].load()); break; } }
        }
    }

    // ---- the numbers ----
    static double curve(double t, double c) { if (c == 0) return t; const double pw = 1 + std::fabs(c) * 4; return c > 0 ? std::pow(t, pw) : 1 - std::pow(1 - t, pw); }
    // the lane at a beat, 0..1 (not clamped: the law clamps after the modulation was added). pass: picks the values of random dots
    static double laneAt(const Lane& L, double beat, uint32_t pass) {
        const size_t n = L.b.size();
        auto val = [&](size_t i) { return L.rnd.empty() ? L.v[i] : L.v[i] + L.rnd[i].at(pass, L.salt); };
        if (beat <= L.b[0]) return val(0);
        if (beat >= L.b[n - 1]) return val(n - 1);
        size_t lo = 0, hi = n - 1;   // the segment that holds the beat (binary search: long recorded lanes)
        while (hi - lo > 1) { const size_t m = (lo + hi) / 2; if (L.b[m] < beat) lo = m; else hi = m; }
        const double t = (beat - L.b[lo]) / std::max(1e-9, L.b[hi] - L.b[lo]);
        const double a = val(lo);
        return a + (val(hi) - a) * curve(t, L.c[lo]);
    }
    // the knob's own scale at v (clamped to 0..1): the same numbers as ParamTable::scale
    static double mapV(const Lane& L, double v) {
        v = std::max(0.0, std::min(1.0, v));
        const size_t m = L.map.size();
        if (m < 2) return m ? L.map[0] : v;
        const double x = v * (double)(m - 1); const size_t i = std::min(m - 2, (size_t)x);
        return L.map[i] + (L.map[i + 1] - L.map[i]) * (x - (double)i);
    }
    // one quantum of an Envelope: restart = a new note began in it, held = a note sounds at its end. dt in ms
    static void envStep(const Src& M, SrcSt& s, bool restart, bool held, double dt) {
        double v = s.lv.load(std::memory_order_relaxed); int g = s.stg.load(std::memory_order_relaxed);
        dt *= M.fast;
        const bool laps = M.loop && (restart || (held && g >= 1 && g <= 3));
        if (laps) {   // s.pw: laps since the note began, s.lx: where the first one starts
            if (restart) { s.lx.store(v, std::memory_order_relaxed); s.pw.store(0, std::memory_order_relaxed); }
            const double a = std::max(0.1, M.a), d = std::max(0.1, M.dc), rl = M.loop == 1 ? std::max(0.1, M.rl) : 0, P = std::max(10.0, a + d + rl), low = M.loop == 1 ? M.su : 0, foot = low * std::exp(-3.0);
            const double lap = s.pw.load(std::memory_order_relaxed) + dt / P, u = (lap - std::floor(lap)) * P, from = lap < 1 ? s.lx.load(std::memory_order_relaxed) : foot;
            if (u < a) { v = from + (1 - from) * u / a; g = 1; }
            else if (u < a + d) { v = 1 - (1 - low) * (u - a) / d; g = 2; }
            else { v = rl > 0 ? low * std::exp(-3 * std::min(1.0, (u - a - d) / rl)) : 0; g = 3; }
            s.pw.store(lap, std::memory_order_relaxed);
        }
        else if (restart) g = 1; else if (!held && g >= 1 && g <= 3) g = 4;
        if (laps) {}
        else if (g == 1) { v += dt / std::max(0.1, M.a); if (v >= 1) { v = 1; g = 2; } }
        else if (g == 2) { v -= (1 - M.su) * dt / std::max(0.1, M.dc); if (v <= M.su) { v = M.su; g = 3; } }
        else if (g == 3) v = M.su;
        else if (g == 4) { v *= std::exp(-3 * dt / std::max(0.1, M.rl)); if (v <= .001) { v = 0; g = 0; } }
        else v = 0;
        s.lv.store(v, std::memory_order_relaxed); s.stg.store(g, std::memory_order_relaxed);
    }
    // one quantum of a Sidechain: e = the source track's mean power in it. The level over the threshold (0..1), attack and release
    static void sideStep(const Src& M, SrcSt& s, double e, double dt) {
        double p = s.pw.load(std::memory_order_relaxed); p += (e - p) * (1 - std::exp(-dt / 8.0)); s.pw.store(p, std::memory_order_relaxed);
        const double th = std::min(-0.1, M.th), t = std::max(0.0, std::min(1.0, (10 * std::log10(p + 1e-12) - th) / -th));
        double v = s.lv.load(std::memory_order_relaxed); v += (t - v) * (1 - std::exp(-dt / std::max(0.1, t > v ? M.at : M.rl)));
        s.lv.store(v < 1e-6 ? 0 : v, std::memory_order_relaxed);
    }
    // one quantum of a Pressure: x = the pressure now, 0..1. The first 4 % are a resting finger; sh: 0 soft (a light press goes far), 1 even, 2 firm
    static void pressStep(const Src& M, SrcSt& s, double x, double dt) {
        const double t = std::pow(std::max(0.0, std::min(1.0, (x - .04) / .96)), M.sh == 0 ? .6 : M.sh == 2 ? 1.7 : 1.0);
        double v = s.lv.load(std::memory_order_relaxed); v += (t - v) * (1 - std::exp(-dt / std::max(0.1, M.rl / 3)));
        s.lv.store(v < 1e-6 ? 0 : v, std::memory_order_relaxed);
    }
    // after a step of one of these three: what it was is kept where a copy asks for it later
    static void stepped(Src& M, const SrcSt& s, double dt) { if (M.late) { M.late->put(s.lv.load(std::memory_order_relaxed)); M.tick = dt / 1000; } }
    static double stateVal(const Src& M, const SrcSt& s) { const double v = M.late && M.tick > 0 ? M.late->at(M.la * M.lk / M.tick) : s.lv.load(std::memory_order_relaxed); return (M.type == SIDE && M.inv ? -v : v) * M.amt; }
    // ---- the page's modulators, sample for sample the same formulas as its modVal (task MLF, task SLF) ----
    static double hsh(double k, double sd) { const double x = al::js::sin(k * 12.9898 + sd * 78.233) * 43758.5453; return (x - std::floor(x)) * 2 - 1; }
    static double smo(double c, double sd) { const double k = std::floor(c), ph = c - k, a = hsh(k - 1, sd), z = hsh(k, sd); return a + (z - a) * (.5 - .5 * al::js::cos(ph * M_PI)); }
    // a Vector Map's value after T seconds: the song's while it plays, the Free clock's while it stands (the field then runs freely)
    static double vecVal(const Src& M, double T) { return M.vt ? vmap::value(M.vp, M.vt->at(T, M.pt), M.at5) * M.amt : 0; }
    // an LFO, Random or Steps source. beat: the song's beat; fs: seconds on the Free clock; bpm: the tempo; trig: its restart on that clock (-1: none yet)
    static double passVal(const Src& M, uint32_t round) {
        const uint32_t n = (uint32_t)std::max(2, std::min(64, (int)std::lround(M.n))), k = round ? round - 1 : 0;
        return (double)(M.mode ? k % n : std::min(k, n - 1)) / (n - 1) * M.amt;
    }
    static double perNow(const Src& M, double partLen) { return M.rt == 3 && !M.hzr && !(M.per > 0) ? (partLen > 0 ? partLen : 4) : M.per; }   // the beats of a cycle: "once a part" is as long as the part
    // partA, partLen: where the part that plays starts and how long it is, in beats (0: no part)
    static double srcVal(Src& M, double trig, double beat, double fs, double bpm, double partA = 0, double partLen = 0) {
        if (M.rt == 3) beat -= partA;
        const double per = perNow(M, partLen), rate = per > 0 ? bpm / 60.0 / per : M.hz;
        double x;
        if (M.rt == 1) x = trig >= 0 ? std::max(0.0, fs - trig) * rate : 0.0;
        else if (M.rt == 2) x = fs * rate;
        else if (M.rt == 3 && M.hzr) x = beat * 60.0 / bpm * rate;
        else x = per > 0 ? beat / per : fs * rate;
        return srcAt(M, x);
    }
    static double srcAt(Src& M, double x) {   // the same after x of its cycles
        x = x * M.fast - M.la * M.lk;
        double v;
        if (!M.sp.on()) { v = wave(M, x); if (M.type == STEPS ? M.bi : false) v = v * 2 - 1; if (M.type != STEPS && M.uni) v = v * .5 + .5; }
        else {   // the tools work on -1..1
            const bool st = M.type == STEPS;
            v = M.shp.at([&](double t) { const double w = wave(M, t); return st ? w * 2 - 1 : w; }, x, M.sp, M.ph + M.sa * 7.31 + M.n * 131 + M.gl * 17.9);
            if (st ? !M.bi : M.uni) v = v * .5 + .5;
        }
        return v * M.amt;
    }
    static double wave(const Src& M, double x) {   // the wave itself: Steps 0..1, the others -1..1
        if (M.type == STEPS) {
            const int n = std::max(2, std::min(16, (int)std::lround(M.n))); const double k = std::floor(x), fr = x - k;
            const long long kk = (long long)k; const int i = (int)(((kk % n) + n) % n);
            const double a = M.st[i], nx = M.st[(i + 1) % n];
            return (fr < 1 - M.gl || M.gl == 0) ? a : a + (nx - a) * ((fr - (1 - M.gl)) / M.gl);
        }
        const double c = x + M.ph, k = std::floor(c), ph = c - k, sd = M.sd;
        if (M.type != LFO) return M.mode == 0 ? hsh(k, sd) : M.mode == 1 ? smo(c, sd) : std::max(-1.0, std::min(1.0, .65 * smo(c, sd) + .45 * smo(c * 2.71 + 17.3, sd + 7)));
        switch (M.sh) {
            case 0: return al::js::sin(ph * 6.2832);
            case 1: return 1 - 4 * std::fabs(ph - .5);
            case 2: return ph * 2 - 1;
            case 3: return 1 - ph * 2;
            case 4: return ph < .5 ? 1 : -1;
            case 5: return hsh(k, sd);
            case 6: return smo(c, sd);
            default: return shop::shape(M.sh - 7, ph, (long long)k, M.sa, (unsigned)M.sd);
        }
    }
    // a source from the editor's JSON: q names it ("t", "x"), p holds its numbers (the same object in an 'auto' lane's "mods" entry
    // and in a flat 'pgraph' source). false: not a usable source
    static bool readSrc(const JValue& q, const JValue& p, Src& M) {
        const JValue& T = q["t"];
        if (T.t == JValue::String) M.type = T.s == "lfo" ? LFO : T.s == "rnd" ? RND : T.s == "steps" ? STEPS : T.s == "x" ? EXT : T.s == "env" ? ENV : T.s == "side" ? SIDE : T.s == "vmap" ? VMAP : T.s == "sigil" ? SIGIL : T.s == "tide" ? TIDE : T.s == "weather" ? WEATHER : T.s == "web" ? WEB : T.s == "pass" ? PASS : T.s == "morph" ? MORPH : T.s == "press" ? PRESS : -1;
        else M.type = (int)T.num(0);
        M.x = (int)q["x"].num(-1);
        return readNums(p, M);
    }
    static bool readNums(const JValue& q, Src& M) {
        M.sh = (int)q["sh"].num(0); M.mode = (int)q["mode"].num(1); M.rt = (int)q["rt"].num(0);
        M.n = (int)q["n"].num(16); M.sd = (int)q["sd"].num(0); M.per = q["per"].num(0); M.hz = q["hz"].num(1); M.hzr = !(M.per > 0) && q["hz"].t == JValue::Number; M.ph = q["ph"].num(0);
        M.amt = q["amt"].num(1); M.gl = q["gl"].num(0); M.uni = q["uni"].num(0) != 0; M.bi = q["bi"].num(0) != 0;
        const JValue& st = q["st"]; if (st.t == JValue::Array) for (size_t i = 0; i < st.a.size() && i < 16; i++) M.st[i] = st.a[i].num(0);
        M.a = q["a"].num(10); M.dc = q["dc"].num(200); M.su = std::max(0.0, std::min(1.0, q["su"].num(.6))); M.rl = q["rl"].num(M.type == SIDE ? 120 : 300);
        M.at = q["at"].num(5); M.th = q["th"].num(-40); M.inv = q["inv"].num(1) != 0;
        M.sh = std::max(0, std::min(6 + (int)shop::SHAPES, M.sh)); M.loop = std::max(0, std::min(2, (int)q["loop"].num(0)));
        for (int i = 0; i < 2; i++) M.sp.f[i] = std::max(0, std::min(shop::TOOLS - 1, (int)q[i ? "f2" : "f1"].num(0)));
        M.sp.round = M.type == LFO ? 1 : 4; M.sp.seed = (unsigned)M.sd + 11;
        M.up = q["up"].num(0) != 0; const double fast = q["fast"].num(1), lk = q["lk"].num(1);
        M.fast = std::isfinite(fast) ? std::max(1 / 16.0, std::min(16.0, fast)) : 1; M.lk = std::isfinite(lk) ? lk : 1;
        if ((M.type == ENV || M.type == SIDE || M.type == PRESS) && q.get("la")) M.late = std::make_shared<Src::Late>();
        bool ok = M.type >= LFO && M.type < TYPES && std::isfinite(M.a) && std::isfinite(M.dc) && std::isfinite(M.su) && std::isfinite(M.rl) && std::isfinite(M.at) && std::isfinite(M.th) && std::isfinite(M.per) && std::isfinite(M.hz) && std::isfinite(M.ph) && std::isfinite(M.amt) && std::isfinite(M.gl) && M.per >= 0;
        for (double x : M.st) ok = ok && std::isfinite(x);
        if (M.type == EXT && (M.x < 0 || M.x >= 4096)) ok = false;
        if (ok && M.type == VMAP) {   // "vp": the field's numbers in the order of vmap::Par::put, "len": the song's seconds
            const JValue& a = q["vp"]; double v[vmap::Par::COUNT] = {};
            if (a.t != JValue::Array || a.a.size() != (size_t)vmap::Par::COUNT) return false;
            for (size_t i = 0; i < a.a.size(); i++) v[i] = a.a[i].num(NAN);
            if (!M.vp.take(v)) return false;
            M.pt = (int)q["pt"].num(0); M.at5 = std::max(0, std::min(4, (int)q["vat"].num(0)));
            const double len = q["len"].num(300);
            M.vt = vmap::get(M.vp, std::isfinite(len) ? len : 300);
        }
        if (ok && M.type == SIGIL) {   // "a", "b": one of ours by its number, or an own drawing's points [x, y, ...]; no "b": one shape
            auto path = [](const JValue& v) -> std::shared_ptr<const sigil::Path> {
                if (v.t == JValue::Number) return sigil::shape((int)v.n);
                if (v.t != JValue::Array) return nullptr;
                std::vector<double> xy; for (auto& n : v.a) xy.push_back(std::isfinite(n.num(0)) ? n.num(0) : 0);
                return sigil::shape(xy);
            };
            M.pa = path(q["a"]); M.pb = path(q["b"]); if (!M.pa) M.pa = sigil::shape(sigil::CIRCLE);
            M.dir = std::max(0, std::min(2, (int)q["dir"].num(0))); M.val = std::max(0, std::min(sigil::VALUES - 1, (int)q["val"].num(0)));
            const double mul = q["mul"].num(1); M.mul = std::isfinite(mul) ? std::max(1 / 64.0, std::min(64.0, mul)) : 1;
        }
        if (ok && M.type == TIDE) {
            M.dir = q["dir"].num(0) != 0; M.val = std::max(0, std::min(tidemod::VALUES - 1, (int)q["val"].num(0))); M.hits = q["hits"].num(0) != 0;
            M.span = q["span"].num(0); M.scale = (int)q["scale"].num(0); ok = std::isfinite(M.span);
        }
        if (ok && M.type == WEATHER) {
            M.sd = std::max(1, std::min(weather::SKIES, M.sd)); M.wt = weather::sky(M.sd, 0);
            M.val = std::max(0, std::min(weather::VALUES - 1, (int)q["val"].num(0)));
            const double g = q["dg"].num(.25); M.dg = std::isfinite(g) ? std::max(1 / 16.0, std::min(16.0, g)) : .25; M.loose = q["lo"].num(0) != 0;
        }
        if (ok && M.type == WEB) {
            M.net = web::net((int)q["net"].num(0), (int)q["n"].num(8));
            M.val = std::max(0, std::min(web::VALUES - 1, (int)q["val"].num(0))); M.kn = std::max(0, std::min(web::MOST - 1, (int)q["kn"].num(0)));
            const double g = q["pg"].num(0); M.pg = std::isfinite(g) && g > 0 ? std::max(1 / 16.0, std::min(256.0, g)) : 0; M.pk = std::max(-1, std::min(web::MOST - 1, (int)q["pk"].num(-1)));
        }
        if (ok && M.type == MORPH) {
            const JValue &pt = q["pt"], &mv = q["mv"]; M.val = q["val"].num(0) != 0; M.mo = q["mo"].num(0); ok = pt.t == JValue::Array && pt.a.size() >= 2 && std::isfinite(M.mo);
            M.pad.n = ok ? std::min(morph::MOST, (int)pt.a.size() / 2) : 0;
            for (int i = 0; i < M.pad.n; i++) {
                M.pad.x[i] = pt.a[(size_t)i * 2].num(0); M.pad.y[i] = pt.a[(size_t)i * 2 + 1].num(0); M.mv[i] = mv.t == JValue::Array && (size_t)i < mv.a.size() ? mv.a[(size_t)i].num(0) : 0;
                ok = ok && std::isfinite(M.pad.x[i]) && std::isfinite(M.pad.y[i]) && std::isfinite(M.mv[i]);
            }
        }
        if (ok) for (int d = D_OD; d < D_COUNT; d++) if (const JValue* v = q.get(dialNames()[d])) { if (!std::isfinite(v->num(0))) return false; dial(M, d) = v->num(0); }
        return ok;
    }

    // ---- a source's own dials, moved ----
    static const char* const* dialNames() { static const char* const n[D_COUNT] = {"hz", "per", "ph", "amt", "gl", "n", "a", "dc", "su", "rl", "at", "th", "od", "oc", "ah", "tu", "pu", "ang", "size", "str", "ro", "re", "mo", "sk",
        "sto", "rn", "gu", "dl", "px", "py", "sw", "ho", "wi", "pl", "gk", "gx", "gy", "wa", "wr", "wd", "wb", "wl", "wq", "ws", "wp", "wv", "wc", "sa", "v1", "v2", "la"}; return n; }
    static double& dial(Src& M, int d) {
        switch (d) {
            case D_HZ: return M.hz; case D_PER: return M.per; case D_PH: return M.ph; case D_GL: return M.gl; case D_N: return M.n;
            case D_A: return M.a; case D_DC: return M.dc; case D_SU: return M.su; case D_RL: return M.rl; case D_AT: return M.at; case D_TH: return M.th;
            case D_OD: return M.od; case D_OC: return M.oc; case D_AH: return M.ah; case D_TU: return M.tu; case D_PU: return M.pu;
            case D_ANG: return M.look.ang; case D_SIZE: return M.look.size; case D_STR: return M.look.str; case D_RO: return M.look.ro;
            case D_RE: return M.look.re; case D_MO: return M.look.mo; case D_SK: return M.look.sk;
            case D_WA: return M.sea.w.waves; case D_WR: return M.sea.w.ripple; case D_WD: return M.sea.w.deep; case D_WB: return M.sea.w.reflect; case D_WL: return M.sea.level;
            case D_WQ: return M.sea.steps; case D_WS: return M.sea.stones; case D_WP: return M.sea.where; case D_WV: return M.sea.speed; case D_WC: return M.sea.calm;
            case D_SA: return M.sa; case D_V1: return M.sp.a[0]; case D_V2: return M.sp.a[1]; case D_LA: return M.la;
            case D_STO: return M.wx.storm; case D_RN: return M.wx.rain; case D_GU: return M.wx.gust; case D_DL: return M.dl; case D_PX: return M.wx.px; case D_PY: return M.wx.py;
            case D_SW: return M.wb.swings; case D_HO: return M.wb.hold; case D_WI: return M.wb.wind; case D_PL: return M.wb.pluck;
            case D_GK: return M.gk; case D_GX: return M.gx; case D_GY: return M.gy; default: return M.amt;
        }
    }
    // Adds a source read from q, with the sources of its own dials before it: "pm": [{"k":<dial>,"b":0..1,"pts":[beat,value,curve, ...],
    // "lo","hi","log" | "list":[...],"mods":[...]}]; a Sigil's "src": the track whose sound pushes the dot ("" its own).
    // place: puts a source on its track (which notes, which sound); false: not possible. bpm: for speeds in Hz. Returns its number, -1: not usable
    template <class Place> int addSource(const JValue& q, Place&& place, double bpm, int depth = 0) {
        Src M;
        if (depth > 4 || !readSrc(q, q, M) || M.type == EXT || !place(q, M)) return -1;
        const JValue& P = q["pm"]; std::string text;   // text: all that its way ahead depends on
        if (P.t == JValue::Array) for (auto& e : P.a) {
            Moved D; const std::string k = e["k"].str(); D.dial = -1;
            for (int d = 0; d < D_COUNT; d++) if (k == dialNames()[d]) D.dial = d;
            D.b = e["b"].num(0); D.lo = e["lo"].num(0); D.hi = e["hi"].num(1); D.log = e["log"].num(0) != 0 && D.lo > 0 && D.hi > 0;
            if (D.dial < 0 || !std::isfinite(D.b) || !std::isfinite(D.lo) || !std::isfinite(D.hi)) continue;
            for (auto& x : e["list"].a) if (std::isfinite(x.num(NAN))) D.list.push_back(x.n);
            const JValue& T = e["pts"]; bool sorted = T.a.size() % 3 == 0;
            for (size_t i = 0; sorted && i + 2 < T.a.size(); i += 3) {
                const double b = T.a[i].num(NAN), v = T.a[i + 1].num(NAN), c = T.a[i + 2].num(0);
                sorted = std::isfinite(b) && std::isfinite(v) && std::isfinite(c) && (D.L.b.empty() || b >= D.L.b.back());
                D.L.b.push_back(b); D.L.v.push_back(v); D.L.c.push_back(c);
            }
            if (!sorted) { D.L.b.clear(); D.L.v.clear(); D.L.c.clear(); }
            for (auto& m : e["mods"].a) { const double d = m["d"].num(0); const int s = std::isfinite(d) ? addSource(m, place, bpm, depth + 1) : -1; if (s >= 0) D.L.routes.push_back({s, d}); }
            if (D.dial == D_HZ || D.dial == D_PER || D.dial == D_TU) { M.runs = true; put(e, text); }
            M.moved.push_back(std::move(D));
        }
        if (M.type == SIGIL) {
            bool pushed = M.pu > 0; for (auto& D : M.moved) pushed = pushed || D.dial == D_PU;
            if (pushed) {   // it hears as a Sidechain does
                Src S; S.type = SIDE; S.inv = false; S.at = 5; S.rl = 160; S.th = -40;
                if (place(q, S)) { M.push = (int)src.size(); src.push_back(S); M.runs = true; }
            }
        }
        if (M.type == TIDE) {
            M.sea.w.ready();
            if (!M.hits && M.sea.stones <= 0 && M.stony()) place(q, M);   // (only something that moves Stones makes it hear the notes)
            if (M.hits && M.stony()) {
                Src S; S.type = SIDE; S.inv = false; S.at = 2; S.rl = 90; S.th = -48;
                if (place(q, S)) { M.push = (int)src.size(); src.push_back(S); }
            }
        }
        if (M.type == WEB) {   // its outputs on one thread share one net
            if (q["by"].str() == "s") { Src S; S.type = SIDE; S.inv = false; S.at = 1; S.rl = 90; S.th = -40; if (place(q, S)) { M.push = (int)src.size(); src.push_back(S); } }
            M.web = q["m"].str() + ":" + std::to_string(M.owner());
            for (auto& s : src) if (s.run && s.web == M.web) { M.run = s.run; break; }
            if (!M.run) { M.run = std::make_shared<web::Run>(); M.run->desk = web::desk(q["m"].str()); }
        }
        if ((M.type >= EXT && M.type <= VMAP) || M.type == WEB || M.type == PASS || M.type == MORPH || M.type == PRESS) M.runs = false;   // (they have no speed of their own)
        M.pure = M.type == VMAP || M.type == MORPH || (M.type == SIGIL ? M.rt == 0 && M.push < 0 : M.type == WEB ? M.rt == 0 && M.push < 0 && M.per > 0 : (M.type <= STEPS || M.type == WEATHER || (M.type == TIDE && !M.stony())) && M.rt == 0 && M.per > 0);
        for (auto& D : M.moved) for (auto& r : D.L.routes) M.pure = M.pure && src[(size_t)r.src].pure;
        if (M.runs && M.rt == 0 && (M.per > 0 || M.type == SIGIL)) {
            for (double v : {M.per, M.hz, M.tu, bpm, q["lb"].num(1024)}) text += std::to_string(v) + ",";
            M.way = wayOf(text, M, bpm, q["lb"].num(1024));
        }
        if (M.type == WEATHER) {   // as much sky as the song needs
            const double b = q["lb"].num(1024), k = M.way ? M.way->at(std::isfinite(b) ? b : 1024, 0) : b * (M.per > 0 ? 1 / M.per : M.hz * 60 / bpm);
            M.wt = weather::sky(M.sd, std::isfinite(k) ? k + 16 : 0);
        }
        src.push_back(std::move(M));
        return (int)src.size() - 1;
    }
    // the names under which the state of source i, and of those that move its dials, goes on in the next graph
    void nameSource(int i, const std::string& id) {
        src[(size_t)i].id = id; int k = 0;
        for (auto& D : src[(size_t)i].moved) for (auto& r : D.L.routes) nameSource(r.src, id + "." + dialNames()[D.dial] + std::to_string(k++));
        if (src[(size_t)i].push >= 0) src[(size_t)src[(size_t)i].push].id = id + ".push";
    }
    struct Now { double beat = 0, fs = 0, bpm = 120; bool playing = true; double partA = 0, partLen = 0; uint32_t round = 0; };   // partA, partLen, round: the part that plays (partLen 0: none)
    // its moved dials take their places. ahead: only what is known ahead moves them
    void turnDials(Src& M, const Now& t, bool ahead) {
        for (Moved& D : M.moved) {
            double v = D.L.b.empty() ? D.b : laneAt(D.L, t.beat, 0);
            for (const Route& r : D.L.routes) if (!ahead || src[(size_t)r.src].pure) v += valueOf(r.src, t) * r.d;
            dial(M, D.dial) = D.real(v);
        }
    }
    static void speed(const Src& M, double bpm, double* r, double partLen = 0) {   // laps and turns of the shape in a beat
        const double per = perNow(M, partLen);
        r[0] = per > 0 ? 1 / per : M.hz * 60 / bpm; r[1] = per > 0 ? M.tu / 16 : M.tu / 8 * 60 / bpm;
    }
    // how far a source has come: x[0] its cycles, x[1] the turns of a Sigil's shape
    void wayNow(int i, const Now& t, double* x) {
        Src& M = src[(size_t)i]; SrcSt& st = ss[(size_t)i];
        auto L = [](std::atomic<double>& a) { return a.load(std::memory_order_relaxed); };
        const double k = t.bpm / 60, trig = L(st.trig), b = M.per > 0 || t.playing ? t.beat : t.fs * k;
        double r[2]; speed(M, t.bpm, r, t.partLen);
        const double mark = M.rt == 3 ? t.partA * 4096 + t.round : trig;   // it starts again when this changes
        const double since = M.rt == 3 ? t.beat - t.partA : M.rt == 1 ? (trig >= 0 ? std::max(0.0, t.fs - trig) * k : 0) : M.rt == 2 || (M.type != SIGIL && M.per <= 0) ? t.fs * k : b;
        if (!M.runs) { x[0] = since * r[0]; x[1] = since * r[1]; return; }
        const double lf = L(st.lf), dt = lf < 0 ? 0 : std::max(0.0, std::min(.25, t.fs - lf));
        double lx = L(st.lx), ly = L(st.ly), db = dt * k;
        if (M.push >= 0 && M.type == SIGIL) r[0] += M.pu * 4 / k * L(ss[(size_t)M.push].lv);   // a loud sound: up to four laps a second more
        if (M.way) {
            if (lf < 0 || t.fs < lf) lx = ly = 0;   // Play again
            if (!M.pure && !(M.per > 0 && !t.playing)) {
                double a[2]; turnDials(M, t, true); speed(M, t.bpm, a, t.partLen); turnDials(M, t, false);
                lx += (r[0] - a[0]) * db; ly += (r[1] - a[1]) * db;
            }
            x[0] = M.way->at(b, 0) + lx; x[1] = M.way->at(b, 1) + ly;
        } else {
            if (lf < 0 || t.fs < lf || mark != L(st.lt)) { lx = since * r[0]; ly = since * r[1]; }
            else if (M.rt != 1 || trig >= 0) { lx += r[0] * db; ly += r[1] * db; }
            st.lt.store(mark, std::memory_order_relaxed);
            x[0] = lx; x[1] = ly;
        }
        st.lx.store(lx, std::memory_order_relaxed); st.ly.store(ly, std::memory_order_relaxed); st.lf.store(t.fs, std::memory_order_relaxed);
    }
    // a source's value now, its own dials moved first. The thread that owns it, once a quantum (EXT: its smoothed number is the route's)
    double valueOf(int i, const Now& t) {
        Src& M = src[(size_t)i];
        if (!M.moved.empty()) turnDials(M, t, false);
        double v;
        if (M.type == VMAP) v = vecVal(M, t.playing ? t.beat * 60.0 / t.bpm : t.fs);
        else if (M.type == SIGIL) {
            double x[2]; wayNow(i, t, x);
            const double laps = x[0] * M.mul + M.ph + M.ah;
            const sigil::Pos p = sigil::place(*M.pa, M.pb.get(), M.look, laps, x[1], M.dir);
            v = sigil::value(p, M.val) * M.amt;
            if (M.watch) { const double w[] = {laps, x[1], M.look.ang, M.look.size, M.look.str, M.look.ro, M.look.re, M.look.mo, M.look.sk, r0(M, t), v}; M.watch->put(w, 11); }
        }
        else if (M.type == TIDE) {
            double x[2]; wayNow(i, t, x);
            if (!M.moved.empty()) M.sea.w.ready();
            const double at = (M.dir ? -x[0] : x[0]) + M.ph;
            v = tidemod::value(M.sea, M.ah, at, M.stony() ? rings(i, t) : 0, M.val) * M.amt;
            if (M.watch) {
                double w[ModWatch::N] = {at, M.sea.w.waves, M.sea.w.ripple, M.sea.w.deep, M.sea.w.reflect, M.sea.level, M.ah, v}; const SrcSt& st = ss[(size_t)i];
                for (int s = 0; s < water::Stones::kN; s++) { w[8 + 3 * s] = st.wu[s].load(std::memory_order_relaxed); w[9 + 3 * s] = st.wg[s].load(std::memory_order_relaxed); w[10 + 3 * s] = st.wa[s].load(std::memory_order_relaxed); }
                M.watch->put(w, ModWatch::N);
            }
            return tidemod::inKey(v * M.od + M.oc, M.span, M.scale);
        }
        else if (M.type == WEATHER) v = weatherNow(i, t) * M.amt;
        else if (M.type == WEB) v = webNow(i, t) * M.amt;
        else if (M.type == MORPH) {
            if (M.val) return morph::closest(M.pad, M.wx.px, M.wx.py);
            double w[morph::MOST]; morph::weights(M.pad, M.wx.px, M.wx.py, w);
            v = 0; for (int k = 0; k < M.pad.n; k++) v += w[k] * M.mv[k];
            v = (v - M.mo) * M.amt;
        }
        else if (M.type == PASS) v = passVal(M, t.round);
        else if (M.type >= ENV) v = stateVal(M, ss[(size_t)i]);
        else if (M.runs) { double x[2]; wayNow(i, t, x); v = srcAt(M, x[0]); }
        else v = srcVal(M, ss[(size_t)i].trig.load(std::memory_order_relaxed), t.beat, t.fs, t.bpm, t.partA, t.partLen);
        return (M.up ? -v : v) * M.od + M.oc;
    }

    double weatherNow(int i, const Now& t) {
        Src& M = src[(size_t)i]; double x[2]; wayNow(i, t, x);
        const double at = x[0] + M.ph + M.ah; double v;
        double r[2]; speed(M, t.bpm, r, t.partLen); const double k = t.bpm / 60;
        if (M.val == weather::DROPS) {   
            const double trig = ss[(size_t)i].trig.load(std::memory_order_relaxed), b = M.rt == 1 ? (trig >= 0 ? std::max(0.0, t.fs - trig) * k : 0) : M.rt == 2 || !t.playing ? t.fs * k : t.beat;
            v = weather::drops(*M.wt, M.wx, M.sd, b, 1 / k, M.dg, M.dl, M.loose, [&](double on) { return at + (M.way ? M.way->at(on, 0) - M.way->at(b, 0) : (on - b) * r[0]); });
        } else v = weather::value(M.wt->at(at), M.wx, at, M.sd, M.val);
        if (M.watch) { const double w[] = {at - M.ah, M.wx.storm, M.wx.rain, M.wx.gust, M.wx.px, M.wx.py, r[0] * k, v}; M.watch->put(w, 8); }
        return v;
    }
    double webNow(int i, const Now& t) {
        Src& M = src[(size_t)i]; web::Run& R = *M.run; R.use(M.net); const web::Net& N = *R.net;
        const double k = M.per > 0 ? t.bpm / 60 : 1, b = M.per > 0 ? t.beat : t.fs;   // its time: beats, or seconds
        auto look = [&](Src& S, web::Look& L, web::Hand& H) { L = S.wb; L.per = S.per > 0 ? S.per : 1 / std::max(.01, S.hz); H.knot = (int)std::lround(S.gk) - 1; H.x = S.gx; H.y = S.gy; };
        const int kn = std::min(M.kn, N.n - 1); web::Look L; web::Hand H; look(M, L, H);
        const bool plays = t.playing || M.per <= 0; const bool alone = M.pg <= 0 && L.wind <= 0 && H.knot < 0 && M.moved.empty();
        web::Place p;
        if (!plays && R.on) R.rest();
        if (plays && (!alone || R.on)) {
            R.on = !alone || !still(R.song);
            p = R.song.read(N, [&](double c, web::Look& l, web::Hand& h) {
                if (M.moved.empty()) { l = L; h = H; return; }
                Now n = t; n.beat = t.beat + (c - b) * (M.per > 0 ? 1 : t.bpm / 60); n.fs = t.fs + (c - b) / k; turnDials(M, n, false); look(M, l, h);
            }, M.pg, M.pk, b, kn);
            if (!M.moved.empty()) turnDials(M, t, false);
        }
        // what comes from outside, once a quantum for all its outputs
        const double dt = R.fs < 0 || t.fs < R.fs ? 0 : std::min(.25, t.fs - R.fs);
        if (dt > 0 || R.fs < 0 || t.fs < R.fs) {
            const long long now = web::Desk::clock(); web::Hand h = R.desk->held(now);
            if (h.knot >= 0 && h.knot < N.n) { const web::Place s = R.on ? R.song.inside(N, b, h.knot) : web::Place(); h.x -= s.x; h.y -= s.y; }
            R.out.go(N, L, dt * k, h);
            if (M.rt == 1) { const double g = ss[(size_t)i].trig.load(std::memory_order_relaxed); if (g >= 0 && g != R.trig) R.throwOne(L, M.pk, 1); R.trig = g; }
            if (M.push >= 0) {   // a hit: clearly louder than just before
                const double e = ss[(size_t)M.push].lv.load(std::memory_order_relaxed); R.wait -= dt;
                if (e > .12 && e > R.slow * 1.35 + .06 && R.wait <= 0) { R.throwOne(L, M.pk, std::min(1.0, .35 + e)); R.wait = .09; }
                R.slow += (e - R.slow) * (1 - std::exp(-dt / (e > R.slow ? .03 : .12)));
            }
            R.fs = t.fs;
            if (now - R.told >= 12) {
                R.told = now; R.desk->n.store(N.n, std::memory_order_relaxed);
                for (int q = 0; q < N.n; q++) { const web::Place o = web::place(N, R.out.q, q), s = R.on ? R.song.inside(N, b, q) : web::Place(); R.desk->x[q].store((float)(o.x + s.x), std::memory_order_relaxed); R.desk->y[q].store((float)(o.y + s.y), std::memory_order_relaxed); }
                R.desk->shown.store(now, std::memory_order_release);
            }
        }
        const web::Place o = web::place(N, R.out.q, kn);
        return web::value(p.x + o.x, p.y + o.y, M.val);
    }

private:
    // a Tide's stones, one quantum on; a new one for a note, or for a hit in the sound. Returns their water at the float
    double rings(int i, const Now& t) {
        const Src& M = src[(size_t)i]; SrcSt& st = ss[(size_t)i]; const auto o = std::memory_order_relaxed;
        water::Stones S; for (int k = 0; k < water::Stones::kN; k++) S.s[k] = {st.wu[k].load(o), st.wg[k].load(o), st.wa[k].load(o)};
        const double was = st.wf.load(o), dt = was < 0 ? 0 : std::max(0.0, std::min(.25, t.fs - was));
        if (t.fs < was) S.clear();   // Play again
        S.run(dt, M.sea.speed, M.sea.calm);
        double amp = 0;
        if (M.push >= 0) {   // a hit: the level goes well over what it was a moment ago
            const double l = ss[(size_t)M.push].lv.load(o); double slow = st.wl.load(o);
            if (dt > 0) { if (l > slow + .12) { amp = 2 * M.sea.stones * std::min(1.0, .4 + (l - slow)); slow = l + .1; } else slow += (l - slow) * (1 - std::exp(-dt / .06)); }
            st.wl.store(slow, o);
        } else {
            const double n = st.trig.load(o), seen = st.wt.load(o);
            if (n >= 0 && n != seen && t.fs - n < .25) amp = 2 * M.sea.stones;
            st.wt.store(n, o);
        }
        if (amp > 0) S.fall(M.sea.where, amp);
        for (int k = 0; k < water::Stones::kN; k++) { st.wu[k].store(S.s[k].u, o); st.wg[k].store(S.s[k].gone, o); st.wa[k].store(S.s[k].amp, o); }
        st.wf.store(t.fs, o);
        return S.any() ? S.at(M.ah, M.sea.w.reflect) : 0;
    }
    static bool still(const web::Cells& c) { double e = 0; for (int m = 0; m < web::MOST; m++) e += std::fabs(c.z.px[m]) + std::fabs(c.z.py[m]) + (std::fabs(c.z.vx[m]) + std::fabs(c.z.vy[m])) * .02; return e < 1e-5; }
    static double r0(const Src& M, const Now& t) { double r[2]; speed(M, t.bpm, r, t.partLen); return r[0] * M.mul * t.bpm / 60; }   // laps a second
    static void put(const JValue& v, std::string& o) {   // any value as text, for wayOf
        if (v.t == JValue::Number) o += std::to_string(v.n); else if (v.t == JValue::String) o += v.s;
        for (auto& x : v.a) { put(x, o); o += ','; }
        for (auto& [k, x] : v.o) { o += k; o += ':'; put(x, o); o += ';'; }
    }
    std::shared_ptr<const Way> wayOf(const std::string& text, const Src& like, double bpm, double beats) {
        static std::mutex m; static std::vector<std::pair<std::string, std::shared_ptr<const Way>>> kept;
        { std::lock_guard<std::mutex> l(m); for (auto& k : kept) if (k.first == text) return k.second; }
        auto w = std::make_shared<Way>(); Src M = like;
        beats = std::isfinite(beats) ? std::max(16.0, std::min(100000.0, beats)) : 1024;
        w->step = std::max(1 / 32.0, beats / 16384);
        const size_t n = (size_t)std::ceil(beats / w->step);
        double at[2] = {}, r[2]; Now t; t.bpm = bpm;
        std::unique_ptr<SrcSt[]> was = std::move(ss); ss.reset(new SrcSt[src.size() + 1]);   // (the sources before this one, at rest)
        for (int c = 0; c < 2; c++) w->x[c].reserve(n + 1);
        for (size_t k = 0;; k++) {
            for (int c = 0; c < 2; c++) w->x[c].push_back(at[c]);
            if (k == n) break;
            t.beat = ((double)k + .5) * w->step; t.fs = t.beat * 60 / bpm; turnDials(M, t, true); speed(M, bpm, r);
            for (int c = 0; c < 2; c++) { if (!k) w->r0[c] = r[c]; w->r1[c] = r[c]; at[c] += r[c] * w->step; }
        }
        ss = std::move(was);
        std::lock_guard<std::mutex> l(m); kept.push_back({text, w}); if (kept.size() > 24) kept.erase(kept.begin());
        return w;
    }
};

}  // namespace al
