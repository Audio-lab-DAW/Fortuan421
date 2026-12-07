#!/usr/bin/env python3
# for: task API-UP27
"""Task UP27 (UP round 18, done by task API): the track box at the start of the devices panel at 1280x800, dark and Light.
   A long track name fades out at its end (mask) and gets the whole name as its tooltip on hover; a short name keeps clear of the
   12 px fade and gets no tooltip; no console errors.
   python3 tools/ui-tests/taskUP_27.py [index.html]"""
import sys, os, json
H = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(H, 'taskFT_F14a.py'), encoding='utf-8').read()
exec(compile(src.split("with sync_playwright() as p:")[0].replace('# for: task FT-F14a', ''), 'f14a_head', 'exec'))
LIGHT = "lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')"
INFO = """(()=>{const n=document.querySelector('#fxin .tdev2 .devh .tdn');if(!n)return null;const tx=[...n.childNodes].find(x=>x.nodeType===3);
 const r=document.createRange();r.selectNodeContents(tx);const a=r.getBoundingClientRect(),b=n.getBoundingClientRect();
 return {mask:getComputedStyle(n).maskImage||getComputedStyle(n).webkitMaskImage,cut:n.scrollWidth>n.clientWidth+1,room:Math.round(b.right-a.right),title:n.title}})()"""
LONG = 'Proxima Centauri lead line'
with sync_playwright() as sync:
    b, pg, logs, R = boot(sync)
    pg.set_viewport_size({'width': 1280, 'height': 800}); pg.wait_for_timeout(400)
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': LONG, 'preset': 'acid', 'clips': []}, {'name': 'Pad', 'preset': 'acid', 'clips': []}]})
    pg.wait_for_timeout(600)
    for theme in ['dark', 'Light']:
        if theme == 'Light': R(LIGHT); pg.wait_for_timeout(800)
        R("selT=S.tracks[0].id;renderFx()"); pg.wait_for_timeout(500)
        i0 = pg.evaluate(INFO)
        ok(bool(i0) and 'gradient' in str(i0['mask']), theme + ': the name has the fade mask', i0)
        pg.mouse.move(5, 5); pg.locator('#fxin .tdev2 .devh .tdn').first.hover(); pg.wait_for_timeout(200)
        i1 = pg.evaluate(INFO)
        ok(i1['cut'] and i1['title'] == LONG, theme + ': a cut long name gets the whole name as its tooltip', i1)
        R("selT=S.tracks[1].id;renderFx()"); pg.wait_for_timeout(500)
        pg.mouse.move(5, 5); pg.locator('#fxin .tdev2 .devh .tdn').first.hover(); pg.wait_for_timeout(200)
        i2 = pg.evaluate(INFO)
        ok(i2 and not i2['cut'] and not i2['title'] and i2['room'] >= 12, theme + ': a short name is clear of the fade and has no tooltip', i2)
    errs = [l for l in logs if '404' not in l]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('%d checks, %d failed' % (N[0], len(FAIL)))
sys.exit(1 if FAIL else 0)
