#!/usr/bin/env python3
# for: v0.907 (task API-92)
"""Task API-92: real knob drags on the three new devices' panels. With a stand-in 421Thalamus, for the Black Hole (effect),
   Quasar and Proxima Centauri (instruments, Plain view): the first knobs of the open panel (div.kn) are dragged up with the mouse; each
   value moves, the new value reaches the engine scene, one Undo puts it back (scene too); no console errors.
   python3 tools/ui-tests/taskAPI_92.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
# a knob's value (its control in CT), its normalised place, and the scene node of the selected track as text
VAL = "(c=>{const C=CT.get(c);const n=nbScene(true).scene.nodes.find(n=>n.id===String(selT));return C?[C.get(),C.spec.n(C.get()),JSON.stringify(n&&[n.inst,n.fx])]:[null,null,null]})"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    pg.set_viewport_size({'width': 2600, 'height': 1100}); pg.wait_for_timeout(300)  # the Black Hole panel is wider than 1600
    for name, make, sel in [('Black Hole', "selT=S.tracks[0].id;bhAdd();renderFx()", '#fxin .bhdev div.kn[data-c]'),
                            ('Quasar', "(()=>{const t=qsAdd();selT=t.id;renderFx()})()", '#fxin div.kn[data-c]'),
                            ('Proxima Centauri', "(()=>{const t=as4Add();selT=t.id;UI.as4View='plain';renderFx()})()", '#fxin div.kn[data-c]')]:
        R(make); pg.wait_for_timeout(600)
        cs = J("[...document.querySelectorAll('%s')].filter(e=>{const r=e.getBoundingClientRect();return r.width>4&&r.height>4&&r.right<innerWidth&&r.left>=0}).map(e=>e.dataset.c)" % sel)
        good = 0; tried = []
        for c in cs[:6]:
            v0 = J("%s(%s)" % (VAL, json.dumps(c)))
            if not isinstance(v0[0], (int, float)): continue
            loc = pg.locator('#fxin div.kn[data-c="%s"]' % c).first
            pg.mouse.wheel(0, 1); loc.evaluate("e=>e.scrollIntoView({block:'center'})"); pg.wait_for_timeout(200)
            bb = loc.bounding_box(); x, y = bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2
            d = -6 if v0[1] < 0.5 else 6
            pg.mouse.move(x, y); pg.mouse.down()
            for i in range(1, 9): pg.mouse.move(x, y + d * i)
            pg.mouse.up(); pg.wait_for_timeout(250)
            v1 = J("%s(%s)" % (VAL, json.dumps(c)))
            moved = isinstance(v1[0], (int, float)) and abs(v1[0] - v0[0]) > 1e-9
            scene = v1[2] != v0[2]
            R("undo()"); pg.wait_for_timeout(250)
            v2 = J("%s(%s)" % (VAL, json.dumps(c)))
            back = v2[0] == v0[0] and v2[2] == v0[2]
            tried.append((c.split(':')[-1], v0[0], v1[0], v2[0], moved, scene, back))
            if moved and scene and back: good += 1
            if len(tried) >= 3: break
        ok(len(tried) == 3 and good == 3, name + ': 3 knobs dragged: value moves, reaches the scene, Undo puts it back', tried)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
