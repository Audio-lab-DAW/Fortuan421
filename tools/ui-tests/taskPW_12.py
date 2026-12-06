#!/usr/bin/env python3
# for: task PW 12
"""Task PW 12: an audio engine restart (restartAudio) no longer keeps the web engine awake. Stand-in engine, Fractals (three 'side'
   devices): stopped and resting, restartAudio leaves the new context resting within a second (no 30 s 'sound', no 5 s hold), the
   devices' LFO timers still run (as graph work); playing and resting, the same, the transport keeps the right clock; a click wakes it;
   UI.pwRestart=false: as before (awake, 'sound'); 421Thalamus off: as before (running).
   python3 tools/ui-tests/taskPW_12.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true,eqSpec:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<1000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),play:play.on}})()"
BTN = "{const el=document.getElementById('bPlay');el.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true,button:0}));el.click()}"
SPACE = "{document.body.focus();const o={key:' ',code:'Space',bubbles:true};document.body.dispatchEvent(new KeyboardEvent('keydown',o));document.body.dispatchEvent(new KeyboardEvent('keyup',o))}"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof PW_HOOKS.restart==='function'"), 'the block is in the page (PW_HOOKS.restart)')
    R("S.loop=true;S.click=false;UI.countIn=false;NBE.on=NBE.ready=true;PWR.needKey='';PWI.hold=800;pos=32;start()"); pg.wait_for_timeout(1500)
    R("stop()"); pg.wait_for_timeout(2500)
    ok(J("PWZ.on") and J(REAL) == 'suspended', 'stopped: resting (PW 9)')
    t0 = J("PW_HOOKS.restart().timers"); R("PWI.hold=5000;PWI.act=0;restartAudio(true)"); pg.wait_for_timeout(1000); r0 = J("[PWZ.on,pwcWhy()]"); pg.wait_for_timeout(1000); R("LTP.snd.length=0"); pg.wait_for_timeout(1500); a = J(M)
    ok(r0 == [True, ''] and a['rest'] and a['ctx'] == 'suspended' and a['live'] == 0 and a['why'] == '' and J("PWZ.c===ctx"), 'stopped, restarted: the new context rests within a second, then no worklet runs, no 30 s sound, no 5 s hold', [r0, a])
    ok(J("PW_HOOKS.restart().timers") - t0 >= 3 and J("PWZ.src.size") == 0, "the 'side' devices' LFO timers ran as graph work, none watched as a page sound")
    ok(J("PWZ.wakes.restart") >= 1 and J("pwStat().restarts") >= 1, 'pwStat counts the restart; the resting context was woken first')
    R("window.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}))"); w = J("[PWZ.on,PWZ.why]"); pg.wait_for_timeout(300)
    ok(not w[0] and w[1] == 'input' and J(REAL) == 'running', 'a click afterwards wakes it at once (PW 9)', [w, J(REAL)])
    R("PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500)
    R("pos=32;PWP.g=performance.now();start()"); pg.wait_for_timeout(2500)
    ok(J("[PWZ.on,play.on]") == [True, True], 'playing from the rest: resting (PW 10)')
    R("restartAudio(true)"); pg.wait_for_timeout(700); c0 = J("curDisp()"); R("LTP.snd.length=0"); pg.wait_for_timeout(3000); c1 = J("[curDisp(),S.bpm]"); p = J(M)
    ok(p['play'] and p['rest'] and p['ctx'] == 'suspended' and p['live'] == 0, 'playing, restarted: plays on, the new context rests, no worklet ran', p)
    adv = (c1[0] - c0) * 60 / c1[1]
    ok(c1[0] < c0 or 3.0 / 1.1 < adv < 3.0 * 1.1, 'the transport keeps the right clock after the restart (3.0 s -> %.2f s)' % adv, [c0, c1])
    R("stop();PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500)
    ok(J("PWZ.on"), 'stopped: resting again')
    R("UI.pwRestart=false;restartAudio(true);PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500); o = J("[PWZ.on,pwcWhy()," + REAL + "]"); R("UI.pwRestart=true")
    ok(not o[0] and o[1] == 'sound' and o[2] == 'running', "UI.pwRestart=false: as before (awake, 'sound')", o)
    R("NBE.on=NBE.ready=false;PWR.needKey=''"); t1 = J("PW_HOOKS.restart()"); R("restartAudio(true)"); pg.wait_for_timeout(1500)
    off = J("[PWZ.on," + REAL + ",PW_HOOKS.restart()]")
    ok(not off[0] and off[1] == 'running' and off[2] == t1, '421Thalamus off: as before (the restart runs untouched, the engine runs)', [t1, off])
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
