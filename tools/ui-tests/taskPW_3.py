#!/usr/bin/env python3
# for: task PW 3
# API 7 Dec: waits for the rest and the older engine's caps (slow runner)
"""Task PW 3: the displays of Compressor, Limiter, Gate, OTT and Multiband read 421Thalamus. Stand-in engine (its 'caps' says devGr),
   Fractals, the selected track gets a Compressor, Limiter, Gate, OTT and Multiband, the devices panel shown:
   playing with 421Thalamus on, the web engine rests anyway (pwcWhy is not 'display'), no worklet runs; the meter line's "dr" goes into
   each device's own handler (the Limiter's and Gate's histories grow by the windows reported, the Compressor's reduction and input
   peak, OTT's band reductions), so the displays draw; an EQ on the path, UI.pwGr=false or an engine without devGr: it stays awake
   ('display'); 421Thalamus off: as before, nothing fed; meters from the engine still move.
   python3 tools/ui-tests/taskPW_3.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.PWT_CAPS={ok:true,devGr:true};window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve(c==='caps'?window.PWT_CAPS:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
REAL = "Object.getOwnPropertyDescriptor(BaseAudioContext.prototype,'state').get.call(ctx)"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof pwgIn==='function'&&typeof PW_HOOKS.gr==='function'"), 'the block is in the page (pwgIn, PW_HOOKS.gr)')
    plain = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null||/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type)))||S.tracks.find(t=>t.inst)||{}).id")
    ids = J("(()=>{const t=trkById(" + json.dumps(plain) + ");pushUndo();for(const f of t.fx||[])if(/^(comp|limit|ott|mband|duck|gate|eq)$/.test(f.type))f.on=false;const o={};for(const ty of['comp','limit','gate','ott','mband']){const f=mkFx(ty);t.fx.push(f);o[ty]=f.id}selectTrack(" + json.dumps(plain) + ");changed(true);renderFx();return o})()")
    pg.wait_for_timeout(1500)
    R("document.getElementById('fx').style.display='';PWZ.visAt=-1e9")
    sel = "selT=" + json.dumps(plain) + ";PWR.needKey='';S.click=false"
    R("stop();NBE.on=NBE.ready=true;PWG.caps=null;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(4500)
    M = "(()=>{const L=LTP.snd.filter(x=>performance.now()-x.at<2000);const ids=new Set();for(const x of L)for(const i in x.t)ids.add(i);return{live:ids.size,rest:PWZ.on,ctx:" + REAL + ",why:pwcWhy(),caps:PWG.caps,vis:PWZ.vis}})()"
    R("LTP.snd.length=0"); pg.wait_for_timeout(2000); on = J(M)
    for _ in range(8):  # API 7 Dec: on a slow runner the rest and the last worklet reports land a few seconds late
        if on['rest'] and on['ctx'] == 'suspended' and on['live'] == 0: break
        R("LTP.snd.length=0"); pg.wait_for_timeout(1000); on = J(M)
    print('playing, 5 displays shown:', json.dumps(on))
    ok(on['caps'] is True and on['why'] != 'display', 'the five displays no longer keep the web engine awake (caps devGr)', on)
    ok(on['rest'] and on['ctx'] == 'suspended' and on['live'] == 0, 'it rests: suspended, no worklet processor runs', on)
    X = "(()=>{const N=NODES.get(" + json.dumps(plain) + ");return k=>N.fxm.get(k)})()"
    pre = J("(()=>{const x=" + X + ";return[x(" + json.dumps(ids['limit']) + ").H.length,x(" + json.dumps(ids['gate']) + ").H.length]})()")
    dr = {ids['limit']: [3, 2.5, .9, .3], ids['gate']: [2, -12, 1, 1], ids['comp']: [1, -7.5, .8], ids['ott']: [1, -6, -3, -1, .2, .5, .1], ids['mband']: [1, -4, -2, 0, .3, .4, .1]}
    fe = J("(()=>{NBE.on=true;nbMIn({ids:[" + json.dumps(str(plain)) + "],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true,dr:" + json.dumps(dr) + "});const x=" + X + ",L=x(" + json.dumps(ids['limit']) + "),G=x(" + json.dumps(ids['gate']) + "),C=x(" + json.dumps(ids['comp']) + "),O=x(" + json.dumps(ids['ott']) + "),B=x(" + json.dumps(ids['mband']) + ");"
           "const a=new Float32Array(C.an?C.an.fftSize:8);if(C.an)C.an.getFloatTimeDomainData(a);let pk=0;for(const v of a)pk=Math.max(pk,Math.abs(v));"
           "const cnt=(H,k,v)=>{let n=0;for(let i=H.length-1;i>=0&&H[i][k]===v;i--)n++;return n};return{lN:cnt(L.H,'g',.3),gN:cnt(G.H,'lv',-12),lLast:L.H[L.H.length-1],gH:G.H.length,gLast:G.H[G.H.length-1],cRed:C.k&&C.k.reduction,cPk:pk,oRed:O.comps?O.comps.map(c=>c.reduction):null,bRed:B.B?B.B.map(q=>q.comp.reduction):null,gr:PW_HOOKS.gr()}})()")
    print('fed:', json.dumps(fe))
    ok(fe['lN'] == 3 and fe['lLast'] and abs(fe['lLast']['g'] - .3) < 1e-6, 'the Limiter\'s history gets the 3 windows reported, its gain the engine\'s', [fe['lN'], fe['lLast']])
    ok(fe['gN'] == 2 and fe['gLast'] and fe['gLast']['open'] == 1 and fe['gLast']['lv'] == -12, 'the Gate\'s history gets 2 windows, open, level -12 dB', [fe['gN'], fe['gLast']])
    ok(abs((fe['cRed'] or 0) + 7.5) < 1e-6 and abs(fe['cPk'] - .8) < 1e-6, 'the Compressor: reduction -7.5 dB and its input peak 0.8 from the engine', [fe['cRed'], fe['cPk']])
    ok(fe['oRed'] and fe['oRed'][0] < -.5 and fe['bRed'] and fe['bRed'][0] < -.4, 'OTT and Multiband: band reductions from the engine', [fe['oRed'], fe['bRed']])
    ok(fe['gr']['miss'] == 0 and fe['gr']['fed'] >= 8, 'every report found its device (PW_HOOKS.gr)', fe['gr'])
    ok(J("(()=>{const L=PW_HOOKS.levels();return L&&L.n})()") == 1, 'meters from the engine still move (PW_HOOKS.levels)')
    eq = J("(()=>{const t=trkById(" + json.dumps(plain) + ");t.fx.push({id:'pw3_eq',type:'eq',on:true,p:{}});PWR.needKey='';PWZ.visAt=-1e9;const r=pwcWhy();t.fx.pop();PWZ.visAt=-1e9;return r})()")
    ok(eq == 'display', 'an EQ on the path still keeps it awake (PW 3b)', eq)
    of = J("(()=>{UI.pwGr=false;PWZ.visAt=-1e9;const r=pwcWhy();delete UI.pwGr;return r})()")
    ok(of == 'display', 'UI.pwGr=false: the displays keep it awake as before', of)
    R("stop()"); pg.wait_for_timeout(400)
    R("window.PWT_CAPS={ok:true};PWG.caps=null;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(3000)
    for _ in range(10):  # API 7 Dec: wait for the (fake) older engine's caps answer on a slow runner
        if J("PWG.caps") is not None: break
        pg.wait_for_timeout(1000)
    old = J("[pwcWhy(),PWZ.on,PWG.caps]"); R("stop()"); pg.wait_for_timeout(400)
    ok(old[0] == 'display' and not old[1] and old[2] is False, 'an older engine (no devGr): the displays keep it awake', old)
    R("NBE.on=NBE.ready=false;" + sel + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    n0 = J("PWG.fed"); R("nbMIn({ids:[],t:[],m:[.1,.1,.1,.1,1],playing:true,dr:" + json.dumps(dr) + "})")
    off = J("[PWZ.on,pwcWhy(),PWG.fed," + REAL + "]"); R("stop()")
    ok(not off[0] and off[1] == 'brain' and off[2] == n0 and off[3] == 'running', '421Thalamus off: the web engine runs, nothing is fed', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
