// The engine's modulation graph (task VE7, 14 Dec 2026; design: docs/perf/value-engine-design.md, 1.2). The successor of the
// automation set (task NB 'auto', task SLF's modulators): everything that moves a parameter by itself lives here, beside the
// parameter table (param_table.h) that holds what the hand set.
//
//   targets  a parameter the graph gives its value: an automation lane, modulation routes, a macro's drive, or any mix of them
//   sources  LFO, Random, Steps (the page's modVal, the same numbers as task SLF) and external ones ('px': a number the editor
//            sends, smoothed over 20 ms; Vector Map and whatever is not ported yet)
//   routes   source -> target with a depth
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
#include <string>
#include <vector>
#include "json_value.h"
#include "jsmath.h"
#include "param_table.h"
#include "rand_range.h"
#include "vector_map.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace al {

struct ModGraph {
    // ---- a source ----
    // Envelope (ENV) and Sidechain (SIDE) run here too (22 Dec 2026, Fortuan Native): their value is a state that goes on quantum by
    // quantum (SrcSt::lv), followed by the thread that owns the source.
    // Vector Map (VMAP): one value of one particle, read from a track of the field worked out when the graph is built (vector_map.h).
    // Pass (PASS): how many times the part that plays in Live has come round: 0 the first time, 1 at the n-th; then it stays (mode 0) or
    // starts again (mode 1). Without Live the song's own parts count (Lane::sp), 0 where there are none (alengine 1.81).
    // (7 to 10 are given away: Sigil, Tide, Weather and Web)
    enum { LFO = 0, RND = 1, STEPS = 2, EXT = 3, ENV = 4, SIDE = 5, VMAP = 6, PASS = 11 };
    struct Src {
        int type = LFO, sh = 0, mode = 0, rt = 0, n = 16, sd = 0;   // rt: 0 Song (the beat), 1 Note (restarts at the track's newest note), 2 Free, 3 Part (restarts with the part that plays in Live; per 0: once a part)
        double per = 0, hz = 1, ph = 0, amt = 1, gl = 0; bool uni = false, bi = false, hzr = false;   // hzr: rt 3 at a rate in Hz, not once a part
        double st[16] = {};
        int node = -1;        // the track whose notes restart it (rt 1); the audio thread that owns that node keeps its state
        int x = -1;           // EXT: its number in 'px'
        double a = 10, dc = 200, su = .6, rl = 300;   // ENV: attack, decay (ms), sustain 0..1, release (ms)
        double at = 5, th = -40; bool inv = true;      // SIDE: attack (ms; release = rl), threshold dB, inv: loud = down (ducking)
        int key = -1;         // SIDE: the track it listens to
        vmap::Par vp; std::shared_ptr<const vmap::Track> vt; int pt = 0, at5 = 0;   // VMAP: the field, its track, the particle, which of its values
        int own = -3;         // the node whose thread keeps its state (an 'auto' lane's source belongs to the lane's target); -3: node
        int owner() const { return own != -3 ? own : node; }
        std::string id;       // the editor's name for it: its state goes on into the next graph under the same id
    };
    // a source's state. trig, fLast and ons: written by the audio thread that owns the source's node. x: the command thread ('px').
    struct SrcSt { std::atomic<double> trig{-1}, fLast{-1}; std::atomic<uint32_t> ons{0xFFFFFFFFu}; std::atomic<float> x{0};
        // ENV, SIDE: the value now; ENV: stage (0 off, 1 attack, 2 decay, 3 sustain, 4 release), the frame its last note ends, the frame after the last quantum; SIDE: the smoothed power
        std::atomic<double> lv{0}, pw{0}; std::atomic<int> stg{0}; std::atomic<long long> gate{-1}, next{-1}; };
    struct Route { int src = -1; double d = 0; };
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
        std::vector<Route> routes; int r0 = 0;                    // its modulation; r0: its first place in the graph's route state
        // owner only (the audio thread that owns the node)
        double last = NAN; uint64_t parSeen = 0; uint32_t curSeen = 0; bool wasHeld = false;
    };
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
        if (restart) g = 1; else if (!held && g >= 1 && g <= 3) g = 4;
        if (g == 1) { v += dt / std::max(0.1, M.a); if (v >= 1) { v = 1; g = 2; } }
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
    static double stateVal(const Src& M, const SrcSt& s) { const double v = s.lv.load(std::memory_order_relaxed); return (M.type == SIDE && M.inv ? -v : v) * M.amt; }
    // ---- the page's modulators, sample for sample the same formulas as its modVal (task MLF, task SLF) ----
    static double hsh(double k, double sd) { const double x = al::js::sin(k * 12.9898 + sd * 78.233) * 43758.5453; return (x - std::floor(x)) * 2 - 1; }
    static double smo(double c, double sd) { const double k = std::floor(c), ph = c - k, a = hsh(k - 1, sd), z = hsh(k, sd); return a + (z - a) * (.5 - .5 * al::js::cos(ph * M_PI)); }
    // a Vector Map's value after T seconds: the song's while it plays, the Free clock's while it stands (the field then runs freely)
    static double vecVal(const Src& M, double T) { return M.vt ? vmap::value(M.vp, M.vt->at(T, M.pt), M.at5) * M.amt : 0; }
    // an LFO, Random or Steps source. beat: the song's beat; fs: seconds on the Free clock; bpm: the tempo; trig: its restart on that clock (-1: none yet)
    static double passVal(const Src& M, uint32_t round) {
        const uint32_t n = (uint32_t)std::max(2, std::min(64, M.n)), k = round ? round - 1 : 0;
        return (double)(M.mode ? k % n : std::min(k, n - 1)) / (n - 1) * M.amt;
    }
    // partA, partLen: where the part that plays starts and how long it is, in beats (0: no part)
    static double srcVal(const Src& M, double trig, double beat, double fs, double bpm, double partA = 0, double partLen = 0) {
        if (M.rt == 3) beat -= partA;
        const double per = M.rt == 3 && !M.hzr && !(M.per > 0) ? (partLen > 0 ? partLen : 4) : M.per, rate = per > 0 ? bpm / 60.0 / per : M.hz;
        double x;
        if (M.rt == 1) x = trig >= 0 ? std::max(0.0, fs - trig) * rate : 0.0;
        else if (M.rt == 2) x = fs * rate;
        else if (M.rt == 3 && M.hzr) x = beat * 60.0 / bpm * rate;
        else x = per > 0 ? beat / per : fs * rate;
        double v;
        if (M.type == STEPS) {
            const int n = std::max(2, std::min(16, M.n)); const double k = std::floor(x), fr = x - k;
            const long long kk = (long long)k; const int i = (int)(((kk % n) + n) % n);
            const double a = M.st[i], nx = M.st[(i + 1) % n];
            v = (fr < 1 - M.gl || M.gl == 0) ? a : a + (nx - a) * ((fr - (1 - M.gl)) / M.gl);
            if (M.bi) v = v * 2 - 1;
        } else {
            const double c = x + M.ph, k = std::floor(c), ph = c - k, sd = M.sd;
            if (M.type == LFO) switch (M.sh) {
                case 0: v = al::js::sin(ph * 6.2832); break;
                case 1: v = 1 - 4 * std::fabs(ph - .5); break;
                case 2: v = ph * 2 - 1; break;
                case 3: v = 1 - ph * 2; break;
                case 4: v = ph < .5 ? 1 : -1; break;
                case 5: v = hsh(k, sd); break;
                default: v = smo(c, sd);
            }
            else v = M.mode == 0 ? hsh(k, sd) : M.mode == 1 ? smo(c, sd) : std::max(-1.0, std::min(1.0, .65 * smo(c, sd) + .45 * smo(c * 2.71 + 17.3, sd + 7)));
            if (M.uni) v = v * .5 + .5;
        }
        return v * M.amt;
    }
    // a source from the editor's JSON: q names it ("t", "x"), p holds its numbers (the same object in an 'auto' lane's "mods" entry
    // and in a flat 'pgraph' source). false: not a usable source
    static bool readSrc(const JValue& q, const JValue& p, Src& M) {
        const JValue& T = q["t"];
        if (T.t == JValue::String) M.type = T.s == "lfo" ? LFO : T.s == "rnd" ? RND : T.s == "steps" ? STEPS : T.s == "x" ? EXT : T.s == "env" ? ENV : T.s == "side" ? SIDE : T.s == "vmap" ? VMAP : T.s == "pass" ? PASS : -1;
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
        bool ok = ((M.type >= LFO && M.type <= VMAP) || M.type == PASS) && std::isfinite(M.a) && std::isfinite(M.dc) && std::isfinite(M.su) && std::isfinite(M.rl) && std::isfinite(M.at) && std::isfinite(M.th) && std::isfinite(M.per) && std::isfinite(M.hz) && std::isfinite(M.ph) && std::isfinite(M.amt) && std::isfinite(M.gl) && M.per >= 0;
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
        return ok;
    }
};

}  // namespace al
