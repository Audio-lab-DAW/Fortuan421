#!/usr/bin/env python3
# for: task NP 29
"""Task NP 29 (lane V): the count-in's clicks from 421Thalamus. With a stand-in engine and NB's own tick: without cin (caps)
   the count-in clicks in the web engine as before; with cin a 'cin' goes before 'play' with the clicks as seconds before the
   song's first sound (accent on the bar's first beat), 'play' gets the whole head start (more than NB's old 2 s cap); a refused
   'cin' or a 'play' never sent gives the clicks back to the web engine; UI.npCin===false and 421Thalamus off: as before.
   python3 tools/ui-tests/taskNP_29.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NRC=[];window.NRCAPS=false;window.NRCIN=true;const NRAPI=window.NRAPI={live(o){},
  cmd(c,o){NRC.push([c,JSON.parse(JSON.stringify(o||{})),ctx?ctx.currentTime:0]);if(c==='caps')return Promise.resolve({ok:true,click:true,cin:NRCAPS||undefined});
    if(c==='cin')return Promise.resolve(NRCIN?{ok:true,armed:1}:{ok:false,error:'refused'});
    if(c==='devices')return Promise.resolve({ok:true,devices:[]});return Promise.resolve({ok:true})},
  monitor(o){return Promise.resolve({ok:true,monitoring:0})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},params(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NRAPI;NBE.ready=true;NBE.on=true;
  window.NRT=setInterval(()=>{try{nbTick()}catch(e){}},30)"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof npCiOn==='function'&&typeof NPCI==='object'&&typeof npCiWeb==='function'&&typeof NP_HOOKS.countIn==='function'"), 'the block is there (NPCI, npCiOn, npCiWeb, NP_HOOKS.countIn)')
    def play(wait=600):
        R("NRC.length=0;S.bpm=120;UI.countIn=true;UI.countBars=1;UI.clickCount=true;pos=0;start()"); pg.wait_for_timeout(wait)
        cmds = J("NRC.map(x=>[x[0],x[1],x[2]])"); cmds.append(['t0', J("play.t0"), 0]); R("stop()"); pg.wait_for_timeout(150); return cmds
    # (1) an engine without cin: as before (web clicks, NB's capped head start)
    pg.wait_for_timeout(700)
    ok(J("NPCI.caps") is False and not J("npCiOn()"), "an engine without cin: asked, not able")
    k0 = J("NPCI.kept"); cmds = play()
    pl = [c for c in cmds if c[0] == 'play']
    ok(not any(c[0] == 'cin' for c in cmds) and J("NPCI.kept") == k0 and pl, "without cin: no 'cin', every click in the web engine, 'play' sent", [c[0] for c in cmds][:8])
    # (2) with cin: the sounds are rendered, the clicks go to the engine before 'play'
    R("NRCAPS=true;NPCI.caps=null;window.audiolabDesktop.nativeEngine=Object.assign({},NRAPI)"); pg.wait_for_timeout(1500)
    ok(J("npCiOn()") and len(J("NPCI.hi")) > 100 and len(J("NPCI.lo")) > 100, "with cin: the metronome's two sounds are ready at the engine's rate", J("[NPCI.caps,NPCI.key,NPCI.err]"))
    k0, s0 = J("NPCI.kept"), J("NPCI.sent")
    cmds = play()
    names = [c[0] for c in cmds]
    ci = [c for c in cmds if c[0] == 'cin']; pl = [c for c in cmds if c[0] == 'play']
    ok(ci and pl and names.index('cin') < names.index('play'), "'cin' goes just before 'play'", names[:8])
    if ci and pl:
        bef = [(float(x.split(':')[0]), int(x.split(':')[1])) for x in ci[0][1]['before'].split(',')]
        ok(len(bef) >= 3 and all(abs(s / 0.5 - round(s / 0.5)) < 0.02 for s, l in bef) and sorted(round(s / 0.5) for s, l in bef)[:3] == [1, 2, 3],
           "the clicks are 0.5, 1.0, 1.5 (and 2.0) s before the first sound at 120 bpm", bef)
        ok(all(l == (2 if round(s / 0.5) == 4 else 1) for s, l in bef), "the accent only on the bar's first beat (2.0 s before)", bef)
        ok(abs(ci[0][1]['gain'] - J("(UI.clickLvl??50)/100")) < 1e-9 and ci[0][1]['hi'] == J("NPCI.hi"), "the click level and the rendered sounds go with it", ci[0][1]['gain'])
        t0 = [c for c in cmds if c[0] == 't0'][0][1]
        ok(abs(pl[0][1]['inMs'] - (t0 - pl[0][2]) * 1000) < 25, "'play' gets the head start as it is when sent (play.t0 - now)", [pl[0][1]['inMs'], (t0 - pl[0][2]) * 1000])
    ok(J("NPCI.kept") - k0 >= 3 and J("NPCI.sent") == s0 + 1, "at least 3 clicks kept from the web engine, one 'cin' sent", J("NP_HOOKS.countIn()"))
    # (3) a slow 2-bar count-in: the head start is about 8 s
    R("NRC.length=0;S.bpm=60;UI.countIn=true;UI.countBars=2;pos=0;start()"); pg.wait_for_timeout(500)
    cmds = J("NRC.map(x=>[x[0],x[1]])"); R("stop();S.bpm=120;UI.countBars=1"); pg.wait_for_timeout(150)
    pl = [c for c in cmds if c[0] == 'play']; ci = [c for c in cmds if c[0] == 'cin']
    ok(pl and 7800 < pl[0][1]['inMs'] < 8500 and ci and len(ci[0][1]['before'].split(',')) >= 7, "2 bars at 60 bpm: 'play' waits about 8 s, the clicks up to 8 s before", [pl and pl[0][1].get('inMs'), ci and ci[0][1]['before'][:80]])
    # (4) a refused 'cin': the clicks go back to the web engine, 'play' still goes
    R("NRCIN=false"); w0 = J("NPCI.web"); cmds = play(); R("NRCIN=true")
    ok(J("NPCI.web") - w0 >= 3 and any(c[0] == 'play' for c in cmds), "a refused 'cin': the kept clicks play in the web engine, 'play' still sent", J("NP_HOOKS.countIn()"))
    # (5) no 'play' within NPCI.wait: the clicks go back to the web engine
    R("clearInterval(NRT)"); w0 = J("NPCI.web"); cmds = play(400)
    ok(J("NPCI.web") - w0 >= 3 and not any(c[0] == 'cin' for c in cmds), "no 'play' sent in time: the clicks play in the web engine, no 'cin' later", J("NP_HOOKS.countIn()"))
    R("window.NRT=setInterval(()=>{try{nbTick()}catch(e){}},30)")
    # (6) UI.npCin===false: as before
    R("UI.npCin=false"); k0 = J("NPCI.kept"); cmds = play(); R("delete UI.npCin")
    pl = [c for c in cmds if c[0] == 'play']
    ok(not any(c[0] == 'cin' for c in cmds) and J("NPCI.kept") == k0 and pl and pl[0][1]['inMs'] <= 2000, "UI.npCin=false: no 'cin', web clicks, NB's head start as before", pl and pl[0][1])
    # (7) no count-in: nothing kept, no 'cin'
    R("UI.countIn=false;NRC.length=0;pos=0"); k0 = J("NPCI.kept"); R("start()"); pg.wait_for_timeout(400)
    cmds = J("NRC.map(x=>x[0])"); R("stop()")
    ok('cin' not in cmds and J("NPCI.kept") == k0 and 'play' in cmds, "no count-in: no 'cin', the 'play' as before", cmds[:6])
    # (8) 421Thalamus off: nothing kept
    R("clearInterval(NRT);NBE.on=false"); pg.wait_for_timeout(600); k0 = J("NPCI.kept"); cmds = play(300)
    ok(J("NPCI.kept") == k0 and not J("npCiOn()"), "421Thalamus off: every click in the web engine")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
