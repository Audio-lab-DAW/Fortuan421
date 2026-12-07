#!/usr/bin/env python3
# for: v0.907 (task API-82)
"""Task API-82: Black Hole on a bus. With a stand-in 421Thalamus: a return track made with the Black Hole (retNew('bhole'))
   and a group track holding a Black Hole each reach the engine scene with the device and its values; an automation lane on
   each one's Mass reaches 421Thalamus's automation list (nbAutoList, k 'fx', the right node and device index); a Black Hole
   switched off is left out of both and the next device's lane keeps the right index; the return and group with their lanes
   survive a .421 save and reopen; no console errors.  python3 tools/ui-tests/taskAPI_82.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
REG = "PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e)"
LST = "nbAutoList().filter(o=>o.k==='fx').map(o=>[o.n,o.i,o.key]).sort()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'A', 'preset': 'acid', 'clips': []}, {'name': 'B', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("retNew('bhole',S.tracks[0]);window.APR=S.tracks.find(t=>t.kind==='return'&&(t.fx||[]).some(f=>f.type==='bhole'))")
    ok(J("!!window.APR"), 'retNew makes a return track with a Black Hole')
    R("groupTracks([S.tracks[1]]);window.APG=S.tracks.find(t=>t.kind==='group');selT=APG&&APG.id;window.APF=APG?bhAdd():null")
    ok(J("!!(window.APG&&APF&&APG.fx.includes(APF))"), 'a group track holds a Black Hole')
    R("APF.p.mass=APF.p.mass+1;changed(false)")
    sc = J("(()=>{const N=nbScene(true).scene.nodes,f=t=>N.find(n=>n.id===String(t.id));const r=f(APR),g=f(APG);return [r&&(r.fx||[]).map(x=>x.type),g&&(g.fx||[]).map(x=>x.type),g&&(g.fx||[]).find(x=>x.type==='bhole').p.mass]})()")
    ok(sc[0] and 'bhole' in sc[0] and sc[1] and 'bhole' in sc[1] and sc[2] == J("APF.p.mass"), 'both reach the engine scene with the device and its values', sc)
    R("const rf=APR.fx.find(f=>f.type==='bhole');S.pauto=S.pauto||{};S.pauto['f:'+APR.id+':'+rf.id+':mass']=[{b:0,v:.2},{b:4,v:.8}];S.pauto['f:'+APG.id+':'+APF.id+':mass']=[{b:0,v:.6},{b:2,v:.1}];" + REG)
    want = J("[[String(APG.id),APG.fx.filter(f=>f.on!==false&&f.type).indexOf(APF),'mass'],[String(APR.id),APR.fx.filter(f=>f.on!==false&&f.type).findIndex(f=>f.type==='bhole'),'mass']].sort()")
    got = J(LST)
    ok(got == want, 'each Mass lane reaches the engine list on its bus with the right device index', (got, want))
    # a second device after the Black Hole on the group, then the Black Hole switched off
    R("APG.fx.push(mkFx('bhole'));window.APF2=APG.fx[APG.fx.length-1];S.pauto['f:'+APG.id+':'+APF2.id+':mass']=[{b:0,v:.3},{b:4,v:.4}];APF.on=false;changed(false);" + REG)
    got2 = J("nbAutoList().filter(o=>o.k==='fx'&&o.n===String(APG.id)).map(o=>o.i)")
    gsc = J("nbScene(true).scene.nodes.find(n=>n.id===String(APG.id)).fx.map(x=>x.id)")
    ok(got2 == [0] and gsc == [J("APF2.id")], 'switched off: the Black Hole leaves the scene and its lane; the next one moves to index 0', (got2, gsc))
    R("APF.on=true;changed(false);" + REG)
    WANT = J("Object.fromEntries(Object.entries(S.pauto).filter(([k,v])=>v&&v.length))")
    R("""(async()=>{const p={id:'api82',name:'api82',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'api82.421'));PJ.list.push({id:'api82b',name:'api82b',S:K.project,view:K.view});switchProject('api82b');window.APDONE=PJ.cur})().catch(e=>{window.APDONE='err '+e})""")
    pg.wait_for_function("!!window.APDONE", timeout=60000)
    ok(J("window.APDONE") == 'api82b', 'the song packed, unpacked and switched to', J("window.APDONE"))
    pg.wait_for_timeout(800)
    R('NBE.on=true;NBE.ready=true;' + REG)
    got3 = J("Object.fromEntries(Object.entries(S.pauto||{}).filter(([k,v])=>v&&v.length))")
    ok(json.dumps(got3, sort_keys=True) == json.dumps(WANT, sort_keys=True), 'reopened: the bus lanes are back with the same points', sorted(got3))
    n3 = J("nbAutoList().filter(o=>o.k==='fx').length")
    kinds = J("S.tracks.filter(t=>(t.fx||[]).some(f=>f.type==='bhole')).map(t=>t.kind).sort()")
    ok(n3 == 3 and kinds == ['group', 'return'], 'reopened: the return and the group keep their Black Holes and all 3 lanes reach the engine', (n3, kinds))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
