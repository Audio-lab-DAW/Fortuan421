#!/usr/bin/env python3
# for: task LVB
"""Task LVB stage 1 (Ilja 16 Dec 2026): the Live view. The Clip toggle alone shows the Live page: one playhead loops N bars, the song is kept
apart (its clips come back when the Arrangement is turned on again), clips are copied in with "Copy to Live", lengths 1-32 plus 3 and 6
(×2 / ÷2 up to 64), a new length while playing applies at the end of the pass, clips past the page end are cut for the engines.
python3 tools/ui-tests/taskLVB.py [index.html] [shot dir]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import taskODK as O
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SHOT = sys.argv[2] if len(sys.argv) > 2 else ''
SRC = open(F, encoding='utf-8').read()
if 'function lvbSync(' not in SRC:
    print('task LVB is not in this index.html yet: nothing to test'); sys.exit(0)
O.SRC = SRC
ok, J = O.ok, O.J
SONG = {'bpm': 120, 'tracks': [{'name': n, 'kind': 'inst', 'preset': 'acid', 'clips': [
    {'name': 'Song ' + n, 'start': 0, 'len': 64, 'notes': [{'p': 50, 's': k, 'l': 1, 'v': 100} for k in range(16)]},
    {'name': 'Short ' + n, 'start': 72, 'len': 4, 'notes': [{'p': 55, 's': 0, 'l': 1, 'v': 100}]}]} for n in ('Lead', 'Bass', 'Drums')]}


def LVB_TAP_OK(R):
    r = J(R, "(()=>{const t=S.tracks[2],u=UNDO.length;LVB_HOOKS.tap(t,1);const a=t.clips.map(c=>c.start+'+'+c.len).sort().join();undo();return a})()")
    return r == '0+4,8+4'


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = O.boot(p)
        pg.evaluate('r => AudioLab.build(r)', SONG); pg.wait_for_timeout(600)
        R("(()=>{UI.clvV='both';delete UI.clvGrid;clvApply();V.x=0;V.ppb=arrW/90;clampV();dirty=true})()"); O.redraw(pg, R)

        def click_sel(sel):
            bb = pg.locator(sel).bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2)
            pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)

        # 1) Copy to Live from the song: right-click the 4-beat clip at bar 19 of the Lead track
        c = J(R, "(()=>{const t=S.tracks[0],i=0,c=t.clips[1],G=clipGeom(i,c);const a=arr.getBoundingClientRect(),z=ZOOM;return{x:a.left+(G.x+G.w/2)*z,y:a.top+(G.y+G.h/2)*z}})()")
        pg.mouse.click(c['x'], c['y'], button='right'); pg.wait_for_timeout(200)
        mi = O.menu_info(R)
        labels = [i['label'] for i in mi['items']]
        ok(any('Copy to Live' in l for l in labels), 'the song clip menu has Copy to Live', labels[:12])
        bb = J(R, "(()=>{const b=[...ctxm.querySelectorAll('button[data-i]')].find(e=>e.textContent.includes('Copy to Live'));if(!b)return null;const r=b.getBoundingClientRect();return{x:r.left+r.width/2,y:r.top+r.height/2}})()")
        if bb:
            pg.mouse.click(bb['x'], bb['y']); pg.wait_for_timeout(200)
        s = J(R, "(()=>{const P=S.live&&S.live.pg[0];return{on:S.live&&S.live.on,t:P?Object.keys(P.t).length:0,c:P?Object.values(P.t)[0]:null,song:S.tracks[0].clips.length}})()")
        ok(s['t'] == 1 and s['c'] and s['c'][0]['start'] == 0 and s['c'][0]['len'] == 4 and s['song'] == 2, 'Copy to Live puts a copy at the page start, from the clip\'s first bar; the song keeps its clips', s)
        # also the long clip of the Bass track (runs past the 8-bar page)
        R("(()=>{const t=S.tracks[1];selC=null;LVB_HOOKS.copy(t,t.clips[0])})()")

        # 2) Arrangement off = Clip toggle alone = Live
        click_sel('#clvTg [data-t="arr"]'); pg.wait_for_timeout(300)
        s = J(R, r"""(()=>{const L=S.live;return{v:CLV_HOOKS.view(),on:L.on,lv:lvbOn(),dock:odkOn(),bar:!document.getElementById('lvbBar').hidden,
          tc:S.tracks.map(t=>t.clips.map(c=>c.name+'@'+c.start+'+'+c.len)),song:Object.values(L.song).map(a=>a.length),loop:S.loop,r:S.loopRange,pos,bars:L.pg[0].bars,
          xe:X0+(lvbBeats()-V.x)*V.ppb,X0,arrW,tip:document.querySelector('#clvTg [data-t="clip"]').title}})()""")
        ok(s['v'] == 'clips' and s['on'] == 1 and s['lv'] and not s['dock'], 'the Clip toggle alone shows Live (no loop dock)', s)
        ok(s['bar'], 'the length bar is shown')
        ok(s['tc'][0] == ['Short Lead@0+4'] and s['tc'][1] == ['Song Bass@0+64'] and s['tc'][2] == [], 'the tracks show only the page clips', s['tc'])
        ok(s['song'] == [2, 2, 2], 'the song clips wait aside, untouched', s['song'])
        ok(s['loop'] and s['r'] == {'a': 0, 'b': 32} and s['bars'] == 8, 'one loop over the page: 8 bars = 32 beats', {'r': s['r'], 'bars': s['bars']})
        ok(s['X0'] < s['xe'] < s['X0'] + s['arrW'] and s['xe'] > s['X0'] + s['arrW'] * .9, 'the page fills the width (end line just before the right edge)', {k: s[k] for k in ('xe', 'X0', 'arrW')})
        ok('Live' in s['tip'], 'the Clip toggle says Live', s['tip'][:60])
        if SHOT: pg.screenshot(path=os.path.join(SHOT, 'lvb-live.png'))

        # 3) the length picker, with real clicks
        def bars():
            return J(R, "({b:S.live.pg[0].bars,r:S.loopRange.b,nx:S.live.nx==null?null:S.live.nx,txt:document.querySelector('#lvbBar .lvbNx').textContent,on:[...document.querySelectorAll('#lvbBar button[data-a^=n].on')].map(b=>b.textContent)})")
        click_sel('#lvbBar [data-a="n4"]'); s = bars()
        ok(s['b'] == 4 and s['r'] == 16 and s['on'] == ['4'], 'a click on 4 makes a 4-bar page (16 beats), 4 lit', s)
        click_sel('#lvbBar [data-a="dbl"]'); s1 = bars(); click_sel('#lvbBar [data-a="half"]'); click_sel('#lvbBar [data-a="half"]'); s2 = bars()
        ok(s1['b'] == 8 and s2['b'] == 2, '×2 and ÷2 double and halve', [s1['b'], s2['b']])
        click_sel('#lvbBar [data-a="n3"]'); s3 = bars(); click_sel('#lvbBar [data-a="dbl"]'); s4 = bars(); click_sel('#lvbBar [data-a="half"]'); click_sel('#lvbBar [data-a="half"]'); s5 = bars()
        ok(s3['b'] == 3 and s3['r'] == 12 and s4['b'] == 6 and s5['b'] == 3, '3 bars, ×2 = 6, ÷2 stops at 3', [s3['b'], s4['b'], s5['b']])
        ok(J(R, "[1,2,4,8,16,32].map(n=>LVB_HOOKS.step(n,true)).join()+'|'+LVB_HOOKS.step(64,true)+'|'+LVB_HOOKS.step(1,false)+'|'+LVB_HOOKS.step(24,false)") == '2,4,8,16,32,64|64|1|12', 'the ×2 / ÷2 walk stays inside 1..64')
        R("undo()"); pg.evaluate(O.WAIT_FRAME); pg.evaluate(O.WAIT_FRAME)
        ok(bars()['b'] == 6, 'Undo brings back the length before', bars())

        # 4) clips past the page end are cut for the engines (both use the same wrapper)
        click_sel('#lvbBar [data-a="n8"]')
        cut = J(R, "lvbCut(()=>S.tracks.map(t=>t.clips.map(c=>c.len)),null,[])")
        ok(cut[1] == [32] and J(R, "S.tracks[1].clips[0].len") == 64, 'a 64-beat clip plays only up to the 8-bar page end; the clip itself keeps its length', cut)
        sc = J(R, "(()=>{try{const s=nbScene();return s.scene.nodes.map(n=>JSON.stringify(n.clips||[]).length)}catch(e){return String(e)}})()")
        ok(isinstance(sc, list), '421Thalamus gets the page clips (scene builds)', sc)

        # 5) playing: one playhead loops the page; a new length waits for the end of the pass
        click_sel('#lvbBar [data-a="n1"]')
        R("start()"); pg.wait_for_timeout(2600)
        st = J(R, "({on:play.on,b:curDisp(),pass:play.pass,wr:play.wrapped})")
        ok(st['on'] and 0 <= st['b'] < 4.2 and st['wr'], 'the playhead loops a 1-bar page (wrapped, still inside bar 1)', st)
        p0 = J(R, "play.pass")
        click_sel('#lvbBar [data-a="n2"]'); s = bars()
        ok(s['b'] == 1 and s['nx'] == 2 and 'next: 2' in s['txt'], 'a new length while playing waits (next: 2 shown)', s)
        pg.wait_for_timeout(2600); s = bars()
        ok(s['b'] == 2 and s['nx'] is None and s['r'] == 8, 'it applies at the end of the pass', s)
        pg.wait_for_timeout(2400)
        st = J(R, "({b:curDisp(),pass:play.pass})")
        ok(0 <= st['b'] < 8.2 and st['pass'] > p0, 'the 2-bar page keeps looping', st)
        R("stop()"); pg.wait_for_timeout(200)

        # 6) saved copies hold both sets
        j = J(R, "(()=>{const o=JSON.parse(JSON.stringify(S));return{on:o.live.on,song:Object.values(o.live.song).map(a=>a.length),page:o.tracks.map(t=>t.clips.length)}})()")
        ok(j['on'] == 1 and j['song'] == [2, 2, 2] and j['page'] == [1, 1, 0], 'a saved copy of the project holds the page and the song', j)

        # 7) back to the song
        click_sel('#clvTg [data-t="arr"]'); pg.wait_for_timeout(300)
        s = J(R, "(()=>{const L=S.live;return{v:CLV_HOOKS.view(),on:L.on,tc:S.tracks.map(t=>t.clips.length),pt:Object.keys(L.pg[0].t).length,loop:S.loop,r:S.loopRange,bar:document.getElementById('lvbBar').hidden}})()")
        ok(s['v'] == 'both' and s['on'] == 0 and s['tc'] == [2, 2, 2] and s['pt'] == 2, 'Arrangement on again: the song is back as it was, the page waits', s)
        ok(not s['loop'] and s['bar'], 'the song loop is as before and the bar is hidden', s)
        # undo across views: a step made in Live, undone in the song view, does not mix the sets
        R("undo()"); pg.evaluate(O.WAIT_FRAME); O.redraw(pg, R)
        s = J(R, "({on:S.live.on,tc:S.tracks.map(t=>t.clips.map(c=>c.name)),song:S.live.song})")
        ok(s['on'] == 0 and s['tc'][0] == ['Song Lead', 'Short Lead'] and s['song'] is None, 'Undo of a Live step from the song view keeps the song clips in the song', s)
        # ---- stage 2b: the 8 pads ----
        click_sel('#clvTg [data-t="arr"]'); pg.wait_for_timeout(200)  # Live again
        R("(()=>{const t=S.tracks[0];t.clips=[mkClip({name:'One',start:0,len:4,notes:[{p:60,s:0,l:1,v:100}]})];S.tracks[1].clips=[];S.tracks[2].clips=[];LVB_HOOKS.setLen(8);selC=t.clips[0].id;dirty=true})()"); O.redraw(pg, R)
        s = J(R, "(()=>{const c=document.getElementById('lvbPad');return{c:!!c,disp:c&&c.style.display,G:LVB_HOOKS.grid(),pads:LVB_HOOKS.pads(),btn:document.querySelector('#lvbBar [data-a=\"pads\"]').classList.contains('on')}})()")
        ok(s['c'] and s['disp'] != 'none' and s['pads'] and s['btn'], 'Live opens on the pads (one pad canvas, Pads lit)', s)
        ok(s['G']['sb'] == 4 and s['G']['cnt'] == 8, '8 bars = 8 pads of 1 bar', s['G'])

        def pad_pt(ti, k):
            return J(R, f"(()=>{{const t=S.tracks[{ti}],i={ti},G=LVB_HOOKS.grid(),x=X0+(({k}+.5)*G.sb-V.x)*V.ppb,y=AY+TRY[i]-V.y+lgzTh(t)/2,a=arr.getBoundingClientRect(),z=ZOOM;return{{x:a.left+x*z,y:a.top+y*z}}}})()")

        def px(ti, k, edge=False, cv='lvbPad'):  # a pixel of the pad (middle, or the left outline) on the pad canvas or the arrangement
            return J(R, f"(()=>{{const t=S.tracks[{ti}],i={ti},G=LVB_HOOKS.grid(),d=(window.devicePixelRatio||1)*ZOOM,x={'X0+(' + str(k) + '*G.sb-V.x)*V.ppb+3' if edge else 'X0+((' + str(k) + '+.5)*G.sb-V.x)*V.ppb'},y=AY+TRY[i]-V.y+lgzTh(t)/2;const p=document.getElementById('{cv}').getContext('2d').getImageData(Math.round(x*d),Math.round(y*d),1,1).data;return[p[0],p[1],p[2],p[3]]}})()")
        over, clip, slot = px(0, 0), px(0, 0, cv='arr'), px(0, 3, cv='arr')
        ok(over[3] == 0, 'nothing is drawn over a clip while stopped (clips in front, clear)', over)
        ok(sum(clip[:3]) > sum(slot[:3]) + 60, 'the clip shows in its own colour; an empty pad slot stays dark', {'clip': clip, 'slot': slot})
        # Ilja 04:53: a press on a pad adds nothing; the pads let the arrangement's own mouse work through them
        q = pad_pt(0, 2); pg.mouse.click(q['x'], q['y']); pg.evaluate(O.WAIT_FRAME)
        ok(J(R, "S.tracks[0].clips.length") == 1, 'a press on an empty pad adds no clip', J(R, "S.tracks[0].clips.map(c=>c.name)"))
        q = pad_pt(0, 0); pg.mouse.click(q['x'], q['y']); pg.evaluate(O.WAIT_FRAME)
        ok(J(R, "selC===S.tracks[0].clips[0].id"), 'a press on a lit pad selects its clip')
        # drag the clip along the row onto pad 3
        q0, q3 = pad_pt(0, 0), pad_pt(0, 3)
        pg.mouse.move(q0['x'], q0['y']); pg.mouse.down()
        for k in range(1, 9): pg.mouse.move(q0['x'] + (q3['x'] - q0['x']) * k / 8, q0['y']); pg.wait_for_timeout(15)
        pg.mouse.up(); pg.evaluate(O.WAIT_FRAME)
        st = J(R, "S.tracks[0].clips.map(c=>c.start)")
        ok(st == [12], 'a clip dragged onto pad 4 moves there', st)
        # double-click an empty pad of a MIDI track: a new MIDI clip in the page (not in the song, not in the loop dock)
        q = pad_pt(1, 6); pg.mouse.dblclick(q['x'], q['y']); pg.wait_for_timeout(300)
        d = J(R, "({c:S.tracks[1].clips.map(c=>({s:c.start,m:!!c.notes})),song:S.live.song[S.tracks[1].id].length,pic:typeof PIC==='object'&&PIC.on,pr:PR.open})")
        ok(len(d['c']) == 1 and d['c'][0]['m'] and 20 <= d['c'][0]['s'] < 28 and d['song'] == 2, 'double-click an empty pad: a new MIDI clip in the page (the song keeps its 2)', d)
        R("(()=>{try{if(PIC.on)picLeave()}catch(e){}try{if(PR.open)closePR()}catch(e){}})()"); O.redraw(pg, R)
        # double-click a MIDI clip: the piano roll inside the clip (task PIC), the pads step aside
        q = pad_pt(0, 3); pg.mouse.dblclick(q['x'], q['y']); pg.wait_for_timeout(400); O.redraw(pg, R)
        d = J(R, "({pic:typeof PIC==='object'&&PIC.on,pr:PR.open,pads:LVB_HOOKS.pads(),disp:document.getElementById('lvbPad').style.display})")
        ok((d['pic'] or d['pr']) and (not d['pic'] or d['disp'] == 'none'), 'double-click a MIDI clip opens its piano roll (in the clip; the pads step aside)', d)
        R("(()=>{try{if(PIC.on)picLeave()}catch(e){}try{if(PR.open)closePR()}catch(e){}selC=null;SELCS.clear()})()"); O.redraw(pg, R)
        # right-drag select over the pads ends on release; the box is drawn on top of the pads
        q0, q1 = pad_pt(0, 1), pad_pt(2, 5)
        pg.mouse.move(q0['x'], q0['y'] - 20); pg.mouse.down(button='right')
        for k in range(1, 11): pg.mouse.move(q0['x'] + (q1['x'] - q0['x']) * k / 10, q0['y'] - 20 + (q1['y'] + 20 - q0['y'] + 20) * k / 10); pg.wait_for_timeout(20)
        pg.evaluate(O.WAIT_FRAME)
        mid = J(R, "({rs:typeof RS!=='undefined'&&!!RS&&!!RS.rect,sel:SELCS.size+(selC?1:0)})")
        if SHOT: pg.screenshot(path=os.path.join(SHOT, 'lvb-marquee.png'))
        pg.mouse.up(button='right'); pg.wait_for_timeout(200)
        aft = J(R, "({rs:typeof RS!=='undefined'&&!!RS,menu:!ctxm.hidden,sel:SELCS.size+(selC&&!SELCS.has(selC)?1:0)})")
        ok(mid['rs'] and not aft['rs'], 'right-drag select over the pads ends when the button is let go', {'during': mid, 'after': aft})
        ok(aft['sel'] >= 1, 'it selected the clips in the box', aft)
        R("(()=>{selC=null;SELCS.clear();if(!ctxm.hidden)closeMenu&&closeMenu()})()")
        R("(()=>{S.tracks[2].clips=[mkClip({name:'Long',start:0,len:12,notes:[{p:36,s:0,l:1,v:100},{p:36,s:6,l:1,v:100}]})];dirty=true})()"); O.redraw(pg, R)
        ok(LVB_TAP_OK(R), 'the fill / empty actions stay for the Push (lvbTap)')
        # odd length: 3 bars = 6 pads of half a bar, the last two dark and inert
        click_sel('#lvbBar [data-a="n3"]'); O.redraw(pg, R)
        G = J(R, "LVB_HOOKS.grid()")
        ok(G['cnt'] == 6 and G['sb'] == 2, '3 bars = 6 pads of half a bar', G)
        n0 = J(R, "S.tracks[0].clips.length"); q = pad_pt(0, 7); pg.mouse.click(q['x'], q['y']); pg.evaluate(O.WAIT_FRAME)
        ok(J(R, "S.tracks[0].clips.length") == n0, 'a pad past the page end does nothing')
        if SHOT: pg.screenshot(path=os.path.join(SHOT, 'lvb-pads-3bars.png'))
        # playing: only the playing column is redrawn, it ramps up; nothing when stopped
        click_sel('#lvbBar [data-a="n8"]'); R("(()=>{S.tracks[0].clips=[mkClip({name:'Bar',start:0,len:4,notes:[{p:60,s:0,l:1,v:100}]}),mkClip({name:'Bar2',start:4,len:4,notes:[{p:60,s:0,l:1,v:100}]})];pos=0;dirty=true})()"); O.redraw(pg, R)
        base = px(0, 1, True)
        R("start()"); pg.wait_for_timeout(1500 + 500)  # 0.2 s lead + 1 bar (2 s) -> inside bar 2, about 1/4 to 1/2 through
        a = J(R, "({b:curDisp(),k:LVB.pkp,n:LVB.n||0})"); p1 = px(0, 1, True); pg.wait_for_timeout(700); p2 = px(0, 1, True); b2 = J(R, "curDisp()")
        if SHOT: pg.screenshot(path=os.path.join(SHOT, 'lvb-pads-playing.png'))
        ok(a['k'] == int(a['b'] // 4), 'the playing column follows the playhead', a)
        ok(abs(J(R, "V.x")) < .01, 'the page stays in place while playing (Follow is held off in Live)', J(R, "V.x"))
        ok(p2[3] > max(p1[3], base[3]) or b2 < 4 or b2 >= 8, "the playing pad's outline gets brighter as the playhead passes", {'base': base, 'then': p1, 'later': p2, 'b2': b2})
        R("stop()"); pg.wait_for_timeout(300); n1 = J(R, "LVB.n||0"); pg.wait_for_timeout(600)
        ok(J(R, "LVB.n||0") == n1, 'stopped: no pad redraws', n1)
        click_sel('#lvbBar [data-a="pads"]'); O.redraw(pg, R)
        ok(J(R, "({p:LVB_HOOKS.pads(),d:document.getElementById('lvbPad').style.display})") == {'p': False, 'd': 'none'}, 'Pads off: the plain timeline')
        click_sel('#lvbBar [data-a="pads"]')
        click_sel('#clvTg [data-t="arr"]')
        R("UI.lvbX=false"); click_sel('#clvTg [data-t="arr"]')
        ok(J(R, "({v:CLV_HOOKS.view(),dock:document.body.classList.contains('clvDock'),on:S.live.on})") == {'v': 'clips', 'dock': True, 'on': 0}, 'UI.lvbX=false: Clips only is the loop dock again')
        click_sel('#clvTg [data-t="arr"]'); R("delete UI.lvbX;saveUI()")

        # Ilja 16 Dec 05:26: with both toggles on, the Live page shows left of the song, like Live alone
        R("(()=>{UI.clvV='both';clvApply();const L=S.live,P=L.pg[L.cur|0];P.bars=8;P.t={};const t0=S.tracks[0],t1=S.tracks[1];"
          "P.t[t0.id]=[mkClip({start:0,len:4,name:'PgA',notes:[{p:60,s:0,l:1,v:100}]})];P.t[t1.id]=[mkClip({start:8,len:8,name:'PgB',notes:[{p:48,s:0,l:1,v:100}]})];"
          "V.y=0;V.ppb=arrW/120;V.x=-1e9;clampV();dirty=true})()"); O.redraw(pg, R)
        s = J(R, "(()=>{const G=LVB_HOOKS.st&&lvbDockX();return{dock:LVB_HOOKS.dock(),v:CLV_HOOKS.view(),on:S.live.on,LR:ODK.LR.length,Z:G.Z,pp:V.ppb,xa:G.xa,xs:G.xs,X0,left:odkLeft(),song:S.tracks[0].clips.length}})()")
        ok(s['dock'] and s['v'] == 'both' and s['on'] == 0 and s['xa'] >= s['X0'] - 1 and s['xs'] > s['xa'], 'both view: the page sits left of the song start, fully in view when scrolled left', s)
        ok(s['Z'] > s['pp'] * 1.2, 'the page has its own readable zoom while the song is zoomed out', s)
        pc = lambda ti, ci: J(R, "(()=>{const G=lvbDockX(),t=S.tracks[%d],c=S.live.pg[S.live.cur|0].t[t.id][%d],a=arr.getBoundingClientRect(),z=ZOOM;return{x:a.left+(G.xa+(c.start+Math.min(c.len,2)/2)*G.Z)*z,y:a.top+(AY+TRY[%d]-V.y+lgzTh(t)/2)*z}})()" % (ti, ci, ti))
        px = lambda x, y: J(R, "(()=>{const a=arr.getBoundingClientRect(),z=ZOOM,g=arr.getContext('2d'),d=(window.devicePixelRatio||1)*z,q=g.getImageData(Math.round((%f-a.left)*d),Math.round((%f-a.top)*d),1,1).data;return[...q]})()" % (x, y))
        a = pc(0, 0); col = px(a['x'], a['y'] - 6)
        hit = J(R, "(()=>{const a=arr.getBoundingClientRect(),z=ZOOM;const H=LVB_HOOKS.dockHit({x:(%f-a.left)/z,y:(%f-a.top)/z});return H&&H.c&&H.c.name})()" % (a['x'], a['y']))
        ok(hit == 'PgA' and sum(col[:3]) > 90, 'the page clip is drawn in the dock and found under the mouse', [hit, col])
        if SHOT:
            pg.screenshot(path=os.path.join(SHOT, 'lvb-both.png'))
        # drag the first clip 4 beats right inside the page
        G = J(R, "(()=>{const G=lvbDockX();return{Z:G.Z*ZOOM}})()")
        pg.mouse.move(a['x'], a['y']); pg.mouse.down(); pg.mouse.move(a['x'] + 20, a['y']); pg.mouse.move(a['x'] + 4 * G['Z'], a['y']); pg.mouse.up(); pg.evaluate(O.WAIT_FRAME)
        s = J(R, "(()=>{const P=S.live.pg[S.live.cur|0];return{st:P.t[S.tracks[0].id].map(c=>c.start),song:S.tracks[0].clips.length,on:S.live.on}})()")
        ok(s['st'] == [4] and s['song'] == 2 and s['on'] == 0, 'dragging a page clip moves it inside the page (the song is untouched)', s)
        R("undo()"); O.redraw(pg, R)
        s = J(R, "S.live.pg[S.live.cur|0].t[S.tracks[0].id].map(c=>c.start)")
        ok(s == [0], 'undo puts it back', s)
        # drag it onto the song: a copy lands there, the page keeps it
        a = pc(0, 0); xs = J(R, "(()=>{const a=arr.getBoundingClientRect(),z=ZOOM;return a.left+(X0+(16-V.x)*V.ppb)*z})()")
        pg.mouse.move(a['x'], a['y']); pg.mouse.down(); pg.mouse.move(a['x'] + 20, a['y']); pg.mouse.move(xs, a['y']); pg.mouse.up(); pg.evaluate(O.WAIT_FRAME)
        s = J(R, "(()=>({song:S.tracks[0].clips.map(c=>c.name),page:S.live.pg[S.live.cur|0].t[S.tracks[0].id].map(c=>c.name+'@'+c.start)}))()")
        ok(s['song'].count('PgA') == 1 and s['page'] == ['PgA@0'], 'dropping a page clip on the song copies it into the song', s)
        R("undo()"); O.redraw(pg, R)
        # a song clip taken into the page (odkTake 'dock') becomes a copy in the page at that bar
        s = J(R, "(()=>{const t=S.tracks[2],c=t.clips[0],G=lvbDockX();ODK.zdx=0;odkTake(c.id,'dock',{x:G.xa+lvbBeats(2)*G.Z+2,y:AY+TRY[2]-V.y+10});const L=S.live.pg[S.live.cur|0].t[t.id]||[];return{song:t.clips.length,page:L.map(c=>c.start),dock:odkAny()}})()")
        ok(s['song'] == 2 and len(s['page']) == 1 and abs(s['page'][0] - 8) < 1e-6 and not s['dock'], 'a song clip dragged into the page: a copy at that bar, the song keeps it, no launcher loop', s)
        R("undo()")
        # double-click a page clip = Live alone with it selected
        O.redraw(pg, R); a = pc(1, 0)
        pg.mouse.dblclick(a['x'], a['y']); pg.wait_for_timeout(200)
        s = J(R, "(()=>{const f=findClip(selC);return{v:CLV_HOOKS.view(),on:S.live.on,sel:f&&f.c.name,dock:LVB_HOOKS.dock()}})()")
        ok(s['v'] == 'clips' and s['on'] == 1 and s['sel'] == 'PgB', 'double-click a page clip opens Live with it selected', s)
        # Live alone: bar 1 stays at the left edge (no blank box, the playhead never runs under the headers)
        s = J(R, "(()=>{V.x=-5;clampV();const a=V.x;V.x=3;clampV();return[a,V.x]})()")
        ok(s == [0, 0], 'Live: the page cannot slide away from the left edge or under the headers', s)
        R("(()=>{UI.clvV='both';clvApply();dirty=true})()"); O.redraw(pg, R)
        s = J(R, "(()=>{UI.lvbDock=false;dirty=true;drawArr();const r=LVB_HOOKS.dock();delete UI.lvbDock;dirty=true;drawArr();return r})()")
        ok(s is False, 'UI.lvbDock=false gives the loop dock back')
        ok(not [l for l in logs if 'PAGEERROR' in l or 'Live' in l], 'no errors', logs)
    print(f'{O.N[0] - len(O.FAIL)}/{O.N[0]} passed')
    sys.exit(1 if O.FAIL else 0)


main()
