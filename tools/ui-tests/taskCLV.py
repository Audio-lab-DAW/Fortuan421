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
        R("UI.clvGrid=true")  # task CVD: Clips only is the loop dock now; this test keeps checking the old grid behind UI.clvGrid
        sw = J(R, "[...document.querySelectorAll('#clvTg [data-t]')].map(b=>b.dataset.t+':'+b.classList.contains('on'))")
        ok(sw == ['clip:true', 'arr:true'], 'the two view toggles (Clips, Arrangement) sit above the tracks, both on', sw)

        def tg(k):
            bb = pg.locator(f'#clvTg [data-t="{k}"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)

        def btn(v):
            # task VTG: reach a view with the two toggles (clips = Clip only, arr = Arrangement only, both = both lit)
            cur = J(R, "CLV_HOOKS.view()")
            if cur == v: return
            if v == 'both': tg('clip' if cur == 'arr' else 'arr')
            elif v == 'arr': (tg('arr'), tg('clip')) if cur == 'clips' else tg('clip')
            else: (tg('clip'), tg('arr')) if cur == 'arr' else tg('arr')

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

        # 12. stage 2: launch options per clip (clip box, Gate, Toggle, From start, Synced, own quantise, follow chance, scene keep)
        R("UI.clvX=true;clvApply();if(play.on)stop()")
        pg.wait_for_timeout(200)
        def cell2(tn, sc):
            return J(R, f"(()=>{{const R=CLV.R.find(x=>x.k==='cell'&&x.t.name==={json.dumps(tn)}&&x.sc.n==={json.dumps(sc)});const c=CLV.cv.getBoundingClientRect(),z=c.width/CLV.w;return{{x:c.left+(R.x+R.w/2)*z,y:c.top+(R.y+R.h/2)*z}}}})()")
        c = cell2('Lead', 'Verse'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(300); pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        s = J(R, "(()=>{const b=CLV.box;return{vis:b&&!b.hidden,txt:b&&b.textContent.slice(0,80),btn:b?b.querySelectorAll('[data-k=pm]').length:0}})()")
        ok(s['vis'] and s['btn'] == 3, 'selecting a clip shows its clip box with Trigger / Toggle / Gate', s)
        def boxbtn(k, v):
            bb = pg.locator(f'#clvw .clvC [data-k="{k}"][data-v="{v}"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME)
        # Gate
        boxbtn('pm', 'hold')
        ok(J(R, "ftF8Slot(S.tracks[0].id,'sA').pm") == 'hold', 'Gate is stored on the clip')
        c = cell2('Lead', 'Verse'); pg.mouse.move(c['x'], c['y']); pg.mouse.down(); pg.wait_for_timeout(700)
        s1 = J(R, "({play:play.on,st:ftF8bState(S.tracks[0].id,'sA')})")
        pg.mouse.up(); pg.wait_for_timeout(700)
        s2 = J(R, "({play:play.on,st:ftF8bState(S.tracks[0].id,'sA')})")
        ok(s1['play'] and s1['st'] == 'play' and s2['st'] != 'play', 'Gate: the clip plays while the mouse is held and stops on release', [s1, s2])
        if J(R, "play.on"): pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        # Toggle
        boxbtn('pm', 'tog')
        c = cell2('Lead', 'Verse'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(600)
        a = J(R, "ftF8bState(S.tracks[0].id,'sA')")
        pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(700)
        b2 = J(R, "ftF8bState(S.tracks[0].id,'sA')")
        ok(a == 'play' and b2 != 'play', 'Toggle: one click starts, the next stops', [a, b2])
        if J(R, "play.on"): pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        boxbtn('pm', 're')
        ok(J(R, "ftF8Slot(S.tracks[0].id,'sA').pm||null") is None, 'Trigger is the default (nothing stored)')
        # From start / Synced on the Drop clip
        c = cell2('Lead', 'Drop'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(300); pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        boxbtn('lg', 'start')
        c = cell2('Lead', 'Verse'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(900)
        c = cell2('Lead', 'Drop'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(1200)
        s = J(R, "(()=>{const z=FTL8B.st.get(String(S.tracks[0].id));return{sc:z&&z.cur&&z.cur.sc,an:z&&z.cur?CVP.an.has(z.cur.id):null}})()")
        ok(s['sc'] == 'sB' and s['an'] is False, 'From start: no legato anchor, the clip starts from its top', s)
        R("clvSet(S.tracks[0].id,'sB','lg','sync')")
        c = cell2('Lead', 'Verse'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(900)
        c = cell2('Lead', 'Drop'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(1200)
        s = J(R, "(()=>{const z=FTL8B.st.get(String(S.tracks[0].id));return{sc:z&&z.cur&&z.cur.sc,an:z&&z.cur?CVP.an.get(z.cur.id):null}})()")
        ok(s['sc'] == 'sB' and s['an'] == 0, 'Synced: anchored at bar 1', s)
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        # own quantise: 1 bar on Lead A while global is 1 beat
        R("clvSet(S.tracks[0].id,'sA','q',1);pos=0.25")
        c = cell2('Lead', 'Drop'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(500)
        R("ftF8bLaunch(S.tracks[0].id,'sA')")
        s = J(R, "(()=>{const z=FTL8B.st.get(String(S.tracks[0].id));return{q:z&&z.nx&&z.nx.q,bar:barStart(1)-barStart(0),glob:ftF8bQ()}})()")
        ok(s['q'] is not None and abs((s['q'] / s['bar']) - round(s['q'] / s['bar'])) < 1e-6 and s['glob'] == -1, 'a clip with its own quantise waits for the bar, the global setting stays 1 beat', s)
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        # follow action chance
        R("clvFaSet(S.tracks[0].id,'sA',{a:'next',b:'stop',p:0,n:1})")
        s = J(R, "(()=>{const t=S.tracks[0],r=[];for(let i=0;i<20;i++){const f=ftF8bFollow(t.id,{sc:'sA',q:0,id:1});r.push(f&&f.k)}return r})()")
        ok(all(x == 'stop' for x in s), 'a 0 % chance always takes the second follow action', s[:5])
        R("clvFaSet(S.tracks[0].id,'sA',{p:100})")
        s = J(R, "(()=>{const t=S.tracks[0],f=ftF8bFollow(t.id,{sc:'sA',q:0,id:1});return{k:f&&f.k,sc:f&&f.sc,fa:ftF8Slot(t.id,'sA').fa}})()")
        ok(s['k'] == 'slot' and s['sc'] == 'sB' and 'p' not in s['fa'], '100 % = only the first action (chance not stored)', s)
        # scene keep
        R("clvFaSet(S.tracks[0].id,'sA',{a:'',b:''})")
        R("clvSceneKeep('sA',true)")
        R("(()=>{const D=S.tracks[2];ftF8bLaunch(D.id,'sB');})()"); pg.wait_for_timeout(700)
        R("ftF8bScene('sA')"); pg.wait_for_timeout(900)
        s = J(R, "(()=>{const[L,B,D]=S.tracks;return[ftF8bState(L.id,'sA'),ftF8bState(D.id,'sB')]})()")
        ok(s[0] == 'play' and s[1] == 'play', 'a scene set to "Other tracks keep playing" leaves the drums clip running', s)
        R("clvSceneKeep('sA',false)"); R("ftF8bScene('sA')"); pg.wait_for_timeout(900)
        s = J(R, "(()=>{const[L,B,D]=S.tracks;return[ftF8bState(L.id,'sA'),ftF8bState(D.id,'sB')]})()")
        ok(s[0] == 'play' and s[1] != 'play', 'without it, tracks with no clip in the scene stop (as before)', s)
        if SHOT:
            pg.screenshot(path=SHOT.replace('.png', '-box.png'))
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        ok(not logs, 'no console errors after stage 2', logs[:4])

        # 13. stage 3: record into an empty slot of an armed track (1 bar), then it plays on; overdub
        if J(R, "play.on"): pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        R("(()=>{const s=ftF8Ses();s.sc.push({id:'sC',n:'Take'});S.tracks[0].arm=true;UI.clvRecLen=1;pos=0;ftF8Done()})()")
        pg.wait_for_timeout(200)
        s = J(R, "(()=>{const R=CLV.R.find(x=>x.k==='cell'&&x.t.name==='Lead'&&x.sc.n==='Take');return{have:!!R,c:R&&R.c,sel:!!CLV.bar.querySelector('[data-c=rl]')}})()")
        ok(s['have'] and not s['c'] and s['sel'], 'an empty slot on the armed track and the Record length menu are there', s)
        c = cell2('Lead', 'Take'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(250)
        s = J(R, "({rec:!!CLV.rec,play:play.on,cvp:CVP.on,st:ftF8bState(S.tracks[0].id,'sC')})")
        ok(s['rec'] and s['play'] and s['cvp'], 'a click on the red dot starts recording (clip-only transport)', s)
        R("noteOn(60,.9,'k:t1')"); pg.wait_for_timeout(300); R("noteOff('k:t1')"); pg.wait_for_timeout(200)
        R("noteOn(67,.8,'k:t2')"); pg.wait_for_timeout(250); R("noteOff('k:t2')")
        pg.wait_for_timeout(2300)
        s = J(R, "(()=>{const c=ftF8Slot(S.tracks[0].id,'sC');return{rec:!!CLV.rec,c:!!c,len:c&&c.len,n:c&&c.notes.length,p:c&&c.notes.map(x=>x.p),st:ftF8bState(S.tracks[0].id,'sC'),play:play.on}})()")
        ok(not s['rec'] and s['c'] and s['len'] == 4 and s['n'] == 2 and s['p'] == [60, 67], 'after 1 bar the take becomes a 1-bar clip with the two notes', s)
        ok(s['st'] == 'play' and s['play'], 'and it plays on in the slot without a gap', s)
        # overdub into the playing clip
        R("UI.clvOd=true")
        R("noteOn(72,.9,'k:t3')"); pg.wait_for_timeout(200); R("noteOff('k:t3')"); pg.wait_for_timeout(300)
        s = J(R, "(()=>{const c=ftF8Slot(S.tracks[0].id,'sC');return c.notes.map(x=>[x.p,x.s])})()")
        ok(len(s) == 3 and s[2][0] == 72 and 0 <= s[2][1] < 4, 'Overdub adds a played note into the playing clip at its place in the loop', s)
        R("UI.clvOd=false")
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        # open length: click, two bars, click again -> rounded to whole bars
        R("(()=>{const s=ftF8Ses();s.sc.push({id:'sD',n:'Open'});UI.clvRecLen=0;pos=0;ftF8Done()})()"); pg.wait_for_timeout(200)
        c = cell2('Lead', 'Open'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(300)
        R("noteOn(62,.9,'k:t4')"); pg.wait_for_timeout(200); R("noteOff('k:t4')"); pg.wait_for_timeout(2300)
        c = cell2('Lead', 'Open'); pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(300)
        s = J(R, "(()=>{const c=ftF8Slot(S.tracks[0].id,'sD');return{rec:!!CLV.rec,len:c&&c.len,n:c&&c.notes.length}})()")
        ok(not s['rec'] and s['len'] == 8 and s['n'] == 1, 'Open length: a second click ends the take, rounded up to whole bars', s)
        pg.keyboard.press('Space'); pg.wait_for_timeout(200)
        R("S.tracks[0].arm=false")
        if SHOT:
            pg.screenshot(path=SHOT.replace('.png', '-rec.png'))
        ok(not logs, 'no console errors after stage 3', logs[:4])

        # 14. stage 4/5: faded song clips while a track plays launcher clips, Record to song, the Push box
        R("clvSetView('both');(()=>{for(const k of [...FTL8B.st.keys()])FTL8B.st.delete(k)})()")
        s = J(R, "(()=>{const L=S.tracks[0],c=L.clips[0];const a=clvFaded(L,c);ftF8bLaunch(L.id,'sA');const b=clvFaded(L,c);const dk=clvFaded(L,ftF8Slot(L.id,'sA'));ftF8bBack();if(play.on)stop();for(const k of [...FTL8B.st.keys()])FTL8B.st.delete(k);return{a,b,dk}})()")
        ok(not s['a'] and s['b'] and not s['dk'], 'song clips of a track playing a launcher clip are drawn faded (slot clips are not)', s)
        R("clvSetView('clips')"); pg.wait_for_timeout(200)
        bb = pg.locator('#clvw [data-c="rs"]').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME)
        s = J(R, "({arm:FTL8C.arm,lit:CLV.bar.querySelector('[data-c=rs]').classList.contains('lit')})")
        ok(s['arm'] and s['lit'], 'Record to song arms the launcher recording and lights up', s)
        pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME)
        ok(J(R, "FTL8C.arm") is False, 'a second click disarms it')
        R("clvPushWin=()=>[{row:S.tracks.slice(0,8).map(t=>String(t.id)),so:0}];clvDraw()")
        s = J(R, "(()=>{const g=CLV.g,d=CLV.dpr,y=Math.round((CLV_K.HR+1+CLV_K.RH*0.5)*d),x=Math.round(1*d),p=g.getImageData(x,y,1,1).data;return[p[0],p[1],p[2]]})()")
        ok(s[0] > 180 and s[1] > 110 and s[2] < 120, 'a Push in Session mode shows its 8 x 8 window as an orange box on the grid', s)
        ok(not logs, 'no console errors after stage 4/5', logs[:4])
        b.close()
    print(f"{O.N[0] - len(O.FAIL)}/{O.N[0]} passed")
    sys.exit(1 if O.FAIL else 0)


main()
