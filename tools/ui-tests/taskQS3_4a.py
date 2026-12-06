#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q4a: QS1's run 3 and QS2's T3/T4 in Quasar's panel. The Real scale read-out of docs/quasar-dsp.md 11 (one fold:
   nothing moves for 4 to 576 Suns, else whole octaves into 220..440 Hz, 'lowered' when negative, the ring in Hz, the Drone's
   B flat raised 57 octaves plus Octave), the engine's report [7] wins; with the Fate Event the Binary's Spiral time, Start, Curve
   and Tilt stay live, amber, and say what they do for the Event; QS1's four tooltips; every id still reaches the engine message;
   no console errors. Screenshot at 2194x1139 at 1.75x (Event, Real scale).   python3 tools/ui-tests/taskQS3_4a.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.QSC=[];const QSAPI={live(){},cmd(c,o){QSC.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){QSC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("UI.qsFold={};runCommand('inst.quasar.add');renderFx()"); pg.wait_for_timeout(300)
    rt = lambda m, sp=.67, fate='Merge', k='undefined': J("qsRealTxt({msun:%s,rspin:%s,fate:'%s',doct:0},%s)" % (m, sp, fate, k))
    ok(rt(67.6) == 'real pitch, ring: 250 Hz', 'the 2015 merger: real pitch, ring 250 Hz', rt(67.6))
    ok(rt(4.3e6, .7).startswith('raised 16 octaves, ring: 26'), 'the Milky Way centre: raised 16 octaves, about 263 Hz', rt(4.3e6, .7))
    ok(rt(1, .7).startswith('lowered 6 octaves, ring: 27'), 'one Sun: lowered 6 octaves, about 270 Hz', rt(1, .7))
    ok(rt(10, .7) == 'real pitch, ring: 1.73 kHz', 'ten Suns: real pitch, 1.73 kHz', rt(10, .7))
    ok(rt(65, .7, 'Drone') == 'B flat = raised 57 octaves', 'the Drone: B flat raised 57 octaves', rt(65, .7, 'Drone'))
    ok(rt(4.3e6, .67, 'Merge', 15).startswith('raised 15 octaves'), "the engine's report [7] wins over the page's own count")
    R("const I=S.tracks[1].inst;I.real=1;I.msun=1;renderFx()")
    ok('lowered 6 octaves' in J("fxin.querySelector('.qsd .qsro').textContent"), 'the panel read-out says lowered for a light hole')
    R("S.tracks[1].inst.fate='Event';S.tracks[1].inst.event='Jet';renderFx()")
    ev = J("[...fxin.querySelectorAll('.qsd .qsevk')].map(e=>e.dataset.c)")
    ok(sorted(ev) == sorted(['fx:qs:btime', 'fx:qs:bstart', 'fx:qs:bcurve', 'fx:qs:btilt']), 'Event: Spiral time, Start, Curve and Tilt marked live', ev)
    ok('With an Event' in J("fxin.querySelector('.qsd [data-c=\"fx:qs:btilt\"]').title") and not J("fxin.querySelector('.qsd [data-c=\"fx:qs:btilt\"]').classList.contains('qsoff')"), 'and their tooltips say what they do for the Event, none dimmed')
    R("S.tracks[1].inst.fate='Merge';renderFx()")
    ok(J("fxin.querySelectorAll('.qsd .qsevk').length") == 0, 'with another Fate they are ordinary knobs')
    tp = J("[QSP.fate.Flyby,QSP.ev.Evaporation,QSP.ev['Tidal disruption'],QSP.ev.Jet]")
    ok('deepest dip' in tp[0] and 'nothing rings' in tp[1] and '-5/3' in tp[2] and 'Tilt 0 points the beam' in tp[3], "QS1's four tooltips (Flyby, Evaporation, Tidal disruption, Jet)")
    R(STUB + "NBE.on=true;NBE.ready=true")
    P = J("Object.keys(qsParams()).filter(k=>k!=='b'&&k!=='preset')")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    miss = [k for k in P if k not in (M or {})]
    ok(M and not miss, 'every id still reaches the engine message (%d)' % len(P), miss[:6])
    c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
    p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
    p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    p2.evaluate("c=>AudioLab.run(c)", "UI.qsFold={};runCommand('inst.quasar.add');const I=S.tracks[1].inst;I.fate='Event';I.event='Jet';I.real=1;I.msun=4300000;renderFx()")
    p2.wait_for_timeout(600)
    bx = p2.evaluate("()=>{const r=document.querySelector('#fxin .qsd').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
    path = os.path.join(OUT, 'qs3_q4a_event_real.png'); p2.screenshot(path=path, clip={'x': max(0, bx[0] - 4), 'y': max(0, bx[1] - 4), 'width': min(2190, bx[2] + 8), 'height': bx[3] + 8})
    c2.close()
    ok(os.path.exists(path), 'screenshot at 2194x1139 at 1.75x', path)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
