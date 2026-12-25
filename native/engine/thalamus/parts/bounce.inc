// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// task NB, export (alengine 0.11): see 'bounce' at the top. The scene is loaded here (command thread, tens of ms), the
// rendering runs on its own thread so status, knobs and the shell's watchdog keep their answers.
static bool wavFloatHeader(FILE* f, int sr, uint32_t frames) {
    uint32_t dl = frames * 8, u32; uint16_t u16; bool ok = fseek(f, 0, SEEK_SET) == 0;
    ok = ok && fwrite("RIFF", 1, 4, f) == 4; u32 = 36 + dl; ok = ok && fwrite(&u32, 4, 1, f) == 1; ok = ok && fwrite("WAVEfmt ", 1, 8, f) == 8;
    u32 = 16; fwrite(&u32, 4, 1, f); u16 = 3; fwrite(&u16, 2, 1, f); u16 = 2; fwrite(&u16, 2, 1, f);
    u32 = (uint32_t)sr; fwrite(&u32, 4, 1, f); u32 = (uint32_t)sr * 8; fwrite(&u32, 4, 1, f); u16 = 8; fwrite(&u16, 2, 1, f); u16 = 32; fwrite(&u16, 2, 1, f);
    ok = ok && fwrite("data", 1, 4, f) == 4; ok = ok && fwrite(&dl, 4, 1, f) == 1;
    return ok;
}
// task W1-E (Mix check): "measure":"<file>" in place of "out": no sound is written; the pass notes the level, loudness and
// spectrum of every track before and after its fader, and the level after each of its devices (dsp/al_mixmeasure.h), all in
// ONE render of the mixer. "bg":true: a render that steps aside: low thread priority, refused ("busy") while the song plays,
// records, or keys were played in the last seconds, and given up as soon as somebody presses Play or a key, loads a project,
// records or exports (bounceYield).
struct MixEar : BusGraph::Measure {
    struct Node : Chain::Tap {
        std::unique_ptr<al::mm::Meter> m; const bool* on = nullptr;
        void slot(size_t i, const float* L, const float* R, int n) override { if (*on) m->slot(i + 1, L, R, n); }   // 0 = into the devices
    };
    std::vector<std::unique_ptr<Node>> nodes; std::unique_ptr<al::mm::Meter> master; bool on = false;
    MixEar(BusGraph& g, double secs) {
        auto fft = std::make_shared<const al::mm::Plan>(g.sr);
        for (auto& nd : g.nodes) {
            std::unique_ptr<Node> n(new Node()); n->m.reset(new al::mm::Meter(nd.id, g.sr, fft, secs));
            auto& sl = n->m->t.slots; sl.push_back({"", "in"});
            if (nd.chain) {
                for (size_t k = 0; k < nd.chain->size(); k++) sl.push_back({k < nd.slotIds.size() ? nd.slotIds[k] : std::string(), nd.chain->slot(k).type});
                n->on = &on; nd.chain->tap = n.get();
            }
            nodes.push_back(std::move(n));
        }
        master.reset(new al::mm::Meter("@master", g.sr, fft, secs));
        g.measure = this;
    }
    void in(int i, const float* L, const float* R, int n) override { if (on) nodes[i]->m->slot(0, L, R, n); }
    void pre(int i, const float* L, const float* R, int n) override { if (on) nodes[i]->m->pre(L, R, n); }
    void quantum(BusGraph& g, const float* L, const float* R, int n) {
        for (size_t i = 0; i < nodes.size(); i++) nodes[i]->m->post(g.nodes[i].oL.data(), g.nodes[i].oR.data(), n);
        master->pre(L, R, n); master->post(L, R, n);
    }
    bool write(const std::string& path, double rate, double seconds) {
        al::mm::Result r; r.rate = rate; r.seconds = seconds;
        for (auto& n : nodes) r.tracks.push_back(std::move(n->m->finish()));
        r.tracks.push_back(std::move(master->finish()));
        return al::mm::write(path, r);
    }
};
// a background render makes way: it is told to stop and waited for (one quantum, a few ms)
static void bounceYield() {
    if (!E.bouncing.load() || !E.bounceBg.load()) return;
    E.bounceCancel = true;
    for (int i = 0; i < 4000 && E.bouncing.load(); i++) std::this_thread::sleep_for(std::chrono::microseconds(500));
}
// one file of an export: its own copy of the song. An export has one, or several stems at once ("more")
struct BounceRun {
    BusGraph* G = nullptr; Eng::AutoSet* AS = nullptr; ParamTable* XT = nullptr; FILE* f = nullptr; long long f0 = 0, n = 0;
    std::string out, sk = "[]", amiss; double loadMs = 0, ms = 0; long long lat = 0; float peak = 0; uint64_t nonFinite = 0; bool ok = true, cancelled = false;
    ~BounceRun() { if (f) fclose(f); delete G; delete AS; delete XT; }
};
struct BounceShare { std::atomic<long long> done{0}; long long all = 1; std::atomic<int64_t> said{0}; };   // the progress of all files together
static void bounceRender(BounceRun& r, int threads, bool bg, BounceShare& share) {
    al::npsg::quiet() = true;   // task NP 21: an export never reports read-outs
    BusGraph* G = r.G; Eng::AutoSet* AS = r.AS; ParamTable* XT = r.XT; FILE*& f = r.f; const long long n = r.n;
    auto t1 = std::chrono::steady_clock::now();
    const int Q = G->quantum; r.lat = G->sourceDelay();
    std::vector<float> qL(Q), qR(Q), io; io.reserve(8192 * 2);
    long long skip = r.lat, done = 0, renderPos = r.f0;
    std::unique_ptr<MixEar> ear; if (!f) ear.reset(new MixEar(*G, (double)n / G->sr));
    long long quanta = 0; int use = threads;
    std::unique_ptr<al::NodePool> pool;
    if (threads > 1 && G->nodes.size() > 1) { al::NodePool::Hooks h; h.begin = [](int) { al::npsg::quiet() = true; }; pool.reset(new al::NodePool(threads, h)); }
    G->seek((size_t)r.f0);   // the graph's sources start 'lat' frames late (delay compensation): that much more is rendered and dropped
    if (XT) { int direct = 0; for (int s : XT->used) pvTake(XT, G, s, 1, direct); }   // task VE7: the export's table: its values into this graph (a graph target's becomes its base)
    if (!ear) { std::vector<uint8_t> moves(G->nodes.size(), 0); for (auto& L : AS->lanes) if (L.kind == PK_VOL && L.node >= 0) moves[(size_t)L.node] = 1; G->skipUnheard(moves, AS->ties); }
    while (done < n) {
        if (E.bounceCancel.load()) { r.cancelled = true; break; }
        applyAutoSet(AS, G, renderPos, false, 0, nullptr, (double)(renderPos - r.f0) / G->sr);   // an export is pass 1 (BusNode::pass): the same song gives the same file, and its stems add up   // task SLF: Free modulators from the export's start
        if (ear) ear->on = skip < Q;   // the delay-compensation lead (whole quanta of it) is not measured
        if (pool && (quanta++ & 127) == 8) { G->sortJobs(); use = BusGraph::threadsFor(G->nsAll(), threads); }
        G->renderQuantum((size_t)renderPos, qL.data(), qR.data(), pool.get(), use);
        renderPos += Q; const long long was = done;
        if (ear && ear->on) ear->quantum(*G, qL.data(), qR.data(), Q);
        for (int i = 0; i < Q && done < n; i++) {
            if (skip > 0) { skip--; continue; }
            float a = qL[i], b = qR[i];
            if (!std::isfinite(a)) { a = 0; r.nonFinite++; } if (!std::isfinite(b)) { b = 0; r.nonFinite++; }
            const float pa = std::max(std::fabs(a), std::fabs(b)); if (pa > r.peak) r.peak = pa;
            if (f) { io.push_back(a); io.push_back(b); } done++;
        }
        if (f && io.size() >= 8192 * 2) { if (fwrite(io.data(), 4, io.size(), f) != io.size()) { r.ok = false; break; } io.clear(); }
        const long long all = share.done.fetch_add(done - was, std::memory_order_relaxed) + done - was; int64_t t = steadyNs(), last = share.said.load(std::memory_order_relaxed);
        if (!bg && t - last > 200000000LL && share.said.compare_exchange_strong(last, t)) say("{\"ev\":\"bounce\",\"done\":" + jnum(std::round((double)all / (double)share.all * 1000) / 1000) + "}");
    }
    if (ear) r.ok = r.cancelled || ear->write(r.out, G->sr, (double)n / G->sr);
    if (f && r.ok && !r.cancelled && !io.empty() && fwrite(io.data(), 4, io.size(), f) != io.size()) r.ok = false;
    if (f) { r.ok = fclose(f) == 0 && r.ok; f = nullptr; }
    r.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
}
static std::string bounceStart(const Msg& m, const std::string& re) {
    const std::string measure = m.str("measure"); const bool bg = m.flag("bg");   // tasks NTE and W1-E: made while the song stands; whatever the user does next wins
    if (bg && (E.playing.load() || E.recRun.load() || E.monLive.load() || steadyNs() - E.liveLastNs.load() < 3000000000LL))
        return "\"ok\":false,\"playing\":true,\"busy\":true,\"error\":\"playing\"";
    bounceYield();   // an earlier one in the background makes way
    if (exportInWay()) return "\"ok\":false,\"error\":\"an export is already running\"";
    if (E.bounceThread.joinable()) E.bounceThread.join();
    const std::string scene = m.str("scene").empty() ? E.projPath : m.str("scene"), outp = measure.empty() ? m.str("out") : measure;
    if (scene.empty()) return "\"ok\":false,\"error\":\"no project to export\"";
    if (outp.empty()) return "\"ok\":false,\"error\":\"out (the file to write) is missing\"";
    double from = 0, to = 0, tail = 0, rate = E.rate.load() > 0 ? E.rate.load() : 48000; std::string e;
    if ((m.has("from") && !numArg(m, "from", 0, 1e7, false, from, e)) || !numArg(m, "to", 0, 1e7, false, to, e) ||
        (m.has("tail") && !numArg(m, "tail", 0, 60, false, tail, e)) || (m.has("rate") && !numArg(m, "rate", 8000, 384000, true, rate, e))) return "\"ok\":false,\"error\":" + jstr(e);
    if (!(to > from)) return "\"ok\":false,\"error\":\"the export's end must be after its start\"";
    // the files: this one, and more stems of the same stretch ("more": [{"scene","out","auto"}, ...]) rendered side by side
    std::vector<std::unique_ptr<BounceRun>> runs;
    auto load = [&](const std::string& scene, const std::string& outp, bool hasAuto, const std::string& autoText) -> std::string {
        auto t0 = std::chrono::steady_clock::now();
        std::unique_ptr<BusGraph> g(new BusGraph());
        std::vector<std::string> skipped; std::string err; size_t sceneFrames = 0;
        SceneOpts o; o.lenient = true; o.sr = rate; o.quantum = 128; o.skipped = &skipped; o.cache = &E.audioCache;
        if (m.has("seed")) o.seed = std::to_string((long long)m.num("seed", 1));   // the same seed = the same reverbs, export after export
        if (!loadScene(scene, *g, sceneFrames, {}, err, o)) return "\"ok\":false,\"error\":" + jstr(err);
        // task VE7: the export's own parameter table and graph. "pmap" (+ "pgen"), "pv" (bases and values, as the 'pv' command's "e") and
        // "pgraph" (as the 'pgraph' command's "g") come with the export; without "pgraph" and "auto" the playing project's graph is used
        // (its 'pgraph' text against its 'pmap' text, or its 'auto' lanes). Values come only with the export ("pv") or from the scene's
        // own file: the playing table's values are never copied (a value set another way since would be overwritten by an older one).
        // "auto" given = lanes the old way. The same value law as live, by construction.
        std::string amiss, aerr, pmiss, perr; int pok = 0; std::unique_ptr<ParamTable> XTu; Eng::AutoSet* AS = nullptr;
        const bool pgArg = m.has("pgraph"), usePg = pgArg || (!hasAuto && E.pgOn);
        if (m.has("pmap") || (usePg && !E.pmapText.empty())) {
            XTu = pmapBuild(m.has("pmap") ? m.str("pmap") : E.pmapText, (uint64_t)std::max(0.0, m.num("pgen", (double)E.pmapGen)), g.get(), pmiss, pok, perr);
            if (!XTu) return "\"ok\":false,\"error\":" + jstr(perr);
            if (m.has("pv")) { int n = 0, unk = 0, badN = 0; pvPost(XTu.get(), m.str("pv"), n, unk, badN); }
        }
        if (usePg) { AS = resolveGraph(pgArg ? m.str("pgraph") : E.pgText, g.get(), XTu.get(), amiss, aerr); if (!AS) return "\"ok\":false,\"error\":" + jstr("pgraph: " + aerr); }
        else { AS = resolveAuto(hasAuto ? autoText : E.autoText, g.get(), amiss, aerr, XTu.get()); if (!AS) return "\"ok\":false,\"error\":" + jstr("auto: " + aerr); }
        mgFlags(nullptr, AS);
        ParamTable* XT = XTu.release();   // freed by the export's thread (or below, when it does not start)
        const double loadMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        const double fpb = g->sr * 60.0 / g->ctx.lineBpm();
        const long long f0 = std::llround(from * fpb), n = std::llround((to - from) * fpb) + std::llround(tail * g->sr);
        if (n <= 0 || n > 0x1fffffffLL) { delete AS; delete XT; return "\"ok\":false,\"error\":\"the export is too long for one WAV file\""; }
        FILE* f = measure.empty() ? fopen(outp.c_str(), "wb") : nullptr;
        if (measure.empty() && (!f || !wavFloatHeader(f, (int)g->sr, (uint32_t)n))) { if (f) fclose(f); delete AS; delete XT; return "\"ok\":false,\"error\":" + jstr("cannot write " + outp); }
        std::unique_ptr<BounceRun> r(new BounceRun()); r->G = g.release(); r->AS = AS; r->XT = XT; r->f = f; r->f0 = f0; r->n = n; r->out = outp; r->amiss = amiss; r->loadMs = loadMs;
        r->sk = "["; for (size_t i = 0; i < skipped.size(); i++) r->sk += (i ? "," : "") + jstr(skipped[i]); r->sk += "]";
        runs.push_back(std::move(r)); return "";
    };
    auto drop = [&](const std::string& why) { for (auto& r : runs) { if (r->f) { fclose(r->f); r->f = nullptr; unlink(r->out.c_str()); } } return why; };
    std::string bad = load(scene, outp, m.has("auto"), m.str("auto")); if (!bad.empty()) return bad;
    if (m.has("more") && measure.empty()) {
        JValue a; std::string e2; if (!parseJson(m.str("more"), a, e2) || a.t != JValue::Array) return drop("\"ok\":false,\"error\":\"more is not a list\"");
        for (auto& x : a.a) {
            if (!x["scene"].s.size() || !x["out"].s.size()) return drop("\"ok\":false,\"error\":\"more: scene or out is missing\"");
            bad = load(x["scene"].s, x["out"].s, x["auto"].t == JValue::String, x["auto"].s); if (!bad.empty()) return drop(bad);
        }
    }
    // playback stops (a VST3 plug-in is shared by the playing project and this copy: never both at once): the 5 ms fade,
    // then the device's thread is taken off the project and put back on it stopped (silence, the graph not touched)
    if (E.playing.load()) { E.stopReq = true; for (int i = 0; i < 100 && E.playing.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(1)); std::this_thread::sleep_for(std::chrono::milliseconds(12)); }
    E.bounceShares = !measure.empty(); E.bounceBg = bg; E.bounceCancel = false; E.bouncing = true;
    if (!bg) { const int was = E.source.load(); quiesce(); E.playing = false; E.stopReq = false; E.fade = 0; E.source = was; E.outPub = -1; }
    if (E.bounceThread.joinable()) E.bounceThread.join();
    E.bounceThread = std::thread([runs = std::make_shared<std::vector<std::unique_ptr<BounceRun>>>(std::move(runs)), re, bg]() {
        if (bg) al::aj::lowPriority();
        std::vector<std::unique_ptr<BounceRun>>& R = *runs; BounceShare share; share.all = 0; share.said = steadyNs(); for (auto& r : R) share.all += r->n;
        const auto t1 = std::chrono::steady_clock::now();
        // over all cores (the same bits); one in the background stays on one thread, out of everybody's way
        const int hw = std::max(1, (int)std::thread::hardware_concurrency()), threads = bg ? 1 : std::min((int)al::NodePool::MAXT, std::max(1, hw > 2 ? hw - 1 : hw));
        bool plug = false; for (auto& r : R) { for (auto& nd : r->G->nodes) plug |= nd.plug; if (al::Chain* c = r->G->masterChain.get()) for (size_t k = 0; k < c->size(); k++) plug |= c->slot(k).type == "vst3"; }
        if (bg && plug) for (int i = 0; i < 25 && !E.bounceCancel.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));   // a plug-in that just got a preset (a click in the Browser) sets itself up on threads of its own
        if (R.size() == 1 || plug) for (auto& r : R) bounceRender(*r, threads, bg, share);   // plug-ins are shared between the copies: one file after the other
        else {   // a stem is mostly one track, so each core renders a whole stem
            std::atomic<size_t> next{0}; std::vector<std::thread> team; const int k = std::min(threads, (int)R.size());
            auto work = [&]() { for (size_t i; (i = next.fetch_add(1)) < R.size();) bounceRender(*R[i], 1, bg, share); };
            for (int t = 1; t < k; t++) team.emplace_back(work);
            work(); for (auto& t : team) t.join();
        }
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
        bool ok = true, cancelled = false; std::string failed, files; const double sr = R[0]->G->sr;
        for (auto& r : R) { cancelled |= r->cancelled; if (!r->ok && failed.empty()) failed = r->out; ok = ok && r->ok; }
        for (auto& r : R) { if (cancelled || !ok) unlink(r->out.c_str()); files += (files.empty() ? "" : ",") + jstr(r->out); delete r->G; r->G = nullptr; E.bounces++; }
        const BounceRun& a = *R[0];
        E.bouncing = false;
        if (cancelled) say(re + "\"ok\":false,\"cancelled\":true,\"error\":\"cancelled\"}");
        else if (!ok) say(re + "\"ok\":false,\"error\":" + jstr("could not write " + failed + " (is the disk full?)") + "}");
        else say(re + "\"ok\":true,\"path\":" + jstr(a.out) + (R.size() > 1 ? ",\"files\":[" + files + "]" : std::string()) + ",\"frames\":" + std::to_string(a.n) + ",\"rate\":" + jnum(sr) + ",\"latencyFrames\":" + std::to_string(a.lat) +
                 ",\"peak\":" + jnum(a.peak) + ",\"nonFinite\":" + std::to_string(a.nonFinite) + ",\"loadMs\":" + jnum(std::round(a.loadMs * 10) / 10) + ",\"renderMs\":" + jnum(std::round(ms * 10) / 10) +
                 ",\"realtime\":" + jnum(ms > 0 ? std::round((double)share.all / sr * 1000.0 / ms * 10) / 10 : 0) + ",\"skipped\":" + a.sk + ",\"autoMissing\":[" + a.amiss + "]}");
    });
    return "";   // answered by the thread
}

