#!/usr/bin/env python3
# for: task PW 3b
"""Task PW 3b: the Ducker's display reads 421Thalamus. Stand-in engine (its 'caps' says devGr and devDuck), Fractals, the selected
   track gets a Ducker keyed by another track, the devices panel shown: playing with 421Thalamus on, the web engine rests anyway
   (pwcWhy is not 'display'), no worklet runs; the meter line's "dr" for the Ducker goes into its own handler (its history grows by
   the windows reported, X.m.g the engine's gain, so the display is live); Focus 'spec', UI.pwGr=false or an engine without
   devDuck: it stays awake ('display'); 421Thalamus off: as before, nothing fed.
   python3 tools/ui-tests/taskPW_3b.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.PWT_CAPS={ok:true,devGr:true,devDuck:true};window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?window.PWT_CAPS:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof pwdIn==='function'&&typeof PW_HOOKS.duck==='function'"), 'the block is in the page (pwdIn, PW_HOOKS.duck)')
    plain = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null||/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type)))||S.tracks.find(t=>t.inst)||{}).id")
    key = J("(S.tracks.find(t=>t.inst&&t.id!==" + json.dumps(plain) + "&&t.kind!=='group'&&t.kind!=='return')||{}).id")
    fid = J("(()=>{const t=trkById(" + json.dumps(plain) + ");pushUndo();for(const u of[t,trkById(" + json.dumps(key) + ")])for(const f of u.fx||[])if(/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type))f.on=false;const f=mkFx('duck');f.p.src=" + json.dumps(key) + ";f.p.fo='all';t.fx.push(f);selectTrack(" + json.dumps(plain) + ");changed(true);renderFx();return f.id})()")
    pg.wait_for_timeout(1500)
    R("document.getElementById('fx').style.display='';PWZ.visAt=-1e9")
    sel = "selT=" + json.dumps(plain) + ";PWR.needKey='';S.click=false"
    R("stop();NBE.on=NBE.ready=true;PWG.caps=null;PWD.caps=null;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(4500)
    M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),caps:PWD.caps,vis:PWZ.vis}})()"
    for _ in range(20):  # a slow machine rests later: wait for the rest, then count
        if R("PWZ.on"): break
        pg.wait_for_timeout(500)
    R("LTP.snd.length=0"); pg.wait_for_timeout(2000); on = J(M); print('playing, a Ducker shown:', json.dumps(on))
    ok(on['caps'] is True and on['why'] != 'display', 'a shown Ducker no longer keeps the web engine awake (caps devDuck)', on)
    ok(on['rest'] and on['ctx'] == 'suspended' and on['live'] == 0, 'it rests: suspended, no worklet processor runs', on)
    X = "NODES.get(" + json.dumps(plain) + ").fxm.get(" + json.dumps(fid) + ")"
    fe = J("(()=>{const X=" + X + ",i0=X.H.i;NBE.on=true;nbMIn({ids:[" + json.dumps(str(plain)) + "],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true,dr:{" + json.dumps(str(fid)) + ":[3,.42,.25]}});"
           "const n=X.H.k.length,j=(X.H.i-1+n)%n;return{adv:(X.H.i-i0+n)%n,k:X.H.k[j],g:X.H.g[j],mg:X.m.g,live:performance.now()-X.m.t<400,d:PW_HOOKS.duck()}})()")
    print('fed:', json.dumps(fe))
    ok(fe['adv'] == 3 and abs(fe['k'] - .42) < 1e-6 and abs(fe['g'] - .25) < 1e-6, 'the Ducker\'s history gets the 3 windows reported, trigger 0.42, gain 0.25', fe)
    ok(fe['live'] and abs(fe['mg'] - .25) < 1e-6 and fe['d']['miss'] == 0 and fe['d']['fed'] >= 3, 'its display is live with the engine\'s gain (PW_HOOKS.duck)', fe)
    ok(J("(()=>{const L=PW_HOOKS.levels();return L&&L.n})()") == 1, 'meters from the engine still move (PW_HOOKS.levels)')
    sp = J("(()=>{const f=trkById(" + json.dumps(plain) + ").fx.find(x=>x.id===" + json.dumps(fid) + ");f.p.fo='spec';PWR.needKey='';PWZ.visAt=-1e9;const r=pwcWhy();f.p.fo='all';PWZ.visAt=-1e9;return r})()")
    ok(sp == 'display', "Focus 'spec' (the web Ducker's 32 bands) still keeps it awake", sp)
    of = J("(()=>{UI.pwGr=false;PWZ.visAt=-1e9;const r=pwcWhy();delete UI.pwGr;PWZ.visAt=-1e9;return r})()")
    ok(of == 'display', 'UI.pwGr=false: the Ducker keeps it awake as before', of)
    R("stop()"); pg.wait_for_timeout(400)
    R("window.PWT_CAPS={ok:true,devGr:true};PWG.caps=null;PWD.caps=null;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(3000)
    old = J("[pwcWhy(),PWZ.on,PWD.caps]"); R("stop()"); pg.wait_for_timeout(400)
    ok(old[0] == 'display' and not old[1] and old[2] is False, 'an engine without devDuck (0.70): the Ducker keeps it awake', old)
    R("NBE.on=NBE.ready=false;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    n0 = J("PWD.fed"); R("nbMIn({ids:[],t:[],m:[.1,.1,.1,.1,1],playing:true,dr:{" + json.dumps(str(fid)) + ":[2,.5,.5]}})")
    off = J("[PWZ.on,pwcWhy(),PWD.fed," + REAL + "]"); R("stop()")
    ok(not off[0] and off[1] == 'brain' and off[2] == n0 and off[3] == 'running', '421Thalamus off: the web engine runs, nothing is fed', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
