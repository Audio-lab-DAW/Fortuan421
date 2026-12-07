#!/usr/bin/env python3
# for: v0.904 (task API-32b; API 7 Dec: no index.html commit names API-32b, so the gate skipped this test)
"""Task API 32a/32b (speed, PX 2k follow-up): with Animations off (glass level 'zero', body.fxstill) and the mixer open while playing,
   no CSS transition starts on the track headers' drawings (#hdrin svg) or the clock's tick strips (#tr .lcd ::before/::after);
   the header meters still move (FRN advances, the pan fans' circles still change) and full effects start no transitions there either.
   python3 tools/ui-tests/taskAPI_32b.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
SPY = r"""(()=>{window.__T={hd:0,lcd:0,all:0};document.addEventListener('transitionrun',e=>{const t=e.target;window.__T.all++;
 if(t.closest&&t.closest('#hdrin')&&t.closest('svg'))window.__T.hd++;if(e.pseudoElement&&t.closest&&t.closest('#tr')&&t.classList.contains('lcd'))window.__T.lcd++},true);return 1})()"""
def frames(pg, n):
    c = pg.evaluate("()=>AudioLab.run('FRN')")
    try: pg.wait_for_function("c=>AudioLab.run('FRN')>=c", arg=c + n, timeout=60000)
    except Exception: pass
def lvl(R, pg, lv):
    R("(()=>{UI.glassChecked=1;UI.pm={on:true,st:1,user:true};document.body.classList.remove('fxmin');fxSet(fxPre('" + lv + "'));pxTrSync();UI.countIn=false;S.click=false;S.loop=true;pos=0;dirty=true;try{const w=document.getElementById('mixWin');if(!w||w.hidden)openMixer()}catch(e){}if(!play.on)start();return 1})()")
    frames(pg, 6); R("(()=>{window.__T={hd:0,lcd:0,all:0};window.__F0=FRN;return 1})()"); frames(pg, 24)
    return json.loads(R("JSON.stringify({T:window.__T,f:FRN-window.__F0,still:document.body.classList.contains('fxstill'),on:play.on})"))
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("[...document.querySelectorAll('style')].some(s=>s.textContent.includes('body.pxtr.fxstill #hdrin svg *'))"), 'the API 32b rule is in')
    R(SPY)
    z = lvl(R, pg, 'zero')
    ok(z['still'] and z['on'] and z['f'] >= 8, 'Animations off, playing, frames drawn', z)
    ok(z['T']['hd'] == 0 and z['T']['lcd'] == 0, 'Animations off: no transition on the header drawings or the clock tick strips', z)
    f = lvl(R, pg, 'full')
    ok(not f['still'] and f['T']['hd'] == 0 and f['T']['lcd'] == 0, 'full effects: none there either (unchanged)', f)
    R("(()=>{stop();return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
