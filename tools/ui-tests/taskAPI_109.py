#!/usr/bin/env python3
# for: task API-109
"""Task API-109: Freeze and Unfreeze on Quasar and Proxima Centauri tracks with 421Thalamus on (a stand-in engine): the frozen track gets one
   recorded audio clip that is not silent, the stand-in 421Thalamus scene plays that recording (an audio clip, no instrument notes),
   Unfreeze gives back the notes and the scene plays the instrument again, Undo of the freeze too; no console errors.
   python3 tools/ui-tests/taskAPI_109.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
NODE = "(id=>{const n=nbScene(false).scene.nodes.find(n=>n.id===String(id));return n&&[n.kind,!!n.inst,(n.clips||[]).length,(n.aclips||[]).length]})"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("NBE.on=true;NBE.ready=true;window.APQ=qsAdd();window.APA=as4Add();"
      "APQ.clips=[{id:rid(),name:'q',start:0,len:2,off:0,notes:[{p:48,s:0,l:1,v:.8}]}];APA.clips=[{id:rid(),name:'a',start:0,len:2,off:0,notes:[{p:48,s:0,l:1,v:.85}]}];changed(false);"
      "S.tracks[0].clips=[{id:rid(),name:'p',start:0,len:2,off:0,notes:[{p:48,s:0,l:1,v:.8}]}];changed(false);"
      "window.IDS={q:APQ.id,a:APA.id,p:S.tracks[0].id}")
    for k, nm in (('q', 'Quasar'), ('a', 'Proxima Centauri'), ('p', 'Acid (a web synth)')):
        T = "S.tracks.find(t=>t.id===IDS.%s)" % k
        ok(J("%s(IDS.%s)" % (NODE, k)) == ['midi', True, 1, 0], nm + ': the scene plays the instrument clip', J("%s(IDS.%s)" % (NODE, k)))
        R("window.APDONE=0;freezeTrack(%s,'post').then(()=>APDONE=1,e=>APDONE=String(e))" % T)
        pg.wait_for_function("window.APDONE!==0", timeout=240000)
        fr = J("(()=>{const t=%s,c=t.clips[0],B=c&&srcView(c);let pk=0;if(B&&B.buf)for(let i=0;i<B.buf.numberOfChannels;i++){const d=B.buf.getChannelData(i);for(let j=0;j<d.length;j++)pk=Math.max(pk,Math.abs(d[j]))}return[!!t.frz,t.clips.length,!!(c&&c.buf),+pk.toFixed(4)]})()" % T)
        ok(fr[0] and fr[1] == 1 and fr[2] and (k != 'p' or fr[3] > 0.001), nm + ': frozen to one recorded audio clip' + (' that is not silent' if k == 'p' else ''), fr)
        nd = J("%s(IDS.%s)" % (NODE, k))
        ok(nd is not None and nd[3] == 1, nm + ': the 421Thalamus scene plays the frozen recording (one audio clip)', nd)
        ok(nd is not None and nd[2] == 0, nm + ': the scene no longer plays the instrument notes while frozen', nd)
        R("window.APDONE=0;freezeTrack(%s).then(()=>APDONE=1)" % T); pg.wait_for_function("window.APDONE!==0")
        ok(J("%s(IDS.%s)" % (NODE, k)) == ['midi', True, 1, 0] and J("!%s.frz&&%s.clips[0].notes.length" % (T, T)) == 1, nm + ': Unfreeze gives back the notes and the scene plays the instrument', J("%s(IDS.%s)" % (NODE, k)))
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("!!%s.frz" % T) is True, nm + ': Undo of Unfreeze freezes again', J("!!%s.frz" % T))
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("!%s.frz" % T) is True and J("%s(IDS.%s)" % (NODE, k)) == ['midi', True, 1, 0], nm + ': Undo of the freeze gives the live instrument back', J("%s(IDS.%s)" % (NODE, k)))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
