// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// {"cmd":"lat"} (alengine 1.76): how late everything is, in frames. "tracks": every track, group and return, and "@master" ("id"): "inst" its instrument,
// "fx" one number per effect of the scene's list (also for one that is off: what it would add; -1 = not built), "all" the instrument and the
// effects that are on, "low" it is played live now and waits for nobody. "waits" = what the whole song is held back for its slowest track.
static std::string latJson() {
    std::string s = "\"rate\":" + jnum(E.graph ? E.graph->sr : E.rate.load());
    BusGraph* g = E.graph;
    if (!g) return s + ",\"waits\":0,\"tracks\":[]";
    s += ",\"waits\":" + std::to_string(g->sourceDelay()) + ",\"tracks\":[";
    auto row = [&](const std::string& id, int inst, Chain* c, const std::vector<int>& map, bool src, bool low) {
        int all = inst; std::string fx;
        for (size_t i = 0; i < map.size(); i++) {
            int v = -1;
            if (c && map[i] >= 0 && map[i] < (int)c->size()) {
                ChainSlot& sl = c->slot(map[i]); const Processor& pr = sl.dev->proc();
                v = src ? std::max(pr.maxAddedLatency(), pr.lookAhead()) : pr.lookAhead(); if (sl.on) all += v;
            }
            fx += (i ? "," : "") + std::to_string(v);
        }
        s += "{\"id\":" + jstr(id) + ",\"inst\":" + std::to_string(inst) + ",\"all\":" + std::to_string(all) + ",\"low\":" + tf(low) + ",\"fx\":[" + fx + "]},";
    };
    for (auto& n : g->nodes) row(n.id, n.inst ? n.inst->latency() : 0, n.chain.get(), n.fxMap, n.isSource(), n.lowShift > 0);
    row("@master", 0, g->masterChain.get(), g->masterFxMap, false, false);
    s.back() = ']';
    return s;
}
// task NB H26: the two paths for the page (lane J's names: live_ms, playback_ms, rendered, late, liveRuns)
static std::string tbJson() {
    static const char* sn[] = {"off", "idle", "run", "halting"};
    BusGraph* g = E.graph; const double sr = g ? g->sr : E.rate.load(); const int Q = g ? g->quantum : 128;
    const uint32_t fmax = E.stream.maxFrames.load();
    const double liveMs = (fmax && fmax < 1000000 ? fmax : 0) * 1000.0 / std::max(1.0, sr) + Q * 1000.0 / std::max(1.0, sr);
    const int st = E.tbState.load();
    return ",\"difference\":" + dfStatus() + ",\"twoBuf\":{\"on\":" + std::string(tf(E.tbOn.load())) + ",\"state\":\"" + sn[st & 3] + "\",\"aheadMs\":" + jnum(E.tbAheadMs.load()) +
           ",\"queueQuanta\":" + std::to_string(E.tbK ? E.tbD.load() : 0) + ",\"queued\":" + std::to_string(st == 2 ? E.tbW.load() - E.tbR.load() : 0) +
           ",\"live_ms\":" + jnum(std::round(liveMs * 10) / 10) + ",\"playback_ms\":" + jnum(E.tbK ? std::round(E.tbD.load() * Q * 10000.0 / sr) / 10 : 0) +
           ",\"liveNodes\":" + std::to_string(st == 2 ? E.tbLiveN.load() : 0) + ",\"rendered\":" + std::to_string(st == 2 ? E.tbPlayN.load() : 0) +
           ",\"late\":" + std::to_string(E.tbLate.load()) + ",\"liveRuns\":" + std::to_string(E.stream.overloads.load()) + ",\"handovers\":" + std::to_string(E.tbHandovers.load()) +
           ",\"keysWaited\":" + std::to_string(E.tbDeferred.load()) + ",\"quanta\":" + std::to_string(E.tbQuanta.load()) + ",\"runs\":" + std::to_string(E.tbRuns.load()) +
           ",\"rearms\":" + std::to_string(E.tbRearms.load()) + ",\"rearmGaps\":" + std::to_string(E.tbRearmGaps.load()) + ",\"returns\":" + std::to_string(E.tbReturns.load()) + ",\"returnStops\":" + std::to_string(E.tbRetStops.load()) + ",\"returning\":" + std::string(tf(st == 2 && E.tbRetK.load() >= 0)) +
           ",\"threads\":" + std::to_string(E.tbPool ? E.tbPool->threads() : 1) + ",\"threadsUsed\":" + std::to_string(E.tbUsed.load()) + ",\"threadsAuto\":" + std::to_string(al::autoThreads()) + ",\"work\":" + jnum(std::round(E.tbWork.load() * 1000) / 1000) +
           ",\"primeMs\":" + jnum(E.tbPrimes.load() ? std::round(E.tbPrimeFrames.load() * 1000.0 / std::max(1.0, E.rate.load()) / E.tbPrimes.load() * 10) / 10 : 0) +
           ",\"workgroup\":{\"joined\":" + std::string(tf(E.wgJoined.load())) + ",\"device\":" + std::to_string(E.wgDev.load()) + ",\"realtime\":" + tf(E.wgRt.load()) +
           ",\"joins\":" + std::to_string(E.wgJoins.load()) + ",\"leaves\":" + std::to_string(E.wgLeaves.load()) + ",\"rejoins\":" + std::to_string(E.wgCancels.load()) + ",\"fails\":" + std::to_string(E.wgFails.load()) +
           ",\"why\":" + [] { std::lock_guard<std::mutex> l(E.wgM); return jstr(E.wgWhy); }() + "}" +
           ",\"why\":" + jstr(!E.tbOn.load() ? "off" : (g && g->nodes.size() > (size_t)Eng::TBN) ? "over 512 tracks and buses: one path" : st == 1 ? "starts at the next Play or jump" : "") + "}";
}
// ---- task NB costs (UF, FT-F37 'NB needs'): costs:[{track,device,us}] for the status command: per track the instrument
// ('instrument'), each device (the page's fx id) and the rest ('track'), as average render microseconds per device buffer
// over the time since the previous status (the whole time since the project loaded on the first). The command thread
// only (status holds cmdM, as loadProject does). Nothing timed in the window: an empty list. ----
static std::string costsJson(uint32_t buffer) {
    static uint64_t seenGen = ~0ull; static std::vector<uint64_t> prev;   // per node: inst, rest, frames, dev[kCostDevs]
    BusGraph* g = E.graph;
    if (!g || !g->timeCosts || !g->costs) return "[]";
    constexpr size_t W = 3 + BusGraph::kCostDevs;
    if (seenGen != E.gen || prev.size() != g->costN * W) { seenGen = E.gen; prev.assign(g->costN * W, 0); }
    const double B = buffer > 0 ? (double)buffer : (double)g->quantum;
    std::string o = "["; bool any = false;
    auto one = [&](const std::string& tr, const std::string& dv, uint64_t ns, uint64_t fr) {
        if (!fr) return; char b[48]; snprintf(b, sizeof b, "%.2f", (double)ns / 1000.0 * B / (double)fr);
        o += std::string(any ? "," : "") + "{\"track\":" + jstr(tr) + ",\"device\":" + jstr(dv) + ",\"us\":" + b + "}"; any = true;
    };
    for (size_t i = 0; i < g->costN && i < g->nodes.size(); i++) {
        BusGraph::CostAcc& c = g->costs[i]; uint64_t* p = prev.data() + i * W; const BusNode& nd = g->nodes[i];
        const uint64_t ins = c.inst.load(std::memory_order_relaxed), rst = c.rest.load(std::memory_order_relaxed), fr = c.frames.load(std::memory_order_relaxed);
        const uint64_t dfr = fr - p[2];
        if (dfr) {
            if (nd.inst) one(nd.id, "instrument", ins - p[0], dfr);
            for (size_t k = 0; k < nd.slotNs.size(); k++) { const uint64_t d = c.dev[k].load(std::memory_order_relaxed);
                if (d - p[3 + k]) one(nd.id, k < nd.slotIds.size() && !nd.slotIds[k].empty() ? nd.slotIds[k] : "slot" + std::to_string(k), d - p[3 + k], dfr); p[3 + k] = d; }
            one(nd.id, "track", rst - p[1], dfr);
        }
        p[0] = ins; p[1] = rst; p[2] = fr;
    }
    return o + "]";
}
static std::string statusJson() {
    DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo();
    uint64_t cb = E.stream.callbacks.load();
    double vol = -1; getVolume(E.dev, vol); bool mute = false; getMute(E.dev, mute);
    std::string ch; bool chDef; { std::lock_guard<std::mutex> g(E.chLock); ch = E.chosenUid; chDef = E.chosenDefault; }   // task NB N0
    std::string s = std::string("\"open\":") + tf(E.isOpen.load()) + ",\"device\":" + jstr(d.name) + ",\"uid\":" + jstr(d.uid) +
        ",\"chosenUid\":" + jstr(ch) + ",\"followsDefault\":" + tf(chDef) + ",\"onChosen\":" + tf(E.isOpen.load() && (chDef || ch == d.uid)) + ",\"strictRefusals\":" + std::to_string(E.strictRefusals.load()) + ",\"waitingForChosen\":" + tf([] { std::lock_guard<std::mutex> g(E.pendLock); return E.pending; }()) + ",\"openedAfterWaiting\":" + std::to_string(E.pendOpened.load()) + ",\"defaultUid\":" + jstr(deviceInfo(defaultOutputDevice()).uid) + ",\"rate\":" + jnum(d.rate) + ",\"buffer\":" + std::to_string(d.buffer) +
        ",\"exclusive\":" + tf(d.hogPid == (int)getpid()) + ",\"exclusiveOwner\":" + std::to_string(d.hogPid) + ",\"onTheWire\":" + jstr(d.physicalFormat) + ",\"handedToUs\":" + jstr(E.stream.formatText) +
        ",\"deepestIntegerBits\":" + std::to_string(E.deepBits.load()) + ",\"keepsDeepest\":" + tf(E.wantDeepest.load()) +
        "," + slowJson() + ",\"volume\":" + jnum(vol) + ",\"mute\":" + tf(mute) + ",\"latencyFrames\":" + std::to_string(d.latency + d.safetyOffset + d.streamLatency + d.buffer) +
        // task NB-R4 (review C8): the figure above is the device's part only; sound from the page also waits in the ring
        ",\"deviceLatencyFrames\":" + std::to_string(d.latency + d.safetyOffset + d.streamLatency + d.buffer) +
        ",\"ringLatencyFrames\":" + std::to_string(E.source.load() == 3 && E.ring.frames ? E.ring.fill() : 0) +
        ",\"latencyNote\":" + jstr("device part (buffer, device, safety and stream latency) plus, for sound from the page, the ring; the page's own output buffering is not included") +
        ",\"protect\":{\"nonFinite\":" + std::to_string(E.nonFinite.load()) + ",\"clipped\":" + std::to_string(E.clipped.load()) + "}" +
        ",\"dither\":" + tf(E.stream.dither16) + ",\"formatRestarts\":" + std::to_string(E.formatRestarts.load()) + ",\"watchRepeatsIgnored\":" + std::to_string(E.watchSame.load()) + ",\"hushes\":" + std::to_string(E.hushes.load()) +
        ",\"output\":{\"waiting\":" + std::to_string(out::waiting.load()) + ",\"waitingMax\":" + std::to_string(out::waitingMax.load()) + ",\"eventsDropped\":" + std::to_string(out::dropped.load()) + "}" + ",\"volumeCeiling\":" + jnum(ceilingOf(E.dev)) + ",\"ramping\":" + tf(E.ramping.load()) +
        ",\"callbacks\":" + std::to_string(cb) + ",\"framesPerCallbackMin\":" + std::to_string(cb ? E.stream.minFrames.load() : 0) + ",\"framesPerCallbackMax\":" + std::to_string(E.stream.maxFrames.load()) +
        ",\"overloads\":" + std::to_string(E.stream.overloads.load()) + ",\"deviceSkips\":" + std::to_string(E.stream.clockSkips.load()) + ",\"deviceScans\":" + std::to_string(deviceScans().load()) + ",\"renderAvgMicroseconds\":" + jnum(cb ? E.stream.sumNs.load() / 1000.0 / cb : 0) + ",\"renderWorstMicroseconds\":" + jnum(E.stream.worstNs.load() / 1000.0) +
        ",\"loads\":" + std::to_string(E.loads.load()) + ",\"parts\":" + partsJson() + ",\"source\":" + std::to_string(E.source.load()) + ",\"playing\":" + tf(E.playing.load()) + ",\"beat\":" + jnum((double)E.playFrame.load() / framesPerBeat()) + ",\"projectQuanta\":" + std::to_string(E.projQuanta.load()) + ",\"paramsDone\":" + std::to_string(E.parDone.load()) + ",\"paramsApplied\":" + std::to_string(E.parApplied.load()) + ",\"autoLanes\":" + std::to_string(E.autoLanes.load()) + ",\"autoQuanta\":" + std::to_string(E.autoQuanta.load()) + ",\"autoSets\":" + std::to_string(E.autoSets.load()) + ",\"projectLoads\":" + std::to_string(E.loads.load()) + ",\"inputOn\":" + tf(E.inOn.load()) + ",\"recording\":" + tf(E.recOn.load()) + ",\"recArmed\":" + tf(E.recArmed.load()) + ",\"recFrames\":" + std::to_string(E.recFrames.load()) + ",\"inPeak\":" + jnum(E.inPeak.exchange(0)) + ",\"takes\":" + std::to_string(E.takesDone.load()) + ",\"live\":{\"in\":" + std::to_string(E.liveIn.load()) + ",\"applied\":" + std::to_string(E.liveApplied.load()) + ",\"unknown\":" + std::to_string(E.liveUnknown.load()) + ",\"dropped\":" + std::to_string(E.liveDropped.load()) + ",\"waitMaxUs\":" + std::to_string(E.liveWaitMaxUs.load()) + ",\"waitAvgUs\":" + std::to_string(E.liveApplied.load() ? E.liveWaitSumUs.load() / E.liveApplied.load() : 0) + "}" + ",\"monitor\":{\"live\":" + tf(E.monLive.load()) + ",\"want\":" + tf(E.monWant.load()) + ",\"drop\":" + std::to_string(E.monDrop.load()) + ",\"under\":" + std::to_string(E.monUnder.load()) + ",\"skip\":" + std::to_string(E.monSkip.load()) + ",\"marginFrames\":" + std::to_string(E.monMargin.load()) + ",\"rs\":" + std::to_string(gCxrFrames.load()) + ",\"inRate\":" + jnum(E.inOn.load() ? E.input.rate : 0) + "}" + ",\"meters\":{\"on\":" + tf(E.mtWanted.load()) + ",\"lines\":" + std::to_string(E.mtMsgs.load()) + ",\"usAvg\":" + jnum(E.mtMsgs.load() ? std::round(E.mtUsSum.load() * 10.0 / E.mtMsgs.load()) / 10 : 0) + ",\"usMax\":" + std::to_string(E.mtUsMax.load()) + ",\"handOverNsAvg\":" + std::to_string(E.mtPubs.load() ? E.mtPubNs.load() / E.mtPubs.load() : 0) + "}" + tbJson() + pvStatus() + ",\"exporting\":" + tf(E.bouncing.load()) + ",\"exports\":" + std::to_string(E.bounces.load()) + ",\"peak\":" + jnum(E.peak.load()) +
        ",\"pageRate\":" + jnum(E.pageRate.load()) + ",\"rateOk\":" + tf(E.source.load() != 3 || E.rateOk.load()) + ",\"framesAtWrongRate\":" + std::to_string(E.mismatchFrames.load()) +
        ",\"ring\":{\"fill\":" + std::to_string(E.ring.frames ? E.ring.fill() : 0) + ",\"received\":" + std::to_string(E.sockFrames.load()) + ",\"ranEmpty\":" + std::to_string(E.ring.underruns.load()) +
        ",\"fillMinMs\":" + (E.ring.fillMin.load() == UINT64_MAX || E.ring.fillMinResetReq.load() ? std::string("null") : jnum(std::round(E.ring.fillMin.load() * 10000.0 / E.rate.load()) / 10)) +   // task NB-R5
        ",\"targetMs\":" + jnum(std::round(E.ring.target * 10000.0 / E.rate.load()) / 10) + ",\"worstGapMs\":" + jnum(std::round(E.worstGapUs.load() / 100.0) / 10) +
        ",\"droppedTimes\":" + std::to_string(E.ring.skips.load()) + ",\"droppedFrames\":" + std::to_string(E.ring.skippedFrames.load()) + ",\"silentFrames\":" + std::to_string(E.ring.silentFrames.load()) + ",\"connected\":" + tf(E.sockClient.load()) +
        ",\"clock\":" + jstr(E.ring.follow.load() ? "follow" : "exact") + ",\"ppm\":" + jnum(E.ring.ppmMilli.load() / 1000.0) + ",\"ppmMin\":" + jnum(E.ring.ppmMinMilli.load() / 1000.0) + ",\"ppmMax\":" + jnum(E.ring.ppmMaxMilli.load() / 1000.0) + "}";
    s += clipsStatus();   // task NB launch
    s += pgStatus();   // task VE7
    return s;
}

