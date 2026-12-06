#!/usr/bin/env python3
# for: task NP 24
"""Task NP 24 (lane V): MIDI clock out lets the web engine rest while 421Thalamus plays. Stand-in 421Thalamus answering 'where'
   37 ms late, a stand-in MIDI output: once the shift is measured the web engine rests although the clock is sent; the clock keeps
   coming at the song's rate with even spacing; a wake in the middle of the playback leaves no gap, burst, new song position or
   full frame; UI.npMcRest=false, an engine without 'where' and 421Thalamus off keep it awake as before.
   python3 tools/ui-tests/taskNP_24.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPW={lag:.037,n:0,no:false};window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},
  project(){return Promise.resolve({ok:true})},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})},
  cmd(c,o){if(c==='where'){NPW.n++;if(NPW.no)return Promise.resolve({ok:false,error:'unknown command'});
    return Promise.resolve({ok:true,playing:play.on,heard:play.on?npMcWebSec(performance.now())-NPW.lag:null})}
  return Promise.resolve({ok:true})},on(f){return()=>{}}};
window.NPSENT=[];CTL.acc={outputs:new Map([['fake',{name:'Fake clock',state:'connected',send(b,t){NPSENT.push([Array.from(b),t==null?performance.now():t])}}]]),inputs:new Map()};"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
CLK = "NPSENT.filter(x=>x[0][0]===0xF8).map(x=>x[1])"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    R("document.getElementById('fx').style.display='none';PWZ.visAt=-1e9;S.click=false;selT=(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null||/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type)))||S.tracks.find(t=>t.inst)).id;PWR.needKey='';S.loop=false")
    ok(R("typeof npMrOk==='function'&&typeof NPMR==='object'"), 'the block is in the page')
    R("NBE.on=NBE.ready=true;ftF39Set('co',['Fake clock']);pos=8*4;start()")
    pg.wait_for_timeout(5000)
    st = J("[PWZ.on,pwcWhy()," + REAL + ",NPMC.D,NPMC.S.length]")
    ok(st[0] and st[1] == '' and st[2] == 'suspended' and st[3] is not None and abs(st[3] - .037) < .006,
       'clock sent, shift measured: the web engine rests (really suspended)', st)
    R("NPSENT.length=0"); pg.wait_for_timeout(2000)
    T = J(CLK); bpm = J("S.bpm"); per = 60000 / bpm / 24
    rate = (len(T) - 1) * per / (T[-1] - T[0]) if len(T) > 2 else 0
    gaps = [T[i + 1] - T[i] for i in range(len(T) - 1)]
    ok(len(T) > 20 and abs(rate - 1) < .03, 'while it rests the clock comes at the song\'s rate', [len(T), rate])
    ok(gaps and max(abs(g - per) for g in gaps) < 2, 'evenly spaced', [per, min(gaps or [0]), max(gaps or [0])])
    # a wake in the middle of the playback
    R("NPSENT.length=0")
    pg.wait_for_timeout(600)
    w = J("(()=>{const r=PWZ.on,n=NPMR.shifted;pwWake('test');return[r,n]})()")
    pg.wait_for_timeout(1200)
    T = J(CLK); gaps = [T[i + 1] - T[i] for i in range(len(T) - 1)]
    other = J("NPSENT.filter(x=>x[0][0]!==0xF8).map(x=>x[0][0])")
    ok(w[0] and J("NPMR.shifted") > w[1], 'a wake while playing: the clock\'s anchors move with the web clock', [w, J("NPMR.shifted")])
    ok(gaps and max(abs(g - per) for g in gaps) < 2, 'no gap and no burst across the wake', [per, min(gaps or [0]), max(gaps or [0])])
    ok(not other, 'no new song position, continue or stop sent across the wake', other)
    pg.wait_for_timeout(3800)
    ok(J("PWZ.on"), 'it rests again after the wake', J("pwcWhy()"))
    ok(J("(()=>{UI.npMcRest=false;const r=pwcWhy();delete UI.npMcRest;return r})()") == 'midiclock', 'UI.npMcRest=false: the clock keeps it awake (as before)')
    R("stop()"); pg.wait_for_timeout(400)
    # an engine without 'where': never measured, it keeps running
    R("NPW.no=true;NPMC.S=[];NPMC.D=null;NPMC.key=-1;pos=8*4;start()"); pg.wait_for_timeout(4500)
    nw = J("[PWZ.on,pwcWhy(),NPMC.D]")
    ok(not nw[0] and nw[1] == 'midiclock' and nw[2] is None, 'an engine without \'where\': the clock keeps it awake', nw)
    R("stop();NPW.no=false"); pg.wait_for_timeout(400)
    R("NBE.on=NBE.ready=false;pos=8*4;start()"); pg.wait_for_timeout(1500)
    of = J("[PWZ.on,pwcWhy()]"); R("stop()")
    ok(not of[0] and of[1] == 'brain', '421Thalamus off: the web engine as before', of)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
