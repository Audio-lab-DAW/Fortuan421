// 421Thalamus (libthalamus), part of thalamus/engine.cpp: included there in order, not compiled alone (task NUI1).
// Hear only what an effect changes (alengine 1.77, Ilja, 24 Dec 2026): {"cmd":"difference","n":"<node>"|"@master","i":<the scene's
// fx index>,"fx":"<its id>","on":true} plays, in place of the song, what this device adds and takes away: its sound minus what went
// in, that one as late as the device is (core/difference.h). One at a time: another one takes its place; "on":false plays the song
// again. The song itself runs on underneath and nothing in it changes. A reload keeps the device by its id; a device that is gone or
// switched off gives silence, never the song by surprise. Exports, freezing and measuring make graphs of their own: no difference in them.
// Status "difference" names what is listened to. Check: tools/native-lab/nb_difference_check.py.
enum { FZ_TAKE, FZ_WARM, FZ_NOW };   // parts/freeze.inc: what a PK_FRZ message says (its slot)
static void frzSend(int node, int what, std::shared_ptr<const FrzTake> t = nullptr);

// ---- the audio threads
// the playback path, after its quantum: the difference made for this slot goes along in the queue
static void dfKeep(BusGraph* g, const uint8_t* live, Eng::TbSlot& sl) {
    sl.dfId = 0; Difference* d = E.dfCur.load(std::memory_order_acquire);
    if (!d || d->node < 0 || d->node >= (int)g->nodes.size() || live[d->node]) return;
    const int Q = g->quantum; sl.dfId = d->id; sl.dfOn = d->n == Q; sl.dfVol = g->nodes[(size_t)d->node].volNow;
    if (sl.dfOn) { std::memcpy(sl.df.data(), d->L.data(), sizeof(float) * (size_t)Q); std::memcpy(sl.df.data() + Q, d->R.data(), sizeof(float) * (size_t)Q); }
    d->n = 0;
}
// the device's thread, after every quantum it made (sl: the slot it came from, null = no queue): qL and qR become the difference.
// Slots made before the button was pressed still play the song; every change of what is heard is faded over 5 ms, without a jump.
static void dfHear(BusGraph* g, const Eng::TbSlot* sl, int n) {
    Difference* d = E.dfCur.load(std::memory_order_acquire);
    float *L = E.qL.data(), *R = E.qR.data(); const int Q = g->quantum;
    if (d || E.dfHeard || E.dfLeft > 0) {
        const float *a = nullptr, *b = nullptr; uint64_t id = 0; float v = 1;
        if (d) {
            const int k = d->node;
            if (k < 0 || !sl || (k < (int)sl->live.size() && sl->live[(size_t)k])) {
                id = d->id; if (d->n == Q) { a = d->L.data(); b = d->R.data(); }
                d->n = 0; if (k >= 0 && k < (int)g->nodes.size()) v = g->nodes[(size_t)k].volNow;
            } else if (sl->dfId == d->id) { id = d->id; v = sl->dfVol; if (sl->dfOn) { a = sl->df.data(); b = a + Q; } }
            if (k >= 0) v = (v > 1e-3f ? v : 1.f) * std::max(g->masterNow, 1e-3f);   // a track that is muted or solo'd away is still judged
        }
        if (id) {
            if (id != E.dfHeard) E.dfVol = v;
            const float v0 = E.dfVol, dv = (v - v0) / Q; E.dfVol = v;
            for (int i = 0; i < Q; i++) { const float x = v0 + dv * (i + 1); L[i] = a ? a[i] * x : 0.f; R[i] = b ? b[i] * x : 0.f; }
        }
        const bool some = !id || a;   // a device that begins or ends playing fades too
        if (id != E.dfHeard || some != E.dfSome) { E.dfHeard = id; E.dfSome = some; E.dfLeft = Eng::DF_FADE; E.dfJumpL = E.dfLastL - L[0]; E.dfJumpR = E.dfLastR - R[0]; }
        for (int i = 0; i < n && E.dfLeft > 0; i++, E.dfLeft--) { const float k = (float)E.dfLeft / Eng::DF_FADE; L[i] += E.dfJumpL * k; R[i] += E.dfJumpR * k; }
    }
    if (n > 0) { E.dfLastL = L[n - 1]; E.dfLastR = R[n - 1]; }
}

// ---- the command thread
static void dfUnhook(BusGraph* g) {
    if (!g) return;
    for (auto& nd : g->nodes) if (nd.chain) nd.chain->diff.store(nullptr, std::memory_order_release);
    if (g->masterChain) g->masterChain->diff.store(nullptr, std::memory_order_release);
}
// where the asked device stands in this graph: its node (-2 = the master) and its place in the chain; null = not there
static Chain* dfFind(BusGraph* g, int& node, int& slot) {
    slot = -1; node = -2; if (!g || E.dfNode.empty() || !E.doc.head) return nullptr;
    if (E.dfNode != "@master") { node = g->find(E.dfNode); if (node < 0 || (size_t)node >= E.doc.nodes.size()) return nullptr; }
    const JValue& fx = node < 0 ? (*E.doc.head)["masterFx"] : (*E.doc.nodes[(size_t)node])["fx"];
    const std::vector<int>& map = node < 0 ? g->masterFxMap : g->nodes[(size_t)node].fxMap;
    int i = E.dfFx.empty() ? E.dfAt : -1;
    if (i < 0) for (size_t k = 0; k < fx.a.size(); k++) { const JValue& v = fx.a[k]["id"]; if (v.t == JValue::String ? v.s == E.dfFx : v.t == JValue::Number && jnum(v.num(0)) == E.dfFx) i = (int)k; }
    if (i >= 0 && i < (int)map.size()) slot = map[(size_t)i];
    Chain* c = node < 0 ? g->masterChain.get() : g->nodes[(size_t)node].chain.get();
    return slot >= 0 && c && slot < (int)c->size() ? c : nullptr;
}
static int dfNow() { Difference* d = E.dfCur.load(); return d ? d->node : -1; }
// both audio threads are off the graph (a swap, parts/scene.inc): the same listening goes on in the new graph, its line of sound with it
static void dfCarry() {
    E.dfOld.clear(); if (!E.dfObj) return;
    dfUnhook(E.graph); int node, slot; Chain* c = dfFind(E.graph, node, slot);
    E.dfObj->n = 0; E.dfObj->node = node; E.dfObj->slot = slot;
    if (c) { c->diff.store(E.dfObj.get(), std::memory_order_release); if (node >= 0) frzSend(node, FZ_NOW); }
    else E.dfObj->node = -2;   // gone or switched off: silence until the app says what to listen to
}
static std::string dfCmd(const Msg& m) {
    BusGraph* g = E.graph; const int64_t now = steadyNs();
    // an object the audio threads were given is let go two seconds after they last could take it
    E.dfOld.erase(std::remove_if(E.dfOld.begin(), E.dfOld.end(), [&](const std::pair<int64_t, std::unique_ptr<Difference>>& o) { return now - o.first > 2000000000LL; }), E.dfOld.end());
    const bool on = m.flag("on"); int node = -2, slot = -1; Chain* c = nullptr;
    if (on) {
        const std::string n0 = E.dfNode, f0 = E.dfFx; const int i0 = E.dfAt;
        E.dfNode = m.str("n"); E.dfFx = m.str("fx"); E.dfAt = (int)m.num("i", -1);
        c = dfFind(g, node, slot);
        if (!c) { E.dfNode = n0; E.dfFx = f0; E.dfAt = i0; return "\"ok\":false,\"error\":\"no such device\""; }
    } else E.dfNode.clear();
    E.dfCur.store(nullptr, std::memory_order_release); dfUnhook(g);
    if (E.dfObj) E.dfOld.emplace_back(now, std::move(E.dfObj));
    if (!on) return "\"ok\":true";
    std::unique_ptr<Difference> d(new Difference()); const Processor& pr = c->slot((size_t)slot).dev->proc();
    d->make(g->sr, std::max(pr.lookAhead(), pr.addedLatency())); d->node = node; d->slot = slot; d->id = ++E.dfIds;
    E.dfObj = std::move(d);
    if (node >= 0) frzSend(node, FZ_NOW);   // a track frozen in the background runs its devices again
    c->diff.store(E.dfObj.get(), std::memory_order_release); E.dfCur.store(E.dfObj.get(), std::memory_order_release);
    return "\"ok\":true";
}
static std::string dfStatus() { return E.dfObj ? "{\"n\":" + jstr(E.dfNode) + ",\"fx\":" + jstr(E.dfFx) + "}" : std::string("null"); }
