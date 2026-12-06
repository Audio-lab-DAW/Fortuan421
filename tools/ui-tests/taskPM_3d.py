#!/usr/bin/env python3
"""Task PM 3d: the meters' box heights come from one ResizeObserver (no clientHeight read in the meter pass) and the
   master's Stereo box is kept instead of searched every pass. Pins: the kept height equals clientHeight and follows a
   resize, no forced read while playing, meters move while playing, the mixer settles when stopped, nothing draws at rest.
   python3 tools/ui-tests/taskPM_3d.py [index.html]"""
import sys, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
def wait_rest(pg, R, secs):
    for _ in range(int(secs * 2)):
        if R("PM3A.rest"): return True
        pg.wait_for_timeout(500)
    return False
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("(()=>{UI.glassChecked=1;const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer();return 1})()"); pg.wait_for_timeout(1500)
    ok(R("typeof PM3D==='object'&&typeof pm3dH==='function'"), 'PM 3d exists')
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(2500)
    ok(R("(()=>{const u=document.querySelector('#mixWin .fm u');if(!u)return true;return INM.hpx(u)===u.clientHeight})()"), 'kept height = clientHeight')
    # a resize of a box is seen without a read in the pass
    R("(()=>{const d=document.createElement('div');d.id='pm3dT';d.style.cssText='position:fixed;left:0;top:0;width:10px;height:40px';document.body.appendChild(d);window.__pm3dA=INM.hpx(d);d.style.height='77px';return 1})()")
    pg.wait_for_timeout(300)
    ok(R("window.__pm3dA") == 40 and R("INM.hpx(document.getElementById('pm3dT'))") == 77, 'a resized box: new height', [R("window.__pm3dA"), R("INM.hpx(document.getElementById('pm3dT'))")])
    r0 = R("PM3D.r"); pg.wait_for_timeout(2500)
    ok(R("PM3D.r") - r0 <= 2, 'playing: no height reads in the pass', R("PM3D.r") - r0)
    co = R("(()=>{const w=document.getElementById('mixWin');return !w._pm3dCo||w._pm3dCo===w.querySelector('.mxme .mxco')})()")
    ok(co, 'the kept Stereo box is the box')
    lv = R("(()=>{let n=0;for(const[k,H]of MXH)if(H&&H.l&&H.l.some(v=>v>0))n++;return n})()")
    ok(lv > 0, 'playing: meters move', lv)
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(wait_rest(pg, R, 120), 'stopped: the mixer comes to rest')
    d1 = R("PM3A.draws"); pg.wait_for_timeout(2000)
    ok(R("PM3A.draws") == d1, 'at rest: nothing draws', R("PM3A.draws") - d1)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
