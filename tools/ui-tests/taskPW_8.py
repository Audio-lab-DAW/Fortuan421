#!/usr/bin/env python3
# for: task PW 8
"""Task PW 8: a looped playback no longer wakes the web engine at every loop pass (pwcWhy's 'count' held 0.6 s after each pass).
   Stand-in engine (caps click, devGr, devDuck, eqSpec), Fractals, an 8-bar loop: right after Play the start still counts ('count'),
   then 20 s of loop passes: no wake, suspended all the time, no worklet runs; meters from the engine move; 421Thalamus off: the web
   engine runs as before.
   python3 tools/ui-tests/taskPW_8.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true,eqSpec:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),wakes:PWZ.wakes,pass:play.pass}})()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof PW_HOOKS.passAtPlay==='function'"), 'the block is in the page (PW_HOOKS.passAtPlay)')
    R("S.loop=true;S.loopRange={a:32,b:40};stop();NBE.on=NBE.ready=true;PWR.needKey='';S.click=false;pos=32;start()")
    w0 = J("[pwcWhy(),play.pass,PW_HOOKS.passAtPlay()]")
    ok(w0[0] == 'count' and w0[1] == w0[2], "right after Play the start still counts ('count', pass stamped)", w0)
    pg.wait_for_timeout(3000); R("PWZ.wakes={};PWZ.ms=0;PWZ.since=performance.now();window.__t0=performance.now()")
    p0 = J("play.pass"); pg.wait_for_timeout(18000); R("LTP.snd.length=0"); pg.wait_for_timeout(2000)
    a = J(M); rest = J("(()=>{const n=performance.now();return Math.round(100*(PWZ.ms+(PWZ.on?n-Math.max(PWZ.since,__t0):0))/(n-__t0))})()")
    print('20 s of an 8-bar loop, 421Thalamus on:', json.dumps(a), 'resting %', rest)
    ok(a['pass'] - p0 >= 2, 'the loop passed at least twice', [p0, a['pass']])
    ok(not a['wakes'], 'no wake at the loop passes', a['wakes'])
    ok(a['rest'] and a['ctx'] == 'suspended' and a['live'] == 0 and rest >= 95, 'it rests the whole time: suspended, no worklet processor runs', [a, rest])
    ok(J("(()=>{nbMIn({ids:['x'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();return L&&L.n})()") == 1, 'meters from the engine still move (PW_HOOKS.levels)')
    R("stop();UI.countIn=true;UI.countBars=1;start()")
    c = J("[pwcWhy(),play.counting]"); R("stop();UI.countIn=false")
    ok(c[0] == 'count' and c[1], 'a count-in still keeps the web engine awake (its clicks are web)', c)
    R("stop();S.loop=false;NBE.on=NBE.ready=false;PWR.needKey='';pos=8*4;start()"); pg.wait_for_timeout(2500)
    off = J("[PWZ.on,pwcWhy()," + REAL + "]"); R("stop()")
    ok(not off[0] and off[1] == 'brain' and off[2] == 'running', '421Thalamus off: the web engine runs as before', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
