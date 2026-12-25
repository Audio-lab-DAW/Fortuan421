// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone.
// Live: the set list, one song after another without a gap (25 Dec 2026, docs/native-ui/set-list.md). The device's side: parts/bridge.inc.
//
//   setPrepare   the next song is loaded on a thread of its own, beside the song that plays, and its first second (from the part it
//                starts with) is rendered: the head. A command never waits for it.
//   the seam     the app sends the parts of the song that plays with a waiting part that says "stop" and has the next song's number.
//                Where it takes over, the device's thread starts the head: the same sample, whatever the loading took.
//   setTake      the app sees that (setState), and the next song's graph, which stands exactly where the head ends, takes the place of
//                the old one. The old one rings out beside it. This has a second of time and usually takes a twentieth of it.
//
// Loaded beside each other, two songs can't share one plug-in instance: a copy of the song that plays, with the same plug-ins, is
// refused ("clash"), and the app loads it the usual way at the seam.
enum { SET_NONE, SET_LOADING, SET_READY, SET_FAILED, SET_PLAYS, SET_TAKEN };
struct SetState { std::mutex m; int state = SET_NONE; uint32_t id = 0; std::string why; bool clash = false; double ms = 0; };
static SetState gSet; static std::atomic<uint64_t> gSetGen{0}; static std::thread gSetThread;   // gSetThread: under the command lock
static double gSetRate = 0;   // under gSet.m: what the head was made for
static const double kHeadSec = 1.0;

static void cbGone() { for (int i = 0; i < 4000 && E.inRender.load(); i++) std::this_thread::sleep_for(std::chrono::microseconds(50)); }   // a callback that saw a pointer has left
static void headFree() { SongHead* h = BRG.on.load(); if (h && !h->g && BRG.left() <= 0) { BRG.on.store(nullptr); cbGone(); delete h; } }
// a load or a second change of songs while the head still sounds: the graph stands still until it is over
static void headWait() {
    for (int i = 0; i < 4000 && E.playing.load() && E.isOpen.load() && (E.lvJoin || BRG.left() > 0) && BRG.on.load() && !BRG.on.load()->g; i++) std::this_thread::sleep_for(std::chrono::microseconds(500));
}
static void tailEnd() {   // the song before the one before stops ringing: 5 ms
    if (SongBridge::Tail* t = BRG.tail.load()) { t->hush = true; for (int i = 0; i < 60 && t->g1.load() > 0 && t->who.load() != 2; i++) std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    BRG.run = false; BRG.sem.post(); if (BRG.th.joinable()) BRG.th.join();
    if (SongBridge::Tail* t = BRG.tail.exchange(nullptr)) { cbGone(); delete t; }
}
static void setDrop() {   // command lock held
    gSetGen++;
    if (SongHead* h = BRG.armed.exchange(nullptr)) { cbGone(); delete h; }
    { std::lock_guard<std::mutex> l(gSet.m); if (gSet.state != SET_PLAYS) gSet.state = SET_NONE; }
#ifdef AL_WITH_VST3
    if (!gSetThread.joinable()) return;
    vst3AheadOver(false); vst3Sweep();
#endif
}
// the thread: "" = the head is made
static std::string headMake(SongHead& h, uint64_t gen) {
    const auto t0 = std::chrono::steady_clock::now(); al::npsg::quiet() = true; lvApart = true;
    h.g.reset(new BusGraph()); std::string err, miss; size_t frames = 0;
    SceneOpts o; o.lenient = true; o.sr = h.sr; o.quantum = 128; o.skipped = &h.skipped; o.cache = &h.files; o.taps = true;
    if (!loadScene(h.doc, *h.g, frames, {}, err, o)) return err.empty() ? "it could not be loaded" : err;
    BusGraph* g = h.g.get();
    h.as = resolveAuto(h.autoText, g, miss, err, nullptr); if (!h.as) return "auto: " + err;
    if (!partsParse(h.partsText, err, h.cfg, g, g->sr * 60.0 / g->ctx.lineBpm()) || !h.cfg.on) return "parts: " + err;
    const int Q = g->quantum, lat = g->sourceDelay(); const long long out = (long long)(kHeadSec * g->sr), all = (out + lat + Q - 1) / Q * Q;
    h.L.reserve((size_t)all); h.R.reserve((size_t)all); std::vector<float> l((size_t)Q), r((size_t)Q);
    PartNow& s = h.pn; h.cfg.turn = 1; g->seek((size_t)h.cfg.a); for (auto& n : g->nodes) n.partNext = BusNode::PART_PLACED;
    s.pos = h.cfg.a; s.seamFrom = s.seamTo = h.cfg.a; s.seamId = h.cfg.id; s.seamPass = 1; h.pass = ++E.passGen;
    for (long long n = 0; n < all; n += Q) {
        if (gSetGen.load() != gen) return "not wanted any more";
        partClock(s, h.cfg, Q); if (s.cut >= 0) h.pass = ++E.passGen;
        g->partNodes(s, h.cfg, nullptr, 0); stampPass(g, 0, nullptr, h.pass);
        applyAutoSet(h.as, g, s.pos, false, 0, nullptr, (double)s.tick / g->sr, true, h.pass, &s);
        g->renderQuantum((size_t)s.pos, l.data(), r.data()); partWent(s, Q); h.quanta++;
        const int from = (int)std::max(0LL, std::min<long long>(Q, lat - n)); for (int i = from; i < Q; i++) { h.L.push_back(l[(size_t)i]); h.R.push_back(r[(size_t)i]); }   // before `lat` nothing of the song has come out yet
    }
    h.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    return "";
}
static void setPrepare(const SceneDoc& doc, const std::string& autoText, const std::string& parts, uint32_t id) {   // command lock held
    setDrop(); headFree(); const uint64_t gen = gSetGen.load();
    auto h = std::make_shared<std::unique_ptr<SongHead>>(new SongHead()); SongHead& H = **h;
    H.id = id; H.sr = E.rate.load() > 0 ? E.rate.load() : 48000; H.doc = doc; H.autoText = autoText; H.partsText = parts; H.files = E.audioCache;
    { std::lock_guard<std::mutex> l(gSet.m); gSet.state = SET_LOADING; gSet.id = id; gSet.why.clear(); gSet.clash = false; gSet.ms = 0; gSetRate = H.sr; }
    auto before = std::make_shared<std::thread>(std::move(gSetThread));   // one at a time: two loads would share the plug-ins' list
    gSetThread = std::thread([h, before, gen] {
        if (before->joinable()) before->join();
        al::aj::lowPriority(); std::string why; bool clash = false;
        if (gSetGen.load() != gen) return;
#ifdef AL_WITH_VST3
        vst3Ahead(true);
#endif
        why = headMake(**h, gen);
#ifdef AL_WITH_VST3
        clash = vst3AheadClash(); vst3Ahead(false);
#endif
        if (clash) why = "it shares a plug-in with the song that plays";
        std::lock_guard<std::mutex> l(gSet.m); if (gSetGen.load() != gen) return;
        gSet.ms = (*h)->ms; gSet.why = why; gSet.clash = clash; gSet.state = why.empty() ? SET_READY : SET_FAILED;
        if (why.empty()) BRG.armed.store(h->release(), std::memory_order_release);
        else h->reset();
    });
}
static void tailBegin(BusGraph* old) {   // both audio threads off the graph; BRG's thread waits already
    std::unique_ptr<BusGraph> g(old); Eng::AutoSet* as = E.pvTab.load() ? nullptr : std::exchange(E.autoCur, nullptr);
    if (!old || !E.playing.load()) { delete as; return; }
    std::unique_ptr<SongBridge::Tail> t(new SongBridge::Tail()); const size_t Q = (size_t)old->quantum;
    t->as = as; t->pn = E.lvDev; t->cfg = E.lvDevCfg; t->cfg.next.id = 0; t->cfg.holds = 0; t->pn.rest = true; t->pass = E.passDev; t->quanta = E.modQ;
    t->qL = std::move(E.qL); t->qR = std::move(E.qR); t->qL.resize(Q); t->qR.resize(Q);
    old->played = nullptr; old->playedN = 0; old->lowWay = nullptr; old->timeCosts = false; old->monIn = nullptr; old->liveOnly = false;
    for (auto& n : old->nodes) {   // it is no track of the song on the screen any more
        n.specR.reset(); n.tapId = 0; n.monOn = false; n.watchK = -1;
        if (n.inst) for (int k = 0; k < 128; k++) if (n.liveHeld[k]) { n.liveHeld[k] = 0; n.nOff(0, k, old->quantum); }
    }
    E.liveHeldN = 0;
    t->g = std::move(g); if (E.qRead < E.qFill) SongBridge::put(*t, E.qRead, E.qFill);   // the rest of the quantum it was playing
    BRG.tail.store(t.release(), std::memory_order_release); BRG.open = true;
}
static void setJoin(SongHead& h) {   // the next song's clock and values are the playing ones; both audio threads are off
    std::string e; E.lvOn = false; E.lvText = h.partsText; partsSet(h.partsText, e); partsTake(E.lvDevCfg);
    E.lvDev = h.pn; E.lvDev.turn = E.lvDevCfg.turn; E.playFrame = std::max(0LL, h.pn.pos); E.lvDev.pos = E.playFrame; E.passDev = h.pass; E.modQ = h.quanta;
    for (int i = 0; i < Eng::TBN; i++) { E.lvHA[i] = 0; E.lvHB[i] = 0; }
    E.loopA = -1; E.loopB = -1; E.audioCache = std::move(h.files); E.lvJoin = true;
}
static std::string setTake(uint32_t id) {   // command lock held
    SongHead* h = BRG.on.load();
    if (!h || h->id != id || !h->g || BRG.started.load() != id) return "\"ok\":false,\"error\":\"it does not play yet\"";
    const long long left = BRG.left(); bounceYield(); frzCosts(); tailEnd();
    BRG.run = true; BRG.th = std::thread([] { BRG.work(); });
    std::string r; { E.loadBusy = true; r = loadSwap(std::move(h->g), h->doc, SC_LOAD, SceneKeep(), h->skipped, h->ms, h); E.loadBusy = false; }
    { std::lock_guard<std::mutex> l(gSet.m); gSet.state = SET_TAKEN; gSet.id = id; }
    return r + ",\"aheadMs\":" + jnum(std::round(left / h->sr * 1000)) + ",\"leftMs\":" + jnum(std::round(BRG.left() / h->sr * 1000));
}
static int setState(uint32_t& id, std::string& why, bool& clash) {
    std::lock_guard<std::mutex> l(gSet.m);
    if (gSet.state == SET_READY && BRG.started.load() == gSet.id && BRG.on.load()) gSet.state = SET_PLAYS;
    if (gSet.state == SET_READY && E.rate.load() > 0 && gSetRate != E.rate.load()) { gSet.state = SET_FAILED; gSet.why = "rate"; }   // the output runs at another rate since: made again
    id = gSet.id; why = gSet.why; clash = gSet.clash; return gSet.state;
}
static void setShutdown() { setDrop(); if (gSetThread.joinable()) gSetThread.join(); setDrop(); tailEnd(); if (SongHead* h = BRG.on.exchange(nullptr)) { cbGone(); delete h; } }
