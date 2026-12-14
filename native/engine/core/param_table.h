// The engine's parameter table (task VE3, 14 Dec 2026; design: docs/perf/value-engine-design.md, 1.2).
//
// One entry per handle (h): a small integer the editor (today the page, later a native interface) gives a parameter for one
// structure generation (gen). The table is built on the command thread when the 'pmap' command arrives, sized there, and never
// grows afterwards. Values then travel by handle only ('pv'): the command thread writes a value into the entry's MAILBOX and
// the audio thread that owns the entry's node reads it at its next quantum. The last value wins: a knob needs only its newest
// value, the mailbox cannot overflow, and nothing on an audio thread takes a lock, allocates or reads text.
//
// Threads:
//   - ONE writer (the engine's command thread: commands run one at a time). post(), setHold().
//   - The audio thread that OWNS a node reads that node's entries: take(). With the two buffers (task NB H26) there are two audio
//     threads; each takes only the nodes it owns, and a node changes hands with the engine's own hand-over (the playback queue's
//     atomics order it), exactly as the node's own state does. The fields marked 'owner' below travel with the node.
//   - Any thread may read `out` (the value that sounded, for the value report of task VE8) and `hold`.
// Each node keeps a counter (nodeGen): a thread scans a node's entries only when that counter moved.
//
// This header knows nothing about the engine's graph: the engine gives take() a function that puts a value into the sound. So
// the same table is tested alone under two reader threads (native/tests/pv_stress.cpp, also with ThreadSanitizer).
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include "json_value.h"

namespace al {

struct ParamTable {
    enum Kind { VOL, PAN, FX, INST, MASTER, SEND, CTL, NONE = -1 };   // the engine's PK_* order (engine_main.cpp). CTL (task VE7): a control (a macro): a value of its own that drives other handles through the modulation graph, nothing in the sound by itself
    struct Ent {
        // ---- written when the table is built (command thread), read-only afterwards ----
        int node = -1;            // the graph's node; -2: the master
        int kind = NONE;          // NONE: the handle did not resolve (values for it are counted, never applied)
        int slot = -1;            // FX: the chain's slot; SEND: the place in the node's inputs
        bool ramp = false;        // FX: reach a new value in steps inside the quantum (devices with no smoothing of their own)
        std::string key;          // FX, INST: the knob's key
        std::vector<double> map;  // the knob's scale sampled evenly (raw at 0 .. raw at 1), empty: none
        JValue obj;               // FX: {key: number}, made here for the device's merge when its settings do not hold the key yet
        // ---- the mailbox: the command thread writes (ver odd while it writes), the owner audio thread reads ----
        std::atomic<uint32_t> ver{0};
        std::atomic<float> base{0};       // 0..1, as the editor draws it
        std::atomic<double> raw{0};       // the value in the knob's own unit
        std::atomic<uint8_t> hasRaw{0};   // 0: the value is the scale map at base
        std::atomic<uint8_t> hold{0};     // the hand has it (task VE7's value law reads it: lanes do not apply)
        std::atomic<uint8_t> tgt{0};      // task VE7: a target of the modulation graph (core/mod_graph.h). Its values are not put into the sound
                                          // when taken: the graph's value law reads `cur` as the base and puts base + modulation there
        // ---- written by the owner audio thread ----
        std::atomic<float> out{0};        // the value that sounded, 0..1 (task VE8 reports it): the base for a plain handle, base + modulation
                                          // (or the lane, or the macro's drive) for a graph target
        // owner only (no other thread reads them): the last version taken, and where the value goes in the device, found by the
        // owner at the first value and checked again whenever `epoch` differs from the engine's (the graph was touched)
        uint32_t seen = 0; uint64_t epoch = ~0ull; int idx = -1; double* ref = nullptr; double lo = 0, hi = 0;
        // owner only (task VE7): the last base taken from the mailbox and how many were taken (0: none yet; never 0 again after the first)
        float cur = 0; uint32_t curN = 0;
    };

    uint64_t gen = 0;             // the editor's generation: values with another one are stale
    const void* graph = nullptr;  // the graph the handles were resolved against
    int nodes = 0;                // the graph's node count; node slot `nodes` is the master
    int n = 0;
    std::unique_ptr<Ent[]> e;
    std::unique_ptr<std::atomic<uint32_t>[]> nodeGen;   // per node slot: counts values posted for it
    std::unique_ptr<uint32_t[]> nodeSeen;               // owner: the count it has taken
    std::vector<int> first, list, used;                 // a node slot's handles: list[first[s] .. first[s + 1]); used: slots with handles

    ParamTable(int handles, int graphNodes) : nodes(std::max(0, graphNodes)), n(std::max(0, handles)) {
        e.reset(new Ent[(size_t)n ? (size_t)n : 1]);
        nodeGen.reset(new std::atomic<uint32_t>[(size_t)nodes + 1]);
        nodeSeen.reset(new uint32_t[(size_t)nodes + 1]);
        for (int i = 0; i <= nodes; i++) { nodeGen[i].store(0); nodeSeen[i] = 0; }
    }
    int slotOf(const Ent& x) const { return x.node == -2 ? nodes : x.node; }
    // after every entry's node and kind are set: the per-node lists (command thread, before the table is published)
    void index() {
        first.assign((size_t)nodes + 2, 0); list.assign((size_t)n, 0); used.clear();
        for (int h = 0; h < n; h++) { const int s = ok(h) ? slotOf(e[h]) : -1; if (s >= 0 && s <= nodes) first[(size_t)s + 1]++; }
        for (int s = 0; s <= nodes; s++) { if (first[(size_t)s + 1]) used.push_back(s); first[(size_t)s + 1] += first[(size_t)s]; }
        std::vector<int> at(first.begin(), first.end() - 1);
        for (int h = 0; h < n; h++) { const int s = ok(h) ? slotOf(e[h]) : -1; if (s >= 0 && s <= nodes) list[(size_t)at[(size_t)s]++] = h; }
    }
    bool ok(int h) const { return h >= 0 && h < n && e[h].kind != NONE && (e[h].node == -2 || (e[h].node >= 0 && e[h].node < nodes)); }

    // ---- the command thread ----
    // a value for handle h; false: no such handle here
    bool post(int h, float base, double raw, bool hasRaw) {
        if (!ok(h)) return false;
        Ent& x = e[h];
        const uint32_t v = x.ver.load();
        x.ver.store(v + 1);   // odd: being written
        x.base.store(base); x.raw.store(raw); x.hasRaw.store(hasRaw ? 1 : 0);
        x.ver.store(v + 2);
        nodeGen[slotOf(x)].fetch_add(1);
        return true;
    }
    bool setHold(int h, bool on) { if (!ok(h)) return false; e[h].hold.store(on ? 1 : 0); return true; }

    // ---- the audio thread that owns node slot s ----
    // every new value of the slot's handles: apply(entry, the value in the knob's unit, base). Returns how many. Never waits: an
    // entry caught while the command thread writes it is taken at the next quantum.
    template <class F> int take(int s, F&& apply) {
        const uint32_t g = nodeGen[s].load();
        if (g == nodeSeen[s]) return 0;
        int cnt = 0; bool again = false;
        for (int i = first[(size_t)s]; i < first[(size_t)s + 1]; i++) {
            Ent& x = e[list[(size_t)i]];
            const uint32_t v = x.ver.load();
            if (v == x.seen) continue;
            if (v & 1u) { again = true; continue; }
            const float b = x.base.load(); const double r = x.raw.load(); const bool hr = x.hasRaw.load() != 0;
            if (x.ver.load() != v) { again = true; continue; }
            x.seen = v; x.cur = b; if (!++x.curN) x.curN = 1;
            apply(x, hr ? r : scale(x, (double)b), b);
            cnt++;
        }
        if (!again) nodeSeen[s] = g;
        return cnt;
    }
    // the knob's own scale at v (0..1): the engine's autoMapV, the same numbers
    static double scale(const Ent& x, double v) {
        v = std::max(0.0, std::min(1.0, v));
        const size_t m = x.map.size();
        if (m < 2) return m ? x.map[0] : v;
        const double p = v * (double)(m - 1); const size_t i = std::min(m - 2, (size_t)p);
        return x.map[i] + (x.map[i + 1] - x.map[i]) * (p - (double)i);
    }
};

}  // namespace al
