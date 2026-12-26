// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// task NB FX run 47: the analysis devices' part of a meter line. Per device of the playing project (by the page's id): the
// Loudness and Meter readings of every 100 ms hop that ended since the last line ("m", the page's al-meter messages), and
// for the Spectrum, Tuner and Meter the frames that passed (16-bit, base64, at most 8192 frames a line). The readings'
// state is kept by id, so reloading the project (a knob that rebuilds, another device added) does not restart them.
struct TapRead {
    struct St { std::weak_ptr<tap::Ring> ring; uint64_t rd = 0; tap::Meter met; double rate = 0; int kind = 0; std::chrono::steady_clock::time_point seen; };
    std::map<std::string, St> st; std::vector<int16_t> pcm;
    // what passed through each device since the last call: to(id, its state, frames that passed). text: the readings as JSON (st.met.out)
    // and the samples in pcm; else the readings in got, and in lr the samples of the devices the app asked for
    std::vector<tap::Reading> got; std::vector<float> lr;
    template <class To> void each(double rate, bool text, To to) {
        std::vector<std::shared_ptr<tap::Ring>> live; std::vector<std::string> resets; std::set<std::string> want;
        { auto& g = tap::registry(); std::lock_guard<std::mutex> l(g.m);
          for (auto& w : g.list) if (auto r = w.lock()) live.push_back(r);
          resets.swap(g.resets); if (!text) want = g.want; }
        if (live.empty() && st.empty()) return;
        const auto now = std::chrono::steady_clock::now();
        for (auto& r : live) {   // newest last: a project being loaded takes over its ids
            St& s = st[r->id];
            if (s.ring.lock() != r) { s.ring = r; s.rd = r->w.load(std::memory_order_acquire); }   // task NB 1.31: weak (a device built for a reload and dropped by task SM's hand-over no longer holds the id)
            if (s.kind != r->kind) { s.kind = r->kind; s.rate = 0; }
            s.seen = now;
        }
        for (auto& id : resets) { if (id == "*") for (auto& q : st) q.second.met.reset(); else if (auto it = st.find(id); it != st.end()) it->second.met.reset(); }
        for (auto it = st.begin(); it != st.end();) {
            St& s = it->second;
            if (now - s.seen > std::chrono::seconds(10)) { it = st.erase(it); continue; }   // the device was removed
            const std::shared_ptr<tap::Ring> rp = s.ring.lock(); if (!rp) { ++it; continue; }
            tap::Ring& r = *rp; const uint64_t w = r.w.load(std::memory_order_acquire);
            if (w - s.rd > tap::Ring::N / 2) s.rd = w - tap::Ring::N / 2;
            const uint64_t n = w - s.rd;
            const bool meas = s.kind == tap::LOUD || s.kind == tap::MEASURE, smp = s.kind != tap::LOUD && (text || want.count(it->first));
            if (meas && s.rate != rate) { s.met.setRate(rate); s.rate = rate; }
            s.met.out.clear(); got.clear(); s.met.to = text ? nullptr : &got;
            const uint64_t from = n > 8192 ? w - 8192 : s.rd;
            pcm.clear(); lr.clear();
            if (meas || smp) for (uint64_t f = s.rd; f < w; f++) {
                const size_t k = (size_t)f & (tap::Ring::N - 1); const float l = r.L[k], rr = r.R[k];
                if (meas) s.met.push(l, rr);
                if (!smp || f < from) continue;
                if (!text) { lr.push_back(l); lr.push_back(rr); continue; }
                pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, l)) * 32767.f)); pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, rr)) * 32767.f));
            }
            s.rd = w;
            to(it->first, s, n);
            ++it;
        }
    }
    std::string line(double rate) {
        std::string out;
        each(rate, true, [&](const std::string& id, St& s, uint64_t n) {
            if (!n && s.met.out.empty()) return;
            out += (out.empty() ? "" : ",") + jstr(id) + ":{\"k\":" + std::to_string(s.kind) + ",\"n\":" + std::to_string(n);
            if (!s.met.out.empty()) out += ",\"m\":[" + s.met.out + "]";
            if (!pcm.empty()) out += ",\"s\":\"" + base64((const uint8_t*)pcm.data(), pcm.size() * sizeof(int16_t)) + "\"";
            out += "}";
        });
        return out.empty() ? "" : ",\"tap\":{" + out + "}";
    }
    // the same for the app
    void read(double rate, std::vector<thal::MeterFrame::Tap>& out) {
        each(rate, false, [&](const std::string& id, St&, uint64_t) {
            if (got.empty() && lr.empty()) return;
            thal::MeterFrame::Tap t; t.id = id; t.lr = lr;
            for (const tap::Reading& q : got)
                t.readings.push_back({(float)q.M, (float)q.S, (float)q.I, (float)q.LRA, (float)q.tpL, (float)q.tpR, (float)q.pkL, (float)q.pkR, (float)q.corr, (float)q.btL, (float)q.btR,
                                      (float)q.msL, (float)q.msR, {q.gp, q.gp + q.gc * 2}, {q.wv, q.wv + q.wc * 2}});
            out.push_back(std::move(t));
        });
    }
};

// the n-th string of a JSON list of strings (the scene's node ids)
static std::string nthId(const std::string& list, int n) {
    for (size_t p = 0; p < list.size();) {
        const size_t a = list.find('"', p); if (a == std::string::npos) break;
        size_t b = a + 1; while (b < list.size() && list[b] != '"') b += list[b] == '\\' ? 2 : 1;
        if (n-- == 0) return list.substr(a + 1, b - a - 1);
        p = b + 1;
    }
    return "";
}

// task NB, meters (alengine 0.14): about 60 times a second one {"ev":"meters"} line: per node (the scene's order, ids sent
// with each new project and every 2 s) peak and RMS per channel and correlation, after the fader and pan; on the master
// the same plus the true peak (4x), momentary and short-term LUFS, and the samples played since the last line (16-bit,
// base64, at most 4096 frames) for the page's spectrum, stereo field and scopes. Off the device's thread: it only hands
// over sums. Once the song stands and nothing has sounded for two seconds, one line every 250 ms: until then the pictures
// that still fall or scroll after Stop get every line, as while the song plays (Ilja, 26 Dec 2026).
// task W2-C: with a typed sink (thal::setMeters, the app) every number goes over as it is (thal::MeterFrame) and no text is made;
// without one (alengine, the tests) the line is written from the same numbers.
static std::function<void(thal::MeterFrame&)> gMeterSink;   // set before the thread starts
static void meterLoop() {
    const bool typed = (bool)gMeterSink; thal::MeterFrame F;
    dsp::LoudnessMeter lu; dsp::TruePeak tpl, tpr; float tpMax = 0; double luI = -70, luRange = 0; int luN = 0;
    double luRate = 0; uint64_t rd = 0, sentGen = UINT64_MAX; int quietN = 0;
    auto idT = std::chrono::steady_clock::now(); auto next = std::chrono::steady_clock::now();
    std::vector<int16_t> pcm; std::string line; line.reserve(16384);
    uint64_t dropSeen = E.dropN.load(); std::chrono::steady_clock::time_point dropT{};
    TapRead taps;   // task NB FX run 47
    std::vector<std::string> diIdsL;   // task NB 0.79
    std::vector<std::vector<std::string>> drIdsL; std::vector<std::string> dmIdsL; uint64_t drGen = UINT64_MAX; std::map<uint32_t, uint32_t> drSeen;   // task PW 3
    std::vector<std::string> waIds; uint32_t waVer = 0; uint64_t waGen = UINT64_MAX, waRd[WATCHN] = {}; std::vector<int16_t> waPcm;   // task MWV
    PvRep pvRep; uint64_t pvTick = 0;   // task VE8: the value report, every second meter period
    auto f4 = [](double v) { char b[24]; if (!(v > 1e-7)) return std::string("0"); snprintf(b, sizeof b, "%.4g", v); return std::string(b); };
    while (E.mtRun.load()) {
        next += std::chrono::microseconds(16667);
        std::this_thread::sleep_until(next);
        const auto now = std::chrono::steady_clock::now();
        if (now - next > std::chrono::milliseconds(100)) next = now;
        al::inst::vxkDrain([](const std::string& l) { say(l); });   // task NP 13b: the Mouth Kit's hits (playing or not)
        al::inst::vxsDrain([](const std::string& l) { say(l); });   // the Sing Synth's pitch
        al::sng::drain([](const std::string& l) { say(l); });       // the Sing device's
        al::npsg::drain([](const std::string& l) { say(l); }, E.rate.load());   // task NP 21: user and script devices' read-outs
        if (E.source.load() != 4 || !E.mtWanted.load()) { rd = E.mrW.load(std::memory_order_acquire); quietN = 0; continue; }
        const auto t0 = std::chrono::steady_clock::now();
        // the nodes' last period (handed over at the callback after the previous tick), then ask for the next one
        const uint64_t pg = E.mtPubGen.load(std::memory_order_acquire); const uint32_t nn = E.mtNodes.load(std::memory_order_relaxed);
        std::string ids; uint64_t gen;
        { std::lock_guard<std::mutex> l(E.mtIdM); gen = E.mtGen; if (gen != sentGen || now - idT > std::chrono::seconds(2)) { ids = E.mtIds; if (typed) F.ids = E.mtIdL; } }
        F.newIds = typed && !ids.empty(); F.t.clear(); F.scopes.clear(); F.watched.clear(); F.eqs.clear(); F.spectra.clear(); F.reports.clear(); F.levels.clear(); F.taps.clear();
        if (const uint64_t dn = E.dropN.load(std::memory_order_acquire); dn != dropSeen && now - dropT > std::chrono::milliseconds(500)) {   // at most two lines a second
            const uint64_t k = dn - std::min(dn, dropSeen); dropSeen = dn; dropT = now;
            std::string id; { std::lock_guard<std::mutex> l(E.mtIdM); if (E.dropGen.load(std::memory_order_relaxed) == E.mtGen) id = nthId(E.mtIds, E.dropNode.load(std::memory_order_relaxed)); }
            say("{\"ev\":\"dropout\",\"n\":" + std::to_string(k) + ",\"track\":" + jstr(id) + ",\"share\":" + jnum(std::round(E.dropLoad.load() * 100)) + ",\"all\":" + jnum(std::round(E.dropAll.load() * 100)) +
                ",\"live\":" + tf(E.dropLive.load()) + ",\"threads\":" + std::to_string(E.tbUsed.load()) + "}");
        }
        bool any = false;
        std::string t = "[";
        if (pg == gen) for (uint32_t i = 0; i < nn; i++) {
            Eng::MtSlot& m = E.mt[i];
            const float a = m.pkL.load(std::memory_order_relaxed), b = m.pkR.load(std::memory_order_relaxed);
            if (a > 1e-6f || b > 1e-6f) any = true;
            if (typed) { for (float v : {a, b, m.rmsL.load(std::memory_order_relaxed), m.rmsR.load(std::memory_order_relaxed), m.corr.load(std::memory_order_relaxed)}) F.t.push_back(v); continue; }
            t += (i ? "," : "") + f4(a) + "," + f4(b) + "," + f4(m.rmsL.load(std::memory_order_relaxed)) + "," + f4(m.rmsR.load(std::memory_order_relaxed)) + "," + jnum(std::round(m.corr.load(std::memory_order_relaxed) * 1000) / 1000);
        }
        t += "]";
        // task NB scopes (alengine 0.63): the sounding nodes' last 256 frames, about 20 times a second, as "ts":[[node index,
        // scale, base64 of 256 interleaved L R signed bytes (sample / scale * 127)], ...]; read before mtTick moves on
        std::string ts;
        { const uint32_t sp = E.scPub.load(std::memory_order_acquire);
          if (pg == gen && sp != E.scSeen) { E.scSeen = sp; uint8_t q[2 * BusNode::SCN];
            for (uint32_t i = 0; i < nn; i++) { const Eng::ScSlot& c = E.sc[i]; if (!c.ok) continue;
                float m = 1e-9f; for (int f = 0; f < BusNode::SCN; f++) m = std::max(m, std::max(std::fabs(c.L[f]), std::fabs(c.R[f])));
                const float k = 127.f / m;
                for (int f = 0; f < BusNode::SCN; f++) { q[2 * f] = (uint8_t)(int8_t)std::lrint(std::max(-127.f, std::min(127.f, c.L[f] * k))); q[2 * f + 1] = (uint8_t)(int8_t)std::lrint(std::max(-127.f, std::min(127.f, c.R[f] * k))); }
                if (typed) { F.scopes.push_back({(int)i, {(const int8_t*)q, (const int8_t*)q + sizeof q}}); continue; }
                ts += (ts.empty() ? "" : ",") + std::string("[") + std::to_string(i) + "," + f4(m) + ",\"" + base64(q, sizeof q) + "\"]";
            } } }
        E.mtTick.fetch_add(1, std::memory_order_release);
        // the master's new samples
        const double rate = E.rate.load() > 0 ? E.rate.load() : 48000;
        if (rate != luRate) { lu.setRate(rate); tpl.reset(); tpr.reset(); luRate = rate; luI = -70; luRange = 0; }
        if (E.luReset.exchange(false)) { lu.resetProgramme(); luI = -70; luRange = 0; tpMax = 0; }   // the loudness window's Reset, or another song
        uint64_t w = E.mrW.load(std::memory_order_acquire);
        if (const int b = E.mrB.load(std::memory_order_relaxed); b > 1024) {   // a big buffer comes in one go: read on at the pace it is played, or the meters stand still between two
            const double gone = (double)(steadyNs() - E.mrNs.load(std::memory_order_relaxed)) * 1e-9 * rate;
            w = std::max(rd, w - std::min(w, (uint64_t)std::max(0.0, b - gone)));
        }
        if (w - rd > Eng::MRN / 2) rd = w - Eng::MRN / 2;   // behind (a line was late): keep up
        const uint64_t n = w - rd;
        float pkL = 0, pkR = 0, tpL = 0, tpR = 0; double sl = 0, sr2 = 0, slr = 0;
        const uint64_t sendFrom = n > 4096 ? w - 4096 : rd;
        pcm.clear(); pcm.reserve((size_t)(w - sendFrom) * 2);
        for (uint64_t f = rd; f < w; f++) {
            const size_t k = (size_t)f & (Eng::MRN - 1); const float l = E.mrL[k], r = E.mrR[k];
            pkL = std::max(pkL, std::fabs(l)); pkR = std::max(pkR, std::fabs(r)); sl += (double)l * l; sr2 += (double)r * r; slr += (double)l * r;
            tpL = std::max(tpL, (float)tpl.push(l)); tpR = std::max(tpR, (float)tpr.push(r));
            if (lu.push(l, r) && ++luN >= 5) { luN = 0; luI = std::max(-70.0, lu.integrated()); luRange = lu.range(); }   // twice a second
            if (f >= sendFrom) { pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, l)) * 32767.f)); pcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, r)) * 32767.f)); }
        }
        al::sptap::master(E.mrL, E.mrR, Eng::MRN - 1, rd, w);
        rd = w;
        if (pkL > 1e-6f || pkR > 1e-6f) any = true;
        quietN = any ? 0 : quietN + 1;
        const std::string pvs = (pvTick++ & 1) ? std::string() : pvReport(pvRep);   // task VE8: 30 a second, what moved
        if (!any && !E.playing.load(std::memory_order_relaxed) && quietN > 120 && quietN % 15 && pvs.empty()) continue;   // at rest: a line every 250 ms (task VE8: unless a value moved)
        tpL = std::max(tpL, pkL); tpR = std::max(tpR, pkR); tpMax = std::max(tpMax, std::max(tpL, tpR));
        const double k = n ? 1.0 / (double)n : 0, el = sl * k, er = sr2 * k;
        const double corr = el * er > 1e-14 ? slr * k / std::sqrt(el * er) : 0;
        if (typed) {
            const float mm[9] = {pkL, pkR, (float)std::sqrt(el), (float)std::sqrt(er), (float)corr, tpL, tpR, (float)lu.momentary(), (float)lu.shortTerm()};
            std::copy(mm, mm + 9, F.m); F.li[0] = (float)luI; F.li[1] = (float)luRange; F.li[2] = tpMax; F.rate = rate; F.playing = E.playing.load(); F.pcm = pcm;
            if (F.newIds) { sentGen = gen; idT = now; }
        }
        else line = "{\"ev\":\"meters\",\"g\":" + std::to_string(gen) + ",\"sr\":" + jnum(rate) + ",\"n\":" + std::to_string(n) + ",\"playing\":" + tf(E.playing.load()) + ",\"t\":" + t +
               ",\"m\":[" + f4(pkL) + "," + f4(pkR) + "," + f4(std::sqrt(el)) + "," + f4(std::sqrt(er)) + "," + jnum(std::round(corr * 1000) / 1000) + "," +
               f4(tpL) + "," + f4(tpR) + "," + jnum(std::round(lu.momentary() * 10) / 10) + "," + jnum(std::round(lu.shortTerm() * 10) / 10) + "]" +
               ",\"li\":[" + jnum(std::round(luI * 10) / 10) + "," + jnum(std::round(luRange * 10) / 10) + "," + f4(tpMax) + "]";   // since the last reset: integrated loudness, range, highest true peak
        if (!typed && !ids.empty()) { line += ",\"ids\":" + ids; sentGen = gen; idT = now; }
        if (!ts.empty()) line += ",\"ts\":[" + ts + "]";   // task NB scopes
        // task MWV: the watched tracks' samples since the last line, mono 16-bit: "wa":[["id","base64"], ...]
        if (waVer != E.waVer.load() || waGen != gen) {
            { std::lock_guard<std::mutex> l(E.waM); waIds = E.waIds; waVer = E.waVer.load(); }
            waGen = gen; std::string all; { std::lock_guard<std::mutex> l(E.mtIdM); all = E.mtIds; }
            for (int k = 0; k < WATCHN; k++) {
                int at = -1;
                if (k < (int)waIds.size()) { const size_t p = all.find(jstr(waIds[k])); if (p != std::string::npos) { at = 0; bool q = false; for (size_t j = 0; j < p; j++) { if (all[j] == '"') q = !q; else if (all[j] == ',' && !q) at++; } } }
                E.waIdx[k].store(at, std::memory_order_relaxed); waRd[k] = gWatch[k].w.load(std::memory_order_acquire);
            }
        }
        if (!waIds.empty()) {
            std::string wa;
            for (size_t k = 0; k < waIds.size(); k++) {
                WatchRing& r = gWatch[k]; const uint64_t rw = r.w.load(std::memory_order_acquire);
                if (rw - waRd[k] > WatchRing::N / 2) waRd[k] = rw - WatchRing::N / 2;
                if (rw == waRd[k]) continue;
                waPcm.clear();
                for (; waRd[k] < rw; waRd[k]++) waPcm.push_back((int16_t)std::lrint(std::max(-1.f, std::min(1.f, r.v[(size_t)waRd[k] & (WatchRing::N - 1)].load(std::memory_order_relaxed))) * 32767.f));
                if (typed) { F.watched.push_back({waIds[k], waPcm}); continue; }
                wa += (wa.empty() ? "[" : ",[") + jstr(waIds[k]) + ",\"" + base64((const uint8_t*)waPcm.data(), waPcm.size() * sizeof(int16_t)) + "\"]";
            }
            if (!wa.empty()) line += ",\"wa\":[" + wa + "]";
        }
        if (typed) {
            taps.read(rate, F.taps);   // the measuring devices
            for (auto& r : al::eqs::reader().read(rate)) F.eqs.push_back({std::move(r.id), std::move(r.post), std::move(r.pre)});
            for (auto& r : al::sptap::reader().read(rate)) { thal::MeterFrame::Spectrum p{std::move(r.id), std::move(r.spec), r.scale, std::move(r.frames), r.corr, {}}; std::copy(std::begin(r.col), std::end(r.col), p.col); F.spectra.push_back(std::move(p)); }
        } else {
            line += taps.line(rate);   // task NB FX run 47: the analysis devices
            line += al::eqs::reader().line(rate, [](const uint8_t* b, size_t n) { return base64(b, n); }, [](const std::string& s) { return jstr(s); });   // task EQS S1
            line += al::sptap::reader().line(rate, [](const uint8_t* b, size_t n) { return base64(b, n); }, [](const std::string& s) { return jstr(s); });   // the app's analyser
        }
        if (pg == gen) {   // task PW 3 (alengine 0.70): the devices' display reports that are new since the last line
            if (drGen != gen) { std::lock_guard<std::mutex> l(E.mtIdM); drIdsL = E.drIds; dmIdsL = E.dmIds; diIdsL = E.diIds; drGen = gen; drSeen.clear(); }
            std::string dr, di, dl; const uint32_t dn1 = std::min<uint32_t>(E.drN.load(std::memory_order_relaxed), (uint32_t)Eng::DRN);
            const int tbs = E.tbState.load(std::memory_order_acquire);   // the playback thread's table counts only while it runs (two buffers)
            const uint32_t dn = dn1 + ((tbs == 2 || tbs == 3) ? std::min<uint32_t>(E.drN2.load(std::memory_order_relaxed), (uint32_t)Eng::DRN) : 0);
            for (uint32_t j = 0; j < dn; j++) { const Eng::DrSlot& ds = j < dn1 ? E.dr[j] : E.dr2[j - dn1];
                struct { uint32_t seq; uint16_t node, slot; uint8_t n; } d{ds.seq.load(std::memory_order_relaxed), ds.node.load(std::memory_order_relaxed), ds.slot.load(std::memory_order_relaxed), (uint8_t)std::min<int>(ds.n.load(std::memory_order_relaxed), Processor::DR_MAX)};
                const bool isI = d.slot == Eng::DR_INST;   // task NB 0.79: an instrument's report, under its track's id
                const bool isL = !isI && (d.slot & Eng::DR_LEVEL); const size_t at = isL ? d.slot & ~Eng::DR_LEVEL : d.slot;   // a device's level (parts/levels.inc)
                if (isI ? d.node >= diIdsL.size() : !(isL && d.node == Eng::DR_MASTER) && d.node >= drIdsL.size()) continue;
                const std::vector<std::string>& ids = isI ? diIdsL : isL && d.node == Eng::DR_MASTER ? dmIdsL : drIdsL[d.node];
                static const std::string instId = "inst"; const bool isS = isL && at == Eng::DR_SOURCE;
                if (!isS && (isI ? d.node : at) >= ids.size()) continue;
                const std::string& id = isS ? instId : ids[isI ? d.node : at];
                if (id.empty() || !al::npsg::idOk(id)) continue;
                const uint32_t key = (uint32_t)d.node << 16 | d.slot; auto it = drSeen.find(key);
                const uint32_t was = it == drSeen.end() ? d.seq - 1 : it->second, dd = d.seq - was; if (!dd) continue; drSeen[key] = d.seq;
                if (typed && isL) { thal::MeterFrame::DeviceLevel q{id, {}}; for (int z = 0; z < 3 && z < d.n; z++) q.v[z] = ds.v[z].load(std::memory_order_relaxed); F.levels.push_back(std::move(q)); continue; }
                if (typed) {
                    F.reports.push_back({id, isI, (int)std::min<uint32_t>(dd, 16), {}}); std::vector<float>& o = F.reports.back().v;
                    for (int q = 0; q < d.n; q++) { const float vq = ds.v[q].load(std::memory_order_relaxed); o.push_back(std::isfinite(vq) ? vq : 0.f); }
                    (isI ? E.diSent : E.drSent)++; continue;
                }
                std::string& o = isI ? di : isL ? dl : dr;
                o += (o.empty() ? "" : ",") + std::string("\"") + id + "\":[" + std::to_string(std::min<uint32_t>(dd, 16));
                for (int q = 0; q < d.n; q++) { char b[24]; const float vq = ds.v[q].load(std::memory_order_relaxed); snprintf(b, sizeof b, ",%.4g", std::isfinite(vq) ? (double)vq : 0.0); o += b; }
                o += "]"; }
            if (!dr.empty()) { line += ",\"dr\":{" + dr + "}"; E.drSent++; }
            if (!dl.empty()) line += ",\"dl\":{" + dl + "}";
            if (!di.empty()) { line += ",\"di\":{" + di + "}"; E.diSent++; }
        }
        if (typed) gMeterSink(F);
        else {
        // ==== task MD native: the headroom guard (H35) ====
        { static uint64_t hgSeen = 0; const md::HgOut& ho = md::hgOut(); const uint64_t lv = ho.live.load();
          if (lv != hgSeen) { hgSeen = lv; line += ",\"mdhg\":[" + jnum(std::round(ho.t.load() * 1000) / 1000) + "," + jnum(std::round(ho.g.load() * 1000) / 1000) + "," + std::to_string(ho.id.load()) + "]"; } }
        // ==== end task MD native ====
        line += pvs;   // task VE8
        line += ",\"s\":\"" + base64((const uint8_t*)pcm.data(), pcm.size() * sizeof(int16_t)) + "\"}";
        say(line);
        }
        const uint64_t us = (uint64_t)std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - t0).count();
        E.mtMsgs++; E.mtUsSum += us; if (us > E.mtUsMax.load()) E.mtUsMax = us;
    }
}

