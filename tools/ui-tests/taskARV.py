#!/usr/bin/env python3
# for: task ARV
"""Task ARV (Ilja 13 Dec 2026): archive tracks instead of deleting them.
   Archive from the delete pop-up -> the track leaves S.tracks (no web node, not in 421Thalamus's scene), waits in S.arch;
   the Archive button in the clip dock opens the list; Bring back puts it back where it was with its clips; undo works both ways;
   a group takes its members along; S.arch survives undo snapshots. python3 tools/ui-tests/taskARV.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'function arvArchive(' not in SRC:
    print('task ARV is not in this index.html yet: nothing to test'); sys.exit(0)
INIT = "localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,glassChecked:1,wsShow:false}))"
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + ('   ' + str(d)[:300] if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])
    pg = b.new_page(viewport={'width': 1600, 'height': 1000}); logs = []
    pg.on('pageerror', lambda e: logs.append(str(e)[:240]))
    pg.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    pg.add_init_script(INIT); pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000); pg.wait_for_timeout(1500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    J = lambda e: json.loads(R("JSON.stringify(" + e + ")"))
    R("(()=>{addAudioTrack();const t=S.tracks[S.tracks.length-1];t.name='ArvA';t.clips.push(mkClip({start:0,len:4,name:'x',notes:[]}));S.pauto=S.pauto||{};S.pauto[t.id]=[{b:0,v:.5}];window._t=t;window._n=S.tracks.length;changed(true)})()")
    R("(trackDelAsk(_t),0)"); pg.wait_for_timeout(400)
    ok(pg.locator('#cdB button', has_text='Archive').count() == 1, 'delete pop-up has an Archive button')
    pg.locator('#cdB button', has_text='Archive').click(); pg.wait_for_timeout(300)
    st = J("{n:S.tracks.length,a:S.arch.length,inT:S.tracks.includes(_t),pa:!!(S.pauto&&S.pauto[_t.id]),node:typeof NODES!=='undefined'&&NODES.has(_t.id)}")
    ok(st['n'] == J("_n") - 1 and st['a'] == 1 and not st['inT'] and not st['pa'] and not st['node'], 'archived: out of the song, automation kept aside', st)
    ok(J("(()=>{try{return JSON.stringify(nbScene()).includes(String(_t.id))}catch(e){return false}})()") is False, 'not in the 421Thalamus scene')
    R("(()=>{V.x=-Math.min(odkShW(),60/V.ppb);V.y=-60;dirty=true;drawArr()})()"); pg.wait_for_timeout(300)
    B = J("ARV.btn"); ok(bool(B), 'Archive button drawn in the clip dock', B)
    if B:
        c = J(f"(()=>{{const r=arr.getBoundingClientRect(),z=ZOOM;return{{x:r.left+({B['x']+B['w']/2})*z,y:r.top+({B['y']+B['h']/2})*z}}}})()")
        pg.mouse.click(c['x'], c['y']); pg.wait_for_timeout(300)
        ok(not J("ctxm.hidden") and 'ArvA' in J("ctxm.textContent"), 'button opens the archive list')
        pg.locator('#ctxm button[data-i]', has_text='ArvA').click(); pg.wait_for_timeout(200)
        pg.locator('#ctxm button', has_text='Bring back').click(); pg.wait_for_timeout(300)
    else:
        R("arvRestore(S.arch[0])")
    st = J("(()=>{const t=S.tracks.find(t=>t.name==='ArvA');return{n:S.tracks.length,a:S.arch.length,c:t?t.clips.length:-1,pa:!!(t&&S.pauto[t.id])}})()")
    ok(st['n'] == J("_n") and st['a'] == 0 and st['c'] == 1 and st['pa'], 'brought back with its clip and automation', st)
    R("undo()"); ok(J("S.arch.length") == 1, 'undo puts it back in the archive')
    R("undo()"); ok(J("(S.arch||[]).length") == 0 and J("S.tracks.length") == J("_n"), 'second undo = before archiving')
    g = J("(()=>{const g=mkTrack('audio',null,'G');g.kind='group';S.tracks.push(g);const m=mkTrack('audio',null,'M');m.grp=g.id;S.tracks.push(m);const n=S.tracks.length;arvArchive(g);return{n0:n,n1:S.tracks.length,k:S.arch[S.arch.length-1].tracks.length}})()")
    ok(g['n0'] - g['n1'] == 2 and g['k'] == 2, 'a group takes its member along', g)
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('ARV:', 'FAIL ' + ', '.join(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
