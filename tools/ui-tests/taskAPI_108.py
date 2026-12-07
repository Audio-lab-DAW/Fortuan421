#!/usr/bin/env python3
# for: v0.907 (task API-108)
"""Task API-108: a MIDI Utility with a fixed velocity (vfix 127) and a range (lo..hi, fold) put on Quasar and Proxima Centauri tracks: the stand-in 421Thalamus scene
   gets full velocity and notes folded into the range, the clip itself keeps its notes, turning the device off gives the plain notes, Undo removes it; no console errors.
   python3 tools/ui-tests/taskAPI_108.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
STRIP = "(t=>{const c=JSON.parse(JSON.stringify(t));delete c.lfArt;for(const k in c)if(k[0]==='_')delete c[k];return JSON.stringify(c)})"
NODE = "(id=>{const n=nbScene(false).scene.nodes.find(n=>n.id===String(id));return n&&JSON.stringify([!!n.inst,(n.clips||[]).map(c=>c.notes.map(x=>[x.p,x.s,x.l]))])})"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("NBE.on=true;NBE.ready=true;window.APQ=qsAdd();window.APA=as4Add();"
      "APQ.clips=[{id:rid(),name:'q',start:0,len:4,off:0,notes:[{p:48,s:0.1,l:1,v:.8},{p:60,s:2.2,l:1,v:.9}]}];APA.clips=[{id:rid(),name:'a',start:4,len:4,off:0,notes:[{p:36,s:0.65,l:2,v:.85}]}];changed(false);"
      "window.IDS={q:APQ.id,a:APA.id}")
    SC = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips.map(c=>c.notes.map(x=>[x.p,x.v])))"
    TC = "(id=>S.tracks.find(t=>t.id===id).clips.map(c=>c.notes.map(x=>x.p)))"
    for k, nm, ps, pv, fold in (('q', 'Quasar', [48, 60], [.8, .9], [60, 60]), ('a', 'Proxima Centauri', [36], [.85], [60])):
        T = "S.tracks.find(t=>t.id===IDS.%s)" % k
        ok(J("%s(IDS.%s)" % (SC, k)) == [[list(x) for x in zip(ps, pv)]], nm + ': the scene has the plain notes', J("%s(IDS.%s)" % (SC, k)))
        R("(()=>{const t=%s;pushUndo();const f=mkFx('mutil');f.p.vfix=127;f.p.lo=60;f.p.hi=71;f.p.rmode='fold';t.fx=t.fx||[];t.fx.unshift(f);window.APF=f;changed(false)})()" % T); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [[[p, 1] for p in fold]], nm + ': with fixed velocity and a folded range the scene gets full velocity, notes inside the range', J("%s(IDS.%s)" % (SC, k)))
        ok(J("%s(IDS.%s)" % (TC, k)) == [ps], nm + ': the clip keeps its own notes', J("%s(IDS.%s)" % (TC, k)))
        R("APF.on=false;changed(false)"); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [[list(x) for x in zip(ps, pv)]], nm + ': the device turned off gives the plain notes', J("%s(IDS.%s)" % (SC, k)))
        R("APF.on=true;changed(false);undo()"); pg.wait_for_timeout(400)
        ok(J("%s(IDS.%s)" % (SC, k)) == [[list(x) for x in zip(ps, pv)]] and J("%s.fx.some(f=>f.type==='mutil')" % T) is False, nm + ': Undo removes the device and the scene is plain again', J("%s(IDS.%s)" % (SC, k)))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
