#!/usr/bin/env python3
# for: task SNG1
"""Task SNG1 (Sing to notes on the Cortex Live tracker): a fake microphone sings a melody with scoops, vibrato and legato
   (tools/sing/make_wav.js); Record writes it into an open clip; the written notes must be the sung ones.
   python3 tools/ui-tests/taskSNG1.py [index.html] [out dir]"""
import sys, os, json, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
TMP = tempfile.mkdtemp(); WAV = os.path.join(TMP, 'sung.wav')
subprocess.check_call(['node', os.path.join(HERE, '..', 'sing', 'make_wav.js'), WAV, 'mid vibrato', '0'])
REF = json.load(open(WAV.replace('.wav', '.json')))
ARGS[:] = list(ARGS) + ['--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--use-file-for-fake-audio-capture=' + WAV]
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    ok(R("typeof sngCore==='function'&&typeof FT_HOOKS.sing==='object'"), 'sngCore and FT_HOOKS.sing exist')
    # unit: the tracker reads a 220 Hz tone as A3 (57) within a few cents, two periods + one frame after it starts
    r = J("(()=>{const K=sngCore(),Rr=K.mkRs(48000),T=K.mkTrk(true);let first=-1,m=0,i=0;const out=y=>{if(K.trkPush(T,y)&&T.voiced){m=K.midi(T.f0);if(first<0)first=i}};for(i=0;i<48000*0.3;i++){const x=i<4800?0:.3*Math.sin(2*Math.PI*220*i/48000);K.rsPush(Rr,x,out)}return{m,d:(first-4800)/48}})()")
    ok(abs(r['m'] - 57) < 0.05 and r['d'] < 16, 'a 220 Hz tone reads 57 within 5 cents, found within 16 ms', r)
    R("(()=>{S.bpm=120;const t=S.tracks.find(t=>t.kind==='inst'&&!(t.inst&&t.inst.preset==='drums'))||S.tracks.find(t=>t.kind==='inst');window.__t=t;const c=mkClip({start:0,len:32,name:'Sing',notes:[]});t.clips.push(c);window.__c=c;openPR(t,c);UI.ftvc={mode:'notes',key:'free',resp:'balanced',quant:0,takes:'rep'}})()")
    pg.wait_for_timeout(600)
    pg.click('#prVc'); pg.wait_for_timeout(300)
    # the fake microphone loops its file; record one whole pass from when its first note is heard
    R("FTVC.trace.length=0"); pg.click('.ftvc [data-a=listen]'); pg.wait_for_timeout(400)
    pg.wait_for_function("()=>AudioLab.run('FTVC.trace.some(x=>x[1]>0)')", timeout=20000)
    # wait for the silence after the last note, then record a full pass
    pg.wait_for_function("()=>AudioLab.run('FTVC.trace.length>40&&FTVC.trace.slice(-40).every(x=>x[1]===0)')", timeout=20000)
    pg.click('.ftvc [data-a=rec]'); pg.wait_for_timeout(int((REF[-1]['t1'] + 1.2) * 1000))
    if R("FTVC.rec"): pg.click('.ftvc [data-a=rec]')
    pg.wait_for_timeout(400)
    ns = J("__c.notes.slice().sort((a,b)=>a.s-b.s).map(n=>({p:n.p,s:n.s,l:n.l}))")
    # the fake microphone starts its file again after the last note: only the first pass counts
    ns = ns[:len(REF)]
    got, want = [n['p'] for n in ns], [n['p'] for n in REF]
    ok(got == want, 'the written notes are the sung melody (%d notes)' % len(want), {'got': got, 'want': want})
    if len(ns) == len(REF):
        d0 = ns[0]['s'] - REF[0]['t0'] * 2
        errs = [abs((n['s'] - d0) - g['t0'] * 2) for n, g in zip(ns, REF)]
        ok(max(errs) < 0.15, 'every note starts where it was sung (within 75 ms of the first one)', [round(e,3) for e in errs])
    ok(R("FTVC.rec") == False, 'Record stops')
    pg.screenshot(path=os.path.join(OUT, 'sng1_notes.png'))
    pg.click('.ftvc [data-a=x]'); pg.wait_for_timeout(200)
    ok(R("FTVC.on") == False, 'closing turns the microphone off')
    bad = [l for l in logs if 'Failed to load resource' not in l]
    ok(not bad, 'no console errors', bad)
    b.close()
print('FAILED' if FAIL else 'all %d ok' % N[0]); sys.exit(1 if FAIL else 0)
