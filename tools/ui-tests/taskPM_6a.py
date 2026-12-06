#!/usr/bin/env python3
"""Task PM 6a: INS.fft / INS.fftB reuse an analyser's bins while its AudioContext stands still (pm6aSame). Pins: a running context
   always reads; a suspended one reads once and then keeps the bins, which equal what Chromium returns (bit for bit, float and byte);
   UI.pm6a=false reads every time; a changed analyser setting reads again; the master's 421Thalamus samples are never kept by it;
   the Map strip's meters move while playing and settle once stopped (nothing draws at rest).
   python3 tools/ui-tests/taskPM_6a.py [index.html]"""
import sys, os
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F25a.py'), encoding='utf-8').read()
head = src[:src.index('# for: task FT-F25a')]
exec(compile(head, 'taskFT_F25a_head', 'exec'))
# for: task PM
SETUP = r"""(()=>{const c=new AudioContext(),o=c.createOscillator(),an=c.createAnalyser();an.fftSize=2048;o.frequency.value=440;o.connect(an);o.start();window.__pm6={c,an};
 setTimeout(()=>c.suspend().then(()=>{window.__pm6.ok=1}),400);return 1})()"""
STEP = r"""(()=>{const{c,an}=window.__pm6,n=an.frequencyBinCount,eqF=(a,b)=>a.length===b.length&&a.every((v,i)=>Object.is(v,b[i]));
 const nx=()=>{an._insFt=-1e9;an._insBt=-1e9};/* the next INS read is a new frame */
 const s0=PM6A.same;nx();const A=INS.fft(an).slice();nx();const B=INS.fft(an).slice();const same1=PM6A.same-s0;const ref=new Float32Array(n);an.getFloatFrequencyData(ref);
 nx();const bA=INS.fftB(an).slice();nx();const bB=INS.fftB(an).slice();const rb=new Uint8Array(n);an.getByteFrequencyData(rb);
 UI.pm6a=false;const s2=PM6A.same;nx();INS.fft(an);const off=PM6A.same-s2;UI.pm6a=undefined;
 const s3=PM6A.same;an.smoothingTimeConstant=.5;nx();INS.fft(an);const chg=PM6A.same-s3;
 return[same1,eqF(A,ref)&&eqF(B,ref),c.state,eqF(bA,rb)&&eqF(bB,rb),off,chg,A.some(v=>v>-200)]})()"""
with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    ok(R("typeof pm6aSame==='function'&&typeof PM6A==='object'"), 'PM 6a exists')
    R("(()=>{try{ctx&&ctx.resume&&ctx.resume()}catch(e){}return 1})()"); pg.wait_for_timeout(500)
    ok(R("(()=>{if(!ctx||ctx.state!=='running')return'skip';const an=ctx.createAnalyser();const r=[pm6aSame(an,'_pmF'),pm6aSame(an,'_pmF')];return r[0]===false&&r[1]===false})()") in (True, 'skip'), 'running context: always read')
    R(SETUP); pg.wait_for_function("()=>window.__pm6&&window.__pm6.ok", timeout=10000)
    r = R(STEP)
    ok(r[2] == 'suspended' and r[0] >= 1, 'suspended context: read once, then kept', r)
    ok(r[1] is True and r[6] is True, 'kept float bins = what Chromium returns, bit for bit (a sounding tone)', r)
    ok(r[3] is True, 'kept byte bins = what Chromium returns', r)
    ok(r[4] == 0, 'UI.pm6a=false: read every time', r)
    ok(r[5] == 0, 'changed smoothing: read again', r)
    ok(R("(()=>{const an=ctx.createAnalyser();const s=nbMUse;nbMUse=()=>({id:'@m',c:-1});const x=[pm6aSame(an,'_pmF'),pm6aSame(an,'_pmF')];nbMUse=s;return x[0]===false&&x[1]===false})()"), "the master's 421Thalamus samples: never kept by it")
    R("(()=>{if(!play.on)document.getElementById('bPlay')?.click();return 1})()"); pg.wait_for_timeout(1500)
    n0 = R("INS.nfft"); d0 = R("PM1B.draws+PM5B.draws"); pg.wait_for_timeout(2500)
    ok(R("INS.nfft") > n0, 'playing: the spectra read (meters move)', R("INS.nfft") - n0)
    R("(()=>{if(play.on)document.getElementById('bPlay')?.click();return 1})()")
    R("(()=>{try{window.__pm6.c.close()}catch(e){}return 1})()"); pg.wait_for_timeout(45000); d1 = R("PM1B.draws"); pg.wait_for_timeout(2500)
    ok(R("PM1B.draws") == d1, 'stopped: the strip comes to rest (nothing draws)', R("PM1B.draws") - d1)
    ok(not [l for l in logs if 'pageerror' in l], 'no page errors', logs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL))); sys.exit(1 if FAIL else 0)
