#!/usr/bin/env python3
# for: task ARX
"""Task ARX (Ilja 13 Dec 2026): the ✕ on an automation lane removes the automation (asks first), or archives it.
   Checks: pop-up next to the lane naming the parameter and track; Remove deletes S.pauto + the lane's clip envelopes; Map strip,
   web playback (paApply, mlMerged) and 421Thalamus's list (nbAutoList) lose it; one undo brings it all back; Archive keeps it in S.arch
   and Bring back restores it; an empty lane closes without a question. python3 tools/ui-tests/taskARX.py [index.html]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong
from playwright.sync_api import sync_playwright
F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
SRC = open(F, encoding='utf-8').read()
if 'function arxX(' not in SRC:
    print('task ARX is not in this index.html yet: nothing to test'); sys.exit(0)
INIT = "localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1,glassChecked:1,wsShow:false}))"
FAIL = []
def ok(c, m, d=''):
    print(('ok   ' if c else 'FAIL ') + m + ('   ' + str(d)[:300] if d != '' else ''), flush=True)
    if not c: FAIL.append(m)
EXE = os.environ.get('CHROME', '/usr/bin/google-chrome')
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'], **({'executable_path': EXE} if os.path.exists(EXE) else {}))
    pg = b.new_page(viewport={'width': 1600, 'height': 1000}); logs = []
    pg.on('pageerror', lambda e: logs.append(str(e)[:240]))
    pg.route('https://app.test/**', alsong(lambda rq: rq.fulfill(status=200, content_type='text/html', body=SRC) if rq.request.url.endswith('.html') else rq.fulfill(status=404, body='')))
    pg.add_init_script(INIT); pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=180000); pg.wait_for_timeout(1500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    J = lambda e: json.loads(R("JSON.stringify(" + e + ")"))
    R("""(()=>{addAudioTrack(0);const t=S.tracks[0];V.y=0;t.name='ArxA';const c=mkClip({start:0,len:8,name:'x',notes:[]});t.clips.push(c);
      const id='t:'+t.id+':vol';window._id=id;window._t=t;window._c=c;S.pauto=S.pauto||{};S.pauto[id]=[{b:0,v:.1},{b:4,v:.9}];
      c.env['e:'+id]=[{b:0,v:.3},{b:2,v:.7}];c.env.pan=[{b:0,v:.2},{b:4,v:.8}];t.lanes=['p:'+id,'pan','cut'];tlNormAll();changed(true);renderHeaders()})()""")
    pg.wait_for_timeout(300)
    st = J("{pa:!!S.pauto[_id],e:!!(_c.envL&&_c.envL['e:'+_id]&&_c.envL['e:'+_id].length),map:lfAuLanes().length,ml:!!((mlMerged()||{})[_id])}")
    ok(st['pa'] and st['e'] and st['map'] >= 3 and st['ml'], 'set-up: parameter dots, envelope on it, pan envelope, Map shows them', st)
    MAP0 = st['map']
    x = pg.locator(f'.lhd[data-ek="p:{J("_id")}"] [data-la="x"]')
    ok(x.count() == 1 and 'Remove' in (x.get_attribute('title') or ''), 'the ✕ says Remove', x.get_attribute('title') if x.count() else '')
    x.click(); pg.wait_for_timeout(400)
    txt = J("document.getElementById('cdlg').hidden?'':document.getElementById('cdlg').textContent")
    ok('Remove this automation?' in txt and 'Volume' in txt and 'ArxA' in txt and '2 points' in txt and '1 clip envelope' in txt, 'pop-up names the parameter, track and what goes', txt[:220])
    pos = J("(()=>{const s=document.querySelector('#cdlg .sheet').getBoundingClientRect(),l=document.querySelector('.lhd[data-ek=\"p:'+_id+'\"]').getBoundingClientRect();return{s:[s.left,s.top,s.right,s.bottom],l:[l.left,l.top,l.right,l.bottom],W:innerWidth,H:innerHeight}})()")
    s_, l_ = pos['s'], pos['l']
    ok(s_[0] >= 0 and s_[1] >= 0 and s_[2] <= pos['W'] and s_[3] <= pos['H'] and abs((s_[1] + s_[3]) / 2 - (l_[1] + l_[3]) / 2) < 200 and s_[0] < l_[2] + 60, 'pop-up on screen, next to the lane', pos)
    btn = [t.strip() for t in pg.locator('#cdB button').all_inner_texts()]
    ok(btn == ['Cancel', 'Archive', 'Remove'], 'buttons Cancel / Archive / Remove', btn)
    pg.locator('#cdB button', has_text='Cancel').click(); pg.wait_for_timeout(200)
    ok(J("!!S.pauto[_id]&&_t.lanes.includes('p:'+_id)"), 'Cancel keeps everything')
    x.click(); pg.wait_for_timeout(300); pg.locator('#cdB button', has_text='Remove').click(); pg.wait_for_timeout(400)
    R("(()=>{_t.vol=.5;pos=1;try{paApply(performance.now()+1e6,paEnum())}catch(e){}})()")
    st = J("{pa:_id in (S.pauto||{}),lab:!!(S.pautoL&&S.pautoL[_id]),lane:_t.lanes.includes('p:'+_id),e:!!(_c.envL&&_c.envL['e:'+_id]&&_c.envL['e:'+_id].length)||!!(_c.env['e:'+_id]),map:lfAuLanes().length,ml:!!((mlMerged()||{})[_id]),nb:nbAutoList().some(o=>o.n===String(_t.id)&&o.k==='vol'),vol:_t.vol,pan:!!(_c.env.pan&&_c.env.pan.length)}")
    ok(not st['pa'] and not st['lab'] and not st['lane'] and not st['e'], 'Remove: dots, label, lane and its envelope gone', st)
    ok(st['map'] == MAP0 - 2 and st['pan'], 'Map strip: the dots and the envelope are gone, the pan envelope stays', (MAP0, st))
    ok(not st['ml'] and not st['nb'] and abs(st['vol'] - .5) < 1e-9, 'no longer played: web paApply/mlMerged and 421Thalamus list', st)
    R("undo()"); pg.wait_for_timeout(200)
    st = J("(()=>{const t=S.tracks.find(t=>t.name==='ArxA'),c=t.clips[0],id='t:'+t.id+':vol';return{pa:(S.pauto[id]||[]).length,lane:t.lanes.includes('p:'+id),e:!!(c.envL&&c.envL['e:'+id]&&c.envL['e:'+id].length),map:lfAuLanes().length}})()")
    ok(st['pa'] == 2 and st['lane'] and st['e'] and st['map'] == MAP0, 'one undo brings it all back', st)
    # Archive the pan lane, then bring it back from the clip dock's Archive
    R("(()=>{window._t=S.tracks.find(t=>t.name==='ArxA');window._c=_t.clips[0];renderHeaders()})()"); pg.wait_for_timeout(200)
    pg.locator(f'.lhd[data-id="{J("_t.id")}"][data-ek="pan"] [data-la="x"]').click(); pg.wait_for_timeout(300)
    pg.locator('#cdB button', has_text='Archive').click(); pg.wait_for_timeout(300)
    st = J("{a:(S.arch||[]).filter(e=>e.kind==='auto').length,pan:!!(_c.env.pan&&_c.env.pan.length)||!!(_c.envL&&_c.envL.pan&&_c.envL.pan.length),lane:_t.lanes.includes('pan')}")
    ok(st['a'] == 1 and not st['pan'] and not st['lane'], 'Archive: out of the song, kept in the archive', st)
    R("arvMenu(400,300)"); pg.wait_for_timeout(250)
    ok('Automation' in J("ctxm.textContent") and 'Pan' in J("ctxm.textContent"), 'archive list shows it under Automation', J("ctxm.textContent")[:200])
    R("closeMenu()")
    R("arxBack(S.arch.find(e=>e.kind==='auto'))"); pg.wait_for_timeout(200)
    st = J("{a:(S.arch||[]).length,pan:(_c.env.pan||[]).length,lane:_t.lanes.includes('pan'),map:lfAuLanes().length}")
    ok(st['a'] == 0 and st['pan'] >= 2 and st['lane'] and st['map'] == MAP0, 'Bring back puts it on its lane again', st)
    # an empty lane closes at once
    pg.locator(f'.lhd[data-id="{J("_t.id")}"][data-ek="cut"] [data-la="x"]').click(); pg.wait_for_timeout(300)
    ok(J("document.getElementById('cdlg').hidden") and not J("_t.lanes.includes('cut')"), 'empty lane: no question, lane closes')
    ok(not logs, 'no page errors', logs[:3])
    b.close()
print('ARX:', 'FAIL ' + ', '.join(FAIL) if FAIL else 'all ok'); sys.exit(1 if FAIL else 0)
