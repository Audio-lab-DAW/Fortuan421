#!/usr/bin/env python3
"""Task PM 3b: the mixer's other ticks at rest. Once PM 3a rests the mixer, mxsTick, the pans (w9PanTick) and inmVis rest
   too: their counters move, the master read-outs and the pan pictures stay exactly as before; playing wakes all of it and
   the read-outs move again. python3 tools/ui-tests/taskPM_3b.py [index.html]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
PAN = r"""(()=>{const o=[];for(const c of document.querySelectorAll('#mixWin .mxp canvas')){if(!c.width||!c.height){o.push(0);continue}const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=3)h=(h*31+d[i])|0;o.push(h)}return o.join(',')})()"""
TXT = r"""(()=>{const w=document.getElementById('mixWin'),me=w&&w.querySelector('.mxme');return me?me.innerText+'|'+[...w.querySelectorAll('.mxpkr')].map(e=>e.textContent).join(','):''})()"""
def wait_rest(pg, R, secs):
    for _ in range(int(secs * 2)):
        if R("PM3A.rest"): return True
        pg.wait_for_timeout(500)
    return False
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("(()=>{UI.glassChecked=1;const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer();return 1})()"); pg.wait_for_timeout(1500)
    ok(R("typeof PM3A.mxs==='number'&&typeof PM3A.pan==='number'&&typeof PM3A.vis==='number'"), 'PM 3b counters exist')
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(3000)
    m0 = R("PM3A.mxs"); pg.wait_for_timeout(800)
    ok(R("PM3A.mxs") == m0 and not R("PM3A.rest"), 'playing: mxsTick works as before (no rest passes)')
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(wait_rest(pg, R, 120), 'stopped: the mixer comes to rest')
    pg.wait_for_timeout(500)
    a0 = [R("PM3A.mxs"), R("PM3A.pan"), R("PM3A.vis")]; t0, p0 = R(TXT), R(PAN); pg.wait_for_timeout(2500)
    a1 = [R("PM3A.mxs"), R("PM3A.pan"), R("PM3A.vis")]
    ok(a1[0] > a0[0] and a1[2] > a0[2], 'at rest: mxsTick and inmVis rest', [a1[i] - a0[i] for i in range(3)])
    ok(R(TXT) == t0 and R(PAN) == p0, 'at rest: master read-outs, peak numbers and pans stay the same')
    # switching the rest off: the read-outs and pans a full pass shows are the same
    R("(()=>{UI.pm3a=false;return 1})()"); pg.wait_for_timeout(1500)
    ok(R(TXT) == t0 and R(PAN) == p0, 'the resting read-outs and pans equal a full pass', [R(TXT)[:80], t0[:80]])
    R("(()=>{UI.pm3a=true;return 1})()")
    ok(wait_rest(pg, R, 120), 'back at rest')
    # playing wakes it
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(3000)
    m0 = R("PM3A.mxs"); x0 = R(TXT); pg.wait_for_timeout(1500)
    ok(not R("PM3A.rest") and R("PM3A.mxs") == m0 and R(TXT) != x0, 'playing wakes it and the read-outs move', [x0[:60], R(TXT)[:60]])
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
