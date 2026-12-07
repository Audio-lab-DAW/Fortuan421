#!/usr/bin/env python3
# for: v0.907 (task API-93)
"""Task API-93: a MIDI clip copied from a Quasar track (clip menu Copy) and pasted on a Proxima Centauri track at the playhead
   (Paste at playhead): the copy lands on Proxima at the playhead's beat with every note and a fresh id, the full stand-in
   421Thalamus scene gives the Proxima node that clip, the Quasar clip is unchanged; Undo takes the paste back (scene too);
   Cut from Quasar removes its clip from the scene; no console errors.
   python3 tools/ui-tests/taskAPI_93.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
CL = "(id=>{const n=nbScene(false).scene.nodes.find(n=>n.id===String(id));return n&&(n.clips||[]).map(c=>[c.s,c.l,c.notes.map(x=>[x.p,x.s,x.l])])})"
def pick(pg, label):
    pg.wait_for_timeout(200)
    pg.evaluate("l=>{const b=[...ctxm.querySelectorAll('button')].find(b=>b.textContent.trim().startsWith(l)&&!b.disabled);if(!b)throw new Error('no '+l+': '+[...ctxm.querySelectorAll('button')].map(b=>b.textContent.trim()).join('|'));b.click()}", label)
    pg.wait_for_timeout(300)
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("window.APQ=qsAdd();window.APA=as4Add();window.APC={id:rid(),name:'Q riff',start:0,len:4,notes:[{p:48,s:0,l:1,v:.8},{p:55,s:1,l:1,v:.7},{p:60,s:2,l:2,v:.9}]};"
      "APQ.clips=[APC];APA.clips=[];changed(false)")
    q0 = J("%s(APQ.id)" % CL)
    ok(q0 == [[0, 4, [[48, 0, 1], [55, 1, 1], [60, 2, 2]]]], 'Quasar clip in the full scene', q0)
    R("selClear();clipMenu(40,40,APQ,APC)"); pick(pg, "Copy")  # selClear: what the click on the clip does first
    R("selT=APA.id;pos=8;dirty=true"); pg.wait_for_timeout(200)
    at = J("Math.max(0,Math.round(curDisp()*4)/4)")
    R("clipMenu(40,40,APQ,APC)"); pick(pg, 'Paste at playhead')
    pc = J("APA.clips.map(c=>[c.start,c.len,c.id!==APC.id,c.notes.map(x=>[x.p,x.s,x.l])])")
    ok(len(pc) == 1 and pc[0][0] == at and pc[0][1] == 4 and pc[0][2] and pc[0][3] == q0[0][2], 'the copy lands on Proxima at the playhead with every note and a fresh id', (at, pc))
    ok(J("%s(APA.id)" % CL) == [[at, 4, q0[0][2]]], "Proxima's scene node gets the clip", J("%s(APA.id)" % CL))
    ok(J("%s(APQ.id)" % CL) == q0, 'the Quasar clip is unchanged', '')
    R("undo()"); pg.wait_for_timeout(300)
    ok(J("S.tracks.find(t=>t.id===APA.id).clips.length===0&&(%s(APA.id)||[]).length===0" % CL), 'Undo takes the paste back (scene too)', J("%s(APA.id)" % CL))
    R("window.APQ=S.tracks.find(t=>t.id===APQ.id);selClear();clipMenu(40,40,APQ,APQ.clips[0])"); pick(pg, 'Cut')
    ok(J("APQ.clips.length===0&&(%s(APQ.id)||[]).length===0" % CL), 'Cut removes the Quasar clip from the track and the scene', J("%s(APQ.id)" % CL))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
