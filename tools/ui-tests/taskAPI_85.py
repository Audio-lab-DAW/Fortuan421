#!/usr/bin/env python3
# for: v0.907 (task API-85)
"""Task API-85: the device menu with a Black Hole. On track A a Black Hole (Mass changed) is copied with the device
   menu's Copy device and pasted on track B with the chain menu's Paste device, then Duplicated on track A from its menu:
   every copy keeps every value with a fresh id; with a stand-in 421Thalamus both tracks' scene nodes carry their Black
   Holes (two on track A, each with its own Mass after one is changed); Undo takes the Duplicate back; no console errors.
   python3 tools/ui-tests/taskAPI_85.py [index.html] [out dir]"""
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
    R("window.TA=S.tracks[0];window.TB=S.tracks[1];selT=TA.id;window.APF=bhAdd();APF.p.mass=(+APF.p.mass||0)+1;changed(false)")
    R("fxMenu(40,40,TA,APF)"); pick(pg, 'Copy')
    ok(J("!!DEVCLIP&&DEVCLIP.type==='bhole'"), 'Copy device holds the Black Hole', J("DEVCLIP&&DEVCLIP.type"))
    R("selT=TB.id;chainMenu(40,40,TB)"); pick(pg, 'Paste device')
    pb = J("TB.fx.filter(f=>f.type==='bhole').length")
    ok(pb == 1 and J("%s(TB.fx.find(f=>f.type==='bhole'),APF)" % SAME), 'Paste device puts an equal Black Hole with a fresh id on track B', pb)
    ok(J("%s(TB.id)" % NODE) == [J("APF.p.mass")], "track B's scene node carries the pasted Black Hole with its Mass", J("%s(TB.id)" % NODE))
    u0 = J("UNDO.length")
    R("selT=TA.id;fxMenu(40,40,TA,APF)"); pick(pg, 'Duplicate')
    ok(J("TA.fx.filter(f=>f.type==='bhole').length") == 2 and J("%s(TA.fx[TA.fx.indexOf(APF)+1],APF)" % SAME), 'Duplicate puts an equal Black Hole right after it', J("TA.fx.map(f=>f.type)"))
    R("TA.fx[TA.fx.indexOf(APF)+1].p.mass=(+APF.p.mass)+1;changed(false)")
    m = J("%s(TA.id)" % NODE)
    ok(m == [J("APF.p.mass"), J("APF.p.mass") + 1], 'both Black Holes on track A reach the scene, each with its own Mass', m)
    ok(J("UNDO.length") == u0 + 1, 'the Duplicate made one Undo step', J("UNDO.length"))
    R("undo()"); pg.wait_for_timeout(300)
    R("window.TA=S.tracks[0]")
    ok(J("TA.fx.filter(f=>f.type==='bhole').length") == 1, 'Undo takes the Duplicate back', J("TA.fx.map(f=>f.type)"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
