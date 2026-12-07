#!/usr/bin/env python3
# for: v0.904 (task API-37; API 7 Dec: no index.html commit names API-37, so the gate skipped this test)
"""Task API 37: Proxima Centauri's Render, the checks Quasar's Render has (taskQS3_4b) and taskAS4_4 leaves out. With a stand-in
   421Thalamus: Render from the plain panel puts the one-shot on a new audio track right under Proxima, at the play cursor, named after
   the preset; it does not touch Proxima's values; one Undo takes the new track back and leaves Proxima as it was; while a render is
   running a second Render adds nothing; a stand-in render that comes back silent adds nothing; no console errors.
   python3 tools/ui-tests/taskAPI_37.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.APX={n:0,silent:false,slow:0};const APIE={live(){},cmd(c,o){return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},
  bounce(scene,bufs,o){APX.n++;const sr=48000,L=new Float32Array(sr),Rr=new Float32Array(sr);if(!APX.silent)for(let i=0;i<sr/2;i++)L[i]=Rr[i]=Math.sin(i/9)*.5*(1-i/(sr/2));
    const r={ok:true,L,R:Rr,rate:sr};return APX.slow?new Promise(f=>setTimeout(()=>f(r),APX.slow)):Promise.resolve(r)}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=APIE;NBE.on=true;NBE.ready=true;if(typeof NBEP==='object')NBEP.a=null;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}, {'name': 'Below', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R(STUB + "runCommand('inst.acen.add');UI.as4View='plain';renderFx()"); pg.wait_for_timeout(400)
    pi = J("S.tracks.findIndex(t=>t.inst&&t.inst.preset==='acen')")
    ok(pi >= 0, 'a Proxima Centauri track is added', pi)
    R("instApply(S.tracks[%d].inst,as4Key('Hollow Laser')||Object.keys(AS4.PRE)[1]);pos=6;renderFx()" % pi); pg.wait_for_timeout(300)
    before = J("JSON.stringify(S.tracks[%d].inst)" % pi); n0 = J("S.tracks.length"); ids0 = J("S.tracks.map(t=>t.id)")
    R("fxin.querySelector('.as4d [data-as4b=\"render\"]').click()")
    pg.wait_for_function("n=>AudioLab.run(\"S.tracks.length\")>n", arg=n0, timeout=15000); pg.wait_for_timeout(200)
    nt = J("(()=>{const t=S.tracks[%d];const c=t&&t.clips[0];return t?{kind:t.kind,name:t.name,clips:t.clips.length,start:c&&c.start,dur:c&&c.dur}:null})()" % (pi + 1))
    pn = J("(AS4.PRE[S.tracks[%d].inst.ipk]||{}).n||''" % pi)
    ok(J("S.tracks.length") == n0 + 1 and nt and nt['kind'] == 'audio' and nt['clips'] == 1, 'Render adds one audio track with one clip', nt)
    ok(nt and nt['start'] == 6 and 0.4 < (nt['dur'] or 0) < 0.6, 'the clip sits at the play cursor (bar beat 6) and the silence is cut', nt)
    ok(nt and pn and pn in nt['name'], 'the new track is named after the preset', (nt, pn))
    ok(J("JSON.stringify(S.tracks[%d].inst)" % pi) == before, 'Render does not touch Proxima\'s values')
    R("undo()"); pg.wait_for_timeout(300)
    ok(J("S.tracks.length") == n0 and J("S.tracks.map(t=>t.id)") == ids0, 'one Undo takes the rendered track back', J("S.tracks.map(t=>t.name)"))
    pi2 = J("S.tracks.findIndex(t=>t.inst&&t.inst.preset==='acen')")
    ok(pi2 == pi and J("JSON.stringify(S.tracks[%d].inst)" % pi2) == before, 'after Undo Proxima is as it was')
    # a second Render while one is running adds nothing
    R("APX.slow=700;APX.n=0;window.__r1=0;window.__r2=0;AS4_HOOKS.render(S.tracks[%d]).then(r=>__r1=r?2:1);AS4_HOOKS.render(S.tracks[%d]).then(r=>__r2=r?2:1)" % (pi, pi))
    pg.wait_for_function("()=>window.__r1&&window.__r2", timeout=15000)
    ok(J("[__r1,__r2,APX.n]") == [2, 1, 1] and J("S.tracks.length") == n0 + 1, 'a second Render while one runs adds nothing (one bounce)', J("[__r1,__r2,APX.n,S.tracks.length]"))
    R("undo()"); pg.wait_for_timeout(200)
    # a silent render adds nothing
    R("APX.slow=0;APX.silent=true;window.__r3=0;AS4_HOOKS.render(S.tracks[%d]).then(r=>__r3=r?2:1)" % pi)
    pg.wait_for_function("()=>window.__r3", timeout=15000)
    ok(J("__r3") == 1 and J("S.tracks.length") == n0, 'a render that comes back silent adds nothing', J("[__r3,S.tracks.length]"))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l and 'render' not in l.lower()]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d failed' % len(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
