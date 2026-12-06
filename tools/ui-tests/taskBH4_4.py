#!/usr/bin/env python3
# for: task BH4
"""Task BH4 P4: BH3's drawing (bhDisplay, look A) is the Black Hole display. With a stand-in 421Thalamus at 2194x1139 points (1.75x):
   the display is drawn by bhDisplay into a kept canvas; reports change the picture; falling bands change it again; with no report
   it rests (no drawing, no busy frames); hidden, nothing is drawn; the resting hole for Quasar (BH_HOOKS.hole) paints; every id
   still reaches the engine message; the draw cost is printed; screenshots dark and Light; no console errors.
   python3 tools/ui-tests/taskBH4_4.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.BHC=[];const BHAPI={live(){},cmd(c,o){BHC.push([c,o]);return Promise.resolve({ok:true})},monitor(){return Promise.resolve({ok:true})},
  on(f){return()=>{}},project(scene,bufs){BHC.push(['project',scene]);return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=BHAPI;"""
def rep(fall, lead=True, hawk=-30):
    lv = [-12 - i for i in range(24)]
    r = [max(0.0, 1 - fall * (1.4 - i / 24)) for i in range(24)]
    v = lv + r + [0.8 * (1 - fall), fall, 0.3 + fall, -18, hawk, 0.5 * fall, 7 * fall, 3]
    return ([1] if lead else []) + v
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole', 'p': {'orbits': 3}}]}]})
    pg.wait_for_timeout(600)
    R("selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(400)
    R("document.querySelector('#fxin .bhdev').scrollIntoView({inline:'end'})"); pg.wait_for_timeout(300)
    ok(J("typeof bhDisplay==='function'&&typeof VIZX.bhole==='function'&&BH_HOOKS.stat4().display"), "BH3's drawing (bhDisplay) is the device frame drawing for bhole")
    s0 = J("BH_HOOKS.stat()")
    ok(s0['paints'] >= 1, 'web engine: the resting picture is drawn (with the 421Thalamus note)', s0)
    R(STUB + "NBE.on=true;NBE.ready=true"); pg.wait_for_timeout(200)
    fid = J("String(S.tracks[0].fx.find(f=>f.type==='bhole').id)")
    pix = lambda: J("(()=>{const c=document.querySelector('#fxin .bhdev canvas');const g=c.getContext('2d');const d=g.getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=16)h=(h*31+d[i]+d[i+1]*3+d[i+2]*7)|0;return h})()")
    R("drawViz()"); pg.wait_for_timeout(50); p_rest = pix()
    R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep(0.0)))); R("drawViz()"); pg.wait_for_timeout(50)
    p1 = pix(); ok(p1 != p_rest, 'a report on the meter line reaches bhDisplay and changes the picture')
    R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep(0.7, lead=False)))); R("drawViz()"); pg.wait_for_timeout(50)
    busy2 = J("bhp3Busy(performance.now())||bhp4Busy(performance.now())")  # read before pix(): the pixel read is slow on a slow runner
    p2 = pix(); ok(p2 != p1, 'bands falling inward change the picture')
    ok(busy2, 'the frame scheduler stays awake while reports come')
    R("(()=>{BHP3.pms=0;BHP3.paints=0;BHP3.bms=0;BHP3.blits=0;BHP4.dsum=BHP4.dn=BHP4.csum=BHP4.cn=0})()")
    for k in range(30):
        R("nbMIn({dr:{%s:%s}})" % (json.dumps(fid), json.dumps(rep((k % 10) / 10))))
        R("drawViz();drawViz()")
    st = J("BH_HOOKS.stat()")
    print('  cost at 2194x1139 at 1.75x: drawn %.3f ms (%d), copy only %.3f ms (%d), lod %s' % (st['paintMs'], st['paints'], st['blitMs'], st['blits'], J("BHP4.lod")))
    s4 = J("BH_HOOKS.stat4()"); print('  of that: bhDisplay %.3f ms, copy and notes %.3f ms' % (s4['drawMs'], s4['copyMs']))
    ok(st['paints'] >= 30 and st['paintMs'] < 1.5, 'each new report is drawn (under 1.5 ms here, software drawing)', st)
    pg.wait_for_timeout(100)
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_4_dark.png'))
    # idle: the report goes stale -> the resting picture once, then nothing
    pg.wait_for_timeout(2200); R("drawViz()"); pg.wait_for_timeout(300)
    a = J("BH_HOOKS.stat().paints"); R("drawViz();drawViz()"); pg.wait_for_timeout(800); b2 = J("BH_HOOKS.stat().paints")
    ok(a == b2 and not J("bhp3Busy(performance.now())||bhp4Busy(performance.now())"), 'with no report it rests: nothing drawn, no busy frames', (a, b2))
    R("document.querySelector('#fxin .bhdev canvas').style.display='none'"); pg.wait_for_timeout(1500)
    c0 = J("BH_HOOKS.stat()"); R("nbMIn({dr:{%s:%s}});drawViz()" % (json.dumps(fid), json.dumps(rep(0.3)))); pg.wait_for_timeout(500); c1 = J("BH_HOOKS.stat()")
    ok(c1['paints'] == c0['paints'] and c1['blits'] == c0['blits'] and not J("bhp3Busy(performance.now())||bhp4Busy(performance.now())"), 'hidden: nothing is drawn and no frames are kept', (c0, c1))
    R("document.querySelector('#fxin .bhdev canvas').style.display=''")
    hole = J("(()=>{const c=document.createElement('canvas');c.width=420;c.height=175;const g=c.getContext('2d');g.setTransform(1.75,0,0,1.75,0,0);BH_HOOKS.hole(g,240,100,{mass:90,orbits:2},1.75);const d=g.getImageData(0,0,420,175).data;let n=0;for(let i=0;i<d.length;i+=4)if(d[i]+d[i+1]+d[i+2]>120)n++;return n})()")
    ok(hole > 50, 'BH_HOOKS.hole paints the resting hole for any values (for Quasar)', hole)
    M = J("nbFx(S.tracks[0].fx).find(x=>x.type==='bhole').p")
    miss = [k for k in J("Object.keys(BH4.p).concat(Object.keys(BH4.init))") if k not in M]
    ok(not miss, 'every contract id reaches the engine message', miss[:6])
    R("(()=>{try{tmApply('chart')}catch(e){}})()"); pg.wait_for_timeout(400)
    R("nbMIn({dr:{%s:%s}});drawViz()" % (json.dumps(fid), json.dumps(rep(0.5)))); pg.wait_for_timeout(150)
    pg.screenshot(path=os.path.join(OUT, 'taskBH4_4_light.png'))
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
