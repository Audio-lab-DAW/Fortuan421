#!/usr/bin/env python3
# for: task MSD
"""Task MSD (Ilja 16 Dec 2026): delete several selected tracks or clips in one go, one undo step.
   python3 tools/ui-tests/taskMSD.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'function msdTracksAsk(' not in SRC:
    print('task MSD is not in this index.html yet: nothing to test'); sys.exit(0)
INIT = "localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,glassChecked:1,wsShow:false}))"
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + ('   ' + str(d)[:300] if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
with sync_playwright() as p:
    b = p.chromium.launch(executable_path='/usr/bin/google-chrome', args=['--autoplay-policy=no-user-gesture-required', '--no-sandbox'])
    pg = b.new_page(viewport={'width': 1600, 'height': 1000}); logs = []
    pg.on('pageerror', lambda e: logs.append(str(e)[:240]))
    pg.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    pg.add_init_script(INIT); pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    J = lambda e: json.loads(R("JSON.stringify(" + e + ")"))
    key = lambda k: pg.evaluate("k=>document.body.dispatchEvent(new KeyboardEvent('keydown',{key:k,bubbles:true,cancelable:true}))", k)
    mk = "(()=>{window._ids=[];for(let i=0;i<3;i++){addAudioTrack();const t=S.tracks[S.tracks.length-1];t.name='MsdT'+i;t.clips.push(mkClip({start:0,len:4,name:'c'+i,notes:[]}));window._ids.push(t.id)}window._n=S.tracks.length;changed(true)})()"
    # clips: select two, Delete key removes both in one undo
    R(mk)
    R("(()=>{const ts=_ids.map(trkById);SELCS=new Set([ts[0].clips[0].id,ts[1].clips[0].id]);selC=ts[0].clips[0].id;UNDO.length=0})()")
    key('Delete'); pg.wait_for_timeout(200)
    ok(J("_ids.map(trkById).map(t=>t.clips.length)") == [0, 0, 1], 'Delete key removes all selected clips')
    ok(J("UNDO.length") == 1, 'one undo entry for clips')
    R("undo()"); ok(J("_ids.map(trkById).map(t=>t.clips.length)") == [1, 1, 1], 'undo brings all clips back')
    # clip right-click menu
    R("(()=>{const ts=_ids.map(trkById);SELCS=new Set([ts[0].clips[0].id,ts[1].clips[0].id]);clipMenu(300,300,ts[0],ts[0].clips[0])})()"); pg.wait_for_timeout(200)
    ok(pg.locator('#ctxm button[aria-label="Delete 2 clips"]').count() == 1, 'clip menu says Delete 2 clips')
    pg.locator('#ctxm button[aria-label="Delete 2 clips"]').click(); pg.wait_for_timeout(200)
    ok(J("_ids.map(trkById).map(t=>t.clips.length)") == [0, 0, 1], 'clip menu Delete removes all selected')
    R("undo()")
    # tracks: select all three, Delete key -> pop-up -> Delete
    R("(()=>{selClear();selC=null;TSEL.clear();for(const id of _ids)TSEL.add(id);selT=_ids[0];UNDO.length=0})()")
    key('Delete'); pg.wait_for_timeout(400)
    ok(pg.locator('#cdB button', has_text='Delete 3 tracks').count() == 1, 'pop-up offers Delete 3 tracks')
    ok(pg.locator('#cdB button', has_text='Archive').count() == 1, 'pop-up offers Archive')
    pg.locator('#cdB button', has_text='Delete 3 tracks').click(); pg.wait_for_timeout(300)
    ok(J("S.tracks.length") == J("_n") - 3, 'three tracks deleted')
    ok(J("UNDO.length") == 1, 'one undo entry for tracks')
    R("undo()"); ok(J("S.tracks.length") == J("_n"), 'one undo brings all three tracks back')
    # archive
    R("(()=>{TSEL.clear();for(const id of _ids)TSEL.add(id);selT=_ids[0];UNDO.length=0})()")
    key('Backspace'); pg.wait_for_timeout(400)
    pg.locator('#cdB button', has_text='Archive').click(); pg.wait_for_timeout(300)
    ok(J("S.tracks.length") == J("_n") - 3 and J("S.arch.length") == 3, 'Archive archives all three', J("S.arch.length"))
    ok(J("UNDO.length") == 1, 'one undo entry for archive')
    R("undo()"); ok(J("S.tracks.length") == J("_n") and J("(S.arch||[]).length") == 0, 'undo restores all')
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('MSD:', 'FAIL ' + ', '.join(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
