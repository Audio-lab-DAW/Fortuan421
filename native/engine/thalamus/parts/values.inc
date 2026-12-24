// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// ---- task VE3 (alengine 1.42): the parameter table. Values by handle, read by the audio thread that owns the node ----
// task VE8 (alengine 1.46): the slot a pass renders for, on the thread that renders ahead (see mgOut); 0 = the quantum about to play
static thread_local uint32_t mgTag = 0, mgStep = 1, mgPlayed = 0xFFFFFFFFu;
static inline uint32_t mgTagOf(uint64_t run, uint64_t slot) { return (uint32_t)(run % 255 + 1) << 24 | (uint32_t)(slot & 0xFFFFFFu); }
// one new value into the sound (the audio thread that owns x's node). The same places 'params' writes; an effect's or an
// instrument's number goes in where it is kept (found once per entry, looked up again after the graph was touched)
static void pvSet(BusGraph* g, ParamTable::Ent& x, double v, uint64_t ep) {
    if (x.kind == PK_MASTER) { g->master = (float)v; return; }
    if (x.kind == PK_CTL) return;   // task VE7: a control's value lives in the modulation graph
    const bool mst = x.node == -2;
    if (!mst && (x.node < 0 || x.node >= (int)g->nodes.size())) return;
    if (x.kind == PK_FX) {
        Chain* c = mst ? g->masterChain.get() : g->nodes[x.node].chain.get();
        if (!c || x.slot < 0 || x.slot >= (int)c->size()) return;
        ChainSlot& s = c->slot((size_t)x.slot); Processor& pr = s.dev->proc();
        if (x.epoch != ep || !pr.numAt(x.idx, x.key)) { x.idx = pr.numIdx(x.key); x.epoch = ep; }
        if (x.idx < 0) {   // the device's settings do not hold the key yet: its own merge adds it (the one case that may allocate, counted)
            x.obj.o[0].second.n = v; pr.set(x.obj); E.pvSlow.fetch_add(1, std::memory_order_relaxed);
        } else if (x.ramp && s.rampAdd(x.idx, pr.numGet(x.idx), v)) { E.pvRamps.fetch_add(1, std::memory_order_relaxed); return; }   // Chain::process takes it with the block
        else pr.setNum(x.idx, v);
        if (!mst) devLatCheck(g, x.node);
        return;
    }
    if (mst) return;
    BusNode& nd = g->nodes[x.node];
    if (x.kind == PK_VOL) nd.vol = (float)v;
    else if (x.kind == PK_PAN) nd.pan = (float)std::max(-1.0, std::min(1.0, v));
    else if (x.kind == PK_PANL) nd.panL = BusGraph::splitAt(v);
    else if (x.kind == PK_PANR) nd.panR = BusGraph::splitAt(v);
    else if (x.kind == PK_SEND) { if (x.slot >= 0 && x.slot < (int)nd.in.size()) nd.in[x.slot].level = (float)std::max(0.0, std::min(4.0, v)); }
    else if (x.kind == PK_INST && nd.inst) {
        if (x.epoch != ep || !x.ref) { x.ref = nd.inst->numRef(x.key, x.lo, x.hi); x.epoch = ep; }
        if (x.ref) nd.inst->setRef(x.ref, x.lo, x.hi, x.key, v);
        else { nd.inst->set(x.key, v); E.pvSlow.fetch_add(1, std::memory_order_relaxed); }   // a key outside params(), or its first number
    }
}
// each path takes the new values of its own nodes (as applyParamsOwn); the master is the device's thread's.
// task VE7: a value for a target of the modulation graph is only taken (ParamTable::take keeps it as the entry's `cur`): the
// graph's value law puts base + modulation into the sound at this quantum (applyAutoSet), so the hand never fights a lane or
// an LFO. Every other value goes into the sound here, as before.
static int pvTake(ParamTable* T, BusGraph* g, int s, uint64_t ep, int& direct) {
    return T->take(s, [&](ParamTable::Ent& x, double v, float b) {
        if (x.tgt.load(std::memory_order_relaxed)) return;
        if (x.node >= 0 && (x.kind == PK_FX || x.kind == PK_INST) && x.node < (int)g->nodes.size() && g->nodes[(size_t)x.node].frzM) g->frzThaw(x.node, true, E.playing.load());   // background freeze
        pvSet(g, x, v, ep); x.outNow(b); direct++;
    });
}
static void pvApplyOwn(BusGraph* g, bool playbackPath, const uint8_t* live) {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!T || !g || T->graph != g || T->nodes != (int)g->nodes.size()) return;
    const uint64_t ep = E.pvEpoch.load(std::memory_order_acquire); int n = 0, direct = 0;
    for (int s : T->used) {
        const bool master = s == T->nodes;
        const bool mine = playbackPath ? (!master && !live[s]) : (master || cbOwns(s));
        if (!mine) continue;
        n += pvTake(T, g, s, ep, direct);
    }
    if (n) { E.pvApplied.fetch_add((uint64_t)n, std::memory_order_relaxed); E.parApplied.fetch_add((uint64_t)n, std::memory_order_relaxed); }
    if (direct) E.autoDirty = true;   // as 'params': a value put straight into the sound; a lane without a handle on the same knob takes it back at the next quantum
}
// {"cmd":"pmap","gen":G,"list":"[...]"} (the list as JSON text: commands are flat objects). Each entry: {"h":<handle>,"n":"<node id>"|"@master",
// "k":"vol"|"pan"|"gain"|"fx"|"inst"|"send"|"control","i":<the scene's fx index>,"key":"<knob>","from":"<sending track>","map":[raw at 0 .. raw at 1],
// "ramp":1}. Replaces the table. Handles that do not resolve are listed in "missing" (the editor then uses 'params' for them, or
// sends the project). "control" (task VE7): a macro, on the track "n" whose audio thread computes it; "vst3" handles come with task VE12.
// The table for a list against a graph (command thread; also an export's own table and a reloaded project's). null: err says why.
static std::unique_ptr<ParamTable> pmapBuild(const std::string& list, uint64_t gen, BusGraph* g, std::string& miss, int& okN, std::string& err) {
    JValue a;
    if (!parseJson(list, a, err) || a.t != JValue::Array) { err = "pmap: " + (err.empty() ? std::string("not a list") : err); return nullptr; }
    int top = -1;
    for (auto& e : a.a) { const double h = e["h"].num(-1); if (!(h >= 0) || h > 65535 || h != std::floor(h)) { err = "h must be a whole number, 0 to 65535"; return nullptr; } top = std::max(top, (int)h); }
    std::unique_ptr<ParamTable> T(new ParamTable(top + 1, (int)g->nodes.size()));
    T->gen = gen; T->graph = g; okN = 0;
    for (auto& e : a.a) {
        const int h = (int)e["h"].num(-1); ParamTable::Ent& x = T->e[h];
        auto bad = [&]() { x.kind = ParamTable::NONE; miss += (miss.empty() ? "" : ",") + std::to_string(h); };
        if (x.kind != ParamTable::NONE) { okN--; bad(); continue; }   // a handle given twice names nothing
        const std::string id = e["n"].str(), k = e["k"].str(); const bool mst = id == "@master";
        if (!mst) { x.node = g->find(id); if (x.node < 0) { bad(); continue; } } else x.node = -2;
        x.key = e["key"].str(); x.ramp = e["ramp"].num(0) != 0 || e["ramp"].b;
        const JValue& M = e["map"]; bool fin = true;
        if (M.t == JValue::Array) for (auto& q : M.a) { x.map.push_back(q.num(NAN)); if (!std::isfinite(x.map.back())) fin = false; }
        if (!fin || x.map.size() == 1) { bad(); continue; }
        if (k == "vol" && !mst) x.kind = PK_VOL;
        else if (k == "pan" && !mst) x.kind = PK_PAN;
        else if (k == "panl" && !mst) x.kind = PK_PANL;
        else if (k == "panr" && !mst) x.kind = PK_PANR;
        else if (k == "gain" && mst) x.kind = PK_MASTER;
        else if (k == "fx" && !x.key.empty()) {
            const std::vector<int>& mp = mst ? g->masterFxMap : g->nodes[x.node].fxMap; const int i = (int)e["i"].num(-1);
            if (i < 0 || i >= (int)mp.size() || mp[i] < 0) { bad(); continue; }
            x.kind = PK_FX; x.slot = mp[i];
            x.obj.t = JValue::Object; JValue num; num.t = JValue::Number; num.n = 0; x.obj.o.push_back({x.key, num});
        }
        else if (k == "inst" && !mst && !x.key.empty() && g->nodes[x.node].inst) x.kind = PK_INST;
        else if (k == "send" && !mst) { const int sl = sendSlot(g, x.node, e["from"].str()); if (sl < 0) { bad(); continue; } x.kind = PK_SEND; x.slot = sl; }
        else if (k == "control") x.kind = PK_CTL;   // task VE7: a macro; its value is in the modulation graph
        else { bad(); continue; }
        okN++;
    }
    T->index();
    return T;
}
static Eng::AutoSet* resolveAuto(const std::string& list, const BusGraph* g, std::string& miss, std::string& err, ParamTable* T = nullptr);
static void mgInstall(Eng::AutoSet* S);
static std::string pmapCmd(const Msg& m) {
    BusGraph* g = E.graph;
    if (!g) return "\"ok\":false,\"error\":\"no project\"";
    if (E.pvOld.size() >= 64) return "\"ok\":false,\"reload\":true,\"error\":\"too many maps since the project was sent\"";
    std::string miss, err; int okN = 0;
    std::unique_ptr<ParamTable> T = pmapBuild(m.str("list"), (uint64_t)std::max(0.0, m.num("gen", 0)), g, miss, okN, err);
    if (!T) return "\"ok\":false,\"error\":" + jstr(err);
    const int n = T->n; const uint64_t gen = T->gen;
    // task VE7: lanes that came by 'auto' find their handles in the new table (the hand's base and hold then count for them). A
    // graph that came by 'pgraph' names handles of its own generation: it plays on against the table it was made for until the
    // editor sends the new generation's 'pgraph'.
    Eng::AutoSet* relink = nullptr;
    if (!E.pgOn && !E.autoText.empty() && E.autoText != "[]") { std::string am, ae; relink = resolveAuto(E.autoText, g, am, ae, T.get()); }
    E.pmapText = m.str("list"); E.pmapGen = gen;
    ParamTable* old = E.pvTab.exchange(T.release(), std::memory_order_acq_rel);
    if (old) E.pvOld.emplace_back(old);   // an audio thread may still be in it: freed at the next project load
    if (relink) mgInstall(relink);
    E.pvMaps++;
    return "\"ok\":true,\"gen\":" + std::to_string(gen) + ",\"handles\":" + std::to_string(n) + ",\"resolved\":" + std::to_string(std::max(0, okN)) + ",\"missing\":[" + miss + "]";
}
// {"cmd":"pv","gen":G,"e":"h base raw h base raw ..."} (numbers with spaces between them: no JSON to read for a knob; raw "-" =
// the value is the handle's map at base). Fire and forget: answered only when it carries "req". Stale or unknown ones are counted.
static void pvPost(ParamTable* T, const std::string& s, int& n, int& unk, int& badN) {
    const char* p = s.c_str();
    auto skip = [&]() { while (*p == ' ' || *p == ',') p++; };
    while (true) {
        skip(); if (!*p) break;
        char* q = nullptr; const double h = std::strtod(p, &q); if (q == p) { badN++; break; } p = q; skip();
        const double b = std::strtod(p, &q); if (q == p) { badN++; break; } p = q; skip();
        double r = 0; bool hr = false;
        if (*p == '-' && (p[1] == ' ' || p[1] == ',' || !p[1])) p++;
        else { r = std::strtod(p, &q); if (q == p) { badN++; break; } p = q; hr = true; }
        if (!std::isfinite(b) || (hr && !std::isfinite(r)) || !(h >= 0) || h != std::floor(h) || h > 65535) { badN++; continue; }
        const int hi = (int)h;
        if (!hr && T->ok(hi) && T->e[hi].map.size() < 2 && T->e[hi].kind != PK_CTL) { badN++; continue; }   // neither a raw value nor a map to read it from (a control is its base)
        if (T->post(hi, (float)std::max(0.0, std::min(1.0, b)), r, hr)) { n++; if (T->graph == E.graph) dirtyMark(T->e[hi].node, T->e[hi].kind); } else unk++;
    }
}
static std::string pvCmd(const Msg& m) {
    E.pvIn++;
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!T || T->graph != E.graph || (uint64_t)std::max(0.0, m.num("gen", -1)) != T->gen || !m.has("gen")) { E.pvStale++; return "\"ok\":false,\"stale\":true"; }
    int n = 0, unk = 0, badN = 0;
    pvPost(T, m.str("e"), n, unk, badN);
    E.pvVals += (uint64_t)n; E.pvUnknown += (uint64_t)unk; E.pvBad += (uint64_t)badN;
    return "\"ok\":true,\"values\":" + std::to_string(n) + ",\"unknown\":" + std::to_string(unk) + ",\"bad\":" + std::to_string(badN);
}
// {"cmd":"ph","gen":G,"h":h,"on":0|1}: the hand took or let go of a parameter (status pv.held). The modulation graph's value law reads it
// (task VE7): while it is on, the parameter's lane does not apply and the hand's value is the base.
static std::string phCmd(const Msg& m) {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    if (!T || T->graph != E.graph || !m.has("gen") || (uint64_t)std::max(0.0, m.num("gen", -1)) != T->gen) { E.pvStale++; return "\"ok\":false,\"stale\":true"; }
    const double h = m.num("h", -1);
    if (!(h >= 0) || h != std::floor(h) || !T->setHold((int)h, m.num("on", 0) != 0 || m.flag("on"))) { E.pvUnknown++; return "\"ok\":false,\"unknown\":true"; }
    E.pvHolds++;
    return "\"ok\":true";
}
static std::string pvStatus() {
    ParamTable* T = E.pvTab.load(std::memory_order_acquire); int held = 0, res = 0;
    if (T) for (int h = 0; h < T->n; h++) { if (T->ok(h)) res++; if (T->e[h].hold.load(std::memory_order_relaxed)) held++; }
    return ",\"pv\":{\"gen\":" + std::to_string(T ? T->gen : 0) + ",\"handles\":" + std::to_string(T ? T->n : 0) + ",\"resolved\":" + std::to_string(res) + ",\"maps\":" + std::to_string(E.pvMaps.load()) +
           ",\"in\":" + std::to_string(E.pvIn.load()) + ",\"values\":" + std::to_string(E.pvVals.load()) + ",\"applied\":" + std::to_string(E.pvApplied.load()) + ",\"stale\":" + std::to_string(E.pvStale.load()) +
           ",\"unknown\":" + std::to_string(E.pvUnknown.load()) + ",\"bad\":" + std::to_string(E.pvBad.load()) + ",\"slow\":" + std::to_string(E.pvSlow.load()) + ",\"ramps\":" + std::to_string(E.pvRamps.load()) +
           ",\"holds\":" + std::to_string(E.pvHolds.load()) + ",\"held\":" + std::to_string(held) + "}" +
           ",\"pvr\":{\"sub\":" + tf(E.pvSub.load()) + ",\"lines\":" + std::to_string(E.pvrLines.load()) + ",\"values\":" + std::to_string(E.pvrVals.load()) +
           ",\"bytes\":" + std::to_string(E.pvrBytes.load()) + ",\"maxBytes\":" + std::to_string(E.pvrMaxBytes.load()) + ",\"ahead\":" + std::to_string(E.pvrAhead.load()) +
           ",\"full\":" + std::to_string(E.pvrFull.load()) + ",\"us\":" + std::to_string(E.pvrUs.load()) + "}";   // task VE8
}
// ---- end task VE3 ----

// ---- task VE8 (alengine 1.46): the engine reports the values ----
// {"cmd":"pvsub","on":true|false,"all":true|false}: the editor wants the values that sound (on) and, with "all", every one once
// more at the next report (after it redrew). Off by default: an editor that does not ask gets no "pv" (an older page, the lab).
static std::string pvsubCmd(const Msg& m) {
    const bool on = m.has("on") ? (m.flag("on") || m.num("on", 0) != 0) : true;
    E.pvSub.store(on); if (on && (m.flag("all") || m.num("all", 0) != 0)) E.pvSubAll.store(true);
    return std::string("\"ok\":true,\"sub\":") + tf(on);
}
// The meter thread's part, about 30 times a second: ',"pv":[G,h,q,h,q,...],"pvf":F' for every target of the modulation graph
// (a lane, a modulator or a macro drives it) whose sounding value moved by more than 1/2048 since it was last reported. q is the
// value (0..1) times 4095, rounded; G the handle table's generation; F the device's play frame the values belong to. A value made
// ahead of the sound (the two buffers) is reported when its slot plays (ParamTable::Ent::sounding). Nothing for a handle that is
// not a target (its value is the editor's own). No lock: the table is held by the hazard pointer pvMtUse.
struct PvRep { const ParamTable* T = nullptr; uint64_t gen = UINT64_MAX; std::vector<int> q; std::vector<uint32_t> t; };
static std::string pvReport(PvRep& R) {
    if (!E.pvSub.load(std::memory_order_relaxed)) { R.T = nullptr; return std::string(); }
    const auto t0 = std::chrono::steady_clock::now();
    ParamTable* T = E.pvTab.load(std::memory_order_acquire);
    E.pvMtUse.store(T);
    if (!T || T != E.pvTab.load()) { E.pvMtUse.store(nullptr); return std::string(); }
    const bool all = E.pvSubAll.exchange(false);
    if (T != R.T || T->gen != R.gen || all) { R.T = T; R.gen = T->gen; R.q.assign((size_t)T->n, -1); R.t.assign((size_t)T->n, 0); if (all) E.pvrFull++; }
    const int st = E.tbState.load(std::memory_order_acquire); const bool ahead = st == 2;
    const uint32_t run = (uint32_t)(E.tbRuns.load(std::memory_order_relaxed) % 255 + 1), played = (uint32_t)(E.tbR.load(std::memory_order_acquire) & 0xFFFFFFu);
    const long long pf = E.playFrame.load(std::memory_order_relaxed);
    std::string o; int n = 0;
    for (int h = 0; h < T->n; h++) {
        const ParamTable::Ent& x = T->e[h];
        if (!x.tgt.load(std::memory_order_relaxed) || !T->ok(h)) continue;
        float v; uint32_t tg = 0;
        if (!x.sounding(v, run, played, ahead, &tg)) { E.pvrAhead++; continue; }
        if (ParamTable::Ent::olderThan(tg, R.t[(size_t)h])) { E.pvrAhead++; continue; }   // never step back to an older slot's value
        R.t[(size_t)h] = tg;
        if (!std::isfinite(v)) continue;
        const int q = (int)std::lrint(std::max(0.f, std::min(1.f, v)) * 4095.f);
        int& last = R.q[(size_t)h];
        if (last >= 0 && std::abs(q - last) < 2) continue;   // 2/4095 = more than 1/2048 apart
        last = q; n++;
        o += "," + std::to_string(h) + "," + std::to_string(q);
    }
    E.pvMtUse.store(nullptr);
    if (n) { o = ",\"pv\":[" + std::to_string(R.gen) + o + "],\"pvf\":" + std::to_string(pf); E.pvrLines++; E.pvrVals += (uint64_t)n; E.pvrBytes += o.size(); if (o.size() > E.pvrMaxBytes.load()) E.pvrMaxBytes = o.size(); }
    E.pvrUs += (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
    return o;
}
// a project load or the end: no table goes while the meter thread reads it (it holds one for microseconds)
static void pvMtWait() { for (int i = 0; E.pvMtUse.load() && i < 20000; i++) std::this_thread::sleep_for(std::chrono::microseconds(50)); }
// ---- end task VE8 ----

