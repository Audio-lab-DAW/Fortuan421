#!/usr/bin/env python3
# for: task PW 11
"""Task PW 11: Stop no longer wakes a resting web engine. Stand-in engine, Fractals, playing and resting: Stop by the Play button keeps the
   web AudioContext suspended with no worklet running and no hold, the playhead stays where it stopped; a click afterwards wakes it at
   once; a jump (stop and start) plays on the right clock; after restartAudio it is not stuck on 'ctx'; UI.pwStop=false or 421Thalamus off: as before.
   python3 tools/ui-tests/taskPW_11.py [index.html] [out dir]"""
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
    ok(R("typeof PW_HOOKS.stop==='function'"), 'the block is in the page (PW_HOOKS.stop)')
    R("S.loop=false;S.click=false;UI.countIn=false;NBE.on=NBE.ready=true;PWR.needKey='';pos=32;start()"); pg.wait_for_timeout(1500)
    R("stop();PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500); R("LTP.snd.length=0")
    def play():
        R("pos=32;PWP.g=performance.now();start()"); pg.wait_for_timeout(2500); R("LTP.snd.length=0"); return J("[PWZ.on,play.on]")
    ok(play() == [True, True], 'playing from the rest: resting (PW 10)')
    d0 = J("curDisp()"); R(BTN); pg.wait_for_timeout(300); a0 = J(M); p0 = J("pos")
    ok(not a0['play'] and a0['rest'] and a0['ctx'] == 'suspended', 'Stop by the button: stopped, the web engine stays suspended', a0)
    ok(abs(p0 - d0) < 0.5, 'the playhead stays where it stopped (%.2f -> %.2f)' % (d0, p0))
    pg.wait_for_timeout(3000); a1 = J(M)
    ok(a1['rest'] and a1['ctx'] == 'suspended' and a1['live'] == 0 and a1['why'] == '', '3 s later: still resting (no 5 s hold), no worklet processor ran', a1)
    ok(J("PW_HOOKS.stop().quiet") >= 1 and J("pwStat().stopQuiet") >= 1, 'pwStat counts the quiet Stop')
    R("window.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}))"); w = J("[PWZ.on,PWZ.why]"); pg.wait_for_timeout(300)
    ok(not w[0] and w[1] == 'input' and J(REAL) == 'running', 'a click afterwards wakes it at once (PW 9)', [w, J(REAL)])
    R("PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500)
    ok(J("PWZ.on"), 'it rests again')
    ok(play() == [True, True], 'playing from the rest again: resting')
    R("pos=40;stop();start()"); pg.wait_for_timeout(300); c0 = J("curDisp()"); pg.wait_for_timeout(4000); c1 = J("[curDisp(),S.bpm]")
    adv = (c1[0] - c0) * 60 / c1[1]
    ok(4.0 / 1.1 < adv < 4.0 * 1.1 and 40 <= c0 < 42, 'a jump (stop and start) plays from there on the right clock (4.0 s -> %.2f s)' % adv, [c0, c1])
    R("stop();PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500)
    ok(play() == [True, True], 'playing from the rest: resting')
    R("UI.pwStop=false"); R(BTN); w2 = J("[PWZ.on,PWZ.why,play.on]"); R("UI.pwStop=true"); pg.wait_for_timeout(300)
    ok(not w2[2] and not w2[0] and w2[1] == 'stop' and J(REAL) == 'running', 'UI.pwStop=false: Stop wakes it as before', w2)
    R("PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500); r0 = J("PWZ.on")
    R("restartAudio(true);PWI.act=0;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(2500); r1 = J("[PWZ.on,PWZ.c===ctx,PW_HOOKS.stop().drop," + REAL + ",pwcWhy(),PWI.why,PWZ.src.size,LM.M,[...PWZ.src].map(x=>Math.round(x.until-performance.now()))]")
    ok(r0 and r1[2] >= 1 and r1[4] != 'ctx' and (r1[1] or J("PWZ.c===null")), 'the audio engine restarted while resting: the old context is let go, never stuck on \'ctx\' (it rests again once the new graph\'s sounds end)', [r0, r1])
    R("NBE.on=NBE.ready=false;PWR.needKey=''"); R("pos=32;start()"); pg.wait_for_timeout(1500); R(BTN); pg.wait_for_timeout(500)
    off = J(M)
    ok(not off['play'] and not off['rest'] and off['ctx'] == 'running', '421Thalamus off: Stop as before, the web engine runs', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
