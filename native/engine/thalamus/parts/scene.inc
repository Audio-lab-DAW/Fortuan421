// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// ---- task SM (the user, 8 Dec 2026: "the audio skips when you add a return track or an instrument track or an audio track ...
// all of this needs to be seamless"). A changed structure (a track added or removed, a device added, a clip edited) loads the
// whole project again. Before, the new graph started cold: every reverb and delay tail cut, every sounding note cut, the
// compressors' and limiters' gain reset, and the rest of the quantum that was playing dropped: a skip on every track.
// Now each track of the new graph whose instrument (or device chain) was built from the same settings as in the playing graph
// takes over the playing one (its voices, tails and gain state), with the knobs that differ sent as live values; the delay
// lines, the faders' glide and the master chain go on the same way; the frames already rendered are played out. The sound
// of a song that only gained a track is the same, sample for sample, as if nothing had been loaded. A track built from
// other settings starts fresh, as before.
struct StPlan { int ni = -1, oi = -1; bool inst = false, chain = false; };
struct StKept { int tracks = 0, insts = 0, chains = 0, ended = 0; bool master = false; };
static std::string stJ(const JValue& v) { std::string o; stSig(v, o); return o; }
// command thread, before the swap: which old node hands what to which new one (both graphs' build data only: never their state)
static bool stPlan(const BusGraph* old, const BusGraph* g, std::vector<StPlan>& plan, bool& master) {
    plan.clear(); master = false;
    if (!old || !g) return false;
    if (old->sr != g->sr || old->quantum != g->quantum || !old->tmW.empty() || !g->tmW.empty()) return false;
    if (old->ctx.bpm.base != g->ctx.bpm.base || old->ctx.beat0.base != g->ctx.beat0.base || old->ctx.taps != g->ctx.taps) return false;
    for (size_t i = 0; i < g->nodes.size(); i++) {
        const BusNode& n = g->nodes[i]; const int oi = old->find(n.id); if (oi < 0) continue;
        const BusNode& o = old->nodes[(size_t)oi]; if (o.kind != n.kind) continue;
        StPlan p; p.ni = (int)i; p.oi = oi;
        p.inst = o.inst && n.inst && !n.instSig.empty() && o.instSig == n.instSig && o.nx.empty() && n.nx.empty() && o.npLv.size() == n.npLv.size();
        p.chain = o.chain && n.chain && !n.chainSig.empty() && o.chainSig == n.chainSig && o.chain->size() == n.chain->size() && o.isSource() == n.isSource();
        plan.push_back(p);
    }
    master = old->masterChain && g->masterChain && !g->masterSig.empty() && old->masterSig == g->masterSig && old->masterChain->size() == g->masterChain->size();
    return true;
}
// a chain handed over: its devices get the new scene's knobs that differ from the ones they were made with (as live values)
static void stChainMsgs(Chain& kept, Chain& fresh, int node, std::vector<Eng::ParMsg>& msgs) {
    for (size_t k = 0; k < kept.size() && k < fresh.size(); k++) {
        ChainSlot& a = kept.slot(k); ChainSlot& b = fresh.slot(k);
        if (b.params.t == JValue::Object && stJ(a.params) != stJ(b.params)) { Eng::ParMsg m; m.node = node; m.kind = PK_FX; m.slot = (int)k; m.p = b.params; msgs.push_back(std::move(m)); }
        std::swap(a.params, b.params);   // the kept device now says what it was (re)set to
    }
}
// a delay line of the playing graph goes on in the new one: its sound and the delay heard now; it fades to the delay `d`
static void stLine(DelayRing& n, DelayRing& o, int d) {
    if (!n.cap() && !o.cap()) return;
    n = std::move(o); o = DelayRing(); n.grow(d);
}
static void stConns(const BusGraph* old, const BusGraph* g, std::vector<BusConn>& was, std::vector<BusConn>& now) {
    for (BusConn& c : now) for (BusConn& w : was)
        if (w.send == c.send && w.pre == c.pre && w.auxDev == c.auxDev && old->nodes[(size_t)w.from].id == g->nodes[(size_t)c.from].id) { stLine(c.dl, w.dl, c.late); break; }
}
// command thread, both graphs off every audio thread (quiesce), the new one already at frame P (seek)
static StKept stCarry(BusGraph* old, BusGraph* g, const std::vector<StPlan>& plan, bool master, long long P, const std::shared_ptr<BusGraph>& ghost, std::vector<Eng::ParMsg>& msgs) {
    StKept k; const int Q = g->quantum;
    for (const StPlan& p : plan) {
        BusNode& n = g->nodes[(size_t)p.ni]; BusNode& o = old->nodes[(size_t)p.oi];
        n.volNow = o.volNow; n.panNow = o.panNow; n.fresh = o.fresh; n.monG = o.monG;   // the faders glide on from where they are
        if (p.chain) {
            stChainMsgs(*o.chain, *n.chain, p.ni, msgs);
            n.chainHold = o.chainHold ? o.chainHold : std::static_pointer_cast<void>(ghost); o.chainHold.reset();
            std::swap(n.chain, o.chain); k.chains++;
            for (size_t q = 0; q < n.chain->size(); q++) { Processor& pr = n.chain->slot(q).dev->proc(); pr.keyL = nullptr; pr.keyR = nullptr; }   // the old graph's sidechain sound; this graph sets its own each quantum
        }
        if (p.inst) {
            std::swap(n.inst, o.inst); std::swap(n.npLv, o.npLv); n.npAge = o.npAge;
            std::memcpy(n.npMainP, o.npMainP, sizeof n.npMainP); std::memcpy(n.liveHeld, o.liveHeld, sizeof n.liveHeld);
            if (p.chain) { std::swap(n.chs, o.chs); std::swap(n.noteBus, o.noteBus); }
            else { bool held = o.chs.nq > 0; for (auto& h : o.chs.held) if (h.n) held = true; if (held) n.inst->allNotesOff(0); }   // another chain: the chord's notes cannot be followed
            if (!p.chain && (n.noteBus || o.noteBus)) {   // a note device came, went or moved: what it played ends, held keys go through the new ones
                n.inst->allNotesOff(0); for (int q = 0; q < 128; q++) if (n.liveHeld[q]) n.nOn(0, q, 0.8, -1, Q, g->sr);
            }
            // the instrument's knobs as the new scene has them (the numbers and on/off ones; the rest is the same, see instSig)
            JValue d; d.t = JValue::Object;
            for (auto& kv : n.instCfg.o) {
                if (kv.second.t != JValue::Number && kv.second.t != JValue::Bool) continue;
                const JValue* ov = o.instCfg.get(kv.first);
                if (!ov || ov->t != kv.second.t || (kv.second.t == JValue::Number ? ov->n != kv.second.n : ov->b != kv.second.b)) d.o.push_back(kv);
            }
            if (!d.o.empty()) { Eng::ParMsg m; m.node = p.ni; m.kind = PK_INST; m.p = std::move(d); msgs.push_back(std::move(m)); }
            // a note sounding now (from the old clips) that the new clips do not hold the same way ends here, so nothing hangs
            // (the launch's rule, BusGraph::swapClips); one they still hold sounds on and ends at its note off
            if (!n.instByp) {
                const size_t e0 = BusGraph::firstAt(o.notes, (long)P);
                for (size_t i = 0; i < e0; i++) { const NoteEv& e = o.notes[i]; if (e.on != 1 || e.len <= 0 || e.frame + e.len < (long)P) continue;
                    if (!BusGraph::holds(n.notes, e, (long)P) && !n.liveHeld[e.pitch & 127]) { n.nOff(0, e.pitch, Q); k.ended++; } }
            }
            k.insts++;
        }
        // the delay lines: what they hold is what this track just played. A line that was not there before starts from no delay
        // and fades to its new one, so a look-ahead device added while the song plays makes no gap on the other tracks
        stLine(n.dl, o.dl, n.delay); stLine(n.headDl, o.headDl, n.head);
        for (size_t q = 0; q < n.keys.size(); q++) for (size_t j = 0; j < o.keys.size(); j++)
            if (n.keys[q].first == o.keys[j].first && g->nodes[(size_t)n.keys[q].second].id == old->nodes[(size_t)o.keys[j].second].id) { stLine(n.keyLines[q].dl, o.keyLines[j].dl, n.keyLines[q].late); break; }
        stConns(old, g, o.in, n.in);
        if (p.inst || p.chain) k.tracks++;
    }
    stConns(old, g, old->masterIn, g->masterIn);
    g->eachLine([](DelayRing&, int) {});   // the key lines that came along get their blocks
    g->masterNow = old->masterNow; g->fresh = old->fresh;
    if (master) {
        stChainMsgs(*old->masterChain, *g->masterChain, -2, msgs);
        g->masterHold = old->masterHold ? old->masterHold : std::static_pointer_cast<void>(ghost); old->masterHold.reset();
        std::swap(g->masterChain, old->masterChain); k.master = true;
    }
    return k;
}
// command thread, before quiesce: the playback path plays out what it rendered ahead (see tbDrain); at most aheadMs + 150 ms
static void stDrain() {
    if (E.tbState.load() != 2) return;
    E.tbDrainIdle = false; E.tbDrain = true;
    const auto t0 = std::chrono::steady_clock::now(); const double lim = std::min(450.0, E.tbAheadMs.load() + 150.0);
    while (E.tbState.load() == 2 && std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() < lim)
        std::this_thread::sleep_for(std::chrono::microseconds(200));
    E.tbDrain = false; E.tbDrainIdle = false;
}
// ---- end task SM (carry) ----

// task NB, the bridge: loads a scene at the device's rate (on the command thread), then swaps it in with the device's
// thread off the graph; the new graph continues at the old one's position. Answers what was loaded and left out.
static void bounceYield();   // parts/bounce.inc
static std::string loadProject(const std::string& path) {
    bounceYield();   // task W1-E: a background measurement of the song as it was stops
    E.loadBusy = true; struct LB { ~LB() { E.loadBusy = false; } } lbGuard;   // task NB, item 6
    auto t0 = std::chrono::steady_clock::now();
    std::unique_ptr<BusGraph> g(new BusGraph());
    std::vector<std::string> skipped; std::string err; size_t frames = 0;
#ifdef AL_WITH_VST3
    vst3BeginLoad();
#endif
    SceneOpts o; o.lenient = true; o.sr = E.rate.load() > 0 ? E.rate.load() : 48000; o.quantum = 128; o.skipped = &skipped; o.cache = &E.audioCache;
    o.taps = true;   // task NB FX run 47: the analysis devices of the playing project report (an export's do not)
    if (!loadScene(path, *g, frames, {}, err, o)) return "\"ok\":false,\"error\":" + jstr(err);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    size_t devs = g->masterChain ? g->masterChain->size() : 0, insts = 0, aclips = 0;
    for (auto& n : g->nodes) { devs += n.chain ? n.chain->size() : 0; insts += n.inst ? 1 : 0; aclips += n.aclips.size(); }
    const int lat = g->sourceDelay(); const double sr = g->sr; const size_t nodes = g->nodes.size();
    // task NB, automation: the lanes against the new graph. task VE7: a project whose graph came by 'pgraph' gets the table of the
    // last 'pmap' built again for the new graph (the same handles, found by name), so its lanes and modulation play on through the
    // reload; the editor's next pmap and pgraph replace both.
    std::string amiss, aerr, pmiss, perr; int pok = 0; std::unique_ptr<ParamTable> NT;
    if (E.pgOn && !E.pmapText.empty()) NT = pmapBuild(E.pmapText, E.pmapGen, g.get(), pmiss, pok, perr);
    Eng::AutoSet* AS = E.pgOn ? resolveGraph(E.pgText, g.get(), NT.get(), amiss, aerr) : resolveAuto(E.autoText, g.get(), amiss, aerr);
    const int was = E.source.load();
    // task SM: everything that needs only the new graph is done before the device's thread is taken off (the swap is short)
    for (auto& n : g->nodes) n.specR = al::eqs::attach("trk:" + n.id);   // task RST-A: the tracks' live spectra (written only while shown)
    std::shared_ptr<al::eqs::Ring> mrs = E.mrSpec ? nullptr : al::eqs::attach("trk:@master");
    g->costsInit();   // task NB costs: the live graph times its nodes and devices
    std::string mIds = "["; std::vector<std::vector<std::string>> mDi; std::vector<std::string> mDii;   // task NB, meters: which node is which slot
    for (auto& n : g->nodes) if (n.inst) n.tapId = NoteTap::hash(n.id);
    for (size_t i = 0; i < g->nodes.size() && i < (size_t)Eng::MTN; i++) { mIds += (i ? "," : "") + jstr(g->nodes[i].id); mDi.push_back(g->nodes[i].slotIds); mDii.push_back(g->nodes[i].inst ? g->nodes[i].id : std::string()); }   // task PW 3, NB 0.79
    std::vector<StPlan> stP; bool stM = false; const bool stOk = E.playing.load() && stPlan(E.graph, g.get(), stP, stM);   // task SM: only while the song plays (stopped, a reload starts clean as before)
    stDrain();   // task SM: the frames rendered ahead are played out first
    E.stSwap = true; struct SW { ~SW() { E.stSwap = false; } } swGuard;   // task SM: a callback in the swap waits for it
    quiesce();
    const auto tq = std::chrono::steady_clock::now();
    if (mrs) E.mrSpec = mrs;   // task RST-A: the device's thread is off here
    BusGraph* old = E.graph;
    std::shared_ptr<BusGraph> ghost(old);   // task SM: kept (emptied) while a chain it made plays on; else let go below
    const long long pf = E.playFrame.load();
    g->seek((size_t)std::max(0LL, pf));
    // task SM: the rest of the quantum that is playing was made by the old graph at the same frames: it is played out, not dropped
    if (!stOk || E.qL.size() != (size_t)g->quantum || E.qR.size() != (size_t)g->quantum) { E.qL.assign(g->quantum, 0.f); E.qR.assign(g->quantum, 0.f); E.qRead = E.qFill = 0; }
    std::vector<Eng::ParMsg> stMsgs; StKept kept;
    if (stOk && old) kept = stCarry(old, g.get(), stP, stM, pf, ghost, stMsgs);
    {   // task W2-F: the MIDI clock follows the new song's tempo changes
        std::unique_ptr<al::sync::BeatMap> bm;
        if (g->tmW.size() > 1) { bm.reset(new al::sync::BeatMap()); bm->w = g->tmW; bm->b = g->tmB; bm->end = g->tmT.back() / g->ctx.lineBpm(); }
        NPS.publish(std::move(bm));
    }
    E.devLatDone = E.devLatSeq.load();   // task NB 0.91: the new graph counts every device's latency as it stands now
    E.graph = g.release(); E.projPath = path; E.loads++; E.graphLead = (double)lat;   // task NB, recording: takes are placed without the lead
    { std::lock_guard<std::mutex> cl(E.clipM); for (auto& o : E.clipQ) if (o->state == 0) { o->state = 2; E.clipDropped++; } E.clipPend.store(0); }   // task NB launch: the new project has its clips
    { std::lock_guard<std::mutex> pl(E.parM); E.gen++; for (auto& m : E.parQ) if (m.seq > E.parDone) E.parDone = m.seq; E.parQ.clear();   // the new project has every value already
      for (auto& m : stMsgs) { m.gen = E.gen; m.seq = 0; E.parQ.push_back(std::move(m)); } }   // task SM: but a device or instrument handed over gets the knobs that differ
    if (AS && E.mgLast) AS->carryFrom(*E.mgLast, false);   // task VE7: the sources go on where they were (targets are found again by the editor's next graph)
    E.drN2.store(0, std::memory_order_relaxed);
    { ParamTable* ot = E.pvTab.exchange(nullptr); pvMtWait(); delete ot; } E.pvOld.clear();   // task VE3: both audio threads are off (quiesce); task VE8: the meter thread let go: the old graph's tables go; the editor sends 'pmap' with the project
    if (NT) E.pvTab.store(NT.release());   // task VE7: the rebuilt table of a 'pgraph' project
    mgFlags(nullptr, AS); E.mgLast = AS;
    { std::lock_guard<std::mutex> l(E.mtIdM); E.mtIds = mIds + "]"; E.mtGen = E.gen; E.drIds.swap(mDi); E.diIds.swap(mDii); }
    { std::map<std::string, const void*> sp; for (auto& nd : E.graph->nodes) sp[nd.id] = &nd; al::sptap::bind(std::move(sp)); }   // the app's analyser finds its tracks in the new graph
    E.autoW.store(nullptr); delete E.autoDefer; E.autoDefer = nullptr;   // task NB H26: the playback thread is off too (quiesce)
    delete E.autoNext.exchange(nullptr); delete E.autoOld.exchange(nullptr); delete E.autoCur; E.autoCur = AS; E.autoW.store(AS); E.autoLanes = AS ? (int)AS->lanes.size() : 0;   // the device's thread is off (quiesce)
    E.graph->played = E.plFlag; E.graph->playedN = Eng::TBN; plResolve();   // task NB H29, the played-track rule
    tbAlloc(); tbResolveDecl();   // task NB H26
    E.tbRearm = E.playing.load() && E.tbOn.load() && E.tbK > 0;   // task HVO: the playback path runs again from the next callback
    E.source = 4; E.stSwap = false;
    const double swapUs = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - tq).count();   // task SM: how long the device's thread was off
    (void)was;
    if (old) { old->nodes.clear(); old->masterChain.reset(); old->masterHold.reset(); }   // task SM: the ghost keeps only its RenderContext
    ghost.reset();
    std::string plug = "";
#ifdef AL_WITH_VST3
    const int freed = vst3Sweep();
    plug = ",\"plugins\":" + vst3TakeLog() + ",\"pluginsFreed\":" + std::to_string(freed);
    E.plugKeep = vst3Count() > 0;   // task NB RL1: every instance left after the sweep is in this project
#endif
    std::string sk = "["; for (size_t i = 0; i < skipped.size(); i++) sk += (i ? "," : "") + jstr(skipped[i]); sk += "]";
    return "\"ok\":true,\"nodes\":" + std::to_string(nodes) + ",\"devices\":" + std::to_string(devs) + ",\"instruments\":" + std::to_string(insts) +
           ",\"audioClips\":" + std::to_string(aclips) + ",\"rate\":" + jnum(sr) + ",\"latencyFrames\":" + std::to_string(lat) + ",\"loadMs\":" + jnum(ms) + ",\"skipped\":" + sk + plug +
           ",\"kept\":{\"tracks\":" + std::to_string(kept.tracks) + ",\"instruments\":" + std::to_string(kept.insts) + ",\"chains\":" + std::to_string(kept.chains) +
           ",\"master\":" + tf(kept.master) + ",\"notesEnded\":" + std::to_string(kept.ended) + ",\"knobs\":" + std::to_string(stMsgs.size()) + "},\"swapUs\":" + jnum(std::round(swapUs)) +
           ",\"drains\":" + std::to_string(E.tbDrains.load()) + ",\"swapWaits\":" + std::to_string(E.stWaits.load()) + ",\"swapGaps\":" + std::to_string(E.stGaps.load());   // task SM
}
static bool numArg(const Msg& m, const char* k, double lo, double hi, bool whole, double& out, std::string& err);
static double framesPerBeat() { BusGraph* g = E.graph; const double bpm = g ? g->ctx.lineBpm() : 120; return (g ? g->sr : E.rate.load()) * 60.0 / bpm; }

