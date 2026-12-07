"""task NP 29: the count-in's clicks in 421Thalamus ('cin', mix/np_cin.h, alengine 1.14). Re-runnable, asserted anchors."""
import sys
p = 'native/engine/engine_main.cpp'; s = open(p).read()
DONE = "task NP 29" in s
def rep(a, b):
    global s
    if DONE: return
    assert s.count(a) == 1, a
    s = s.replace(a, b)
rep('// alengine 1.13 (task QS2 T8', '''// alengine 1.14 (task NP 29): {"cmd":"cin","hi":b64,"lo":b64,"before":"sec:1|2,...","gain":g} the count-in's clicks for the next
//   'play' (engine/mix/np_cin.h): each sounds sec seconds before the song's first sound, inside play's head start (inMs), where the
//   metronome's click is added; "on":false drops it, {"cmd":"cin"} answers its counts; 'caps' answers "cin":true. No message changed.
// alengine 1.13 (task QS2 T8''')
rep('#include "mix/np_retro.h"   // task NP 26 (alengine 0.98): the Capture panel\'s sound buffer on what the project plays\n',
    '#include "mix/np_retro.h"   // task NP 26 (alengine 0.98): the Capture panel\'s sound buffer on what the project plays\n'
    '#include "mix/np_cin.h"   // task NP 29 (alengine 1.14): the count-in\'s clicks in the head start of a Play\n')
rep('static al::np::Retro NPR;\n', 'static al::np::Retro NPR;\nstatic al::np::CountIn NPC;   // task NP 29\n')
rep('    PWK.begin(g && g->ctx.lineBpm() > 0 ? g->sr * 60.0 / g->ctx.lineBpm() : 0);   // task PW 5: a new click set, this callback\'s clicks\n',
    '    PWK.begin(g && g->ctx.lineBpm() > 0 ? g->sr * 60.0 / g->ctx.lineBpm() : 0);   // task PW 5: a new click set, this callback\'s clicks\n'
    '    NPC.begin();   // task NP 29: the count-in set a \'play\' handed over\n')
rep('        if (E.waitFrames.load(std::memory_order_relaxed) > 0) { E.waitFrames--; L[i] = R[i] = 0.f; continue; }',
    '        if (E.waitFrames.load(std::memory_order_relaxed) > 0) { NPC.at(i, E.waitFrames.load(std::memory_order_relaxed)); E.waitFrames--; L[i] = R[i] = 0.f; continue; }   // task NP 29: the count-in')
rep('        PWK.mix(out[0], out[1], frames);   // task PW 5: the click, past the meters and the listening stage (as the web click)\n',
    '        PWK.mix(out[0], out[1], frames);   // task PW 5: the click, past the meters and the listening stage (as the web click)\n'
    '        NPC.mix(out[0], out[1], frames);   // task NP 29: the count-in\'s clicks, at the same point\n')
rep('\\"retro\\":true}");', '\\"retro\\":true,\\"cin\\":true}");   // task NP 29: cin')
rep('''            E.outPub = -1; E.stopReq = false; E.seekReq = (long long)std::llround(beat * framesPerBeat()); E.waitFrames = (long long)std::llround(inMs * E.rate.load() / 1000.0);''',
    '''            E.outPub = -1; E.stopReq = false; E.seekReq = (long long)std::llround(beat * framesPerBeat());
            { const long long wf = (long long)std::llround(inMs * E.rate.load() / 1000.0); NPC.play(wf, E.rate.load()); E.waitFrames = wf; }   // task NP 29: the count-in set first, then the head start''')
rep('''        else if (c == "click") {   // task PW 5''', '''        else if (c == "cin") {   // task NP 29 (alengine 1.14): the count-in's clicks for the next 'play'
            std::string e; bool ok = true; al::np::CinSet* S = nullptr;
            if (m.has("on") && !m.flag("on")) NPC.put(nullptr);
            else if (m.has("before")) {
                S = new al::np::CinSet();
                const double gn = m.has("gain") ? m.num("gain", -1) : 0.5;
                if (!std::isfinite(gn) || gn < 0 || gn > 4) { ok = false; e = "gain is 0 to 4"; }
                ok = ok && al::pw::clickB64(m.str("hi"), S->s[0], e) && al::pw::clickB64(m.str("lo"), S->s[1], e) && al::np::cinBefore(m.str("before"), *S, e);
                if (ok) { S->gain = (float)gn; NPC.put(S); } else delete S;
            }
            if (!ok) { say(re + "\\"ok\\":false,\\"error\\":" + jstr(e) + "}"); continue; }
            say(re + "\\"ok\\":true,\\"armed\\":" + std::to_string(NPC.pending ? NPC.pending->sec.size() : 0) + ",\\"sets\\":" + std::to_string(NPC.sets.load()) + ",\\"taken\\":" + std::to_string(NPC.taken.load()) + ",\\"fired\\":" + std::to_string(NPC.fired.load()) + ",\\"missed\\":" + std::to_string(NPC.missed.load()) + "}"); }
        else if (c == "click") {   // task PW 5''')
rep('\\"engine\\":\\"alengine 1.13\\"', '\\"engine\\":\\"alengine 1.14\\"')
if not DONE: open(p, 'w').write(s)
print('np29_engine: engine', 'already in' if DONE else 'done')

# the shell passes 'cin' on (desktop/native-engine.js COMMANDS)
p = 'desktop/native-engine.js'; s = open(p).read()
if "'cin'" not in s:
    a = "'vxin', 'retro']);"
    assert s.count(a) == 1
    s = s.replace(a, "'vxin', 'retro', 'cin']);   // cin: task NP 29 (alengine 1.14), the count-in's clicks for the next play", 1)
    open(p, 'w').write(s); print('np29_engine: shell COMMANDS + cin')
