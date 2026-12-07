#!/usr/bin/env python3
# for: v0.907 (task API-105)
"""Task API-105: clip edits on Quasar and Proxima Centauri survive packing the song as .421 and reopening it: a muted clip
   (still out of the stand-in 421Thalamus scene), a trimmed clip (start, length, offset) and note velocities; no console errors.
   python3 tools/ui-tests/taskAPI_105.py [index.html] [out dir]"""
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
    SC = "(id=>nbScene(false).scene.nodes.find(n=>n.id===String(id)).clips.map(c=>[c.s,c.l,c.off,c.notes.map(x=>[x.p,x.v])]))"
    TC = "(id=>S.tracks.find(t=>t.id===id).clips.map(c=>[c.start,c.len,c.off||0,!!c.mute,c.notes.map(x=>[x.p,x.v])]))"
    R("APQ.clips.push({id:rid(),name:'q2',start:8,len:4,off:0,notes:[{p:50,s:0,l:1,v:.7}]});"
      "(c=>{c.start+=0.5;c.off=0.5;c.len=1.5;c.notes[0].v=0.3})(APQ.clips[0]);APQ.clips[1].mute=true;"
      "(c=>{c.len=2;c.notes[0].v=0.45})(APA.clips[0]);changed(false)"); pg.wait_for_timeout(300)
    before = {k: [J("%s(IDS.%s)" % (TC, k)), J("%s(IDS.%s)" % (SC, k))] for k in 'qa'}
    ok(before['q'][1] == [[.5, 1.5, .5, [[48, .3], [60, .9]]]], 'before saving: the muted Quasar clip is not in the scene', before['q'][1])
    R("""window.APK=(async()=>{const p={id:'api105',name:'api105',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'api105.421'));PJ.list.push({id:'api105b',name:'api105b',S:K.project,view:K.view});switchProject('api105b');window.APDONE=PJ.cur})().catch(e=>{window.APDONE='err '+e})""")
    pg.wait_for_function("!!window.APDONE", timeout=60000)
    ok(J("window.APDONE") == 'api105b', 'the song packed, unpacked and switched to', J("window.APDONE"))
    pg.wait_for_timeout(800)
    R('NBE.on=true;NBE.ready=true')
    for k, nm in (('q', 'Quasar'), ('a', 'Proxima Centauri')):
        ok(J("%s(IDS.%s)" % (TC, k)) == before[k][0], nm + ': reopened, every clip has its start, length, offset, mute and velocities', [J("%s(IDS.%s)" % (TC, k)), before[k][0]])
        ok(J("%s(IDS.%s)" % (SC, k)) == before[k][1], nm + ': reopened, the scene gets the same clips (muted one still out)', J("%s(IDS.%s)" % (SC, k)))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
