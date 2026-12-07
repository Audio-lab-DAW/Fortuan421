#!/usr/bin/env python3
# for: v0.904 (task API-34; API 7 Dec: no index.html commit names API-34, so the gate skipped this test)
"""Task API 34: AS3 R4e's six ids have controls on Proxima Centauri's plain panel: Pitch snap, Accent and Snap time knobs after the
   Reactor's Sweep time, Loop after the Transmission's Seed, Restart 1 and 2 after each Wave's shape; turning a knob and pressing
   Restart change the song's values and the engine message; the four knobs are not Motion aims; the Isotope menu of a loaded sample
   has the full sample name as its tooltip. python3 tools/ui-tests/taskAPI_34.py [index.html] [out dir]"""
import sys, os, json
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
OPEN = "UI.as4View='plain';UI.as4Fold={mode:true,reactor:true,amps:true,focus:true,tx:true,abd:true,field:true,motion:true,env:true,global:true};"
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    J = lambda c: json.loads(R("JSON.stringify(" + c + ")"))
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'Lead', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(500)
    R("runCommand('inst.acen.add');" + OPEN + "renderFx()"); pg.wait_for_timeout(300)
    order = J("[...fxin.querySelectorAll('.as4d [data-c^=\"fx:acen:\"],.as4d [data-as4b]')].map(e=>(e.dataset.c||'').slice(8)||e.dataset.as4b)")
    def after(a, k): return a in order and k in order and order.index(k) == order.index(a) + 1
    ok(after('ctime', 'penv') and after('penv', 'accent') and after('accent', 'ptime'), 'Pitch snap, Accent, Snap time follow Sweep time', [x for x in order if x in ('ctime', 'penv', 'ptime', 'accent')])
    ok(after('tseed', 'tloop'), 'Loop follows the Transmission Seed')
    ok('w1retrig' in order and 'w2retrig' in order, 'Restart 1 and 2 are on the panel')
    sec = J("['penv','ptime','accent','tloop'].map(k=>fxin.querySelector('[data-c=\"fx:acen:'+k+'\"]').closest('[data-as4sec]').dataset.as4sec)")
    ok(sec == ['reactor', 'reactor', 'reactor', 'tx'], 'in the Reactor and Transmission sections', sec)
    tips = J("['penv','ptime','accent','tloop'].map(k=>fxin.querySelector('[data-c=\"fx:acen:'+k+'\"]').title).concat(['w1retrig','w2retrig'].map(k=>fxin.querySelector('[data-as4b=\"'+k+'\"]').title))")
    ok(all(len(t) > 30 for t in tips), 'each has a plain tooltip', tips)
    out = J("['penv','ptime','accent','tloop'].map(k=>fxin.querySelector('[data-c=\"fx:acen:'+k+'\"] output').textContent)")
    ok(all(out), 'the knobs show their values', out)
    R("const s=CT.get('fx:acen:accent');s.set(60);const p=CT.get('fx:acen:penv');p.set(1.5);CT.get('fx:acen:tloop').set(6)")
    R("fxin.querySelector('[data-as4b=\"w1retrig\"]').click()"); pg.wait_for_timeout(200)
    I = J("(()=>{const I=S.tracks[1].inst;return{accent:I.accent,penv:I.penv,tloop:I.tloop,w1:I.w1retrig,w2:I.w2retrig}})()")
    ok(I == {'accent': 60, 'penv': 1.5, 'tloop': 6, 'w1': 1, 'w2': 0}, 'knobs and Restart change the song', I)
    ok(J("fxin.querySelector('[data-as4b=\"w1retrig\"]').classList.contains('on')"), 'Restart 1 shows lit after the press')
    M = J("nbScene(true).scene.nodes.find(n=>n.id===String(S.tracks[1].id)).inst")
    ok(M.get('accent') == 60 and M.get('penv') == 1.5 and M.get('tloop') == 6 and M.get('w1retrig') == 1, 'the values reach the engine message', {k: M.get(k) for k in ('accent', 'penv', 'tloop', 'w1retrig')})
    aims = J("as4AimOpts()")
    ok(not any(k in aims for k in ('penv', 'ptime', 'accent', 'tloop')) and 'charge' in aims, 'the four are not Motion aims; Charge still is')
    R("const I=S.tracks[1].inst;I.iso='sample';I.sname='A very long sample name for the isotope menu.wav';renderFx()"); pg.wait_for_timeout(200)
    tip = J("fxin.querySelector('[data-as4s=\"iso\"]').closest('label').title")
    ok('A very long sample name' in tip, 'the Isotope menu tooltip names the whole sample', tip)
    errs = [l for l in logs if 'AudioContext' not in l and '404' not in l and 'native' not in l.lower() and '421Thalamus' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
