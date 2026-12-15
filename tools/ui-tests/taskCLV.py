#!/usr/bin/env python3
# for: task CLV
"""Task CLV (Ilja 15 Dec 2026): the view switch (Arrangement only / Both / Clips), the full clip grid, launching from the grid plays
only the clips (task CVP), scene launch, stop, Back to arrangement, Tab, keyboard, and no arrangement drawing under the grid.
python3 tools/ui-tests/taskCLV.py [index.html] [shot.png]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import taskODK as O
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SHOT = sys.argv[2] if len(sys.argv) > 2 else ''
SRC = open(F, encoding='utf-8').read()
if 'window.CLV_HOOKS=' not in SRC:
    print('task CLV is not in this index.html yet: nothing to test'); sys.exit(0)
O.SRC = SRC
ok, J = O.ok, O.J

SONG = {'bpm': 120, 'tracks': [
    {'name': 'Lead', 'kind': 'inst', 'preset': 'acid', 'clips': [
        {'name': 'Song lead', 'start': 0, 'len': 64, 'notes': [{'p': 50, 's': k * 2, 'l': 1, 'v': 100} for k in range(32)]}]},
    {'name': 'Bass', 'kind': 'inst', 'preset': 'acid', 'clips': [
        {'name': 'Song bass', 'start': 0, 'len': 64, 'notes': [{'p': 38, 's': k, 'l': .5, 'v': 100} for k in range(64)]}]},
    {'name': 'Drums', 'kind': 'inst', 'preset': 'acid', 'clips': [
        {'name': 'Song drums', 'start': 0, 'len': 64, 'notes': [{'p': 36, 's': k, 'l': .5, 'v': 100} for k in range(64)]}]},
]}


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = O.boot(p)
        pg.evaluate('r => AudioLab.build(r)', SONG)
        pg.wait_for_timeout(600)
        R(r"""(()=>{const s=ftF8Ses(true);s.sc=[{id:'sA',n:'Verse'},{id:'sB',n:'Drop'}];const [L,B]=S.tracks;
          ftF8Put(L.id,'sA',mkClip({start:0,len:4,name:'Lead A',notes:[{p:60,s:0,l:1,v:100},{p:64,s:2,l:1,v:100}]}));
          ftF8Put(L.id,'sB',mkClip({start:0,len:8,name:'Lead B',notes:[{p:62,s:0,l:2,v:100}]}));
          ftF8Put(B.id,'sB',mkClip({start:0,len:4,name:'Bass B',notes:[{p:36,s:0,l:1,v:100}]}));ftF8bSetQ(-1);ftF8Done();pos=0})()""")
        sw = J(R, "[...document.querySelectorAll('.clvSw [data-clv]')].map(b=>b.dataset.clv+':'+b.classList.contains('on'))")
        ok(sw == ['arr:false', 'both:true', 'clips:false'], 'the view switch sits on the transport bar, Both is on', sw)

        def btn(k):
            bb = pg.locator(f'.clvSw [data-clv="{k}"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)

        # 1. Arrangement only: no loop dock
        btn('arr')
        s = J(R, "({v:CLV_HOOKS.view(),odk:odkOn(),arr:document.body.classList.contains('clvArr'),ui:UI.clvV})")
        ok(s['v'] == 'arr' and not s['odk'] and s['arr'], 'Arrangement only turns the loop dock off', s)
        btn('both')
        ok(J(R, "odkOn()") is True, 'Both brings the loop dock back')

        # 2. Clips view
        btn('clips')
        s = J(R, "(()=>{const e=document.getElementById('clvw'),r=e.getBoundingClientRect(),m=document.getElementById('main').getBoundingClientRect();return{vis:!e.hidden,w:r.width,mw:m.width,h:r.height,mh:m.height,cells:CLV.R.filter(x=>x.k==='cell').length,full:CLV.R.filter(x=>x.k==='cell'&&x.c).length}})()")
        ok(s['vis'] and abs(s['w'] - s['mw']) < 2 and abs(s['h'] + J(R, 'TY+BY') - s['mh']) < 2, 'the grid covers the arrangement area between the bars', s)
        ok(s['cells'] == 6 and s['full'] == 3, 'one cell per track and scene (3 tracks x 2 scenes, 3 clips)', s)
        n0 = J(R, "(()=>{window.__da=0;const d=arrPH;arrPH=function(){__da++;return d.apply(this,arguments)};return 1})()")
        if SHOT:
            pg.screenshot(path=SHOT.replace('.png', '-stopped.png'))

        def cell(tn, sc, dx=.5):
            r = J(R, f"(()=>{{const R=CLV.R.find(x=>x.k==='cell'&&x.t.name==={json.dumps(tn)}&&x.sc.n==={json.dumps(sc)});const c=CLV.cv.getBoundingClientRect(),z=c.width/CLV.w;return{{x:c.left+(R.x+R.w*{dx})*z,y:c.top+(R.y+R.h/2)*z}}}})()")
            return r

        # 3. a click on a clip while stopped plays only that clip
        c = cell('Lead', 'Verse'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(900)
        s = J(R, r"""(()=>{const keys=[...INST.keys()],[L,B,D]=S.tracks;return{play:play.on,cvp:CVP.on,st:[...FTL8B.st.keys()],
          song:keys.filter(k=>k.startsWith(L.clips[0].id)||k.startsWith(B.clips[0].id)||k.startsWith(D.clips[0].id)).length,loops:keys.filter(k=>k.includes('~')).length,
          state:ftF8bState(L.id,'sA'),sel:CLV.sel,selT:String(selT)===String(L.id)}})()""")
        ok(s['play'] and s['cvp'] and s['song'] == 0 and s['loops'] > 0, 'a clip launched from the grid while stopped plays alone (no song clips scheduled)', s)
        ok(s['state'] == 'play' and s['selT'], 'the clip shows as playing and its track is selected', s)
        pg.wait_for_timeout(400)
        s = J(R, "({P:CLV.P.length,raf:!!CLV.raf})")
        ok(s['P'] == 1, 'only the playing cell is redrawn by the progress ring loop', s)
        if SHOT:
            pg.screenshot(path=SHOT.replace('.png', '-playing.png'))
        da = J(R, "__da")
        ok(da == 0, 'the arrangement (and its playhead) is not drawn under the grid', da)
        s = J(R, "(()=>{const r=CLV.el.getBoundingClientRect(),t=document.getElementById('tr').getBoundingClientRect();return{gb:r.bottom,tt:t.top,TY,BY}})()")
        ok(s['gb'] <= s['tt'] + 1, 'the grid ends above the transport bar (its stop row stays visible)', s)

        # 4. legato: switching clips on the same track keeps the place in the loop
        c = cell('Lead', 'Drop'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(1300)
        s = J(R, "(()=>{const L=S.tracks[0],z=FTL8B.st.get(String(L.id));return{cur:z&&z.cur&&z.cur.sc,an:z&&z.cur?CVP.an.has(z.cur.id):null,state:ftF8bState(L.id,'sB')}})()")
        ok(s['cur'] == 'sB' and s['state'] == 'play', 'a second clip on the track takes over at the launch point', s)
        ok(s['an'] is True, 'and keeps the phase (task CVP legato anchor)', s)

        # 5. scene launch: Drop row ▶ (notifications made click-through for the test)
        r = J(R, "(()=>{const R=CLV.R.find(x=>x.k==='scene'&&x.sc.n==='Drop');const c=CLV.cv.getBoundingClientRect(),z=c.width/CLV.w;return{x:c.left+(R.x+12)*z,y:c.top+(R.y+R.h/2)*z}})()")
        R(f"(()=>{{let e=document.elementFromPoint({r['x']},{r['y']});while(e&&e!==document.body&&!e.closest('#clvw')){{e.style.pointerEvents='none';e=document.elementFromPoint({r['x']},{r['y']})}}}})()")
        pg.mouse.click(r['x'], r['y']); pg.wait_for_timeout(1300)
        s = J(R, "(()=>{const[L,B,D]=S.tracks;return[ftF8bState(L.id,'sB'),ftF8bState(B.id,'sB'),FTL8B.st.has(String(D.id))]})()")
        ok(s[0] == 'play' and s[1] == 'play' and not s[2], 'scene ▶ launches every clip of the row, the empty track stays silent', s)

        # 6. the Play button in the Clips view stops (it does not jump to the song)
        bb = pg.locator('#bPlay').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.wait_for_timeout(300)
        s = J(R, "({play:play.on,cvp:CVP.on,pos})")
        ok(not s['play'] and not s['cvp'] and s['pos'] == 0, 'Play in the Clips view stops the clips, the song playhead stays where it was', s)

        # 7. Space from stop in the Clips view: clip-only transport, then a launch
        pg.keyboard.press('Space'); pg.wait_for_timeout(300)
        s = J(R, "({play:play.on,cvp:CVP.on})")
        ok(s['play'] and s['cvp'], 'Space in the Clips view starts clip-only play', s)
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)

        # 8. keyboard: arrows + Enter, Delete
        R("CLV.sel=null;CLV.el.focus()")
        pg.keyboard.press('ArrowDown'); pg.keyboard.press('Enter'); pg.wait_for_timeout(600)
        s = J(R, "(()=>{const L=S.tracks[0];return{sel:CLV.sel,state:ftF8bState(L.id,'sB'),play:play.on}})()")
        ok(s['state'] == 'play' and s['play'], 'arrow keys move the selection, Enter launches it', s)
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)

        # 9. drag a clip to an empty slot = move
        a = cell('Bass', 'Drop'); z = cell('Drums', 'Drop')
        pg.mouse.move(a['x'], a['y']); pg.mouse.down(); pg.mouse.move(a['x'] + 20, a['y'], steps=3); pg.mouse.move(z['x'], z['y'], steps=6); pg.mouse.up(); pg.wait_for_timeout(200)
        s = J(R, "(()=>{const[L,B,D]=S.tracks;return{b:!!ftF8Slot(B.id,'sB'),d:!!ftF8Slot(D.id,'sB'),play:play.on}})()")
        ok(not s['b'] and s['d'] and not s['play'], 'dragging a clip to another slot moves it and does not launch it', s)

        # 10. Tab back to the arrangement, the arrangement draws again
        R("document.activeElement&&document.activeElement.blur()")
        pg.keyboard.press('Tab'); pg.wait_for_timeout(200)
        s = J(R, "({v:CLV_HOOKS.view(),hid:CLV.el.hidden,da:__da})")
        ok(s['v'] == 'both' and s['hid'] and s['da'] > 0, 'Tab goes back to the last arrangement view, which draws again', s)
        pg.keyboard.press('Tab'); pg.wait_for_timeout(200)
        ok(J(R, "CLV_HOOKS.view()") == 'clips', 'Tab opens the Clips view again')

        # 11. off switch
        R("UI.clvX=false;clvApply()")
        s = J(R, "({v:CLV_HOOKS.view(),hid:CLV.el.hidden})")
        ok(s['v'] == 'both' and s['hid'], 'UI.clvX=false = the old arrangement', s)
        ok(not logs, 'no console errors', logs[:4])
        b.close()
    print(f"{O.N[0] - len(O.FAIL)}/{O.N[0]} passed")
    sys.exit(1 if O.FAIL else 0)


main()
