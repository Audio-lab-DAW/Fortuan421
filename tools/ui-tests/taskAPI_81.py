#!/usr/bin/env python3
# for: v0.907 (task API-81)
"""Task API-81: automation of the three new devices survives saving and reopening. One lane each on a Black Hole knob
   (f:<track>:<fx>:mass), a Quasar knob (c:<track>:qs:rspin) and a Proxima Centauri knob (c:<track>:acen:half); the song is
   packed as .421 (pfPack), unpacked (unpackProject) and switched to: every lane is back with the same points on the track
   that holds the device, and with a stand-in 421Thalamus each lane reaches the engine's automation list (nbAutoList) with
   the right key; no console errors.  python3 tools/ui-tests/taskAPI_81.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("selT=S.tracks[0].id;window.APF=bhAdd();window.APQ=qsAdd();window.APA=as4Add()")
    R("""S.pauto=S.pauto||{};const T0=S.tracks[0].id;
      S.pauto['f:'+T0+':'+APF.id+':mass']=[{b:0,v:.1},{b:2,v:.7,c:.3},{b:4,v:.4}];
      S.pauto['c:'+APQ.id+':qs:rspin']=[{b:0,v:.2},{b:4,v:.9}];
      S.pauto['c:'+APA.id+':acen:half']=[{b:0,v:.25},{b:3,v:.8}];
      PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e);changed(true)""")
    WANT = J("Object.fromEntries(Object.entries(S.pauto).filter(([k,v])=>v&&v.length))")
    ok(len(WANT) >= 3, 'three lanes written before saving', list(WANT))
    L0 = J("nbAutoList().filter(o=>o.k==='fx'||o.k==='inst').map(o=>o.k+':'+(o.key||''))")
    ok(sorted(L0) == ['fx:mass', 'inst:half', 'inst:rspin'], 'before saving: the three lanes are in the engine list', L0)
    names = J("{bh:S.tracks[0].name,q:APQ.name,a:APA.name}")
    R("""window.APK=(async()=>{const p={id:'api81',name:'api81',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'api81.421'));PJ.list.push({id:'api81b',name:'api81b',S:K.project,view:K.view});switchProject('api81b');window.APDONE=PJ.cur})().catch(e=>{window.APDONE='err '+e})""")
    pg.wait_for_function("!!window.APDONE", timeout=60000)
    ok(J("window.APDONE") == 'api81b', 'the song packed, unpacked and switched to', J("window.APDONE"))
    pg.wait_for_timeout(800)
    R('NBE.on=true;NBE.ready=true')
    got = J("""(()=>{const pa=S.pauto||{},o={};for(const k in pa)if(pa[k]&&pa[k].length)o[k]=pa[k];return o})()""")
    ok(json.dumps(got, sort_keys=True) == json.dumps(WANT, sort_keys=True), 'reopened: every lane is back with the same points', (sorted(got), sorted(WANT)))
    own = J("""(()=>{const r={},pa=S.pauto||{};for(const k in pa){const sp=k.split(':'),t=S.tracks.find(x=>String(x.id)===sp[1]);if(!t)continue;
      if(sp[0]==='f')r.bh=(t.fx||[]).some(f=>String(f.id)===sp[2]&&f.type==='bhole');
      else if(sp[2]==='qs')r.q=!!(t.inst&&t.inst.preset==='quasar');else if(sp[2]==='acen')r.a=!!(t.inst&&t.inst.preset==='acen')}return r})()""")
    ok(own == {'bh': True, 'q': True, 'a': True}, 'reopened: each lane points at the track and device that hold it', own)
    R("PAREG.clear();for(const e of paEnum())PAREG.set(e.id,e)")
    L1 = J("nbAutoList().filter(o=>o.k==='fx'||o.k==='inst').map(o=>o.k+':'+(o.key||''))")
    ok(sorted(L1) == ['fx:mass', 'inst:half', 'inst:rspin'], 'reopened: the three lanes reach the engine list again', L1)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
