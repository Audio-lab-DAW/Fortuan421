#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q4b: Render and the preview key. Render with 421Thalamus off says so and adds nothing; with a stand-in engine it bounces a
   one-track copy of Quasar (instrument only, middle C at beat 0, Spiral time + 4 s tail), cuts the silence below -90 dB and puts the
   sample on a new audio track under Quasar at the play cursor (undo takes it back); the preview key sends note on and off to
   421Thalamus while held; Render and Preview do not touch the knobs; no console errors; screenshot at 2194x1139 at 1.75x.
   (was Q4a: QS1's run 3 and QS2's T3/T4 in Quasar's panel. The Real scale read-out of docs/quasar-dsp.md 11 (one fold:
   nothing moves for 4 to 576 Suns, else whole octaves into 220..440 Hz, 'lowered' when negative, the ring in Hz, the Drone's
   B flat raised 57 octaves plus Octave), the engine's report [7] wins; with the Fate Event the Binary's Spiral time, Start, Curve
   and Tilt stay live, amber, and say what they do for the Event; QS1's four tooltips; every id still reaches the engine message;
   no console errors. Screenshot at 2194x1139 at 1.75x (Event, Real scale).   python3 tools/ui-tests/taskQS3_4b.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.QSC=[];const QSAPI={live(m){QSC.push(['live',m])},cmd(c,o){QSC.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){QSC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(scene,bufs,o){QSC.push(['bounce',scene,o]);const L=new Float32Array(96000),R=new Float32Array(96000);for(let i=0;i<24000;i++){L[i]=Math.sin(i*.05)*.5*(1-i/24000)+.001;R[i]=L[i]}R[30000]=0.00002;return Promise.resolve({ok:true,L,R,rate:48000,frames:96000})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    A = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("UI.qsFold={};runCommand('inst.quasar.add');renderFx()"); pg.wait_for_timeout(300)
    ok(J("!!fxin.querySelector('.qsd [data-qsb=\"render\"]')&&!!fxin.querySelector('.qsd [data-qsb=\"hear\"]')"), 'the panel has Render and the Preview key')
    n0 = J("S.tracks.length")
    R("window.__qr=0;qsRender(S.tracks[1]).then(r=>{window.__qr=r?2:1})"); pg.wait_for_function("()=>window.__qr", timeout=10000); r = J("window.__qr") == 2 or False
    ok(r is False and J("S.tracks.length") == n0, 'Render with 421Thalamus off adds nothing (it says so)')
    R(STUB + "NBE.on=true;NBE.ready=true;pos=8;S.tracks[1].inst.btime=1.5;S.tracks[1].inst.shot=1")
    before = J("JSON.stringify(S.tracks[1].inst)")
    R("window.__qr=0;qsRender(S.tracks[1]).then(r=>{window.__qr=r?2:1})"); pg.wait_for_function("()=>window.__qr", timeout=20000); r = J("window.__qr") == 2
    bo = J("QSC.filter(x=>x[0]==='bounce').map(x=>({n:x[1].nodes.length,p:x[1].nodes[0].inst.preset,fx:(x[1].nodes[0].fx||[]).length,o:x[2]}))")
    ok(r and len(bo) == 1 and bo[0]['n'] == 1 and bo[0]['p'] == 'quasar' and bo[0]['fx'] == 0, 'Render bounces a one-track copy of Quasar (instrument only) in 421Thalamus', bo)
    ok(bo and abs(bo[0]['o']['tail'] - 5.5) < 1e-6 and bo[0]['o']['from'] == 0, 'with Spiral time + 4 s of tail from beat 0', bo and bo[0]['o'])
    nt = J("(()=>{const t=S.tracks[2];const c=t&&t.clips[0];return t?{kind:t.kind,name:t.name,start:c.start,len:BUFS.get(c.buf).buf.length,sr:BUFS.get(c.buf).buf.sampleRate}:null})()")
    ok(nt and nt['kind'] == 'audio' and nt['start'] == 8 and nt['name'].startswith('Quasar'), 'the sample goes on a new audio track under Quasar at the play cursor', nt)
    ok(nt and abs(nt['len'] / nt['sr'] - .5) < .002, 'the silence below -90 dB at the end is cut (0.5 s of 2 s kept)', nt and nt['len'])
    ok(J("JSON.stringify(S.tracks[1].inst)") == before and J("S.tracks.length") == n0 + 1, 'Quasar itself is unchanged; one track added')
    R("undo()"); pg.wait_for_timeout(100)
    ok(J("S.tracks.length") == n0, 'undo takes the render back')
    R("selT=S.tracks[1].id;renderFx();QSC.length=0")
    bx = J("(()=>{const h=fxin.querySelector('.qsd [data-qsb=\"hear\"]');const w=()=>fxin.dispatchEvent(new WheelEvent('wheel',{bubbles:true}));w();const iv=setInterval(w,100);setTimeout(()=>clearInterval(iv),1500);h.scrollIntoView({inline:'center',block:'center'});const r=h.getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()")
    pg.wait_for_timeout(1600); bx = J("(()=>{const r=fxin.querySelector('.qsd [data-qsb=\"hear\"]').getBoundingClientRect();return[r.x+r.width/2,r.y+r.height/2]})()")  # API: after the scroll has landed (slow runner)
    pg.mouse.move(bx[0], bx[1]); pg.mouse.down(); pg.wait_for_timeout(700)  # slow runner
    on = J("QSC.filter(x=>x[0]==='live').map(x=>x[1])")
    pg.mouse.up(); pg.wait_for_timeout(700)
    al = J("QSC.filter(x=>x[0]==='live').map(x=>x[1])")
    ok(len(on) == 1 and on[0]['t'] == 'on' and on[0]['p'] == 60 and on[0]['n'] == J("String(S.tracks[1].id)"), 'the preview key plays middle C on 421Thalamus while held', on)
    ok(len(al) == 2 and al[1]['t'] == 'off', 'and lets go when released', al)
    ok(J("JSON.stringify(S.tracks[1].inst)") == before, 'Preview does not change any knob')
    c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
    p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
    p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    p2.evaluate("c=>AudioLab.run(c)", "(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
    p2.evaluate("c=>AudioLab.run(c)", "UI.qsFold={};runCommand('inst.quasar.add');renderFx()")
    p2.wait_for_timeout(600)
    bx = p2.evaluate("()=>{const r=document.querySelector('#fxin .qsd').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
    path = os.path.join(OUT, 'qs3_q4b_light.png'); p2.screenshot(path=path, clip={'x': max(0, bx[0] - 4), 'y': max(0, bx[1] - 4), 'width': min(2190, bx[2] + 8), 'height': bx[3] + 8})
    p2.evaluate("()=>document.querySelector('#fxin .qsd .qsglob').scrollIntoView({inline:'end',block:'nearest'})"); p2.wait_for_timeout(300)
    gx = p2.evaluate("()=>{const r=document.querySelector('#fxin .qsd .qsglob').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
    p3 = os.path.join(OUT, 'qs3_q4b_light_global.png'); p2.screenshot(path=p3, clip={'x': max(0, gx[0] - 300), 'y': max(0, gx[1] - 30), 'width': gx[2] + 310, 'height': gx[3] + 40})
    c2.close()
    ok(os.path.exists(path), 'screenshot at 2194x1139 at 1.75x (Light)', path)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
