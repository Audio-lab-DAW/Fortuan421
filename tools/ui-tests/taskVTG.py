#!/usr/bin/env python3
# for: task VTG
"""Task VTG (Ilja 16 Dec 2026): the view switch is two toggles like Bitwig's (Clips left, Arrangement right) at the top of the track
header column, under the ruler and the marker strip; either or both can be on, never none; the choice is saved (UI.clvV) and restored.
The marker strip button sits right above the toggles. Collapse every track gives one clean row per track (name + M / S / arm, no icon,
nothing cut off) at device pixel ratios 1, 1.25, 1.5 and 2.
python3 tools/ui-tests/taskVTG.py [index.html] [shot dir]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import taskODK as O
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SHOT = sys.argv[2] if len(sys.argv) > 2 else ''
SRC = open(F, encoding='utf-8').read()
if 'CLV_HOOKS={pos:clvPos,tg:clvTgSet' not in SRC:
    print('task VTG is not in this index.html yet: nothing to test'); sys.exit(0)
O.SRC = SRC
ok, J = O.ok, O.J
SONG = {'bpm': 120, 'tracks': [{'name': n, 'kind': k, 'preset': 'acid', 'clips': []} for n, k in
                               [('Lead synth with a very long name', 'inst'), ('Bass', 'inst'), ('Vocals', 'audio'), ('Pad', 'inst')]]}

# the collapsed-row geometry: every visible part of each header row lies inside the row, the name and buttons are whole
GEOM = r"""(()=>{const out=[];for(const h of hdrin.querySelectorAll('.hdr')){const R=h.getBoundingClientRect();const p=s=>{const e=h.querySelector(s);if(!e)return null;const cs=getComputedStyle(e);if(cs.display==='none'||cs.visibility==='hidden')return{hid:1};const r=e.getBoundingClientRect();return{t:r.top-R.top,b:r.bottom-R.top,l:r.left-R.left,r:r.right-R.left,w:r.width,h:r.height}};
  const nm=h.querySelector('.nm');out.push({H:R.height,W:R.width,nm:p('.nm'),m:p('.m'),s:p('.s'),arm:p('.arm'),icon:p('.tc svg'),num:p('.tc b'),pic:p('.ms'),vol:p('.hb'),
    nmClip:nm?nm.scrollHeight>nm.clientHeight+1:true})}return out})()"""


def boot(p, dpr):
    O.ARGS  # same flags
    b = p.chromium.launch(args=O.ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=dpr)
    pg = ctx.new_page(); logs = []
    pg.on('pageerror', lambda e: logs.append('PAGEERROR: ' + str(e)[:200]))
    pg.on('console', lambda m: logs.append(m.text[:200]) if m.type == 'error' and 'Fortuan clip view' in m.text else None)
    pg.route('https://app.test/**', O.alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    pg.add_init_script(O.INIT); pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p, 1)
        pg.evaluate('r => AudioLab.build(r)', SONG); pg.wait_for_timeout(600)

        def tg(k):
            bb = pg.locator(f'#clvTg [data-t="{k}"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)
        lit = lambda: J(R, "[...document.querySelectorAll('#clvTg [data-t]')].map(b=>b.dataset.t+':'+b.classList.contains('on'))")
        ok(J(R, "!!document.querySelector('#tr .clvSw')") is False, 'the old three-button switch is gone from the transport bar')
        ok(lit() == ['clip:true', 'arr:true'], 'two toggles, both lit by default', lit())

        # placement: inside the track header column, left of the song start, above the first track, under the ruler + marker strip
        g = J(R, r"""(()=>{const t=document.getElementById('clvTg').getBoundingClientRect(),a=arr.getBoundingClientRect(),z=ZOOM,h=hdrin.querySelector('.hdr').getBoundingClientRect(),s=document.getElementById('bSecs').getBoundingClientRect();
          return{l:(t.left-a.left)/z,r:(t.right-a.left)/z,top:(t.top-a.top)/z,bot:(t.bottom-a.top)/z,X0,AY,TY,RUL,SECH,HDRW,first:(h.top-a.top)/z,sb:(s.bottom-a.top)/z,sl:(s.left-a.left)/z}})()""")
        ok(g['r'] <= g['X0'] and g['l'] >= 0, 'the toggles are in the track header column, left of the song start', g)
        ok(g['bot'] <= g['first'] + .5 and g['top'] >= g['TY'] + g['RUL'] + g['SECH'] - .5, 'they sit above the first track, under the ruler and the marker strip', g)
        ok(g['sb'] <= g['top'] + .5 and abs(g['sl'] - g['l']) < 1, 'the marker strip button sits right above them', g)
        pg.locator('#bSecs').click(); pg.wait_for_timeout(250)
        g2 = J(R, r"""(()=>{const t=document.getElementById('clvTg').getBoundingClientRect(),a=arr.getBoundingClientRect(),z=ZOOM,s=document.getElementById('bSecs').getBoundingClientRect(),h=hdrin.querySelector('.hdr').getBoundingClientRect();
          return{top:(t.top-a.top)/z,bot:(t.bottom-a.top)/z,st:(s.top-a.top)/z,sb:(s.bottom-a.top)/z,TY,RUL,SECH,first:(h.top-a.top)/z}})()""")
        ok(g2['SECH'] > 0 and g2['st'] >= g2['TY'] + g2['RUL'] - .5 and g2['sb'] <= g2['TY'] + g2['RUL'] + g2['SECH'] + .5, 'with the marker strip shown, its button sits in the strip row', g2)
        ok(g2['top'] >= g2['TY'] + g2['RUL'] + g2['SECH'] - .5 and g2['bot'] <= g2['first'] + .5, 'and the toggles move down under the strip, still above the tracks', g2)
        if SHOT: pg.screenshot(path=os.path.join(SHOT, 'vtg-strip.png'), clip={'x': 0, 'y': 20, 'width': 640, 'height': 200})
        pg.locator('#bSecs').click(); pg.wait_for_timeout(250)

        # toggle logic
        tg('arr'); ok(J(R, "CLV_HOOKS.view()") == 'clips' and lit() == ['clip:true', 'arr:false'], 'Arrangement off = Clips only', lit())
        tg('clip'); ok(J(R, "CLV_HOOKS.view()") == 'clips' and lit() == ['clip:true', 'arr:false'], 'turning off the last lit toggle is ignored (never both off)', lit())
        ok(J(R, "getComputedStyle(document.getElementById('clvTg')).visibility") == 'visible', 'the toggles stay visible in Clips only')
        tg('arr'); ok(J(R, "CLV_HOOKS.view()") == 'both', 'Arrangement on again = both')
        tg('clip'); ok(J(R, "CLV_HOOKS.view()+'|'+odkOn()") == 'arr|false' and lit() == ['clip:false', 'arr:true'], 'Clips off = Arrangement only (no loop dock)', lit())
        tg('arr'); ok(J(R, "CLV_HOOKS.view()") == 'arr', 'Arrangement cannot be turned off while it is the only one')
        ok(J(R, "UI.clvV") == 'arr', 'the choice is in the saved settings (UI.clvV)')
        R("saveUI()")
        pg.reload(); pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1800)
        ok(J(R, "CLV_HOOKS.view()") == 'arr' and lit() == ['clip:false', 'arr:true'], 'after a reload the same toggles are lit', lit())
        tg('clip'); ok(J(R, "CLV_HOOKS.view()") == 'both', 'back to both')
        R("saveUI()")
        ok(not logs, 'no clip view errors', logs)
        b.close()

        # Collapse every track at four pixel ratios and three interface sizes
        for dpr, sc in ((1, 100), (1.25, 100), (1.5, 100), (2, 100), (1, 80), (1, 125), (2, 150)):
            b, pg, logs, R = boot(p, dpr)
            pg.evaluate('r => AudioLab.build(r)', SONG); pg.wait_for_timeout(600)
            if sc != 100: R(f'(()=>{{UI.scale={sc};applyScale()}})()'); pg.wait_for_timeout(500); dpr = f'{dpr} at {sc}% size'
            pg.locator('#bColl').click(); pg.wait_for_timeout(400)
            th = J(R, "V.th"); rows = J(R, GEOM)
            ok(th >= 18 and J(R, "UI.collAll") is True, f'DPR {dpr}: Collapse every track gives rows tall enough for the name and buttons', th)
            bad = []
            for i, r in enumerate(rows):
                for k in ('nm', 'm', 's', 'arm'):
                    e = r[k]
                    if not e or e.get('hid') or e['t'] < -.5 or e['b'] > r['H'] + .5 or e['w'] < 8: bad.append((i, k, e))
                for k in ('icon', 'num', 'pic', 'vol'):
                    if r[k] and not r[k].get('hid'): bad.append((i, k, 'shown'))
                if r['nmClip']: bad.append((i, 'name cut at the bottom'))
                e = r['nm']
                if e and not e.get('hid') and r['m'] and not r['m'].get('hid') and e['r'] > r['m']['l'] + .5: bad.append((i, 'name runs under M'))
            ok(not bad, f'DPR {dpr}: every row shows the whole name, M, S and arm, and no icon, picture or volume', bad[:4])
            if SHOT: pg.screenshot(path=os.path.join(SHOT, f'vtg-collapsed-{dpr}.png'.replace(' ', '_').replace('%', '')), clip={'x': 0, 'y': 20, 'width': 460, 'height': 160})
            pg.locator('#bColl').click(); pg.wait_for_timeout(300)
            ok(J(R, "V.th") > 40 and J(R, "UI.collAll") is not True, f'DPR {dpr}: a second click brings the old height back')
            ok(not logs, f'DPR {dpr}: no clip view errors', logs)
            R('(()=>{UI.scale=100;applyScale();saveUI()})()'); b.close()
    print(f'{O.N[0] - len(O.FAIL)}/{O.N[0]} passed')
    sys.exit(1 if O.FAIL else 0)


main()
