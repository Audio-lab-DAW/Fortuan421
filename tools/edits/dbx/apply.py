#!/usr/bin/env python3
"""Task DBX: dial screens only on important or separate dials. Idempotent: python3 tools/edits/dbx/apply.py [index.html]"""
import sys, os, re
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
H = os.path.dirname(os.path.abspath(__file__))
s = open(F, encoding='utf-8').read()
if 'task DBX (Ilja' in s: print('DBX already applied'); sys.exit(0)
def rep(a, b, n=1):
    global s
    assert s.count(a) == n, ('anchor count', s.count(a), a[:90])
    s = s.replace(a, b)
blk = open(os.path.join(H, 'dbx_block.js'), encoding='utf-8').read()
rep("function krwOn(){return !KRW.off}", blk + "function krwOn(){return !KRW.off}")
# read phase: mark every dial of a device once (one box read per dial, with the other layout reads)
rep("  const plan=[];let sig='';\n", "  {const B=new Map();for(const a0 of P.values())for(const o of a0){const d=o.k.closest('.dev');if(!d||o.k.offsetWidth<4)continue;const r=o.k.getBoundingClientRect();let a=B.get(d);if(!a){a=[];B.set(d,a)}a.push({k:o.k,cx:(r.left+r.right)/2,cy:(r.top+r.bottom)/2})}for(const [d,cs] of B)dbxMark(d,cs)}/* task DBX */\n  const plan=[];let sig='';\n")
# the last row's band ends at the first control under the dials (Particle FM: the wave menus under Pitch / Index were covered by the values)
rep("const B=(ri+1<rows.length?rows[ri+1].t-R.m[0].y-1:ch-R.m[0].y)-.5,", "const B=(ri+1<rows.length?rows[ri+1].t-R.m[0].y-1:dbxBand(p,R.m[0],ch)-R.m[0].y)-.5,")
# ring scale per dial
rep("for(const [o,m,c0] of C){set(o.k,'_krwSc','--krwS',sc);set(o.k,'_krwY','--krwY',cc-(c0+sc*(m-c0)))}",
    "for(const [o,m,c0] of C){const q=sc*(dbxLv(o.k)===2?DBX.big:dbxLv(o.k)?1:DBX.small)/* task DBX */;set(o.k,'_krwSc','--krwS',q);set(o.k,'_krwY','--krwY',cc-(c0+q*(m-c0)))}")
# a screen per dial: main ones wider, plain ones none
rep("return R.m.map(o=>{const hw=Math.min(Math.max(o.kw.w*g.sc,o.tw,52)/2+7,",
    "return R.m.map(o=>{const lv=dbxLv(o.k),hw=Math.min(Math.max(o.kw.w*g.sc*(lv===2?DBX.big:1),o.tw,52)/2+7+(lv===2?DBX.wide:0),")
rep("return{...g,m:[o],x,w,dl:0}})}\n      return [g]}).flat();", "return{...g,m:[o],x,w,dl:0,nb:!lv,lv}})}\n      g.nb=!g.m.some(o=>dbxLv(o.k));return [g]}).flat();")
rep("sig+=geo.map(g=>g.x+','+g.y+','+g.w+','+g.h+'/'+g.m.length+", "sig+=geo.map(g=>(g.nb?'n':'')+(g.lv||'')+g.x+','+g.y+','+g.w+','+g.h+'/'+g.m.length+")
rep("for(const o of plan)for(const g of o.geo){host.add(g.m[0].k);g.m[0].k._krwN=1}", "for(const o of plan)for(const g of o.geo){if(g.nb){g.m[0].k._krwN=0;continue}host.add(g.m[0].k);g.m[0].k._krwN=1}")
rep("    for(const g of geo){const h=g.m[0].k;let e=h.querySelector(':scope>.krwR');if(!e){", "    for(const g of geo){if(g.nb){for(const o of g.m)dbxStrip(o.k);continue}for(const o of g.m){o.k.classList.remove('dbxN');o.k.classList.toggle('dbxM',g.lv===2)}const h=g.m[0].k;let e=h.querySelector(':scope>.krwR');if(!e){")
# Particle FM / Orbit: Fine has no control under it, so its dial used the whole height and its value dropped onto the wave menu's line
rep("['cfin',''],['rat',B('rn','N',I.rn,", "['cfin','<b class=\"dbxSp\"></b>'],['rat',B('rn','N',I.rn,", 2)
rep("  'html body.krwOff #fxin .krwR{display:none}';", "  'html body.krwOff #fxin .krwR{display:none}'+'#fxin .dbxSp{display:block;height:22px}';")
open(F, 'w', encoding='utf-8').write(s); print('DBX applied')
