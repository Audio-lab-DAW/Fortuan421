// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// Live with parts (alengine 1.79, Ilja, 25 Dec 2026): the part that plays goes round, a waiting one takes over at a point of the bar,
// held tracks go on round their own part. The clock: mix/part_clock.h; a track's side of a seam: BusGraph::partNode, partSeam.
//   {"cmd":"parts","list":"{...}"}, the whole state each time (beats on the engine's line):
//     {"on":1,"id":N,"a":beat,"b":beat,                      the part that plays; N rises with every start and every waiting part
//      "next":{"id":M,"a":..,"b":..,"at":[beats],"now":1,    the waiting one: it takes over at the first of "at" (in the playing part,
//              "pass":K,"glide":beats,"stop":1},              rising) or at the part's end, "now": at once, "pass": at the end of the
//                                                             K-th round and not before (leave "at" out), "stop": then everything rests
//      "hold":[{"n":"<track>","a":..,"b":..}]}                tracks that go on round this part
//     {"on":0,"to":beat}                                      Live is off: the song plays on, from "to" when given
// The clock says when M has taken over (thal::partsNow): the app then sends M as the part that plays, with the next one behind it.
// The path that renders ahead steps the clock; each queued quantum carries it (TbSlot::pn), so the device's thread makes the same
// seam at the same frame. A change takes effect where that path renders (40 ms ahead of the sound). Nothing is loaded again.
// the text for the graph g into c (no thread hears of it yet); fpb: frames of a beat there
static bool partsParse(const std::string& text, std::string& err, PartCfg& c, const BusGraph* g, double fpb) {
    JValue o; if (!parseJson(text.empty() ? std::string("{}") : text, o, err) || o.t != JValue::Object) { if (err.empty()) err = "not an object"; return false; }
    c.on = o["on"].num(0) != 0 || o["on"].b; c.to = -1; c.holds = 0; c.next.id = 0; c.next.n = 0;
    const long long least = 4LL * (g ? g->quantum : 128);
    auto fr = [&](const JValue& v) { const double b = v.num(NAN); return std::isfinite(b) && b >= 0 && b < 1e7 ? std::llround(b * fpb) : -1LL; };
    auto part = [&](const JValue& q, long long& a, long long& b) { a = fr(q["a"]); b = fr(q["b"]); return a >= 0 && b - a >= least; };
    if (!c.on) c.to = fr(o["to"]);
    else {
        c.id = (uint32_t)std::max(0.0, o["id"].num(0));
        if (!c.id || !part(o, c.a, c.b)) { err = "a part needs id, a and b"; return false; }
        const JValue& x = o["next"];
        if (x.t == JValue::Object) {
            auto& n = c.next; n.id = (uint32_t)std::max(0.0, x["id"].num(0)); n.stop = x["stop"].num(0) != 0 || x["stop"].b; n.now = x["now"].num(0) != 0 || x["now"].b;
            n.pass = (int)std::max(0.0, std::min(1e6, x["pass"].num(0))); n.glide = std::max(0LL, fr(x["glide"]));
            if (!n.id || (!n.stop && !part(x, n.a, n.b))) { err = "the waiting part needs id, a and b"; return false; }
            const JValue& at = x["at"]; long long was = -1;
            if (at.t == JValue::Array) for (auto& v : at.a) { const long long f = fr(v); if (f <= was) continue; if (n.n >= PartCfg::PTS) break; n.at[n.n++] = was = f; }
        }
        const JValue& h = o["hold"];
        if (h.t == JValue::Array && g) for (auto& q : h.a) { PartCfg::Hold k; k.node = g->find(q["n"].str()); if (k.node < 0 || k.node >= Eng::TBN || !part(q, k.a, k.b) || c.holds >= PartCfg::HOLDS) continue; c.hold[c.holds++] = k; }
    }
    return true;
}
static bool partsSet(const std::string& text, std::string& err) {   // command thread, or a load with both audio threads off the graph
    static PartCfg c; if (!partsParse(text, err, c, E.graph, framesPerBeat())) return false;
    if (c.on && !E.lvOn) E.lvRun.store(++c.turn, std::memory_order_relaxed);
    { std::lock_guard<std::mutex> l(E.lvM); c.gen = E.lvGen.load() + 1; E.lvCfg = c; }   // the audio threads only try this lock
    E.lvGen.store(c.gen, std::memory_order_release); E.lvOn = c.on; E.lvText = text;
    return true;
}
// an audio thread's own copy of what the app asked for
static inline void partsTake(PartCfg& mine) {
    if (E.lvGen.load(std::memory_order_acquire) == mine.gen) return;
    std::unique_lock<std::mutex> l(E.lvM, std::try_to_lock); if (l.owns_lock()) mine = E.lvCfg;
}
// the nodes of one path in this quantum, and which of them are held (for the lanes and the screen)
static void partsNodes(BusGraph* g, const PartNow& s, const PartCfg& c, const uint8_t* live, uint8_t which) {
    g->partNodes(s, c, live, which);
    for (size_t i = 0; i < g->nodes.size() && i < (size_t)Eng::TBN; i++) { if (live && (live[i] ? 1 : 0) != which) continue;
        const BusNode& n = g->nodes[i]; if (E.lvHA[i].load(std::memory_order_relaxed) != n.hA || E.lvHB[i].load(std::memory_order_relaxed) != n.hB || E.lvHT[i].load(std::memory_order_relaxed) != n.hBase)
            { E.lvHN[i].store((uint64_t)n.hNo << 32 | n.hRound, std::memory_order_relaxed); E.lvHT[i].store(n.hBase, std::memory_order_relaxed); E.lvHA[i].store(n.hA, std::memory_order_relaxed); E.lvHB[i].store(n.hB, std::memory_order_relaxed); } }
}
// Play or a jump (device's thread, every node just placed at sk): the round starts anew, a held track keeps its distance to the others
static void partsSeek(BusGraph* g, long long sk) {
    partsTake(E.lvDevCfg); PartNow& s = E.lvDev; const long long d = sk - s.pos;
    if (!E.lvDevCfg.on || E.lvDevCfg.turn != s.turn) { s.on = s.leave = s.rest = false; for (size_t i = 0; i < g->nodes.size(); i++) { g->nodes[i].hA = g->nodes[i].hB = 0; g->nodes[i].partNext = BusNode::PART_PLACED; if (i < (size_t)Eng::TBN) E.lvHA[i] = E.lvHB[i] = 0; } }
    else for (auto& n : g->nodes) if (n.heldPart()) n.hBase -= d;
    s.pos = sk; s.rest = false; s.leave = false; s.pass = 1; s.since = s.tick; s.glide = 0; s.seamAt = s.tick; s.seamFrom = s.seamTo = sk; s.seamId = s.id; s.seamPass = 1; s.pa = s.pb = -1;
}
// where a track's lanes and modulators stand in this quantum. lvApart: this thread renders another song than the one that plays
// (parts/bridge.inc, parts/setlist.inc), in which no track is held
static thread_local bool lvApart = false;
struct PartOf { long long place = 0, from = LLONG_MIN, a = 0, len = 0; uint32_t round = 0, no = 0; };   // no: the part's number (PartCfg::id)
static inline PartOf partOf(const PartNow* s, int node, long long frame, int Q) {
    PartOf r; r.place = frame; if (!s || !s->run()) return r;
    if (node >= 0 && node < Eng::TBN && !lvApart) {
        const long long a = E.lvHA[node].load(std::memory_order_relaxed), b = E.lvHB[node].load(std::memory_order_relaxed);
        if (b > a) {
            const long long d = s->tick - E.lvHT[node].load(std::memory_order_relaxed), n = b - a, t = partRound(d, n);
            r.a = a; r.len = n; r.place = a + t; const uint64_t hn = E.lvHN[node].load(std::memory_order_relaxed);
            r.no = (uint32_t)(hn >> 32); r.round = (uint32_t)((d - t) / n) + (uint32_t)hn; if (r.place + Q > b) { r.place -= n; r.from = a; r.round++; }
            return r;
        }
    }
    r.place = s->pos; r.a = s->a; r.len = s->b - s->a; r.round = s->pass; r.no = s->id; if (s->cut >= 0) r.from = s->pos + s->cut;
    return r;
}
// the device's thread, at the start of a callback: the clock of the next sample handed over (sequence count: odd while it is written)
static void partsPublish(long long behind) {
    const PartNow& s = E.lvDev; const long long v[] = {(s.on ? 1 : 0) | (s.rest ? 2 : 0) | ((long long)s.turn << 8), (long long)s.id, (long long)s.pass, s.tick - behind, s.pos - (s.rest ? 0 : behind), s.a, s.b, s.seamAt, s.seamFrom, s.seamTo, (long long)s.seamId, (long long)s.seamPass, steadyNs()};
    static_assert(sizeof v / sizeof v[0] == Eng::LVP, "");
    const uint32_t q = E.lvSeq.load(std::memory_order_relaxed); E.lvSeq.store(q + 1, std::memory_order_relaxed); std::atomic_thread_fence(std::memory_order_release);
    for (int i = 0; i < Eng::LVP; i++) E.lvPub[i].store(v[i], std::memory_order_relaxed);
    E.lvSeq.store(q + 2, std::memory_order_release);
}
static bool partsRead(long long (&v)[Eng::LVP]) {
    for (int k = 0; k < 1000; k++) {
        const uint32_t q = E.lvSeq.load(std::memory_order_acquire); if (q & 1) continue;
        for (int i = 0; i < Eng::LVP; i++) v[i] = E.lvPub[i].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire); if (E.lvSeq.load(std::memory_order_relaxed) == q) return true;
    }
    return false;
}
static std::string partsJson() {   // for 'status': as it is rendered now (not yet heard)
    long long v[Eng::LVP]; if (!partsRead(v)) return "{}";
    return "{\"on\":" + std::string(v[0] & 1 ? "true" : "false") + ",\"rest\":" + (v[0] & 2 ? "true" : "false") + ",\"id\":" + std::to_string(v[1]) + ",\"made\":" + std::to_string(v[1]) + ",\"round\":" + std::to_string(v[2]) +
           ",\"beat\":" + jnum((double)std::max(0LL, v[4]) / framesPerBeat()) + "}";
}
