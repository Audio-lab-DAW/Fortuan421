#!/usr/bin/env python3
# for: v0.907 (task API-90)
"""Task API-90: a Quasar track and a Proxima Centauri track grouped with groupTracks: the group lands in place, both tracks
   feed the group in the stand-in 421Thalamus scene (not the master), the group feeds the master; save and reopen (.421 JSON)
   keeps the grouping and every value; Undo, then ungroup, send both back to the master; no console errors.
   python3 tools/ui-tests/taskAPI_90.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """const APIE={live(){},cmd(){return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},on(){return()=>{}},
  project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;"""
FEEDS = "((from,to)=>((nbScene(true).scene.inputs||{})[to]||[]).some(c=>c.from===String(from)&&!c.send))"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB)
    R("window.APQ=qsAdd();window.APA=as4Add();APQ.vol=0.57;APA.pan=-0.3;changed(false)")
    ok(J("%s(APQ.id,'@master')&&%s(APA.id,'@master')" % (FEEDS, FEEDS)), 'before: both feed the master', J("nbScene(true).scene.inputs"))
    R("groupTracks([APQ,APA])"); pg.wait_for_timeout(300)
    R("window.APG=S.tracks.find(t=>t.kind==='group'&&t.id===APQ.grp)")
    ok(J("!!APG&&APA.grp===APG.id&&S.tracks.indexOf(APG)+1===S.tracks.indexOf(APQ)&&S.tracks.indexOf(APQ)+1===S.tracks.indexOf(APA)"),
       'grouped: the group comes right before its two tracks', J("S.tracks.map(t=>t.kind+':'+t.name)"))
    ok(J("%s(APQ.id,String(APG.id))&&%s(APA.id,String(APG.id))" % (FEEDS, FEEDS)), 'grouped: both feed the group in the scene', J("nbScene(true).scene.inputs"))
    ok(J("!%s(APQ.id,'@master')&&!%s(APA.id,'@master')&&%s(APG.id,'@master')" % (FEEDS, FEEDS, FEEDS)), 'grouped: neither goes to the master directly; the group does', '')
    ok(J("(()=>{const N=nbScene(true).scene.nodes,q=N.find(n=>n.id===String(APQ.id)),a=N.find(n=>n.id===String(APA.id));return !!(q&&a&&q.inst&&a.inst&&Math.abs(q.vol-0.57)<1e-9&&Math.abs(a.pan+0.3)<1e-9)})()"),
       'grouped: their nodes keep the instrument, volume and pan', '')
    VOL = "(id=>nbScene(true).scene.nodes.find(n=>n.id===String(id)).vol)"
    R("APG.mute=true;changed(false)")
    ok(J("%s(APQ.id)===0&&%s(APA.id)===0" % (VOL, VOL)), 'group muted: both instruments silent in the scene', '')
    R("APG.mute=false;APG.solo=true;changed(false)")
    ok(J("%s(APQ.id)>0&&%s(APA.id)>0&&%s(S.tracks[0].id)===0" % (VOL, VOL, VOL)), 'group soloed: both audible, the Pad outside silent', '')
    R("APG.solo=false;changed(false)")
    # save and reopen through the project JSON
    R("window.APS=JSON.stringify(S);window.APQI=APQ.id;window.APAI=APA.id;window.APGI=APG.id")
    R("(()=>{const o=JSON.parse(APS);S.tracks=o.tracks;changed(false)})()"); pg.wait_for_timeout(300)
    ok(J("(()=>{const q=S.tracks.find(t=>t.id===APQI),a=S.tracks.find(t=>t.id===APAI);return !!(q&&a&&q.grp===APGI&&a.grp===APGI&&q.inst&&a.inst&&q.inst.type===JSON.parse(APS).tracks.find(t=>t.id===APQI).inst.type)})()"),
       'reopened: grouping and instruments kept', '')
    ok(J("%s(APQI,String(APGI))&&%s(APAI,String(APGI))" % (FEEDS, FEEDS)), 'reopened: both still feed the group', '')
    R("undo()"); pg.wait_for_timeout(300)
    ok(J("!S.tracks.some(t=>t.kind==='group')&&%s(APQI,'@master')&&%s(APAI,'@master')" % (FEEDS, FEEDS)), 'Undo of the grouping: no group, both back on the master', J("S.tracks.map(t=>t.kind+':'+t.name)"))
    R("(()=>{const q=S.tracks.find(t=>t.id===APQI),a=S.tracks.find(t=>t.id===APAI);groupTracks([q,a]);ungroup(S.tracks.find(t=>t.kind==='group'))})()"); pg.wait_for_timeout(300)
    ok(J("!S.tracks.some(t=>t.kind==='group')&&%s(APQI,'@master')&&%s(APAI,'@master')&&S.tracks.filter(t=>t.id===APQI||t.id===APAI).every(t=>!t.grp)" % (FEEDS, FEEDS)),
       'ungroup: the tracks stay and go to the master again', '')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
