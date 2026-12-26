// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// task OVS (14 Dec 2026): the line reader. Commands run one at a time on run()'s thread (a project load can take seconds on a slow
// Mac, 'status' takes the device lock); before, the shell's watchdog asked 'status' through that same queue, so a busy engine that
// still played looked hung after 3 x 900 ms and was killed (SIGKILL), three times a minute meant 'gave-up' for the session.
// 'ping' is answered right here, by the thread that reads the lines, from atomics only: pid, the device's callbacks, how long ago
// the last one ended (cbAgeMs), how long the current one has been running (inCbMs, 0 outside), "stuck" when that passed 3 s (a
// render that never returns: the only real hang), and which command runs and since when (cmd, cmdMs). Every other line is queued.
// (task NUI1: the reader is alengine's, alengine_main.cpp; pingJson stays here, it reads the engine)
static std::string pingJson(const std::string& rq) {
    const int64_t now = steadyNs(), in = E.cbInNs.load(std::memory_order_relaxed), outN = E.cbOutNs.load(std::memory_order_relaxed), cs = E.cmdSinceNs.load(std::memory_order_relaxed);
    const double inMs = in ? (now - in) / 1e6 : 0, age = outN ? (now - outN) / 1e6 : -1, cmdMs = cs ? (now - cs) / 1e6 : 0;
    std::string cmd; { std::lock_guard<std::mutex> l(E.cmdNameM); cmd = E.cmdName; }
    E.pings++;
    return "{\"re\":\"ping\"" + rq + ",\"ok\":true,\"pid\":" + std::to_string((int)getpid()) + ",\"callbacks\":" + std::to_string(E.stream.callbacks.load()) +
           ",\"overloads\":" + std::to_string(E.stream.overloads.load()) + ",\"cbAgeMs\":" + jnum(std::round(age * 10) / 10) + ",\"inCbMs\":" + jnum(std::round(inMs * 10) / 10) +
           ",\"stuck\":" + tf(inMs > 3000) + ",\"cmd\":" + jstr(cmd) + ",\"cmdMs\":" + jnum(std::round(cmdMs)) + ",\"playing\":" + tf(E.playing.load()) + "}";
}
// task NUI1: 'play' (the command) and thal::play (the library) share this: the answer's body
static std::string playAt(double beat, double inMs) {
    if (!E.graph) return "\"ok\":false,\"error\":\"no project loaded\"";
    // a measurement of the song may share a plug-in and is waited for; a picture of a clip has none, is only told to stop, and play starts at once
    if (E.bounceShares.load()) bounceYield();
    if (exportInWay()) return "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"";   // task NB, export
    E.outPub = -1; E.stopReq = false; E.seekReq = (long long)std::llround(beat * framesPerBeat()); E.modQ = 0;   // task SLF: Free modulators start again
    { const long long wf = (long long)std::llround(inMs * E.rate.load() / 1000.0); NPC.play(wf, E.rate.load()); E.waitFrames = wf; }   // task NP 29: the count-in set first, then the head start
    E.playing = true;
    if (E.source.load() != 4) { stopSocket(); quiesce(); E.source = 4; }
    return "\"ok\":true,\"beat\":" + jnum(beat);
}
static void stopNow(bool hush) {   // task VKS: hush ends every sound now
    if (E.devGone.load() && E.playing.load()) {   // the device is unplugged: its thread never runs the fade, so the transport stops here
        const int was = E.source.load(); quiesce(); E.playing = false; E.stopReq = false; E.fade = 0; E.source = was; E.outPub = -1;
        return;
    }
    if (hush) E.hushReq = true; else if (E.playing.load()) E.stopReq = true;
}
// beats; a < b when on (the command checks its numbers first)
static void loopSet(bool on, double a, double b) {
    const double fpb = framesPerBeat();
    if (on) { E.loopB = -1; E.loopA = std::llround(a * fpb); E.loopB = std::llround(b * fpb); } else { E.loopA = -1; E.loopB = -1; }
}
// task NUI1: the status answer's body, for the command and thal::status
static std::string statusFull() {
    std::string pl;
#ifdef AL_WITH_VST3
    pl = ",\"plugins\":" + vst3ListJson() + ",\"pluginsKept\":" + tf(E.plugKeep.load()) + ",\"keepQuanta\":" + std::to_string(E.keepQuanta.load());   // task NB RL1: per plug-in: instance, active, processing, blocks, idleMs
#endif
    pl += ",\"played\":" + std::to_string(E.plN.load());
    { int low = 0; if (BusGraph* g = E.graph) for (size_t i = 0; i < g->nodes.size(); i++) low += g->isLow((int)i); pl += ",\"low\":" + std::to_string(low); }   // tracks that are heard at once now
    { const uint64_t oq = E.ovsQuanta.load(); pl += ",\"standing\":{\"quanta\":" + std::to_string(oq) + ",\"nodesAvg\":" + jnum(oq ? std::round(E.ovsNodes.load() * 10.0 / oq) / 10 : 0) + ",\"full\":" + std::to_string(E.ovsFull.load()) + ",\"off\":" + tf(E.ovsOff) + ",\"pings\":" + std::to_string(E.pings.load()) + "}"; }   // task OVS   // task NB H29: the page's played tracks found in the project
    std::lock_guard<std::mutex> g(E.devLock);
    pl += ",\"costs\":" + costsJson(E.dev ? deviceInfo(E.dev).buffer : 0);   // task NB costs (UF, FT-F37)
    return statusJson() + pl;
}
static void startEngine() {
    E.ovsOff = getenv("AL_OVS_OFF") != nullptr;   // task OVS: every node renders while stopped, as before (a comparison)
    SincTable::get();   // built here, not on the device's thread the first time follow mode reads (review C2)
    out::start();       // task NB-R4b: the writer thread (review C9)
    // (task NUI1: std::cin.tie(nullptr) is alengine's, alengine_main.cpp)
    { std::lock_guard<std::mutex> g(E.fmtM); E.fmtRun = true; }
    E.fmtThread = std::thread(formatWorker);
    { std::lock_guard<std::mutex> g(E.pendLock); E.pendRun = true; } E.pendThread = std::thread(nbPendWorker);   // task NB 1.03
    { std::lock_guard<std::mutex> g(E.noteM); E.noteRun = true; E.notes.clear(); }
    E.noteThread = std::thread(watchWorker);
    E.watcher.start(onWatch, nullptr);
    E.mtRun = true; E.mtThread = std::thread(meterLoop);   // task NB, meters
#ifdef __APPLE__
    const char* backend = "coreaudio";
#elif defined(AL_WASAPI)
    const char* backend = "wasapi";   // task NB N3 W2: Windows' shared mode (common/wasapi.cpp)
#elif defined(AL_ALSA)
    const char* backend = "alsa";   // Linux (common/alsa.cpp)
#else
    const char* backend = "null";
#endif
    say("{\"ev\":\"ready\",\"engine\":\"alengine 1.86\",\"devices\":\"" + std::string(backend) + "\",\"rateContract\":true,\"protocol\":1,\"pv\":1,\"pgraph\":1,\"pvr\":1,\"ping\":1,\"pid\":" + std::to_string((int)getpid()) + "}");
    // task NB (the user's report of 30 Nov: the test app did not quit): the engine never outlives the app. If the app
    // is gone (it was force quit, or crashed, and our stdin stays open because a child holds it) the engine ends
    // within a quarter of a second; and a shutdown that hangs (a device or a plug-in that does not let go) is cut
    // short after 1.5 s.
    // (task NUI1: the watch on the parent process is alengine's, alengine_main.cpp)
    // task NB, 0.9: a plug-in that changed its latency (its window, a mode switch) gets delay compensation again
    // (0.91: and a built-in device whose latency follows a knob, on every build, not only with VST3)
    E.latRun = true;
    E.latThread = std::thread([] {
        uint64_t devSeen = 0;
        while (E.latRun.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
#ifdef AL_WITH_VST3
            if (E.latRun.load()) for (const std::string& l : vst3AraPump(true)) say(l);   // task ARA: analysis progress, changed edits, the plug-in's Play/Stop (nothing without an ARA plug-in)
#endif
            std::lock_guard<std::mutex> g(E.cmdM);
            if (E.latRun.load()) lowTick(false);
            if (!E.latRun.load() || !E.graph || !E.doc.head) continue;
            {   // task NB 0.91: once the knob has stood for a quarter second (a drag does not redo it every tick)
                const uint64_t sq = E.devLatSeq.load();
                if (sq != E.devLatDone.load() && sq == devSeen && !exporting() && E.source.load() == 4) {
                    const int was = E.source.load();
                    stDrain(); E.stSwap = true; quiesce(); stDrained();   // as a reload (task SM): the frames rendered ahead play out, a callback in here waits: no gap
                    const int ch = E.graph->relatency();
                    E.graphLead = (double)E.graph->sourceDelay();
                    if (E.tbOn.load()) { tbAlloc(); tbResolveDecl(); E.tbRearm = E.playing.load() && E.tbK > 0; }   // the playback path runs ahead again from the next callback (task HVO)
                    E.source = was; E.stSwap = false; E.devLatDone = sq; E.devLatRuns++;
                    say("{\"ev\":\"devlatency\",\"latencyFrames\":" + std::to_string(E.graph->sourceDelay()) + ",\"nodes\":" + std::to_string(ch) + "}");
                }
                devSeen = sq;
            }
#ifdef AL_WITH_VST3
            const std::vector<std::string> rl = vst3TakeReload();   // task NB RL1: restartComponent(kReloadComponent)
            if (!rl.empty() && !exporting()) {
                const int was = E.source.load(); quiesce(); std::string rs;
                for (const auto& k : rl) rs += (rs.empty() ? "" : ",") + std::string("{") + vst3Renew(k) + "}";
                E.source = was;
                say("{\"ev\":\"plugreload\",\"done\":[" + rs + "]}");
            }
            const std::string ch = vst3TakeLatencyJson();
            if (ch.empty()) continue;
            const std::string r = loadAgain();
            say("{\"ev\":\"pluglatency\",\"changed\":" + ch + ",\"latencyFrames\":" + std::to_string(E.graph ? E.graph->sourceDelay() : 0) + ",\"reloaded\":" + tf(r.compare(0, 9, "\"ok\":true") == 0) + "}");
#endif
        }
    });
}
// task NUI1: one command line (protocol 1, docs/native-state-protocol.md), answered through say(). False after "quit".
static bool commandLine(const std::string& line) {
    if (line.empty()) return true;
    std::unique_lock<std::mutex> cmdLock(E.cmdM);   // task NB, 0.9
    Msg m;
    // task NB-R4 (review A10): "req" comes back in the answer, so a caller matches answers by number, not by name
    if (!parseMsg(line, m)) {
        std::string rq; size_t k = line.find("\"req\":");
        if (k != std::string::npos) { char* e = nullptr; double v = strtod(line.c_str() + k + 6, &e); if (e != line.c_str() + k + 6 && std::isfinite(v)) rq = ",\"req\":" + jnum(v); }
        say("{\"re\":\"?\"" + rq + ",\"ok\":false,\"error\":\"not a JSON object\"}"); return true;
    }
    std::string c = m.str("cmd"), rq;
    { double v = 0; std::string e; if (m.has("req") && numArg(m, "req", -9007199254740991.0, 9007199254740991.0, false, v, e)) rq = ",\"req\":" + jnum(v); }
    std::string re = "{\"re\":" + jstr(c) + rq + ",";
#ifdef AL_WITH_VST3
    for (const std::string& l : vst3AraPump(false)) say(l);   // task ARA: where no window loop runs, the ARA plug-ins report on the commands' thread
#endif
    { std::lock_guard<std::mutex> l(E.cmdNameM); E.cmdName = c; } E.cmdSinceNs.store(steadyNs(), std::memory_order_relaxed);   // task OVS: what 'ping' reports
    struct CmdDone { ~CmdDone() { E.cmdSinceNs.store(0, std::memory_order_relaxed); std::lock_guard<std::mutex> l(E.cmdNameM); E.cmdName.clear(); } } cmdDone;
    if (c == "ping") { say(pingJson(rq)); return true; }   // a ping the reader did not catch (never, kept for safety)
    if (c == "devices") say(re + "\"defaultOutput\":" + std::to_string(defaultOutputDevice()) + ",\"defaultInput\":" + std::to_string(defaultInputDevice()) + ",\"devices\":" + devicesJson(listDevices()) + "}");
    else if (c == "formats") { double x = 0; std::string e; if (m.has("id") && !m.has("uid") && !numArg(m, "id", 1, 4294967295.0, true, x, e)) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); return true; }
        uint32_t d = m.has("uid") ? deviceByUid(m.str("uid")) : m.has("id") ? (uint32_t)x : E.dev.load(); say(re + "\"formats\":" + formatsJson(d) + "}"); }
    else if (c == "open") say(re + openDevice(m) + "}");
    else if (c == "close") { { std::lock_guard<std::mutex> g(E.pendLock); E.pending = false; E.pendGen++; } closeDevice(true); say(re + "\"ok\":true}"); }   // task NB 1.03: ends a wait
    else if (c == "volume") {
        // task NB-R4 (review C6): a ramp, never a jump; louder than the device has been only with "confirm":true
        double want = 0, cur = -1; std::string e; uint32_t dev = E.dev.load();
        if (!numArg(m, "value", 0, 1, false, want, e)) { getVolume(dev, cur); say(re + "\"ok\":false,\"error\":" + jstr(e) + ",\"value\":" + jnum(cur) + "}"); return true; }
        if (!getVolume(dev, cur)) { bool ok = setVolume(dev, want, e); say(re + "\"ok\":" + tf(ok) + ",\"error\":" + jstr(e) + ",\"value\":-1}"); return true; }
        double ceil = ceilingOf(dev); if (ceil < 0) { raiseCeiling(dev, cur); ceil = ceilingOf(dev); }
        if (want > ceil + 1e-6 && !m.flag("confirm")) {
            say(re + "\"ok\":false,\"needsConfirm\":true,\"ceiling\":" + jnum(ceil) + ",\"value\":" + jnum(cur) + ",\"error\":" + jstr("louder than this device has been (" + jnum(ceil) + "): ask the user, then send it again with confirm") + "}");
            return true;
        }
        if (m.flag("confirm")) raiseCeiling(dev, want);
        stopRamp(); E.ramping = true;
        E.rampThread = std::thread([dev, cur, want] {
            double x = cur; const double step = 0.02;
            while (!E.rampStop.load()) {
                if (std::fabs(want - x) <= step) x = want; else x += want > x ? step : -step;
                std::string er; setVolume(dev, x, er);
                if (x == want) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));   // the last step's own event passes while ramping is still set
            E.ramping = false;
            double v = -1; getVolume(dev, v); bool mu = false; getMute(dev, mu);
            { std::lock_guard<std::mutex> g(E.watchM); E.volSaid = v; E.muteSaid = (int)mu; }   // task VKS
            say("{\"ev\":\"volume\",\"value\":" + jnum(v) + ",\"mute\":" + tf(mu) + ",\"ramped\":true}");
        });
        int steps = (int)std::ceil(std::fabs(want - cur) / 0.02);
        say(re + "\"ok\":true,\"error\":\"\",\"value\":" + jnum(cur) + ",\"target\":" + jnum(want) + ",\"ramping\":true,\"rampMilliseconds\":" + std::to_string(steps * 5) + ",\"ceiling\":" + jnum(ceilingOf(dev)) + "}");
    }
    else if (c == "mute") { bool ok = setMute(E.dev, m.flag("on")); bool mu = false; getMute(E.dev, mu); say(re + "\"ok\":" + tf(ok) + ",\"mute\":" + tf(mu) + "}"); }
    else if (c == "source") {
        // task NB-R2: every switch stops the socket's thread first and waits for the device's thread to leave
        // render (quiesce), so nothing touches the ring or the file while they are replaced (review C1)
        std::string t = m.str("type"), err, extra; bool ok = true;
        if (t == "tone") { stopSocket(); E.source = 1; }
        else if (t == "file") {
            Wav w; ok = wavRead(m.str("path"), w, err) && w.ch == 2;
            // task NB-R4b: a file at another rate than the device would play at the wrong speed and pitch; refused unless anyRate
            if (ok && !m.flag("anyRate") && (double)w.sr != E.rate.load()) { ok = false; err = "the file is at " + std::to_string(w.sr) + " Hz but the device runs " + jnum(E.rate.load()) + " Hz"; }
            if (ok) { stopSocket(); quiesce(); E.file = w; E.filePos = 0; E.source = 2; } else if (err.empty()) err = "needs a stereo 32-bit float WAV";
        }
        else if (t == "socket") {
            double dr = E.rate.load(); if (!(dr > 0)) dr = 48000;
            double pr = m.num("pageRate", 0), pf = 40, hm = 120, lp = 2000; std::string be;
            // task NB-R4 (review C10): the ring's sizes come from these, so they are checked first (the ring holds 2 s)
            if (m.has("prefillMs") && !numArg(m, "prefillMs", 1, 1000, false, pf, be)) { ok = false; err = be; }
            if (ok && m.has("highMs") && !numArg(m, "highMs", 2, 1900, false, hm, be)) { ok = false; err = be; }
            if (ok && hm <= pf) { ok = false; err = "highMs must be above prefillMs"; }
            if (ok && m.has("limitPpm") && !numArg(m, "limitPpm", 0, 20000, false, lp, be)) { ok = false; err = be; }
            if (!ok) { say(re + "\"ok\":false,\"error\":" + jstr(err) + ",\"type\":\"socket\"}"); return true; }
            if (!(pr > 0)) { ok = false; err = "the page's sample rate is missing (pageRate); the device runs " + jnum(dr) + " Hz"; }
            else if (pr != dr) { ok = false; err = "the page renders at " + jnum(pr) + " Hz but the device runs " + jnum(dr) + " Hz: make the page's AudioContext at " + jnum(dr) + " Hz"; }
            extra = ",\"pageRate\":" + jnum(pr) + ",\"deviceRate\":" + jnum(dr);
            if (ok) {
                stopSocket(); quiesce();
                E.ring.init((size_t)(dr * 2), (size_t)(dr * pf / 1000), (size_t)(dr * hm / 1000));
                E.ring.rate = dr; E.ring.follow = m.str("clock") == "follow";   // task NB-N2b: "exact" (default) or "follow"
                E.ring.steer.limit = lp / 1e6;
                E.pageRate = pr; E.rateOk = true; E.mismatchFrames = 0;
                ok = startSocket(m.str("path"), err);
                if (ok) E.source = 3;
            }
        } else { stopSocket(); quiesce(); }
        say(re + "\"ok\":" + tf(ok) + ",\"error\":" + jstr(err) + ",\"type\":" + jstr(t) + extra + "}");
    }
    // task NB, the bridge: the project and its transport
    else if (c == "project" && exportInWay()) say(re + "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"}");   // task NB, export
    else if (c == "project") say(re + loadProject(m.str("path")) + "}");
    else if (c == "edit" && exportInWay()) say(re + "\"ok\":false,\"exporting\":true,\"error\":\"exporting\"}");
    else if (c == "edit") {   // task W2-C: the song after an edit, from a file (the app hands it over in memory: thal::applyScene)
        SceneDoc d; std::string e;
        if (!readScene(m.str("path"), d, e)) say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); else { if (E.doc.head) d.dir = E.doc.dir; say(re + applyScene(d, false) + "}"); }
    }
    else if (c == "bounce") { const std::string r = bounceStart(m, re); if (!r.empty()) say(re + r + "}"); }   // task NB, export (answered when the file is written)
    else if (c == "freeze") { const std::string r = freezeCmd(m, re); if (!r.empty()) say(re + r + "}"); }   // the automatic background freeze (parts/freeze.inc)
    else if (c == "bouncecancel") { const bool was = E.bouncing.load(); E.bounceCancel = true; say(re + "\"ok\":true,\"wasExporting\":" + tf(was) + "}"); }
    else if (c == "auto") say(re + setAuto(m.str("list")) + "}");
    else if (c == "autobase") { const std::string r = autoBase(m); if (!rq.empty()) say(re + r + "}"); }   // a modulated knob in the hand (fire and forget)
    else if (c == "pgraph") say(re + pgraphCmd(m) + "}");   // task VE7: the modulation graph
    else if (c == "pvsub") say(re + pvsubCmd(m) + "}");     // task VE8: the value report
    else if (c == "px") { const std::string r = pxCmd(m); if (!rq.empty()) say(re + r + "}"); }   // task VE7: external sources (fire and forget)
    else if (c == "input") say(re + inputCmd(m) + "}");   // task NB, recording
    else if (c == "record") say(re + recordCmd(m) + "}");
    else if (c == "hear") say(re + hearCmd(m) + "}");   // task NTE, Sing to notes
    else if (c == "monitor") say(re + monitorCmd(m) + "}");   // alengine 0.17, input monitoring
    else if (c == "vxin") say(re + monitorCmd(m, true) + "}");   // task NP 25 (alengine 0.89): monitoring with mode "add"
    else if (c == "early") say(re + earlyCmd(m) + "}");   // sound from before Record (parts/early.inc)
    else if (c == "retro") say(re + retroCmd(m) + "}");   // task NP 26 (alengine 0.98): the Capture panel's sound buffer
    else if (c == "rectest") {   // alengine 0.16: tests only (AL_REC_TEST=1): hold the input back for holdMs (a stall)
        double ms = 0; std::string e;
        if (!getenv("AL_REC_TEST")) say(re + "\"ok\":false,\"error\":\"tests only\"}");
        else if (!numArg(m, "holdMs", 0, 10000, false, ms, e)) say(re + "\"ok\":false,\"error\":" + jstr(e) + "}");
        else { E.inHoldNs = steadyNs() + (int64_t)(ms * 1e6); say(re + "\"ok\":true}"); }
    }   // task NB, automation in the engine
    else if (c == "live") { const std::string r = queueLive(m); if (!rq.empty() || r.compare(0, 9, "\"ok\":true") != 0) say(re + r + "}"); }   // task NB, live notes
    else if (c == "mpe") { const std::string r = queueMpe(m); if (!rq.empty() || r.compare(0, 9, "\"ok\":true") != 0) say(re + r + "}"); }   // task NP 23, live MPE
    else if (c == "ajob") {   // task CPP (alengine 1.65): a job on the job threads; with "req" answered when it is done
        if (rq.empty()) { al::aj::runner().push([m]() { al::aj::run(m); }); say(re + "\"ok\":true,\"queued\":true}"); }
        else al::aj::runner().push([m, re]() { say(re + al::aj::run(m) + "}"); });
    }
    else if (c == "clips") say(re + clipsCmd(m) + "}");   // task NB launch (alengine 0.56)
    else if (c == "caps") say(re + "\"ok\":true,\"instIn\":true,\"userDev\":true,\"vxk\":true,\"listen\":true,\"listenCeil\":true,\"tone\":true,\"roundtrip\":true,\"outpair\":true,\"scriptDev\":true,\"scriptInst\":true,\"devRead\":true,\"devGr\":true,\"devDuck\":true,\"where\":true,\"click\":true,\"clickLevels\":4,\"mpe\":true,\"instDr\":true,\"eqSpec\":true,\"drMax\":64,\"devOut2\":true,\"voiceIn\":true,\"retro\":true,\"cin\":true,\"sendPre\":true,\"clipEnv\":true,\"effIn\":true,\"cortex\":true,\"cortexIn\":true,\"cortexV2\":true,\"cortexBody\":true,\"sing\":true,\"singh\":true,\"synapse\":true,\"preview\":true,\"ajob\":[\"wave\",\"hits\",\"listen\",\"map\",\"warp\",\"cx\",\"a2m\",\"cpe\"]}");   // task CPP 1.69: a2m, cpe   // task CPP 1.68: cx   // task CPP 1.67: warp   // task CPP 1.66: hits, listen, map   // task SNG5 1.64: singh   // task RV-E1 1.60: synapse   // task SNG3 1.54: sing   // task CX-E4 1.53: cortexBody   // task CX-E3 1.52: cortexV2   // task CX-E2 1.51: cortexIn   // task CX-E1 1.50: cortex   // task NB 1.33: effIn   // task NB 1.25: clipEnv   // task NB 1.24: sendPre   // task NP 29: cin   // task NP 26: retro   // task NP 25: voiceIn   // NB 0.84: devOut2   // NB 0.81: drMax   // task PW 3: devGr; PW 3b: devDuck; NB 0.79: instDr
    else if (c == "cin") {   // task NP 29 (alengine 1.14): the count-in's clicks for the next 'play'
        std::string e; bool ok = true; al::np::CinSet* S = nullptr;
        if (m.has("on") && !m.flag("on")) NPC.put(nullptr);
        else if (m.has("before")) {
            S = new al::np::CinSet();
            const double gn = m.has("gain") ? m.num("gain", -1) : 0.5;
            if (!std::isfinite(gn) || gn < 0 || gn > 4) { ok = false; e = "gain is 0 to 4"; }
            ok = ok && al::pw::clickB64(m.str("hi"), S->s[0], e) && al::pw::clickB64(m.str("lo"), S->s[1], e) && (!m.has("s3") || al::pw::clickB64(m.str("s3"), S->s[2], e)) && (!m.has("s4") || al::pw::clickB64(m.str("s4"), S->s[3], e)) && al::np::cinBefore(m.str("before"), *S, e);   // alengine 1.79: s3, s4
            if (ok) { S->gain = (float)gn; NPC.put(S); } else delete S;
        }
        if (!ok) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); return true; }
        say(re + "\"ok\":true,\"armed\":" + std::to_string(NPC.pending ? NPC.pending->sec.size() : 0) + ",\"sets\":" + std::to_string(NPC.sets.load()) + ",\"taken\":" + std::to_string(NPC.taken.load()) + ",\"fired\":" + std::to_string(NPC.fired.load()) + ",\"missed\":" + std::to_string(NPC.missed.load()) + "}"); }
    else if (c == "click") {   // task PW 5 (alengine 0.76): the metronome's click in the engine
        std::string e; bool ok = true;
        if (m.has("gain")) { const double gn = m.num("gain", -1); if (!std::isfinite(gn) || gn < 0 || gn > 4) { ok = false; e = "gain is 0 to 4"; } }
        al::pw::ClickSet* S = nullptr;
        if (ok && m.has("on")) {
            S = new al::pw::ClickSet();
            if (m.flag("on")) ok = al::pw::clickB64(m.str("hi"), S->s[0], e) && al::pw::clickB64(m.str("lo"), S->s[1], e) && (!m.has("s3") || al::pw::clickB64(m.str("s3"), S->s[2], e)) && (!m.has("s4") || al::pw::clickB64(m.str("s4"), S->s[3], e)) && al::pw::clickAt(m.str("at"), *S, e);   // alengine 1.79: s3, s4
        }
        if (!ok) { delete S; say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); return true; }
        if (m.has("gain")) PWK.gain.store((float)m.num("gain", 0.5));
        size_t nb = S ? S->b.size() : 0; if (S) PWK.hand(S);
        say(re + "\"ok\":true,\"clicks\":" + std::to_string(nb) + ",\"sets\":" + std::to_string(PWK.sets.load()) + ",\"taken\":" + std::to_string(PWK.taken.load()) + ",\"fired\":" + std::to_string(PWK.fired.load()) + ",\"gain\":" + jnum(PWK.gain.load()) + "}"); }
    else if (c == "where") {   // task NP 22 (alengine 0.73): the song's second heard now, for MIDI clock and time code sent by the page
        const DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo();
        const long long lat = (long long)(d.latency + d.safetyOffset + d.streamLatency + d.buffer), pub = E.outPub.load();
        const double rate = E.rate.load(); const bool pl = E.playing.load();
        const double age = pub >= 0 ? (double)(steadyNs() - E.outPubNs.load()) * 1e-9 : 0;
        if (!pl || pub < 0 || !(rate > 0) || age > 0.5 || age < 0)
            say(re + "\"ok\":true,\"playing\":" + tf(pl) + ",\"heard\":null,\"latencyFrames\":" + std::to_string(lat) + ",\"rate\":" + jnum(rate) + "}");
        else say(re + "\"ok\":true,\"playing\":true,\"heard\":" + jnum(((double)pub + age * rate - (double)lat) / rate) + ",\"frame\":" + std::to_string(pub) +
                 ",\"ageUs\":" + std::to_string((long long)std::llround(age * 1e6)) + ",\"latencyFrames\":" + std::to_string(lat) + ",\"rate\":" + jnum(rate) + "}");
    }
    else if (c == "listen") {   // task NP 15b (alengine 0.62): the listening stage on what the project plays
        const int md = al::np::listenMode(m.has("mode") ? m.str("mode") : std::string("stereo")); const double bal = m.num("bal", 0); double npCe = NAN, npTr = 0;
        if (md < 0) say(re + "\"ok\":false,\"error\":\"mode is stereo, mono, side, sub or small\"}");
        else if (!std::isfinite(bal) || bal < -100 || bal > 100) say(re + "\"ok\":false,\"error\":\"bal is -100 to 100\"}");
        else if (!al::np::ceilParse(m.has("ceil"), m.str("ceil"), npCe)) say(re + "\"ok\":false,\"error\":\"ceil is -24 to 0 dB (null or left out: off)\"}");   // task NP 18
        else if (!al::np::trimParse(m.has("trim"), m.str("trim"), npTr)) say(re + "\"ok\":false,\"error\":\"trim is -24 to 0 dB (left out: none)\"}");   // Mixer part 3: Match loudness
        else { NPL.want.store(al::np::listenPack(md, m.flag("mono"), m.flag("swap"), m.flag("dim"), m.flag("dc"), (int)std::lround(bal)));
               NPL.trimWant.store((int)std::lround(npTr * 100));
               NPL.ceilWant.store(std::isfinite(npCe) ? (int)std::lround(npCe * 100) : al::np::kCeilOff);   // task NP 18 (alengine 0.65): the safety ceiling
               NPL.changes++; say(re + "\"ok\":true,\"word\":" + std::to_string(NPL.want.load()) + ",\"ceil\":" + (std::isfinite(npCe) ? jnum(npCe) : std::string("null")) + ",\"trim\":" + jnum(npTr) + "}"); } }
    else if (c == "tone") {   // Settings > Audio: the test tone
        const int ty = al::np::toneType(m.has("type") ? m.str("type") : std::string("sine")); const double hz = m.num("hz", 447), db = m.num("db", -24);
        if (ty < 0) say(re + "\"ok\":false,\"error\":\"type is sine, sweep, pink, white or lr\"}");
        else if (!(hz >= 20 && hz <= 20000) || !(db >= -60 && db <= 0)) say(re + "\"ok\":false,\"error\":\"hz is 20 to 20000, db -60 to 0\"}");
        else { NPT.type = ty; NPT.hz = (float)hz; NPT.gain = (float)std::pow(10.0, db / 20); NPT.on = m.flag("on"); say(re + "\"ok\":true,\"on\":" + tf(NPT.on.load()) + "}"); } }
    else if (c == "outlevel") {   // the level the output starts at
        const double lv = m.num("level", 1), sec = m.num("sec", 0), from = m.num("from", -1);
        if (!(lv >= 0 && lv <= 1) || !(sec >= 0 && sec <= 60) || !(from <= 1)) say(re + "\"ok\":false,\"error\":\"level is 0 to 1, sec 0 to 60\"}");
        else { if (!m.flag("peek")) NPO.set(lv, sec, from);   // peek: only what it is now (checks)
               say(re + "\"ok\":true,\"now\":" + jnum(NPO.now.load()) + "}"); } }
    else if (c == "outpair") {   // which two of the device's outputs play (0 = 1 and 2)
        const double p = m.num("pair", 0);
        if (!(p >= 0 && p <= 31)) say(re + "\"ok\":false,\"error\":\"pair is 0 to 31\"}");
        else { al::outPair() = (int)p; const int n = E.dev ? deviceInfo(E.dev).outChannels : 0; say(re + "\"ok\":true,\"pair\":" + std::to_string((int)p) + ",\"there\":" + tf(((int)p + 1) * 2 <= n || p == 0) + ",\"channels\":" + std::to_string(n) + "}"); } }
    else if (c == "listenstate") say(re + "\"ok\":true,\"word\":" + std::to_string(NPL.want.load()) + ",\"ceil\":" + std::to_string(NPL.ceilWant.load()) + ",\"trim\":" + std::to_string(NPL.trimWant.load()) + "}");   // what the listening stage was told last (checks)
    else if (c == "running") {   // Settings > Audio, "Running now": the device part of 'status' only, cheap enough for twice a second
        std::lock_guard<std::mutex> g(E.devLock); const DeviceInfo d = E.dev ? deviceInfo(E.dev) : DeviceInfo(); const int f = al::outFirst(d.outChannels);
        say(re + "\"ok\":true,\"open\":" + tf(E.isOpen.load()) + ",\"device\":" + jstr(d.name) + ",\"uid\":" + jstr(d.uid) + ",\"rate\":" + jnum(d.rate) + ",\"songRate\":" + jnum(E.graph ? E.graph->sr : 0) + ",\"buffer\":" + std::to_string(d.buffer) + ",\"lowBuffer\":" + std::to_string(gLowB.set)
            + ",\"latencyFrames\":" + std::to_string(d.latency + d.safetyOffset + d.streamLatency + d.buffer) + ",\"outChannels\":" + std::to_string(d.outChannels) + ",\"outFirst\":" + std::to_string(f + 1)
            + ",\"overloads\":" + std::to_string(E.stream.overloads.load()) + ",\"deviceSkips\":" + std::to_string(E.stream.clockSkips.load()) + ",\"onTheWire\":" + jstr(d.physicalFormat) + "}"); }
    else if (c == "recoffset") {
        const double v = m.num("ms", 0);
        if (!(v >= -1000 && v <= 1000)) say(re + "\"ok\":false,\"error\":\"ms is -1000 to 1000\"}");
        else { gRecOffMs = v; say(re + "\"ok\":true,\"ms\":" + jnum(v) + "}"); } }
    else if (c == "roundtrip") say(re + tripCmd(m) + "}");   // answers at once; {"ev":"roundtrip"} says the result
    else if (c == "vxk") {   // task NP 13b (alengine 0.61): a Mouth Kit track's gate, window, teaching and examples
        al::JValue v; std::string e; const bool ok = al::parseJson(m.str("cfg"), v, e) && v.t == al::JValue::Object && al::inst::vxkSetCfg(m.str("track"), v, e);
        say(re + (ok ? std::string("\"ok\":true}") : "\"ok\":false,\"error\":" + jstr(e.empty() ? "cfg is not an object" : e) + "}")); }   // task NP 13 (alengine 0.57): what this engine can do
    else if (c == "pv") { const std::string r = pvCmd(m); if (!rq.empty()) say(re + r + "}"); }   // task VE3: values by handle (fire and forget)
    else if (c == "ph") { const std::string r = phCmd(m); if (!rq.empty()) say(re + r + "}"); }
    else if (c == "pmap") say(re + pmapCmd(m) + "}");
    else if (c == "lat") say(re + "\"ok\":true," + latJson() + "}");
    else if (c == "devwatch") {   // task W1-E: {"n":"<node>","i":<the scene's fx index>,"on":true} listens to one device of the playing project; "on":false answers what it heard and stops
        BusGraph* g = E.graph; const int ni = g ? g->find(m.str("n")) : -1, i = (int)m.num("i", -1);
        if (ni < 0 || i < 0 || i >= (int)g->nodes[ni].fxMap.size() || g->nodes[ni].fxMap[i] < 0 || !g->nodes[ni].chain) { say(re + "\"ok\":false,\"error\":\"no such device\"}"); return true; }
        auto& C = *g->nodes[ni].chain; const int k = g->nodes[ni].fxMap[i];
        if (m.flag("on")) { C.watch = -1; C.watchIn = 0; C.watchOut = 0; C.watch = k; say(re + "\"ok\":true}"); }
        else { const bool was = C.watch.exchange(-1) == k; say(re + "\"ok\":" + tf(was) + ",\"in\":" + jnum(was ? C.watchIn.load() : 0) + ",\"out\":" + jnum(was ? C.watchOut.load() : 0) + "}"); }
    }
    else if (c == "levels") say(re + lvCmd(m) + "}");   // the level at each device of the track in sight (parts/levels.inc)
    else if (c == "difference") say(re + dfCmd(m) + "}");   // hear only what an effect changes (parts/difference.inc)
    else if (c == "params") say(re + queueParams(m.str("list"), (uint64_t)std::max(0.0, m.num("seq", 0))) + "}");   // task NB, live knobs
    else if (c == "play") {
        double beat = 0, inMs = 0; std::string e;
        if ((m.has("beat") && !numArg(m, "beat", 0, 1e7, false, beat, e)) || (m.has("inMs") && !numArg(m, "inMs", 0, 30000, false, inMs, e))) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); return true; }
        say(re + playAt(beat, inMs) + "}");
    }
    else if (c == "stop") { stopNow(m.flag("hush", false)); say(re + "\"ok\":true}"); }   // task VKS: "hush":true ends every sound now
    else if (c == "twobuf") {   // task NB H26: {"cmd":"twobuf","on":true,"aheadMs":40,"live":"[\"<track id>\",...]"}
        double ah = E.tbAheadMs.load(); std::string e;
        if (m.has("aheadMs") && !numArg(m, "aheadMs", 3, 250, false, ah, e)) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); return true; }
        const bool on = m.has("on") ? m.flag("on") : E.tbOn.load();
        const int thr = std::max(0, std::min((int)al::NodePool::MAXT, m.has("threads") ? (int)m.num("threads", 0) : E.tbThreads.load()));   // "Processing threads": 0 = automatic
        const bool other = E.tbThreads.exchange(thr) != thr;
        if (on != E.tbOn.load() || ah != E.tbAheadMs.load() || (other && on)) {
            const int was = E.source.load(); quiesce();
            E.tbOn = on; E.tbAheadMs = ah; E.tbState = on ? 1 : 0;
            tbAlloc();
            if (on && !E.tbThRun.load()) { E.tbThRun = true; E.tbThread = std::thread(tbWorker); }
            E.source = was;
            if (E.playing.load() && E.graph) E.seekReq = E.playFrame.load();   // the playback nodes were ahead: every node to where the sound is
        }
        int nd = -1;
        if (m.has("live")) { { std::lock_guard<std::mutex> l(E.tbDeclM); E.tbDeclIds = m.str("live").empty() ? "[]" : m.str("live"); } nd = tbResolveDecl(); frzDeclared(); }
        say(re + "\"ok\":true" + (nd >= 0 ? ",\"liveTracks\":" + std::to_string(nd) : std::string()) + tbJson() + "}");
    }
    else if (c == "played") {   // reduced latency: {"ids":"[...]"} the tracks that may be played, {"now":"[...]"} those about to be (armed), {"on":bool}
        { std::lock_guard<std::mutex> l(E.plM); if (m.has("ids")) E.plIds = m.str("ids").empty() ? "[]" : m.str("ids"); if (m.has("now")) E.plNow = m.str("now").empty() ? "[]" : m.str("now"); }
        if (m.has("on")) E.lowWay = m.flag("on") ? 1 : 0;
        const int n = plResolve(); frzDeclared(); if (m.str("now").size() > 2) lowTick(true);
        say(re + "\"ok\":true,\"played\":" + std::to_string(n) + "}");
    }
    else if (c == "loop") {
        double a = 0, b = 0; std::string e; const bool on = m.flag("on");
        if (on && (!numArg(m, "a", 0, 1e7, false, a, e) || !numArg(m, "b", 0, 1e7, false, b, e) || b <= a)) { say(re + "\"ok\":false,\"error\":" + jstr(e.empty() ? "the loop's end must be after its start" : e) + "}"); return true; }
        loopSet(on, a, b);
        say(re + "\"ok\":true,\"on\":" + tf(on) + "}");
    }
    else if (c == "parts") say(re + partsCmd(m.str("list")) + "}");   // Live with parts (parts/live.inc)
    else if (c == "setnext") {   // Live's set list (parts/setlist.inc), as the app's typed calls: {"scene":path,"auto":"[..]","parts":"{..}","id":N} prepares, {"drop":true}, {"take":N}; every answer has the state
        std::string r = "\"ok\":true", err;
        if (m.flag("drop")) setDrop();
        else if (m.has("take")) r = setTake((uint32_t)std::max(0.0, m.num("take")));
        else if (m.has("scene")) { SceneDoc d; if (readScene(m.str("scene"), d, err)) setPrepare(d, m.str("auto"), m.str("parts"), (uint32_t)std::max(0.0, m.num("id"))); else r = "\"ok\":false,\"error\":" + jstr(err); }
        uint32_t id = 0; std::string why; bool clash = false; const int st = setState(id, why, clash);
        say(re + r + ",\"state\":" + std::to_string(st) + ",\"id\":" + std::to_string(id) + ",\"clash\":" + tf(clash) + ",\"why\":" + jstr(why) + ",\"tail\":" + tf(BRG.tail.load() != nullptr) + ",\"tailLate\":" + std::to_string(BRG.late.load()) + "}");
    }
    else if (c == "clock") { std::string mo = m.str("mode"); bool ok = mo == "follow" || mo == "exact"; if (ok) { E.ring.requestSteerReset(); E.ring.follow = mo == "follow"; } say(re + "\"ok\":" + tf(ok) + ",\"mode\":" + jstr(E.ring.follow.load() ? "follow" : "exact") + "}"); }
    else if (c == "status") say(re + statusFull() + "}");   // the stream's format text may be rewritten by the format worker (task NB-R4b)
    else if (c == "reset") { resetCounters(); say(re + "\"ok\":true}"); }
    else if (c == "selftest") selftest();
#ifdef AL_WITH_VST3
    else if (c == "plugins") {   // the scan takes seconds to a minute: on its own thread, answered when done
        auto split = [&](const std::string& s, char c) { std::vector<std::string> v; size_t a = 0; while (a < s.size()) { size_t b = s.find(c, a); if (b == std::string::npos) b = s.size(); if (b > a) v.push_back(s.substr(a, b - a)); a = b + 1; } return v; };
        PlugScan w; w.folders = split(m.str("folders"), '|'); w.more = split(m.str("more"), '|'); w.timeoutS = (int)m.num("timeout", 30);
        for (auto& f : split(m.str("formats"), ',')) w.formats.insert(f);
        for (auto& l : split(m.str("known"), '\n')) if (const size_t t = l.find('\t'); t != std::string::npos) w.known[l.substr(0, t)] = l.substr(t + 1);
        w.onStep = [](int done, int all, const std::string& name) { say("{\"ev\":\"scan\",\"done\":" + std::to_string(done) + ",\"all\":" + std::to_string(all) + ",\"name\":" + jstr(name) + "}"); };
        std::thread([re, w]() { say(re + "\"ok\":true," + vst3ScanJson(E.selfExe, w) + "}"); }).detach();
    }
    else if (c == "plugstate") say(re + "\"ok\":true," + vst3StateJson(m.str("key"), m.flag("all")) + "}");
    else if (c == "pluglist") say(re + "\"ok\":true,\"loaded\":" + vst3ListJson() + "}");
    else if (c == "plugrenew") {   // task NB RL1: 'Try again' on the device panel: the plug-in is switched off and on again
        bounceYield();   // task W1-E
        if (exporting()) say(re + "\"ok\":false,\"error\":\"an export is running: try again when it is done\"}");
        else { const int was = E.source.load(); quiesce(); const std::string r = vst3Renew(m.str("key")); E.source = was; say(re + r + "}"); }
    }
    else if (c == "plugparams") say(re + vst3ParamsJson(m.str("key")) + "}");   // task VRC (alengine 1.55): the device panel's parameters and presets
    else if (c == "plugset") say(re + vst3SetJson(m.str("key"), m.has("id"), m.num("id", 0), m.num("v", 0), m.str("list")) + "}");
    else if (c == "plugload") say(re + vst3LoadJson(m.str("key"), m.str("state")) + "}");
    else if (c == "plugvals") say(re + vst3ValsJson(m.str("key")) + "}");
    else if (c == "plugpreset") say(re + vst3PresetJson(m.str("key"), (int)m.num("i", -1), m.str("ref")) + "}");
    else if (c == "ara") say(re + vst3AraJson(m.str("action"), m.str("key"), m.has("docs") ? m.str("docs") : m.str("clips"), m.str("clip")) + "}");   // task ARA: edits saved/read, selection, notes
    else if (c == "editor") {   // task NB, 0.9: the plug-in's own window
        const std::string a = m.has("action") ? m.str("action") : std::string("open");
        PlugEditorArgs ex;   // task NB N1 part 2: the in-app panel
        ex.inApp = m.flag("inapp"); ex.shown = m.has("shown") ? m.flag("shown") : true; ex.zoom = m.num("zoom", 0); ex.file = m.str("file");
        ex.fr.x = m.num("x", NAN); ex.fr.y = m.num("y", NAN); ex.fr.w = m.num("w", NAN); ex.fr.h = m.num("h", NAN); ex.fr.show = m.has("show") ? m.flag("show") : true; ex.fr.cuts = m.str("cuts");
        say(re + vst3EditorJson(m.str("key"), a, [](const std::string& k) { say("{\"ev\":\"editor\",\"key\":" + jstr(k) + ",\"open\":false}"); }, ex) + "}");
    }
#endif
#ifndef __APPLE__
    // the null device only: change a pretend device as another program would ({"change":"rate","value":96000})
    else if (c == "null") { double x = 0; std::string e; if (m.has("id") && !numArg(m, "id", 1, 4294967295.0, true, x, e)) { say(re + "\"ok\":false,\"error\":" + jstr(e) + "}"); return true; }
        e = nullExternal(m.str("change"), m.num("value", 0), m.has("id") ? (uint32_t)x : E.dev.load()); say(re + "\"ok\":" + tf(e.empty()) + ",\"error\":" + jstr(e) + "}"); }
#endif
    else if (c == "tap") {   // task NB FX run 47: a Loudness or Meter device's Reset (integrated loudness, range, maxima start again)
        if (m.has("want")) {   // the app: the devices whose samples it draws now ("" = none)
            auto& tg = tap::registry(); std::lock_guard<std::mutex> l(tg.m); al::eqs::split(m.str("want"), tg.want); say(re + "\"ok\":true,\"shown\":" + std::to_string(tg.want.size()) + "}");
        }
        else if (m.str("id").empty()) say(re + "\"ok\":false,\"error\":\"id is missing\"}");
        else { { auto& tg = tap::registry(); std::lock_guard<std::mutex> l(tg.m); if (tg.resets.size() < 64) tg.resets.push_back(m.str("id")); } say(re + "\"ok\":true}"); }
    }
    else if (c == "eqspec") {   // task EQS S1 (alengine 0.80): the Pro EQs whose spectrum the page shows
        const size_t k = al::eqs::ask(m.str("ids"), m.str("pre")); const al::eqs::Reader& q = al::eqs::reader();
        say(re + "\"ok\":true,\"shown\":" + std::to_string(k) + ",\"reports\":" + std::to_string(q.reports) + ",\"usPerReport\":" + jnum(q.reports ? std::round(q.ns / 1e3 / q.reports * 10) / 10 : 0) + "}");
    }
    else if (c == "spectrum") {   // the app's analyser: the tracks it shows (core/spec_taps.h)
        const int k = al::sptap::ask(m.str("ids")); const al::sptap::Reader& q = al::sptap::reader();
        say(re + "\"ok\":true,\"shown\":" + std::to_string(k) + ",\"reports\":" + std::to_string(q.reports) + ",\"usPerReport\":" + jnum(q.reports ? std::round(q.ns / 1e3 / q.reports * 10) / 10 : 0) + "}");
    }
    else if (c == "meters") { if (m.has("on")) E.mtWanted = m.flag("on"); if (m.has("scopes")) E.scWanted = m.flag("scopes"); if (m.flag("reset", false)) E.luReset = true;
        if (m.has("watch")) {   // task MWV: "id,id" (at most three), "" = none
            std::vector<std::string> ids; std::string w = m.str("watch"), one;
            for (size_t i = 0; i <= w.size(); i++) { if (i == w.size() || w[i] == ',') { if (!one.empty() && ids.size() < (size_t)WATCHN) ids.push_back(one); one.clear(); } else one += w[i]; }
            std::lock_guard<std::mutex> l(E.waM); E.waIds.swap(ids); E.waVer.fetch_add(1); }
        say(re + "\"ok\":true,\"on\":" + tf(E.mtWanted.load()) + "}"); }   // task NB, meters
    else if (c == "preview") {   // task NGP2: a one-shot sound outside the song (pv_preview.h)
        if (m.flag("stop", false)) { std::lock_guard<std::mutex> pl(gPreviewLock); PVW.stop(); say(re + "\"ok\":true}"); return true; }
        Wav w; std::string err; const double gn = m.has("gain") ? m.num("gain", -1) : 0.8;
        bool ok = std::isfinite(gn) && gn >= 0 && gn <= 4;
        if (!ok) err = "gain is 0 to 4";
        ok = ok && wavRead(m.str("path"), w, err) && w.ch >= 1 && w.frames() > 1;
        if (ok && w.frames() > (size_t)w.sr * 600) { ok = false; err = "a preview is at most 10 minutes"; }
        uint64_t id = 0;
        if (ok) {
            auto* S = new al::pv::Sound(); const size_t n = w.frames(); S->L.resize(n); if (w.ch > 1) S->R.resize(n);
            for (size_t i = 0; i < n; i++) { S->L[i] = w.data[i * w.ch]; if (w.ch > 1) S->R[i] = w.data[i * w.ch + 1]; }
            S->rate = w.sr; S->gain = (float)gn; { std::lock_guard<std::mutex> pl(gPreviewLock); id = PVW.play(S); }
            if (!id) { ok = false; err = "too many previews waiting"; }
        } else if (err.empty()) err = "needs a 32-bit float WAV";
        say(re + "\"ok\":" + tf(ok) + (ok ? ",\"id\":" + std::to_string(id) : ",\"error\":" + jstr(err)) + "}");
    }
    else if (c == "roomtest") {   // the Stage's test sound (mix/sp_test.h)
        thal::RoomTest t; std::string err; int ns = 0, nr = 0, nw = 0;
        const al::stage::TestSoundInfo* TS = al::stage::testSounds(ns); const al::stage::RoomDef* RD = al::stage::rooms(nr); const al::stage::Material* WM = al::stage::wallMaterials(nw);
        t.on = m.flag("on"); t.again = m.flag("again", false); t.round = m.flag("round", false);
        auto number = [&](const char* key, double& v) { const std::string s = m.str(key); char* e = nullptr; v = std::strtod(s.c_str(), &e); return !s.empty() && e && *e == 0 && std::isfinite(v); };
        // a name from the list, or its place in it
        auto pick = [&](const char* key, int n, const std::function<const char*(int)>& idOf, int def, int& out) {
            out = def; if (!m.has(key)) return true;
            const std::string s = m.str(key); double v = 0;
            for (int i = 0; i < n; i++) if (s == idOf(i)) { out = i; return true; }
            if (number(key, v) && v >= 0 && v < n && v == std::floor(v)) { out = (int)v; return true; }
            err = std::string(key) + " is not known"; return false;
        };
        auto num = [&](const char* key, double lo, double hi, double def, double& out) {
            out = def; if (!m.has(key)) return true;
            double v = 0;
            if (!number(key, v) || v < lo || v > hi) { err = std::string(key) + " is " + jnum(lo) + " to " + jnum(hi); return false; }
            out = v; return true;
        };
        bool ok = pick("sound", ns, [&](int i) { return TS[i].id; }, 0, t.sound) && pick("room", nr, [&](int i) { return RD[i].id; }, 1, t.room) && pick("wall", nw, [&](int i) { return WM[i].id; }, 0, t.wall);
        if (ok && m.has("out")) { const std::string o = m.str("out"); if (o == "headphones" || o == "1") t.headphones = true; else if (o != "speakers" && o != "0") { ok = false; err = "out is speakers or headphones"; } }
        ok = ok && num("x", -60, 60, 0, t.x) && num("y", -60, 60, 2, t.y) && num("z", -10, 40, 0, t.z) && num("turn", -120, 120, 8, t.turnSec) && num("db", -60, 6, -6, t.db)
                && num("size", 0.5, 2, 1, t.size) && num("tail", 50, 200, 100, t.tailPct) && num("amt", -24, 12, 0, t.amtDb);
        if (m.flag("peek", false)) {   // changes nothing: what sounds now, and where it is
            double x = 0, y = 0, z = 0; const bool live = thal::roomTestWhere(x, y, z);
            say(re + "\"ok\":true,\"live\":" + tf(live) + ",\"on\":" + tf(SPT.on.load()) + ",\"x\":" + jnum(x) + ",\"y\":" + jnum(y) + ",\"z\":" + jnum(z) + ",\"starts\":" + std::to_string(SPT.starts.load()) + "}");
            return true;
        }
        if (ok) { err = thal::roomTest(t); ok = err.empty(); }
        say(re + "\"ok\":" + tf(ok) + (ok ? std::string(",\"on\":") + tf(t.on) + ",\"sound\":" + jstr(TS[t.sound].id) + ",\"starts\":" + std::to_string(SPT.starts.load()) : std::string(",\"error\":") + jstr(err)) + "}");
    }
    else if (c == "quit") { std::string e; partsSet("", e); say(re + "\"ok\":true}"); return false; }
    else say(re + "\"ok\":false,\"error\":\"unknown command\"}");
    return true;
}
// every thread the engine started ends, the device closes, every line said so far is written
static void shutdownEngine() {
    E.latRun = false;   // task NB 0.91: the latency watcher runs on every build
    { std::lock_guard<std::mutex> g(E.cmdM); }
    if (E.latThread.joinable()) E.latThread.join();
#ifdef AL_WITH_VST3
    vst3CloseAllWindows();
#endif
    E.bounceCancel = true; if (E.bounceThread.joinable()) E.bounceThread.join();   // task NB, export: a running export stops
    E.mtRun = false; if (E.mtThread.joinable()) E.mtThread.join();   // task NB, meters
    if (E.recRun.load()) { Msg off; off.v["off"] = "true"; recordCmd(off); }   // task NB, recording: the takes are closed
    NPX.cancel = true; if (gTripThread.joinable()) gTripThread.join();
    E.input.stop();
    E.source = 0;
    setShutdown();   // the set list: the next song's thread and the one that rings out
    quiesce(); E.tbThRun = false; if (E.tbThread.joinable()) E.tbThread.join(); E.tbPool.reset();   // task NB H26
    delete E.pvTab.exchange(nullptr); E.pvOld.clear();   // task VE3
    delete E.graph; E.graph = nullptr;
#ifdef AL_WITH_VST3
    vst3AraShutdown();   // task ARA: documents, their plug-ins, then uninitializeARA (nothing without an ARA plug-in)
#endif
    stopRamp();
    stopSocket();
    E.watcher.stop();
    { std::lock_guard<std::mutex> g(E.noteM); E.noteRun = false; } E.noteCv.notify_all();
    if (E.noteThread.joinable()) E.noteThread.join();
    { std::lock_guard<std::mutex> g(E.pendLock); E.pendRun = false; E.pending = false; } E.pendCv.notify_all();   // task NB 1.03
    if (E.pendThread.joinable()) E.pendThread.join();
    { std::lock_guard<std::mutex> g(E.fmtM); E.fmtRun = false; } E.fmtCv.notify_all();
    if (E.fmtThread.joinable()) E.fmtThread.join();
    closeDevice(true);
    out::stop();   // every line said so far is written before the engine exits
}
