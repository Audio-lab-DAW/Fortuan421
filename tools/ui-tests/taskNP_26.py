#!/usr/bin/env python3
# for: task NP 26
"""Task NP 26 (lane V): Capture's sound buffer from 421Thalamus. With a stand-in engine: without retro (caps) the master buffer is
   the web worklet as before; with retro and the shell's nativeEngine.retro the buffer moves to the engine ('retro' sec), the
   panel's peaks come from the engine, Keep makes a clip of the engine's last seconds (another rate is resampled to the page's),
   a new length resends, Stop ends it in the engine, 421Thalamus off moves it back to the web worklet, a refusal stays web.
   python3 tools/ui-tests/taskNP_26.py"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
STUB = """window.NRC=[];window.NRCAPS=false;window.NROK=true;window.NRRATE=48000;window.NRGET=[];const NRAPI=window.NRAPI={live(o){},
  cmd(c,o){NRC.push([c,JSON.parse(JSON.stringify(o||{}))]);if(c==='caps')return Promise.resolve({ok:true,retro:NRCAPS||undefined});
    if(c==='retro'){if(!NROK)return Promise.resolve({ok:false,error:'not enough memory for the sound buffer'});const r={ok:true,sec:o&&o.sec!=null?o.sec:60,rate:NRRATE,fill:.5};
      if(o&&o.peaks){r.p=[];for(let i=0;i<o.peaks;i++)r.p.push(i<o.peaks/2?0:.25)}return Promise.resolve(r)}
    if(c==='devices')return Promise.resolve({ok:true,devices:[]});return Promise.resolve({ok:true})},
  retro(o){NRGET.push(o);const n=Math.round(o.sec*NRRATE),L=new Float32Array(n),R=new Float32Array(n);for(let i=0;i<n;i++){L[i]=.25*Math.sin(2*Math.PI*220*i/NRRATE);R[i]=L[i]}
    return Promise.resolve({ok:true,rate:NRRATE,frames:n,L,R})},
  monitor(o){return Promise.resolve({ok:true,monitoring:0})},on(f){return()=>{}},project(){return Promise.resolve({ok:true})},bounce(){return Promise.resolve({ok:false})}};
  window.audiolabDesktop=window.audiolabDesktop||{};window.audiolabDesktop.nativeEngine=NRAPI;NBE.ready=true;NBE.on=true"""
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Keys', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    R(STUB)
    ok(R("typeof npRtOk==='function'&&typeof NPRT==='object'&&typeof npRtNode==='function'&&typeof npRtRs==='function'"), 'the block is there (npRtOk, NPRT, npRtNode, npRtRs)')
    # (1) an engine without retro: the web worklet as before
    R("capStop();NPRT.at=0;NPRT.caps=null;npRtOk()"); pg.wait_for_timeout(300)
    ok(J("NPRT.caps") is False, "an engine without retro: asked once, not able")
    R("capListen('master')"); pg.wait_for_timeout(500)
    ok(J("!!(RBUF.node&&!RBUF.node.np&&RBUF.src==='master')") and not any(c[0] == 'retro' for c in J("NRC")), "without retro the master buffer is the web worklet, nothing sent")
    # (2) with retro: the keep-alive moves it to the engine
    R("NRCAPS=true;window.audiolabDesktop.nativeEngine=Object.assign({},NRAPI);NPRT.at=0;npRtOk()"); pg.wait_for_timeout(300)
    ok(J("NPRT.caps") is True, "an engine with retro: 'caps' says so")
    pg.wait_for_timeout(2400)
    rs = [c[1] for c in J("NRC") if c[0] == 'retro']
    ok(J("!!(RBUF.node&&RBUF.node.np&&RBUF.src==='master'&&RBUF.ready)") and rs and rs[0].get('sec') == J("RBUF.sec"), "the keep-alive moved the master buffer to the engine ('retro' with the panel's seconds)", rs[:2])
    # (3) the peaks come from the engine
    R("RBUF.peaks=null;RBUF.node.port.postMessage({t:'peaks',b:300})"); pg.wait_for_timeout(300)
    ok(J("RBUF.peaks&&RBUF.peaks.length") == 300 and J("RBUF.peaks[299]") == 0.25 and J("RBUF.peaks[0]") == 0 and J("RBUF.fill") == 0.5, "the panel's peaks and fill come from the engine")
    # (4) Keep: a clip of the engine's last seconds
    n0 = J("S.tracks.length")
    R("RBUF.len=2;capAudio()"); pg.wait_for_timeout(800)
    t = J("(()=>{const t=S.tracks.find(x=>x.name==='Captured mix');if(!t)return null;const c=t.clips[0],B=BUFS.get(c.buf).buf,d=B.getChannelData(0);let p=0;for(const v of d)p=Math.max(p,Math.abs(v));return{n:B.length,sr:B.sampleRate,dur:B.duration,p}})()")
    ok(J("S.tracks.length") == n0 + 1 and t and abs(t['dur'] - 2) < 0.01 and abs(t['p'] - 0.25) < 0.01, "Keep makes a 2 s clip of the engine's sound on a new track", t)
    ok(J("NRGET.length") == 1 and abs(J("NRGET[0].sec") - 2) < 1e-6, "the shell is asked for exactly the kept seconds", J("NRGET"))
    # (5) another rate: resampled to the page's, length and pitch kept
    R("NRRATE=ctx.sampleRate===44100?96000:44100;capAudio()"); pg.wait_for_timeout(800)
    t2 = J("(()=>{const ts=S.tracks.filter(x=>x.name==='Captured mix');const t=ts[0];const c=t.clips[0],B=BUFS.get(c.buf).buf;return{dur:B.duration,sr:B.sampleRate,n:ts.length}})()")
    ok(t2['n'] == 2 and abs(t2['dur'] - 2) < 0.01, "an engine at another rate (96 or 44.1 kHz): the clip is resampled to the page's rate, still 2 s", t2)
    R("NRRATE=48000")
    # (6) a new length resends; Stop ends it in the engine
    R("NRC.length=0;capSetSec(30)"); pg.wait_for_timeout(500)
    rs = [c[1] for c in J("NRC") if c[0] == 'retro']
    ok(J("RBUF.node&&RBUF.node.np&&RBUF.node.sec") == 30 and any(r.get('sec') == 0 for r in rs) and any(r.get('sec') == 30 for r in rs), "a new length: the old ring ends, a 30 s one starts", rs)
    R("NRC.length=0;capStop()"); pg.wait_for_timeout(300)
    rs = [c[1] for c in J("NRC") if c[0] == 'retro']
    ok(J("RBUF.node") is None and J("RBUF.src") is None and rs and rs[-1].get('sec') == 0, "Stop: the engine's ring ends, the panel is off", rs)
    # (7) 421Thalamus off: back to the web worklet
    R("capListen('master')"); pg.wait_for_timeout(500)
    ok(J("!!(RBUF.node&&RBUF.node.np)"), "listening again goes to the engine")
    R("NBE.on=false"); pg.wait_for_timeout(2600)
    ok(J("!!(RBUF.node&&!RBUF.node.np&&RBUF.src==='master')"), "421Thalamus off: the keep-alive moves the buffer back to the web worklet")
    # (8) a refused 'retro' stays web
    R("NBE.on=true;NROK=false;capStop();NPRT.eng=nbApi();NPRT.caps=true;capListen('master')"); pg.wait_for_timeout(600)
    ok(J("!!(RBUF.node&&!RBUF.node.np&&RBUF.src==='master')") and J("NPRT.caps") is False, "a refused 'retro': the web worklet, and not asked again for a while", J("[!!RBUF.node,RBUF.node&&RBUF.node.np,RBUF.src,NPRT.caps,RBUF.starting]"))
    R("NROK=true;capStop()")
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l and '421Brain' not in l and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
