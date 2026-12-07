#!/usr/bin/env python3
# for: v0.907 (task API-104)
"""Task API-104: a resized clip (shorter, start trimmed with off) and a note's velocity on Quasar and Proxima Centauri reach the
   stand-in 421Thalamus scene (s, l, off, note v), Undo gives back each step; no console errors.
   python3 tools/ui-tests/taskAPI_104.py [index.html] [out dir]"""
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
    SC = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips.map(c=>[c.s,c.l,c.off,c.notes.map(x=>x.v)]))"
    for k, nm, st, v0 in (('q', 'Quasar', 0, [.8, .9]), ('a', 'Proxima Centauri', 4, [.85])):
        first = J("%s(IDS.%s)" % (SC, k))
        ok(first == [[st, 4, 0, v0]], nm + ': the scene has the clip', first)
        T = "S.tracks.find(t=>t.id===IDS.%s).clips[0]" % k
        R("(()=>{const c=%s;pushUndo();c.len=2;changed(false)})()" % T); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [[st, 2, 0, v0]], nm + ': a shorter clip is shorter in the scene', J("%s(IDS.%s)" % (SC, k)))
        R("(()=>{const c=%s;pushUndo();c.start+=0.5;c.off=0.5;c.len-=0.5;changed(false)})()" % T); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [[st + .5, 1.5, .5, v0]], nm + ': a start trimmed from the left gives start, length and offset', J("%s(IDS.%s)" % (SC, k)))
        R("(()=>{const c=%s;pushUndo();c.notes[0].v=0.3;changed(false)})()" % T); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [[st + .5, 1.5, .5, [.3] + v0[1:]]], nm + ': a note velocity reaches the scene', J("%s(IDS.%s)" % (SC, k)))
        R("undo();undo();undo()"); pg.wait_for_timeout(400)
        ok(J("%s(IDS.%s)" % (SC, k)) == first, nm + ': three Undos give back the first clip', J("%s(IDS.%s)" % (SC, k)))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
