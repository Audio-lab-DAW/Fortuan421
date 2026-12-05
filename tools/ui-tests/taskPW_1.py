#!/usr/bin/env python3
# for: task PW 1
"""Task PW 1: the web engine rests while 421Brain plays. With a stand-in 421Brain and the Fractals song playing in the web
   engine (muted, as in the app): 421Brain off, every track is scheduled; on, only the selected track and what flows into it
   (a return's senders, a group's members, sidechain keys) get notes and clip chains, so far fewer notes and audio nodes are made;
   the master selected or UI.pwRest=false: everything as before; off again: everything back; the click stays; meters from the
   engine still move. Prints the before and after numbers.
   python3 tools/ui-tests/taskPW_1.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){return Promise.resolve({ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
COUNT = """(()=>{if(window.PWC)return;const C=window.PWC={notes:0,nodes:0,ms:0,calls:0};const P=BaseAudioContext.prototype;
  for(const m of['createGain','createBiquadFilter','createOscillator','createBufferSource','createStereoPanner','createWaveShaper','createConstantSource']){const o=P[m];P[m]=function(){C.nodes++;return o.apply(this,arguments)}}
  const s0=synthB;synthB=function(){C.notes++;return s0.apply(this,arguments)};const sc=schedule;schedule=function(){const t=performance.now();try{return sc.apply(this,arguments)}finally{C.ms+=performance.now()-t;C.calls++}}})()"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()"); R(COUNT)
    ok(R("typeof pwNeed==='function'&&typeof PW_HOOKS==='object'&&typeof PW_HOOKS.levels!=='undefined'"), 'the blocks are in the page (pwNeed, PW_HOOKS.levels)')
    plain = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null)&&t.clips.some(c=>c.notes&&c.notes.length>8))||{}).id")
    ret = J("(S.tracks.find(t=>t.kind==='return'&&S.tracks.some(x=>x.sends&&+x.sends[t.id]>0))||{}).id")
    ok(plain is not None, 'the song has a plain instrument track', plain)
    def run(setup, sec=4.0):
        R("stop();PWC.notes=PWC.nodes=PWC.ms=PWC.calls=0;PWR.skip=PWR.kept=0;PWR.needKey='';" + setup + ";pos=8*4;start()")
        pg.wait_for_timeout(int(sec * 1000)); r = J("Object.assign({},PWC,{st:pwStat()})"); R("stop()"); pg.wait_for_timeout(300); return r
    off0 = run("NBE.on=NBE.ready=false;selT=" + json.dumps(plain))
    pre = run("NBE.on=NBE.ready=true;UI.pwRest=false;selT=" + json.dumps(plain)); R("delete UI.pwRest")
    on = run("NBE.on=NBE.ready=true;selT=" + json.dumps(plain))
    off = run("NBE.on=NBE.ready=false;selT=" + json.dumps(plain))
    print('421Brain on, before PW 1 (pwRest off):', json.dumps({k: pre[k] for k in ('notes', 'nodes', 'ms', 'calls')}), json.dumps(pre['st']))
    print('421Brain off (web engine plays all):', json.dumps({k: off[k] for k in ('notes', 'nodes', 'ms', 'calls')}), json.dumps(off['st']))
    print('421Brain on  (web engine rests)    :', json.dumps({k: on[k] for k in ('notes', 'nodes', 'ms', 'calls')}), json.dumps(on['st']))
    ok(off['st']['skipped'] == 0 and off['notes'] > 0, '421Brain off: every track scheduled', off['st']['skipped'])
    ok(on['st']['skipped'] > 0 and on['st']['need'] == [str(plain)], '421Brain on: only the selected track stays in the web engine', on['st']['need'])
    ok(on['notes'] < pre['notes'] * 0.5 and on['nodes'] < pre['nodes'] * 0.5 and on['ms'] < pre['ms'], 'far fewer notes and audio nodes made, less scheduler time', [pre['notes'], on['notes'], pre['nodes'], on['nodes'], round(pre['ms'], 1), round(on['ms'], 1)])
    m = run("NBE.on=NBE.ready=true;selT='__m'", 2.0)
    ok(m['st']['skipped'] == 0 and m['st']['need'] is None, 'the master selected: everything stays (its displays read the web engine)')
    u = run("NBE.on=NBE.ready=true;UI.pwRest=false;selT=" + json.dumps(plain), 2.0)
    ok(u['st']['skipped'] == 0, 'UI.pwRest=false: everything as before'); R("delete UI.pwRest")
    if ret is not None:
        need = J("(PWR.needKey='',NBE.on=NBE.ready=true,selT=" + json.dumps(ret) + ",[...pwNeed()])")
        snd = J("S.tracks.filter(x=>x.sends&&+x.sends[" + json.dumps(ret) + "]>0).map(x=>String(x.id))")
        ok(all(s in need for s in snd) and str(ret) in need, 'a return selected: its senders stay too', [need, snd])
    g = J("(()=>{const t=S.tracks.find(x=>(x.fx||[]).some(f=>f.on&&f.p&&f.p.src!=null));if(!t)return null;PWR.needKey='';selT=t.id;const f=t.fx.find(f=>f.on&&f.p&&f.p.src!=null);return[[...pwNeed()],String(f.p.src)]})()")
    if g: ok(g[1] in g[0], "a track with a sidechain selected: its key track stays", g)
    back = run("NBE.on=NBE.ready=false;selT=" + json.dumps(plain), 2.0)
    ok(back['st']['skipped'] == 0 and back['notes'] > 0, '421Brain off again: everything back')
    R("window.PWK={o:clickSound,n:0};clickSound=function(){PWK.n++;return PWK.o.apply(this,arguments)};S.click=true;UI.clickPlay=true;NBE.on=NBE.ready=true;stop();pos=0;start()")
    pg.wait_for_timeout(1500); ck = J("(stop(),clickSound=PWK.o,S.click=false,NBE.on=NBE.ready=false,PWK.n)")
    ok(ck > 0, 'the click stays in the web engine while 421Brain plays', ck)
    lv = J("(()=>{NBE.on=true;nbMIn({ids:['" + str(plain) + "'],t:[.5,.4,.3,.2,1],m:[.6,.5,.4,.3,1],playing:true});const L=PW_HOOKS.levels();NBE.on=false;return[nbMLive?1:0,L&&L.n,L&&Array.from(L.v.slice(0,5)).map(x=>Math.round(x*100)/100),L&&L.id(" + json.dumps(str(plain)) + ")]})()")
    ok(lv[1] == 1 and lv[2] == [0.5, 0.4, 0.3, 0.2, 1] and lv[3] == 0, "meters from the engine move and land in PW_HOOKS.levels' one shared buffer", lv)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
