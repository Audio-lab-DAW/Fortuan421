// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// task NB, the bridge: the project on the device's thread, quantum by quantum (128 frames) through a small buffer
// task NB, input monitoring (alengine 0.17): which nodes listen to the input now (device's thread, every callback).
// 'in' always; 'auto' (tape style) when the track is armed and the transport stands or records, so playback plays the take
// An instrument that played what it heard stops listening: like after a key it is rendered for ten more seconds, so that its last
// note ends and rings out, and what listened says that it is over (before, with the transport standing, it stood still in mid-note).
static void monRing(const BusNode& nd, int k) {
    if (!nd.monOn || !nd.inst) return;
    if (k < Eng::TBN) E.tbLastNote[k] = steadyNs();
    E.liveIdle = (long long)(E.rate.load() * 10);
}
static void monApply(BusGraph* g) {
    if (!g) { E.monLive.store(false, std::memory_order_relaxed); return; }
    const uint32_t gen = E.monGen.load(std::memory_order_acquire);
    if (gen != E.monSeen || (const void*)g != E.monGraph) {
        E.monSeen = gen; E.monGraph = g;
        for (size_t k = 0; k < g->nodes.size(); k++) if (cbOwns((int)k)) { monRing(g->nodes[k], (int)k); g->nodes[k].monOn = false; }
        const int b = (int)(gen & 1); E.monMapN = std::min(E.monCnt[b], 64);
        for (int i = 0; i < E.monMapN; i++) { E.monMap[i] = -1; for (size_t k = 0; k < g->nodes.size(); k++) if (g->nodes[k].id == E.monCfg[b][i].id) { E.monMap[i] = (int)k; break; } }
        E.monAck.store(gen, std::memory_order_release);
    }
    const bool play = E.playing.load(std::memory_order_relaxed), rec = play && E.recArmed.load(std::memory_order_relaxed), in = E.monCh.load(std::memory_order_relaxed) > 0;
    bool any = false; const int b = (int)(E.monSeen & 1);
    for (int i = 0; i < E.monMapN; i++) {
        const int k = E.monMap[i]; if (k < 0 || k >= (int)g->nodes.size()) continue;
        const Eng::MonSlot& m = E.monCfg[b][i]; BusNode& nd = g->nodes[k];
        const bool on = in && (m.mode == 1 || m.mode == 3 || (m.mode == 2 && m.armed && (!play || rec)));   // task NP 25: 3 = "add"
        if (k < Eng::TBN && (on || m.armed)) E.tbDyn[k].store(1, std::memory_order_relaxed);   // task NB H26: armed or listening: the live path
        if (!cbOwns(k)) continue;
        if (!on) monRing(nd, k);
        nd.monOn = on; nd.monC0 = m.c0; nd.monC1 = m.c1;
        if (on) { nd.monAdd = m.mode == 3; nd.monGain = m.gain; }   // task NP 25 (kept while fading out)
        any = any || nd.monOn || nd.monG > 0.f;
    }
    E.monLive.store(any, std::memory_order_relaxed);
    if (!any) { E.monR.store(E.monW.load(std::memory_order_acquire), std::memory_order_release); E.monPrimed = false; }   // nobody listens: the input passes by
}
// one quantum of input for the listening tracks (device's thread)
static void monFetch(BusGraph* g) {
    if (!E.monLive.load(std::memory_order_relaxed)) { g->monIn = nullptr; return; }
    const int Q = std::min(g->quantum, 4096), M = Eng::MONS, mg = E.monMargin.load(std::memory_order_relaxed);
    const uint64_t w = E.monW.load(std::memory_order_acquire); uint64_t r = E.monR.load(std::memory_order_relaxed);
    float* d = E.monBuf.data(); g->monIn = d; g->monCh = E.monCh.load(std::memory_order_relaxed); g->monStride = M;
    if (!E.monPrimed) { if (w - r >= (uint64_t)mg) { r = w - (uint64_t)mg; E.monPrimed = true; } }       // start with the margin in hand
    else if (w - r > (uint64_t)(2 * mg + 2 * Q)) { r = w - (uint64_t)mg; E.monSkip++; }                    // fell behind: catch up
    if (E.monPrimed && w - r < (uint64_t)Q) { E.monPrimed = false; E.monUnder++; }                       // the input is late: a gap
    if (!E.monPrimed) { memset(d, 0, sizeof(float) * (size_t)Q * M); E.monR.store(r, std::memory_order_release); return; }
    for (int i = 0; i < Q; i++) memcpy(d + (size_t)i * M, E.monRing.data() + ((r + (uint64_t)i) % Eng::MONCAP) * M, sizeof(float) * M);
    E.monR.store(r + (uint64_t)Q, std::memory_order_release);
}
// task NB H26 (factored out by task HVO): the device's thread hands the playback nodes to the playback path from frame sk on.
// Every node must stand at sk (after a seek, or at playFrame between quanta). Returns false when the path cannot run.
// task SPB (22 Dec 2026): 'frames' is the size of the device's buffer. The queue must hold more than one callback takes at once, or
// a big buffer (2048 frames = 43 ms at 48 kHz, over the usual 40 ms ahead) would run it dry in every callback.
static constexpr int BUF_MAX = 8192;   // the largest buffer Settings > Audio offers: the queue has room for two of them (tbAlloc)
static int hvoNeed(const BusGraph* g, int frames) { return (frames + g->quantum - 1) / g->quantum + 1; }   // quanta one callback may take, and one in hand
static bool hvoArm(BusGraph* g, long long sk, int frames) {
        if (!(E.tbState.load(std::memory_order_acquire) == 1 && E.tbOn.load() && E.tbNodes == (int)g->nodes.size() && E.tbK > 0)) return false;
        {
            const int64_t nowNs = steadyNs();
            for (int i = 0; i < Eng::TBN; i++) {
                bool keep = false;
                if (i < (int)g->nodes.size()) { const BusNode& nd = g->nodes[i]; keep = (E.tbLastNote[i] && nowNs - E.tbLastNote[i] < 4000000000LL) || nd.monOn || nd.monG > 0.f; if (nd.inst) for (int k = 0; k < 128 && !keep; k++) keep = nd.liveHeld[k]; }
                E.tbDyn[i].store(keep ? 1 : 0, std::memory_order_relaxed);
            }
            E.tbNeed = hvoNeed(g, frames);
            E.tbD.store(std::min(E.tbK - 1, std::max(E.tbDSet, 2 * E.tbNeed)), std::memory_order_relaxed);
            std::fill(E.cbLive.begin(), E.cbLive.end(), (uint8_t)0);   // until the first slot says which are live, the device's thread touches none
            E.tbStart.store(sk); E.lvStart = E.lvDev; E.passStart.store(E.passDev); E.tbW.store(0); E.tbR.store(0); E.tbPrime = true; E.tbPrimes++; E.tbRuns++;
            E.cuK = -1; E.cuTick = 0; E.tbRetAt.store(-1); E.tbRetOk.store(-1); E.tbRetK.store(-1); std::fill(E.cuMask.begin(), E.cuMask.end(), (uint8_t)0);
            E.tbState.store(2, std::memory_order_release); E.tbSem.post();
        }
        return true;
}
// one display report into its slot (audio thread; the meter thread reads it, see DrSlot)
static inline void drPut(Eng::DrSlot& d, const float* v, int m, uint32_t sq, uint16_t node, uint16_t slot) {
    for (int q = 0; q < m; q++) d.v[q].store(v[q], std::memory_order_relaxed);
    d.n.store((uint8_t)m, std::memory_order_relaxed); d.seq.store(sq, std::memory_order_relaxed);
    d.node.store(node, std::memory_order_relaxed); d.slot.store(slot, std::memory_order_relaxed);
}
// task PW 3: the devices' display reports (read-only calls, a few per track) into one table. 14 Dec 2026: with two buffers each audio
// thread collects only the tracks it runs itself (the device's thread: cbOwns; the playback thread: !live), because a report reads
// what the device's process() writes (ThreadSanitizer, nb_twobuf_check: Duck::drRead against Duck::process on the other thread).
static uint32_t drCollect(BusGraph* g, int n, Eng::DrSlot* tab, bool playbackPath, const uint8_t* live) {
    uint32_t dn = 0;
    auto levels = [&](Chain* c, uint16_t node) {   // the track in sight (parts/levels.inc)
        if (!c || !c->levels.load(std::memory_order_relaxed)) return;
        if (node != Eng::DR_MASTER && dn < (uint32_t)Eng::DRN) { const float v[3] = {c->source.pk, 0.f, (float)c->source.out}; drPut(tab[dn], v, 3, c->source.seq, node, (uint16_t)(Eng::DR_SOURCE | Eng::DR_LEVEL)); dn++; }
        for (size_t k = 0; k < c->size() && k < Eng::DR_SOURCE && dn < (uint32_t)Eng::DRN; k++) { ChainSlot& s = c->slot(k); if (!s.on) continue;
            const float v[3] = {s.level.pk, (float)s.level.in, (float)s.level.out}; drPut(tab[dn], v, 3, s.level.seq, node, (uint16_t)(k | Eng::DR_LEVEL)); dn++; }
    };
    if (!playbackPath) levels(g->masterChain.get(), Eng::DR_MASTER);
    for (int i = 0; i < n; i++) if (playbackPath ? live[i] == 0 : cbOwns(i)) levels(g->nodes[i].chain.get(), (uint16_t)i);
    for (int i = 0; i < n && dn < (uint32_t)Eng::DRN; i++) { BusNode& nd = g->nodes[i]; if (!nd.chain) continue;
        if (playbackPath ? live[i] != 0 : !cbOwns(i)) continue;
        for (size_t k = 0; k < nd.chain->size() && k < 65535 && dn < (uint32_t)Eng::DRN; k++) { ChainSlot& s = nd.chain->slot(k); if (!s.on) continue;
            uint32_t sq = 0; float dv[Processor::DR_MAX]; int m = s.dev->proc().drRead(dv, sq);
            if (m <= 0 && s.wetTap) { dv[0] = s.wetLast; dv[1] = s.inLast; sq = s.wetSeq; m = 2; }   // what a delay or reverb adds now, and what goes in (ChainSlot::wetTap)
            if (m <= 0) continue; drPut(tab[dn], dv, std::min(m, Processor::DR_MAX), sq, (uint16_t)i, (uint16_t)k); dn++; } }
    for (int i = 0; i < n && dn < (uint32_t)Eng::DRN; i++) { BusNode& nd = g->nodes[i]; if (!nd.inst || nd.instByp) continue;   // task NB 0.79: instruments' reports
        if (playbackPath ? live[i] != 0 : !cbOwns(i)) continue;
        uint32_t sq = 0; float dv[Processor::DR_MAX]; const int m = nd.inst->drRead(dv, sq);
        if (m <= 0) continue; drPut(tab[dn], dv, std::min(m, Processor::DR_MAX), sq, (uint16_t)i, Eng::DR_INST); dn++; }
    return dn;
}
// task OVS (14 Dec 2026): one quantum while the transport stands (device's thread), into E.qL/E.qR. Rendered: a node with a key
// in the last 10 s, a held key or a live MPE lane still ringing, a monitored node, a node holding a plug-in while plug-ins are kept
// called (keep), and everything those feed (liveClosure: groups, returns, sidechain takers, second outputs). Every other node reads
// silence and stands still. Before, one pad hit while stopped rendered every track and device of the song here for 10 s (50 tracks
// on the cloud runner: 8.1 ms per 5.3 ms block, the Intel MacBook's 149 %). A node is never cut while it sounds: it stays in the set
// for 10 s after its last key, as the old whole-graph tail did.
static void ovsQuantum(BusGraph* g, long long pf, bool keep) {
    const size_t N = g->nodes.size(); const size_t pos = (size_t)std::max(0LL, pf);
    if (E.ovsOff || N > (size_t)Eng::TBN || g->quantum > Eng::OVSZ) { g->renderQuantum(pos, E.qL.data(), E.qR.data()); E.ovsFull++; return; }
    const int64_t now = steadyNs(); const long ring = (long)g->sr;
    for (size_t i = 0; i < N; i++) {
        const BusNode& nd = g->nodes[i];
        bool w = (E.tbLastNote[i] && now - E.tbLastNote[i] < 10000000000LL) || nd.monOn || nd.monG > 0.f || (keep && nd.plug);
        if (nd.noteBus && nd.inst && E.liveIdle > 0 && g->nodes[i].noteFxBusy()) { w = true; E.liveIdle = std::max(E.liveIdle, (long long)(E.rate.load() * 2)); }   // a ball still bounces, an echo still plays
        if (!w && nd.inst) { for (int k = 0; k < 128 && !w; k++) w = nd.liveHeld[k] != 0; for (const auto& x : nd.npLv) if (x.held || x.quiet < ring) { w = true; break; } }
        E.ovsWant[i] = w ? 1 : 0; E.ovsMask[i] = 0;
    }
    if (E.ovsCold) {   // the master chain still holds the song's last moment (a limiter's look-ahead): one quantum of silence through it first, not heard
        E.ovsCold = false;
        for (size_t i = 0; i < N; i++) { E.ovsSrcL[i] = E.ovsZero; E.ovsSrcR[i] = E.ovsZero; }
        g->renderLive(pos, E.ovsMask /* all zero here: no node, only the master chain */, E.ovsSrcL, E.ovsSrcR, E.qL.data(), E.qR.data());
    }
    g->liveClosure(E.ovsWant, E.ovsMask);
    uint64_t n = 0;
    for (size_t i = 0; i < N; i++) {
        if (E.ovsMask[i]) { E.ovsSrcL[i] = g->ownL[i]; E.ovsSrcR[i] = g->ownR[i]; n++; if (E.ovsStale[i]) { E.ovsStale[i] = 0; g->nodes[i].ovsRamp = true; } }
        else { E.ovsSrcL[i] = E.ovsZero; E.ovsSrcR[i] = E.ovsZero; }
    }
    g->renderLive(pos, E.ovsMask, E.ovsSrcL, E.ovsSrcR, E.qL.data(), E.qR.data());
    E.ovsQuanta++; E.ovsNodes += n;
}
static void renderProject(float* L, float* R, int frames) {
    BusGraph* g = E.graph;
    PWK.begin(g && g->ctx.lineBpm() > 0 ? g->sr * 60.0 / g->ctx.lineBpm() : 0);   // task PW 5: a new click set, this callback's clicks
    NPC.begin();   // task NP 29: the count-in set a 'play' handed over
    applyParams(g);
    pvApplyOwn(g, false, nullptr);   // task VE3: values by handle
    mgTakeNext();   // task VE7: a graph the command thread handed over is the current one from this callback on, also while the song stands
                    // (before, a set sent while stopped was taken at the first played quantum: the playback path rendered its first slots ahead with the old one)
    monApply(g);   // task NB, input monitoring
    // task W1-E: a key while a background measurement runs: the measurement stops first (they may share a plug-in), the key waits
    // in the queue for that one block
    const bool liveWaits = E.bouncing.load(std::memory_order_acquire) && E.bounceBg.load(std::memory_order_relaxed) && E.lvR.load(std::memory_order_relaxed) != E.lvW.load(std::memory_order_acquire);
    if (liveWaits) E.bounceCancel.store(true, std::memory_order_relaxed);
    else applyLive(g);   // task NB, live notes
    if (g) {   // task NB, meters: a new period asked for: hand over the sums (no lock, no allocation)
        const uint32_t tk = E.mtTick.load(std::memory_order_acquire);
        if (tk != E.mtSeen) {
            const auto t0 = std::chrono::steady_clock::now();
            E.mtSeen = tk; const int n = (int)std::min<size_t>(g->nodes.size(), Eng::MTN);
            int wa[WATCHN]; for (int k = 0; k < WATCHN; k++) wa[k] = E.waIdx[k].load(std::memory_order_relaxed);   // task MWV
            for (int i = 0; i < n; i++) {
                BusNode& nd = g->nodes[i]; Eng::MtSlot& m = E.mt[i];
                nd.watchK = -1; for (int k = 0; k < WATCHN; k++) if (wa[k] == i) nd.watchK = (int8_t)k;
                const double k = nd.mtN ? 1.0 / nd.mtN : 0, el = nd.mtSsL * k, er = nd.mtSsR * k;
                m.pkL.store(nd.mtPkL, std::memory_order_relaxed); m.pkR.store(nd.mtPkR, std::memory_order_relaxed);
                m.rmsL.store((float)std::sqrt(el), std::memory_order_relaxed); m.rmsR.store((float)std::sqrt(er), std::memory_order_relaxed);
                m.corr.store(el * er > 1e-14 ? (float)(nd.mtSlr * k / std::sqrt(el * er)) : 0.f, std::memory_order_relaxed);
                if (tk % 3 == 0 && E.scWanted.load(std::memory_order_relaxed)) {   // task NB scopes: about 20 times a second
                    Eng::ScSlot& c = E.sc[i]; const float pk = std::max(nd.mtPkL, nd.mtPkR); c.ok = pk > 1e-5f ? 1 : 0; c.pk = pk;
                    if (c.ok) { const uint32_t w = nd.scW; for (int f = 0; f < BusNode::SCN; f++) { const uint32_t k = (w + (uint32_t)f) & (BusNode::SCN - 1); c.L[f] = nd.scL[k]; c.R[f] = nd.scR[k]; } }
                }
                nd.mtPkL = nd.mtPkR = 0; nd.mtSsL = nd.mtSsR = nd.mtSlr = 0; nd.mtN = 0;
            }
            E.mtNodes.store((uint32_t)n, std::memory_order_relaxed);
            E.drN.store(drCollect(g, n, E.dr, false, nullptr), std::memory_order_relaxed);   // task PW 3: the devices' display reports, of the tracks this thread runs
            if (tk % 3 == 0 && E.scWanted.load(std::memory_order_relaxed)) E.scPub.store(tk, std::memory_order_release);   // task NB scopes
            E.mtPubGen.store(E.gen, std::memory_order_release);
            E.mtPubNs += (uint64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - t0).count(); E.mtPubs++;
        }
    }
    if (E.hushReq.exchange(false, std::memory_order_acq_rel)) {   // task VKS (Ilja 14 Dec): Stop again ends every sound at once
        if (E.playing.load()) { E.playing = false; E.stopReq = false; E.fade = 240; }   // still playing: the same 5 ms fade as Stop
        E.hushPend = true; E.hushes++;
    }
    if (E.hushPend && !E.playing.load() && E.fade == 0) {   // the notes, held keys, pedal and delay lines end; the live gain fades in 64 samples
        E.hushPend = false; E.liveIdle = 0; E.liveStopped = true;
        if (g) {
            for (auto& n : g->nodes) if (n.inst) {
                E.liveHeldN -= n.npClear();
                for (int k = 0; k < 128; k++) n.liveHeld[k] = 0;
                n.inst->allNotesOff(0); n.chordClear(); n.inst->ctl(1, 1, 0);
            }
            g->clearDelays();
        }
        E.liveHeldN = 0;
    }
    const bool on = E.playing.load();
    if (E.lvJoin) { E.lvJoin = false; if (on && BRG.left() > 0) { E.waitFrames = BRG.left(); E.lvHead = true; } }   // the next song of the set goes on where its head ends
    else if (E.lvHead && E.waitFrames.load(std::memory_order_relaxed) <= 0) E.lvHead = false;
    applyLiveDeferred(g);   // task NB H26
    {   // task NB H26: stopped, or a jump asked while the playback path runs: it stops first (silence until it has, well under a quantum)
        const int st = E.tbState.load(std::memory_order_acquire);
        const bool jump = E.seekReq.load(std::memory_order_relaxed) >= 0;
        if (st == 2 && ((!on && E.fade == 0) || jump)) { int x = 2; if (E.tbState.compare_exchange_strong(x, 3)) E.tbSem.post(); }
        if (E.tbState.load(std::memory_order_acquire) == 3) { E.outPub.store(-1); memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames); return; }
    }
    if (g && !on && E.fade == 0) {   // task NB, live notes: the transport stands; render for live keys only
        if (!E.liveStopped) {        // just stopped: the clips' notes end; keys still held sound on
            E.liveStopped = true; E.qRead = E.qFill = 0; E.liveGain = E.liveHeldN > 0 ? 1.f : 0.f;
            E.ovsCold = E.liveHeldN == 0; std::fill(E.ovsStale, E.ovsStale + Eng::TBN, (uint8_t)(E.liveHeldN == 0 ? 1 : 0));   // task OVS: the song's state stays frozen until a key renders a track again
            if (E.liveHeldN == 0) E.liveIdle = 0;   // task VKS: a key played while the song ran no longer keeps the whole song's tails sounding for 10 s   // task NB RL1: after Stop the tails stay muted, as before
            for (auto& n : g->nodes) if (n.inst) { n.inst->allNotesOff(0); n.chordClear(); for (int k = 0; k < 128; k++) if (n.liveHeld[k]) n.nOn(0, k, 0.8, -1, g->quantum, g->sr); }
        }
        const bool audible = E.liveIdle > 0 || E.liveHeldN > 0 || E.monLive.load(std::memory_order_relaxed);   // alengine 0.17: or a track listens to the input
        const bool keep = E.plugKeep.load(std::memory_order_relaxed) && !exporting();   // task NB RL1 (an export shares the plug-ins)
        if (audible || keep || E.liveGain > 0.f) {   // task VKS: a tail that ends fades out (64 samples) instead of being cut
            g->liveOnly = true; E.wasLiveOnly = true;
            const long long pf = E.playFrame.load(std::memory_order_relaxed);
            const float tgt = audible ? 1.f : 0.f;
            for (int i = 0; i < frames; i++) {
                if (E.qRead >= E.qFill) { monFetch(g); if (applyAutoStand(g, std::max(0LL, pf))) E.modQ++;   // task VE7: the hand's base, the macros, an idle graph's sources
                    ovsQuantum(g, pf, keep); dfHear(g, nullptr, g->quantum); E.qRead = 0; E.qFill = g->quantum; if (!audible) E.keepQuanta++; }   // task OVS: the nodes that can sound
                if (E.liveGain != tgt) E.liveGain = tgt > E.liveGain ? std::min(1.f, E.liveGain + 1.f / 64) : std::max(0.f, E.liveGain - 1.f / 64);
                L[i] = E.qL[E.qRead] * E.liveGain; R[i] = E.qR[E.qRead] * E.liveGain; E.qRead++;
            }
            if (E.liveHeldN == 0 && E.liveIdle > 0) E.liveIdle -= frames;
            return;
        }
        E.liveGain = 0.f; E.ovsCold = true;   // task OVS: silent now; the next render starts with the master chain flushed
    }
    if (!g || (!on && E.fade == 0)) { memset(L, 0, sizeof(float) * frames); memset(R, 0, sizeof(float) * frames); return; }
    const long long sk = E.seekReq.exchange(-1);
    if (sk >= 0) {
        if (E.wasLiveOnly) { g->liveOnly = false; E.wasLiveOnly = false; g->clearDelays(); }   // task NB, live notes
        E.liveStopped = false; E.lvHead = false; BRG.cut.store(true, std::memory_order_relaxed);
        E.passDev = ++E.passGen; g->seek((size_t)sk); partsSeek(g, sk); E.playFrame = sk; E.qRead = E.qFill = 0; E.fade = 0;
        for (auto& n : g->nodes) if (n.inst) for (int k = 0; k < 128; k++) if (n.liveHeld[k]) n.nOn(0, k, 0.8, -1, g->quantum, g->sr);   // a held key goes on sounding
        // task NB H26: from here the playback thread renders the playback nodes ahead (the device's thread has just set every
        // node to the jump, so both start from the same place). Live: the page's tracks, armed or listening ones, and keys
        // played in the last 4 s; the rest goes (back) to the playback path.
        E.tbRearm = false; E.tbPrimeSpin = false; hvoArm(g, sk, frames);   // task HVO: the arming is shared with the re-arm after a reload
    }
    else if (on && E.tbRearm.load(std::memory_order_acquire) && E.fade == 0 && (E.lvHead || E.waitFrames.load(std::memory_order_relaxed) == 0) && !E.tbDrain.load(std::memory_order_acquire)) {
        E.tbRearm = false;   // task HVO: after a reload while playing, the playback path takes its nodes back from the frame the sound stands on
        if (hvoArm(g, E.playFrame.load(std::memory_order_relaxed), frames)) { E.tbPrimeSpin = !E.lvHead; E.tbRearms++; }   // (behind a head there is time to fill the queue)
    }
    E.outFpb.store(g->sr * 60.0 / g->ctx.lineBpm());
    // task NB, recording: the graph frame of the next sample handed to the device, and now
    if (on && (!E.tbPrime || E.lvHead)) { const long long behind = E.qFill - E.qRead, wait = E.waitFrames.load(std::memory_order_relaxed), at = E.playFrame.load(std::memory_order_relaxed) - (E.lvDev.rest ? 0 : behind);
              E.outPub.store(E.lvDev.on && (!wait || E.lvHead) ? std::max(0LL, at) : at - wait); partsPublish(behind + wait);
              E.outPubNs.store((int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }
    else E.outPub.store(-1);
    bool two = E.tbState.load(std::memory_order_acquire) == 2;   // task NB H26 (task SM: no longer const, see the drain below)
    const int FADE = 240;                   // 5 ms at 48 kHz
    if (E.stopReq.exchange(false)) { E.fade = FADE; E.playing = false; if (E.lvHead) { E.lvHead = false; E.waitFrames = 0; } }
    for (int i = 0; i < frames; i++) {
        if (!E.playing.load(std::memory_order_relaxed) && E.fade == 0) { L[i] = R[i] = 0.f; continue; }
        if (E.lvHead && E.waitFrames.load(std::memory_order_relaxed) > 0) {   // the head sounds (BRG.mix); here only the click goes on under it
            long long at = E.playFrame.load(std::memory_order_relaxed) - E.waitFrames.load(std::memory_order_relaxed); if (at < E.lvDev.a && E.lvDev.pass > 1) at += E.lvDev.b - E.lvDev.a;
            PWK.at(i, at); E.waitFrames--; L[i] = R[i] = 0.f; continue;
        }
        if (E.waitFrames.load(std::memory_order_relaxed) > 0) { NPC.at(i, E.waitFrames.load(std::memory_order_relaxed)); E.waitFrames--; L[i] = R[i] = 0.f; continue; }   // task NP 29: the count-in
        // task SM: a reload waits (tbDrain); once the playback path is idle and its queue is played out (or nothing was queued
        // yet), this thread goes on alone from here: every node is at playFrame, so the new graph can take their state over
        const bool drained = E.qRead >= E.qFill && two && E.tbDrain.load(std::memory_order_acquire) && E.tbDrainIdle.load(std::memory_order_acquire);
        if (drained && E.tbPrime && E.tbR.load(std::memory_order_relaxed) < E.tbW.load(std::memory_order_acquire)) {   // task W2-C: it was still filling: what it has is played, or its tracks would be ahead of the song
            E.tbPrime = E.tbPrimeSpin = false; E.startOff = i; E.startFrame = E.playFrame.load(std::memory_order_relaxed);
        }
        if (drained && E.tbR.load(std::memory_order_relaxed) >= E.tbW.load(std::memory_order_acquire)) {
            int x = 2; E.tbState.compare_exchange_strong(x, 1, std::memory_order_acq_rel);
            std::fill(E.cbLive.begin(), E.cbLive.end(), (uint8_t)1); E.tbPrime = false; two = false; E.tbDrains++;
        }
        if (E.qRead >= E.qFill && two) {   // task NB H26: the next quantum from the playback path's queue, the live nodes rendered now
            const uint64_t r = E.tbR.load(std::memory_order_relaxed); uint64_t w = E.tbW.load(std::memory_order_acquire);
            if (E.tbPrime && E.tbPrimeSpin) {   // task HVO: a re-arm mid-song waits here for the first two slots instead of a gap
                E.tbPrimeSpin = false; const uint64_t need = (uint64_t)std::max(1, std::min(E.tbD.load(std::memory_order_relaxed), E.tbNeed));   // task SPB: all this callback takes (was 2: a buffer over 256 frames could run dry here)
                const auto t0 = std::chrono::steady_clock::now();
                const double lim = std::max(0.003, 0.7 * (frames - i) / std::max(1.0, E.rate.load(std::memory_order_relaxed)));   // task SPB: the wait is the render this thread would else do itself
                while (w - r < need && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < lim) w = E.tbW.load(std::memory_order_acquire);
                w = E.tbW.load(std::memory_order_acquire);   // task W2-C: once more: a thread put aside during the wait comes back after the limit with an old number, and one silent frame would go out although the slots are there
                if (w > r) { E.tbPrime = false; E.startOff = 0; E.startFrame = E.playFrame.load(std::memory_order_relaxed) - i; } else E.tbRearmGaps++;   // the sound went on: the block began i frames earlier
            }
            if (E.tbPrime) {   // the first quanta are in hand before the sound starts (a few ms after Play)
                if (w - r < (uint64_t)std::max(1, std::min(E.tbD.load(std::memory_order_relaxed), std::max(4, E.tbNeed)))) { E.tbPrimeFrames++; L[i] = R[i] = 0.f; continue; }
                E.tbPrime = false; E.startOff = i; E.startFrame = E.playFrame.load(std::memory_order_relaxed);
            }
            if (r >= w) { E.tbLate++; E.dropReq.store(1, std::memory_order_relaxed); for (; i < frames; i++) L[i] = R[i] = 0.f; break; }   // the playback path ran out: a gap, counted (R7)
            Eng::TbSlot& sl = E.tbQ[r % (uint64_t)E.tbK];
            const long long pf = sl.frame; const int Q = g->quantum; const size_t N = g->nodes.size();
            partsTake(E.lvDevCfg); E.lvDev = sl.pn; const bool parts = sl.pn.run();   // Live with parts: the seam this slot was made with
            if (!parts && pf != E.playFrame.load(std::memory_order_relaxed)) g->seekSome((size_t)pf, E.cbLive.data(), 1, (long)E.playFrame.load(std::memory_order_relaxed));   // the loop's wrap, for the live nodes
            int nl = 0;
            for (size_t k = 0; k < N; k++) {
                if (sl.live[k] && !E.cbLive[k] && r > 0 && !(k < E.cuMask.size() && E.cuMask[k])) E.tbHandovers++;   // the first slot after Play is no hand-over
                E.cbLive[k] = sl.live[k]; nl += sl.live[k];
                if (sl.live[k]) { E.cbSrcL[k] = g->ownL[k]; E.cbSrcR[k] = g->ownR[k]; }
                else { E.cbSrcL[k] = sl.data.data() + k * 2 * (size_t)Q; E.cbSrcR[k] = E.cbSrcL[k] + Q; }
            }
            if (cuStep(g, r, sl)) nl--;   // task NB H26 step 3: a quiet live node on its way back plays from the catch-up ring
            E.tbLiveN.store(nl, std::memory_order_relaxed); E.tbPlayN.store((int)N - nl, std::memory_order_relaxed);
            if (parts) partsNodes(g, E.lvDev, E.lvDevCfg, E.cbLive.data(), 1);
            applyLiveDeferred(g);
            E.passDev = sl.pass;
            applyAuto(g, pf);
            applyClips(g, pf, 1, nullptr);   // task NB launch
            monFetch(g);
            g->renderLive((size_t)pf, E.cbLive.data(), E.cbSrcL.data(), E.cbSrcR.data(), E.qL.data(), E.qR.data());
            dfHear(g, &sl, sl.n);
            E.tbR.store(r + 1, std::memory_order_seq_cst);
            { const uint64_t nap = E.tbNap.load(std::memory_order_seq_cst); if (nap && r + 2 >= nap && E.tbNap.exchange(0, std::memory_order_seq_cst)) E.tbSem.post(); }   // enough room again: the playback thread goes on
            E.qRead = 0; E.qFill = sl.n;
            if (parts) partWent(E.lvDev, Q);
            if (parts && E.lvDev.rest && E.lvDev.cut >= 0) BRG.seam(E.lvDev.id, i + E.lvDev.cut + g->sourceDelay(), g->sr);   // the next song of the set starts there
            E.playFrame.store(parts ? E.lvDev.pos : pf + E.qFill, std::memory_order_relaxed); E.projQuanta++; E.modQ++;
        }
        if (E.qRead >= E.qFill) {
            long long pf = E.playFrame.load(std::memory_order_relaxed);
            const long long la = E.loopA.load(std::memory_order_relaxed), lb = E.loopB.load(std::memory_order_relaxed);
            partsTake(E.lvDevCfg); E.lvDev.pos = pf; partClock(E.lvDev, E.lvDevCfg, g->quantum); const bool parts = E.lvDev.run();   // Live with parts
            if (parts) { pf = E.lvDev.pos; if (E.lvDev.cut >= 0) E.passDev = ++E.passGen; partsNodes(g, E.lvDev, E.lvDevCfg, nullptr, 0); }
            else if (la >= 0 && lb > la && pf >= lb) { g->seek((size_t)la, (long)lb); pf = la; E.passDev = ++E.passGen; }
            applyAuto(g, pf);   // task NB, automation in the engine
            applyClips(g, pf, 0, nullptr);   // task NB launch
            monFetch(g);        // task NB, input monitoring
            g->renderQuantum((size_t)pf, E.qL.data(), E.qR.data()); dfHear(g, nullptr, g->quantum);
            E.qRead = 0; E.qFill = g->quantum;
            if (!parts && la >= 0 && lb > la && pf < lb && pf + g->quantum > lb) E.qFill = (int)(lb - pf);   // the loop's end, to the frame
            if (parts) partWent(E.lvDev, g->quantum);
            if (parts && E.lvDev.rest && E.lvDev.cut >= 0) BRG.seam(E.lvDev.id, i + E.lvDev.cut + g->sourceDelay(), g->sr);
            E.playFrame.store(parts ? E.lvDev.pos : pf + E.qFill, std::memory_order_relaxed); E.projQuanta++; E.modQ++;
        }
        float a = E.qL[E.qRead], b = E.qR[E.qRead]; E.qRead++;
        if (E.playing.load(std::memory_order_relaxed)) PWK.at(i, E.playFrame.load(std::memory_order_relaxed) - E.qFill + E.qRead - 1);   // task PW 5
        if (E.fade > 0) { const float k = (float)E.fade / FADE; a *= k; b *= k; E.fade--; }
        L[i] = a; R[i] = b;
    }
}

static void render(void*, float** out, int, int frames) {
    E.cbInNs.store(steadyNs(), std::memory_order_relaxed);   // task OVS: the watchdog's 'ping' sees a callback that never ends
    E.inRender.store(1);
    int src = E.source.load();
    if (src == 0 && E.stSwap.load()) {   // task SM: a reload is swapping the graph in: wait for it (at most 5 ms, with a big buffer a quarter of it: a gap would be as long as the buffer), then play on
        E.inSpin.store(1);
        const auto t0 = std::chrono::steady_clock::now();
        const double lim = std::max(0.005, 0.25 * frames / std::max(1.0, E.rate.load(std::memory_order_relaxed)));
        while (E.stSwap.load() && E.source.load() == 0 && !BRG.open.load() && std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < lim) {}
        src = E.source.load(); E.inSpin.store(0);
        if (src == 4) E.stWaits++; else if (!BRG.open.load()) E.stGaps++;
    }
    if (src == 1) {
        double inc = 440.0 / E.rate.load();
        for (int i = 0; i < frames; i++) { float v = (float)(std::sin(E.tonePhase * 6.283185307179586) * 0.1); out[0][i] = v; out[1][i] = v; E.tonePhase += inc; if (E.tonePhase >= 1) E.tonePhase -= 1; }
    } else if (src == 2 && E.file.frames()) {
        size_t n = E.file.frames(), p = E.filePos.load();
        for (int i = 0; i < frames; i++) { out[0][i] = E.file.data[2 * p]; out[1][i] = E.file.data[2 * p + 1]; if (++p >= n) p = 0; }
        E.filePos.store(p);
    } else if (src == 3 && E.rateOk.load()) {
        E.ring.read(out[0], out[1], (size_t)frames);
    } else if (src == 3) {   // the page renders at another rate: silence, never sound at the wrong speed
        E.mismatchFrames += E.ring.drain();
        memset(out[0], 0, sizeof(float) * frames); memset(out[1], 0, sizeof(float) * frames);
    } else if (src == 4) {
        E.startOff = -1;
        const auto t0 = std::chrono::steady_clock::now(); const uint64_t pa0 = E.parApplied.load(std::memory_order_relaxed), as0 = E.autoSets.load(std::memory_order_relaxed), lv0 = E.liveApplied.load(std::memory_order_relaxed);
        renderProject(out[0], out[1], frames);
        slowNote(t0, frames, pa0, as0, lv0);
    } else { memset(out[0], 0, sizeof(float) * frames); memset(out[1], 0, sizeof(float) * frames); }
    if (BRG.busy() && src != 1 && src != 2) BRG.mix(out[0], out[1], frames, E.playing.load(std::memory_order_relaxed));   // from one song of the set to the next
    // task NB-R4 (review C6): NaN and infinity become silence, anything past full scale is held at full scale. Every legal
    // sample (-1 to 1, and -0) passes untouched, so this costs nothing in bit-perfect terms.
    uint32_t nf = 0, cl = 0;
    for (int c = 0; c < 2; c++) { float* o = out[c]; for (int i = 0; i < frames; i++) { float x = o[i]; if (!std::isfinite(x)) { o[i] = 0.f; nf++; } else if (x > 1.f) { o[i] = 1.f; cl++; } else if (x < -1.f) { o[i] = -1.f; cl++; } } }
    if (nf) E.nonFinite += nf;
    if (cl) E.clipped += cl;
    float pk = 0;
    for (int i = 0; i < frames; i++) { float a = std::fabs(out[0][i]), b = std::fabs(out[1][i]); if (a > pk) pk = a; if (b > pk) pk = b; }
    if (pk > 3e-4f) E.loudNs.store(E.cbInNs.load(std::memory_order_relaxed), std::memory_order_relaxed);
    if (pk > E.peak.load()) E.peak.store(pk);
    if (src == 4) {   // task NB, meters: what the device plays, for the master's meters and views
        uint64_t w = E.mrW.load(std::memory_order_relaxed);
        for (int i = 0; i < frames; i++) { const size_t k = (size_t)(w + i) & (Eng::MRN - 1); E.mrL[k] = out[0][i]; E.mrR[k] = out[1][i]; }
        E.mrB.store(frames, std::memory_order_relaxed); E.mrNs.store(E.cbInNs.load(std::memory_order_relaxed), std::memory_order_relaxed);
        E.mrW.store(w + (uint64_t)frames, std::memory_order_release);
        if (E.mrSpec) E.mrSpec->mono(out[0], out[1], frames);   // task RST-A
        {   // task RECB: with the beat at the block's end, so a kept part lands where it was heard
            const long long pb = E.outPub.load(std::memory_order_relaxed); const double fb = E.outFpb.load(std::memory_order_relaxed);
            NPR.feed(0, out[0], out[1], frames, E.playing.load(std::memory_order_relaxed) && pb >= 0 && fb > 0 ? ((double)(pb + frames) - E.graphLead.load(std::memory_order_relaxed)) / fb : NAN);
        }   // task NP 26: the sound buffer, at the meters' point (before listening and click)
        RFT.process(out[0], out[1], frames, E.rate.load());   // the reference in place of the mix: past the meters, before the listening stage
        NPL.process(out[0], out[1], frames, E.rate.load());   // task NP 15b: after the meters' samples, as the web's MON
        PWK.mix(out[0], out[1], frames);   // task PW 5: the click, past the meters and the listening stage (as the web click)
        NPC.mix(out[0], out[1], frames);   // task NP 29: the count-in's clicks, at the same point
    }
    if (NPS.on.load(std::memory_order_relaxed)) {   // task NGP8: MIDI clock and time code, at their samples in this block
        SyncOutRing& Q = NPS; const int gen = Q.gen.load(std::memory_order_relaxed);
        if (Q.seen != gen) { Q.seen = gen; Q.g.clock = Q.clock.load(); Q.g.mtc = Q.mtc.load(); Q.g.fps = Q.fps.load(); Q.g.was = false; }   // new settings: position again
        Q.takeMap();
        const double rate = E.rate.load(std::memory_order_relaxed); const int64_t t0 = E.cbInNs.load(std::memory_order_relaxed);
        const bool on = src == 4 && E.playing.load(std::memory_order_relaxed);
        long long f0 = E.outPub.load(std::memory_order_relaxed); int k = 0;
        // task SPB: the song may start inside this block (the look-ahead queue is filled first): the messages count from that sample
        if (on && src == 4 && E.startOff >= 0) { k = E.startOff; f0 = E.startFrame; }
        if (!(on && f0 < 0)) Q.g.block(on, on ? f0 : -1, E.outFpb.load(std::memory_order_relaxed), rate, frames - k, [&](const al::sync::Msg& m) {
            const uint64_t w = Q.w.load(std::memory_order_relaxed);
            if (w - Q.r.load(std::memory_order_acquire) >= 256) { Q.dropped++; return; }
            Q.ev[w % 256].ns = t0 + (int64_t)((m.off + k) / rate * 1e9); Q.ev[w % 256].m = m; Q.w.store(w + 1, std::memory_order_release); Q.sent++;
        });
    }
    if (PVW.playing()) {   // task NGP2: previews, past every meter, whether the song plays or not; held at full scale
        PVW.mix(out[0], out[1], frames, E.rate.load());
        for (int c = 0; c < 2; c++) for (int i = 0; i < frames; i++) out[c][i] = std::max(-1.f, std::min(1.f, out[c][i]));
    }
    if (SCR.active()) {   // the song under the hand, past every meter; held at full scale
        SCR.mix(out[0], out[1], frames, E.rate.load(std::memory_order_relaxed));
        for (int c = 0; c < 2; c++) for (int i = 0; i < frames; i++) out[c][i] = std::max(-1.f, std::min(1.f, out[c][i]));
    }
    SPT.mix(out[0], out[1], frames, E.rate.load(std::memory_order_relaxed));   // the Stage's test sound, at the same point (a relaxed load when it is off)
    {   // the sound card page (np_sound.h): each a relaxed load when it is off
        const double rate = E.rate.load(std::memory_order_relaxed);
        NPT.mix(out[0], out[1], frames, rate);
        NPO.apply(out[0], out[1], frames, rate);
        NPX.out(out[0], out[1], frames, E.cbInNs.load(std::memory_order_relaxed));
    }
    E.inRender.store(0);
    E.cbOutNs.store(steadyNs(), std::memory_order_relaxed); E.cbInNs.store(0, std::memory_order_relaxed);   // task OVS
}

