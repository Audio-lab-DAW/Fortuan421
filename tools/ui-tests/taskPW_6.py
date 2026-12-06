#!/usr/bin/env python3
# for: task PW 6
"""Task PW 6: an armed instrument track no longer keeps the web engine awake while 421Thalamus plays. Stand-in engine, Fractals:
   one instrument track armed, playing with 421Thalamus on: pwcWhy is not 'armed', suspended, no worklet runs; a key goes to the
   engine (live 'on'/'off') and does not wake it; an armed audio track, t.rec, a fast-MIDI target (LTF.tgt) or UI.pwArm===false keep
   it awake as before; 421Thalamus off: as before.
   python3 tools/ui-tests/taskPW_6.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.PWT_LV=[];window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){window.PWT_LV.push(o)},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?{ok:true,devGr:true,devDuck:true,click:true}:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),woke:PWZ.why}})()"
def rested(pg):
    try: pg.wait_for_function("()=>AudioLab.run('PWZ.on')", timeout=20000); return True
    except Exception: return False
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof pwaEng==='function'&&typeof PW_HOOKS.armed==='function'"), 'the block is in the page (pwaEng, PW_HOOKS.armed)')
    R("document.getElementById('fx').style.display='none';PWZ.visAt=-1e9")
    ti = J("(()=>{const t=S.tracks.find(t=>t.kind==='inst');t.arm=true;window.PWT_T=t;return String(t.id)})()")
    go = "stop();NBE.on=NBE.ready=true;PWR.needKey='';S.click=false;pos=8*4;start()"
    R(go); pg.wait_for_timeout(4500); R("LTP.snd.length=0"); pg.wait_for_timeout(2000); a = J(M)
    print('armed instrument track, 421Thalamus on:', json.dumps(a))
    ok(a['why'] != 'armed' and J("PW_HOOKS.armed?PW_HOOKS.armed():null") == [], "an armed instrument track does not keep the web engine awake", a)
    ok(a['rest'] and a['ctx'] == 'suspended' and a['live'] == 0, 'it rests: suspended, no worklet processor runs', a)
    R("window.PWT_LV.length=0;noteOn(60,.8,'pwt')"); pg.wait_for_timeout(300); R("noteOff('pwt')"); pg.wait_for_timeout(600)
    lv = J("window.PWT_LV.map(o=>[o.n,o.t,o.p])"); k = J(M)
    ok([ti, 'on', 60] in lv and [ti, 'off', 60] in lv, 'a key on the armed track goes to 421Thalamus', lv[:4])
    ok(k['rest'] and k['ctx'] == 'suspended', 'and the key does not wake the web engine', k)
    rested(pg); R("PWT_T.rec=true"); pg.wait_for_timeout(700); r1 = J(M); R("PWT_T.rec=false")
    ok(r1['woke'] == 'armed' and not r1['rest'], 't.rec keeps it awake as before', r1)
    rested(pg); R("LTF.tgt.set(PWT_T.id,{})"); pg.wait_for_timeout(700); r2 = J(M); R("LTF.tgt.delete(PWT_T.id)")
    ok(r2['woke'] == 'armed' and not r2['rest'], "a track the fast MIDI path plays into its worklet keeps it awake", r2)
    rested(pg); R("UI.pwArm=false"); pg.wait_for_timeout(700); r3 = J(M); R("delete UI.pwArm")
    ok(r3['woke'] == 'armed' and not r3['rest'], 'UI.pwArm===false: the old rule', r3)
    rested(pg); au = J("(()=>{const t=S.tracks.find(t=>t.kind==='audio');if(!t)return null;t.arm=true;window.PWT_A=t;return String(t.id)})()")
    if au:
        pg.wait_for_timeout(700); r4 = J(M)
        ok(r4['woke'] == 'armed' and not r4['rest'] and au in (J("PW_HOOKS.armed?PW_HOOKS.armed():null") or []), 'an armed audio track keeps it awake as before', r4)
        R("PWT_A.arm=false")
    rested(pg); r5 = J(M)
    ok(r5['rest'] and r5['ctx'] == 'suspended', 'back to rest once only the instrument track is armed', r5)
    ok(J("(()=>{nbMIn({ids:['x'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();return L&&L.n})()") == 1, 'meters from the engine still move (PW_HOOKS.levels)')
    R("stop();NBE.on=NBE.ready=false;PWR.needKey='';pos=8*4;start()"); pg.wait_for_timeout(2500)
    off = J("[PWZ.on,pwcWhy()," + REAL + "]"); R("stop();PWT_T.arm=false")
    ok(not off[0] and off[1] == 'brain' and off[2] == 'running', '421Thalamus off: the web engine runs as before', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
