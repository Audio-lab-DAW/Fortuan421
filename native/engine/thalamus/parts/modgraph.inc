// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// ---- task VE7 (alengine 1.45): the modulation graph (core/mod_graph.h). Eng::AutoSet is ModGraph: an 'auto' list is converted
// into one here (each lane a target, each of its "mods" a source of its own with a route), a 'pgraph' names its targets by handle. ----
// a handle of table T at the same place in the sound as lane L (an 'auto' lane finds its handle: the hand's base and hold count for it)
static void mgLink(ModGraph::Lane& L, ParamTable* T) {
    if (!T) return;
    for (int h = 0; h < T->n; h++) {
        if (!T->ok(h)) continue;
        ParamTable::Ent& x = T->e[h];
        if (x.node != L.node || x.kind != L.kind || x.slot != L.slot || x.kind == PK_CTL) continue;
        if ((x.kind == PK_FX || x.kind == PK_INST) && x.key != L.key) continue;
        L.h = h; L.ent = &x; return;
    }
}
// the lanes against a graph (command thread, or loadProject before its swap); what does not resolve is named
static Eng::AutoSet* resolveAuto(const std::string& list, const BusGraph* g, std::string& miss, std::string& err, ParamTable* T) {
    JValue a;
    if (list.empty()) { Eng::AutoSet* S = new Eng::AutoSet(); S->seal(); return S; }
    if (!parseJson(list, a, err) || a.t != JValue::Array) { if (err.empty()) err = "not a list"; return nullptr; }
    std::unique_ptr<Eng::AutoSet> S(new Eng::AutoSet()); S->g = g; S->tab = (T && T->graph == g) ? T : nullptr; S->gen = S->tab ? S->tab->gen : 0;
    std::vector<double> bases;
    auto bad = [&](const std::string& w) { miss += (miss.empty() ? "" : ",") + jstr(w); };
    for (auto& e : a.a) {
        ModGraph::Lane L; const std::string id = e["n"].str(), k = e["k"].str(); const bool mst = id == "@master";
        if (!g) { bad(id); continue; }
        if (!mst) { L.node = g->find(id); if (L.node < 0) { bad(id); continue; } } else L.node = -2;
        const JValue& P = e["pts"]; const JValue& M = e["map"];
        const double b0 = e["b"].num(NAN); L.hasB = std::isfinite(b0);   // "b": the knob's own value 0..1; with it a lane may have no points, and its modulators also run for live keys while the song stands
        if ((P.t != JValue::Array || P.a.size() < 3 || P.a.size() % 3) && !(L.hasB && P.a.empty())) { bad(id + " " + k + " points"); continue; }
        for (size_t i = 0; i + 2 < P.a.size(); i += 3) { L.b.push_back(P.a[i].num(0)); L.v.push_back(P.a[i + 1].num(0)); L.c.push_back(P.a[i + 2].num(0)); }
        bool sorted = true; for (size_t i = 1; i < L.b.size(); i++) if (!(L.b[i] >= L.b[i - 1])) sorted = false;
        if (!sorted) { bad(id + " " + k + " points out of order"); continue; }
        const JValue& RD = e["rnd"];   // random ranges: [dot, which random dot, weight, ...]; "rs": the lane's own number. On a "part" lane a pass is a round of the part
        if (RD.t == JValue::Array) for (size_t i = 0; i + 2 < RD.a.size(); i += 3) {
            const double k0 = RD.a[i].num(-1), n0 = RD.a[i + 1].num(0), w = RD.a[i + 2].num(0);
            if (!(k0 >= 0 && k0 < (double)L.b.size()) || !(n0 >= 0) || !(w != 0 && std::fabs(w) <= 1)) continue;
            if (L.rnd.empty()) { L.rnd.resize(L.b.size()); L.salt = (uint32_t)(int64_t)std::max(0.0, std::min(4294967295.0, e["rs"].num(0))); }
            L.rnd[(size_t)k0].add((uint32_t)n0, w);
        }
        const JValue& SP = e["sp"];    // the song's parts for the modulators that go by them: [from, to, a lap's beginning, its length, its round, ...]
        if (SP.t == JValue::Array) for (size_t i = 0; i + 4 < SP.a.size(); i += 5) {
            ModGraph::Lane::Span q; q.s = SP.a[i].num(NAN); q.e = SP.a[i + 1].num(NAN); q.o = SP.a[i + 2].num(NAN); q.len = SP.a[i + 3].num(NAN); q.r = (uint32_t)std::max(1.0, std::min(1e9, SP.a[i + 4].num(1)));
            if (std::isfinite(q.s) && std::isfinite(q.e) && std::isfinite(q.o) && std::isfinite(q.len) && q.e > q.s && q.len > 0 && (L.sp.empty() || q.s >= L.sp.back().s)) L.sp.push_back(q);
        }
        if (M.t == JValue::Array) for (auto& x : M.a) L.map.push_back(x.num(0));
        bool fin = true; for (double x : L.map) if (!std::isfinite(x)) fin = false;
        if (!fin || L.map.size() == 1) { bad(id + " " + k + " map"); continue; }
        L.key = e["key"].str(); L.part = e["part"].num(0) != 0;
        if (k == "vol" && !mst) L.kind = PK_VOL;
        else if (k == "pan" && !mst) L.kind = PK_PAN;
        else if (k == "panl" && !mst) L.kind = PK_PANL;
        else if (k == "panr" && !mst) L.kind = PK_PANR;
        else if (k == "gain" && mst) L.kind = PK_MASTER;
        else if (k == "fx" && !L.key.empty()) {
            const std::string d = e["d"].str(); const int i = (int)e["i"].num(-1), sl = fxSlot(g, L.node, d, i);
            if (sl < 0) { bad(id + " fx " + (d.empty() ? std::to_string(i) : d)); continue; }
            L.kind = PK_FX; L.slot = sl;
            L.obj.t = JValue::Object; JValue num; num.t = JValue::Number; num.n = 0; L.obj.o.push_back({L.key, num});   // made here: the device's thread only changes the number
        }
        else if (k == "inst" && !mst && !L.key.empty() && g->nodes[L.node].inst) L.kind = PK_INST;
        else if (k == "send" && !mst) {   // task NB send lanes: {"n":"<return>","k":"send","from":"<track>",...}, the page's t:<track>:sd-<return>
            const int s = sendSlot(g, L.node, e["from"].str()); if (s < 0) { bad(id + " send " + e["from"].str()); continue; }
            L.kind = PK_SEND; L.slot = s;
        }
        else { bad(id + " " + k); continue; }
        if (e["mods"].t == JValue::Array) {   // task SLF: the lane's modulators, each a source of its own on the lane's track
            // "on": the track the modulator sits on (its notes), when that is not the lane's node (a send); "src": a Sidechain's track
            auto place = [&](const JValue& q, ModGraph::Src& M) -> bool {
                const std::string on = q["on"].str(), sk = q["src"].str();
                M.own = L.node; M.node = on.empty() ? L.node : g->find(on); if (!on.empty() && M.node < 0) return false;
                if (M.type == ModGraph::SIDE) { M.key = sk.empty() ? M.node : g->find(sk); if (M.key < 0) return false; if (M.key != L.node && L.node >= 0) S->ties.push_back({M.key, L.node}); }
                if ((M.notes() || M.type == ModGraph::PRESS) && M.node >= 0 && L.node >= 0 && M.node != L.node) S->ties.push_back({L.node, M.node});
                return true;
            };
            const std::string w = e["w"].str();   // "w": the knob's name for the picture (core/mod_watch.h)
            for (auto& q : e["mods"].a) {
                const double d = q["d"].num(0); const int i = std::isfinite(d) ? S->addSource(q, place, g->ctx.lineBpm()) : -1;
                if (i < 0) { bad(id + " " + k + " modulator"); continue; }
                if (const int ty = S->src[(size_t)i].type; !w.empty() && (ty == ModGraph::SIGIL || ty == ModGraph::TIDE || ty == ModGraph::WEATHER)) S->src[(size_t)i].watch = modWatch(w + "#" + q["m"].str(), true);
                L.routes.push_back({i, d, q["key"].num(0) != 0});
            }
            if (const JValue& K = e["ky"]; K.t == JValue::Object) {   // In key: the pitch this knob moves, and the song's notes (core/song_notes.h)
                auto ky = std::make_shared<ModGraph::InKey>(); ky->abs = K["abs"].num(0) != 0; ky->whole = K["whole"].num(0) != 0; ky->lo = K["lo"].num(0); ky->span = K["span"].num(0);
                Params np; np.v = K; ky->notes.read(np);
                if (std::isfinite(ky->lo) && std::isfinite(ky->span) && ky->span > 0) L.ky = ky;
            }
            const JValue& V = e["vals"];   // a choice that a Morph switches: its text (or number) at every dot
            if (V.t == JValue::Array) { if (L.routes.size() != 1 || S->src[(size_t)L.routes[0].src].type != ModGraph::MORPH || V.a.empty() || L.kind != PK_FX) { bad(id + " " + k + " choice"); continue; } for (auto& x : V.a) { JValue o; o.t = JValue::Object; o.o.push_back({L.key, x}); L.picks.push_back(o); } }
            if (!w.empty() && !L.routes.empty()) L.watch = modWatch(w, true);
            for (size_t i = 0; i < L.routes.size(); i++)   // the id: where a Note LFO stands goes on when the same lane comes again with as many modulators
                S->nameSource(L.routes[i].src, "a:" + std::to_string(L.node) + ":" + std::to_string(L.kind) + ":" + std::to_string(L.slot) + ":" + L.key + "#" + std::to_string(i) + "/" + std::to_string(L.routes.size()));
        }
        mgLink(L, S->tab);
        if (L.hasB && !L.routes.empty()) S->idle = true;
        bases.push_back(b0);
        S->lanes.push_back(std::move(L));
    }
    S->seal();
    for (size_t i = 0; i < bases.size(); i++) if (std::isfinite(bases[i])) S->ls[i].base.store(std::max(0.0, std::min(1.0, bases[i])));
    return S.release();
}
// {"cmd":"pgraph","gen":G,"g":"{...}"}: the graph as one JSON object in a string (commands are flat objects):
//   "lanes":  [{"h":<handle>,"pts":[beat,value,curve, ...],"b":<base 0..1>}]   pts: the automation lane (as 'auto'); b: the base, taken when
//             the table has no value for the handle yet (give it with every target: it is what a target without a lane, or one
//             whose lane rests while the song stands, is modulated around). An entry with neither just names a target.
//   "src":    [{"id":"<name>","t":"lfo"|"rnd"|"steps"|"x" (or 0..3),"node":"<track>" (its notes restart a Note source), sh,mode,rt,per,hz,ph,uni,amt,sd,n,gl,bi,st (as 'auto' mods; also under "p"),"x":<its number in 'px'>}]
//   "routes": [{"s":"<source id>","h":<handle>,"d":<depth>}]
//   "macros": [{"h":<a control handle>,"routes":[{"h":<handle>,"a":<at 0>,"b":<at 1>,"inv":0|1}]}]
//   "idle":1  sources and routes also run while the song stands
// Targets are handles of the table of generation G ('pmap'): the target's place, scale and ramp come from there.
static Eng::AutoSet* resolveGraph(const std::string& text, const BusGraph* g, ParamTable* T, std::string& miss, std::string& err) {
    JValue o;
    if (!parseJson(text.empty() ? std::string("{}") : text, o, err) || o.t != JValue::Object) { if (err.empty()) err = "not an object"; return nullptr; }
    std::unique_ptr<Eng::AutoSet> S(new Eng::AutoSet()); S->g = g;
    if (!g || !T || T->graph != g) { S->seal(); return S.release(); }   // no table for it (a project just loaded): nothing until the editor sends pmap and pgraph
    S->tab = T; S->gen = T->gen; S->idle = o["idle"].num(0) != 0 || o["idle"].b;
    auto bad = [&](const std::string& w) { miss += (miss.empty() ? "" : ",") + jstr(w); };
    std::vector<int> at((size_t)T->n, -1);
    auto hOf = [](const JValue& v) -> int { const double h = v.num(-1); return h >= 0 && h <= 65535 && h == std::floor(h) ? (int)h : -1; };
    auto tgt = [&](int h) -> int {
        if (!T->ok(h)) return -1;
        if (at[(size_t)h] >= 0) return at[(size_t)h];
        ParamTable::Ent& x = T->e[h]; ModGraph::Lane L;
        L.node = x.node; L.kind = x.kind; L.slot = x.slot; L.key = x.key; L.map = x.map; L.h = h; L.ent = &x; L.viaTab = true; L.ctl = x.kind == PK_CTL;
        S->lanes.push_back(std::move(L)); return at[(size_t)h] = (int)S->lanes.size() - 1;
    };
    const JValue& MC = o["macros"];
    if (MC.t == JValue::Array) for (auto& q : MC.a) { const int h = hOf(q["h"]); if (h < 0 || !T->ok(h) || T->e[h].kind != PK_CTL) bad("macro " + std::to_string(h)); else tgt(h); }   // the controls first: a driven target reads its control's value of the same quantum
    const JValue& LN = o["lanes"];
    if (LN.t == JValue::Array) for (auto& q : LN.a) {
        const int h = hOf(q["h"]), ti = h < 0 ? -1 : tgt(h);
        if (ti < 0) { bad("lane " + std::to_string(h)); continue; }
        ModGraph::Lane& L = S->lanes[(size_t)ti];
        const JValue& P = q["pts"];
        if (P.t == JValue::Array && !P.a.empty()) {
            std::vector<double> b, v, c; bool ok = P.a.size() >= 3 && P.a.size() % 3 == 0;
            for (size_t i = 0; ok && i + 2 < P.a.size(); i += 3) { b.push_back(P.a[i].num(NAN)); v.push_back(P.a[i + 1].num(NAN)); c.push_back(P.a[i + 2].num(0)); ok = std::isfinite(b.back()) && std::isfinite(v.back()) && std::isfinite(c.back()) && (b.size() < 2 || b.back() >= b[b.size() - 2]); }
            if (ok) { L.b.swap(b); L.v.swap(v); L.c.swap(c); } else bad("lane " + std::to_string(h) + " points");
        }
        const double b0 = q["b"].num(NAN);
        if (std::isfinite(b0) && T->e[h].ver.load() == 0) T->post(h, (float)std::max(0.0, std::min(1.0, b0)), 0, false);   // the base it starts from; a value the hand sent is newer and stays
    }
    const JValue& SR = o["src"];
    if (SR.t == JValue::Array) for (auto& q : SR.a) {
        ModGraph::Src M; M.id = q["id"].str();
        if (M.id.empty() || S->findSrc(M.id) >= 0 || !ModGraph::readSrc(q, q["p"].t == JValue::Object ? q["p"] : q, M)) { bad("source " + M.id); continue; }
        const std::string n = q["node"].str();   // ("n" is a Steps source's number of steps)
        M.node = n == "@master" ? -2 : n.empty() ? -1 : g->find(n);
        S->src.push_back(M);
    }
    const JValue& RT = o["routes"];
    if (RT.t == JValue::Array) for (auto& q : RT.a) {
        const int si = S->findSrc(q["s"].str()), h = hOf(q["h"]), ti = h < 0 ? -1 : tgt(h); const double d = q["d"].num(NAN);
        if (si < 0 || ti < 0 || !std::isfinite(d)) { bad("route " + q["s"].str() + " " + std::to_string(h)); continue; }
        S->lanes[(size_t)ti].routes.push_back({si, d});
    }
    if (MC.t == JValue::Array) for (auto& q : MC.a) {
        const int hc = hOf(q["h"]); if (hc < 0 || !T->ok(hc) || T->e[hc].kind != PK_CTL) continue;
        const int ci = tgt(hc); const JValue& R = q["routes"];
        if (R.t == JValue::Array) for (auto& r : R.a) {
            const int h = hOf(r["h"]), ti = h < 0 ? -1 : tgt(h); const double a = r["a"].num(0), b = r["b"].num(1);
            if (ti < 0 || ti <= ci || S->lanes[(size_t)ti].ctl || S->lanes[(size_t)ti].drv >= 0 || !std::isfinite(a) || !std::isfinite(b)) { bad("macro " + std::to_string(hc) + " drive " + std::to_string(h)); continue; }   // a control is not driven, a target has one driver: no loops
            ModGraph::Lane& L = S->lanes[(size_t)ti]; L.drv = ci; L.da = a; L.db = b; L.dinv = r["inv"].num(0) != 0 || r["inv"].b;
        }
    }
    S->seal();
    return S.release();
}
// task VE8's hook: every value the graph gives a handle passes here (val: 0..1, what sounded). own, frame: which pass made it (a
// playback-path slot plays later: VE8 reports it when the slot plays).
// task VE8 (alengine 1.46): a value made ahead of the sound (own 2: the playback path; own 3: the device thread's catch-up) is kept
// with the slot it belongs to (mgTag, set by that thread before the pass) and reported when the device plays the slot.
static inline void mgOut(ParamTable::Ent* x, double val, int own, long long frame) {
    (void)frame; if (!x) return;
    if ((own == 2 || own == 3) && mgTag) x->outAt((float)val, mgTag, mgStep, mgPlayed); else x->outNow((float)val);
}
// the device's thread: the graph the command thread handed over becomes the current one
static inline Eng::AutoSet* mgTakeNext() {
    Eng::AutoSet* nx = E.autoNext.exchange(nullptr);
    if (nx) { Eng::AutoSet* old = E.autoCur; E.autoCur = nx; E.autoW.store(nx, std::memory_order_release); Eng::AutoSet* o2 = E.autoOld.exchange(old); (void)o2; }   // o2 is almost always empty (the command thread frees before it hands over); if not, it is left, never freed on this thread
    return E.autoCur;
}
// the device's thread, before each quantum while playing: every lane at the quantum's first beat
// this quantum's pass, for the nodes this thread renders (their clip envelopes read it)
static void stampPass(BusGraph* g, int own, const uint8_t* live, uint32_t pass) {
    const size_t N = g->nodes.size();
    for (size_t k = 0; k < N; k++) if (own == 0 || !live || (own == 2) != (live[k] != 0)) { BusNode& n = g->nodes[k]; n.pass = n.heldPart() ? n.partPass : pass; }
}
static void applyAuto(BusGraph* g, long long frame) {
    const int st = E.tbState.load(std::memory_order_acquire), own = st == 2 || st == 3 ? 1 : 0;
    if (g) stampPass(g, own, E.cbLive.size() == g->nodes.size() ? E.cbLive.data() : nullptr, E.passDev);
    E.passHeard.store(E.passDev, std::memory_order_relaxed);
    Eng::AutoSet* S = mgTakeNext();
    if (!S || !g || S->g != g || S->lanes.empty()) return;
    applyAutoSet(S, g, frame, E.autoDirty.exchange(false), own, E.cbLive.empty() ? nullptr : E.cbLive.data(), (double)E.modQ.load(std::memory_order_relaxed) * g->quantum / g->sr, true, E.passDev, &E.lvDev);   // force: a knob from the page landed on an automated value: put the lane's back
    E.autoQuanta++;
}
// task VE7, the device's thread, before a quantum rendered while the song stands (live keys): lanes rest, the hand's base, the
// macros' drive and (a graph with "idle") the sources go on. Returns true when the Free clock should run on.
static bool applyAutoStand(BusGraph* g, long long frame) {
    Eng::AutoSet* S = mgTakeNext();
    if (!S || !g || S->g != g || !S->standWork || S->lanes.empty()) return false;
    applyAutoSet(S, g, frame, false, 0, nullptr, (double)E.modQ.load(std::memory_order_relaxed) * g->quantum / g->sr, false);
    E.mgStandQ.fetch_add(1, std::memory_order_relaxed);
    return S->idle;
}
// THE VALUE LAW (core/mod_graph.h) for a graph on any graph of tracks (the live one above, or an export's own copy).
// own (task NB H26): 0 every target; 1 the live path's (live[i] and the master); 2 the playback path's (!live[i]); 3 one node's.
// playing false: the song stands (lanes rest; sources only for an "idle" graph).
// A choice that a Morph switches: the device itself says which one is on. Switched while it sounds it would click, so the device fades
// out over one block, changes, and comes back over the next; several choices of one device change together
static void pickNow(BusGraph* g, Eng::AutoSet* S, ModGraph::Lane& L, const ModGraph::Now& t) {
    Chain* c = L.node == -2 ? g->masterChain.get() : L.node >= 0 && L.node < (int)g->nodes.size() ? g->nodes[(size_t)L.node].chain.get() : nullptr;
    if (!c || L.slot < 0 || L.slot >= (int)c->size()) return;
    const JValue& to = L.picks[(size_t)std::max(0, std::min((int)L.picks.size() - 1, (int)std::lround(S->valueOf(L.routes[0].src, t))))];
    auto& slot = c->slot((size_t)L.slot); const Processor& pr = slot.dev->proc();
    const int at = pr.numIdx(L.key);
    if (at >= 0) {
        const JValue &a = pr.p.v.o[(size_t)at].second, &b = to.o[0].second;
        if (a.t == b.t && (a.t == JValue::String ? a.s == b.s : a.t == JValue::Bool ? a.b == b.b : a.t == JValue::Number && a.n == b.n)) return;
    }
    if (slot.ogOn && slot.cut != 2) { slot.cut = 1; return; }
    slot.take(to); if (L.node >= 0) devLatCheck(g, L.node);
}
// the note of a track that was played last: a key that is held, else the newest one in its clips by the end of this quantum; -1: none
static int newestNote(BusGraph* g, int node, long long frame, bool playing) {
    if (node >= (int)g->nodes.size()) return -1;
    const BusNode& nd = g->nodes[(size_t)node]; int live = nd.liveHeld[nd.liveLast & 127] ? nd.liveLast : -1;
    for (int k = 127; k >= 0 && live < 0; k--) if (nd.liveHeld[k]) live = k;
    for (auto& x : nd.npLv) if (live < 0 && x.held) live = x.pitch;
    if (live >= 0) return live;
    if (!playing) return nd.liveOns ? nd.liveLast : -1;
    const long long end = g->placeOf(node, (long)frame) + g->quantum; long long best = -1; int p = -1;
    auto look = [&](const std::vector<NoteEv>& v, size_t pos) {
        size_t k = std::min(pos, v.size()); while (k < v.size() && v[k].frame < end) k++;
        for (int n = 0; k > 0 && n < 256; n++) { const NoteEv& e = v[--k]; if (e.frame < end && e.on == 1) { if (e.frame > best) { best = e.frame; p = e.pitch; } return; } }
    };
    look(nd.notes, nd.notePos); for (auto& xl : nd.nx) look(xl.notes, xl.pos);
    return p;
}
static void applyAutoSet(Eng::AutoSet* S, BusGraph* g, long long frame, bool force, int own, const uint8_t* live, double fsec, bool playing, uint32_t songPass, const PartNow* pn) {
    if (!S || !g || S->g != g || S->lanes.empty()) return;
    if (!playing && !S->standWork) return;
    // volume, pan and the master glide over the quantum (BusNode::volNow): their target is the lane at the quantum's end, so
    // the glide draws the lane's own line; effects and instruments take the value at the quantum's middle (a step is then
    // heard at most half a quantum, 1.3 ms, from its beat)
    const double bpf = g->ctx.lineBpm() / (60.0 * g->sr); const bool parts = pn && pn->run();   // parts: a held track's lanes stand where the track does (partOf)
    const int N = (int)g->nodes.size(); const bool srcOn = playing || S->idle;
    const double f0 = fsec >= 0 ? fsec : (double)frame / g->sr;   // the Free clock: fsec, or the frame in an export
    auto mine = [&](int node) -> bool {
        if (own == 3) return live && node >= 0 && node < N && live[node];   // task NB H26 step 3: one node's
        if (own && live) { const bool m = node < 0; const bool lv = m || (node < N && live[node]); return (own == 1) == lv; }
        return true;
    };
    // the sources that keep a state: a Note one restarts at its track's newest note (one in this quantum's clip notes, else a live key)
    if (srcOn) for (size_t i = 0; i < S->src.size(); i++) {
        ModGraph::Src& M = S->src[i];
        const bool env = M.type == ModGraph::ENV;
        if (M.type == ModGraph::EXT || (!M.notes() && M.type != ModGraph::SIDE && M.type != ModGraph::PRESS) || !mine(M.owner())) continue;
        ModGraph::SrcSt& st = S->ss[i];
        if (M.type == ModGraph::PRESS) { ModGraph::pressStep(M, st, M.node >= 0 && M.node < N ? g->nodes[M.node].livePress : 0, 1000.0 * g->quantum / g->sr); ModGraph::stepped(M, st, 1000.0 * g->quantum / g->sr); continue; }
        if (M.type == ModGraph::SIDE) {   // its track's last quantum (the live path reads a playback track from the slot that plays now)
            const int k = M.key; const float *kl = nullptr, *kr = nullptr;
            if (k < 0 || k >= N) continue;
            if (k == M.owner()) { kl = g->nodes[k].oL.data(); kr = g->nodes[k].oR.data(); }   // its own track: always this thread's
            else if (own == 0) { if (playing || k >= Eng::TBN || E.ovsOff || E.ovsMask[k]) { kl = g->nodes[k].oL.data(); kr = g->nodes[k].oR.data(); } }
            else if (own == 1 && !live[k]) { if ((size_t)k < E.cbSrcL.size()) { kl = E.cbSrcL[k]; kr = E.cbSrcR[k]; } }
            else if (own == 3 && k < (int)E.cuSrcL.size() && E.cuSrcL[k]) { kl = E.cuSrcL[k]; kr = E.cuSrcR[k]; }
            else if (own == 1 || (own == 2 && !live[k])) { kl = g->nodes[k].oL.data(); kr = g->nodes[k].oR.data(); }
            else continue;   // rendered by the other thread right now (one slot, until the ties move the target over)
            double e = 0;
            if (kl && kr) for (int f = 0; f < g->quantum; f++) e += ((double)kl[f] * kl[f] + (double)kr[f] * kr[f]) * 0.5;
            e /= g->quantum; ModGraph::sideStep(M, st, std::isfinite(e) ? e : 0, 1000.0 * g->quantum / g->sr); ModGraph::stepped(M, st, 1000.0 * g->quantum / g->sr);
            continue;
        }
        if (M.node != M.owner() && !mine(M.node)) continue;
        const double fl = st.fLast.load(std::memory_order_relaxed);
        if (fl >= 0 && f0 < fl) st.trig.store(-1, std::memory_order_relaxed);   // Play again: the Free clock started over
        st.fLast.store(f0, std::memory_order_relaxed);
        if (M.node < 0 || M.node >= N) continue;
        BusNode& nd = g->nodes[M.node]; const long long Q = g->quantum; long long at = -1;
        const long long songAt = frame, frame = parts ? pn->tick : songAt, own = g->placeOf(M.node, (long)songAt), off = frame - own;   // Live with parts: on its own clock, which never jumps;   // reduced latency: the track's own song runs a little behind
        if (playing) {
            for (size_t k = nd.notePos; k < nd.notes.size() && nd.notes[k].frame < own + Q; k++) if (nd.notes[k].on == 1) at = std::max<long long>(at, nd.notes[k].frame + off);
            for (auto& xl : nd.nx) for (size_t k = xl.pos; k < xl.notes.size() && xl.notes[k].frame < own + Q; k++) if (xl.notes[k].on == 1) at = std::max<long long>(at, xl.notes[k].frame + off);
        }
        const uint32_t ons = st.ons.load(std::memory_order_relaxed);
        if (env) {
            const bool jump = playing && (st.next.load(std::memory_order_relaxed) != frame || (parts && nd.cutN >= 0));   // a jump or the loop's wrap: the clips' notes ended
            long long gate = !playing || jump ? -1 : st.gate.load(std::memory_order_relaxed);
            if (playing) {
                for (size_t k = nd.notePos; k < nd.notes.size() && nd.notes[k].frame < own + Q; k++) if (nd.notes[k].on == 1) gate = std::max<long long>(gate, nd.notes[k].frame + off + nd.notes[k].len);
                for (auto& xl : nd.nx) for (size_t k = xl.pos; k < xl.notes.size() && xl.notes[k].frame < own + Q; k++) if (xl.notes[k].on == 1) gate = std::max<long long>(gate, xl.notes[k].frame + off + xl.notes[k].len);
            }
            bool held = playing && frame < gate;
            for (int k = 0; k < 128 && !held; k++) held = nd.liveHeld[k] != 0;
            for (auto& x : nd.npLv) held = held || x.held;
            st.gate.store(gate, std::memory_order_relaxed); st.next.store(playing ? frame + Q : -1, std::memory_order_relaxed);
            const bool keyed = ons != 0xFFFFFFFFu && ons != nd.liveOns;
            st.ons.store(nd.liveOns, std::memory_order_relaxed);
            ModGraph::envStep(M, st, at >= 0 || keyed, held, 1000.0 * Q / g->sr); ModGraph::stepped(M, st, 1000.0 * Q / g->sr);
            continue;
        }
        if (at >= 0) st.trig.store(f0 + (double)(std::max(frame, at) - frame) / g->sr, std::memory_order_relaxed);
        else if (ons != 0xFFFFFFFFu && ons != nd.liveOns) st.trig.store(f0, std::memory_order_relaxed);
        st.ons.store(nd.liveOns, std::memory_order_relaxed);
    }
    const uint64_t ep = E.pvEpoch.load(std::memory_order_relaxed);
    const double bpm = g->ctx.lineBpm(), kx = 1 - std::exp(-(double)g->quantum / (0.020 * g->sr));   // an external source reaches its number in about 20 ms
    for (size_t li = 0; li < S->lanes.size(); li++) {
        ModGraph::Lane& L = S->lanes[li];
        if (!mine(L.node)) continue;
        ParamTable::Ent* x = L.ent;
        const bool rt = srcOn && !L.routes.empty();
        if (!playing && !x && L.drv < 0 && !rt) continue;   // a lane without a handle rests while the song stands, as always
        ModGraph::LaneSt& st = S->ls[li];
        const PartOf po = partOf(pn, L.kind == PK_SEND && L.node >= 0 && L.slot >= 0 && L.slot < (int)g->nodes[(size_t)L.node].in.size() ? g->nodes[(size_t)L.node].in[(size_t)L.slot].from : L.node, frame, g->quantum);
        const double bEnd = (double)std::max(po.from, po.place + g->quantum) * bpf, bMid = std::max((double)po.from, (double)po.place + 0.5 * g->quantum) * bpf;
        if (!L.picks.empty()) { if (srcOn) pickNow(g, S, L, {bMid, f0 + 0.5 * g->quantum / g->sr, bpm, playing, (double)po.a * bpf, (double)po.len * bpf, po.round}); continue; }
        const uint32_t pass = L.part && po.len ? partPass(po.no, po.round) : po.len && po.a != pn->a ? po.round * 2654435761u + (uint32_t)po.a : songPass;   // a part's own ranges pick once a round
        const bool mid = L.kind == PK_FX || L.kind == PK_INST, held = x && x->hold.load(std::memory_order_relaxed) != 0;
        const bool laneOn = !L.b.empty() && playing && !held;
        bool fo = force;
        if (held != L.wasHeld) { L.wasHeld = held; fo = true; }
        double hand = NAN;   // the hand's base: a value taken from the table after the lane last ruled
        if (x) {
            if (x->curN != L.curSeen) { L.curSeen = x->curN; fo = true; }
            if (laneOn) st.laneN.store(x->curN, std::memory_order_relaxed);
            else if (x->curN && x->curN != st.laneN.load(std::memory_order_relaxed)) hand = x->cur;
            if (held && playing && !L.b.empty()) E.mgHeldQ.fetch_add(1, std::memory_order_relaxed);
        }
        const double hb = st.hand.exchange(NAN, std::memory_order_relaxed);   // 'autobase': the hand moved a modulated knob
        if (std::isfinite(hb) && !laneOn) { hand = hb; fo = true; }
        const double rest = laneOn ? 0 : (std::isfinite(hand) ? hand : st.base.load(std::memory_order_relaxed));   // no lane now: the hand's value, else where it was
        if (rt) for (size_t r = 0; r < L.routes.size(); r++) {   // an external source's number, smoothed here (this target's thread)
            const ModGraph::Route& R = L.routes[r]; if (S->src[(size_t)R.src].type != ModGraph::EXT) continue;
            std::atomic<double>& c = S->rs[L.r0 + (int)r]; const double xv = S->ss[R.src].x.load(std::memory_order_relaxed), cu = c.load(std::memory_order_relaxed);
            c.store(std::isfinite(cu) ? cu + (xv - cu) * kx : xv, std::memory_order_relaxed);
        }
        double ks = 0;   // what goes in key, by itself
        auto modAt = [&](bool m) -> double {   // the routes' sum at the quantum's middle or end
            const double fs = f0 + (m ? 0.5 : 1.0) * g->quantum / g->sr, beat = m ? bMid : bEnd; double s = 0; ks = 0;
            double pA = (double)po.a * bpf, pL = (double)po.len * bpf; uint32_t pR = po.round;
            if (!po.len && playing && !L.sp.empty()) L.spanAt(beat, pA, pL, pR);
            for (size_t r = 0; r < L.routes.size(); r++) {
                const ModGraph::Route& R = L.routes[r];
                double& to = R.key && L.ky ? ks : s;
                to += (S->src[(size_t)R.src].type == ModGraph::EXT ? S->rs[L.r0 + (int)r].load(std::memory_order_relaxed) : S->valueOf(R.src, {beat, fs, bpm, playing, pA, pL, pR})) * R.d;
            }
            return s;
        };
        if (L.ctl) {   // a control: its value at the middle and at the end, for the targets it drives (they read the one of their own moment)
            const double bm = laneOn ? ModGraph::laneAt(L, bMid, pass) : rest, be = laneOn ? ModGraph::laneAt(L, bEnd, pass) : rest;
            if (!std::isfinite(be)) { if (playing || L.b.empty()) E.mgNoBase.fetch_add(1, std::memory_order_relaxed); continue; }
            const double vm = std::max(0.0, std::min(1.0, bm + (rt ? modAt(true) : 0.0))), ve = std::max(0.0, std::min(1.0, be + (rt ? modAt(false) : 0.0)));
            st.base.store(be, std::memory_order_relaxed); st.mid.store(vm, std::memory_order_relaxed); st.end.store(ve, std::memory_order_relaxed);
            mgOut(x, ve, own, frame);
            continue;
        }
        double base = laneOn ? ModGraph::laneAt(L, mid ? bMid : bEnd, pass) : rest;
        if (L.drv >= 0 && !held) {   // a macro drives: a at the control's 0, b at its 1
            const ModGraph::LaneSt& c = S->ls[L.drv]; double cv = (mid ? c.mid : c.end).load(std::memory_order_relaxed);
            if (L.dinv) cv = 1 - cv;
            base = L.da + (L.db - L.da) * cv;
        }
        if (L.part && parts && pn->glide > 0 && po.a == pn->a) {   // the part that took over brought this value: it glides there
            if (st.jumped.load(std::memory_order_relaxed) != pn->since) { st.jumped.store(pn->since, std::memory_order_relaxed); st.from.store(st.base.load(std::memory_order_relaxed), std::memory_order_relaxed); }
            const double w = (double)(pn->tick + g->quantum - pn->since) / (double)pn->glide, f0 = st.from.load(std::memory_order_relaxed);
            if (w < 1 && std::isfinite(f0) && std::isfinite(base)) base = f0 + (base - f0) * std::max(0.0, w);
        }
        if (!std::isfinite(base)) { if (playing || L.b.empty()) E.mgNoBase.fetch_add(1, std::memory_order_relaxed); continue; }   // no lane (or it rests) and no value from the hand yet: what sounds stays. Counted when the editor forgot the base ("b")
        st.base.store(base, std::memory_order_relaxed);
        double ms = 0;
        if (rt) {   // task SLF: the modulators at the same moment
            ms = modAt(mid);
            if (L.ky) ms += L.ky->move(base, ks, mid ? bMid : bEnd, L.ky->abs || L.node < 0 ? -1 : newestNote(g, L.node, frame, playing));
            if (L.watch) L.watch->put(&ms, 1);
            const uint64_t pa = E.parApplied.load(std::memory_order_relaxed); if (pa != L.parSeen) { L.parSeen = pa; fo = true; }   // a knob the page sent: the value back now
        }
        const double v = ModGraph::mapV(L, base + ms);
        if (!fo && std::fabs(v - L.last) <= 1e-9 * std::max(1.0, std::fabs(v))) continue;
        L.last = v;
        if (x) mgOut(x, std::max(0.0, std::min(1.0, base + ms)), own, frame);
        if (L.viaTab) { pvSet(g, *x, v, ep); continue; }   // by its place in the device, in steps where the handle asks
        if (L.kind == PK_MASTER) { g->master = (float)v; continue; }
        if (L.kind == PK_FX && L.node == -2) { Chain* c = g->masterChain.get(); if (c && L.slot < (int)c->size()) { L.obj.o[0].second.n = v; c->slot(L.slot).take(L.obj); } continue; }
        if (L.node < 0 || L.node >= (int)g->nodes.size()) continue;
        BusNode& nd = g->nodes[L.node];
        if (L.kind == PK_VOL) nd.vol = (float)v;
        else if (L.kind == PK_PAN) nd.pan = (float)std::max(-1.0, std::min(1.0, v));
        else if (L.kind == PK_PANL) nd.panL = BusGraph::splitAt(v);
        else if (L.kind == PK_PANR) nd.panR = BusGraph::splitAt(v);
        else if (L.kind == PK_FX) { Chain* c = nd.chain.get(); if (c && L.slot < (int)c->size()) { L.obj.o[0].second.n = v; c->slot(L.slot).take(L.obj); devLatCheck(g, L.node); } }
        else if (L.kind == PK_INST && nd.inst) nd.inst->set(L.key, v);
        else if (L.kind == PK_SEND) { if (L.slot >= 0 && L.slot < (int)nd.in.size()) nd.in[L.slot].level = (float)std::max(0.0, std::min(4.0, v)); }   // glides over the quantum (BusConn::levelNow)
    }
}
// task NB H26 step 3: one quantum of node k ahead, for queue slot a, into the catch-up ring (device's thread). Its inputs and
// keys come from the slot (they are playback nodes there); false when one of them is live in that slot (the catch-up stops).
static bool cuRender(BusGraph* g, int k, uint64_t a) {
    const Eng::TbSlot& sa = E.tbQ[a % (uint64_t)E.tbK]; const int Q = g->quantum; BusNode& nd = g->nodes[k];
    if (!sa.live[k]) return false;
    for (auto& c : nd.in) { if (sa.live[c.from]) return false; E.cuSrcL[c.from] = sa.data.data() + (size_t)c.from * 2 * Q; E.cuSrcR[c.from] = E.cuSrcL[c.from] + Q; }
    for (auto& kk : nd.keys) { if (sa.live[kk.second]) return false; E.cuSrcL[kk.second] = sa.data.data() + (size_t)kk.second * 2 * Q; E.cuSrcR[kk.second] = E.cuSrcL[kk.second] + Q; }
    if (Eng::AutoSet* S = E.autoCur) if (S->g == g) for (auto& t : S->ties) if (t.second == k) {   // a Sidechain modulator's track, from the slot too
        if (sa.live[t.first]) return false;
        E.cuSrcL[t.first] = sa.data.data() + (size_t)t.first * 2 * Q; E.cuSrcR[t.first] = E.cuSrcL[t.first] + Q;
    }
    if (sa.pn.run()) partsNodes(g, sa.pn, E.lvDevCfg, E.cuMask.data(), 1);
    else if (sa.frame != E.cuFrame) g->jumpNode(nd, (size_t)sa.frame, (long)E.cuFrame);   // the loop's wrap, as the queue made it
    mgTag = mgTagOf(E.tbRuns.load(std::memory_order_relaxed), a); mgStep = (uint32_t)std::max(1, (E.tbD.load(std::memory_order_relaxed) + 5) / 6); mgPlayed = (uint32_t)(E.tbR.load(std::memory_order_relaxed) & 0xFFFFFFu);   // task VE8: reported when slot a plays
    stampPass(g, 3, E.cuMask.data(), sa.pass);
    Eng::AutoSet* S = E.autoCur; if (S && S->g == g) applyAutoSet(S, g, sa.frame, false, 3, E.cuMask.data(), (double)(E.modQ.load(std::memory_order_relaxed) + (a - E.tbR.load(std::memory_order_relaxed))) * Q / g->sr, true, sa.pass, &sa.pn);
    g->songAt((long)sa.frame);   // task NB tempo
    float* w[8] = {g->wL.data(), g->wR.data(), g->wtL.data(), g->wtR.data(), g->wvL.data(), g->wvR.data(), g->wsL.data(), g->wsR.data()};
    g->renderNode(k, (size_t)sa.frame, w, E.cuSrcL.data(), E.cuSrcR.data(), nullptr, false);
    float* d = E.cuRing.data() + (size_t)(a % (uint64_t)E.tbK) * 2 * Q;
    std::memcpy(d, nd.oL.data(), sizeof(float) * Q); std::memcpy(d + Q, nd.oR.data(), sizeof(float) * Q);
    E.cuFrame = sa.frame + sa.n; E.tbRetRenders++;
    return true;
}
static void cuEnd(int k, bool stopped) { if (k >= 0 && k < (int)E.cuMask.size()) E.cuMask[k] = 0; E.cuK = -1; E.tbRetK.store(-1, std::memory_order_relaxed); if (stopped) E.tbRetStops++; }
// the device's thread, each slot r while the two paths run: pick a quiet live node now and then, render it ahead, offer it at the
// queue's frontier. Returns true when node k plays from the ring in this slot (cbLive[k] = 0, its source the ring).
static bool cuStep(BusGraph* g, uint64_t r, const Eng::TbSlot& sl) {
    if (E.cuMask.size() != g->nodes.size()) return false;
    const int Q = g->quantum;
    if (E.cuK < 0) {
        if (++E.cuTick < 16) return false;
        E.cuTick = 0;
        const int64_t now = steadyNs(); const int b = (int)(E.monSeen & 1);
        for (int ni : g->topo) {
            if (ni == dfNow()) continue;   // listened to (parts/difference.inc): its difference is made where it plays
            if (ni >= Eng::TBN || !sl.live[ni] || E.tbDecl[ni].load(std::memory_order_relaxed)) continue;
            const BusNode& nd = g->nodes[ni];
            if ((E.tbLastNote[ni] && now - E.tbLastNote[ni] < 4000000000LL) || nd.monOn || nd.monG > 0.f) continue;
            bool ok = true;
            if (nd.inst) for (int q = 0; q < 128 && ok; q++) ok = !nd.liveHeld[q];
            for (auto& c : nd.in) if (ok && sl.live[c.from]) ok = false;
            for (auto& kk : nd.keys) if (ok && sl.live[kk.second]) ok = false;
            for (int i = 0; i < E.monMapN && ok; i++) if (E.monMap[i] == ni && (E.monCfg[b][i].armed || E.monCfg[b][i].mode == 1)) ok = false;
            if (!ok) continue;
            E.cuK = ni; E.cuA = r; E.cuFrame = sl.frame; E.cuPend = E.cuStop = E.cuOk = false; E.cuMask[ni] = 1;
            E.tbDyn[ni].store(0, std::memory_order_relaxed); E.tbRetK.store(ni, std::memory_order_relaxed);
            break;
        }
        if (E.cuK < 0) return false;
    }
    const int k = E.cuK;
    if (E.cuPend) {   // the playback thread has made the slot it was offered: did it take the node?
        const uint64_t w = E.tbW.load(std::memory_order_acquire);
        if (w > E.cuA) { if (E.tbRetOk.load(std::memory_order_acquire) == (long long)E.cuA) E.cuOk = true; else E.tbRetAt.store(-1, std::memory_order_release); E.cuPend = false; }
    }
    if (E.cuOk && r >= E.cuA) { cuEnd(k, false); return false; }   // from this slot on the queue plays it
    if (!E.cuOk && !E.cuStop && (E.tbDyn[k].load(std::memory_order_relaxed) || E.tbDecl[k].load(std::memory_order_relaxed) || k == dfNow())) E.cuStop = true;   // a key, an arm
    if (!E.cuOk && !E.cuStop && !E.cuPend) {
        const uint64_t w = E.tbW.load(std::memory_order_acquire); int extra = 0;
        while (E.cuA < w && (E.cuA <= r || extra < 2)) {   // two ahead per slot: the queue grows by one, so it closes in
            if (E.cuA > r) extra++;
            if (!cuRender(g, k, E.cuA)) { E.cuStop = true; break; }
            E.cuA++;
        }
        if (!E.cuStop && E.cuA == w) { E.tbRetAt.store((long long)E.cuA, std::memory_order_release); E.cuPend = true; }   // offered at the frontier
    }
    if (r >= E.cuA) { cuEnd(k, true); return false; }   // stopped: nothing made ahead for this slot, the node is live again from here
    E.cbLive[k] = 0;
    E.cbSrcL[k] = E.cuRing.data() + (size_t)(r % (uint64_t)E.tbK) * 2 * Q; E.cbSrcR[k] = E.cbSrcL[k] + Q;
    return true;
}

// hands a set to the device's thread (command thread; frees what it let go of before)
static void publishAuto(Eng::AutoSet* S) {
    {   // task NB H26: a set the playback thread may still read is freed next time
        Eng::AutoSet* o = E.autoOld.exchange(nullptr);
        if (E.autoDefer && E.autoDefer != E.autoWUse.load() && E.autoDefer != E.autoW.load()) { delete E.autoDefer; E.autoDefer = nullptr; }
        if (o && (o == E.autoWUse.load() || o == E.autoW.load())) { if (!E.autoDefer) E.autoDefer = o; } else delete o;
    }
    Eng::AutoSet* prev = E.autoNext.exchange(S);
    delete prev;   // never seen by the device's thread
    E.autoLanes = S ? (int)S->lanes.size() : 0; E.autoSets++;
}
// task VE7: which handles are targets of the graph (ParamTable::Ent::tgt). Before the new graph is handed over: a handle that
// stops being a target takes its values straight into the sound again at once, a new target's values wait for the graph.
static void mgFlags(Eng::AutoSet* O, Eng::AutoSet* S) {
    if (S) for (auto& L : S->lanes) if (L.ent) L.ent->tgt.store(2);
    if (O) for (auto& L : O->lanes) if (L.ent && L.ent->tgt.load() == 1) L.ent->tgt.store(0);
    if (S) for (auto& L : S->lanes) if (L.ent) L.ent->tgt.store(1);
}
// a new graph for the playing project (command thread): the state of the one before goes on in it, then it is handed over
static void mgInstall(Eng::AutoSet* S) {
    Eng::AutoSet* O = E.mgLast;
    if (O && O->g == S->g) S->carryFrom(*O);   // task SLF: a modulator goes on where it was; only this thread frees a set
    mgFlags(O, S);
    E.mgLast = S;
    if (E.source.load() != 4) { delete E.autoCur; E.autoCur = S; delete E.autoNext.exchange(nullptr); E.autoLanes = (int)S->lanes.size(); E.autoSets++; }   // the device's thread is not on the project
    else publishAuto(S);
}
// {"cmd":"autobase","n":..,"k":..,"i":..,"key":..,"from":..,"b":0..1}: the hand moves a knob that modulators move ("auto" lane with
// "b" and no lane of points ruling): its new own value, without sending the whole list again. Command thread; the target's thread takes it.
static void frzAutoNew();
static std::string autoBase(const Msg& m) {
    Eng::AutoSet* S = E.mgLast; BusGraph* g = E.graph; const double b = m.num("b", NAN);
    if (!S || !g || S->g != g || !std::isfinite(b)) return "\"ok\":false";
    const std::string id = m.str("n"), k = m.str("k"), key = m.str("key"); const int node = id == "@master" ? -2 : g->find(id);
    int kind = -1, slot = -1;
    if (node == -1) return "\"ok\":false";
    if (k == "vol") kind = PK_VOL; else if (k == "pan") kind = PK_PAN; else if (k == "panl") kind = PK_PANL; else if (k == "panr") kind = PK_PANR; else if (k == "gain") kind = PK_MASTER; else if (k == "inst") kind = PK_INST;
    else if (k == "send" && node >= 0) { kind = PK_SEND; slot = sendSlot(g, node, m.str("from")); }
    else if (k == "fx") { kind = PK_FX; slot = fxSlot(g, node, m.str("d"), (int)m.num("i", -1)); if (slot < 0) return "\"ok\":false"; }
    for (size_t i = 0; i < S->lanes.size(); i++) { const ModGraph::Lane& L = S->lanes[i];
        if (L.node == node && L.kind == kind && L.slot == slot && L.key == key) { if (node >= 0 && (kind == PK_FX || kind == PK_INST)) frzSend(node, FZ_NOW); S->ls[i].hand.store(std::max(0.0, std::min(1.0, b))); return "\"ok\":true"; } }
    return "\"ok\":false";
}
static std::string setAuto(const std::string& list) {
    std::string miss, err;
    Eng::AutoSet* S = resolveAuto(list, E.graph, miss, err, E.pvTab.load(std::memory_order_acquire));
    if (!S) return "\"ok\":false,\"error\":" + jstr("auto: " + err);
    E.autoText = list; E.pgOn = false; const size_t n = S->lanes.size();
    mgInstall(S); frzAutoNew();
    return "\"ok\":true,\"lanes\":" + std::to_string(n) + ",\"missing\":[" + miss + "]";
}
// {"cmd":"pgraph","gen":G,"g":"{...}"} (task VE7): replaces the project's lanes and modulation (see resolveGraph). Answered.
static std::string pgraphCmd(const Msg& m) {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!E.graph) return "\"ok\":false,\"error\":\"no project\"";
    if (!T || T->graph != E.graph || !m.has("gen") || (uint64_t)std::max(0.0, m.num("gen", -1)) != T->gen) { E.pvStale++; return "\"ok\":false,\"stale\":true"; }
    std::string miss, err; const std::string text = m.str("g");
    Eng::AutoSet* S = resolveGraph(text, E.graph, T, miss, err);
    if (!S) return "\"ok\":false,\"error\":" + jstr("pgraph: " + err);
    E.pgText = text; E.pgOn = true; E.autoText.clear(); E.pgSets++;
    const std::string r = "\"ok\":true,\"gen\":" + std::to_string(T->gen) + ",\"targets\":" + std::to_string(S->lanes.size()) + ",\"lanes\":" + std::to_string(S->lanesWithPts) + ",\"sources\":" + std::to_string(S->src.size()) +
                          ",\"routes\":" + std::to_string(S->routesN) + ",\"controls\":" + std::to_string(S->ctlN) + ",\"idle\":" + (S->idle ? "true" : "false") + ",\"missing\":[" + miss + "]";
    mgInstall(S); frzAutoNew();
    return r;
}
// {"cmd":"px","gen":G,"e":"x v x v ..."} (task VE7): the external sources' numbers (x: the source's "x" in 'pgraph'), fire and forget
// like 'pv'. "gen" may be left out. A number for a source the newest graph does not have is counted, never applied.
static std::string pxCmd(const Msg& m) {
    E.pxIn++;
    Eng::AutoSet* S = E.mgLast;
    if (!S || !E.pgOn || S->g != E.graph || (m.has("gen") && (uint64_t)std::max(0.0, m.num("gen", -1)) != S->gen)) { E.pxStale++; return "\"ok\":false,\"stale\":true"; }
    const std::string s = m.str("e"); const char* p = s.c_str(); int n = 0, unk = 0;
    while (true) {
        while (*p == ' ' || *p == ',') p++;
        if (!*p) break;
        char* q = nullptr; const double x = std::strtod(p, &q); if (q == p) break; p = q;
        while (*p == ' ' || *p == ',') p++;
        const double v = std::strtod(p, &q); if (q == p) break; p = q;
        if (x >= 0 && x == std::floor(x) && x < (double)S->xsrc.size() && S->xsrc[(size_t)x] >= 0 && std::isfinite(v)) { S->ss[S->xsrc[(size_t)x]].x.store((float)v, std::memory_order_relaxed); n++; } else unk++;
    }
    E.pxVals += (uint64_t)n; E.pxUnknown += (uint64_t)unk;
    return "\"ok\":true,\"values\":" + std::to_string(n) + ",\"unknown\":" + std::to_string(unk);
}
static std::string pgStatus() {
    Eng::AutoSet* S = E.mgLast; int held = 0;
    if (S) for (auto& L : S->lanes) if (L.ent && L.ent->hold.load(std::memory_order_relaxed)) held++;
    return ",\"pg\":{\"on\":" + std::string(E.pgOn ? "true" : "false") + ",\"gen\":" + std::to_string(S ? S->gen : 0) + ",\"targets\":" + std::to_string(S ? S->lanes.size() : 0) + ",\"lanes\":" + std::to_string(S ? S->lanesWithPts : 0) +
           ",\"sources\":" + std::to_string(S ? S->src.size() : 0) + ",\"routes\":" + std::to_string(S ? S->routesN : 0) + ",\"controls\":" + std::to_string(S ? S->ctlN : 0) + ",\"idle\":" + (S && S->idle ? "true" : "false") +
           ",\"sets\":" + std::to_string(E.pgSets.load()) + ",\"held\":" + std::to_string(held) + ",\"heldQuanta\":" + std::to_string(E.mgHeldQ.load()) + ",\"standQuanta\":" + std::to_string(E.mgStandQ.load()) + ",\"noBase\":" + std::to_string(E.mgNoBase.load()) +
           ",\"px\":{\"in\":" + std::to_string(E.pxIn.load()) + ",\"values\":" + std::to_string(E.pxVals.load()) + ",\"unknown\":" + std::to_string(E.pxUnknown.load()) + ",\"stale\":" + std::to_string(E.pxStale.load()) + "}}";
}
// ---- end task VE7 ----
