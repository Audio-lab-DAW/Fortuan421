#!/usr/bin/env python3
# for: v0.907 (task API-83)
"""Task API-83: a Black Hole inside a rack chain. With a stand-in 421Thalamus: a rack on a track with two chains, a Black Hole
   (Mass changed) in chain 1 and a Saturate in chain 2: the engine scene splits the rack into chain nodes and the Black Hole
   reaches chain 1's node with its Mass; a chain switched off (muted) leaves its node out; the rack with its Black Hole survives
   a .421 save and reopen; a Black Hole after the rack sits on the rack's sum node; an Echo Tape in chain 2 reaches the engine; no console errors.  python3 tools/ui-tests/taskAPI_83.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
SC = """(()=>{const N=nbScene(true).scene.nodes;return N.filter(n=>String(n.id).startsWith(String(APT.id)+'~rk')).map(n=>[n.id,(n.fx||[]).map(x=>[x.type,x.p&&x.p.mass])])})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'A', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("""window.APT=S.tracks[0];const H=FT_HOOKS.racks;window.APK=mkFx(H.type);APT.fx.push(APK);H.addChain(APK,'One');H.addChain(APK,'Two');
      const C=H.chains(APK);FTR33.sel.set(APK.id,C[0].id);window.APB=H.addDevice(APT,APK,'bhole');FTR33.sel.set(APK.id,C[1].id);window.APS=H.addDevice(APT,APK,'sat');
      if(APB)APB.p.mass=(+APB.p.mass||0)+1;changed(false)""")
    ch = J("FT_HOOKS.racks.chains(APK).map(c=>c.fx.map(f=>f.type))")
    ok(ch == [['bhole'], ['sat']], 'the rack holds a Black Hole in chain 1 and a Saturate in chain 2', ch)
    sc = J(SC)
    bh = [n for n in sc if any(x[0] == 'bhole' for x in n[1])]
    ok(len(bh) == 1 and bh[0][0].endswith('c0') and [x[1] for x in bh[0][1] if x[0] == 'bhole'][0] == J("APB.p.mass"),
       'the engine scene has the Black Hole on chain 1 with its Mass', sc)
    ok(any(any(x[0] == 'sat' for x in n[1]) and n[0].endswith('c1') for n in sc), 'chain 2 carries the Saturate', sc)
    R("FT_HOOKS.racks.chains(APK)[0].m=true;changed(false)")
    sc2 = J(SC)
    ok(not any(any(x[0] == 'bhole' for x in n[1]) for n in sc2), 'chain 1 muted: the Black Hole leaves the scene', sc2)
    R("FT_HOOKS.racks.chains(APK)[0].m=false;changed(false)")
    WANT = J("APB.p")
    R("""(async()=>{const p={id:'api83',name:'api83',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'api83.421'));PJ.list.push({id:'api83b',name:'api83b',S:K.project,view:K.view});switchProject('api83b');window.APDONE=PJ.cur})().catch(e=>{window.APDONE='err '+e})""")
    pg.wait_for_function("!!window.APDONE", timeout=60000)
    ok(J("window.APDONE") == 'api83b', 'the song packed, unpacked and switched to', J("window.APDONE"))
    pg.wait_for_timeout(800)
    R("NBE.on=true;NBE.ready=true;window.APT=S.tracks[0]")
    got = J("(()=>{const k=APT.fx.find(f=>f.type===FT_HOOKS.racks.type);const d=k&&FT_HOOKS.racks.chains(k)[0].fx.find(f=>f.type==='bhole');return d&&d.p})()")
    ok(json.dumps(got, sort_keys=True) == json.dumps(WANT, sort_keys=True), 'reopened: the rack keeps the Black Hole with every value', (got or {}).get('mass'))
    sc3 = J(SC)
    ok(any(any(x[0] == 'bhole' for x in n[1]) for n in sc3), 'reopened: the Black Hole reaches the engine scene again', sc3)
    R("window.APK2=APT.fx.find(f=>f.type===FT_HOOKS.racks.type);APT.fx.push(mkFx('bhole'));window.APB2=APT.fx[APT.fx.length-1];APB2.p.mass=(+APB2.p.mass||0)+2;changed(false)")
    sc4 = J(SC)
    fin = [n for n in sc4 if not n[0].split('~rk0')[1]]
    ok(fin and [x for x in fin[0][1] if x[0] == 'bhole'] == [['bhole', J("APB2.p.mass")]], 'a Black Hole after the rack sits on the rack sum node with its Mass', sc4)
    R("FTR33.sel.set(APK2.id,FT_HOOKS.racks.chains(APK2)[1].id);window.APE=FT_HOOKS.racks.addDevice(APT,APK2,'etape');changed(false)")
    sc5 = J(SC)
    ok(J("!!window.APE") and any(n[0].endswith('c1') and [x[0] for x in n[1]] == ['sat', 'etape'] for n in sc5), 'an Echo Tape added to chain 2 reaches the engine after the Saturate', sc5)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
