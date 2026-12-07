#!/usr/bin/env python3
"""Task PM 3a: the mixer at rest. The strips' pictures move while playing; stopped, they settle, then (220 silent pictures
   and the peak hold time later) drawMixer stops drawing them: no draws, the pictures stay exactly as a fresh drawing would
   show them; a key press, playing and a resize wake them at once. python3 tools/ui-tests/taskPM_3a.py [index.html]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
HASH = r"""(()=>{const o=[];for(const c of MXV){if(!c.isConnected||!c.width||!c.height){o.push(0);continue}const d=c.getContext('2d').getImageData(0,0,c.width,c.height).data;let h=0;for(let i=0;i<d.length;i+=3)h=(h*31+d[i])|0;o.push(h)}return o.join(',')})()"""
DBG = r"""(()=>{const now=performance.now(),o={rest:PM3A.rest,q:PM3A.q,draws:PM3A.draws,busy:pm3Busy(now),play:play.on,live:LIVE.size,lint:Math.round(now-LINT),lhit:ctx?+(ctx.currentTime-LHIT).toFixed(1):null,same:PM3A.mxv===MXV,loud:[],views:[]};for(const cv of pm3Cvs()){o.views.push(cv.dataset.v||w9VOf(cv.dataset.id));for(const an of pm3Ans(cv)){const m=an&&an._ms;if(m&&m.lin>0)o.loud.push(cv.dataset.id+':'+m.db.toFixed(1))}}return JSON.stringify(o)})()"""
def wait_rest(pg, R, secs):
    for _ in range(int(secs * 2)):
        if R("PM3A.rest"): return True
        pg.wait_for_timeout(500)
    return False
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R("(()=>{UI.glassChecked=1;const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer();return 1})()"); pg.wait_for_timeout(1500)
    ok(R("!!MXV&&MXV.length>0&&typeof pm3Rest==='function'"), 'the mixer is open and drawMixer asks pm3Rest', R("MXV?MXV.length:-1"))
    # playing: the pictures move, nothing rests
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(3000)
    h1 = R(HASH); d1 = R("PM3A.draws"); pg.wait_for_timeout(800); h2 = R(HASH)
    ok(R("play.on") and h1 != h2 and R("PM3A.draws") > d1 and not R("PM3A.rest"), 'playing: the strips move and draw', [R("PM3A.draws") - d1])
    # stopped: settles, then rests
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(wait_rest(pg, R, 90), 'stopped: the mixer comes to rest', R(DBG))
    d0, s0, h0 = R("PM3A.draws"), R("PM3A.skip"), R(HASH); pg.wait_for_timeout(2500)
    ok(R("PM3A.draws") == d0 and R("PM3A.skip") > s0 and R(HASH) == h0, 'at rest: no draws, the gate skips, the pictures stay', [R("PM3A.draws") - d0, R("PM3A.skip") - s0])
    ok(R("PM3A.probes") > 0 and R("PM3A.inm") > 0, 'at rest: the sound probe runs, the fader veils rest too', [R("PM3A.probes"), R("PM3A.inm")])
    # what rests equals a fresh drawing (the old code went on drawing the same picture)
    R("(()=>{UI.pm3a=false;return 1})()"); pg.wait_for_timeout(1500); hf = R(HASH)
    ok(hf == h0, 'the resting pictures equal fresh drawings', 'differ' if hf != h0 else '')
    R("(()=>{UI.pm3a=true;return 1})()")
    ok(wait_rest(pg, R, 90), 'back at rest after switching it on again')
    # a key press wakes it at once
    w0 = R("PM3A.wakes"); pg.keyboard.press('Shift'); pg.wait_for_timeout(400)
    ok(R("PM3A.wakes") > w0 and not R("PM3A.rest"), 'a key press wakes the mixer', [R("PM3A.wakes") - w0])
    ok(wait_rest(pg, R, 90), 'rests again after the key press')
    # a resize wakes it (FITV)
    w0 = R("PM3A.wakes"); pg.set_viewport_size({'width': 1500, 'height': 1000}); pg.wait_for_timeout(600)
    for _ in range(14):  # API 7 Dec: on the slow runner the wake can come a frame or two after 600 ms
        if R("PM3A.wakes") > w0: break
        pg.wait_for_timeout(250)
    ok(R("PM3A.wakes") > w0, 'a resize wakes the mixer', [R("PM3A.wakes") - w0])
    ok(wait_rest(pg, R, 90), 'rests again after the resize')
    # playing wakes it, and the strips move again
    w0 = R("PM3A.wakes"); R("(()=>{document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(2500)
    h3 = R(HASH); pg.wait_for_timeout(800); h4 = R(HASH)
    ok(R("PM3A.wakes") > w0 and not R("PM3A.rest") and h3 != h4, 'playing wakes the mixer and the strips move')
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
