#!/usr/bin/env python3
# for: task PW 2
"""Task PW 2: tracks 421Brain plays sleep in the web engine. Stand-in 421Brain, Fractals playing in the (muted) web engine:
   421Brain off: the sleeping tracks as before; on: every track but the selected one's path sleeps, fewer worklet processors run
   and the audio thread does less; an armed track stays awake; UI.pwRest=false and the master selected: as before; off again: back.
   python3 tools/ui-tests/taskPW_2.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve({ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof pwSleep==='function'&&typeof PW_HOOKS.sleep==='function'"), 'the block is in the page (pwSleep, PW_HOOKS.sleep)')
    plain = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null)&&t.clips.some(c=>c.notes&&c.notes.length>8))||{}).id")
    M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<%d);const ids=new Set();let ms=0;for(const x of L)for(const i in x.t){ids.add(i);ms+=x.t[i]}return{live:ids.size,ms:Math.round(ms),load:Math.round((CPU.aud||0)*100),asleep:SLP.n,rest:PWS.n,n:S.tracks.length,lines:L.length}})()"
    def meas(sec=3.0):
        R("LTP.snd.length=0"); pg.wait_for_timeout(int(sec * 1000)); return J(M % int(sec * 1000))
    sel = "selT=" + json.dumps(plain)
    # one playback: 421Brain on as before PW 2 (UI.pwRest=false), then resting (after the tails that were cut have died away in
    # the master chain: about 8 s of extra work there, see the log), then as before again; then 421Brain off
    R("stop();PWR.needKey='';NBE.on=NBE.ready=true;UI.pwRest=false;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    pre = meas()
    R("delete UI.pwRest;PWR.needKey=''"); pg.wait_for_timeout(9500)
    on = meas()
    R("UI.pwRest=false;PWR.needKey=''"); pg.wait_for_timeout(2500)
    pre2 = meas(); R("delete UI.pwRest;stop()"); pg.wait_for_timeout(300)
    R("NBE.on=NBE.ready=false;PWR.needKey='';" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    off = meas(); R("stop()"); pg.wait_for_timeout(300)
    print('421Brain on, before PW 2 (pwRest off):', json.dumps(pre), json.dumps(pre2))
    print('421Brain on  (web engine rests)     :', json.dumps(on))
    print('421Brain off                        :', json.dumps(off))
    ok(pre['lines'] > 0 and on['lines'] > 0, 'the processor profiler reports', [pre['lines'], on['lines']])
    ok(on['rest'] > 0 and on['asleep'] > pre['asleep'], '421Brain on: the tracks 421Brain plays sleep in the web engine', [pre['asleep'], on['asleep'], on['n']])
    ok(on['live'] < min(pre['live'], pre2['live']) and on['ms'] < max(pre['ms'], pre2['ms']), 'fewer worklet processors run, less audio-thread time', [pre['live'], on['live'], pre['ms'], on['ms'], 'load %', pre['load'], on['load']])
    gk = J("(()=>{NBE.on=NBE.ready=true;selT=" + json.dumps(plain) + ";PWR.needKey='';pos=8*4;start();slpTick(true);const t=trkById(" + json.dumps(plain) + ");const r=[...grpAnc(t)].map(g=>!NODES.get(g.id).slp);stop();NBE.on=NBE.ready=false;return r})()")
    ok(all(gk), 'the group the selected track plays into stays awake', gk)
    ok(off['rest'] == 0, '421Brain off: the sleeping tracks decide as before', off)
    arm = J("(()=>{const t=S.tracks.find(x=>x.inst&&x.id!==" + json.dumps(plain) + "&&x.kind!=='group'&&x.kind!=='return');t.arm=true;NBE.on=NBE.ready=true;PWR.needKey='';slpTick(true);const r=!NODES.get(t.id).slp;t.arm=false;slpTick(true);return[r,!!NODES.get(t.id).slp]})()")
    ok(arm[0] and arm[1], 'an armed track stays awake (recording works); disarmed it rests again', arm)
    st = J("(()=>{stop();NBE.on=NBE.ready=true;PWR.needKey='';slpTick(true);return[PWS.n,SLP.n]})()")
    ok(st[1] >= on['asleep'], '421Brain on and stopped: the tracks stay asleep', st)
    m = J("(()=>{selT='__m';PWR.needKey='';slpTick(true);return PWS.n})()")
    ok(m == 0, 'the master selected: nothing rests for 421Brain (its displays read the web engine)')
    u = J("(()=>{selT=" + json.dumps(plain) + ";UI.pwRest=false;PWR.needKey='';slpTick(true);const r=PWS.n;delete UI.pwRest;return r})()")
    ok(u == 0, 'UI.pwRest=false: as before')
    bk = J("(()=>{NBE.on=NBE.ready=false;UI.fxSleep=false;PWR.needKey='';slpTick(true);const r=[PWS.n,SLP.n];delete UI.fxSleep;return r})()")
    ok(bk == [0, 0], '421Brain off again (sleeping off): every track awake', bk)
    lv = J("(()=>{NBE.on=true;nbMIn({ids:['" + str(plain) + "'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();NBE.on=false;return L&&L.n})()")
    ok(lv == 1, 'meters from the engine still move (PW_HOOKS.levels)', lv)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
