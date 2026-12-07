#!/usr/bin/env python3
# for: v0.907 (task API-103)
"""Task API-103: the command 'Mute / unmute the selected clip' (SCA clipmute) and moving a clip on Quasar and Proxima Centauri:
   a muted clip leaves the stand-in 421Thalamus scene, unmute brings it back, a moved clip's start follows, Undo; no console errors.
   python3 tools/ui-tests/taskAPI_103.py [index.html] [out dir]"""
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
    SC = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips.map(c=>c.s).sort((a,b)=>a-b))"
    MUTE = "(()=>{SCA.find(c=>c.id==='clipmute').run()})()"
    for k, nm, st in (('q', 'Quasar', 0), ('a', 'Proxima Centauri', 4)):
        R("selC=S.tracks.find(t=>t.id===IDS.%s).clips[0].id" % k)
        R(MUTE); pg.wait_for_timeout(300)
        ok(J("S.tracks.find(t=>t.id===IDS.%s).clips[0].mute" % k) is True and J("%s(IDS.%s)" % (SC, k)) == [], nm + ': a muted clip leaves the scene', J("%s(IDS.%s)" % (SC, k)))
        R(MUTE); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [st], nm + ': unmute brings it back', J("%s(IDS.%s)" % (SC, k)))
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [], nm + ': Undo of unmute mutes it again in the scene', J("%s(IDS.%s)" % (SC, k)))
        R("undo()"); pg.wait_for_timeout(300)
        R("(()=>{const t=S.tracks.find(t=>t.id===IDS.%s);pushUndo();t.clips[0].start+=8;changed(false)})()" % k); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [st + 8], nm + ': a moved clip starts later in the scene', J("%s(IDS.%s)" % (SC, k)))
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("%s(IDS.%s)" % (SC, k)) == [st], nm + ': Undo puts it back', J("%s(IDS.%s)" % (SC, k)))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
