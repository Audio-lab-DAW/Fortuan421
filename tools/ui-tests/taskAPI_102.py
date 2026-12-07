#!/usr/bin/env python3
# for: v0.907 (task API-102)
"""Task API-102: piano-roll note tools on Quasar and Proxima Centauri clips (prTool 'half', 'qends', 'flip'; 'chop', 'glue', 'quantize50'):
   each gives the expected notes and the stand-in 421Thalamus scene node gets the new notes, three Undos put both back; no console errors.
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
    NS = "(id=>S.tracks.find(t=>t.id===id).clips[0].notes.map(x=>[x.p,+x.s.toFixed(3),+x.l.toFixed(3)]).sort((a,b)=>a[1]-b[1]||a[0]-b[0]))"
    SS = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips[0].notes.map(x=>[x.p,+x.s.toFixed(3),+x.l.toFixed(3)]).sort((a,b)=>a[1]-b[1]||a[0]-b[0]))"
    CASES = (('q', 'Quasar', (('half', [[48, 0.1, 0.5], [60, 2.2, 0.5]]), ('qends', [[48, 0.1, 0.4], [60, 2.2, 0.55]]), ('flip', [[60, 0.1, 0.4], [48, 2.2, 0.55]]))),
             ('a', 'Proxima Centauri', (('chop', None), ('glue', [[36, 0.65, 2]]), ('quantize50', [[36, 0.7, 2]]))))
    for k, nm, steps in CASES:
        before = J("%s(IDS.%s)" % (NS, k))
        R("(()=>{const t=S.tracks.find(t=>t.id===IDS.%s);openPR(t,t.clips[0]);PR.snap=.25;t.clips[0].notes.forEach(n=>n.sel=false)})()" % k); pg.wait_for_timeout(400)
        for tool, want in steps:
            R("prTool('%s')" % tool); pg.wait_for_timeout(200)
            got, sc = J("%s(IDS.%s)" % (NS, k)), J("%s(IDS.%s)" % (SS, k))
            if want is None and tool == 'chop': want = got if (len(got) == 8 and all(n[2] == 0.25 for n in got)) else 'chop: 8 notes of 1/16'
            if want is None and tool == 'reverse': want = got if (len(got) == 16 and got[0][1] == 0.65 and got[-1][1] == 4.4) else 'reverse: same span'
            ok(got == want and sc == got, nm + ': ' + tool + ' gives the expected notes and the scene follows', [got[:3], sc[:3], len(got)])
        R("undo();undo();undo()"); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (NS, k)) == before and J("%s(IDS.%s)" % (SS, k)) == before, nm + ': three Undos give back the first notes in the song and the scene', J("%s(IDS.%s)" % (SS, k)))
        R("closePR()"); pg.wait_for_timeout(200)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
