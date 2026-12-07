#!/usr/bin/env python3
# for: v0.907 (task API-98)
"""Task API-98: piano-roll note tools on Quasar and Proxima Centauri clips (prTool 'quantize' and 'up'): the notes move,
   the stand-in 421Thalamus scene node gets the new notes, Undo puts both back; no console errors.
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
      "APQ.clips=[{id:rid(),name:'q',start:0,len:4,notes:[{p:48,s:0.1,l:1,v:.8},{p:60,s:2.2,l:1,v:.9}]}];APA.clips=[{id:rid(),name:'a',start:4,len:4,notes:[{p:36,s:0.65,l:2,v:.85}]}];changed(false);"
      "window.IDS={q:APQ.id,a:APA.id}")
    SN = "(id=>{const n=nbScene(false).scene.nodes.find(n=>n.id===String(id));return n&&(n.clips||[]).map(c=>c.notes.map(x=>[x.p,+x.s.toFixed(3)]))})"
    TN = "(id=>S.tracks.find(t=>t.id===id).clips[0].notes.map(x=>[x.p,+x.s.toFixed(3)]))"
    for k, nm, want_q, want_up in (('q', 'Quasar', [[48, 0], [60, 2.25]], [[60, 0], [72, 2.25]]), ('a', 'Proxima Centauri', [[36, 0.75]], [[48, 0.75]])):
        before = J("%s(IDS.%s)" % (TN, k))
        R("(()=>{const t=S.tracks.find(t=>t.id===IDS.%s);openPR(t,t.clips[0]);PR.snap=.25;t.clips[0].notes.forEach(n=>n.sel=false)})()" % k); pg.wait_for_timeout(400)
        R("prTool('quantize')"); pg.wait_for_timeout(200)
        ok(J("%s(IDS.%s)" % (TN, k)) == want_q and J("%s(IDS.%s)" % (SN, k)) == [want_q], nm + ': Quantize moves the notes and the scene follows', [J("%s(IDS.%s)" % (TN, k)), J("%s(IDS.%s)" % (SN, k))])
        R("prTool('up')"); pg.wait_for_timeout(200)
        ok(J("%s(IDS.%s)" % (TN, k)) == want_up and J("%s(IDS.%s)" % (SN, k)) == [want_up], nm + ': Octave up moves the notes and the scene follows', J("%s(IDS.%s)" % (SN, k)))
        R("undo();undo()"); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (TN, k)) == before and J("%s(IDS.%s)" % (SN, k)) == [before], nm + ': two Undos give back the first notes in the song and the scene', J("%s(IDS.%s)" % (SN, k)))
        R("closePR()"); pg.wait_for_timeout(200)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
