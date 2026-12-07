#!/usr/bin/env python3
# for: v0.907 (task API-100)
"""Task API-100: Duplicate (the clip menu's action: pushUndo, dupClip) on Quasar and Proxima Centauri clips: the copy right after
   the clip with the same notes and a fresh id, the stand-in 421Thalamus scene node gets both, Undo gives back one clip; no console errors.
   python3 tools/ui-tests/taskAPI_98.py [index.html] [out dir]"""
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
    SC = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips.map(c=>[c.s,c.l,c.off]).sort((a,b)=>a[0]-b[0]))"
    TC = "(id=>S.tracks.find(t=>t.id===id).clips.map(c=>[c.start,c.len,c.off||0]).sort((a,b)=>a[0]-b[0]))"
    NT = "(id=>S.tracks.find(t=>t.id===id).clips.sort((a,b)=>a.start-b.start).map(c=>c.notes.map(x=>[x.p,x.s,x.l])))"
    SN = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips.sort((a,b)=>a.s-b.s).map(c=>c.notes.map(x=>[x.p,x.s,x.l])))"
    for k, nm, want in (('q', 'Quasar', [[0, 4, 0], [4, 4, 0]]), ('a', 'Proxima Centauri', [[4, 4, 0], [8, 4, 0]])):
        before = J("%s(IDS.%s)" % (TC, k))
        R("(()=>{const t=S.tracks.find(t=>t.id===IDS.%s);pushUndo();dupClip(t,t.clips[0]);changed(false)})()" % k); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (TC, k)) == want and J("%s(IDS.%s)" % (SC, k)) == want, nm + ': Duplicate puts the copy right after the clip, in the song and the scene', [J("%s(IDS.%s)" % (TC, k)), J("%s(IDS.%s)" % (SC, k))])
        n = J("%s(IDS.%s)" % (NT, k))
        ok(len(n) == 2 and n[0] == n[1] and J("%s(IDS.%s)" % (SN, k)) == n, nm + ': the copy has the same notes and the scene plays both', [n, J("%s(IDS.%s)" % (SN, k))])
        ok(J("(id=>{const c=S.tracks.find(t=>t.id===id).clips;return new Set(c.map(x=>x.id)).size===c.length&&selC===c.sort((a,b)=>a.start-b.start)[1].id})(IDS.%s)" % k), nm + ': the copy has a fresh id and is selected')
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (TC, k)) == before and J("%s(IDS.%s)" % (SC, k)) == before, nm + ': Undo removes the copy from the song and the scene', [J("%s(IDS.%s)" % (TC, k)), J("%s(IDS.%s)" % (SC, k))])
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
