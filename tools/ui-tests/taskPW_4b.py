#!/usr/bin/env python3
# for: task PW 4b
"""Task PW 4b: automation 421Brain plays costs the page only the moving knobs. Stand-in 421Brain, Fractals with three lanes
   (a volume, a pan, an effect's knob): playing, the values still follow their lanes, no changed() and no 'params' from the knob
   check, only controls whose value moved are repainted, paApply much cheaper; Stop catches up once (changed); a lane 421Brain
   misses, UI.pwAuto=false and 421Brain off go the old way.
   python3 tools/ui-tests/taskPW_4b.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.__pwP=[];window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){if(c==='params')__pwP.push(o&&o.list);return Promise.resolve({ok:true,lanes:3})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
LANES = """(()=>{const T=S.tracks.filter(t=>t.kind!=='master'&&t.kind!=='group'&&t.kind!=='return');S.pauto=S.pauto||{};
  const a=T[1],c=T[2];S.pauto['t:'+a.id+':vol']=[{b:0,v:.2},{b:64,v:.9}];S.pauto['t:'+c.id+':pan']=[{b:0,v:0},{b:64,v:1}];
  const f=T.map(t=>(t.fx||[]).find(m=>m&&m.type&&FXDEF[m.type]&&FXDEF[m.type].p&&m.on!==false&&m.type!=='vst3')).find(Boolean);
  const t=T.find(t=>(t.fx||[]).includes(f)),k=Object.keys(FXDEF[f.type].p).find(k=>typeof f.p[k]==='number');S.pauto['f:'+t.id+':'+f.id+':'+k]=[{b:0,v:0},{b:64,v:1}];
  changed(true);return['t:'+a.id+':vol','t:'+c.id+':pan','f:'+t.id+':'+f.id+':'+k]})()"""
WRAP = """window.__m={pa:0,ms:0,ch:0,sg:0};{const f=paApply;paApply=function(){const t=performance.now();__m.pa++;const r=f.apply(this,arguments);__m.ms+=performance.now()-t;return r}}
  {const f=changed;changed=function(){__m.ch++;return f.apply(this,arguments)}}{const f=syncGraph;syncGraph=function(){__m.sg++;return f.apply(this,arguments)}}"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB)
    ok(R("typeof pwauOn==='function'&&typeof PWAU==='object'&&typeof PW_HOOKS.auto==='function'"), 'the block is in the page (pwauOn, PWAU, PW_HOOKS.auto)')
    ids = J(LANES)
    pg.evaluate("()=>AudioLab.run('nbSet(true)')"); pg.wait_for_timeout(1500)
    R(WRAP)
    def run(sec=3.0, pre=''):
        R(pre + "pos=0;start()"); pg.wait_for_timeout(1500)
        R("for(const k in __m)__m[k]=0;__pwP.length=0;window.__h0=PWKN.heal;window.__f0=PWAU.fast;window.__s0=PWAU.slow")
        pg.wait_for_timeout(int(sec * 1000))
        r = J("Object.assign({},__m,{params:__pwP.length,heal:PWKN.heal-__h0,fast:PWAU.fast-__f0,slow:PWAU.slow-__s0,on:pwauOn(),lanes:PWAU.ids.size})")
        r['ms'] = round(r['ms'] / sec, 1)
        r['follow'] = J("(()=>{const b=curDisp();let w=0;for(const id of " + json.dumps(ids) + "){const e=PAREG.get(id);if(!e)return -1;w=Math.max(w,Math.abs(e.spec.n(e.get())-envAt(S.pauto[id],b,.5)))}return Math.round(w*1000)/1000})()")
        return r
    on = run()
    print('421Brain on, PW 4b:', json.dumps(on))
    ok(on['on'] and on['lanes'] == 3, '421Brain plays all three lanes itself', on)
    ok(on['fast'] >= 40 and on['ch'] == 0, 'playing: the values move without a changed()', on)
    ok(0 <= on['follow'] < .05, 'the values still follow their lanes (knobs and song as before)', on['follow'])
    ok(on['params'] <= 4 and on['heal'] == 0, "no 'params' from the knob check for automated values (only 421Brain's idle resync)", on)
    st = J("(()=>{const c=__m.ch,g=PWAU.flush;stop();PAT=0;paTick(performance.now());return[__m.ch-c,PWAU.flush-g,PWAU.stale]})()")
    ok(st[0] >= 1 and st[1] == 1 and st[2] is False, 'Stop: one changed() catches the web engine and the save up', st)
    pg.wait_for_timeout(600)
    old = run(pre="UI.pwAuto=false;")
    R("stop()"); pg.wait_for_timeout(500); R("delete UI.pwAuto")
    print('421Brain on, UI.pwAuto=false:', json.dumps(old))
    ok(old['fast'] == 0 and old['ch'] >= 40 and old['params'] >= 20, 'UI.pwAuto=false: the old way (changed and params every tick)', old)
    ok(on['ms'] < old['ms'] * .6, 'paApply costs much less (ms a second)', [on['ms'], old['ms']])
    pl = J("(()=>{const L=" + json.dumps(ids) + ".map(i=>i.split(':')[1]);return(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!L.includes(String(t.id))&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null))||{id:null}).id})()")
    rs = run(pre="document.getElementById('fx').style.display='none';PWZ.visAt=-1e9;S.click=false;selT=" + json.dumps(pl) + ";PWR.needKey='';")
    rs['rest'] = J("PWZ.on"); rs['why'] = J("pwcWhy()"); R("stop()"); pg.wait_for_timeout(500); R("document.getElementById('fx').style.display='';PWZ.visAt=-1e9")
    print('resting:', json.dumps(rs))
    ok(rs['rest'] and rs['fast'] >= 40 and rs['sg'] == 0 and rs['ch'] == 0 and 0 <= rs['follow'] < .05, 'the web engine resting: no web graph sync at all, the values still follow', rs)
    ms = run(pre="NBA.miss=['x'];")
    R("stop()"); pg.wait_for_timeout(500); R("NBA.miss=[]")
    ok(ms['fast'] == 0 and ms['ch'] >= 40, 'a lane 421Brain reports missing: the old way', ms)
    R("UI.pwAuto=false"); pg.wait_for_timeout(100); R("delete UI.pwAuto")
    pg.evaluate("()=>AudioLab.run('nbSet(false)')"); pg.wait_for_timeout(800)
    off = run()
    R("stop()"); pg.wait_for_timeout(300)
    ok(not off['on'] and off['fast'] == 0 and off['ch'] >= 40 and 0 <= off['follow'] < .05, '421Brain off: as before', off)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
