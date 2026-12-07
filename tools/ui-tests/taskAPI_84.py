#!/usr/bin/env python3
# for: v0.907 (task API-84)
"""Task API-84: duplicating tracks that hold the new devices. A track with a Black Hole (Mass changed), a Quasar track and a
   Proxima Centauri track (one value changed each) are duplicated with dupTrack: each copy keeps every value (not the
   per-track picture lfArt, by design, nor an unset Quality that reads 'clean'), gets fresh
   track and device ids, and (with a stand-in 421Thalamus) reaches the engine scene as its own node with the same device;
   Undo removes the copies again; no console errors.  python3 tools/ui-tests/taskAPI_84.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
STRIP = """(t=>{const c=JSON.parse(JSON.stringify(t));delete c.id;delete c.name;delete c.lfArt;if(c.inst&&(c.inst.quality==null||c.inst.quality==='clean'))delete c.inst.quality;(c.fx||[]).forEach(f=>delete f.id);(c.clips||[]).forEach(k=>delete k.id);return JSON.stringify(c)})"""
NODES = "(()=>{const N=nbScene(true).scene.nodes;return N.map(n=>[String(n.id),(n.fx||[]).map(x=>x.type),n.inst&&(n.inst.type||n.inst.kind)||n.type||null])})()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("""selT=S.tracks[0].id;window.APF=bhAdd();APF.p.mass=(+APF.p.mass||0)+1;window.APQ=qsAdd();window.APA=as4Add();
      for(const t of [APQ,APA]){const o=t.syn||t.p||t.inst||{};const k=Object.keys(o).find(k=>typeof o[k]==='number');if(k)o[k]=o[k]+0.125;t.__k=k}changed(false)""")
    keys = J("[APQ.__k,APA.__k]")
    ok(all(keys), 'Quasar and Proxima Centauri each have a number value to change', keys)
    R("delete APQ.__k;delete APA.__k")
    n0 = J("S.tracks.length")
    u0 = J("UNDO.length")
    for nm in ['S.tracks[0]', 'APQ', 'APA']:
        R("window.APX=%s;window.APW=%s(APX);dupTrack(APX);window.APC=S.tracks[S.tracks.indexOf(APX)+1]" % (nm, STRIP))
        same = J("%s(APC)===APW" % STRIP)
        diff = J("(()=>{const a=JSON.parse(%s(APC)),w=JSON.parse(APW);return Object.keys({...a,...w}).filter(k=>JSON.stringify(a[k])!==JSON.stringify(w[k])).map(k=>[k,(a[k]&&typeof a[k]==='object')?Object.keys({...a[k],...w[k]}).filter(j=>JSON.stringify(a[k][j])!==JSON.stringify(w[k][j])).map(j=>[j,String(JSON.stringify(w[k][j])).slice(0,60),String(JSON.stringify(a[k][j])).slice(0,60)]):0])})()" % STRIP)
        ok(same, nm + ': the copy keeps every value', diff)
        ok(J("APC.id!==APX.id&&APC.fx.every((f,i)=>f.id!==APX.fx[i].id)"), nm + ': the copy has fresh track and device ids', J("[APC.id,APX.id]"))
        nodes = J(NODES)
        mine = [n for n in nodes if n[0] == J("String(APC.id)") or n[0].startswith(J("String(APC.id)") + '~')]
        ok(mine, nm + ': the copy reaches the engine scene as its own node', nodes[:6])
        if nm == 'S.tracks[0]':
            ok(J("APC.fx.find(f=>f.type==='bhole').p.mass===APF.p.mass"), 'the copied Black Hole keeps its Mass', J("APC.fx.map(f=>f.type)"))
            ok(any('bhole' in n[1] for n in mine), "the copy's Black Hole reaches the engine", mine)
    ok(J("S.tracks.length") == n0 + 3, 'three copies added', J("S.tracks.length"))
    for _ in range(3):
        R("undo()")
    pg.wait_for_timeout(300)
    ok(J("S.tracks.length") == n0 and J("UNDO.length") == u0, 'three Undos remove the copies again', J("[S.tracks.length,UNDO.length]"))
    ok(J("S.tracks.some(t=>(t.fx||[]).some(f=>f.type==='bhole'&&f.p.mass===APF.p.mass))"), 'after Undo the original Black Hole is still there', '')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
