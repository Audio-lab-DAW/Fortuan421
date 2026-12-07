#!/usr/bin/env python3
# for: v0.907 (task API-97)
"""Task API-97: a tempo change (setBpm) in a song with Quasar and Proxima Centauri tracks: the stand-in 421Thalamus scene
   gets the new bpm, both nodes keep their instrument, clip place and notes (MIDI clips stay in beats), the tracks' values
   are untouched; Undo brings back the old tempo in the song and the scene, Redo the new one; no console errors.
   python3 tools/ui-tests/taskAPI_97.py [index.html] [out dir]"""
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
    R("NBE.on=true;NBE.ready=true;setBpm(120);window.APQ=qsAdd();window.APA=as4Add();"
      "APQ.clips=[{id:rid(),name:'q',start:2,len:4,notes:[{p:48,s:0,l:1,v:.8},{p:60,s:2,l:2,v:.9}]}];APA.clips=[{id:rid(),name:'a',start:6,len:4,notes:[{p:36,s:0.5,l:3,v:.85}]}];changed(false);"
      "window.W={q:%s(APQ),a:%s(APA),nq:%s(APQ.id),na:%s(APA.id)}" % (STRIP, STRIP, NODE, NODE))
    ok(J("nbScene(false).scene.bpm") == 120, 'scene starts at 120 bpm', J("nbScene(false).scene.bpm"))
    R("setBpm(90)"); pg.wait_for_timeout(300)
    ok(J("S.bpm") == 90 and J("nbScene(false).scene.bpm") == 90, 'after setBpm(90) the song and the scene say 90', J("[S.bpm,nbScene(false).scene.bpm]"))
    for k, nm in (('q', 'APQ'), ('a', 'APA')):
        ok(J("%s(%s)===W.%s" % (STRIP, nm, k)), nm + ': track values, clip place and notes unchanged by the tempo change', J("%s.clips.map(c=>[c.start,c.len])" % nm))
        ok(J("%s(%s.id)===W.n%s" % (NODE, nm, k)), nm + ': scene node keeps the instrument and the notes', J("%s(%s.id)" % (NODE, nm)))
    R("undo()"); pg.wait_for_timeout(300)
    ok(J("S.bpm") == 120 and J("nbScene(false).scene.bpm") == 120, 'Undo brings back 120 in the song and the scene', J("[S.bpm,nbScene(false).scene.bpm]"))
    ok(J("(()=>{const q=S.tracks.find(t=>t.id===APQ.id),a=S.tracks.find(t=>t.id===APA.id);return !!q&&!!a&&%s(q)===W.q&&%s(a)===W.a})()" % (STRIP, STRIP)), 'after Undo both tracks are as before', '')
    R("redo()"); pg.wait_for_timeout(300)
    ok(J("S.bpm") == 90 and J("nbScene(false).scene.bpm") == 90, 'Redo gives 90 again', J("[S.bpm,nbScene(false).scene.bpm]"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
