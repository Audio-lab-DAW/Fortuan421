#!/usr/bin/env python3
# for: task CVD
"""Task CVD (Ilja 16 Dec 2026): Clips only looks like the loop dock beside the arrangement (one row per track, clips at their own
lengths, scenes stacked in the row), stretched over the whole arrangement area, instead of a separate grid. A loop started there from
Stop plays only the clips (task CVP). Turning the Arrangement back on brings back the old zoom and scroll. UI.clvGrid=true keeps the grid.
python3 tools/ui-tests/taskCVD.py [index.html] [shot dir]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import taskODK as O
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SHOT = sys.argv[2] if len(sys.argv) > 2 else ''
SRC = open(F, encoding='utf-8').read()
if 'function clvDockOnly(' not in SRC:
    print('task CVD is not in this index.html yet: nothing to test'); sys.exit(0)
O.SRC = SRC
ok, J = O.ok, O.J
SONG = {'bpm': 120, 'tracks': [{'name': n, 'kind': 'inst', 'preset': 'acid', 'clips': [
    {'name': 'Song ' + n, 'start': 0, 'len': 64, 'notes': [{'p': 50, 's': k, 'l': 1, 'v': 100} for k in range(16)]}]} for n in ('Lead', 'Bass', 'Drums')]}
SETUP = r"""(()=>{const s=ftF8Ses(true);s.sc=[{id:'sA',n:'Verse'},{id:'sB',n:'Drop'}];const [L,B,D]=S.tracks;
  ftF8Put(L.id,'sA',mkClip({start:0,len:4,name:'Lead A',notes:[{p:60,s:0,l:1,v:100}]}));
  ftF8Put(L.id,'sB',mkClip({start:0,len:8,name:'Lead B',notes:[{p:62,s:0,l:2,v:100}]}));
  ftF8Put(D.id,'sB',mkClip({start:0,len:16,name:'Drums long',notes:[{p:36,s:0,l:1,v:100}]}));ftF8bSetQ(-1);ftF8Done();pos=0;dirty=true})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = O.boot(p)
        R("UI.lvbX=false")  # task LVB: Clips only is the Live page now; this tests the loop-dock mode behind the switch
        pg.evaluate('r => AudioLab.build(r)', SONG); pg.wait_for_timeout(600)
        R(SETUP); pg.wait_for_timeout(300)
        v0 = J(R, "({x:V.x,ppb:V.ppb})")

        def tg(k):
            bb = pg.locator(f'#clvTg [data-t="{k}"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2)
            pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)
        tg('arr')  # Clips only
        pg.wait_for_timeout(300)
        s = J(R, r"""(()=>{const e=document.getElementById('clvw');return{v:CLV_HOOKS.view(),grid:!!e&&!e.hidden,dock:document.body.classList.contains('clvDock'),hdr:getComputedStyle(document.getElementById('hdrcol')).visibility,
          xs:X0+(0-V.x)*V.ppb,xl:X0+(-odkLeft()-V.x)*V.ppb,X0,arrW,LR:ODK.LR.map(r=>({n:r.c.name,x:r.x,w:r.w,y:r.y,h:r.h,len:r.c.len,t:r.t.name}))}})()""")
        ok(s['v'] == 'clips' and s['dock'] and not s['grid'], 'Clips only shows the loop dock, not the grid', s)
        ok(abs(s['xs'] - (s['X0'] + s['arrW'])) < 1.5 and abs(s['xl'] - s['X0']) < 1.5, 'the dock fills the whole arrangement area (song start at the right edge)', {k: s[k] for k in ('xs', 'xl', 'X0', 'arrW')})
        ok(s['hdr'] == 'visible', 'the track headers stay, so each track keeps its row')
        names = sorted(r['n'] for r in s['LR'])
        ok(names == ['Drums long', 'Lead A', 'Lead B'], 'every launcher clip is drawn', names)
        L = {r['n']: r for r in s['LR']}
        if len(L) == 3:
            ok(abs(L['Lead B']['w'] / L['Lead A']['w'] - 2) < .05 and abs(L['Drums long']['w'] / L['Lead A']['w'] - 4) < .05, 'clips keep their own lengths (4, 8 and 16 beats)', {k: round(v['w']) for k, v in L.items()})
            ok(L['Lead A']['y'] < L['Lead B']['y'] and L['Lead B']['y'] < L['Drums long']['y'], 'one row per track, scenes stacked inside the row', {k: round(v['y']) for k, v in L.items()})
            ok(L['Lead A']['w'] > 100, 'clips are big enough to read and hit', round(L['Lead A']['w']))
        # scrolling sideways or zooming cannot move the song in
        R("(()=>{V.x+=50;V.ppb*=3;clampV();dirty=true})()")
        s2 = J(R, "({xs:X0+(0-V.x)*V.ppb,e:X0+arrW})")
        ok(abs(s2['xs'] - s2['e']) < 1.5, 'zoom and scroll stay on the dock', s2)
        if SHOT: pg.screenshot(path=os.path.join(SHOT, 'cvd-clips-only.png'))
        # a click on a loop while stopped plays only clips (task CVP)
        r = L.get('Lead A')
        if r:
            c = J(R, f"(()=>{{const a=arr.getBoundingClientRect(),z=ZOOM;return{{x:a.left+({r['x']}+{r['w']}/2)*z,y:a.top+({r['y']}+{r['h']}/2)*z}}}})()")
            pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(900)
            st = J(R, "({play:play.on,cvp:typeof CVP==='object'&&CVP.on,st:[...FTL8B.st.keys()].length})")
            ok(st['play'] and st['cvp'] and st['st'] >= 1, 'a loop clicked in Clips only plays on its own (clip only)', st)
            R("stop()"); pg.wait_for_timeout(300)
        tg('arr')  # both again
        v1 = J(R, "({x:V.x,ppb:V.ppb,v:CLV_HOOKS.view(),dock:document.body.classList.contains('clvDock')})")
        ok(v1['v'] == 'both' and not v1['dock'] and abs(v1['ppb'] / v0['ppb'] - 1) < .01 and abs(v1['x'] - v0['x']) < .5, 'Arrangement on again brings back the old zoom', {'before': v0, 'after': v1})
        R("UI.clvGrid=true"); tg('arr')
        ok(J(R, "!document.getElementById('clvw').hidden") is True, 'UI.clvGrid=true still opens the old grid')
        tg('arr'); R("delete UI.clvGrid;saveUI()")
        ok(not [l for l in logs if 'clip view' in l.lower() or 'PAGEERROR' in l], 'no errors', logs)
    print(f'{O.N[0] - len(O.FAIL)}/{O.N[0]} passed')
    sys.exit(1 if O.FAIL else 0)


main()
