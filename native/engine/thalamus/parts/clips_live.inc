// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// task NB launch (alengine 0.56): the waiting clips of the nodes this thread renders, before the quantum at frame P.
// mode 0: every node (one path); 1: the device's thread on the two paths (its live nodes); 2: the playback thread (live: its mask)
static void applyClips(BusGraph* g, long long P, int mode, const uint8_t* live) {
    if (E.clipPend.load(std::memory_order_acquire) == 0) return;
    std::unique_lock<std::mutex> l(E.clipM, std::try_to_lock);
    if (!l.owns_lock()) return;
    int pend = 0;
    for (auto& up : E.clipQ) {
        Eng::ClipSwap& c = *up; if (c.state) continue;
        if (!g || c.gen != E.gen || c.node < 0 || c.node >= (int)g->nodes.size()) { c.state = 2; E.clipDropped++; continue; }
        const bool mine = mode == 0 ? true : mode == 1 ? (cbOwns(c.node) && c.node != E.cuK) : !(live && live[c.node]);   // a node catching up (H26 step 3) waits
        if (!mine) { pend++; continue; }
        // task SPB (22 Dec 2026): the new list starts at 'at', so the old one plays on until the quantum that holds it (before, a clip
        // launched for the next bar silenced the track until then). A point past the loop's end never comes: at once, as before.
        const long long lb = E.loopB.load(std::memory_order_relaxed), la = E.loopA.load(std::memory_order_relaxed);
        const long long at = g->placeOf(c.node, (long)P) + std::max(0, g->nodes[c.node].partOn ? g->nodes[c.node].cutN : 0);   // reduced latency: the track's own song runs a little behind
        if (c.at >= at + g->quantum && !(la >= 0 && lb > la && P < lb && c.at >= lb)) { pend++; continue; }
        if (!c.frz) g->frzThaw(c.node, true, E.playing.load());   // background freeze: other clips than the recorded ones
        const int ended = BusGraph::swapClips(g->nodes[c.node], c.hasNotes ? &c.notes : nullptr, c.hasAc ? &c.ac : nullptr, (long)at, g->quantum, g->sr, c.hasNotes ? &c.cenv : nullptr, c.at, E.playing.load());
        if (c.at >= 0 && P > c.at) E.clipLate++;
        E.clipEnded += (uint64_t)ended; E.clipApplied++; c.state = 1;
    }
    E.clipPend.store(pend, std::memory_order_release);
}
// the command: read the track's clips (command thread), queue them; done and dropped swaps are freed here
static void bounceYield();   // parts/bounce.inc
// a track's new clips for the swap, from a scene's node; not empty: why it cannot be swapped (the graph has to be made again)
static std::string clipsRead(BusGraph* g, int k, const JValue& v, const std::string& dir, Eng::ClipSwap& c) {
    const BusNode& nd = g->nodes[(size_t)k]; std::string err; c.node = k;
    if (!nd.nx.empty()) return "the track plays slides or pressure lanes";
    const double fpb = g->sr * 60.0 / g->ctx.lineBpm();
    if (v["clips"].t == JValue::Array) {
        if (!nd.inst) return "the track has no instrument here";
        std::vector<SceneNpX> npX;
        sceneClipNotes(v["clips"], fpb, !nd.noteBus, c.notes, &npX, &c.cenv, g->sr, !nd.slide.k.empty() || v["slide"].t == JValue::Object);   // task NB 1.25
        if (!npX.empty()) return "the clips have slides or pressure";
        BusGraph::sortNotes(c.notes); c.hasNotes = true;
    }
    if (v["aclips"].t == JValue::Array) {
        if (nd.inst || nd.hasSrc) return "the track is not an audio clip track here";
        if (nd.ara) return "the track's clips play through an ARA plug-in (send the project again)";   // task ARA stage 2
        SceneOpts o; o.lenient = false; o.sr = g->sr; o.cache = &E.audioCache;
        if (!sceneAudioClips(v["aclips"], g->sr, fpb, dir, o, c.ac, err)) return err.empty() ? "an audio clip could not be read" : err;
        c.hasAc = true;
        if (!nd.wasSource && !c.ac.empty()) return "the track had no audio clips (its graph place may differ)";
    }
    if (!c.hasNotes && !c.hasAc) return "no clips";
    return "";
}
static void clipsQueue(std::unique_ptr<Eng::ClipSwap> c) {
    const int k = c->node;
    std::lock_guard<std::mutex> l(E.clipM);   // the render threads only try this lock
    c->gen = E.gen;
    for (auto& o : E.clipQ) if (o->state == 0 && o->node == k) { o->state = 2; E.clipDropped++; }   // a newer list for the same track wins
    E.clipQ.erase(std::remove_if(E.clipQ.begin(), E.clipQ.end(), [](const std::unique_ptr<Eng::ClipSwap>& o) { return o->state != 0; }), E.clipQ.end());
    E.clipQ.push_back(std::move(c));
    int pend = 0; for (auto& o : E.clipQ) if (o->state == 0) pend++;
    E.clipPend.store(pend, std::memory_order_release);
}
static std::string clipsCmd(const Msg& m) {
    BusGraph* g = E.graph;
    auto refuse = [](const std::string& why) { E.clipRefused++; return "\"ok\":false,\"reload\":true,\"error\":" + jstr(why); };
    if (!g || E.source.load() != 4) return refuse("no project");
    bounceYield();   // task W1-E
    if (exportInWay()) return refuse("exporting");
    const int k = g->find(m.str("n")); if (k < 0) return refuse("no track " + m.str("n"));
    JValue v; std::string err; if (!parseJson(m.str("node"), v, err)) return refuse("node: " + err);
    std::unique_ptr<Eng::ClipSwap> c(new Eng::ClipSwap());
    const std::string why = clipsRead(g, k, v, E.doc.dir, *c); if (!why.empty()) return refuse(why);
    c->at = m.has("at") ? (long long)std::llround(m.num("at") * g->sr * 60.0 / g->ctx.lineBpm()) : -1;
    const size_t notes = c->notes.size(), ac = c->ac.size();
    if ((size_t)k < E.doc.nodes.size()) {   // task W2-C: the scene that plays has them from now on, so the next edit leaves this launch alone
        auto n = std::make_shared<JValue>(); n->t = JValue::Object;
        for (auto& kv : E.doc.nodes[(size_t)k]->o) n->o.push_back({kv.first, kv.first == "clips" && c->hasNotes ? v["clips"] : kv.first == "aclips" && c->hasAc ? v["aclips"] : kv.second});
        E.doc.nodes[(size_t)k] = g->nodes[(size_t)k].src = n;
    }
    clipsQueue(std::move(c));
    E.clipIn++;
    return "\"ok\":true,\"notes\":" + std::to_string(notes) + ",\"audioClips\":" + std::to_string(ac);
}
static std::string clipsStatus() {
    return ",\"launch\":{\"in\":" + std::to_string(E.clipIn.load()) + ",\"applied\":" + std::to_string(E.clipApplied.load()) + ",\"waiting\":" + std::to_string(E.clipPend.load()) +
           ",\"late\":" + std::to_string(E.clipLate.load()) + ",\"ended\":" + std::to_string(E.clipEnded.load()) + ",\"dropped\":" + std::to_string(E.clipDropped.load()) + ",\"refused\":" + std::to_string(E.clipRefused.load()) + "}";
}

static void applyAuto(BusGraph* g, long long frame);   // task NB, automation in the engine (below)
static bool applyAutoStand(BusGraph* g, long long frame);   // task VE7
static inline Eng::AutoSet* mgTakeNext();

// task NB, live notes: the queued keys and controllers into the playing (or standing) project, on the device's thread
enum { LV_ON, LV_OFF, LV_CC, LV_BEND, LV_PRESS, LV_PANIC, LV_MON, LV_MOFF, LV_MBEND, LV_MPRESS, LV_MSLIDE };   // task NP 23: LV_M*, live MPE
static void applyLiveOne(BusGraph* g, int ni, const Eng::LiveEv& e, int64_t now);
static void applyLive(BusGraph* g) {
    uint64_t r = E.lvR.load(std::memory_order_relaxed); const uint64_t w = E.lvW.load(std::memory_order_acquire);
    if (r == w) return;
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    for (; r < w; r++) {
        const Eng::LiveEv& e = E.liveQ[r % Eng::LIVEN];
        int ni = -1;
        if (g) for (size_t i = 0; i < g->nodes.size(); i++) if (std::strcmp(g->nodes[i].id.c_str(), e.id) == 0) { ni = (int)i; break; }
        if (ni < 0 || !g->nodes[ni].inst) { E.liveUnknown++; continue; }
        if (ni < Eng::TBN) E.tbLastNote[ni] = now;
        // task NB H26: a key for a track on the playback path takes it to the live path; the key waits for the hand-over
        bool waitsBefore = false; for (int d = 0; d < E.tbDefN; d++) if (std::strcmp(E.tbDef[d].id, e.id) == 0) { waitsBefore = true; break; }
        if (!cbOwns(ni) || waitsBefore) {
            if (ni < Eng::TBN) E.tbDyn[ni].store(1, std::memory_order_relaxed);
            if (E.tbDefN < 256) { E.tbDef[E.tbDefN++] = e; E.tbDeferred++; } else E.liveDropped++;
            continue;
        }
        applyLiveOne(g, ni, e, now);
    }
    E.lvR.store(r, std::memory_order_release);
    if (E.liveHeldN < 0) E.liveHeldN = 0;
}
// task NB H26: the waiting keys whose track is now on the live path (device's thread, after each new slot)
static void applyLiveDeferred(BusGraph* g) {
    if (!E.tbDefN || !g) return;
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    int k = 0;
    for (int d = 0; d < E.tbDefN; d++) {
        const Eng::LiveEv e = E.tbDef[d]; int ni = -1;
        for (size_t i = 0; i < g->nodes.size(); i++) if (std::strcmp(g->nodes[i].id.c_str(), e.id) == 0) { ni = (int)i; break; }
        bool earlier = false; for (int j = 0; j < k; j++) if (std::strcmp(E.tbDef[j].id, e.id) == 0) { earlier = true; break; }
        if (ni >= 0 && cbOwns(ni) && !earlier) applyLiveOne(g, ni, e, now);
        else if (ni >= 0) E.tbDef[k++] = e;
    }
    E.tbDefN = k;
}
static void applyLiveOne(BusGraph* g, int ni, const Eng::LiveEv& e, int64_t now) {
    g->frzThaw(ni, true, E.playing.load());   // background freeze: a key
    if ((e.kind == LV_ON || e.kind == LV_MON) && E.lvDev.on) g->nodes[ni].partLow = true;   // Live with parts: with its next quantum (BusGraph::partNode)
    else if ((e.kind == LV_ON || e.kind == LV_MON) && E.playing.load() && !g->liveOnly && !g->isLow(ni) && g->lowWanted(ni, false)) g->lowEngage(ni, (long)E.playFrame.load());   // reduced latency: from its first key on
    {
        const uint64_t us = (uint64_t)std::max<int64_t>(0, (now - e.ns) / 1000);
        E.liveWaitSumUs += us; if (us > E.liveWaitMaxUs.load(std::memory_order_relaxed)) E.liveWaitMaxUs.store(us, std::memory_order_relaxed);
        BusNode& nd = g->nodes[ni]; inst::Instrument& I = *nd.inst;
        const int p = std::max(0, std::min(127, e.a));   // (task NP 23: the LV_M* kinds read e.a themselves)
        switch (e.kind) {
            // task NB FX run 48: keys go through the track's Chord device too (nOn/nOff, bus_graph.h)
            case LV_ON: nd.liveOns++; nd.liveLast = (uint8_t)(p & 127); if (nd.liveHeld[p]) nd.nOff(0, p, g->quantum); else E.liveHeldN++; nd.liveHeld[p] = 1; nd.nOn(0, p, std::max(0.01f, std::min(1.f, e.v)), -1, g->quantum, g->sr); break;
            case LV_OFF: if (nd.liveHeld[p]) { nd.liveHeld[p] = 0; E.liveHeldN--; } nd.nOff(0, p, g->quantum); break;
            case LV_CC: I.ctl(1, p, std::max(0.f, std::min(1.f, e.v))); for (auto& x : nd.npLv) x.inst->ctl(1, p, std::max(0.f, std::min(1.f, e.v))); break;   // task NP 23: the live lanes take the mod wheel too
            // task NP 23: live MPE (e.a = pitch | channel << 8)
            case LV_MON: nd.liveOns++; nd.liveLast = (uint8_t)(e.a & 127); if (nd.npOn(e.a >> 8, e.a & 127, std::max(0.01f, std::min(1.f, e.v)), g->quantum, g->sr)) E.liveHeldN++; break;
            case LV_MOFF: if (nd.npOff(e.a >> 8, g->quantum)) E.liveHeldN--; break;
            case LV_MBEND: nd.npBend(e.a >> 8, e.v); break;
            case LV_MPRESS: nd.npPress(e.a >> 8, e.v); break;
            case LV_MSLIDE: nd.npSlide(e.a >> 8, e.v); break;
            case LV_BEND: I.ctl(2, 0, std::max(-1.f, std::min(1.f, e.v))); break;
            // a track with a Pressure modulator: the pressure moves what that says and not the vibrato as well (a plug-in keeps hearing it)
            case LV_PRESS: { const float v = std::max(0.f, std::min(1.f, e.v)); nd.livePress = v;
                bool taken = false; if (Eng::AutoSet* S = E.autoCur; S && S->g == g && !I.shared()) for (auto& s : S->src) taken = taken || (s.type == ModGraph::PRESS && s.node == ni);
                I.ctl(3, 0, taken ? 0 : v); break; }
            default: E.liveHeldN -= nd.npClear();   // task NP 23
                for (int k = 0; k < 128; k++) if (nd.liveHeld[k]) { nd.liveHeld[k] = 0; E.liveHeldN--; } I.allNotesOff(0); nd.livePress = 0; nd.chordClear(); I.ctl(2, 0, 0); I.ctl(1, 1, 0); I.ctl(3, 0, 0); break;
        }
        E.liveApplied++;
    }
    if (E.liveHeldN < 0) E.liveHeldN = 0;
    E.liveIdle = (long long)(E.rate.load() * 10);   // ten seconds of tail after the last key
}
// task NB, live notes: the command thread's side ({"cmd":"live","n":"<track id>","t":"on"|"off"|"cc"|"bend"|"press"|"panic",
// "p":pitch or controller number,"v":velocity or value}); answered only when it carries "req" (the page sends without)
static std::string queueLive(const Msg& m) {
    static const char* kinds[] = {"on", "off", "cc", "bend", "press", "panic"};
    const std::string t = m.str("t"), id = m.str("n");
    int k = -1; for (int i = 0; i < 6; i++) if (t == kinds[i]) k = i;
    if (k < 0) return "\"ok\":false,\"error\":\"t must be on, off, cc, bend, press or panic\"";
    if (id.empty() || id.size() >= sizeof(Eng::LiveEv::id)) return "\"ok\":false,\"error\":\"n must name a track\"";
    const uint64_t w = E.lvW.load(std::memory_order_relaxed);
    if (w - E.lvR.load(std::memory_order_acquire) >= Eng::LIVEN) { E.liveDropped++; return "\"ok\":false,\"error\":\"too many live events\""; }
    Eng::LiveEv& e = E.liveQ[w % Eng::LIVEN];
    std::memcpy(e.id, id.c_str(), id.size() + 1); e.kind = k; e.a = (int)m.num("p", 60); e.v = (float)m.num("v", k == LV_ON ? 0.8 : 0);
    e.ns = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    E.liveLastNs.store(steadyNs(), std::memory_order_relaxed); E.lvW.store(w + 1, std::memory_order_release); E.liveIn++;
    return "\"ok\":true";
}
// task NP 23 (alengine 0.77): live MPE, the command thread's side ({"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press"|"slide",
// "c":channel,"p":pitch,"v":value}); into the live queue as LV_M* (e.a = pitch | channel << 8), answered only with "req"
static std::string queueMpe(const Msg& m) {
    static const char* kinds[] = {"on", "off", "bend", "press", "slide"};
    const std::string t = m.str("t"), id = m.str("n");
    int k = -1; for (int i = 0; i < 5; i++) if (t == kinds[i]) k = i;
    if (k < 0) return "\"ok\":false,\"error\":\"t must be on, off, bend, press or slide\"";
    if (id.empty() || id.size() >= sizeof(Eng::LiveEv::id)) return "\"ok\":false,\"error\":\"n must name a track\"";
    const double c = m.num("c", -1), p = m.num("p", 60), v = m.num("v", k == 0 ? 0.8 : 0);
    if (!std::isfinite(c) || c < 0 || c > 15) return "\"ok\":false,\"error\":\"c is the channel, 0 to 15\"";
    if (!std::isfinite(p) || !std::isfinite(v)) return "\"ok\":false,\"error\":\"p and v must be numbers\"";
    const uint64_t w = E.lvW.load(std::memory_order_relaxed);
    if (w - E.lvR.load(std::memory_order_acquire) >= Eng::LIVEN) { E.liveDropped++; return "\"ok\":false,\"error\":\"too many live events\""; }
    Eng::LiveEv& e = E.liveQ[w % Eng::LIVEN];
    std::memcpy(e.id, id.c_str(), id.size() + 1); e.kind = LV_MON + k;
    e.a = std::max(0, std::min(127, (int)std::lround(p))) | ((int)c << 8);
    e.v = (float)(k == 2 ? std::max(-48.0, std::min(48.0, v)) : std::max(0.0, std::min(1.0, v)));
    e.ns = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    E.liveLastNs.store(steadyNs(), std::memory_order_relaxed); E.lvW.store(w + 1, std::memory_order_release); E.liveIn++;
    return "\"ok\":true";
}
// task NB, item 6 (the user's report: one 30 ms block in 15 s): a block that took over half the buffer's time is noted with
// what was going on: knobs applied (1), automation set (2), live notes (4), a plug-in state read or write or a window
// opening (8), a project load (16). status: "slow":[{"us","budgetUs","why":[...],"agoMs"}]
// a dropout (task CORES): which track took the longest then; the meter thread tells the app
static void dropNote(int node, float share, float all, bool live) {
    E.dropGen.store(E.gen, std::memory_order_relaxed); E.dropLoad.store(share, std::memory_order_relaxed); E.dropAll.store(all, std::memory_order_relaxed);
    E.dropLive.store(live, std::memory_order_relaxed); E.dropNode.store(node, std::memory_order_relaxed); E.dropN.fetch_add(1, std::memory_order_release);
}
static void slowNote(std::chrono::steady_clock::time_point t0, int frames, uint64_t pa0, uint64_t as0, uint64_t lv0) {
    const auto t1 = std::chrono::steady_clock::now();
    const double us = std::chrono::duration<double, std::micro>(t1 - t0).count(), budget = frames * 1e6 / std::max(1.0, E.rate.load());
    if (us <= budget * 0.5) return;
    if (us > budget && E.playing.load(std::memory_order_relaxed) && E.graph) {   // a dropout on this thread: the live track that costs the most
        BusGraph* g = E.graph; int top = -1; float all = 0;
        for (size_t k = 0; k < g->nodes.size(); k++) { const float v = g->nodes[k].nsLive; if (k < E.cbLive.size() && !E.cbLive[k]) continue; all += v; if (top < 0 || v > g->nodes[(size_t)top].nsLive) top = (int)k; }
        const float period = (float)(g->quantum * 1e9 / std::max(1.0, g->sr));
        if (top >= 0) dropNote(top, g->nodes[(size_t)top].nsLive / period, all / period, true);
    }
    uint32_t why = 0;
    if (E.parApplied.load(std::memory_order_relaxed) != pa0) why |= 1;
    if (E.autoSets.load(std::memory_order_relaxed) != as0) why |= 2;
    if (E.liveApplied.load(std::memory_order_relaxed) != lv0) why |= 4;
#ifdef AL_WITH_VST3
    if (vst3Busy.load(std::memory_order_relaxed) > 0) why |= 8;
#endif
    if (E.loadBusy.load(std::memory_order_relaxed)) why |= 16;
    const uint64_t n = E.slowN.load(std::memory_order_relaxed); Eng::Slow& x = E.slow[n % 8];
    x.us = (uint32_t)us; x.budgetUs = (uint32_t)budget; x.why = why;
    x.atMs = (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(t1.time_since_epoch()).count();
    E.slowN.store(n + 1, std::memory_order_release);
}
static std::string slowJson() {
    static const char* names[] = {"knobs", "automation", "live notes", "plug-in state or window", "project load"};
    const uint64_t n = E.slowN.load(std::memory_order_acquire);
    const int64_t now = (int64_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    std::string s = "\"slowBlocks\":" + std::to_string(n) + ",\"slow\":[";
    for (uint64_t i = n > 8 ? n - 8 : 0, k = 0; i < n; i++, k++) {
        const Eng::Slow& x = E.slow[i % 8]; std::string w = "["; bool f = true;
        for (int b = 0; b < 5; b++) if (x.why.load() & (1u << b)) { w += (f ? "" : ",") + jstr(names[b]); f = false; }
        s += (k ? "," : "") + std::string("{\"us\":") + std::to_string(x.us.load()) + ",\"budgetUs\":" + std::to_string(x.budgetUs.load()) + ",\"why\":" + w + "],\"agoMs\":" + std::to_string(now - x.atMs.load()) + "}";
    }
    return s + "]";
}
