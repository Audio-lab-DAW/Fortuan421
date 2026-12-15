#!/usr/bin/env python3
# for: task SNG2
"""Task SNG2 (the Sing device): a fake microphone sings a melody; a Sing device on an instrument track plays it on the track's
   instrument live (voiceOn) and, with the track armed while recording, writes it into the take.
   python3 tools/ui-tests/taskSNG2.py [index.html] [out dir]"""
import sys, os, json, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
TMP = tempfile.mkdtemp(); WAV = os.path.join(TMP, 'sung.wav')
subprocess.check_call(['node', os.path.join(HERE, '..', 'sing', 'make_wav.js'), WAV, 'high clean', '0'])
REF = json.load(open(WAV.replace('.wav', '.json')))
ARGS[:] = list(ARGS) + ['--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--use-file-for-fake-audio-capture=' + WAV]
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    ok(R("typeof FXDEF.sing==='object'&&MIDIFX.has('sing')&&typeof FT_HOOKS.singDevice==='object'"), 'the Sing device is registered as a MIDI device')
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&!(t.inst&&t.inst.preset==='drums'))||S.tracks.find(t=>t.kind==='inst');window.__t=t;const f=mkFx('sing');t.fx.unshift(f);window.__f=f;selT=t.id;changed(false);renderFx();"
      "window.__on=[];const _v=voiceOn;voiceOn=function(t,p,v){if(t===window.__t)window.__on.push({p,v,at:ctx.currentTime});return _v.apply(this,arguments)}})()")
    pg.wait_for_timeout(500)
    ok(R("__f.p.resp==='fast'&&__f.p.key==='free'&&__f.p.glide===0"), 'defaults: Fast response, free key, no glide')
    ok(pg.locator('.dev[data-id="%s"] [data-nact=live]' % R("__f.id")).count() == 1, 'Listen button on the device')
    ok(pg.locator('.dev[data-id="%s"] [data-nact=inst]' % R("__f.id")).count() == 1, 'Instrument… button on the device')
    pg.click('.dev[data-id="%s"] [data-nact=live]' % R("__f.id")); pg.wait_for_timeout(500)
    ok(R("SGD.f===__f&&__f.p._live===true"), 'Listen opens the microphone for this Sing')
    # wait for a whole pass of the looping file: from the silence before its first note to the silence after its last
    pg.wait_for_function("()=>AudioLab.run('SGD.trace.length>30&&SGD.trace.slice(-30).every(x=>x[1]===0)')", timeout=20000)
    R("__on.length=0"); pg.wait_for_timeout(int((REF[-1]['t1'] + 0.6) * 1000))
    got, want = [n['p'] for n in J("__on")][:len(REF)], [n['p'] for n in REF]
    ok(got == want, 'the instrument plays the sung melody (%d notes)' % len(want), {'got': got, 'want': want})
    pg.screenshot(path=os.path.join(OUT, 'sng2_device.png'))
    # octave and project key
    R("__f.p.oct=1"); R("__on.length=0"); pg.wait_for_timeout(int((REF[-1]['t1'] + 1.2) * 1000))
    ps = [n['p'] for n in J("__on")]
    ok(len(ps) >= 3 and all(p - 12 in want for p in ps), 'Octave +1 plays everything an octave up', ps[:6])
    R("__f.p.oct=0")
    # recording into the take: arm and record
    R("__t.arm=true;REC.notes=new Map();REC.on=true;play.on=true;play.counting=false")
    pg.wait_for_timeout(2500)
    n = R("(REC.notes.get(__t.id)||[]).length")
    ok(n >= 2, 'armed and recording: the sung notes go into the take', n)
    R("REC.on=false;play.on=false;__t.arm=false")
    pg.click('.dev[data-id="%s"] [data-nact=live]' % R("__f.id")); pg.wait_for_timeout(300)
    ok(R("SGD.f===null&&!SGD.st&&__f.p._live===false"), 'Listen again turns the microphone off')
    # removing the device stops it
    pg.click('.dev[data-id="%s"] [data-nact=live]' % R("__f.id")); pg.wait_for_timeout(500)
    R("__t.fx=__t.fx.filter(x=>x!==__f);changed(false);renderFx()"); pg.wait_for_timeout(600)
    ok(R("SGD.f===null"), 'deleting the device turns its microphone off')
    bad = [l for l in logs if 'Failed to load resource' not in l]
    ok(not bad, 'no console errors', bad)
    b.close()
print('FAILED' if FAIL else 'all %d ok' % N[0]); sys.exit(1 if FAIL else 0)
