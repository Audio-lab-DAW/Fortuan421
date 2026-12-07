#!/usr/bin/env python3
# for: v0.907 (task API-95)
"""Task API-95: Black Hole presets and Undo. With a stand-in 421Thalamus, a Black Hole with a knob changed by hand: picking
   each of three presets in the device's own preset menu changes the values and the engine scene; one Undo after a preset
   brings back every value before it (scene too), a second Undo goes one more step back; Redo puts the preset again.
   python3 tools/ui-tests/taskAPI_95.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
P = "JSON.stringify(S.tracks[0].fx.find(f=>f.type==='bhole').p)"
SP = "(()=>{const p=Object.assign({},nbScene(true).scene.nodes[0].fx.find(f=>f.type==='bhole').p);delete p._sq;delete p.dshow;return JSON.stringify(p)})()"  # _sq (lane N's quality) and dshow (display shown) are added for the engine
def pre(R, slug):
    R("(()=>{const s=document.querySelector('#fxin .bhdev select[data-x=pre]');s.value=%s;s.dispatchEvent(new Event('change',{bubbles:true}))})()" % json.dumps(slug))
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole'}]}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("selT=S.tracks[0].id;pushUndo();S.tracks[0].fx.find(f=>f.type==='bhole').p.mass=133;changed(false);renderFx()"); pg.wait_for_timeout(400)
    slugs = J("Object.keys(FXPRE.bhole).filter(k=>FXPRE.bhole[k][0].startsWith('Starting points|')).slice(0,3)")
    ok(len(slugs) == 3, 'three Starting points presets found', slugs)
    hist = [(J(P), J(SP))]
    for s in slugs:
        pre(R, s); pg.wait_for_timeout(300)
        hist.append((J(P), J(SP)))
    ok(all(hist[i][0] != hist[i - 1][0] for i in range(1, 4)), 'each preset changes the values', '')
    ok(all(h[0] == h[1] for h in hist), 'the engine scene follows every preset', [i for i, h in enumerate(hist) if h[0] != h[1]])
    R("undo()"); pg.wait_for_timeout(300)
    ok(J(P) == hist[2][0] and J(SP) == hist[2][0], 'one Undo brings back every value before the last preset (scene too)', '')
    R("undo()"); pg.wait_for_timeout(300)
    ok(J(P) == hist[1][0], 'a second Undo goes one more preset back', '')
    R("undo()"); pg.wait_for_timeout(300)
    ok(J(P) == hist[0][0] and json.loads(J(P))['mass'] == 133, 'a third Undo: the hand-set values (Mass 133) are back', json.loads(J(P)).get('mass'))
    has_redo = J("typeof redo==='function'")
    if has_redo:
        R("redo()"); pg.wait_for_timeout(300)
        ok(J(P) == hist[1][0] and J(SP) == hist[1][0], 'Redo puts the first preset again (scene too)', '')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
