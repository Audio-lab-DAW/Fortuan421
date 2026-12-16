#!/usr/bin/env python3
# for: task CVP
"""Task CVP (Ilja 15 Dec 2026): a loop started in the loop dock while the transport is stopped plays on its own (Clip only),
Play goes back to the song from where it was, Stop/Space puts the song playhead back, the last loop stopping stops the transport,
the song end does not stop the loops, and a loop launched over a playing one keeps its place in the loop (legato).
UI.cvpX=false keeps the old behaviour.
python3 tools/ui-tests/taskCVP.py [index.html]"""
import sys, os, json
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import taskODK as O
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'window.CVP_HOOKS=' not in SRC:
    print('task CVP is not in this index.html yet: nothing to test'); sys.exit(0)
O.SRC = SRC
ok, J = O.ok, O.J

SONG = {'bpm': 120, 'tracks': [
    {'name': 'Lead', 'kind': 'inst', 'preset': 'acid', 'clips': [
        {'name': 'Riff A', 'start': 0, 'len': 8, 'notes': [{'p': 60, 's': 0, 'l': 1, 'v': 100}, {'p': 64, 's': 2, 'l': 1, 'v': 95}]},
        {'name': 'Riff B', 'start': 8, 'len': 16, 'notes': [{'p': 62, 's': 0, 'l': 2, 'v': 100}]},
        {'name': 'Song lead', 'start': 0, 'len': 64, 'notes': [{'p': 50, 's': 0, 'l': 1, 'v': 100}]}]},
    {'name': 'Drums', 'kind': 'inst', 'preset': 'acid', 'clips': [
        {'name': 'Song drums', 'start': 0, 'len': 64, 'notes': [{'p': 36, 's': k, 'l': .5, 'v': 100} for k in range(64)]}]},
]}


def main():
    with sync_playwright() as p:
        b, ctx, pg, logs, R = O.boot(p)
        R("UI.lvbDock=false")  # task LVB: both toggles on = the Live page left of the song; this tests the launcher loops in the dock
        pg.evaluate('r => AudioLab.build(r)', SONG)
        pg.wait_for_timeout(600)
        R(r"""(()=>{const t=S.tracks[0];for(const n of ['Riff A','Riff B']){const c=t.clips.find(x=>x.name===n);odkTake(c.id,'dock',{x:X0+100,y:AY+TRY[0]+15})}
          ftF8bSetQ(0);UI.follow=true;S.loop=true;S.loopRange={a:0,b:16};pos=12;V.x=odkStart()-2;clampV();dirty=true;drawArr()})()""")
        O.redraw(pg, R)

        def click_loop(i):
            r = J(R, f"({{x:ODK.LR[{i}].x,y:ODK.LR[{i}].y,w:ODK.LR[{i}].w,h:ODK.LR[{i}].h}})")
            pt = O.pt_client(R, r['x'] + r['w'] / 2, r['y'] + r['h'] / 2)
            pg.mouse.click(pt['x'], pt['y']); pg.evaluate(O.WAIT_FRAME)

        def bplay():
            bb = pg.locator('#bPlay').bounding_box(); pg.mouse.click(bb['x'] + bb['width'] / 2, bb['y'] + bb['height'] / 2); pg.evaluate(O.WAIT_FRAME)

        # 1. starting a dock loop from Stop = Clip only
        click_loop(0)
        pg.wait_for_timeout(700)
        s = J(R, r"""(()=>{const lead=S.tracks[0],dr=S.tracks[1],keys=[...INST.keys()];
          return{on:CVP.on,play:play.on,loop:!!S.loop,follow:!!UI.follow,ring:$('#bPlay').classList.contains('cvp'),
            drums:keys.filter(k=>k.startsWith(dr.clips[0].id)).length,song:keys.filter(k=>k.startsWith(lead.clips.find(c=>c.name==='Song lead').id)).length,
            loops:keys.filter(k=>k.includes('~')).length,st:[...FTL8B.st.keys()],
            nb:(()=>{const sc=[];const f=nbScene;return S.tracks.map(t=>{let n=-1;try{const o=cvpMute(function(){return t.clips.length},null,[]);n=o}catch(e){}return n})})()}})()""")
        ok(s['on'] and s['play'] and not s['loop'] and not s['follow'] and s['ring'],
           'a dock loop started from Stop enters Clip only (song loop + Follow paused, Play ringed)', s)
        ok(s['drums'] == 0 and s['song'] == 0 and s['loops'] > 0, 'only the loop is scheduled: no song clips on any track', s)
        ok(s['nb'][1] == 0, 'the other tracks hand 421Thalamus no clips', s['nb'])
        ph = J(R, "(()=>{const w=PHL.w;return{hid:!w||w.style.display==='none'}})()")
        ok(ph['hid'], 'the song playhead is not drawn while Clip only lasts', ph)

        # 2. legato: launching Riff B continues at Riff A's place in the loop
        pg.wait_for_timeout(900)
        click_loop(1)
        pg.wait_for_timeout(500)
        lg = J(R, r"""(()=>{const t=S.tracks[0],z=FTL8B.st.get(String(t.id)),c=z.cur,b=curDisp(),
          sc=ODK.LR[1].sc,L=ftF8Slot(t.id,sc).len,a=CVP_HOOKS.anchor(c),A=ODK.LR[0].sc;
          return{k:c.k,isB:c.sc===sc,q:c.q,a,ph:(((b-a)%L)+L)%L,el:b-12,an:CVP.an.size}})()""")
        ok(lg['k'] == 'slot' and lg['isB'] and lg['an'] >= 1 and lg['a'] < lg['q'] - 1e-3 and abs(lg['ph'] - (lg['el'] % 16)) < .05,
           'a loop launched over a playing one keeps its place (legato anchor before the switch point)', lg)
        ids = J(R, "[...INST.keys()].filter(k=>k.includes('~')).length")
        ok(ids > 0, 'the legato loop is scheduled', ids)

        # 3. the song end does not stop Clip only
        R("(()=>{play.b0+=200;play.sched+=200})()")
        pg.wait_for_timeout(400)
        ok(J(R, "play.on&&CVP.on"), 'passing the song end does not stop the loops')

        # 4. Play = back to the song from where it was
        bplay()
        pg.wait_for_timeout(300)
        s = J(R, "({on:CVP.on,play:play.on,b0:play.b0,st:FTL8B.st.size,loop:!!S.loop,follow:!!UI.follow,ring:$('#bPlay').classList.contains('cvp')})")
        ok(not s['on'] and s['play'] and abs(s['b0'] - 12) < 1e-6 and s['st'] == 0 and s['loop'] and s['follow'] and not s['ring'],
           'Play leaves Clip only and plays the song from where it was (tracks handed back, loop + Follow back)', s)
        pg.wait_for_timeout(500)
        ok(J(R, "[...INST.keys()].some(k=>k.startsWith(S.tracks[1].clips[0].id))"), 'the song tracks sound again')
        R("stop()"); pg.wait_for_timeout(200)

        # 5. Space stops and the song playhead is back where it was
        R("pos=12"); click_loop(0); pg.wait_for_timeout(600)
        pg.keyboard.press('Space'); pg.wait_for_timeout(300)
        s = J(R, "({on:CVP.on,play:play.on,pos,st:FTL8B.st.size})")
        ok(not s['on'] and not s['play'] and abs(s['pos'] - 12) < 1e-6 and s['st'] == 0, 'Space stops Clip only and the song playhead is back at its place', s)

        # 6. stopping the last loop stops the transport
        click_loop(0); pg.wait_for_timeout(500)
        click_loop(0); pg.wait_for_timeout(700)
        s = J(R, "({on:CVP.on,play:play.on,pos})")
        ok(not s['on'] and not s['play'] and abs(s['pos'] - 12) < 1e-6, 'stopping the last loop stops the transport', s)

        # 7. with the song already playing a loop launch works as before (no Clip only)
        R("start()"); pg.wait_for_timeout(300); click_loop(0); pg.wait_for_timeout(600)
        s = J(R, "({on:CVP.on,play:play.on,dr:[...INST.keys()].some(k=>k.startsWith(S.tracks[1].clips[0].id))})")
        ok(not s['on'] and s['play'] and s['dr'], 'launching while the song plays keeps the song playing (old way)', s)
        R("(()=>{stop();ftF8bBack()})()"); pg.wait_for_timeout(300)

        # 8. switch off
        R("UI.cvpX=false"); click_loop(0); pg.wait_for_timeout(500)
        s = J(R, "({on:CVP.on,play:play.on})")
        ok(not s['on'] and s['play'], 'UI.cvpX=false: the old behaviour (song plays along)', s)
        R("(()=>{stop();ftF8bBack();delete UI.cvpX})()")

        ok(len(logs) == 0, 'zero console/page errors', logs[:5] if logs else '')
        b.close()
    print(f'\n{O.N[0] - len(O.FAIL)}/{O.N[0]} passed')
    sys.exit(1 if O.FAIL else 0)


if __name__ == '__main__':
    main()
