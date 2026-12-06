#!/usr/bin/env python3
# for: task EQS S2
"""Task EQS S2: the Pro EQ's spectrum in motion. Stand-in engine (caps eqSpec), Fractals, a Pro EQ (Post) on the selected track:
   reports from 421Thalamus put the peak at its point; between reports the picture glides (several steps, not one jump); after the
   reports stop it falls evenly at the Speed's rate (Medium about 28 dB a second, Very fast faster); then it rests (nothing drawn,
   nothing computed, the frame scheduler is not kept busy); Tilt and Range move the picture; Freeze keeps the peak line; the hover
   read-out names the peak (Hz, note, dBFS); 421Thalamus off: the web analysers feed the same motion; no console errors.
   python3 tools/ui-tests/taskEQS_2.py [index.html] [out dir]"""
import sys, os, json, base64, math
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.EQSTUB={caps:{ok:true,devGr:true,devDuck:true,eqSpec:true},asks:[]};window.audiolabDesktop=window.audiolabDesktop||{};
  window.audiolabDesktop.nativeEngine={live(o){},project(){return Promise.resolve({ok:true})},cmd(c,o){if(c==='eqspec')EQSTUB.asks.push(o);return Promise.resolve(c==='caps'?EQSTUB.caps:{ok:true})},on(f){return()=>{}},start(){return Promise.resolve({ok:true})},stop(){return Promise.resolve({ok:true})}}"""
P = 200
def pt(hz): return round(math.log(hz / 10) / (math.log(2200) / (P - 1)))
def curve(peak_hz, peak_db=-12, floor=-110):
    k = pt(peak_hz); out = bytearray()
    for i in range(P):
        db = peak_db - 6 * abs(i - k) if abs(i - k) < 8 else floor
        out.append(max(0, min(255, round((12 - db) * 2))))
    return base64.b64encode(bytes(out)).decode()
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    R("openDemoFractals()"); pg.wait_for_function("()=>AudioLab.run('S.tracks.length')>8", timeout=120000); pg.wait_for_timeout(2500)
    R(STUB); R("ensureCtx();ctx.resume()")
    ok(R("typeof eqsSpec==='function'&&typeof eqsHover==='function'&&typeof EQS_HOOKS.motion==='function'"), 'the block is in the page (eqsSpec, eqsHover, EQS_HOOKS.motion)')
    tid = J("(S.tracks.find(t=>t.inst&&t.kind!=='group'&&t.kind!=='return'&&!(t.fx||[]).some(f=>f.p&&f.p.src!=null))||S.tracks.find(t=>t.inst)||{}).id")
    fid = J("(()=>{const t=trkById(" + json.dumps(tid) + ");pushUndo();const f=mkFx('eq');f.p.an='post';t.fx.unshift(f);selectTrack(" + json.dumps(tid) + ");changed(true);renderFx();return f.id})()")
    F = "trkById(" + json.dumps(tid) + ").fx.find(x=>x.id===" + json.dumps(fid) + ")"
    S = "EQS2.st.get(" + json.dumps(str(fid)) + ")"
    pg.wait_for_timeout(1000); R("document.getElementById('fx').style.display=''")
    DRAW = "(()=>{const f=" + F + ",c=document.createElement('canvas');c.width=600;c.height=200;vizEQ2(c.getContext('2d'),600,200,f,vizInst(f));return 1})()"
    def val(hz): return J("(()=>{const s=" + S + ";return s?Math.round(s.post.D[" + str(pt(hz)) + "]*10)/10:null})()")
    def feed(hz, n=1, gap=33, fl=-110):
        for k in range(n):
            R("nbMIn({ids:[],t:[],m:[.2,.2,.1,.1,1],playing:true,eqs:{" + json.dumps(str(fid)) + ":[" + json.dumps(curve(hz, floor=fl)) + "]}})"); R(DRAW); pg.wait_for_timeout(gap)
    R("stop();NBE.on=NBE.ready=true;EQSN.caps=null;selT=" + json.dumps(tid) + ";S.click=false"); R(DRAW); pg.wait_for_timeout(300); R(DRAW)
    ok(J("EQSN.caps") is True and J("!!" + S), 'a shown Pro EQ gets its motion state', J("EQS_HOOKS.motion()"))
    feed(1000, 10)
    v1k, v100 = val(1000), val(100)
    ok(v1k is not None and -22 < v1k < -8 and v100 < -100, 'the report puts the peak at 1 kHz at about its level', [v1k, v100])
    # the glide: one new report at 100 Hz (Slow, so the steps are easy to see), sampled inside the page every ~20 ms
    R("(" + F + ").p.eqs={sp:'s'}")
    steps = J("(()=>{const f=" + F + ",c=document.createElement('canvas');c.width=300;c.height=100;const g=c.getContext('2d'),s=" + S + ",o=[];"
              "nbMIn({ids:[],t:[],m:[.2,.2,.1,.1,1],playing:true,eqs:{" + json.dumps(str(fid)) + ":[" + json.dumps(curve(100)) + "]}});"
              "for(let k=0;k<10;k++){const t=performance.now();while(performance.now()-t<18){}vizEQ2(g,300,100,f,vizInst(f));o.push(Math.round(s.post.D[" + str(pt(100)) + "]*10)/10)}return o})()")
    mid = [x for x in steps if -80 < x < -20]
    print('glide at 100 Hz:', steps)
    ok(len(set(mid)) >= 2 and steps[-1] > -25, 'between two reports the picture glides (several steps, no single jump)', steps)
    R("(" + F + ").p.eqs={}")
    # the fall: no more reports; Medium falls about 28 dB a second, evenly
    feed(1000, 4)
    a0 = val(1000); t0 = J("performance.now()")
    for k in range(8): pg.wait_for_timeout(60); R(DRAW)
    a1 = val(1000); t1 = J("performance.now()")
    rate = (a0 - a1) / ((t1 - t0) / 1000)
    ok(15 < rate < 40, 'after the reports stop it falls evenly at the Speed (Medium about 28 dB a second)', [a0, a1, round(rate, 1)])
    R("(" + F + ").p.eqs={sp:'v'}"); feed(1000, 4); a0 = val(1000); t0 = J("performance.now()")
    # task QA 27: the same window as Medium (8 x 60 ms): the picture holds a report for 350 ms (eqsSpec's 'fresh'), so a
    # 200 ms window fell only when the machine was slow enough to pass 350 ms; both rates now include the same hold
    for k in range(8): pg.wait_for_timeout(60); R(DRAW)
    a1 = val(1000); t1 = J("performance.now()"); rate2 = (a0 - a1) / ((t1 - t0) / 1000)
    ok(rate2 > rate * 2, 'Very fast falls faster', [round(rate, 1), round(rate2, 1)])
    # rests: after it has fallen nothing is drawn or computed and frames are not kept busy
    for k in range(6): pg.wait_for_timeout(250); R(DRAW)
    c0 = J("EQS2.calc"); R(DRAW); R(DRAW); c1 = J("EQS2.calc")
    st = J("(()=>{const s=" + S + ";return{vis:s.vis,mv:s.mv,busy:PX_HOOKS.busy.some(f=>f(performance.now()))}})()")
    ok(not st['vis'] and not st['mv'] and c1 == c0 and not st['busy'], 'stopped: it rests (nothing drawn or computed, frames not kept busy)', [st, c0, c1])
    # Tilt and Range move the picture; Freeze keeps the peak line
    def pic(eqs):
        R("(" + F + ").p.eqs=" + json.dumps(eqs)); feed(1000, 3, 20, -40)
        return J("(()=>{const f=" + F + ",c=document.createElement('canvas');c.width=600;c.height=200;const g=c.getContext('2d');vizEQ2(g,600,200,f,vizInst(f));const d=g.getImageData(0,0,600,200).data,x=Math.round(fX(3000,600));for(let y=0;y<200;y++){const i=(y*600+x)*4;if(d[i+2]-d[i]>70&&d[i+2]>150)return y}return 200})()")
    y0, y6, y60, y120 = pic({'tilt': 0}), pic({'tilt': 6}), pic({'tilt': 4.5, 'rng': 60}), pic({'tilt': 4.5, 'rng': 120})
    ok(y6 < y0 and y60 != y120, 'Tilt lifts the treble, Range changes the scale', [y0, y6, y60, y120])
    R("(" + F + ").p.eqs={pk:'freeze'}"); feed(1000, 4)
    for k in range(6): pg.wait_for_timeout(200); R(DRAW)
    fz = J("(()=>{const s=" + S + ";return{K:s.post.K[" + str(pt(1000)) + "],D:s.post.D[" + str(pt(1000)) + "]}})()")
    ok(fz['K'] > -30 and fz['D'] < fz['K'] - 10, 'Freeze keeps the peak line while the spectrum falls', fz)
    # the hover read-out
    R("(" + F + ").p.eqs={}"); feed(1000, 4, 20)
    txt = J("(()=>{const f=" + F + ",c=document.createElement('canvas');c.width=600;c.height=200;const g=c.getContext('2d'),T=[];g.fillText=function(t){T.push(String(t));return CanvasRenderingContext2D.prototype.fillText.apply(this,arguments)};EQH.set(f,{band:null,mx:fX(1000,600)});vizEQ2(g,600,200,f,vizInst(f));EQH.set(f,{});return T.filter(t=>/dBFS/.test(t)&&/Hz/.test(t))})()")
    ok(txt and any('kHz' in t or 'Hz' in t for t in txt) and any(n in txt[0] for n in ['B5', 'C6']), 'hover: the peak under the pointer (Hz, note, dBFS)', txt)
    # 421Thalamus off: the web analysers feed the same motion
    R("NBE.on=NBE.ready=false;selT=" + json.dumps(tid) + ";pos=8*4;start()"); pg.wait_for_timeout(2500)
    for k in range(3): R(DRAW); pg.wait_for_timeout(40)
    web = J("(()=>{const s=" + S + ";let m=-999;for(const v of s.post.D)m=Math.max(m,v);return{src:s.src,max:m}})()")
    R("stop()")
    ok(web['src'] == 'web' and web['max'] > -150, '421Thalamus off: the web analysers feed the motion', web)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
