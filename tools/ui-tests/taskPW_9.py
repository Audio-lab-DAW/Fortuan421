#!/usr/bin/env python3
# for: task PW 9
"""Task PW 9: the web engine rests while stopped too (421Thalamus on, the page idle). Stand-in engine, Fractals, stopped: awake for the
   hold after Stop, then suspended with no worklet running; a click wakes it at once; a buffer the page starts while stopped wakes it and
   keeps it awake while it sounds; Play from the rest plays on the right clock and rests again; 421Thalamus off or UI.pwIdle=false: the
   web engine runs as before.
   python3 tools/ui-tests/taskPW_9.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true,eqSpec:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),play:play.on}})()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof PW_HOOKS.idle==='function'"), 'the block is in the page (PW_HOOKS.idle)')
    R("S.loop=false;S.click=false;NBE.on=NBE.ready=true;PWR.needKey='';pos=32;start()"); pg.wait_for_timeout(2500); R("UI.pwStop=false;stop();UI.pwStop=true")  # PW 11: a quiet Stop starts no hold; this checks PW 9's hold
    a0 = J(M)
    ok(not a0['rest'] and a0['why'] == 'stopped', 'right after Stop the web engine stays awake (the hold)', a0)
    pg.wait_for_timeout(6500); R("LTP.snd.length=0"); pg.wait_for_timeout(2200)
    a1 = J(M); print('stopped and idle, 421Thalamus on:', json.dumps(a1), json.dumps(J("PW_HOOKS.idle()")))
    ok(a1['rest'] and a1['ctx'] == 'suspended' and a1['live'] == 0 and a1['why'] == '', 'stopped and idle it rests: suspended, no worklet processor runs', a1)
    ok(J("PW_HOOKS.idle().rests") >= 1 and J("pwStat().idleRests") >= 1, 'pwStat counts the rest made while stopped')
    R("window.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}))")
    w = J("[PWZ.on,PWZ.why]"); pg.wait_for_timeout(300)
    ok(not w[0] and w[1] == 'input' and J(REAL) == 'running', 'a click wakes it at once', [w, J(REAL)])
    R("PWI.hold=800;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500)
    ok(J("PWZ.on"), 'it rests again after the (shortened) hold')
    R("{const s=ctx.createBufferSource();s.buffer=ctx.createBuffer(1,ctx.sampleRate*6,ctx.sampleRate);s.connect(master);s.start();window.__s=s}")
    w2 = J("[PWZ.on,PWZ.why]"); pg.wait_for_timeout(3500)
    ok(not w2[0] and w2[1] == 'sound' and J("pwcWhy()") == 'sound', 'a buffer started while stopped wakes it and keeps it awake while it sounds', [w2, J("pwcWhy()")])
    pg.wait_for_timeout(4000)
    ok(J("PWZ.on"), 'once the buffer ended it rests again')
    R("pos=32;start()"); pg.wait_for_timeout(300); b0 = J("[PWZ.on,curDisp()]"); pg.wait_for_timeout(4500); b1 = J("[PWZ.on,curDisp(),S.bpm]")
    adv = (b1[1] - b0[1]) * 60 / b1[2]
    ok(not b0[0] and b1[0] and 4.0 < adv < 5.0, 'Play from the rest: plays on the right clock (4.5 s -> %.2f s) and rests again while 421Thalamus plays' % adv, [b0, b1])
    R("stop()"); pg.wait_for_timeout(1500); R("NBE.on=NBE.ready=false;PWR.needKey=''"); pg.wait_for_timeout(600)
    off = J(M)
    ok(not off['rest'] and off['why'] == 'brain' and off['ctx'] == 'running', '421Thalamus off: the web engine runs as before', off)
    R("NBE.on=NBE.ready=true;UI.pwIdle=false;PWZ.wakeAt=-1e9"); pg.wait_for_timeout(1500)
    k = J(M); R("UI.pwIdle=true;PWI.hold=5000")
    ok(not k['rest'] and k['why'] == 'stopped', 'UI.pwIdle=false: stopped it never rests (the old behaviour)', k)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
