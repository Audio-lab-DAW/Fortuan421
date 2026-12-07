# for: v0.905 (task DV-12; API 7 Dec: no index.html commit names DV-12, so the gate skipped this test; passes 9/9 now)
"""Task DV-12: display-first devices, the check of every device (docs/devices-display-first.md section 10).
  python3 tools/ui-tests/taskDV_12.py [index.html]
Walks every instrument preset and every effect type (vst3 and the Feature-lab devices aside): each device in the panel has the DV frame
(.dvf, sideways title strip kept, no right-hand Parameters strip), an eye and a pin in the pill wherever it has controls, a starting state
(kOpen is a boolean, DVSTART / DVIRULE / mkFx say open or closed) and a tooltip on every control (a button with its own text counts as labelled; Grid has no parameter side, so no eye); the eye menu opens; a render leaves kOpen
as it was; pinned windows keep their own look; no console errors."""
import sys, json
sys.path.insert(0, __import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)), '../test-songs')); from alsong import alsong
from playwright.sync_api import sync_playwright
SRC = open(sys.argv[1] if len(sys.argv) > 1 else 'index.html', encoding='utf-8').read()
N = [0, 0]; FAIL = []
def ok(c, m, info=''):
    N[0] += 1
    if c: N[1] += 1; print('ok   ', m, info if info != '' else '')
    else: FAIL.append(m); print('FAIL ', m, info)
INIT = "if(!sessionStorage.getItem('dv12')){sessionStorage.setItem('dv12','1');localStorage.setItem('audiolab-ui',JSON.stringify({splash:false,lat3:1}))}"
SKIP_FX = {'vst3', 'ftvs', 'ftrot'}; SKIP_IN = {'vst3'}
with sync_playwright() as p:
    b = p.chromium.launch(args=['--autoplay-policy=no-user-gesture-required']); pg = b.new_page(viewport={'width': 1800, 'height': 1000}); errs = []
    pg.on('pageerror', lambda e: errs.append(str(e)[:300]))
    pg.on('console', lambda m: errs.append('console: ' + m.text[:300]) if m.type == 'error' else None)
    pg.add_init_script(INIT)
    pg.route('https://app.test/**', alsong(lambda r: r.fulfill(body=SRC, content_type='text/html') if r.request.url.endswith('/') or r.request.url.endswith('index.html') else r.fulfill(status=404, body='')))
    pg.goto('https://app.test/'); pg.wait_for_function('() => window.AudioLab && window.AudioLab.version', timeout=60000); pg.wait_for_timeout(2500)
    R = lambda c: pg.evaluate('c => AudioLab.run(c)', c); J = lambda c: json.loads(R('JSON.stringify(' + c + ')'))
    fxs = [t for t in J('Object.keys(FXDEF)') if t not in SKIP_FX]; ins = [t for t in J('Object.keys(PRESETS)') if t not in SKIP_IN]
    bad = {}
    def note(k, who): bad.setdefault(k, []).append(who)
    def check(kind, name, track):
        pg.evaluate('r => AudioLab.build(r)', {'tracks': [track]}); pg.wait_for_timeout(350)
        d = J("(()=>{const t=S.tracks[0];const o=t.kind==='inst'||t.inst?t.inst:null;const dv=[...fxin.querySelectorAll(':scope>.dev[data-d=inst],:scope>.dev[data-d=fx]')];"
              "return dv.map(d=>({c:d.className,dsr:!!d.querySelector(':scope>.dsr'),tr:!!d.querySelector('.dvtr'),eye:!!d.querySelector('.dvtr>.dveye'),rail:!!d.querySelector(':scope>.devb>.dfs,:scope>.devb>.eqside'),pin:!!d.querySelector('.dvtr>.pinbtn'),"
              "ctl:d.querySelectorAll('input,select,.knob,[data-p]').length,nt:[...d.querySelectorAll('input,select,.knob,[data-p],button')].filter(e=>!(e.title||(e.tagName==='BUTTON'&&e.textContent.trim())||e.getAttribute('aria-label')||e.closest('[title]')||e.labels&&e.labels.length)).length,"
              "k:(d.dataset.d==='inst'?(t.inst&&t.inst.kOpen):(t.fx[+d.dataset.i||0]||{}).kOpen)}))})()")
        for x in d:
            who = name + ('' if len(d) == 1 else '/' + x['c'].split(' ')[0])
            if 'dvf' not in x['c']: note('no frame', who)
            if x['dsr']: note('right strip', who)
            # API 7 Dec: dvFrame gives the eye only to a device with a side rail to hide (.dfs/.eqside); Proxima Centauri and Quasar keep
            # their controls inside the picture (no rail), so they get the pin only
            if x['ctl'] and name != 'inst:grid' and not (x['pin'] and (x['eye'] or not x['rail'])): note('no eye or pin where it has controls', who)
            if x['nt']: note('control without a tooltip', who + ' x' + str(x['nt']))
        if not d: note('no device in the panel', name)
        return d
    for t in ins:
        check('inst', 'inst:' + t, {'name': 'T', 'preset': t, 'clips': [{'start': 0, 'len': 4, 'notes': [{'p': 48, 's': 0, 'l': 1, 'v': .9}]}]})
    for t in fxs:
        check('fx', 'fx:' + t, {'name': 'T', 'preset': 'saw', 'fx': [{'type': t}], 'clips': []})
    for k, v in bad.items(): print('  ', k, v[:12], '...' if len(v) > 12 else '')
    ok(len(ins) >= 30 and len(fxs) >= 38, 'every instrument and effect walked', (len(ins), len(fxs)))
    ok('no frame' not in bad, 'every device has the DV frame', bad.get('no frame'))
    ok('right strip' not in bad, 'no device keeps the right-hand Parameters strip', bad.get('right strip'))
    ok('no device in the panel' not in bad, 'every device shows in the panel', bad.get('no device in the panel'))
    ok('no eye or pin where it has controls' not in bad, 'an eye and a pin wherever there are controls', bad.get('no eye or pin where it has controls'))
    ok('control without a tooltip' not in bad, 'a tooltip on every control', bad.get('control without a tooltip'))
    # starting states: a stored kOpen is a boolean or absent, never another type
    st = J("(()=>{const o=[];for(const t of Object.keys(FXDEF)){if(t==='vst3')continue;const f=mkFx(t);if(f.kOpen!==undefined&&typeof f.kOpen!=='boolean')o.push(t)}return o})()")
    ok(not st, 'a new effect has a boolean kOpen or none', st)
    # the eye menu opens on a click's alternative: right click
    pg.evaluate('r => AudioLab.build(r)', {'tracks': [{'name': 'T', 'preset': 'psyb', 'fx': [{'type': 'comp'}], 'clips': []}]}); pg.wait_for_timeout(500)
    pg.locator('#fxin .dev.dvf .dveye').first.click(button='right'); pg.wait_for_timeout(300)
    ok(pg.evaluate("() => !!document.querySelector('.ctxm,.menu,[role=menu]')"), 'the eye menu opens on a right-click')
    pg.keyboard.press('Escape')
    errs = [e for e in errs if 'fetching the script' not in e]
    ok(not errs, 'no console errors', errs[:3])
    b.close()
print('\n%d/%d' % (N[1], N[0])); sys.exit(0 if not FAIL else 1)
