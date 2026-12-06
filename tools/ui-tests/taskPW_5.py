#!/usr/bin/env python3
# for: task PW 5
"""Task PW 5: the metronome's click from 421Thalamus. Stand-in engine (its 'caps' says click), Fractals, the click on: playing with
   421Thalamus on, the page sends its click sounds and beats ({"cmd":"click"}), leaves its own clicks of the song out, and the web
   engine rests (pwcWhy is not 'click', suspended, no worklet runs); an engine without click (0.73): it stays awake ('click') and the
   web clicks play; the click switched off: {"on":false}; 421Thalamus off: as before.
   python3 tools/ui-tests/taskPW_5.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.PWT_CAPS={ok:true,devGr:true,devDuck:true,click:true};window.PWT_CK=[];window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){if(c==='click')window.PWT_CK.push(o||{});return Promise.resolve(c==='caps'?window.PWT_CAPS:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),ck:PW_HOOKS.click()}})()"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof pwkTick==='function'&&typeof PW_HOOKS.click==='function'"), 'the block is in the page (pwkTick, PW_HOOKS.click)')
    R("document.getElementById('fx').style.display='none';PWZ.visAt=-1e9")
    go = "stop();NBE.on=NBE.ready=true;PWR.needKey='';S.click=true;UI.clickPlay=true;pos=8*4;start()"
    R("window.PWT_CAPS={ok:true,devGr:true,devDuck:true};PWCK.caps=null;PWCK.key='';PWG.caps=null;PWD.caps=null;" + go); pg.wait_for_timeout(4500)
    R("LTP.snd.length=0"); pg.wait_for_timeout(2000); before = J(M); n0 = J("PWCK.skipped"); R("stop()"); pg.wait_for_timeout(500)
    print('before (engine without click):', json.dumps(before))
    ok(before['why'] == 'click' and not before['rest'] and before['ck']['caps'] is False, 'an engine without click: the click keeps the web engine awake as before', before)
    R("window.PWT_CAPS.click=true;PWCK.caps=null;PWCK.key='';window.PWT_CK.length=0;" + go); pg.wait_for_timeout(4500)
    R("LTP.snd.length=0"); pg.wait_for_timeout(2000); after = J(M)
    print('after (engine with click):', json.dumps(after))
    sent = J("window.PWT_CK.filter(o=>o.on===true).map(o=>({n:o.at.split(',').length,a:o.at.split(',').slice(0,5),hi:o.hi.length,lo:o.lo.length,g:o.gain}))")
    print('sent:', json.dumps(sent)[:300])
    ok(sent and sent[0]['n'] > 100 and sent[0]['a'][0].endswith(':2') and sent[0]['a'][1].endswith(':1') and sent[0]['hi'] > 100 and sent[0]['lo'] > 100,
       'the page sends its two click sounds and the beats (accent on the downbeat)', sent[:1])
    ok(after['ck']['live'] and after['why'] != 'click', "with the engine's click the web engine is no longer kept awake by it", after)
    ok(after['rest'] and after['ctx'] == 'suspended' and after['live'] == 0, 'it rests: suspended, no worklet processor runs', after)
    ok(after['ck']['skipped'] > 0, "the web's own clicks of the song are left out", after['ck'])
    ok(J("(()=>{nbMIn({ids:['x'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();return L&&L.n})()") == 1, 'meters from the engine still move (PW_HOOKS.levels)')
    R("S.click=false"); pg.wait_for_timeout(700)
    offc = J("[window.PWT_CK.some(o=>o.on===false),pwcWhy(),PW_HOOKS.click().live]"); R("stop()"); pg.wait_for_timeout(400)
    ok(offc[0] and offc[1] != 'click' and offc[2] is False, 'the click switched off while playing: {"on":false} goes to the engine', offc)
    R("NBE.on=NBE.ready=false;PWR.needKey='';S.click=true;pos=8*4;start()"); pg.wait_for_timeout(2500)
    k0 = J("PWCK.skipped"); pg.wait_for_timeout(1500)
    off = J("[PWZ.on,pwcWhy(),PWCK.skipped," + REAL + "]"); R("stop();S.click=false")
    ok(not off[0] and off[1] == 'brain' and off[2] == k0 and off[3] == 'running', '421Thalamus off: the web engine runs and clicks itself', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
