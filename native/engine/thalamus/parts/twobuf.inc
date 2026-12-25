// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// task NB H26: the playback path's thread. Renders the playback nodes quantum by quantum ahead of the device, keeps the
// loop's wrap itself, applies its own nodes' knobs and automation, and copies each playback node's output into the slot.
// task NB (Next 2): while it plays, the thread joins the device's audio workgroup (macOS: real-time, scheduled with the device's
// I/O thread); it leaves when the song stops, rejoins on another device or when the system cancels the group. AL_NO_WORKGROUP=1 skips it.
static void tbPoolGroup(uint32_t dev, double periodSec);
static void tbWgLeave(WorkgroupJoin& wj) { tbPoolGroup(0, 0); if (!wj.joined) return; leaveDeviceWorkgroup(wj); E.wgLeaves++; E.wgJoined = false; E.wgDev = 0; }
static void tbWgJoin(WorkgroupJoin& wj, double periodSec) {
    static const bool off = std::getenv("AL_NO_WORKGROUP") && std::string(std::getenv("AL_NO_WORKGROUP")) == "1";
    tbWgLeave(wj);
    std::string why = off ? "off (AL_NO_WORKGROUP)" : "";
    if (!off) { if (joinDeviceWorkgroup(E.dev.load(), periodSec, wj, why)) { E.wgJoins++; E.wgJoined = true; E.wgDev = wj.dev; tbPoolGroup(wj.dev, periodSec); } else E.wgFails++; }
    E.wgRt = wj.realtime;
    std::lock_guard<std::mutex> l(E.wgM); E.wgWhy = why;
}
// the pool's threads: in the device's audio group while the song plays, out of it when it stops (each one does it itself, when woken)
static al::NodePool::Hooks tbPoolHooks() {
    struct St { WorkgroupJoin wj; int seen = 0; };
    auto st = std::make_shared<std::array<St, al::NodePool::MAXT>>();
    al::NodePool::Hooks h;
    h.tick = [st](int w) {
        St& s = (*st)[(size_t)w]; const int g = E.wgGen.load(std::memory_order_acquire); if (g == s.seen) return;
        s.seen = g; if (s.wj.joined) leaveDeviceWorkgroup(s.wj);
        const uint32_t dev = E.wgPoolDev.load(); std::string why; if (dev) joinDeviceWorkgroup(dev, E.wgPeriod.load(), s.wj, why);
    };
    h.end = [st](int w) { St& s = (*st)[(size_t)w]; if (s.wj.joined) leaveDeviceWorkgroup(s.wj); };
    return h;
}
static void tbPoolGroup(uint32_t dev, double periodSec) {
    if (!E.tbPool || (dev == 0 && E.wgPoolDev.load() == 0)) return;
    E.wgPeriod = periodSec; E.wgPoolDev = dev; E.wgGen.fetch_add(1, std::memory_order_release); E.tbPool->nudge();
}
static int tbMaxThreads() { const int s = E.tbThreads.load(); return s > 0 ? std::min(s, al::NodePool::MAXT) : al::autoThreads(); }
static void tbWorker() {
    std::vector<uint8_t> want(Eng::TBN, 0), clo(Eng::TBN, 0), live(Eng::TBN, 0);
    long long pos = 0; bool started = false, full = false; WorkgroupJoin wj; uint64_t wgTick = 0, run = 0; uint32_t pass = 1; float work = 0; int sortTick = 0; PartNow pn;
    while (E.tbThRun.load()) {
        const int st = E.tbState.load(std::memory_order_acquire);
        if (st == 3) { tbWgLeave(wj); E.autoWUse.store(nullptr); int x = 3; E.tbState.compare_exchange_strong(x, 1, std::memory_order_acq_rel); started = false; continue; }
        if (st != 2) { tbWgLeave(wj); started = false; E.tbAway.store(true, std::memory_order_release); E.tbSem.waitMs(20); continue; }
        E.tbAway.store(false, std::memory_order_seq_cst); if (E.tbState.load(std::memory_order_seq_cst) != 2) continue;   // woken by the start (hvoArm) and by a halt
        if (E.tbDrain.load(std::memory_order_acquire)) { E.tbDrainIdle.store(true, std::memory_order_release); std::this_thread::sleep_for(std::chrono::microseconds(100)); continue; }   // task SM
        if (E.tbState.load(std::memory_order_acquire) != 2) continue;   // task W2-C: the drain ended since the state was read: a swap may be at the graph
        BusGraph* g = E.graph;
        if (!g || E.tbK == 0) { std::this_thread::sleep_for(std::chrono::microseconds(500)); continue; }
        const int Q = g->quantum; const size_t N = std::min<size_t>(g->nodes.size(), Eng::TBN);
        const uint64_t rn = E.tbRuns.load(std::memory_order_relaxed);   // task W2-C: another run than the one it knows: a swap can be over while this thread naps, so the state alone does not tell
        if (!started || rn != run) { pos = E.tbStart.load(); pn = E.lvStart; pass = E.passStart.load(); std::fill(live.begin(), live.end(), (uint8_t)0); started = true; full = false; run = rn; tbWgJoin(wj, Q / std::max(1.0, (double)g->sr)); }
        else if (wj.joined && (++wgTick & 63) == 0 && (workgroupCancelled(wj) || wj.dev != E.dev.load())) { E.wgCancels++; tbWgJoin(wj, Q / std::max(1.0, (double)g->sr)); }
        const uint64_t w = E.tbW.load(std::memory_order_relaxed), r = E.tbR.load(std::memory_order_acquire);
        // the queue is full: sleep until a few slots are free, then render them in one go (fewer wake-ups; the queue stays at least 3/4 full)
        const uint64_t D = (uint64_t)E.tbD.load(std::memory_order_relaxed), batch = std::max<uint64_t>(1, std::min<uint64_t>(4, D / 4));
        if (w - r >= D) full = true; else if (w - r <= D - batch) full = false;
        if (full) {
            const uint64_t until = w - (D - batch);   // this many slots played
            E.tbNap.store(until + 1, std::memory_order_seq_cst);
            if (E.tbR.load(std::memory_order_seq_cst) < until && E.tbState.load(std::memory_order_seq_cst) == 2 && !E.tbDrain.load(std::memory_order_seq_cst)) E.tbSem.waitMs(5);
            E.tbNap.store(0, std::memory_order_seq_cst); continue;
        }
        const auto busy0 = std::chrono::steady_clock::now();
        const long long la = E.loopA.load(std::memory_order_relaxed), lb = E.loopB.load(std::memory_order_relaxed);
        partsTake(E.lvTbCfg); pn.pos = pos; partClock(pn, E.lvTbCfg, Q); const bool parts = pn.run();   // Live with parts
        if (parts) { pos = pn.pos; if (pn.cut >= 0) pass = ++E.passGen; }
        else if (la >= 0 && lb > la && pos >= lb) { g->seekSome((size_t)la, live.data(), 0, (long)pos); pos = la; pass = ++E.passGen; }
        for (size_t k = 0; k < N; k++) want[k] = (uint8_t)(E.tbDecl[k].load(std::memory_order_relaxed) | E.tbDyn[k].load(std::memory_order_relaxed));
        g->liveClosure(want.data(), clo.data());
        {   // a modulator that reads another track's sound or notes: both on one path (ModGraph::ties)
            Eng::AutoSet* S = E.autoW.load(std::memory_order_acquire); E.autoWUse.store(S);
            if (S && S == E.autoW.load(std::memory_order_acquire) && S->g == g)
                for (size_t p = 0; p <= S->ties.size(); p++) {
                    bool more = false;
                    for (auto& t : S->ties) if (t.first < (int)N && t.second < (int)N && (clo[t.first] || live[t.first]) && !clo[t.second]) { want[t.second] = 1; more = true; }
                    if (!more) break;
                    g->liveClosure(want.data(), clo.data());
                }
        }
        for (size_t k = 0; k < N; k++) live[k] |= clo[k];   // grows only, except a node the device's thread hands back here:
        if (E.tbRetAt.load(std::memory_order_acquire) == (long long)w) {   // task NB H26 step 3: its state is at this slot
            const int k = E.tbRetK.load(std::memory_order_relaxed); bool ok = k >= 0 && k < (int)N && live[k] && !clo[k];
            if (ok) for (auto& c : g->nodes[k].in) if (live[c.from]) { ok = false; break; }
            if (ok) for (auto& kk : g->nodes[k].keys) if (live[kk.second]) { ok = false; break; }
            if (ok) for (size_t n = 0; n < N && ok; n++) if (live[n]) for (auto& kk : g->nodes[n].keys) if (kk.second == k && g->nodes[n].keyPre(kk.first)) { ok = false; break; }   // a live sidechain listens before this one's fader
            if (ok) { live[k] = 0; E.tbRetOk.store((long long)w, std::memory_order_release); E.tbReturns++; }
        }
        if (parts) partsNodes(g, pn, E.lvTbCfg, live.data(), 0);
        applyParamsOwn(g, true, live.data());
        pvApplyOwn(g, true, live.data());   // task VE3
        mgTag = mgTagOf(run, w); mgStep = (uint32_t)std::max(1, (E.tbD.load(std::memory_order_relaxed) + 5) / 6); mgPlayed = (uint32_t)(E.tbR.load(std::memory_order_acquire) & 0xFFFFFFu);   // task VE8: this slot's values are reported when it plays
        stampPass(g, 2, live.data(), pass);
        {   // its own automation lanes (hazard pointer: the command thread frees a set only when this one has let it go)
            Eng::AutoSet* S = E.autoW.load(std::memory_order_acquire); E.autoWUse.store(S);
            if (S == E.autoW.load(std::memory_order_acquire) && S) applyAutoSet(S, g, pos, false, 2, live.data(), (double)(E.modQ.load(std::memory_order_relaxed) + (w - r)) * Q / g->sr, true, pass, &pn);   // task SLF: the slot plays w - r quanta from now
        }
        applyClips(g, pos, 2, live.data());   // task NB launch
        {   // as many threads as this song needs (see tbThreads)
            const float period = (float)(Q * 1e9 / g->sr); const int most = E.tbPool ? E.tbPool->threads() : 1;
            const int use = w - r < D / 2 ? most : std::min(most, 1 + (int)(work / (0.3f * period)));
            g->renderPlayback((size_t)pos, live.data(), E.tbPool.get(), use);
            float sum = 0; for (size_t k = 0; k < N; k++) if (!live[k]) sum += g->nodes[k].nsNow;
            work += (sum - work) * (sum > work ? 0.25f : 0.01f);
            E.tbUsed.store(use, std::memory_order_relaxed); E.tbWork.store(work / period, std::memory_order_relaxed);
            if (use > 1 && (sortTick++ & 127) == 0) g->sortJobs();
            if (E.dropReq.exchange(0, std::memory_order_relaxed)) {   // the queue ran dry: the track that costs the most
                int top = -1; for (size_t k = 0; k < N; k++) if (!live[k] && (top < 0 || g->nodes[k].ns > g->nodes[(size_t)top].ns)) top = (int)k;
                if (top >= 0) dropNote(top, g->nodes[(size_t)top].ns / period, work / period, false);
            }
        }
        { const uint32_t tk = E.mtTick.load(std::memory_order_acquire);   // 14 Dec 2026: its own tracks' display reports, once per meter period
          if (tk != E.drSeen2) { E.drSeen2 = tk; E.drN2.store(drCollect(g, (int)std::min<size_t>(N, Eng::MTN), E.dr2, true, live.data()), std::memory_order_relaxed); } }
        Eng::TbSlot& sl = E.tbQ[w % (uint64_t)E.tbK];
        sl.frame = pos; sl.n = Q; sl.pass = pass; sl.pn = pn; if (!parts && la >= 0 && lb > la && pos < lb && pos + Q > lb) sl.n = (int)(lb - pos);   // the loop's end, to the frame
        std::memcpy(sl.live.data(), live.data(), N);
        for (size_t k = 0; k < N; k++) if (!live[k]) { float* d = sl.data.data() + k * 2 * (size_t)Q; std::memcpy(d, g->nodes[k].oL.data(), sizeof(float) * Q); std::memcpy(d + Q, g->nodes[k].oR.data(), sizeof(float) * Q); }
        dfKeep(g, live.data(), sl);
        if (parts) { partWent(pn, Q); pos = pn.pos; } else pos += sl.n;
        E.tbBusyNs += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - busy0).count(); E.tbBusyFrames += (uint64_t)sl.n;
        E.tbW.store(w + 1, std::memory_order_release); E.tbQuanta++;
    }
    tbWgLeave(wj);
}
// the command thread: stop the playback path and wait until it has (the device's thread then owns every node)
static void tbHalt() {
    int x = 2; if (E.tbState.compare_exchange_strong(x, 3)) E.tbSem.post();
    for (int i = 0; E.tbState.load() == 3 && i < 40000; i++) std::this_thread::sleep_for(std::chrono::microseconds(50));
    if (!E.cbLive.empty()) std::fill(E.cbLive.begin(), E.cbLive.end(), (uint8_t)1);
}
// the command thread, with the device's thread off the graph and the playback path stopped: the queue for this graph
static void tbAlloc() {
    BusGraph* g = E.graph; E.tbK = 0; E.tbNodes = 0;
    if (E.tbOn.load() && (E.tbPool ? E.tbPool->threads() : 1) != tbMaxThreads()) {   // the setting changed (or the first song)
        for (int i = 0; E.tbThRun.load() && !E.tbAway.load(std::memory_order_acquire) && i < 4000; i++) { E.tbSem.post(); std::this_thread::sleep_for(std::chrono::microseconds(50)); }
        E.tbPool.reset(); if (tbMaxThreads() > 1) E.tbPool.reset(new al::NodePool(tbMaxThreads(), tbPoolHooks()));
    }
    if (!g || !E.tbOn.load() || g->nodes.size() > (size_t)Eng::TBN) { E.cbLive.assign(g ? g->nodes.size() : 0, 1); return; }
    const size_t N = g->nodes.size(); const int Q = g->quantum;
    const int dmax = std::max({2, (int)std::ceil(0.25 * g->sr / Q), 2 * hvoNeed(g, BUF_MAX)});   // up to 250 ms ahead, and twice the largest buffer
    E.tbD = E.tbDSet = std::max(2, std::min(dmax, (int)std::ceil(E.tbAheadMs.load() * g->sr / 1000.0 / Q)));
    if (E.tbQ.size() != (size_t)dmax + 1) E.tbQ.assign((size_t)dmax + 1, Eng::TbSlot());
    for (auto& sl : E.tbQ) { sl.live.assign(N, 0); sl.data.resize(N * 2 * (size_t)Q); sl.df.resize(2 * (size_t)Q); sl.dfId = 0; }   // task W2-C: not cleared: a slot is written before it is read
    E.cbLive.assign(N, 1); E.cbSrcL.assign(N, nullptr); E.cbSrcR.assign(N, nullptr);
    E.cuRing.assign((size_t)(dmax + 1) * 2 * (size_t)Q, 0.f); E.cuMask.assign(N, 0); E.cuSrcL.assign(N, nullptr); E.cuSrcR.assign(N, nullptr);
    E.cuK = -1; E.tbRetAt.store(-1); E.tbRetOk.store(-1);
    E.tbK = dmax + 1; E.tbNodes = (int)N; E.tbDefN = 0;
    for (int i = 0; i < Eng::TBN; i++) { E.tbDyn[i].store(0); E.tbLastNote[i] = 0; }
}
// the page's live tracks by id, against the playing graph (command thread)
static int tbResolveDecl() {
    BusGraph* g = E.graph; int n = 0;
    for (int i = 0; i < Eng::TBN; i++) E.tbDecl[i].store(0);
    if (!g) return 0;
    JValue v; std::string ids; { std::lock_guard<std::mutex> l(E.tbDeclM); ids = E.tbDeclIds; }
    std::string perr; if (!parseJson(ids, v, perr) || v.t != JValue::Array) return 0;
    for (auto& x : v.a) if (x.t == JValue::String) { const int k = g->find(x.str()); if (k >= 0 && k < Eng::TBN) { E.tbDecl[k].store(1); n++; } }
    return n;
}

// reduced latency: the app's tracks by id, against the playing graph (command thread): 1 = may be played, 2 = about to be
static int plResolve() {
    BusGraph* g = E.graph; int n = 0;
    uint8_t want[Eng::TBN] = {};
    if (g) {
        std::string ids[2]; { std::lock_guard<std::mutex> l(E.plM); ids[0] = E.plIds; ids[1] = E.plNow; }
        for (int w = 0; w < 2; w++) {
            JValue v; std::string perr; if (!parseJson(ids[w], v, perr) || v.t != JValue::Array) continue;
            for (auto& x : v.a) if (x.t == JValue::String) { const int k = g->find(x.str()); if (k >= 0 && k < Eng::TBN) { n += !want[k]; want[k] = (uint8_t)(w + 1); } }
        }
    }
    for (int i = 0; i < Eng::TBN; i++) E.plFlag[i].store(want[i], std::memory_order_relaxed);
    E.plN = n;
    return n;
}

// Takes the device's thread off every source and waits until it has left render (review C1). Sequentially
// consistent on both sides: either render saw source 0, or this sees inRender 1 and waits. No sleep guesses.
static void quiesce() {
    E.source = 0;
    for (int i = 0; E.inRender.load() && !E.inSpin.load() && i < 200000; i++) std::this_thread::sleep_for(std::chrono::microseconds(50));   // task SM: a waiting callback (inSpin) touches nothing
    tbHalt();   // task NB H26: and the playback path's thread off the graph
    E.pvEpoch.fetch_add(1);   // task VE3: both audio threads are off: whatever the caller changes in the graph now, the parameter table's found places are looked up again
}

// task NB, live knobs: {"cmd":"params","seq":N,"list":"[...]"} (the list as JSON text: commands are flat objects). Each entry:
// {"n":"<node id>"|"@master","k":"vol"|"pan"|"gain"(the master)|"fx"|"inst","v":<number>,"i":<the scene's fx index> (or "d":"<the device's id>"),"p":{...}}.
// Resolved here against the playing project, applied by the device's thread at its next callback. Unknown nodes or
// devices are named in the answer (the page then sends the whole project again).
static std::string queueParams(const std::string& list, uint64_t seq) {
    JValue a; std::string err;
    if (!parseJson(list, a, err) || a.t != JValue::Array) return "\"ok\":false,\"error\":" + jstr("params: " + (err.empty() ? std::string("not a list") : err));
    BusGraph* g = E.graph;
    if (!g) return "\"ok\":false,\"error\":\"no project\"";
    std::vector<Eng::ParMsg> q; std::string miss;
    for (auto& e : a.a) {
        Eng::ParMsg pm; pm.gen = E.gen; pm.seq = seq;
        const std::string id = e["n"].str(), k = e["k"].str();
        const bool mst = id == "@master";
        if (!mst) { pm.node = g->find(id); if (pm.node < 0) { miss += (miss.empty() ? "" : ",") + jstr(id); continue; } } else pm.node = -2;
        if (k == "vol" && !mst) { pm.kind = PK_VOL; pm.v = e["v"].num(1); }
        else if (k == "pan" && !mst) { pm.kind = PK_PAN; pm.v = std::max(-1.0, std::min(1.0, e["v"].num(0))); }
        else if ((k == "panl" || k == "panr") && !mst) { pm.kind = k == "panl" ? PK_PANL : PK_PANR; pm.v = e["v"].num(k == "panl" ? -1 : 1); }   // split stereo pan
        else if (k == "gain" && mst) { pm.kind = PK_MASTER; pm.v = e["v"].num(1); }
        else if (k == "fx") {
            const std::string d = e["d"].str(); const int i = (int)e["i"].num(-1), sl = fxSlot(g, pm.node, d, i);
            if (sl < 0 || e["p"].t != JValue::Object) { miss += (miss.empty() ? "" : ",") + jstr(id + " fx " + (d.empty() ? std::to_string(i) : d)); continue; }
            pm.kind = PK_FX; pm.slot = sl; pm.p = e["p"];
        }
        else if (k == "inst" && !mst && g->nodes[pm.node].inst && e["p"].t == JValue::Object) { pm.kind = PK_INST; pm.p = e["p"]; }
        else if (k == "send" && !mst) {   // task NB send lanes: {"n":"<return>","k":"send","from":"<track>","v":level}
            const int s = sendSlot(g, pm.node, e["from"].str()); const double v = e["v"].num(0);
            if (s < 0 || !std::isfinite(v)) { miss += (miss.empty() ? "" : ",") + jstr(id + " send " + e["from"].str()); continue; }
            pm.kind = PK_SEND; pm.slot = s; pm.v = std::max(0.0, std::min(4.0, v));
        }
        else { miss += (miss.empty() ? "" : ",") + jstr(id + " " + k); continue; }
        q.push_back(std::move(pm));
    }
    const size_t n = q.size();
    for (auto& x : q) dirtyMark(x.node, x.kind);
    parSend(q, seq);
    return "\"ok\":true,\"seq\":" + std::to_string(seq) + ",\"queued\":" + std::to_string(n) + ",\"missing\":[" + miss + "]";
}

// task NB, automation in the engine: {"cmd":"auto","list":"[...]"} replaces every lane. A lane:
// {"n":"<node id>"|"@master","k":"vol"|"pan"|"gain"|"fx"|"inst"|"send"(0.45: "n" the return, "from" the sending track),"i":<the scene's fx index> (or "d":"<the device's id>"),"key":"<knob>",
//  "pts":[beat,value,curve, ...] (values 0..1 as the page draws them, curve as the page's crvF), "map":[raw at 0, ..., raw at 1]
// (the knob's own scale sampled evenly: the page's spec.v, so the engine needs no table of scales)}.
