#!/usr/bin/env python3
# for: task SNG4
"""Task SNG4 (the Sing device to the device standard): the parameter side in the shared panel with presets at the top left, Glide
   the main dial, the new picture while listening and at rest.  python3 tools/ui-tests/taskSNG4.py [index.html] [out dir]"""
import sys, os, json, subprocess, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(HERE, 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
TMP = tempfile.mkdtemp(); WAV = os.path.join(TMP, 'sung.wav')
subprocess.check_call(['node', os.path.join(HERE, '..', 'sing', 'make_wav.js'), WAV, 'high clean', '0'])
ARGS[:] = list(ARGS) + ['--use-fake-ui-for-media-stream', '--use-fake-device-for-media-stream', '--use-file-for-fake-audio-capture=' + WAV]
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    pg.set_viewport_size({'width': 2200, 'height': 1000})
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    ok(R("!!(PHY.reg.sing&&PHY.reg.sing.sec.length>=2)"), 'Sing has a panel entry (Sing, Pitch, Feel)')
    ok(R("DBX.T.sing==='glide|'"), 'Glide is the main dial')
    ok(J("Object.keys(FXPRE.sing)")[:6] == ['default', 'cleanlead', 'expressive', 'bassvoice', 'whistle', 'humpad'], 'six presets (later stages add more)')
    R("(()=>{const t=S.tracks.find(t=>t.kind==='inst'&&!(t.inst&&t.inst.preset==='drums'))||S.tracks.find(t=>t.kind==='inst');window.__t=t;const f=mkFx('sing');t.fx.unshift(f);window.__f=f;selT=t.id;changed(false);renderFx()})()")
    pg.wait_for_timeout(600)
    D = '.dev[data-id="%s"]' % R("__f.id")
    ok(pg.locator(D + '.phdev').count() == 1, 'the device uses the shared panel')
    ok(pg.locator(D + ' .phsecs .phs').count() >= 3, 'three columns: Sing, Pitch, Feel')
    ok(pg.locator(D + ' .phglob [data-nact=live]').count() == 1 and pg.locator(D + ' .phglob [data-nact=inst]').count() == 1, 'Listen and Instrument... in the Sing column')
    ok(pg.locator(D + ' select[data-x=pre]').count() == 1, 'the preset pill is on the device')
    ok(pg.locator(D + ' .kn.dbxM').count() == 1, 'one main dial (Glide)')
    pg.select_option(D + ' select[data-x=pre]', 'bassvoice'); pg.wait_for_timeout(300)
    ok(R("__f.p.range==='low'&&__f.p.oct===-1&&__f.p.resp==='steady'&&__f.p.key==='project'"), 'the Bass preset sets low voice, octave down, steady, in key')
    el = pg.locator(D); el.scroll_into_view_if_needed(); el.screenshot(path=os.path.join(OUT, 'sng4_rest.png'))
    R("__f.p.key='free';__f.p.range='mid';__f.p.oct=0;__f.p.resp='fast'")
    pg.click(D + ' [data-nact=live]'); pg.wait_for_timeout(3500)
    ok(R("SGD.f===__f"), 'Listen still works from the panel')
    ok(pg.locator(D + ' [data-nact=live].on').count() == 1, 'Listen is lit while listening')
    ok(R("(()=>{const c=document.createElement('canvas');c.width=520;c.height=200;const g=c.getContext('2d');VIZX.sing(g,520,200,__f);return true})()"), 'the listening picture draws')
    el.screenshot(path=os.path.join(OUT, 'sng4_listen.png'))
    pg.click(D + ' [data-nact=live]'); pg.wait_for_timeout(300)
    ok(R("SGD.f===null"), 'Listen again stops')
    bad = [l for l in logs if 'Failed to load resource' not in l]
    ok(not bad, 'no console errors', bad)
    b.close()
print('FAILED' if FAIL else 'all %d ok' % N[0]); sys.exit(1 if FAIL else 0)
