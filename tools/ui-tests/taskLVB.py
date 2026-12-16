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
            return J(R, "({b:S.live.pg[0].bars,r:S.loopRange.b,nx:S.live.nx==null?null:S.live.nx,txt:document.querySelector('#lvbBar .lvbNx').textContent,on:[...document.querySelectorAll('#lvbBar button.on')].map(b=>b.textContent)})")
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
        R("UI.lvbX=false"); click_sel('#clvTg [data-t="arr"]')
        ok(J(R, "({v:CLV_HOOKS.view(),dock:document.body.classList.contains('clvDock'),on:S.live.on})") == {'v': 'clips', 'dock': True, 'on': 0}, 'UI.lvbX=false: Clips only is the loop dock again')
        click_sel('#clvTg [data-t="arr"]'); R("delete UI.lvbX;saveUI()")
        ok(not [l for l in logs if 'PAGEERROR' in l or 'Live' in l], 'no errors', logs)
    print(f'{O.N[0] - len(O.FAIL)}/{O.N[0]} passed')
    sys.exit(1 if O.FAIL else 0)


main()
