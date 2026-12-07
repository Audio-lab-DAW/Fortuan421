#!/usr/bin/env python3
# for: v0.904 (task API-33; API 7 Dec: no index.html commit names API-33, so the gate skipped this test)
"""Task API 33: Proxima Centauri's presets set the six AS3 R4e ids (Pitch snap, Snap time, Accent, Loop, Wave 1 and 2 Restart)
   to their engine defaults (0, 30, 0, 8, 0, 0) when a preset does not name them, so a value never leaks from the preset before;
   the defaults reach the engine message and State B stores them. python3 tools/ui-tests/taskAPI_33.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
DEF = {'penv': 0, 'ptime': 30, 'accent': 0, 'tloop': 8, 'w1retrig': 0, 'w2retrig': 0}
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("runCommand('inst.acen.add')"); pg.wait_for_timeout(300)
    ids = json.dumps(list(DEF))
    pick = lambda: J("(()=>{const I=S.tracks[1].inst,o={};for(const k of %s)o[k]=I[k];return o})()" % ids)
    ok(pick() == DEF, 'a new Proxima Centauri starts with the engine defaults of the six ids', pick())
    for name, want in [('Rubber Hull', {'penv': 1, 'ptime': 14}), ('Critical Line', {'accent': 40}), ('Pulse Talker', {'tloop': 6})]:
        R("instApply(S.tracks[1].inst,as4Key(%s))" % json.dumps(name))
        got = pick(); exp = dict(DEF, **want)
        ok(got == exp, name + ' sets its own values and the defaults for the rest', got)
    R("instApply(S.tracks[1].inst,as4Key('Tight Orbit'))")
    ok(pick() == DEF, 'Tight Orbit after Pulse Talker: nothing leaks from the presets before', pick())
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    ok(all(M.get(k) == v for k, v in DEF.items()), 'the defaults reach the engine message', {k: M.get(k) for k in DEF})
    R("S.tracks[1].inst.accent=55;runCommand('inst.acen.setB')")
    B = J("S.tracks[1].inst.b")
    ok(B.get('accent') == 55 and B.get('tloop') == 8, 'State B stores the six ids', {k: B.get(k) for k in DEF})
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
