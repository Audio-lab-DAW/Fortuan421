#!/usr/bin/env python3
# for: task PW 4a
"""Task PW 4a: 421Brain's knob check (nbKnobs) runs on change only. Stand-in 421Brain, Fractals: idle it checks about 5 times a
   second instead of 40; an edit (changed()), the mouse and a controller's MIDI still reach 421Brain at once; a value moved with no
   signal reaches it within the 200 ms check and then the 25 ms rate is back for 2 s; UI.pwKnobs=false is as before.
   python3 tools/ui-tests/taskPW_4a.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.__pwP=[];window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){if(c==='params')__pwP.push({t:performance.now(),l:o&&o.list});return Promise.resolve({ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    JA = lambda c: json.loads(pg.evaluate("async c=>JSON.stringify(await AudioLab.run(c))", c))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB)
    ok(R("typeof pwKnobGate==='function'&&typeof PWKN==='object'"), 'the block is in the page (pwKnobGate, PWKN)')
    pg.evaluate("()=>AudioLab.run('nbSet(true)')"); pg.wait_for_timeout(1500)
    ok(J("[NBE.on,NBE.ready,!!NBP.skLite]") == [True, True, True], 'stand-in 421Brain on')
    def rate(sec=3.0):
        R("PWKN.runs=0;PWKN.skips=0"); pg.wait_for_timeout(int(sec * 1000)); r = J("[PWKN.runs,PWKN.skips]"); return [round(x / sec, 1) for x in r]
    idle = rate()
    ok(idle[0] <= 8 and idle[1] >= 12, 'idle: the scene is built about 5 times a second, not 40', idle)
    R("pos=8*4;start()"); pg.wait_for_timeout(1500); pl = rate(); R("stop()")
    ok(pl[0] <= 10, 'playing (no knob moves): the same', pl)
    vt = "S.tracks.find(t=>t.kind!=='master'&&typeof t.vol==='number')"
    lat = JA("(async()=>{await new Promise(r=>setTimeout(r,600));__pwP.length=0;const t=" + vt + ";t.vol=Math.max(.05,t.vol*.7);const t0=performance.now();changed(false);for(let i=0;i<60&&!__pwP.length;i++)await new Promise(r=>setTimeout(r,5));return __pwP.length?Math.round(__pwP[0].t-t0):-1})()")
    ok(0 <= lat <= 60, 'an edit (changed) reaches 421Brain at once', lat)
    lat2 = JA("(async()=>{await new Promise(r=>setTimeout(r,600));__pwP.length=0;const t=" + vt + ";const h=PWKN.heal;t.vol=Math.max(.05,t.vol*.8);const t0=performance.now();for(let i=0;i<80&&!__pwP.length;i++)await new Promise(r=>setTimeout(r,5));const a=__pwP.length?Math.round(__pwP[0].t-t0):-1;"
              "await new Promise(r=>setTimeout(r,60));__pwP.length=0;t.vol=Math.max(.05,t.vol*.8);const t1=performance.now();for(let i=0;i<60&&!__pwP.length;i++)await new Promise(r=>setTimeout(r,5));return[a,__pwP.length?Math.round(__pwP[0].t-t1):-1,PWKN.heal-h]})()")
    ok(0 <= lat2[0] <= 320 and lat2[2] >= 1, 'a value moved with no signal reaches 421Brain within the 200 ms check', lat2)
    ok(0 <= lat2[1] <= 60, 'then the 25 ms rate is back (the next move goes at once)', lat2)
    g = JA("(async()=>{await new Promise(r=>setTimeout(r,2600));const a=PWKN.gen;document.body.dispatchEvent(new PointerEvent('pointerdown',{bubbles:true}));const b=PWKN.gen;ctlStart();await new Promise(r=>setTimeout(r,300));FAKEMIDI.plug('PW Knobs');await new Promise(r=>setTimeout(r,800));const c=PWKN.gen;FAKEMIDI.msg('PW Knobs',[0xB0,20,64]);return[b-a,PWKN.gen-c]})()")
    ok(g[0] >= 1 and g[1] >= 1, 'the mouse and a controller message open the check', g)
    R("UI.pwKnobs=false"); off = rate(2.0); R("delete UI.pwKnobs")
    ok(off[1] == 0 and off[0] >= 25, 'UI.pwKnobs=false: every 25 ms as before', off)
    pg.evaluate("()=>AudioLab.run('nbSet(false)')"); pg.wait_for_timeout(500)
    ok(R("!NBE.on"), '421Brain off again')
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
