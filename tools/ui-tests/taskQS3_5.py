#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q5: the notes of BH4 P6 and QS2 T7 in Quasar's display. The display paints the Black Hole's bare hole
   (BH_HOOKS.hole with {bare:true}: no read-out rows to paint over) and takes the hole's centre and shadow from it; the report has
   15 numbers and [14], the real spiral's seconds, shows as 'real spiral: Y' with Real scale and the Fate Merge (display and panel);
   an older 14-number report still reads; every id reaches the engine message; no console errors. Screenshots at 2194x1139 at
   1.75x, dark and Light.   python3 tools/ui-tests/taskQS3_5.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.QSC=[];const QSAPI={live(){},cmd(c,o){QSC.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){QSC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
# the meter line's form: [n, 15 numbers]; [7] octaves, [14] the real spiral's seconds
REP = lambda sec, sep=.5, oct_=0: [1, 1, .4, .3, sep, 0, .3, 0, oct_, .1, .35, .6, .8, 0, 0, sec]
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    T = lambda: R("QS_HOOKS.tick()")
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("UI.qsFold={};runCommand('inst.quasar.add');renderFx()"); pg.wait_for_timeout(400)
    sp = lambda s, fate='Merge', real=1: J("qsSpTxt({real:%d,fate:'%s'},%s)" % (real, fate, s))
    ok(sp(0.1637) == 'real spiral: 0.16 s', 'the 2015 merger: real spiral: 0.16 s', sp(0.1637))
    ok(sp(3.7 * 3600) == 'real spiral: 3.7 hours' and sp(600) == 'real spiral: 10 min' and sp(5 * 86400) == 'real spiral: 5.0 days', 'minutes, hours and days', [sp(3.7 * 3600), sp(600), sp(5 * 86400)])
    ok(sp(0.16, 'Drone') == '' and sp(0.16, 'Merge', 0) == '' and sp(0) == '', 'nothing with another Fate, Real scale off or no number')
    R(STUB + "NBE.on=true;NBE.ready=true;const I=S.tracks[1].inst;I.real=1;I.msun=68;I.rspin=.67;I.fate='Merge';renderFx()")
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(0.1637))); T()
    v = J("Array.from(QSV.st.get(String(S.tracks[1].id)).v)")
    ok(len(v) == 15 and abs(v[14] - 0.1637) < 1e-4 and abs(v[3] - .5) < 1e-6, 'a 15-number report lands with [14] in place', v)
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(0.1637)[:15])); 
    v2 = J("Array.from(QSV.st.get(String(S.tracks[1].id)).v)")
    ok(abs(v2[3] - .5) < 1e-6 and v2[14] == 0, 'an older engine (14 numbers) still reads, [14] = 0', v2)
    R("QS_HOOKS.feed(S.tracks[1].id,%s);renderFx()" % json.dumps(REP(0.1637)))
    ok('real spiral: 0.16 s' in J("fxin.querySelector('.qsd .qsro').textContent"), 'the panel read-out says real spiral: 0.16 s', J("fxin.querySelector('.qsd .qsro').textContent"))
    R("window.__qsT=[];{const c=CanvasRenderingContext2D.prototype,f=c.fillText;c.fillText=function(t){__qsT.push(String(t));return f.apply(this,arguments)}}")
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(0.1637, .4))); T()
    ok('real spiral: 0.16 s' in J("__qsT"), 'the display writes real spiral: 0.16 s', J("__qsT")[-6:])
    R("window.__qsB=[];{const f=BH_HOOKS.hole;BH_HOOKS.hole=function(){__qsB.push(arguments[5]||null);const r=f.apply(this,arguments);__qsB.push(r);return r}};S.tracks[1].inst.mass=120;renderFx()"); T()
    bb = J("__qsB")
    ok(len(bb) >= 2 and bb[0] and bb[0].get('bare') is True, "the still part asks BH_HOOKS.hole for the bare hole", bb[:1])
    geo = J("(()=>{const cv=fxin.querySelector('canvas.qsviz');const c=QSV.cache.get(cv);return c&&c.geo})()")
    g0 = bb[1] or {}
    ok(geo and g0 and abs(geo['cx'] - g0['cx']) < 1e-6 and abs(geo['R'] - g0['shadow']) < 1e-6, "Quasar's moving parts use the hole's own centre and shadow", (geo, g0))
    st = J("QS_HOOKS.stat()")
    ok(st['moveMs'] < 4, 'a paint without the still part costs %.3f ms (headless, software)' % st['moveMs'])
    P = J("Object.keys(qsParams()).filter(k=>k!=='b'&&k!=='preset')")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    miss = [k for k in P if k not in (M or {})]
    ok(M and not miss, 'every id still reaches the engine message (%d)' % len(P), miss[:6])
    shots = []
    for mode in ('dark', 'light'):
        c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
        p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
        p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
        R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
        if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
        R2("UI.qsFold={};runCommand('inst.quasar.add');const I=S.tracks[1].inst;I.dsk=-12;I.dspots=4;I.real=1;I.msun=68;I.rspin=.67;I.fate='Merge';renderFx()"); p2.wait_for_timeout(800)
        R2(STUB + "NBE.on=true;NBE.ready=true;QS_HOOKS.feed(S.tracks[1].id,%s);renderFx();QS_HOOKS.tick()" % json.dumps(REP(0.1637, .55)))
        p2.wait_for_timeout(300)
        bx = p2.evaluate("()=>{const r=document.querySelector('#fxin .qsd').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
        path = os.path.join(OUT, 'qs3_q5_%s.png' % mode); p2.screenshot(path=path, clip={'x': max(0, bx[0] - 4), 'y': max(0, bx[1] - 4), 'width': min(1100, bx[2] + 8), 'height': bx[3] + 8}); shots.append(path)
        c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
