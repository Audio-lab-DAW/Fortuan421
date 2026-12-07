#!/usr/bin/env python3
# for: v0.907 (task API-87)
"""Task API-87: deleting a Black Hole from its device menu. A Black Hole (Mass changed) between a Saturate and an Echo
   Tape is turned off and on again (the engine scene drops it and brings it back), then Deleted from the menu: it leaves the
   track and the engine scene, the neighbours keep their order; Undo brings it back in its place with every value and it
   reaches the scene again; no console errors.  python3 tools/ui-tests/taskAPI_87.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
NODE = "(id=>{const n=nbScene(true).scene.nodes.find(n=>String(n.id)===String(id));return n?(n.fx||[]).filter(x=>x.type==='bhole').map(x=>x.p&&x.p.mass):null})"
SAME = "((a,b)=>{const x={...a},y={...b};delete x.id;delete y.id;return JSON.stringify(x)===JSON.stringify(y)&&a.id!==b.id})"
def pick(pg, label):
    pg.wait_for_timeout(200)
    pg.evaluate("l=>{const b=[...ctxm.querySelectorAll('button')].find(b=>b.textContent.trim().startsWith(l)&&!b.disabled);if(!b)throw new Error('no '+l+': '+[...ctxm.querySelectorAll('button')].map(b=>b.textContent.trim()).join('|'));b.click()}", label)
    pg.wait_for_timeout(300)
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'A', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("window.TA=S.tracks[0];selT=TA.id;TA.fx.push(mkFx('sat'));window.APF=bhAdd();APF.p.mass=(+APF.p.mass||0)+2;TA.fx.push(mkFx('etape'));changed(false);window.WANT=JSON.parse(JSON.stringify(APF))")
    ORD = "(()=>{const n=nbScene(true).scene.nodes.find(n=>String(n.id)===String(S.tracks[0].id));return n?(n.fx||[]).map(x=>x.type):null})()"
    ok(J(ORD) == ['sat', 'bhole', 'etape'], 'the scene has Saturate, Black Hole, Echo Tape in order', J(ORD))
    R("fxMenu(40,40,TA,APF)"); pick(pg, 'Turn off')
    ok(J("APF.on") is False and 'bhole' not in (J(ORD) or []), 'Turn off: the Black Hole leaves the engine scene', J(ORD))
    R("fxMenu(40,40,TA,APF)"); pick(pg, 'Turn on')
    ok(J("APF.on") is True and J(ORD) == ['sat', 'bhole', 'etape'], 'Turn on: it is back in its place', J(ORD))
    R("fxMenu(40,40,TA,APF)"); pick(pg, 'Delete')
    ok(J("S.tracks[0].fx.map(f=>f.type)") == ['sat', 'etape'] and J(ORD) == ['sat', 'etape'], 'Delete: gone from the track and the scene, neighbours in order', J(ORD))
    R("undo()"); pg.wait_for_timeout(300)
    back = J("(()=>{const f=S.tracks[0].fx[1];return !!f&&JSON.stringify(f)===JSON.stringify(WANT)})()")
    ok(back and J("S.tracks[0].fx.map(f=>f.type)") == ['sat', 'bhole', 'etape'], 'Undo: the Black Hole is back in its place with every value', J("S.tracks[0].fx.map(f=>f.type)"))
    ok(J(ORD) == ['sat', 'bhole', 'etape'], 'Undo: it reaches the engine scene again', J(ORD))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
