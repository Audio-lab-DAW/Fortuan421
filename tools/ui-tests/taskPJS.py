#!/usr/bin/env python3
"""Task PJS: the display clock never steps back while playing, even on a noisy or stalled audio clock.
   Plays Fractals with a test clock that jumps 90-200 ms back and forth and stalls for 150 ms now and then; counts frames where the
   playhead beat went backwards (old clock: UI.pjsOff=true, new clock) and how far the display is from the true clock.
   python3 tools/ui-tests/taskPJS.py [index.html]   (AL_CHROME=/usr/bin/google-chrome)"""
# for: task PJS
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
exec(compile(src[:src.index('# for: task FT-F25a')], 'taskFT_F25a_head', 'exec'))
NOISY = """(()=>{const c=ctx,g=c.getOutputTimestamp.bind(c);let off=0,stall=null,k=0;window.__nz=setInterval(()=>{k++;off=k%3===0?((Math.random()<.5?-1:1)*(.09+Math.random()*.11)):0;
  if(k%7===0){const ts=g();stall={c:ts.contextTime,p:ts.performanceTime,until:performance.now()+150}}},200);
 c.getOutputTimestamp=function(){const ts=g();if(stall&&performance.now()<stall.until)return{contextTime:stall.c,performanceTime:stall.p};return{contextTime:ts.contextTime+off,performanceTime:ts.performanceTime}};return 1})()"""
SAMP = """(()=>{window.__S=[];window.__stop=0;const f=t=>{if(!window.__stop){__S.push([t,curDisp(),DISP_T]);requestAnimationFrame(f)}};requestAnimationFrame(f);return 1})()"""
with sync_playwright() as p:
    _l = p.chromium.launch; p.chromium.launch = lambda **k: _l(executable_path=os.environ.get('AL_CHROME') or None, **k)
    b, pg, logs, R = boot(p)
    R("openDemoFractals();0"); pg.wait_for_timeout(7000)
    ok(R("typeof pjsStat==='function'"), 'pjsStat is there')
    R(NOISY)
    res = {}
    for name, off in (('old clock', 'true'), ('new clock', 'false')):
        R("(()=>{UI.pjsOff=%s;CLK.t=null;if(!play.on)document.getElementById('bPlay')?.click();return 1})()" % off); pg.wait_for_timeout(800)
        R(SAMP); pg.wait_for_timeout(6000); R("window.__stop=1")
        S = json.loads(R("JSON.stringify(__S)"))
        R("(()=>{if(play.on)document.getElementById('bPlay')?.click();pos=0;return 1})()"); pg.wait_for_timeout(400)
        back = sum(1 for i in range(1, len(S)) if S[i][1] < S[i-1][1] - 1e-9)
        res[name] = (back, len(S)); print(name, 'backward frames', back, 'of', len(S), flush=True)
    ok(res['new clock'][0] == 0 and res['new clock'][1] > 100, 'new clock: the playhead never steps back (%d of %d frames)' % res['new clock'])
    ok(res['old clock'][0] > 0, 'the test clock is noisy enough to move the old clock back (%d frames)' % res['old clock'][0])
    st = json.loads(R("JSON.stringify(pjsStat())")); print(st)
    ok(st['frames'] > 100 and (st['slew'] + st['stale']) > 0, 'the new clock slewed and skipped stale readings', st)
    # plain clock: smooth and close to the real one
    R("(()=>{clearInterval(window.__nz);delete ctx.getOutputTimestamp;UI.pjsOff=false;CLK.t=null;if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    d = R("(()=>{const ts=ctx.getOutputTimestamp();const m=ts.contextTime+(performance.now()-ts.performanceTime)/1000;return Math.abs(m-DISP_T)})()")
    ok(d < .06, 'on a clean clock the display stays within 60 ms of the audio clock (%.1f ms)' % (d*1000))
    R("(()=>{if(play.on)document.getElementById('bPlay')?.click();return 1})()")
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', [l for l in logs if 'pageerror' in l][:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
