"""Task WS-F (lane Q): the song data is out of index.html (the user's 28 Nov decision: the Fractals song is only for testing; D6).
Checks:
  - index.html holds no song data: no DEMO_FRACTALS / DEMO_VOX / DEMO_VOX_FLAC, no FLAC in base64, no vocal sample path, no string
    literal over 100 kB; tools/test-songs/ has the project, fractals.json and the ten FLACs
  - under automation with tools/test-songs served (alsong): the Fractals song opens at start as before, 31 tracks with the
    'Vocals (original)' track of 10 clips, master -10 dB; openDemoFractals() says it is already open
  - the same with the files given as window.AL_TEST_SONGS (what the Electron tests do), nothing served
  - without the files (a plain route): an empty project, no page error, no console error, no toast; openDemoFractals() shows
    a plain message and opens nothing
  - the real start (audiolab-ws-test 1), fresh profile: the start screen, no song loaded, no Fractals request at all
  python3 tools/ui-tests/taskWS_F.py [index.html]"""
# for: task WS-F (lane Q)
import sys, os, json, re
import sys as _ws_sys, os as _ws_os; _ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs')); from alsong import alsong, songs  # task WS-F: the test songs
from playwright.sync_api import sync_playwright
HERE = os.path.dirname(os.path.abspath(__file__)); TS = os.path.join(HERE, '..', 'test-songs')
IDX = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, '..', '..', 'index.html'))
SRC = open(IDX, encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ck(name, ok, info=''):
    N[0] += 1
    if ok: N[1] += 1; print('  ok  ', name, '' if info == '' else info)
    else: FAIL.append(name); print('  FAIL', name, info)

print('index.html')
ck('no DEMO_FRACTALS, DEMO_VOX or DEMO_VOX_FLAC', not re.search(r'DEMO_(FRACTALS|VOX)', SRC))
ck('no FLAC data (fLaC in base64) and no vocal sample path', 'ZkxhQw' not in SRC and 'vox/fractals_vox_' not in SRC)
big = [len(x) for x in re.findall(r"'([A-Za-z0-9+/=]{100000,})'", SRC)]
ck('no base64 string over 100 kB', not big, big)
# task QA 22: the 5 MB limit measured WS-F's cut (7.09 MB with the song, under 5 MB without); the file is 8.6 MB on 6 Dec from other lanes'
# code (52,000 lines; the largest piece a 0.6 MB design-lab data block), with no song data in it, which the checks above and below test.
# What stays of the size check: no data block of 1 MB or more (the song was over 2 MB), and the size is printed.
blocks = [len(x) for x in re.findall(r'^<script type="text/plain"[^>]*>(.*?)</script>', SRC, re.S | re.M)] + [len(x) for x in re.findall(r"'([^'\n]{1000000,})'", SRC)]
ck('no data block of 1 MB or more (file %.2f MB, was 7.09 MB with the song)' % (len(SRC.encode('utf-8')) / 1e6), all(b < 1e6 for b in blocks), max(blocks or [0]))
M = json.load(open(os.path.join(TS, 'fractals.json')))
ck('tools/test-songs has the project, fractals.json and 10 FLACs', os.path.isfile(os.path.join(TS, M['file'])) and len(M['vox']) == 10 and all(os.path.isfile(os.path.join(TS, p)) and open(os.path.join(TS, p), 'rb').read(4) == b'fLaC' for _, p in M['vox']))

PLAIN = lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') else r.fulfill(status=404, body='')
TOASTS = "window.__toasts=[];new MutationObserver(()=>{const t=document.getElementById('toast');const L=[t&&t.classList.contains('show')?t.textContent:''].concat([...document.querySelectorAll('.ovn .ovnT')].map(e=>e.querySelector('.ntfH')?[...e.children].map(c=>c.textContent).join(' '):e.textContent));for(const x of L)if(x&&!__toasts.includes(x))__toasts.push(x)}).observe(document,{subtree:true,childList:true,characterData:true});"  # task QA 22: toast() goes to the notification stack (.ovn .ovnT) since OV5 (v0.348); task NTFX (v1.375) splits a long text into a bold head + body, read back joined by a space (task RGX)

def run(p, label, handler, init='', wait_song=True):
    ctx = p.new_context(viewport={'width': 1254, 'height': 651}, device_scale_factor=1.75)
    ctx.route('https://app.test/**', handler)
    ctx.add_init_script(TOASTS + init)
    pg = ctx.new_page(); errs, cons, reqs = [], [], []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.on('console', lambda m: cons.append(m.text[:200]) if m.type == 'error' and 'Failed to load resource' not in m.text and 'fetching the script' not in m.text else None)
    pg.on('request', lambda q: reqs.append(q.url) if 'test-songs' in q.url else None)
    pg.goto('https://app.test/'); pg.wait_for_function('()=>window.AudioLab&&window.AudioLab.version', timeout=120000)
    R = lambda c: pg.evaluate('c=>AudioLab.run(c)', c)
    J = lambda c: json.loads(R('JSON.stringify(' + c + ')'))
    if wait_song:
        try: pg.wait_for_function("()=>AudioLab.run('!!(FRX.ready&&PJ.list.length&&!PJ.list.some(p=>p.frxHold))')", timeout=60000)
        except Exception: pass
    pg.wait_for_timeout(1500)
    return ctx, pg, R, J, errs, cons, reqs

SONG = "(()=>{const v=S.tracks.find(t=>t.name==='Vocals (original)');return{name:curP().name,n:S.tracks.length,master:S.master,vox:v?v.clips.length:0,voxBuf:v?v.clips.every(c=>BUFS.has(c.buf)):false}})()"
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required'])

    print('automation, tools/test-songs served')
    ctx, pg, R, J, errs, cons, reqs = run(b, 'served', alsong(PLAIN))
    s = J(SONG)
    ck('the Fractals song opens at start: 31 tracks, master -10 dB', s['name'] == 'Fractals_remake' and s['n'] == 31 and s['master'] == -10, s)
    ck('its Vocals (original) track has 10 clips with their audio', s['vox'] == 10 and s['voxBuf'], s)
    ck('the files came from tools/test-songs (fractals.json, the project, 10 FLACs)', len(set(reqs)) == 12, len(set(reqs)))
    R("openDemoFractals();0"); pg.wait_for_timeout(800)
    ck('openDemoFractals() says it is already open', any('already open' in t for t in J('__toasts')), J('__toasts'))
    ck('no page or console errors', not errs and not cons, errs + cons); ctx.close()

    print('automation, files as window.AL_TEST_SONGS, nothing served')
    ctx, pg, R, J, errs, cons, reqs = run(b, 'given', PLAIN, init='window.AL_TEST_SONGS=' + json.dumps(songs()) + ';')
    s = J(SONG)
    ck('the Fractals song opens from AL_TEST_SONGS, with its vocals', s['name'] == 'Fractals_remake' and s['n'] == 31 and s['vox'] == 10 and s['voxBuf'], s)
    ck('nothing was fetched', not reqs, reqs)
    ck('no page or console errors', not errs and not cons, errs + cons); ctx.close()

    print('automation, no test song files')
    ctx, pg, R, J, errs, cons, reqs = run(b, 'none', PLAIN)
    st = J("({tabs:PJ.list.map(p=>p.name),n:S.tracks.length,hold:PJ.list.some(p=>p.frxHold)})")
    ck('an empty project instead (one tab, no tracks, no placeholder left)', st['tabs'] == ['Untitled'] and st['n'] == 0 and not st['hold'], st)
    OLD = 'Demo song loaded. Press space to play. Right-click a clip, a track or empty space for options.'   # the automation start's own toast (firstRun, unchanged)
    LITE = lambda L: [t for t in L if not t.startswith('Light mode is on')]   # task QA 22: the first-start glass check's note on a 2-core runner (not about the song)
    T0 = [t for t in LITE(J('__toasts')) if t != OLD]
    ck('no toast at start about the song (only the automation start\'s usual one)', not T0, J('__toasts'))
    R("openDemoFractals();0"); pg.wait_for_timeout(1500)
    ck('openDemoFractals() shows a plain message and opens nothing', [t for t in LITE(J('__toasts')) if t != OLD] == ['The Fractals song is a test song and is not part of the app.'] and J('PJ.list.length') == 1, (J('__toasts'), J('PJ.list.length')))
    ck('no page or console errors', not errs and not cons, errs + cons); ctx.close()

    print('the real start (fresh profile)')
    ctx, pg, R, J, errs, cons, reqs = run(b, 'real', alsong(PLAIN), init="localStorage.setItem('audiolab-ws-test','1');", wait_song=False)
    pg.wait_for_timeout(2500)
    st = J("({on:WS.on,tabs:PJ.list.map(p=>p.name),fr:PJ.list.some(p=>p.file===FRX_FILE)})")
    ck('the start screen, no Fractals song, one Untitled project', st['on'] and not st['fr'] and st['tabs'] == ['Untitled'], st)
    ck('the app asked for no test song file', not reqs, reqs)
    # R0: a stored project the current format cannot open is not listed; one that still fails to open gets a plain message
    R("localStorage.setItem('audiolab-saved',JSON.stringify([{name:'Old format',t:Date.now(),S:{bpm:120,tracks:[{name:'x'}]}},{name:'Good one',t:Date.now()-5,S:{bpm:120,tracks:[{name:'y',kind:'inst',clips:[{start:0,len:4,notes:[]}]}]}}]));wsFill&&wsFill();0")
    names = J("wsRecent().map(r=>r.name)")
    ck('R0: a project in an old format is not listed, a good one is', 'Old format' not in names and 'Good one' in names, names)
    R("window.__sp=switchProject;switchProject=()=>{throw new Error('broken project')};window.__nt=wsNewTab;wsNewTab=()=>{throw new Error('broken project')};0")
    R("wsGo(wsRecent().find(r=>r.name==='Good one'));0"); pg.wait_for_timeout(600)
    R("switchProject=window.__sp;wsNewTab=window.__nt;0")
    # task QA 22: the message names Fortuan since task FB (v0.610)
    ck('R0: a project that fails to open gets a plain message, no page error', 'This project could not be opened. It was made with an older Fortuan.' in J('__toasts') and not errs, (J('__toasts'), errs))
    ck('no page or console errors', not errs and not cons, errs + cons); ctx.close()
    b.close()

print('\ntaskWS_F: %d/%d' % (N[1], N[0]) + ('' if not FAIL else '  FAILED: ' + '; '.join(FAIL)))
sys.exit(1 if FAIL else 0)
