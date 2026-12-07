#!/usr/bin/env python3
# for: task QS3
"""Task QS3 Q3: Quasar's display. The panel has the display canvas; without 421Thalamus it shows the still picture with the
   'plays in 421Thalamus only' note and then rests. With a stand-in engine and a stand-in report (QS_HOOKS.feed and the meter line's
   "di"), the second hole circles in, the wave fronts, hot spots and jet show, the merge flashes; an unchanged report draws nothing;
   a hidden canvas or another track's panel draws nothing; the frame scheduler is kept only while reports arrive; every id still
   reaches the engine message and the song saves and reopens; the three new tooltips (QS1); no console errors.
   Screenshots at 2194x1139 at 1.75x, dark and Light, with a stand-in report.   python3 tools/ui-tests/taskQS3_3.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.QSC=[];const QSAPI={live(){},cmd(c,o){QSC.push([c,o]);return Promise.resolve({ok:true,lanes:1})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){QSC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=QSAPI;"""
HASH = "(()=>{const c=fxin.querySelector('canvas.qsviz');const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=7)h=(h*31+d[i])|0;return h})()"
REP = lambda n, sep, ph, ring=0, jet=0, oct_=0: [1, n, .4, ph, sep, ring, .3, jet, oct_, .1, .35, .6, .8, 0, 0]
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    T = lambda: R("QS_HOOKS.tick()")
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("UI.qsFold={};runCommand('inst.quasar.add');renderFx()"); pg.wait_for_timeout(400)
    ok(J("!!fxin.querySelector('.qsd .qsd0 canvas.qsviz[data-qst=\"'+S.tracks[1].id+'\"]')"), 'the panel has the display canvas for its track')
    T(); s0 = J("QS_HOOKS.stat()"); T(); T(); s1 = J("QS_HOOKS.stat()")
    ok(s0['paints'] >= 1 and s0['stills'] >= 1 and s1['paints'] == s0['paints'] and s1['skips'] > s0['skips'], 'without 421Thalamus: the still picture once, then it rests', (s0, s1))
    ok(J("QSV.cv.length") == 1, 'the canvas is found once after the panel is built')
    R(STUB + "NBE.on=true;NBE.ready=true;S.tracks[1].inst.dsk=-12;S.tracks[1].inst.dspots=3;S.tracks[1].inst.drn=-20")
    T(); h_rest = J(HASH); a = J("QS_HOOKS.stat()")
    ok(a['stills'] > s1['stills'], 'with 421Thalamus on and knobs changed, the still part is painted again', a)
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(1, .9, .1))); T(); h1 = J(HASH)
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(1, .5, .45))); T(); h2 = J(HASH); b2 = J("QS_HOOKS.stat()")
    ok(h1 != h_rest and h2 != h1 and b2['stills'] == a['stills'], 'a stand-in report moves the picture (second hole circling in), the still part stays cached', (h_rest, h1, h2))
    T(); T(); b3 = J("QS_HOOKS.stat()")
    ok(b3['paints'] == b2['paints'], 'the same report draws nothing (rests when idle)', (b2['paints'], b3['paints']))
    R("nbMIn({di:{[String(S.tracks[1].id)]:%s,'999999':[1,1,1]}})" % json.dumps(REP(2, .2, .7))); T(); b4 = J("QS_HOOKS.stat()")
    ok(b4['fed'] == b3['fed'] + 1 and b4['paints'] == b3['paints'] + 1 and J("QSV.st.get(String(S.tracks[1].id)).v[0]") == 2, 'the meter line\'s "di" for a Quasar track reaches the display (others ignored)', b4)
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(2, 0, .9, .6))); T()
    ok(J("performance.now()-QSV.st.get(String(S.tracks[1].id)).mergeAt") < 500, 'the merge (separation to 0 with the ring on) is noted for the flash')
    R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(1, 0, 0, .2, .7, 9))); T(); h5 = J(HASH)
    ok(h5 != h2, 'the jet, hot spots and Real scale read-out draw', h5)
    # (API, 7 Dec) feed, draw and ask in one step: on a slow runner the hash reads above take over 400 ms after the last report
    ok(J("(QS_HOOKS.feed(S.tracks[1].id,%s),QS_HOOKS.tick(),qsvBusy(performance.now()))" % json.dumps(REP(1, 0, 0, .25, .7, 9))) is True, 'the frame scheduler is asked for frames while reports arrive')
    pg.wait_for_timeout(600); T()
    ok(J("qsvBusy(performance.now())") is False and J("PX_HOOKS.busy.includes(qsvBusy)") is True, 'and not when they stop (registered with PX_HOOKS.busy)')
    R("CVIS.set(fxin.querySelector('canvas.qsviz'),false);QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(1, .7, .2))); c0 = J("QS_HOOKS.stat().paints"); T(); T()
    ok(J("QS_HOOKS.stat().paints") == c0, 'an off-screen canvas draws nothing')
    R("CVIS.delete(fxin.querySelector('canvas.qsviz'));selT=S.tracks[0].id;renderFx()"); R("QS_HOOKS.feed(S.tracks[1].id,%s)" % json.dumps(REP(1, .6, .3))); c1 = J("QS_HOOKS.stat().paints"); T(); T()
    ok(J("QS_HOOKS.stat().paints") == c1 and J("QSV.cv.length") == 0, 'another track\'s panel: nothing found, nothing drawn')
    R("selT=S.tracks[1].id;renderFx()")
    st = J("QS_HOOKS.stat()"); pm = st['moveMs']
    ok(pm < 4, 'a paint without the still part costs %.3f ms on average (headless, software drawing; the still part %.1f ms, only when a knob changes)' % (pm, st['stillMs']))
    ok(st['bh'] >= 1, "the still part is the Black Hole's own picture (BH_HOOKS.hole) since QS3 Q3b", st['bh'])
    P = J("Object.keys(qsParams()).filter(k=>k!=='b'&&k!=='preset')")
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    miss = [k for k in P if k not in (M or {})]
    ok(M and not miss, 'every id still reaches the engine message (%d)' % len(P), miss[:6])
    want = J("S.tracks[1].inst")
    r = R("""(async()=>{const p={id:'qs3t3',name:'qs3',S:JSON.parse(JSON.stringify(S)),view:null};const{blob}=await pfPack(p);
      const K=await unpackProject(new File([blob],'qs3.421'));const t=K.project.tracks.find(x=>x.inst&&x.inst.preset==='quasar');return t?t.inst:null})()""")
    diff = [k for k in want if json.dumps(want[k], sort_keys=True) != json.dumps((r or {}).get(k), sort_keys=True)]
    ok(r and not diff, 'saved as .421 and reopened: every value comes back', diff[:6])
    tp = J("[qsTip('dfifth'),qsTip('dspots'),qsTip('dcav')]")
    ok('why is not yet known' in tp[0] and 'Tilt' in tp[1] and 'four each turn' in tp[2], "QS1's three tooltips (Fifth, Hot spots, Cavities)")
    shots = []
    for mode in ('dark', 'light'):
        c2 = b.new_context(viewport={'width': 2194, 'height': 1139}, device_scale_factor=1.75); p2 = c2.new_page()
        p2.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
        p2.add_init_script(INIT); p2.goto('https://app.test/index.html'); p2.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); p2.wait_for_timeout(3000)
        p2.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
        p2.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
        R2 = lambda c: p2.evaluate("c=>AudioLab.run(c)", c)
        if mode == 'light': R2("(()=>{const l=(window.TM_HOOKS&&TM_HOOKS.list?TM_HOOKS.list():[]).find(x=>x.modes&&x.modes.includes('light'));if(l)tmApply(l.id)})()")
        R2("UI.qsFold={};runCommand('inst.quasar.add');const I=S.tracks[1].inst;I.dsk=-12;I.dspots=4;I.drn=-18;I.btilt=60;renderFx()"); p2.wait_for_timeout(800)
        for nm, rep in (('idle', None), ('spiral', REP(2, .55, .3, 0)), ('jet', REP(1, 0, .8, .35, .8, 0))):
            if nm == 'idle': R2(STUB + "NBE.on=false;QS_HOOKS.tick()")
            else: R2(STUB + "NBE.on=true;NBE.ready=true;QS_HOOKS.feed(S.tracks[1].id,%s);QS_HOOKS.tick()" % json.dumps(rep))
            p2.wait_for_timeout(300)
            bx = p2.evaluate("()=>{const r=document.querySelector('#fxin .qsd').getBoundingClientRect();return[r.x,r.y,r.width,r.height]}")
            path = os.path.join(OUT, 'qs3_q3_%s_%s.png' % (mode, nm)); p2.screenshot(path=path, clip={'x': max(0, bx[0] - 4), 'y': max(0, bx[1] - 4), 'width': min(1100, bx[2] + 8), 'height': bx[3] + 8}); shots.append(path)
        if mode == 'dark': path = os.path.join(OUT, 'qs3_q3_dark_full.png'); p2.screenshot(path=path); shots.append(path)
        c2.close()
    ok(all(os.path.exists(x) for x in shots), 'screenshots at 2194x1139 at 1.75x, dark and Light, idle, spiral and jet', shots)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
