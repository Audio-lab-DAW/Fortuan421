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
static std::string bounceStart(const Msg& m, const std::string& re) {
    if (exportInWay()) return "\"ok\":false,\"error\":\"an export is already running\"";
    if (E.bounceThread.joinable()) E.bounceThread.join();   // done, or a background one that just got told to stop
    const bool bg = m.flag("bg");   // task NTE: a picture made while the song stands; whatever the user does next wins
    if (bg && E.playing.load()) return "\"ok\":false,\"playing\":true,\"error\":\"playing\"";
    const std::string scene = m.str("scene").empty() ? E.projPath : m.str("scene"), outp = m.str("out");
    if (scene.empty()) return "\"ok\":false,\"error\":\"no project to export\"";
    if (outp.empty()) return "\"ok\":false,\"error\":\"out (the file to write) is missing\"";
    double from = 0, to = 0, tail = 0, rate = E.rate.load() > 0 ? E.rate.load() : 48000; std::string e;
    if ((m.has("from") && !numArg(m, "from", 0, 1e7, false, from, e)) || !numArg(m, "to", 0, 1e7, false, to, e) ||
        (m.has("tail") && !numArg(m, "tail", 0, 60, false, tail, e)) || (m.has("rate") && !numArg(m, "rate", 8000, 384000, true, rate, e))) return "\"ok\":false,\"error\":" + jstr(e);
    if (!(to > from)) return "\"ok\":false,\"error\":\"the export's end must be after its start\"";
    auto t0 = std::chrono::steady_clock::now();
    std::unique_ptr<BusGraph> g(new BusGraph());
    std::vector<std::string> skipped; std::string err; size_t sceneFrames = 0;
    SceneOpts o; o.lenient = true; o.sr = rate; o.quantum = 128; o.skipped = &skipped; o.cache = &E.audioCache;
    if (!loadScene(scene, *g, sceneFrames, {}, err, o)) return "\"ok\":false,\"error\":" + jstr(err);
    // task VE7: the export's own parameter table and graph. "pmap" (+ "pgen"), "pv" (bases and values, as the 'pv' command's "e") and
    // "pgraph" (as the 'pgraph' command's "g") come with the export; without "pgraph" and "auto" the playing project's graph is used
    // (its 'pgraph' text against its 'pmap' text, or its 'auto' lanes). Values come only with the export ("pv") or from the scene's
    // own file: the playing table's values are never copied (a value set another way since would be overwritten by an older one).
    // "auto" given = lanes the old way. The same value law as live, by construction.
    std::string amiss, aerr, pmiss, perr; int pok = 0; std::unique_ptr<ParamTable> XTu; Eng::AutoSet* AS = nullptr;
    const bool pgArg = m.has("pgraph"), usePg = pgArg || (!m.has("auto") && E.pgOn);
    if (m.has("pmap") || (usePg && !E.pmapText.empty())) {
        XTu = pmapBuild(m.has("pmap") ? m.str("pmap") : E.pmapText, (uint64_t)std::max(0.0, m.num("pgen", (double)E.pmapGen)), g.get(), pmiss, pok, perr);
        if (!XTu) return "\"ok\":false,\"error\":" + jstr(perr);
        if (m.has("pv")) { int n = 0, unk = 0, badN = 0; pvPost(XTu.get(), m.str("pv"), n, unk, badN); }
    }
    if (usePg) { AS = resolveGraph(pgArg ? m.str("pgraph") : E.pgText, g.get(), XTu.get(), amiss, aerr); if (!AS) return "\"ok\":false,\"error\":" + jstr("pgraph: " + aerr); }
    else { AS = resolveAuto(m.has("auto") ? m.str("auto") : E.autoText, g.get(), amiss, aerr, XTu.get()); if (!AS) return "\"ok\":false,\"error\":" + jstr("auto: " + aerr); }
    mgFlags(nullptr, AS);
    ParamTable* XT = XTu.release();   // freed by the export's thread (or below, when it does not start)
    const double loadMs = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const double fpb = g->sr * 60.0 / g->ctx.lineBpm();
    const long long f0 = std::llround(from * fpb), n = std::llround((to - from) * fpb) + std::llround(tail * g->sr);
    if (n <= 0 || n > 0x1fffffffLL) { delete AS; delete XT; return "\"ok\":false,\"error\":\"the export is too long for one WAV file\""; }
    FILE* f = fopen(outp.c_str(), "wb");
    if (!f || !wavFloatHeader(f, (int)g->sr, (uint32_t)n)) { if (f) fclose(f); delete AS; delete XT; return "\"ok\":false,\"error\":" + jstr("cannot write " + outp); }
    // playback stops (a VST3 plug-in is shared by the playing project and this copy: never both at once): the 5 ms fade,
    // then the device's thread is taken off the project and put back on it stopped (silence, the graph not touched)
    if (E.playing.load()) { E.stopReq = true; for (int i = 0; i < 100 && E.playing.load(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(1)); std::this_thread::sleep_for(std::chrono::milliseconds(12)); }
    E.bounceBg = bg; E.bouncing = true; E.bounceCancel = false;
    if (!bg) { const int was = E.source.load(); quiesce(); E.playing = false; E.stopReq = false; E.fade = 0; E.source = was; E.outPub = -1; }
    if (E.bounceThread.joinable()) E.bounceThread.join();
    std::string sk = "["; for (size_t i = 0; i < skipped.size(); i++) sk += (i ? "," : "") + jstr(skipped[i]); sk += "]";
    BusGraph* G = g.release();
    E.bounceThread = std::thread([G, AS, XT, f, f0, n, re, outp, sk, amiss, loadMs, bg]() {
        al::npsg::quiet() = true;   // task NP 21: an export never reports read-outs
        auto t1 = std::chrono::steady_clock::now(), tp = t1;
        const int Q = G->quantum; const long long lat = G->sourceDelay();
        std::vector<float> qL(Q), qR(Q), io; io.reserve(8192 * 2);
        long long skip = lat, done = 0, renderPos = f0; uint64_t nonFinite = 0; float peak = 0; bool ok = true, cancelled = false;
        G->seek((size_t)f0);   // the graph's sources start 'lat' frames late (delay compensation): that much more is rendered and dropped
        if (XT) { int direct = 0; for (int s : XT->used) pvTake(XT, G, s, 1, direct); }   // task VE7: the export's table: its values into this graph (a graph target's becomes its base)
        while (done < n) {
            if (E.bounceCancel.load()) { cancelled = true; break; }
            applyAutoSet(AS, G, renderPos, false, 0, nullptr, (double)(renderPos - f0) / G->sr);   // task SLF: Free modulators from the export's start
            G->renderQuantum((size_t)renderPos, qL.data(), qR.data());
            renderPos += Q;
            for (int i = 0; i < Q && done < n; i++) {
                if (skip > 0) { skip--; continue; }
                float a = qL[i], b = qR[i];
                if (!std::isfinite(a)) { a = 0; nonFinite++; } if (!std::isfinite(b)) { b = 0; nonFinite++; }
                const float pa = std::max(std::fabs(a), std::fabs(b)); if (pa > peak) peak = pa;
                io.push_back(a); io.push_back(b); done++;
            }
            if (io.size() >= 8192 * 2) { if (fwrite(io.data(), 4, io.size(), f) != io.size()) { ok = false; break; } io.clear(); }
            const auto now = std::chrono::steady_clock::now();
            if (!bg && std::chrono::duration<double>(now - tp).count() > 0.2) { tp = now; say("{\"ev\":\"bounce\",\"done\":" + jnum(std::round((double)done / (double)n * 1000) / 1000) + "}"); }
        }
        if (ok && !cancelled && !io.empty() && fwrite(io.data(), 4, io.size(), f) != io.size()) ok = false;
        ok = fclose(f) == 0 && ok;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
        const double sr = G->sr;
        delete G; delete AS; delete XT;
        E.bounces++;
        if (cancelled || !ok) unlink(outp.c_str());
        E.bouncing = false;
        if (cancelled) say(re + "\"ok\":false,\"cancelled\":true,\"error\":\"cancelled\"}");
        else if (!ok) say(re + "\"ok\":false,\"error\":" + jstr("could not write " + outp + " (is the disk full?)") + "}");
        else say(re + "\"ok\":true,\"path\":" + jstr(outp) + ",\"frames\":" + std::to_string(n) + ",\"rate\":" + jnum(sr) + ",\"latencyFrames\":" + std::to_string(lat) +
                 ",\"peak\":" + jnum(peak) + ",\"nonFinite\":" + std::to_string(nonFinite) + ",\"loadMs\":" + jnum(std::round(loadMs * 10) / 10) + ",\"renderMs\":" + jnum(std::round(ms * 10) / 10) +
                 ",\"realtime\":" + jnum(ms > 0 ? std::round((double)n / sr * 1000.0 / ms * 10) / 10 : 0) + ",\"skipped\":" + sk + ",\"autoMissing\":[" + amiss + "]}");
    });
    return "";   // answered by the thread
}

