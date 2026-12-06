#!/usr/bin/env python3
# for: task PW 10
"""Task PW 10: Play no longer wakes a resting web engine. Stand-in engine, Fractals, stopped and resting: Play by the Play button or by
   Space keeps the web AudioContext suspended with no worklet running and plays on the right clock; a reason found right after Play (the
   click without the engine's) wakes it at once; count-in on, UI.pwPlay=false or 421Thalamus off: as before.
   python3 tools/ui-tests/taskPW_10.py [index.html] [out dir]"""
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
    ok(R("typeof PW_HOOKS.play==='function'"), 'the block is in the page (PW_HOOKS.play)')
    def rest():
        R("if(play.on)stop()"); R("PWI.hold=800;PWZ.wakeAt=-1e9;PWI.act=0"); pg.wait_for_timeout(1800); R("LTP.snd.length=0")
        return J("PWZ.on")
    R("S.loop=false;S.click=false;UI.countIn=false;NBE.on=NBE.ready=true;PWR.needKey='';pos=32;start()"); pg.wait_for_timeout(1500)
    ok(rest(), 'stopped and idle: it rests (PW 9)')
    R("pos=32"); R(BTN); pg.wait_for_timeout(300); a0 = J(M); c0 = J("curDisp()"); pg.wait_for_timeout(4500); a1 = J(M); c1 = J("[curDisp(),S.bpm]")
    adv = (c1[0] - c0) * 60 / c1[1]
    ok(a0['play'] and a0['rest'] and a0['ctx'] == 'suspended', 'Play by the button: playing, the web engine stays suspended', a0)
    ok(a1['rest'] and a1['ctx'] == 'suspended' and a1['live'] == 0 and a1['why'] == '', '4.8 s later: still resting, no worklet processor ran', a1)
    ok(4.0 < adv < 5.0, 'it plays on the right clock (4.5 s -> %.2f s)' % adv, [c0, c1])
    ok(J("PW_HOOKS.play().quiet") == 1 and J("pwStat().playQuiet") == 1, 'pwStat counts the quiet Play')
    ok(rest(), 'stopped again: rests')
    R(SPACE); pg.wait_for_timeout(1500); s1 = J(M)
    ok(s1['play'] and s1['rest'] and s1['ctx'] == 'suspended' and s1['live'] == 0, 'Play by Space: playing, still resting', s1)
    ok(rest(), 'stopped again: rests')
    R("S.click=true;UI.pwClick=false"); R(BTN); w = J("[PWZ.on,PWZ.why,play.on]"); pg.wait_for_timeout(400)
    ok(w[2] and not w[0] and w[1] == 'click' and J(REAL) == 'running', 'a reason found right after Play (the click without the engine\'s) wakes it at once', w)
    R("S.click=false;UI.pwClick=true"); ok(rest(), 'stopped again: rests')
    R("UI.countIn=true"); R(BTN); pg.wait_for_timeout(300); ci = J("[PWZ.on,play.on," + REAL + "]")
    ok(ci[1] and not ci[0] and ci[2] == 'running', 'count-in on: Play wakes it as before', ci)
    R("UI.countIn=false"); ok(rest(), 'stopped again: rests')
    R("UI.pwPlay=false"); R(BTN); pg.wait_for_timeout(300); pp = J("[PWZ.on,play.on," + REAL + "]"); R("UI.pwPlay=true")
    ok(pp[1] and not pp[0] and pp[2] == 'running', 'UI.pwPlay=false: Play wakes it as before', pp)
    R("stop()"); pg.wait_for_timeout(600); R("NBE.on=NBE.ready=false;PWR.needKey=''"); R(BTN); pg.wait_for_timeout(800)
    off = J(M)
    ok(off['play'] and not off['rest'] and off['why'] == 'brain' and off['ctx'] == 'running', '421Thalamus off: the web engine plays as before', off)
    R("stop()")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
