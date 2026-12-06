#!/usr/bin/env python3
# for: task BH4
"""Task BH4 P3: Black Hole's first display from 421Thalamus's report. With a stand-in 421Thalamus at 2194x1139 points (1.75x):
   the display is drawn by the device frame; a report coming in on the meter line ("dr" under the fx id, with or without the
   leading count) reaches the device and changes the picture; bands falling inward change it again; with no new report the
   picture is only copied (no repaint) and the frame scheduler is no longer kept busy; hidden, nothing is drawn; every id still
   reaches the engine message; the draw cost is printed (paint and copy, ms); screenshots dark and Light; no console errors.
   python3 tools/ui-tests/taskBH4_3.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.BHC=[];const BHAPI={live(){},cmd(c,o){BHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){BHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=BHAPI;"""
# a stand-in report: 24 levels (dB), 24 radii, flash, spin phase, orbit phase, orbit dB, Hawking dB, freeze, redshift st, triggers
def rep(fall, lead=True):
    lv = [-12 - i for i in range(24)]
    r = [max(0.0, 1 - fall * (1.4 - i / 24)) for i in range(24)]
    v = lv + r + [0.8 * (1 - fall), fall, 0.3 + fall, -18, -30, 0, 7 * fall, 3]
    return ([1] if lead else []) + v
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole'}]}]})
    pg.wait_for_timeout(600)
    R("selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(400)
    R("document.querySelector('#fxin .bhdev').scrollIntoView({inline:'end'})"); pg.wait_for_timeout(300)
    ok(J("typeof VIZX.bhole==='function'&&typeof BH_HOOKS.feed==='function'"), 'the display is the device frame drawing for bhole')
    s0 = J("BH_HOOKS.stat()")
    ok(s0['paints'] >= 1, 'the display is drawn (web engine: the resting picture with the 421Thalamus note)', s0)
    R(STUB + "NBE.on=true;NBE.ready=true"); pg.wait_for_timeout(200)
    fid = J("String(S.tracks[0].fx.find(f=>f.type==='bhole').id)")
    pix = lambda: J("(()=>{const c=document.querySelector('#fxin .bhdev canvas');const g=c.getContext('2d');const d=g.getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=16)h=(h*31+d[i]+d[i+1]*3+d[i+2]*7)|0;return h})()")
    p_rest = pix()
    R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep(0.0))))
    R("drawViz()"); pg.wait_for_timeout(50)
    s1 = J("BH_HOOKS.stat()"); p1 = pix()
    ok(s1['fed'] == 1 and p1 != p_rest, 'a report on the meter line ([n, 56 numbers]) reaches the device and changes the picture', s1)
    R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep(0.6, lead=False))))
    R("drawViz()"); pg.wait_for_timeout(50)
    busy2 = J("PX_HOOKS.busy.includes(bhp3Busy)&&bhp3Busy(performance.now())")  # read before pix(): on a slow runner the pixel read takes longer than the 400 ms window
    p2 = pix(); s2 = J("BH_HOOKS.stat()")
    ok(s2['fed'] == 2 and p2 != p1, 'the 56 numbers alone work too; bands falling inward change the picture', s2)
    ok(J("BHP3.st.get(%s).v[24]" % json.dumps(fid)) < 0.2 and busy2, 'the report is kept and the frame scheduler stays awake while reports come')
    R("nbMIn({dr:{'99999':[1,2,3]}})")
    ok(J("BH_HOOKS.stat().fed") == 2, 'reports of other devices are left alone')
    # a burst of reports: measure the paint (report changed) and the copy (nothing changed) costs
    R("(()=>{BHP3.pms=0;BHP3.paints=0;BHP3.bms=0;BHP3.blits=0})()")
    for k in range(30):
        R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep((k % 10) / 10))))
        R("drawViz();drawViz()")
    pg.wait_for_timeout(300)
    st = J("BH_HOOKS.stat()")
    print('  cost at 2194x1139 at 1.75x: paint %.3f ms (%d), copy %.3f ms (%d)' % (st['paintMs'], st['paints'], st['blitMs'], st['blits']))
    ok(st['paints'] >= 28 and st['paintMs'] < 1.5, 'each new report is painted once (under 1.5 ms here, software drawing)', st)
    ok(st['paints'] + st['blits'] >= 58 and (st['blits'] == 0 or st['blitMs'] < 0.3), 'a frame without a new report draws only what moves or copies the kept picture (under 0.3 ms; P4: bhDisplay)', st)
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_3_dark.png'))
    # idle: no new report -> the picture rests (one repaint to the resting picture, then copies), the scheduler is not kept busy
    pg.wait_for_timeout(1800)
    a = J("BH_HOOKS.stat().paints"); pg.wait_for_timeout(1000); b2 = J("BH_HOOKS.stat().paints")
    ok(a == b2 and not J("bhp3Busy(performance.now())"), 'with no report it rests: no repaint and no busy frames', (a, b2))
    # hidden: no drawing at all
    R("document.querySelector('#fxin .bhdev canvas').style.display='none'"); pg.wait_for_timeout(1500)  # slow runner (1 to 5 frames a second): the visibility observer reports after a frame
    c0 = J("BH_HOOKS.stat()"); R("nbMIn({dr:{%s:%s}});drawViz()" % (json.dumps(fid), json.dumps(rep(0.3)))); pg.wait_for_timeout(500); c1 = J("BH_HOOKS.stat()")
    ok(c1['paints'] == c0['paints'] and c1['blits'] == c0['blits'] and not J("bhp3Busy(performance.now())"), 'hidden: nothing is drawn and no frames are kept', (c0, c1))
    R("document.querySelector('#fxin .bhdev canvas').style.display=''")
    # every id still reaches the engine message
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='bhole').p")
    miss = J("Object.keys(BH4.p).concat(Object.keys(BH4.init))").__iter__()
    miss = [k for k in miss if k not in M]
    ok(not miss, 'every contract id reaches the engine message', miss[:6])
    # Light
    R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep(0.4)))); pg.wait_for_timeout(100)
    R("(()=>{try{tmApply('chart')}catch(e){}})()")
    pg.wait_for_timeout(400)
    R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep(0.5)))); pg.wait_for_timeout(150)
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_3_light.png'))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
