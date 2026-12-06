#!/usr/bin/env python3
# for: task BH4
"""Task BH4 P6 (QS3's request): BH_HOOKS.hole(g,w,h,p,sc,{bare:true}) paints the resting hole without the read-out rows and
   returns the picture's geometry in points (cx, cy, shadow, horizon, top, bottom); the plain call is unchanged and also returns it;
   the geometry follows Mass; the Black Hole display still draws; no console errors.
   python3 tools/ui-tests/taskBH4_6.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
PAINT = """(o=>{const c=document.createElement('canvas');c.width=420;c.height=175;const g=c.getContext('2d');g.setTransform(1.75,0,0,1.75,0,0);
  const geo=BH_HOOKS.hole(g,240,100,{mass:o.m,orbits:2},1.75,o.bare?{bare:true}:undefined);const d=g.getImageData(0,0,420,175).data;
  const lit=(y0,y1)=>{let n=0;for(let y=y0;y<y1;y++)for(let x=0;x<420;x++){const i=(y*420+x)*4;if(d[i]+d[i+1]+d[i+2]>200)n++}return n};
  return {geo,top:lit(0,Math.floor(geo.top*1.75)-1),bot:lit(Math.ceil(geo.bottom*1.75)+1,175),mid:lit(Math.ceil(geo.top*1.75),Math.floor(geo.bottom*1.75))}})"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync, dsf=1.75)
    pg.set_viewport_size({'width': 2194, 'height': 1139})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Pad', 'preset': 'acid', 'clips': [], 'fx': [{'type': 'bhole'}]}]})
    pg.wait_for_timeout(600); R("selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(400)
    full = J(PAINT + "({m:60,bare:false})"); bare = J(PAINT + "({m:60,bare:true})")
    g = full['geo']
    ok(all(k in g for k in ['cx', 'cy', 'shadow', 'horizon', 'top', 'bottom']), 'the plain call returns the geometry', g)
    ok(abs(g['cx'] - 120) < 1 and abs(g['cy'] - 50) < 1, 'centre in points is the middle of the box', g)
    ok(0 < g['horizon'] < g['shadow'] < 50 and abs(g['shadow'] / g['horizon'] - 2.6) < .01, 'shadow and horizon radius in points (2.6 : 1)', g)
    ok(0 < g['top'] < g['cy'] < g['bottom'] < 100, 'the band between the read-out rows', g)
    ok(full['top'] > 20 and full['bot'] > 20, 'with read-outs: text in the top and bottom rows', (full['top'], full['bot']))
    ok(bare['top'] == 0 and bare['bot'] == 0, 'bare: the read-out rows are empty', (bare['top'], bare['bot']))
    ok(bare['mid'] > 50 and abs(bare['mid'] - full['mid']) <= full['mid'] * .05, 'bare: the hole itself is the same picture', (bare['mid'], full['mid']))
    big = J(PAINT + "({m:140,bare:true})")['geo']
    ok(big['shadow'] > g['shadow'], 'the shadow radius follows Mass', (g['shadow'], big['shadow']))
    ok(J("BHP4.holes.size<=4"), 'at most 4 pictures kept')
    ok(J("typeof VIZX.bhole==='function'&&!!document.querySelector('#fxin .bhdev canvas')"), 'the Black Hole display is still there')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
