#!/usr/bin/env python3
# for: v0.907 (task API-89)
"""Task API-89: the device menu's Paste after this with a Black Hole. A Black Hole (Mass changed) is copied, then pasted
   after the Saturate of a Saturate, Echo Tape chain on another track: it lands right after the Saturate with every value and
   a fresh id, and the stand-in 421Thalamus scene shows Saturate, Black Hole, Echo Tape; one Undo step takes it back;
   no console errors.  python3 tools/ui-tests/taskAPI_89.py [index.html] [out dir]"""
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
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'A', 'preset': 'acid', 'clips': []}, {'name': 'B', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("window.TA=S.tracks[0];window.TB=S.tracks[1];selT=TA.id;window.APF=bhAdd();APF.p.mass=(+APF.p.mass||0)+4;TB.fx.push(mkFx('sat'));TB.fx.push(mkFx('etape'));changed(false)")
    ORD = "(()=>{const n=nbScene(true).scene.nodes.find(n=>String(n.id)===String(TB.id));return n?(n.fx||[]).map(x=>x.type):null})()"
    R("fxMenu(40,40,TA,APF)"); pick(pg, 'Copy')
    u0 = J("UNDO.length")
    R("selT=TB.id;fxMenu(40,40,TB,TB.fx[0])"); pick(pg, 'Paste')
    ok(J("TB.fx.map(f=>f.type)") == ['sat', 'bhole', 'etape'], 'Paste after this: the Black Hole lands right after the Saturate', J("TB.fx.map(f=>f.type)"))
    ok(J("(()=>{const x={...TB.fx[1]},y={...APF};const fr=x.id!==y.id;delete x.id;delete y.id;return fr&&JSON.stringify(x)===JSON.stringify(y)})()"), 'it keeps every value with a fresh id', '')
    ok(J(ORD) == ['sat', 'bhole', 'etape'], 'the engine scene shows Saturate, Black Hole, Echo Tape', J(ORD))
    ok(J("UNDO.length") == u0 + 1, 'one Undo step', J("UNDO.length"))
    R("undo()"); pg.wait_for_timeout(300)
    ok(J("S.tracks[1].fx.map(f=>f.type)") == ['sat', 'etape'], 'Undo takes it back', J("S.tracks[1].fx.map(f=>f.type)"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
