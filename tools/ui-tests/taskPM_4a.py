#!/usr/bin/env python3
"""Task PM 4a: the Map strip's analysers and the mixer's ticks keep the elements they need every pass (pm4Q) instead of
   searching the page each frame. Pins: lfMvInit does not search once built, the mixer's row is looked up again only after
   the mixer is rebuilt, meters move while playing and the mixer settles when stopped, nothing draws at rest.
   python3 tools/ui-tests/taskPM_4a.py [index.html]"""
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
    ok(R("typeof PM4A==='object'&&typeof pm4Q==='function'&&typeof pm4Mxs==='function'"), 'PM 4a exists')
    ok(R("(()=>{const w=document.getElementById('mixWin');return pm4Mxs(w)===w.querySelector('.mxs')})()"), 'the kept row is the row')
    R("(()=>{window.__pm4n=0;const q=document.querySelector.bind(document);document.querySelector=function(s){if(s==='#mapw .cv')window.__pm4n++;return q(s)};return 1})()")
    pg.wait_for_timeout(1500)
    ok(R("window.__pm4n") == 0 or not R("!!LFMV.el"), 'lfMvInit: no page search a frame once built', R("window.__pm4n"))
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    q0 = R("PM4A.q"); d0 = R("PM3A.draws"); pg.wait_for_timeout(2000)
    ok(R("PM3A.draws") > d0, 'playing: the mixer draws', R("PM3A.draws") - d0)
    ok(R("PM4A.q") - q0 <= 2, 'playing: the row is not looked up every pass', R("PM4A.q") - q0)
    lv = R("(()=>{let n=0;for(const[k,H]of MXH)if(H&&H.l&&H.l.some(v=>v>0))n++;return n})()")
    ok(lv > 0, 'playing: meters move', lv)
    R("(()=>{renderMixer();return 1})()"); pg.wait_for_timeout(800)
    ok(R("(()=>{const w=document.getElementById('mixWin'),m=pm4Mxs(w);return !!m&&m.isConnected&&m===w.querySelector('.mxs')})()"), 'a rebuilt mixer: the new row is used')
    R("(()=>{document.getElementById('bPlay')?.click();return 1})()")
    ok(wait_rest(pg, R, 120), 'stopped: the mixer comes to rest')
    d1 = R("PM3A.draws"); pg.wait_for_timeout(2000)
    ok(R("PM3A.draws") == d1, 'at rest: nothing draws', R("PM3A.draws") - d1)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
