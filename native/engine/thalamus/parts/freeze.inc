// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone.
// ---- the automatic background freeze (22 Dec 2026): a track that costs a lot and that nobody edits plays from a recording of
// itself. The song and its scene do not change, and neither does the graph: the track's instrument and devices stay in their place
// and rest (BusGraph::frzRead), so its latency, sends, fader, pan, meters and automation of the mixer are what they were.
//
//   {"cmd":"freeze","dir":"<folder>","min":0.03,"maxMB":768,"diskMB":4096}   one step, asked while the song stands and nobody works:
//       takes over the recording made last, then starts the next one (the most expensive track first, one at a time, low priority).
//       Answer: "made":"<track>" (a recording is ready: ask again), "idle":true (nothing to do), "busy":true (not now),
//       "dirty":true (knobs moved since the last scene: send the scene first), "cancelled":true (somebody pressed Play or edited).
//   {"cmd":"freeze","off":true,"dir":"<folder>"}   every track goes back to its instrument and devices; the folder's recordings go.
//   {"cmd":"freeze","state":true}   every track: frozen or not, what it costs, why it cannot be frozen.
//
// A recording is good as long as its signature is: the track without its fader and pan, the lanes on its instrument and devices, the
// tempo, the rate, the loop, and the sound files it reads. A knob, an edit, a key, a launch or new automation on the track
// brings it back at once (BusGraph::frzThaw now); selecting, arming or opening it does too, but unheard (warm).

struct FrzIds { std::string sig, autoSig; bool ok = false; };
// the lanes on this track's instrument and devices; mods: a modulator moves one of them
static std::string frzLanes(const JValue& list, const std::string& id, bool* mods = nullptr) {
    std::string o;
    for (auto& e : list.a) {
        const std::string& k = e["k"].str(); if (e["n"].str() != id || (k != "fx" && k != "inst")) continue;
        if (mods && !e["mods"].a.empty()) *mods = true;
        stSig(e, o); o += ';';
    }
    return o;
}
// a dot with a random range: every pass is another one, a recording has only one of them. On its devices, or in its clips
static bool frzRandom(const JValue& lanes, const std::string& id, const JValue& node) {
    for (auto& e : lanes.a) { const std::string& k = e["k"].str(); if (e["n"].str() == id && (k == "fx" || k == "inst") && !e["rnd"].a.empty()) return true; }
    for (const char* f : {"clips", "aclips"}) for (auto& c : node[f].a) if (c["env"].t == JValue::Object)
        for (auto& kv : c["env"].o) for (auto& q : kv.second.a) if (q.a.size() > 3) return true;
    return false;
}
static JValue frzAutoList() { JValue a; std::string err; if (!E.autoText.empty()) parseJson(E.autoText, a, err); return a; }
static void frzFiles(const JValue& v, const std::string& dir, std::string& o) {   // the sound files a track names: their size and date
    if (v.t == JValue::Object) for (auto& kv : v.o) frzFiles(kv.second, dir, o);
    else if (v.t == JValue::Array) { if (!v.a.empty() && v.a[0].t == JValue::Number) return; for (auto& x : v.a) frzFiles(x, dir, o); }
    else if (v.t == JValue::String && v.s.size() > 4 && v.s.size() < 2000 && v.s.find('.') != std::string::npos) {
        std::error_code ec; std::filesystem::path p = std::filesystem::u8path(v.s); if (p.is_relative()) p = std::filesystem::u8path(dir) / p;
        const auto n = std::filesystem::file_size(p, ec); if (ec) return;
        const auto t = std::filesystem::last_write_time(p, ec); o += std::to_string(n) + "@" + std::to_string((long long)t.time_since_epoch().count()) + ";";
    }
}
static const char* kFrzVersion = "2";   // another number: every recording on disk is made again
static FrzIds frzIds(int ni, const JValue& lanes, long la, long lb) {
    FrzIds r; BusGraph* g = E.graph; if (!g || (size_t)ni >= E.doc.nodes.size() || !E.doc.head) return r;
    r.autoSig = frzLanes(lanes, g->nodes[(size_t)ni].id);
    std::string o = std::string(kFrzVersion) + "|" + jnum(g->sr) + "|" + std::to_string(la) + "|" + std::to_string(lb) + "|";
    for (auto& kv : E.doc.head->o) { const std::string& k = kv.first;
        if (k == "nodes" || k == "inputs" || k == "master" || k == "masterFx" || k == "masterBmono" || k == "nudgeLeadUs" || k == "frames") continue;
        o += k; o += '='; stSig(kv.second, o); }
    for (auto& kv : E.doc.nodes[(size_t)ni]->o) { const std::string& k = kv.first;
        if (k == "vol" || k == "pan" || k == "panl" || k == "panr" || k == "nudgeUs" || k == "name" || k == "id") continue;
        o += k; o += '='; stSig(kv.second, o); }
    o += "|" + r.autoSig + "|"; frzFiles(*E.doc.nodes[(size_t)ni], E.doc.dir, o);
    uint64_t a = 1469598103934665603ULL, b = 0x9E3779B97F4A7C15ULL;   // two different hashes: the recording's name on disk
    for (unsigned char c : o) { a = (a ^ c) * 1099511628211ULL; b = (b + c) * 0xD6E8FEB86659FD93ULL; b ^= b >> 32; }
    char h[40]; snprintf(h, sizeof h, "%016llx%016llx", (unsigned long long)a, (unsigned long long)b); r.sig = h; r.ok = true; return r;
}
static bool frzSameTrack(const JValue& a, const JValue& b) {   // the same track but for its fader, pan and nudge
    auto skip = [](const std::string& k) { return k == "vol" || k == "pan" || k == "panl" || k == "panr" || k == "nudgeUs" || k == "name"; };
    for (const JValue* x : {&a, &b}) for (auto& kv : x->o) if (!skip(kv.first) && !sceneEq(a[kv.first], b[kv.first])) return false;
    return true;
}
// "" = it can be frozen. Reads what the command thread built; the audio threads swap a track's clips and notes, so those are asked of the scene
static std::string frzWhy(int ni, const JValue& lanes) {
    BusGraph* g = E.graph; BusNode& nd = g->nodes[(size_t)ni]; const JValue& J = *E.doc.nodes[(size_t)ni];
    if (ni >= Eng::TBN || !nd.planSource || nd.hasSrc) return "no instrument or clips";
    if (nd.plug || nd.ara) return "a plug-in";
    if (!nd.keys.empty() || !nd.keyNames.empty() || nd.head > 0) return "listens to another track";
    if (!nd.aux.empty() || !nd.kinSlots.empty() || !nd.instNoteSrc.empty() || !nd.fol.empty()) return "tied to another track";
    for (auto& c : nd.in) if (c.aux >= 0) return "tied to another track";
    if (!nd.nx.empty()) return "slides or pressure lanes";
    if ((nd.inst && nd.inst->wantsInput())) return "listens to the microphone";
    for (auto& x : J["fx"].a) if (x["type"].str() == "sing") return "listens to the microphone";
    if (E.pgOn) return "modulated";
    if (ni == dfNow()) return "one of its effects is listened to";
    bool mods = false; frzLanes(lanes, nd.id, &mods); if (mods) return "modulated";
    if (frzRandom(lanes, nd.id, J)) return "a random range in its automation";
    // the Stage's room: a sound that a lane moves through the room tells the ring how far away it is while it plays
    // (dev_stage.h), and a recording could not
    for (size_t k = 0; k < J["fx"].a.size(); k++) if (J["fx"].a[k]["type"].str() == "stage")
        for (auto& e : lanes.a) if (e["n"].str() == nd.id && e["k"].str() == "fx" && (e["d"].str().empty() ? (int)e["i"].num(-1) == (int)k : e["d"].str() == J["fx"].a[k]["id"].str())) return "moves in the room";
    if (Eng::AutoSet* S = E.mgLast) if (S->g == g) for (auto& s : S->src) if (s.node == ni && s.notes()) return "its notes move a modulator";
    if (E.tbDecl[ni].load() || E.plFlag[ni].load()) return "selected or armed";
    { const int b = (int)(E.monGen.load() & 1); for (int i = 0; i < E.monCnt[b]; i++) if (nd.id == E.monCfg[b][i].id && (E.monCfg[b][i].armed || E.monCfg[b][i].mode == 1)) return "listens to an input"; }
    if (J["clips"].a.empty() && J["aclips"].a.empty()) return "no clips";
    return "";
}
static uint8_t frzNow(int ni) { BusGraph* g = E.graph; return g && g->frzSay && (size_t)ni < g->nodes.size() ? g->frzSay[(size_t)ni].load(std::memory_order_acquire) : 0; }
static void frzSend(int ni, int what, std::shared_ptr<const FrzTake> t) {
    std::vector<Eng::ParMsg> q(1); q[0].node = ni; q[0].kind = PK_FRZ; q[0].slot = what; q[0].frz = std::move(t); E.frzSent++; parSend(q, 0);
}
// command thread: the tracks named live (selected, armed, open in an editor) go back, unheard
static void frzDeclared() { BusGraph* g = E.graph; if (!g || E.frzTakes.empty()) return; for (size_t i = 0; i < g->nodes.size() && i < (size_t)Eng::TBN; i++) if (E.tbDecl[i].load() || E.plFlag[i].load()) frzSend((int)i, FZ_WARM); }
static void frzMonitored() { BusGraph* g = E.graph; if (!g || E.frzTakes.empty()) return; const int b = (int)(E.monGen.load() & 1);
    for (int i = 0; i < E.monCnt[b]; i++) if (E.monCfg[b][i].armed || E.monCfg[b][i].mode == 1) { const int k = g->find(E.monCfg[b][i].id); if (k >= 0) frzSend(k, FZ_NOW); } }
static void frzAutoNew() {   // other lanes than the ones in the recording
    BusGraph* g = E.graph; if (!g || E.frzTakes.empty()) return; const JValue a = E.pgOn ? JValue() : frzAutoList();
    for (auto& kv : E.frzTakes) { const int k = g->find(kv.first); bool mods = false; if (k >= 0 && (frzLanes(a, kv.first, &mods) != kv.second->autoSig || mods || E.pgOn)) frzSend(k, FZ_NOW); }
}
// the swap to a new graph (both graphs off the audio threads): what the edit left alone plays on from its recording
static void frzCarry(BusGraph* old, BusGraph* g, const SceneDoc& was, const SceneDoc& now, bool rolling) {
    if (!old || !g->frzSay || was.nodes.size() != old->nodes.size() || now.nodes.size() != g->nodes.size() || old->sr != g->sr) return;
    for (size_t i = 0; i < g->nodes.size(); i++) {
        const int oi = old->find(g->nodes[i].id); if (oi < 0) continue;
        BusNode &o = old->nodes[(size_t)oi], &n = g->nodes[i]; if (!o.frzM) continue;
        const bool same = frzSameTrack(*was.nodes[(size_t)oi], *now.nodes[i]);
        if (!same && !rolling) continue;
        n.frz = o.frz; n.frzWrap = o.frzWrap; n.frzNext = o.frzNext; n.frzLeft = o.frzLeft; n.frzFade = o.frzFade; n.frzDL = o.frzDL; n.frzDR = o.frzDR; n.frzD = o.frzD;
        g->frzSet(n, o.frzM);
        if (!same) { if (o.frzM == BusNode::FRZ_WARM) g->frzSet(n, BusNode::FRZ_ON); g->frzThaw((int)i, true, rolling); }
    }
}
// what the tracks cost when they are not played from a recording, as a share of one core (command thread)
static void frzCosts() {
    BusGraph* g = E.graph; if (!g || !g->costs) return;
    for (size_t i = 0; i < g->costN && i < g->nodes.size(); i++) {
        const double ns = (double)g->costs[i].full.load(std::memory_order_relaxed), fr = (double)g->costs[i].fullFrames.load(std::memory_order_relaxed);
        if (fr >= g->sr) E.frzCost[g->nodes[i].id] = ns / (fr / g->sr * 1e9);
    }
}

// ---- the recording: this track alone, its fader at 0 dB, as an export renders it (parts/bounce.inc)
struct FrzEar : BusGraph::Measure {
    std::vector<float>*L = nullptr, *R = nullptr; float peak = 0;
    void in(int, const float*, const float*, int) override {}
    void pre(int, const float*, const float*, int) override {}
    void raw(int, const float* a, const float* b, int n) override {
        peak = 0; for (int i = 0; i < n; i++) peak = std::max(peak, std::max(std::fabs(a[i]), std::fabs(b[i])));
        if (!std::isfinite(peak)) peak = 1e9f;
        if (L) { L->insert(L->end(), a, a + n); R->insert(R->end(), b, b + n); }
    }
};
// "" = made; else why not
static std::string frzRender(BusGraph* G, Eng::AutoSet* AS, FrzTake& t, long end, size_t maxFrames, bool& cancelled) {
    al::npsg::quiet() = true;
    const int Q = G->quantum; std::vector<float> qL((size_t)Q), qR((size_t)Q); FrzEar ear; G->measure = &ear; bool bad = false;
    auto run = [&](long pos) {
        if (E.bounceCancel.load()) { cancelled = true; return false; }
        applyAutoSet(AS, G, pos, false, 0, nullptr, (double)pos / G->sr);
        G->renderQuantum((size_t)pos, qL.data(), qR.data()); if (ear.peak >= 1e9f) bad = true; return !bad;
    };
    G->seek(0); ear.L = &t.L; ear.R = &t.R; long quiet = 0;
    for (long p = 0; p < end || quiet < (long)(3 * G->sr); p += Q) {
        if ((size_t)p > maxFrames) return "too long";
        if (p > end + (long)(30 * G->sr)) return "never falls silent";
        if (!run(p)) return "not finite";
        quiet = ear.peak < 1e-5f ? quiet + Q : 0;
    }
    size_t n = t.L.size(); while (n && std::fabs(t.L[n - 1]) < 3e-6f && std::fabs(t.R[n - 1]) < 3e-6f) n--;
    t.L.resize(n); t.R.resize(n); t.L.shrink_to_fit(); t.R.shrink_to_fit();
    if (t.wrapB > t.wrapA && t.wrapA >= 0 && (size_t)t.wrapA < n) {   // the loop from its second pass on
        for (int pass = 0; pass < 2; pass++) {
            G->seek((size_t)t.wrapA, pass ? t.wrapB : -1); ear.L = &t.wL; ear.R = &t.wR;
            for (long p = t.wrapA; p < t.wrapB; p += Q) if (!run(p)) return "not finite";
            if (!pass) { const size_t k = (size_t)(t.wrapB - t.wrapA - 1); const float a = t.wL[k], b = t.wR[k]; t.wL.assign(1, a); t.wR.assign(1, b); }   // the last frame heard before the second pass
        }
        if (!run(t.wrapA + (long)t.wL.size() - 1)) return "not finite";   // one more: where the pass meets the next one, and where the loop is switched off
    } else t.wrapA = t.wrapB = -1;
    return "";
}
static bool frzWrite(const FrzTake& t, double sr, const std::filesystem::path& p) {
    std::error_code ec; std::filesystem::create_directories(p.parent_path(), ec);
    std::filesystem::path tmp = p; tmp += ".part"; { std::ofstream f(tmp, std::ios::binary); if (!f) return false;
        const int64_t h[6] = {0x315A5246464E5554LL, (int64_t)sr, (int64_t)t.L.size(), (int64_t)t.wL.size(), t.wrapA, t.wrapB}; f.write((const char*)h, sizeof h);
        for (auto* v : {&t.L, &t.R, &t.wL, &t.wR}) f.write((const char*)v->data(), (std::streamsize)(v->size() * sizeof(float)));
        f.flush(); if (!f) { f.close(); std::filesystem::remove(tmp, ec); return false; } }
    std::filesystem::rename(tmp, p, ec); if (ec) { std::filesystem::remove(tmp, ec); return false; }
    return true;
}
static std::shared_ptr<FrzTake> frzReadFile(double sr, const std::filesystem::path& p) {
    std::error_code ec; const auto size = std::filesystem::file_size(p, ec); if (ec) return nullptr;
    std::ifstream f(p, std::ios::binary); int64_t h[6] = {}; if (!f.read((char*)h, sizeof h)) return nullptr;
    if (h[0] != 0x315A5246464E5554LL || h[1] != (int64_t)sr || h[2] < 0 || h[3] < 0 || h[2] > (1LL << 31) || h[3] > (1LL << 31) || (uint64_t)size != sizeof h + (uint64_t)(h[2] + h[3]) * 2 * sizeof(float)) return nullptr;
    auto t = std::make_shared<FrzTake>(); t->L.resize((size_t)h[2]); t->R.resize((size_t)h[2]); t->wL.resize((size_t)h[3]); t->wR.resize((size_t)h[3]); t->wrapA = (long)h[4]; t->wrapB = (long)h[5];
    for (auto* v : {&t->L, &t->R, &t->wL, &t->wR}) if (!v->empty() && !f.read((char*)v->data(), (std::streamsize)(v->size() * sizeof(float)))) return nullptr;
    std::filesystem::last_write_time(p, std::filesystem::file_time_type::clock::now(), ec);   // used now: the oldest go first
    return t;
}
// only our own files (32 hexadecimal digits and .frz), the ones not used for the longest time first; keepMB 0: all of them
static void frzTidy(const std::string& dir, double keepMB) {
    if (dir.empty()) return;
    std::error_code ec; struct F { std::filesystem::path p; std::filesystem::file_time_type t; uintmax_t n; }; std::vector<F> v; uintmax_t sum = 0;
    for (std::filesystem::directory_iterator it(std::filesystem::u8path(dir), ec), e; !ec && it != e; it.increment(ec)) {
        const auto u8 = it->path().filename().u8string(); std::string n(u8.begin(), u8.end()); const bool part = n.size() > 5 && n.substr(n.size() - 5) == ".part"; if (part) n.resize(n.size() - 5);
        if (n.size() != 36 || n.substr(32) != ".frz" || n.substr(0, 32).find_first_not_of("0123456789abcdef") != std::string::npos) continue;
        std::error_code e2; const uintmax_t k = it->file_size(e2); if (e2) continue; v.push_back({it->path(), it->last_write_time(e2), k}); sum += k;
    }
    std::sort(v.begin(), v.end(), [](const F& a, const F& b) { return a.t < b.t; });
    for (auto& f : v) { if ((double)sum <= keepMB * 1048576.0 && keepMB > 0) break; std::error_code e2; std::filesystem::remove(f.p, e2); sum -= f.n; }
}
static int frzCount() { BusGraph* g = E.graph; int n = 0; if (g) for (size_t i = 0; i < g->nodes.size(); i++) n += frzNow((int)i) == BusNode::FRZ_ON; return n; }
static size_t frzBytes(const std::string& but = "") { size_t n = 0; for (auto& kv : E.frzTakes) if (kv.first != but) n += kv.second->bytes(); return n; }
static std::string freezeState() {
    BusGraph* g = E.graph; std::string o = "\"ok\":true,\"frozen\":" + std::to_string(frzCount()) + ",\"MB\":" + jnum(std::round(frzBytes() / 1048576.0 * 10) / 10) + ",\"tracks\":[";
    if (g && E.doc.nodes.size() == g->nodes.size()) { frzCosts(); const JValue lanes = frzAutoList();
        for (size_t i = 0; i < g->nodes.size(); i++) { const auto c = E.frzCost.find(g->nodes[i].id);
            o += std::string(i ? "," : "") + "{\"id\":" + jstr(g->nodes[i].id) + ",\"state\":" + std::to_string(frzNow((int)i)) + ",\"share\":" + jnum(c == E.frzCost.end() ? -1 : std::round(c->second * 1e5) / 1e5) + ",\"why\":" + jstr(frzWhy((int)i, lanes)) + "}"; } }
    return o + "]";
}
static std::string freezeCmd(const Msg& m, const std::string& re) {
    if (m.flag("state")) return freezeState();
    const std::string dir = m.str("dir"); BusGraph* g = E.graph;
    if (m.flag("off")) {
        if (E.frzMaking.load()) bounceYield();
        if (g) for (auto& kv : E.frzTakes) { const int k = g->find(kv.first); if (k >= 0) { frzSend(k, FZ_WARM); } }
        E.frzTakes.clear(); E.frzNo.clear(); { std::lock_guard<std::mutex> l(E.frzM); E.frzDone = {}; }
        frzTidy(dir, 0); return "\"ok\":true,\"frozen\":0";
    }
    const std::string busy = "\"ok\":true,\"busy\":true,\"frozen\":" + std::to_string(frzCount());
    if (E.lvOn.load()) return busy;   // Live with parts: every track is rendered, the parts come in any order
    if (!g || !E.doc.head || E.doc.nodes.size() != g->nodes.size() || E.source.load() != 4) return busy;
    if (E.playing.load() || E.recRun.load() || E.bouncing.load() || steadyNs() - E.liveLastNs.load() < 3000000000LL || E.frzAck.load() != E.frzSent) return busy;
    const double least = m.num("min", 0.03), maxMB = m.num("maxMB", 768), diskMB = m.num("diskMB", 4096);
    long la = (long)E.loopA.load(), lb = (long)E.loopB.load(); if (la < 0 || lb <= la) la = lb = -1;
    frzCosts(); const JValue lanes = frzAutoList();
    std::pair<std::string, std::shared_ptr<FrzTake>> got; { std::lock_guard<std::mutex> l(E.frzM); std::swap(got, E.frzDone); for (auto& x : E.frzNew) E.frzNo.insert(x); E.frzNew.clear(); }
    if (got.second) E.frzTakes[got.first] = got.second;   // whether it still fits is asked below, by its signature
    std::vector<std::pair<double, int>> order; bool dirty = false; int on = 0; std::set<std::string> here;
    for (size_t i = 0; i < g->nodes.size(); i++) {
        const std::string& id = g->nodes[i].id; here.insert(id); const auto c = E.frzCost.find(id);
        if (c == E.frzCost.end() || c->second < least || !frzWhy((int)i, lanes).empty()) continue;
        order.push_back({-c->second, (int)i});
    }
    for (auto it = E.frzTakes.begin(); it != E.frzTakes.end();) it = here.count(it->first) ? std::next(it) : E.frzTakes.erase(it);
    std::sort(order.begin(), order.end());
    for (auto& w : order) {
        const int ni = w.second; const std::string id = g->nodes[(size_t)ni].id;
        if ((size_t)ni < E.dirty.size() && (E.dirty[(size_t)ni] & DT_DEV)) { dirty = true; continue; }
        const FrzIds S = frzIds(ni, lanes, la, lb); if (!S.ok || E.frzNo.count(S.sig)) continue;
        auto it = E.frzTakes.find(id); const bool have = it != E.frzTakes.end() && it->second->sig == S.sig;
        if (have && frzNow(ni) == BusNode::FRZ_ON && E.frzOn[id] == S.sig) { on++; continue; }
        const std::filesystem::path file = dir.empty() ? std::filesystem::path() : std::filesystem::u8path(dir) / (S.sig + ".frz");
        std::shared_ptr<FrzTake> t = have ? it->second : dir.empty() ? nullptr : frzReadFile(g->sr, file);
        if (t) {
            if ((double)(frzBytes(id) + t->bytes()) > maxMB * 1048576.0) { E.frzTakes.erase(id); E.frzNo.insert(S.sig); continue; }
            t->sig = S.sig; t->autoSig = S.autoSig; E.frzTakes[id] = t; E.frzOn[id] = S.sig;
            { std::lock_guard<std::mutex> l(E.clipM); for (auto& c : E.clipQ) if (c->state == 0 && c->node == ni) c->frz = true; }   // an edit while the song stands: its clips go in at the next Play
            frzSend(ni, FZ_TAKE, t); on++; continue;
        }
        // the next one to record: the track alone in a song of its own
        const size_t room = (size_t)std::max(0.0, maxMB * 1048576.0 - (double)frzBytes(id)) / (2 * sizeof(float));
        SceneDoc d; d.dir = E.doc.dir; auto h = std::make_shared<JValue>(); h->t = JValue::Object; auto n = std::make_shared<JValue>(); n->t = JValue::Object;
        auto num = [](double v) { JValue x; x.t = JValue::Number; x.n = v; return x; };
        for (auto& kv : E.doc.head->o) if (kv.first != "nodes" && kv.first != "inputs" && kv.first != "master" && kv.first != "masterFx" && kv.first != "masterBmono" && kv.first != "nudgeLeadUs") h->o.push_back(kv);
        for (auto& kv : E.doc.nodes[(size_t)ni]->o) if (kv.first != "vol" && kv.first != "pan" && kv.first != "panl" && kv.first != "panr" && kv.first != "nudgeUs") n->o.push_back(kv);
        n->o.push_back({"vol", num(1)}); n->o.push_back({"pan", num(0)}); h->o.push_back({"master", num(1)});
        JValue from; from.t = JValue::Object; JValue s; s.t = JValue::String; s.s = id; from.o.push_back({"from", s}); JValue ins; ins.t = JValue::Array; ins.a.push_back(from); JValue in; in.t = JValue::Object; in.o.push_back({"@master", ins}); h->o.push_back({"inputs", in});
        d.head = h; d.nodes.push_back(n);
        auto G = std::make_shared<BusGraph>(); size_t frames = 0; std::string err, miss; std::vector<std::string> skipped;
        SceneOpts o; o.lenient = true; o.sr = g->sr; o.quantum = g->quantum; o.skipped = &skipped; o.cache = &E.audioCache;
        if (!loadScene(d, *G, frames, {}, err, o) || G->nodes.size() != 1) { E.frzNo.insert(S.sig); continue; }
        std::shared_ptr<Eng::AutoSet> AS(resolveAuto(E.autoText, G.get(), miss, err, nullptr)); if (!AS) { E.frzNo.insert(S.sig); continue; }
        long end = 0; for (auto& e : G->nodes[0].notes) end = std::max(end, e.frame + std::max(0L, e.len)); for (auto& c : G->nodes[0].aclips) end = std::max(end, c.at + c.len);
        if ((size_t)end > room) { E.frzNo.insert(S.sig); continue; }
        if (E.bounceThread.joinable()) E.bounceThread.join();
        E.bounceShares = false; E.bounceBg = true; E.bounceCancel = false; E.frzMaking = true; E.bouncing = true;
        auto take = std::make_shared<FrzTake>(); take->sig = S.sig; take->autoSig = S.autoSig; take->wrapA = la; take->wrapB = lb; const double sr = g->sr;
        E.bounceThread = std::thread([=]() mutable {
            al::aj::lowPriority();
            const auto t0 = std::chrono::steady_clock::now(); bool cancelled = false; const std::string why = frzRender(G.get(), AS.get(), *take, end, room, cancelled);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            G.reset(); AS.reset();
            if (!cancelled && why.empty() && !dir.empty() && take->bytes() < (size_t)(diskMB * 1048576.0 / 2)) { frzWrite(*take, sr, file); frzTidy(dir, diskMB); }
            { std::lock_guard<std::mutex> l(E.frzM); if (cancelled) {} else if (why.empty()) E.frzDone = {id, take}; else E.frzNew.push_back(S.sig); }
            const double mb = std::round((double)take->bytes() / 1048576.0 * 10) / 10; take.reset();
            E.frzMaking = false; E.bouncing = false;
            if (cancelled) say(re + "\"ok\":true,\"cancelled\":true}");
            else say(re + "\"ok\":true,\"made\":" + jstr(id) + ",\"why\":" + jstr(why) + ",\"MB\":" + jnum(mb) + ",\"ms\":" + jnum(std::round(ms)) + "}");
        });
        return "";   // answered by the thread
    }
    return std::string("\"ok\":true,") + (dirty ? "\"dirty\":true" : "\"idle\":true") + ",\"frozen\":" + std::to_string(on);
}
// Live goes on: every recorded track is rendered again, unheard until its tails have built up
static std::string partsCmd(const std::string& text) {
    const bool was = E.lvOn.load(); std::string err; if (!partsSet(text, err)) return "\"ok\":false,\"error\":" + jstr("parts: " + err);
    if (E.lvOn.load() && !was) { if (BusGraph* g = E.graph) for (auto& kv : E.frzTakes) { const int k = g->find(kv.first); if (k >= 0) frzSend(k, FZ_WARM); } }
    return "\"ok\":true";
}
// ---- end background freeze ----
