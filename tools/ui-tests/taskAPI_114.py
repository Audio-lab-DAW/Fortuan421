#!/usr/bin/env python3
# for: v0.908 (task API-114)
"""Task API-114: stems of Quasar and Proxima Centauri tracks rendered by 421Thalamus (a stand-in engine, NP 5's export path): each stem's
   scene holds only that track with its instrument and note, straight to the master, its send into a Black Hole return left out; a frozen
   Quasar track's stem plays its frozen recording as an audio clip (API-109); the engine's sound is the stem.
   python3 tools/ui-tests/taskAPI_114.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPB=[];window.NPFAIL=false;window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},
  cmd(c,o){return Promise.resolve({ok:true})},on(){return()=>{}},
  bounce(scene,bufs,o){NPB.push({scene:JSON.parse(JSON.stringify(scene)),bufs:bufs.length,o});if(NPFAIL)return Promise.resolve({ok:false,error:'test'});
    const n=Math.round((o.to-o.from)*60/S.bpm*o.rate),L=new Float32Array(n).fill(.25),R=new Float32Array(n).fill(.25);return Promise.resolve({ok:true,L,R,frames:n,rate:o.rate,realtime:50})}};
  NBE.ready=true;NBE.on=true"""
RUN = """(async a=>{const[only,stems,label]=a;EXR={stems,phase:'render',label,t0:performance.now(),lastQ:0,lastT:performance.now(),k:0,n:0,done:0,jobs:1,base:0,span:1};
  const c=document.getElementById('exCancel');if(c)c.hidden=false;const n0=NPB.length;let b;
  try{b=await renderMixChunked(48000,0,4,0,false,only,null,false)}finally{if(c)c.hidden=true}
  const x=NPB.length>n0?NPB[NPB.length-1]:null;return{native:!!x,scene:x&&x.scene,v:b?b.getChannelData(0)[100]:null,api:nbApi()===window.audiolabDesktop.nativeEngine}})(%s)"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("window.APQ=qsAdd();APQ.name='Q1';window.APA=as4Add();APA.name='A1';"
      "APQ.clips=[{id:rid(),name:'q',start:0,len:2,off:0,notes:[{p:48,s:0,l:1,v:.8}]}];APA.clips=[{id:rid(),name:'a',start:0,len:2,off:0,notes:[{p:50,s:0,l:1,v:.85}]}];"
      "const r=mkTrack('return',null,'BH','#888');r.fx=[mkFx('bhole')];S.tracks.push(r);APQ.sends={[r.id]:.6};APA.sends={[r.id]:.6};window.APR=r;changed(false)")
    run = lambda only, label: R(RUN % json.dumps([only, True, label]))
    for k, nm, lab, pre, p in (('APQ', 'Quasar', 'Q1', 'quasar', 48), ('APA', 'Proxima Centauri', 'A1', 'acen', 50)):
        tid = J("String(%s.id)" % k)
        r = run(J("%s.id" % k), lab)
        sc = r.get('scene') or {'nodes': [], 'inputs': {}}
        ok(r['native'] and [n['id'] for n in sc['nodes']] == [tid], nm + ': its stem goes to 421Thalamus with that track only', [n['id'] for n in sc['nodes']])
        n0 = sc['nodes'][0] if sc['nodes'] else {}
        ok((n0.get('inst') or {}).get('preset') == pre and [x['p'] for c in n0.get('clips', []) for x in c['notes']] == [p], nm + ': the stem has the instrument and its note', [(n0.get('inst') or {}).get('preset'), n0.get('clips')])
        ok(sc['inputs'] == {'@master': [{'from': tid}]}, nm + ': straight to the master, the send into the Black Hole return left out', sc['inputs'])
        ok(abs((r['v'] or 0) - .25) < 1e-6, nm + ": the engine's render is the stem", r['v'])
    R("NPB.length=0;window.APDONE=0;freezeTrack(APQ,'post').then(()=>APDONE=1,e=>APDONE=String(e))")
    pg.wait_for_function("window.APDONE!==0", timeout=240000)
    r = run(J("APQ.id"), 'Q1')
    n0 = (r.get('scene') or {'nodes': [{}]})['nodes'][0]
    ok(r['native'] and n0.get('kind') == 'audio' and not n0.get('inst') and len(n0.get('aclips') or []) == 1, 'a frozen Quasar track: its stem plays the frozen recording as an audio clip', [n0.get('kind'), bool(n0.get('inst')), len(n0.get('aclips') or [])])
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
