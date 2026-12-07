#!/usr/bin/env python3
# for: v0.907 (task API-88)
"""Task API-88: deleting a Quasar track and a Proxima Centauri track and taking it back. Each (one value changed) is
   deleted with delTrack: it leaves the track list and the stand-in 421Thalamus scene; Undo brings it back at the same place
   with the same id and every value, and its scene node returns; no console errors.
   python3 tools/ui-tests/taskAPI_88.py [index.html] [out dir]"""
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
    R("window.APQ=qsAdd();window.APA=as4Add();S.tracks.push(mkTrack('inst','acid'));window.APIDS={APQ:APQ.id,APA:APA.id};changed(false)")
    HAS = "(id=>nbScene(true).scene.nodes.some(n=>String(n.id)===String(id)))"
    for nm in ['APQ', 'APA']:
        R("window.APX=S.tracks.find(t=>t.id===APIDS.%s);APX.vol=0.61;changed(false);window.APW=%s(APX);window.API=S.tracks.indexOf(APX);window.APID=APX.id" % (nm, STRIP))
        ok(J("%s(APID)" % HAS), nm + ': in the engine scene before', '')
        R("delTrack(APX)"); pg.wait_for_timeout(300)
        ok(J("!S.tracks.some(t=>t.id===APID)") and not J("%s(APID)" % HAS), nm + ': deleted, gone from the tracks and the scene', J("S.tracks.length"))
        R("undo()"); pg.wait_for_timeout(300)
        ok(J("(()=>{const t=S.tracks[API];return !!t&&t.id===APID&&%s(t)===APW})()" % STRIP), nm + ': Undo brings it back in place with every value', J("S.tracks.map(t=>t.name)"))
        ok(J("%s(APID)" % HAS), nm + ': Undo: its scene node returns', '')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
