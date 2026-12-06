#!/usr/bin/env python3
# for: task NP 22
"""Task NP 22 (lane V): MIDI clock and time code in step with 421Brain's sound. With a stand-in 421Brain whose 'where' answers
   a sound 37 ms later than the web clock's idea of it, and a stand-in MIDI output: engine off, the time stamps and the follow
   lead are the web ones bit for bit; engine on and the clock sent while playing, the measured shift settles at 37 ms, every
   clock time stamp moves by it, the follow lead too, the MIDI sync status line says so; slow answers (over 12 ms) are dropped;
   a loop folds the difference by its length; stopped: the plain time stamps again.
   python3 tools/ui-tests/taskNP_22.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NPLOG=[];window.NPW={lag:.037,wait:0,n:0};window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine={live(o){},
  cmd(c,o){NPLOG.push([c,o]);if(c==='where'){NPW.n++;const h=play.on?npMcWebSec(performance.now())-NPW.lag:null;
    return NPW.wait?new Promise(r=>setTimeout(()=>r({ok:true,playing:play.on,heard:h}),NPW.wait)):Promise.resolve({ok:true,playing:play.on,heard:h})}
  return Promise.resolve({ok:true})},on(f){return()=>{}}};
window.NPSENT=[];CTL.acc={outputs:new Map([['fake',{name:'Fake clock',state:'connected',send(b,t){NPSENT.push([Array.from(b),t])}}]]),inputs:new Map()};"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    R("ensureCtx()")
    ok(R("typeof npMcPoll==='function'&&typeof NPMC==='object'&&NPMC.perf0!==ftF39Perf"), 'the block is in the page and wraps the time stamps')
    # engine off: bit for bit
    R("NBE.on=false;NBE.ready=false;ftF39Set('co',['Fake clock']);start()")
    pg.wait_for_timeout(500)
    d0 = J("(()=>{const t=ctx.currentTime+.05,o=FT39.off,a=ftF39Perf(t);FT39.off=o;const b=NPMC.perf0(t);FT39.off=o;return{a,b,la:ftF39Lead(),lb:NPMC.lead0()}})()")
    ok(d0['a'] == d0['b'] and d0['la'] == d0['lb'], 'engine off: the web time stamps and lead, unchanged', d0)
    ok(J("NPW.n") == 0, 'engine off: 421Thalamus is not asked')
    ok(J("NPSENT.filter(x=>x[0][0]===0xF8).length") > 3, 'the clock is sent while playing (web)')
    R("stop()")
    pg.wait_for_timeout(200)
    # engine on, playing, the clock sent
    R("NBE.on=true;NBE.ready=true;NPSENT.length=0;start()")
    pg.wait_for_timeout(1500)
    D = J("NPMC.D")
    ok(D is not None and abs(D - .037) < .004, 'the measured shift settles at the engine\'s 37 ms', D)
    ok(J("NPW.n") >= 5, 'the page asks \'where\' while playing', J("NPW.n"))
    sh = J("(()=>{const t=ctx.currentTime+.05,o=FT39.off,a=ftF39Perf(t);FT39.off=o;const b=NPMC.perf0(t);FT39.off=o;return a-b})()")
    D = J("NPMC.D")
    ok(abs(sh - D * 1000) < 1e-6, 'every clock time stamp moves by it', [sh, D])
    ok(abs(J("ftF39Lead()-NPMC.lead0()") - D) < 1e-9, 'the follow lead moves by it too')
    ok(J("NPSENT.filter(x=>x[0][0]===0xF8).length") > 3, 'the clock is still sent')
    st = J("ftF39State().text")
    ok('In step with 421Thalamus (+37 ms)' in st or 'In step with 421Thalamus (+36 ms)' in st or 'In step with 421Thalamus (+38 ms)' in st, 'the MIDI sync status says it', st)
    # slow answers are dropped
    R("NPW.wait=25;NPW.lag=.2;NPMC.drop=0")
    pg.wait_for_timeout(800)
    ok(J("NPMC.drop") >= 1 and abs(J("NPMC.D") - .037) < .004, 'answers slower than 12 ms are dropped (the shift stays)', [J("NPMC.drop"), J("NPMC.D")])
    R("NPW.wait=0;NPW.lag=.037")
    # loop folding: web at 98 % of a loop over beats 4 to 6, heard at 1 %: 3 % of the loop early, not 97 % late
    R("S.loop=true")
    fo = J("(()=>{const lr=S.loopRange,p=play.past;S.loopRange={a:4,b:6};play.past=false;try{const L=secOf(6)-secOf(4);return npMcDiff(secOf(4)+.98*L,secOf(4)+.01*L)/L}finally{S.loopRange=lr;play.past=p}})()")
    ok(abs(fo - (-.03)) < 1e-9, 'a loop folds the difference by its length', fo)
    R("S.loop=false")
    # stopped: plain again
    R("stop()")
    pg.wait_for_timeout(200)
    d1 = J("(()=>{const t=ctx.currentTime+.05,o=FT39.off,a=ftF39Perf(t);FT39.off=o;const b=NPMC.perf0(t);FT39.off=o;return{a,b}})()")
    ok(d1['a'] == d1['b'], 'stopped: the plain time stamps again', d1)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
