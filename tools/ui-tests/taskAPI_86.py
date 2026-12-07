#!/usr/bin/env python3
# for: v0.907 (task API-86)
"""Task API-86: a Black Hole copied in one song and pasted in another. The device menu's Copy takes a Black Hole (Mass
   changed) in song 1; a second song is opened (switchProject); the chain menu's Paste device puts an equal Black Hole with
   a fresh id on its track, which (stand-in 421Thalamus) reaches that song's engine scene with the Mass; switching back,
   song 1 still has its own Black Hole unchanged; no console errors.  python3 tools/ui-tests/taskAPI_86.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
NODE = "(id=>{const n=nbScene(true).scene.nodes.find(n=>String(n.id)===String(id));return n?(n.fx||[]).filter(x=>x.type==='bhole').map(x=>x.p&&x.p.mass):null})"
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
    R("PJ.list.push({id:'api86a',name:'api86a',S:JSON.parse(JSON.stringify(S)),view:null});switchProject('api86a')")
    pg.wait_for_timeout(800)
    R("NBE.on=true;NBE.ready=true")
    R("selT=S.tracks[0].id;window.APF=bhAdd();APF.p.mass=(+APF.p.mass||0)+3;changed(false);window.WANT=JSON.parse(JSON.stringify(APF));window.APP1=PJ.cur")
    R("fxMenu(40,40,S.tracks[0],APF)"); pick(pg, 'Copy')
    R("""const s2=JSON.parse(JSON.stringify(S));s2.tracks.forEach(t=>{t.id=rid();t.fx=[];t.name='Other'});s2.pauto={};
      PJ.list.push({id:'api86',name:'api86',S:s2,view:null});switchProject('api86')""")
    pg.wait_for_timeout(800)
    R("NBE.on=true;NBE.ready=true")
    ok(J("PJ.cur") == 'api86' and J("S.tracks.every(t=>!(t.fx||[]).some(f=>f.type==='bhole'))"), 'song 2 is open, without a Black Hole', J("PJ.cur"))
    R("window.TB=S.tracks[0];selT=TB.id;chainMenu(40,40,TB)"); pick(pg, 'Paste device')
    got = J("(()=>{const f=TB.fx.find(f=>f.type==='bhole');if(!f)return null;const x={...f},y={...WANT};const fresh=x.id!==y.id;delete x.id;delete y.id;return [fresh,JSON.stringify(x)===JSON.stringify(y)]})()")
    ok(got == [True, True], 'Paste device in song 2: an equal Black Hole with a fresh id', got)
    ok(J("%s(TB.id)" % NODE) == [J("WANT.p.mass")], "song 2's engine scene carries it with the Mass", J("%s(TB.id)" % NODE))
    R("switchProject(APP1)")
    pg.wait_for_timeout(800)
    one = J("(()=>{const f=S.tracks[0].fx.filter(f=>f.type==='bhole');return f.length===1&&JSON.stringify(f[0])===JSON.stringify(WANT)})()")
    ok(J("PJ.cur") == J("APP1") and one, 'back in song 1: its own Black Hole is unchanged', J("PJ.cur"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
