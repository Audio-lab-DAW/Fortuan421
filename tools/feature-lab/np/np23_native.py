#!/usr/bin/env python3
"""Task NP 23 (lane V): live MPE in 421Thalamus (alengine 0.77). Engine and shell side, anchored and re-runnable.
   python3 tools/feature-lab/np/np23_native.py            (from the repository root)
New: the command {"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press","c":channel,"p":pitch,"v":value}, fire and
forget like 'live' (answered only with "req"); a scene node's "npmpe": N (1..8) gives an instrument track N live expression
lanes. No existing message changed."""
import os, sys
R = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..'))
def edit(path, pairs, mark):
    p = os.path.join(R, path); s = open(p, encoding='utf-8').read()
    if mark in s: print('already', path); return
    for a, b in pairs:
        assert s.count(a) == 1, (path, s.count(a), a[:90])
        s = s.replace(a, b)
    open(p, 'w', encoding='utf-8').write(s); print('ok', path)

M = 'task NP 23'
# ---------------------------------------------------------------- bus_graph.h
LANES = r'''    // ---- end task NP 3 (lanes) ----
    // ---- task NP 23 (lane V): live MPE (FT-F14b played live). An MPE controller plays each finger on its own channel with its
    // own pitch bend and pressure; with "npmpe": N in the scene the track has N live lanes (copies of its instrument, like the
    // NP 3 lanes) and the 'mpe' command plays a channel's note on a free lane, so its bend (control kind 4, semitones) and its
    // pressure (gain = pressure squared, glided over about 5 ms) move that note alone. No free lane: the track's own instrument
    // plays it without bend. An idle lane (released and quiet for a second) is not rendered: a track nobody plays costs nothing.
    struct NpLv { std::unique_ptr<inst::Instrument> inst; int ch = -1, pitch = -1; bool held = false, sync = true; float g = 1.f, gT = 1.f;
        long quiet = 1L << 30; uint64_t age = 0; std::vector<float> L, R; };
    std::vector<NpLv> npLv; int npLvTick = 0; uint64_t npAge = 0; int8_t npMainP[16] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    static void npLvSync(BusNode& n, NpLv& x) { for (const inst::ParamInfo& pi : n.inst->params()) { const double a = n.inst->get(pi.key); if (x.inst->get(pi.key) != a) x.inst->set(pi.key, a); } x.sync = false; }
    // true when a new key is held (the engine's held count goes up; not when the channel's key is replaced)
    bool npOn(int ch, int p, double v, int Q, double srr) {
        ch &= 15; bool was = npOff(ch, Q);
        int k = -1; uint64_t best = ~0ull;
        for (size_t i = 0; i < npLv.size(); i++) if (!npLv[i].held && npLv[i].age < best) { best = npLv[i].age; k = (int)i; }
        if (k < 0) { npMainP[ch] = (int8_t)p; nOn(0, p, v, -1, Q, srr); return !was; }
        NpLv& x = npLv[k];
        if (x.sync || x.quiet > 0) npLvSync(*this, x);
        x.inst->control(4, 0, 0); x.inst->noteOn(0, p, v, -1);
        x.ch = ch; x.pitch = p; x.held = true; x.g = x.gT = 1.f; x.quiet = 0; x.age = ++npAge;
        return !was;
    }
    // true when a held key ended
    bool npOff(int ch, int Q) {
        ch &= 15;
        for (auto& x : npLv) if (x.held && x.ch == ch) { x.inst->noteOff(0, x.pitch); x.held = false; x.ch = -1; return true; }
        if (npMainP[ch] >= 0) { nOff(0, npMainP[ch], Q); npMainP[ch] = -1; return true; }
        return false;
    }
    void npBend(int ch, double st) { ch &= 15; for (auto& x : npLv) if (x.held && x.ch == ch) { x.inst->control(4, 0, std::max(-48.0, std::min(48.0, st))); return; } }
    void npPress(int ch, double q) { ch &= 15; q = std::max(0.0, std::min(1.0, q)); for (auto& x : npLv) if (x.held && x.ch == ch) { x.gT = (float)(q * q); return; } }
    int npClear() {   // the held keys that ended
        int k = 0;
        for (auto& x : npLv) { if (x.held) k++; x.inst->allNotesOff(0); x.inst->control(4, 0, 0); x.held = false; x.ch = -1; x.gT = 1.f; }
        for (auto& p : npMainP) if (p >= 0) { k++; p = -1; }
        return k;
    }
    // ---- end task NP 23 (lanes) ----
'''
edit('native/engine/mix/bus_graph.h', [
    ('    // ---- end task NP 3 (lanes) ----\n', LANES),
    # prepare: the scratch of the live lanes (no allocation on the device's thread)
    ('''                x.pos = 0; x.gk = 0; x.L.assign(quantum, 0.f); x.R.assign(quantum, 0.f); x.stopped = false;
            }
''', '''                x.pos = 0; x.gk = 0; x.L.assign(quantum, 0.f); x.R.assign(quantum, 0.f); x.stopped = false;
            }
            for (auto& x : n.npLv) { x.L.assign(quantum, 0.f); x.R.assign(quantum, 0.f); }   // task NP 23
'''),
    # render: the live lanes after the NP 3 lanes
    ('''            mono = false;
            if (tc) tcI = costNow() - tc0;   // task NB costs: the instrument (and its expression lanes)
''', '''            if (!nd.npLv.empty() && !nd.instByp) {   // task NP 23: live MPE lanes (only the ones playing or ringing)
                const bool sync = (nd.npLvTick++ & 3) == 0; const float k = 1.f - std::exp(-1.f / (0.005f * (float)sr));
                for (auto& x : nd.npLv) {
                    if (!x.held && x.quiet >= (long)sr) continue;
                    if (sync) BusNode::npLvSync(nd, x);
                    if (!tmW.empty()) x.inst->setTempo(ctx.bpm);
                    x.inst->songPos((long)pos, ctx.beat0);
                    x.inst->process(x.L.data(), x.R.data(), Q);
                    float pk = 0.f, gg = x.g;
                    for (int i = 0; i < Q; i++) { gg += (x.gT - gg) * k; const float a = x.L[i] * gg, b = x.R[i] * gg; L[i] += a; R[i] += b; pk = std::max(pk, std::max(std::fabs(a), std::fabs(b))); }
                    x.g = gg;
                    if (x.held || pk > 1e-5f) x.quiet = 0; else x.quiet += Q;
                }
            }
            mono = false;
            if (tc) tcI = costNow() - tc0;   // task NB costs: the instrument (and its expression lanes)
'''),
], 'task NP 23 (lane V): live MPE')

# ---------------------------------------------------------------- scene_load.h
edit('native/engine/mix/scene_load.h', [
    ('''            // ---- end task NP 3 ----
''', '''            // ---- end task NP 3 ----
            // ---- task NP 23: live MPE lanes ("npmpe": N, 1..8; the page sends it while MPE input is on; see BusNode::NpLv).
            // Not on a plug-in or an instrument that listens to the input.
            if (npOk && n["npmpe"].t == JValue::Number && !b.inst->wantsInput()) {
                const int nl = std::max(0, std::min(8, (int)n["npmpe"].num(0)));
                for (int li = 0; li < nl; li++) {
                    BusNode::NpLv L; L.inst = inst::makeInstrument(preset);
                    if (!L.inst) break;
                    L.inst->prepare(g.sr); L.inst->setTempo(g.ctx.lineBpm()); L.inst->setJson(n["inst"]);
                    if (npS.L) L.inst->setSample(npS.L, npS.R);
                    for (auto& z : npZ) L.inst->setZoneSample(z.first, z.second.L, z.second.R);
                    for (auto& z : nbP) L.inst->setPadSample(z.first, z.second.L, z.second.R);
                    b.npLv.push_back(std::move(L));
                }
            }
            // ---- end task NP 23 ----
'''),
], 'task NP 23: live MPE lanes')

# ---------------------------------------------------------------- engine_main.cpp
edit('native/engine/engine_main.cpp', [
    ('// alengine 0.76 (task PW 5):', '''// alengine 0.77 (task NP 23): live MPE. {"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press","c":channel 0..15,
//   "p":pitch,"v":velocity, semitones (bend, +-48) or pressure 0..1}: fire and forget like 'live' (answered only with "req"), through
//   the same queue; a channel's note plays on one of the track's live lanes (scene node "npmpe": N) so its bend and pressure move
//   that note alone; no free lane: the track's own instrument plays it without bend. 'caps' answers "mpe":true. No message changed.
// alengine 0.76 (task PW 5):'''),
    ('enum { LV_ON, LV_OFF, LV_CC, LV_BEND, LV_PRESS, LV_PANIC };', 'enum { LV_ON, LV_OFF, LV_CC, LV_BEND, LV_PRESS, LV_PANIC, LV_MON, LV_MOFF, LV_MBEND, LV_MPRESS };   // task NP 23: LV_M*, live MPE'),
    ('''            case LV_CC: I.control(1, p, std::max(0.f, std::min(1.f, e.v))); break;
''', '''            case LV_CC: I.control(1, p, std::max(0.f, std::min(1.f, e.v))); for (auto& x : nd.npLv) x.inst->control(1, p, std::max(0.f, std::min(1.f, e.v))); break;   // task NP 23: the live lanes take the mod wheel too
            // task NP 23: live MPE (e.a = pitch | channel << 8)
            case LV_MON: if (nd.npOn(e.a >> 8, e.a & 127, std::max(0.01f, std::min(1.f, e.v)), g->quantum, g->sr)) E.liveHeldN++; break;
            case LV_MOFF: if (nd.npOff(e.a >> 8, g->quantum)) E.liveHeldN--; break;
            case LV_MBEND: nd.npBend(e.a >> 8, e.v); break;
            case LV_MPRESS: nd.npPress(e.a >> 8, e.v); break;
'''),
    ('''            default: for (int k = 0; k < 128; k++) if (nd.liveHeld[k]) { nd.liveHeld[k] = 0; E.liveHeldN--; } I.allNotesOff(0);''',
     '''            default: E.liveHeldN -= nd.npClear();   // task NP 23
                for (int k = 0; k < 128; k++) if (nd.liveHeld[k]) { nd.liveHeld[k] = 0; E.liveHeldN--; } I.allNotesOff(0);'''),
    ('''        const int p = std::max(0, std::min(127, e.a));
        switch (e.kind) {''', '''        const int p = std::max(0, std::min(127, e.a));   // (task NP 23: the LV_M* kinds read e.a themselves)
        switch (e.kind) {'''),
    ('''// task NB, item 6 (the user's report: one 30 ms block in 15 s)''', '''// task NP 23 (alengine 0.77): live MPE, the command thread's side ({"cmd":"mpe","n":"<track id>","t":"on"|"off"|"bend"|"press",
// "c":channel,"p":pitch,"v":value}); into the live queue as LV_M* (e.a = pitch | channel << 8), answered only with "req"
static std::string queueMpe(const Msg& m) {
    static const char* kinds[] = {"on", "off", "bend", "press"};
    const std::string t = m.str("t"), id = m.str("n");
    int k = -1; for (int i = 0; i < 4; i++) if (t == kinds[i]) k = i;
    if (k < 0) return "\\"ok\\":false,\\"error\\":\\"t must be on, off, bend or press\\"";
    if (id.empty() || id.size() >= sizeof(Eng::LiveEv::id)) return "\\"ok\\":false,\\"error\\":\\"n must name a track\\"";
    const double c = m.num("c", -1), p = m.num("p", 60), v = m.num("v", k == 0 ? 0.8 : 0);
    if (!std::isfinite(c) || c < 0 || c > 15) return "\\"ok\\":false,\\"error\\":\\"c is the channel, 0 to 15\\"";
    if (!std::isfinite(p) || !std::isfinite(v)) return "\\"ok\\":false,\\"error\\":\\"p and v must be numbers\\"";
    const uint64_t w = E.lvW.load(std::memory_order_relaxed);
    if (w - E.lvR.load(std::memory_order_acquire) >= Eng::LIVEN) { E.liveDropped++; return "\\"ok\\":false,\\"error\\":\\"too many live events\\""; }
    Eng::LiveEv& e = E.liveQ[w % Eng::LIVEN];
    std::memcpy(e.id, id.c_str(), id.size() + 1); e.kind = LV_MON + k;
    e.a = std::max(0, std::min(127, (int)std::lround(p))) | ((int)c << 8);
    e.v = (float)(k == 2 ? std::max(-48.0, std::min(48.0, v)) : std::max(0.0, std::min(1.0, v)));
    e.ns = (int64_t)std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    E.lvW.store(w + 1, std::memory_order_release); E.liveIn++;
    return "\\"ok\\":true";
}
// task NB, item 6 (the user's report: one 30 ms block in 15 s)'''),
    ('''        else if (c == "clips") say(re + clipsCmd(m) + "}");''', '''        else if (c == "mpe") { const std::string r = queueMpe(m); if (!rq.empty() || r.compare(0, 9, "\\"ok\\":true") != 0) say(re + r + "}"); }   // task NP 23, live MPE
        else if (c == "clips") say(re + clipsCmd(m) + "}");'''),
    ('\\"click\\":true}");', '\\"click\\":true,\\"mpe\\":true}");'),
    ('\\"engine\\":\\"alengine 0.76\\"', '\\"engine\\":\\"alengine 0.77\\"'),
], 'alengine 0.77 (task NP 23)')

# ---------------------------------------------------------------- the shell (new channel only)
edit('desktop/preload.js', [
    ("    live: (o) => ipcRenderer.send('al:native-live', o || {}),   // task NB, live notes (fire and forget)\n",
     "    live: (o) => ipcRenderer.send('al:native-live', o || {}),   // task NB, live notes (fire and forget)\n"
     "    mpe: (o) => ipcRenderer.send('al:native-mpe', o || {}),   // task NP 23 (alengine 0.77): live MPE, one channel's note (fire and forget)\n"),
], 'al:native-mpe')
edit('desktop/native-engine.js', [
    ("  ipcMain.handle('al:native-cmd', async (e, name, o) => {\n",
     "  // task NP 23 (alengine 0.77): live MPE, a channel's note with its own bend (semitones) and pressure, fire and forget\n"
     "  ipcMain.on('al:native-mpe', (e, o) => {\n"
     "    if (!eng || typeof eng.post !== 'function' || !o || typeof o !== 'object') return;\n"
     "    const t = String(o.t || ''); if (!/^(on|off|bend|press)$/.test(t)) return;\n"
     "    const c = Math.max(0, Math.min(15, Math.round(+o.c || 0)));\n"
     "    eng.post({ cmd: 'mpe', n: String(o.n || '').slice(0, 47), t, c, p: +o.p || 0, v: Number.isFinite(+o.v) ? +o.v : 0 });\n"
     "  });\n"
     "  ipcMain.handle('al:native-cmd', async (e, name, o) => {\n"),
], 'al:native-mpe')
