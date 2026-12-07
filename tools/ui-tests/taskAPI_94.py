#!/usr/bin/env python3
# for: v0.907 (task API-94)
"""Task API-94: the Black Hole's sidechain key (Sidechain trigger, bhPickSrc) and its Hawking output (bhHtoNew, bhHtoList).
   With a stand-in 421Thalamus: the key menu lists the other tracks but not the track's own group (a loop); picking Kick sets
   trig Sidechain and src, and the scene's Black Hole carries src = a node of the scene; None clears it; Undo brings it back.
   New Hawking return: a return named Hawking, hto and hout set, the scene has its node; the Hawking list offers Kick and the
   group (which does not play into the track) but not the track itself; a .421-style JSON reopen keeps src and hto; no console errors.
   python3 tools/ui-tests/taskAPI_94.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
BHP = "(()=>{const N=nbScene(true).scene,n=N.nodes.find(n=>n.id===String(APT.id)),f=n&&(n.fx||[]).find(x=>x.type==='bhole');return f?{src:f.p.src,trig:f.p.trig,hto:f.p.hto,hout:f.p.hout,ids:N.nodes.map(n=>n.id)}:null})()"
def menu(pg):
    pg.wait_for_timeout(200)
    return pg.evaluate("()=>[...ctxm.querySelectorAll('button')].map(b=>b.textContent.trim())")
def pick(pg, label):
    pg.evaluate("l=>{const b=[...ctxm.querySelectorAll('button')].find(b=>b.textContent.trim().startsWith(l)&&!b.disabled);if(!b)throw new Error('no '+l);b.click()}", label)
    pg.wait_for_timeout(300)
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}, {'name': 'Kick', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("window.APT=S.tracks[0];window.APK=S.tracks[1];groupTracks([APT]);window.APG=S.tracks.find(t=>t.kind==='group');selT=APT.id;window.APF=bhAdd();changed(false)")
    R("window.APF=()=>S.tracks.find(t=>t.id===APT.id).fx.find(f=>f.type==='bhole');window.APT=S.tracks.find(t=>t.id===APT.id);bhPickSrc(APF(),40,40)")
    m = menu(pg)
    ok(any(x.startswith('Kick') for x in m) and not any(x.startswith(J("APG.name")) for x in m) and not any(x.startswith('Pad') for x in m),
       'the key menu lists Kick, not the track itself nor its own group', m)
    pick(pg, 'Kick')
    s = J(BHP)
    ok(s and s['src'] == J("String(APK.id)") and s['trig'] == 'Sidechain' and s['src'] in s['ids'], 'picking Kick: trig Sidechain, src = a node of the scene', s)
    R("bhPickSrc(APF(),40,40)"); pick(pg, 'None')
    s = J(BHP)
    ok(s and s.get('src') is None, 'None clears the key', s)
    R("undo()"); pg.wait_for_timeout(300); R("window.APT=S.tracks.find(t=>t.id===APT.id)")
    s = J(BHP)
    ok(s and s['src'] == J("String(APK.id)"), 'Undo brings the key back', s)
    hl = J("bhHtoList(APF()).map(t=>t.name)")
    ok('Kick' in hl and J("APG.name") in hl and 'Pad' not in hl, 'the Hawking list: Kick and the group (no loop), not the track itself', hl)
    R("window.APH=bhHtoNew(APF())"); pg.wait_for_timeout(300); R("window.APT=S.tracks.find(t=>t.id===APT.id)")
    s = J(BHP)
    ok(J("!!APH&&APH.kind==='return'&&APH.name==='Hawking'") and s and s['hto'] == J("String(APH.id)") and s['hout'] in (True, 1) and s['hto'] in s['ids'],
       'New Hawking return: a return named Hawking, hto and hout set, its node in the scene', s)
    R("undo()"); pg.wait_for_timeout(300); R("window.APT=S.tracks.find(t=>t.id===APT.id)")
    s = J(BHP)
    ok(not J("S.tracks.some(t=>t.id===APH.id)") and s and s.get('hto') is None and not J("Object.values(nbScene(true).scene.inputs).some(L=>L.some(c=>c.dev))"),
       'Undo of New Hawking return: the return and the connection are gone', s)
    R("redo()"); pg.wait_for_timeout(300); R("window.APT=S.tracks.find(t=>t.id===APT.id)")
    s = J(BHP)
    ok(J("S.tracks.some(t=>t.id===APH.id)") and s and s['hto'] == J("String(APH.id)") and J("Object.values(nbScene(true).scene.inputs).some(L=>L.some(c=>c.dev))"),
       'Redo: the Hawking return and its connection are back', s)
    R("(()=>{const o=JSON.parse(JSON.stringify(S));S.tracks=o.tracks;changed(false)})()"); pg.wait_for_timeout(300); R("window.APT=S.tracks.find(t=>t.id===APT.id)")
    s = J(BHP)
    ok(s and s['src'] == J("String(APK.id)") and s['hto'] == J("String(APH.id)"), 'reopened: key and Hawking output kept', s)
    R("delTrack(S.tracks.find(t=>t.id===APK.id))"); pg.wait_for_timeout(300); R("window.APT=S.tracks.find(t=>t.id===APT.id)")
    s = J(BHP)
    print('after deleting Kick (src left in the scene, NB needs; tools/native-lab/api_key_gone_check.py):', s and s.get('src'))
    R("delTrack(S.tracks.find(t=>t.id===APH.id))"); pg.wait_for_timeout(300)
    ok(J("!Object.values(nbScene(true).scene.inputs).some(L=>L.some(c=>c.dev))"), 'Hawking return deleted: no connection to it is left in the scene', J("nbScene(true).scene.inputs"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
