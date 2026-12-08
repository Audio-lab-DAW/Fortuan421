#!/usr/bin/env python3
# for: task GEM-17
# target: task OV H12 (lane F, overlays: mixer view picker, v0.380)
"""Task OV H12 (lane F, overlays — mixer view picker #w9m):
   - Hovering a strip's picture (#mixWin canvas.mxv) shows the illustrated tip
     ("Strip picture" / "Right-click to change the view" + TV.w9v SVG).
   - Right-clicking a strip's picture opens #w9m (role="menu", fixed, z-index 9790,
     glass menu face in GLFSEL with backdrop-filter: none) with a 3 x 2 grid of
     84 x 84 px square live-preview tiles (Waveform, Level meters, Spectrum,
     Spectrogram, Stereo field, Fun), blue active border on the current view,
     live canvas.w9pc previews painted by drawMixer, and the corner arrow on Fun.
   - Clicking another tile sets that strip's own view (t.mxv / S.mxvM), closes
     #w9m, and on reopen shows the "own" header badge and "Like mixer" button.
   - Clicking the Fun tile's corner arrow (.w9ar[data-w9o="fun"]) replaces the
     tiles in place (same #w9m glass node) with the 5 illustrated Fun views
     (Fireflies, Liquid, Kaleido, Balls, Fountain), with a Back button returning
     to the main tiles; clicking an animation sets mxOpt('fun', 'anim') and
     switches the channel/mixer to 'fun'.
   - Pan row (Auto, Slider, Half, Full) with 40x24 SVG icons updates mxsO().panst
     without closing #w9m; right-clicking a strip's .mxp uses the same 40x24
     W9PAN icons.
   - Footer actions: "All channels" (sets UI.mxView and clears per-strip choices),
     "Like mixer" (drops that strip's own choice), and #mxVw header button global
     mode ("Every channel", hint when w9Own() == 0, "Reset <n>" when w9Own() > 0).
   - Right-clicking a tile inside #w9m opens its colour/options #ctxm while
     keeping #w9m open; first Escape closes #ctxm only, second closes #w9m.
   - Viewport clamping, outside pointerdown close, invalid track id safety,
     auto-close when #mixWin hides, Solid glass / Light performance mode / Light
     theme compatibility, and zero console or page errors.
   python3 tools/ui-tests/taskOV_H12.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'task OV H12' not in SRC:
    print('OV H12 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1}))"
    "}"
)
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:300]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'Failed to load resource' not in m.text
        ) or (
            m.type == 'warning'
            and 'nominal range' not in m.text
            and 'GPU stall' not in m.text
            and 'willReadFrequently' not in m.text
        ):
            logs.append(m.type + ': ' + m.text[:200])

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
               if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R


J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

HELPERS_JS = r"""(() => {
  window.__ovh12RGBA = function(str) {
    const m = String(str || '').match(/rgba?\(\s*([\d.]+)\s*,\s*([\d.]+)\s*,\s*([\d.]+)(?:\s*,\s*([\d.]+))?\s*\)/i);
    if (!m) return null;
    return [parseFloat(m[1]), parseFloat(m[2]), parseFloat(m[3]), m[4] === undefined ? 1 : parseFloat(m[4])];
  };

  window.__ovh12Inspect = function() {
    const m = document.getElementById('w9m');
    const out = {
      exists: !!m,
      inBody: !!(m && m.parentElement === document.body),
      sameRef: !!(m && W9.m === m),
      w9Id: W9.id === undefined ? null : W9.id,
      pvCount: Array.isArray(W9.pv) ? W9.pv.length : -1,
      glfMenu: Array.isArray(GLFSEL) && GLFSEL.some(e => e[0] === '#w9m' && e[1] === 'menu'),
    };
    if (!m) return out;
    const cs = getComputedStyle(m);
    const mr = m.getBoundingClientRect();
    const grid = m.querySelector('.w9g');
    const gcs = grid ? getComputedStyle(grid) : null;
    const hdrB = m.querySelector('.w9h b');
    const hdrOwn = m.querySelector('.w9h i');
    const backBtn = m.querySelector('.w9h button.w9bk[data-w9o="back"]');
    const mainTiles = [...m.querySelectorAll('.w9t[data-w9v]')].map(b => {
      const r = b.getBoundingClientRect();
      const bcs = getComputedStyle(b);
      const cv = b.querySelector('canvas.w9pc');
      const sp = b.querySelector('span');
      const ar = b.parentElement ? b.parentElement.querySelector('button.w9ar[data-w9o="fun"]') : null;
      return {
        k: b.dataset.w9v,
        label: sp ? sp.textContent : '',
        on: b.classList.contains('on'),
        w: r.width,
        h: r.height,
        borderColor: bcs.borderTopColor,
        borderRGBA: window.__ovh12RGBA(bcs.borderTopColor),
        hasCanvas: !!cv,
        cvId: cv ? cv.dataset.id : null,
        cvHk: cv ? cv.dataset.hk : null,
        cvV: cv ? cv.dataset.v : null,
        cvW: cv ? cv.width : 0,
        cvH: cv ? cv.height : 0,
        hasMxh: !!(cv && MXH.has(cv.dataset.hk)),
        hasFunArrow: !!ar,
        arrowAria: ar ? ar.getAttribute('aria-label') : null,
        arrowSvg: !!(ar && ar.querySelector('svg')),
      };
    });
    const funTiles = [...m.querySelectorAll('.w9t[data-w9f]')].map(b => {
      const r = b.getBoundingClientRect();
      const sv = b.querySelector('svg.w9il');
      const sp = b.querySelector('span');
      return {
        k: b.dataset.w9f,
        label: sp ? sp.textContent : '',
        on: b.classList.contains('on'),
        w: r.width,
        h: r.height,
        hasSvg: !!sv,
        viewBox: sv ? sv.getAttribute('viewBox') : null,
        svgKids: sv ? sv.children.length : 0,
      };
    });
    const panSec = m.querySelector('.w9s');
    const panGrid = m.querySelector('.w9p');
    const panBtns = [...m.querySelectorAll('.w9p button[data-w9p]')].map(b => {
      const sv = b.querySelector('svg');
      const sp = b.querySelector('span');
      return {
        k: b.dataset.w9p,
        label: sp ? sp.textContent : '',
        on: b.classList.contains('on'),
        hasSvg: !!sv,
        viewBox: sv ? sv.getAttribute('viewBox') : null,
        svgKids: sv ? sv.children.length : 0,
      };
    });
    const footBtns = [...m.querySelectorAll('.w9f button[data-w9a]')].map(b => {
      const sv = b.querySelector('svg');
      return {
        a: b.dataset.w9a,
        text: b.textContent.trim(),
        hasSvg: !!sv,
        viewBox: sv ? sv.getAttribute('viewBox') : null,
      };
    });
    const footHint = m.querySelector('.w9f .w9hint');
    out.menu = {
      role: m.getAttribute('role'),
      position: cs.position,
      zIndex: cs.zIndex,
      borderRadius: cs.borderTopLeftRadius,
      backdropFilter: cs.backdropFilter,
      bg: cs.backgroundColor,
      bgRGBA: window.__ovh12RGBA(cs.backgroundColor),
      rect: { left: mr.left, top: mr.top, right: mr.right, bottom: mr.bottom, w: mr.width, h: mr.height },
      gridCols: gcs ? gcs.gridTemplateColumns.split(/\s+/).filter(Boolean).length : 0,
      title: hdrB ? hdrB.textContent : null,
      ownBadge: hdrOwn ? hdrOwn.textContent : null,
      backBtn: backBtn ? { text: backBtn.textContent.trim(), aria: backBtn.getAttribute('aria-label'), hasSvg: !!backBtn.querySelector('svg') } : null,
      mainTiles,
      funTiles,
      panHeader: panSec ? panSec.textContent : null,
      panGridCols: panGrid ? getComputedStyle(panGrid).gridTemplateColumns.split(/\s+/).filter(Boolean).length : 0,
      panBtns,
      footBtns,
      footHint: footHint ? footHint.textContent.trim() : null,
    };
    return out;
  };

  window.__ovh12CanvasBox = function(id) {
    const w = document.getElementById('mixWin');
    if (!w || w.hidden) return null;
    const cv = w.querySelector('canvas.mxv[data-id="' + id + '"]');
    if (!cv) return null;
    const r = cv.getBoundingClientRect();
    return { x: r.left, y: r.top, w: r.width, h: r.height, cx: r.left + r.width / 2, cy: r.top + r.height * 0.35 };
  };
})()"""


with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    R(HELPERS_JS)

    # Save initial UI & song mixer view state for clean restoration
    R(r"""(() => {
      window.__ovh12Save = {
        mxView: UI.mxView,
        mxOpt: UI.mxOpt ? JSON.parse(JSON.stringify(UI.mxOpt)) : null,
        mxs: UI.mxs ? JSON.parse(JSON.stringify(UI.mxs)) : null,
        mxCompact: UI.mxCompact,
        gl: UI.gl ? JSON.parse(JSON.stringify(UI.gl)) : null,
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan,
        mxvM: S.mxvM,
        trackMxv: S.tracks.map(t => [t.id, t.mxv]),
      };
    })()""")

    # Ensure at least two non-master tracks exist and open the Mixer in standard non-compact view
    setup = J(R, r"""(() => {
      while (S.tracks.length < 2) S.tracks.push(mkTrack('inst', 'saw', 'OVH12 Track ' + (S.tracks.length + 1)));
      delete S.mxvM;
      for (const t of S.tracks) delete t.mxv;
      UI.mxView = 'wave';
      mxSet('fun', 'anim', 'fly');
      UI.mxCompact = false;
      mxsSet('view', 1);
      mxsSet('pan', 1);
      mxsSet('panst', 'auto');
      openMixer();
      const w = document.getElementById('mixWin');
      if (w) w.classList.remove('mxcmp', 'mxnov', 'mxnopan');
      renderMixer();
      w9VwLabel();
      return {
        open: !!(w && !w.hidden),
        t0: { id: S.tracks[0].id, name: S.tracks[0].name },
        t1: { id: S.tracks[1].id, name: S.tracks[1].name },
        mxvCount: w ? w.querySelectorAll('canvas.mxv').length : 0,
        hasMxVw: !!document.getElementById('mxVw'),
        menuAtBoot: !!document.getElementById('w9m'),
        tipEntry: TIPS['#mixWin canvas.mxv'] || null,
        hasTvW9v: !!(TV && TV.w9v && TV.w9v.includes('viewBox="0 0 130 44"')),
      };
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(setup['open'] and setup['mxvCount'] >= 3 and setup['hasMxVw'] and not setup['menuAtBoot']
       and setup['tipEntry'] == 'Strip picture|Right-click to change the view|w9v'
       and setup['hasTvW9v'],
       'Mixer opens with strip pictures, #mxVw button, TIPS/TV.w9v hover entry, and no #w9m before opening',
       setup)

    t0_id = setup['t0']['id']
    t0_name = setup['t0']['name']
    t1_id = setup['t1']['id']

    # =========================================================================
    # 1. Hover tip on a strip's picture (#mixWin canvas.mxv -> TV.w9v)
    # =========================================================================
    box0 = J(R, f"window.__ovh12CanvasBox({json.dumps(t0_id)})")
    ok(box0 is not None and box0['w'] > 10 and box0['h'] > 10,
       'First track strip canvas.mxv has a visible bounding box', box0)

    pg.mouse.move(12, 12)
    R("tipHide();")
    pg.wait_for_timeout(120)
    pg.mouse.move(box0['cx'], box0['cy'], steps=4)
    pg.wait_for_function(
        "() => { const t = document.getElementById('tip'); return !!t && t.classList.contains('on') && t.textContent.includes('Right-click to change the view'); }",
        timeout=4000,
    )
    tip_info = J(R, r"""(() => {
      const t = document.getElementById('tip');
      const nm = t && t.querySelector('.ovtn span');
      const tx = t && t.querySelector('.ovtx');
      const sv = t && t.querySelector('.tv svg');
      const sr = sv ? sv.getBoundingClientRect() : null;
      return {
        on: !!(t && t.classList.contains('on') && t.classList.contains('ovt3')),
        nm: nm ? nm.textContent.trim() : '',
        tx: tx ? tx.textContent.trim() : '',
        viewBox: sv ? sv.getAttribute('viewBox') : null,
        svgW: sr ? sr.width : 0,
        svgH: sr ? sr.height : 0,
      };
    })()""")
    R("tipHide();")
    pg.mouse.move(12, 12)
    ok(tip_info['on'] and tip_info['nm'] == 'Strip picture'
       and tip_info['tx'] == 'Right-click to change the view'
       and tip_info['viewBox'] == '0 0 130 44'
       and tip_info['svgW'] > 10 and tip_info['svgH'] > 10,
       'Hovering a strip picture shows the illustrated tip "Strip picture" / "Right-click to change the view" (TV.w9v)',
       tip_info)

    # =========================================================================
    # 2. Right-click strip picture opens #w9m (3x2 square tiles, live previews,
    #    blue active frame, Fun corner arrow, Pan row, All channels button)
    # =========================================================================
    R("for (const k of [...MXH.keys()]) if (k.startsWith('w9:')) MXH.delete(k); PM3A.rest = 0; LINT = performance.now();")
    pg.mouse.click(box0['cx'], box0['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    # Wait for drawMixer to fit and paint all 6 live W9.pv preview canvases
    pg.wait_for_function(
        "() => AudioLab.run('Array.isArray(W9.pv) && W9.pv.length === 6 && W9.pv.every(c => MXH.has(c.dataset.hk) && c.width === c.height && c.width >= 80 && c.width <= 200)')",
        timeout=4000,
    )
    st1 = J(R, "window.__ovh12Inspect()")
    m1 = st1.get('menu', {})
    tiles = m1.get('mainTiles', [])
    tile_keys = [x['k'] for x in tiles]
    tile_labels = [x['label'] for x in tiles]
    on_tiles = [x['k'] for x in tiles if x['on']]
    wave_rgba = tiles[0]['borderRGBA'] if tiles else None
    fun_arrows = [x['k'] for x in tiles if x['hasFunArrow']]
    fun_tile = next((x for x in tiles if x['k'] == 'fun'), None)

    ok(st1['exists'] and st1['inBody'] and st1['sameRef'] and st1['w9Id'] == t0_id
       and st1['glfMenu'] and m1['role'] == 'menu'
       and m1['position'] == 'fixed' and m1['zIndex'] == '9790'
       and m1['borderRadius'] == '14px' and m1['backdropFilter'] == 'none'
       and m1['title'] == t0_name and m1['ownBadge'] is None,
       'Right-click on strip picture opens #w9m glass menu face (role="menu", z-index 9790, no CSS backdrop-filter, track title, no "own" badge)',
       {'id': st1['w9Id'], 'glf': st1['glfMenu'], 'role': m1.get('role'), 'z': m1.get('zIndex'),
        'bf': m1.get('backdropFilter'), 'title': m1.get('title'), 'own': m1.get('ownBadge')})

    ok(m1['gridCols'] == 3 and len(tiles) == 6
       and tile_keys == ['wave', 'meter', 'spec', 'sgram', 'stereo', 'fun']
       and tile_labels == ['Waveform', 'Level meters', 'Spectrum', 'Spectrogram', 'Stereo field', 'Fun']
       and all(abs(x['w'] - 84) < 1.5 and abs(x['h'] - 84) < 1.5 for x in tiles)
       and on_tiles == ['wave']
       and wave_rgba is not None and wave_rgba[0] == 76 and wave_rgba[1] == 141 and wave_rgba[2] == 255
       and all(x['hasCanvas'] and x['cvId'] == 'master' and x['cvHk'] == 'w9:' + x['k']
               and x['cvV'] == x['k'] and x['hasMxh']
               and x['cvW'] == x['cvH'] and 80 <= x['cvW'] <= 200 for x in tiles)
       and fun_arrows == ['fun'] and fun_tile is not None
       and fun_tile['arrowAria'] == 'Fun views' and fun_tile['arrowSvg'],
       'Main picker has 3x2 grid of 84x84 square live-preview tiles, blue frame on active tile, and Fun corner arrow',
       {'cols': m1['gridCols'], 'keys': tile_keys, 'on': on_tiles, 'border': wave_rgba,
        'pvSizes': [(x['cvW'], x['cvH']) for x in tiles], 'funArrows': fun_arrows})

    pan_btns = m1.get('panBtns', [])
    foot_btns = m1.get('footBtns', [])
    ok(m1['panHeader'] == 'Pan' and m1['panGridCols'] == 4
       and [(x['k'], x['label'], x['on']) for x in pan_btns] == [
           ('auto', 'Auto', True), ('slider', 'Slider', False),
           ('half', 'Half', False), ('full', 'Full', False),
       ]
       and all(x['hasSvg'] and x['viewBox'] == '0 0 40 24' and x['svgKids'] >= 2 for x in pan_btns)
       and len(foot_btns) == 1 and foot_btns[0]['a'] == 'all'
       and foot_btns[0]['text'] == 'All channels'
       and foot_btns[0]['hasSvg'] and foot_btns[0]['viewBox'] == '0 0 18 18',
       'Pan row shows Auto/Slider/Half/Full with 40x24 icons and footer shows only "All channels" when strip follows mixer',
       {'pan': [(x['k'], x['label'], x['on'], x['viewBox']) for x in pan_btns], 'foot': foot_btns})

    # =========================================================================
    # 3. Picking a tile changes only that strip; reopen shows "own" + "Like mixer"
    # =========================================================================
    pg.locator('#w9m .w9t[data-w9v="spec"]').click()
    pg.evaluate(WAIT_FRAME)
    after_spec = J(R, f"""({{
      open: !!document.getElementById('w9m'),
      w9mNull: W9.m === null && W9.pv === null,
      t0View: w9VOf({json.dumps(t0_id)}),
      t0Own: (S.tracks.find(q => q.id === {json.dumps(t0_id)}) || {{}}).mxv || null,
      t1View: w9VOf({json.dumps(t1_id)}),
      masterView: w9VOf('master'),
      globalView: UI.mxView,
      ownCount: w9Own(),
    }})""")
    ok(not after_spec['open'] and after_spec['w9mNull']
       and after_spec['t0View'] == 'spec' and after_spec['t0Own'] == 'spec'
       and after_spec['t1View'] == 'wave' and after_spec['masterView'] == 'wave'
       and after_spec['globalView'] == 'wave' and after_spec['ownCount'] == 1,
       'Clicking Spectrum tile sets only that strip to "spec" and closes #w9m cleanly',
       after_spec)

    pg.mouse.click(box0['cx'], box0['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    st_own = J(R, "window.__ovh12Inspect()")
    m_own = st_own['menu']
    own_foot = [(x['a'], x['text'], x['hasSvg'], x['viewBox']) for x in m_own['footBtns']]
    ok(st_own['exists'] and m_own['ownBadge'] == 'own'
       and [x['k'] for x in m_own['mainTiles'] if x['on']] == ['spec']
       and own_foot == [
           ('all', 'All channels', True, '0 0 18 18'),
           ('reset', 'Like mixer', True, '0 0 18 18'),
       ],
       'Reopening #w9m on customized strip highlights Spectrum, shows "own" badge, and adds "Like mixer" button',
       {'own': m_own['ownBadge'], 'on': [x['k'] for x in m_own['mainTiles'] if x['on']], 'foot': own_foot})

    # =========================================================================
    # 4. Fun sub-menu (in-place replacement on same glass node, 5 SVG tiles, Back)
    # =========================================================================
    R("window.__ovh12Ref = document.getElementById('w9m');")
    pg.locator('#w9m .w9ar[data-w9o="fun"]').click()
    pg.evaluate(WAIT_FRAME)
    st_fun = J(R, "Object.assign(window.__ovh12Inspect(), { sameDomNode: document.getElementById('w9m') === window.__ovh12Ref })")
    mf = st_fun['menu']
    ftiles = mf['funTiles']
    ok(st_fun['exists'] and st_fun['sameDomNode'] and st_fun['pvCount'] == 0
       and mf['backBtn'] is not None and mf['backBtn']['text'] == 'Fun'
       and mf['backBtn']['aria'] == 'Back' and mf['backBtn']['hasSvg']
       and len(mf['mainTiles']) == 0 and len(mf['panBtns']) == 0
       and [(x['k'], x['label']) for x in ftiles] == [
           ('fly', 'Fireflies'), ('liq', 'Liquid'), ('kal', 'Kaleido'),
           ('ball', 'Balls'), ('fount', 'Fountain'),
       ]
       and all(abs(x['w'] - 84) < 1.5 and abs(x['h'] - 84) < 1.5
               and x['hasSvg'] and x['viewBox'] == '0 0 64 64' and x['svgKids'] >= 2
               and not x['on'] for x in ftiles),
       'Fun arrow opens illustrated 5-tile sub-menu (Fireflies..Fountain) inside the same #w9m glass node with Back button',
       {'sameNode': st_fun['sameDomNode'], 'back': mf['backBtn'],
        'tiles': [(x['k'], x['label'], x['svgKids'], x['on']) for x in ftiles]})

    # Back button restores main tiles in the same #w9m node
    pg.locator('#w9m button.w9bk[data-w9o="back"]').click()
    pg.evaluate(WAIT_FRAME)
    st_back = J(R, "Object.assign(window.__ovh12Inspect(), { sameDomNode: document.getElementById('w9m') === window.__ovh12Ref })")
    ok(st_back['exists'] and st_back['sameDomNode'] and st_back['pvCount'] == 6
       and len(st_back['menu']['mainTiles']) == 6 and len(st_back['menu']['funTiles']) == 0
       and [x['k'] for x in st_back['menu']['mainTiles'] if x['on']] == ['spec']
       and len(st_back['menu']['panBtns']) == 4,
       'Back button restores the 6 main tiles, W9.pv previews, and Pan row in the same #w9m node',
       {'sameNode': st_back['sameDomNode'], 'pv': st_back['pvCount'], 'main': len(st_back['menu']['mainTiles'])})

    # Pick Kaleido from Fun sub-menu -> sets fun anim + switches strip to 'fun'
    pg.locator('#w9m .w9ar[data-w9o="fun"]').click()
    pg.evaluate(WAIT_FRAME)
    pg.locator('#w9m .w9t[data-w9f="kal"]').click()
    pg.evaluate(WAIT_FRAME)
    after_kal = J(R, f"""({{
      open: !!document.getElementById('w9m'),
      anim: mxOpt('fun', 'anim'),
      t0View: w9VOf({json.dumps(t0_id)}),
      globalView: UI.mxView,
    }})""")
    ok(not after_kal['open'] and after_kal['anim'] == 'kal'
       and after_kal['t0View'] == 'fun' and after_kal['globalView'] == 'wave',
       'Picking Kaleido in Fun sub-menu sets animation to "kal", switches strip to "fun", and closes #w9m',
       after_kal)

    # Reopen -> Fun is active -> enter Fun sub-menu -> Kaleido is highlighted (.on) -> pick Fountain
    pg.mouse.click(box0['cx'], box0['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    fun_active_main = J(R, "[...document.querySelectorAll('#w9m .w9t[data-w9v].on')].map(b => b.dataset.w9v)")
    pg.locator('#w9m .w9ar[data-w9o="fun"]').click()
    pg.evaluate(WAIT_FRAME)
    fun_active_sub = J(R, "[...document.querySelectorAll('#w9m .w9t[data-w9f].on')].map(b => b.dataset.w9f)")
    pg.locator('#w9m .w9t[data-w9f="fount"]').click()
    pg.evaluate(WAIT_FRAME)
    after_fount = J(R, "({open: !!document.getElementById('w9m'), anim: mxOpt('fun', 'anim')})")
    ok(fun_active_main == ['fun'] and fun_active_sub == ['kal']
       and not after_fount['open'] and after_fount['anim'] == 'fount',
       'Fun sub-menu highlights active animation ("kal") when strip is on Fun and switches to "fount" on click',
       {'mainOn': fun_active_main, 'subOn': fun_active_sub, 'after': after_fount})

    # =========================================================================
    # 5. Pan row buttons (stay open), "Like mixer", Master strip & "All channels"
    # =========================================================================
    pg.mouse.click(box0['cx'], box0['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    pan_steps = []
    for pk in ('half', 'full', 'slider', 'auto'):
        pg.locator(f'#w9m .w9p button[data-w9p="{pk}"]').click()
        pg.evaluate(WAIT_FRAME)
        ps = J(R, "({open: !!document.getElementById('w9m'), panst: mxsO().panst, on: [...document.querySelectorAll('#w9m .w9p button.on')].map(b => b.dataset.w9p)})")
        pan_steps.append((pk, ps['open'], ps['panst'], ps['on']))
    ok(all(op and pst == pk and on == [pk] for pk, op, pst, on in pan_steps),
       'Pan row buttons (Half, Full, Slider, Auto) update mxsO().panst and .on highlight without closing #w9m',
       pan_steps)

    # Click "Like mixer" -> removes strip's own view
    pg.locator('#w9m .w9f button[data-w9a="reset"]').click()
    pg.evaluate(WAIT_FRAME)
    after_reset = J(R, f"({{open: !!document.getElementById('w9m'), t0Own: (S.tracks.find(q => q.id === {json.dumps(t0_id)}) || {{}}).mxv || null, t0View: w9VOf({json.dumps(t0_id)}), ownCount: w9Own()}})")
    ok(not after_reset['open'] and after_reset['t0Own'] is None
       and after_reset['t0View'] == 'wave' and after_reset['ownCount'] == 0,
       '"Like mixer" drops the strip override so it follows UI.mxView again', after_reset)

    # Master strip right-click -> pick Spectrogram -> reopen & click "All channels"
    box_m = J(R, "window.__ovh12CanvasBox('master')")
    pg.mouse.click(box_m['cx'], box_m['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    m_hdr = J(R, "({title: document.querySelector('#w9m .w9h b')?.textContent, own: !!document.querySelector('#w9m .w9h i'), id: W9.id})")
    pg.locator('#w9m .w9t[data-w9v="sgram"]').click()
    pg.evaluate(WAIT_FRAME)
    m_set = J(R, "({mxvM: S.mxvM || null, mView: w9VOf('master'), globalView: UI.mxView, own: w9Own()})")

    # Also give t0 its own view, then use Master's "All channels" to apply 'sgram' everywhere and drop overrides
    R(f"S.tracks.find(q => q.id === {json.dumps(t0_id)}).mxv = 'meter';")
    pg.mouse.click(box_m['cx'], box_m['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    pg.locator('#w9m .w9f button[data-w9a="all"]').click()
    pg.evaluate(WAIT_FRAME)
    after_all = J(R, f"({{open: !!document.getElementById('w9m'), globalView: UI.mxView, mxvM: S.mxvM || null, own: w9Own(), t0View: w9VOf({json.dumps(t0_id)}), vwLabel: document.querySelector('#mxVw span')?.textContent}})")
    ok(m_hdr['title'] == 'Master' and not m_hdr['own'] and m_hdr['id'] == 'master'
       and m_set['mxvM'] == 'sgram' and m_set['mView'] == 'sgram' and m_set['globalView'] == 'wave' and m_set['own'] == 1
       and not after_all['open'] and after_all['globalView'] == 'sgram' and after_all['mxvM'] is None
       and after_all['own'] == 0 and after_all['t0View'] == 'sgram' and after_all['vwLabel'] == 'Spectrogram',
       'Master right-click sets S.mxvM, and "All channels" promotes it to UI.mxView, drops all overrides, and updates #mxVw',
       {'hdr': m_hdr, 'set': m_set, 'all': after_all})

    # =========================================================================
    # 6. Global #mxVw button ("Every channel", hint vs "Reset N") + Pan ctxm icons
    # =========================================================================
    pg.locator('#mxVw').click()
    pg.evaluate(WAIT_FRAME)
    g1 = J(R, "window.__ovh12Inspect()")
    ok(g1['exists'] and g1['w9Id'] is None and g1['menu']['title'] == 'Every channel'
       and g1['menu']['ownBadge'] is None
       and [x['k'] for x in g1['menu']['mainTiles'] if x['on']] == ['sgram']
       and len(g1['menu']['footBtns']) == 0
       and g1['menu']['footHint'] == 'Right-click a strip’s picture for one channel',
       '#mxVw opens global "Every channel" picker with footer hint when no strip has its own view',
       {'id': g1['w9Id'], 'title': g1['menu']['title'], 'hint': g1['menu']['footHint'], 'foot': g1['menu']['footBtns']})

    pg.locator('#w9m .w9t[data-w9v="meter"]').click()
    pg.evaluate(WAIT_FRAME)
    after_g = J(R, "({open: !!document.getElementById('w9m'), globalView: UI.mxView, vwLabel: document.querySelector('#mxVw span')?.textContent})")
    ok(not after_g['open'] and after_g['globalView'] == 'meter' and after_g['vwLabel'] == 'Level meters',
       'Clicking Level meters in global #mxVw picker sets UI.mxView and updates #mxVw label', after_g)

    # Set 2 per-strip overrides, reopen #mxVw -> "Reset 2" clears them
    R(f"S.tracks.find(q => q.id === {json.dumps(t0_id)}).mxv = 'wave'; S.mxvM = 'stereo';")
    pg.locator('#mxVw').click()
    pg.evaluate(WAIT_FRAME)
    g2 = J(R, "window.__ovh12Inspect()")
    pg.locator('#w9m .w9f button[data-w9a="clear"]').click()
    pg.evaluate(WAIT_FRAME)
    after_clr = J(R, "({open: !!document.getElementById('w9m'), own: w9Own(), mxvM: S.mxvM || null})")
    ok(g2['menu']['footHint'] is None and len(g2['menu']['footBtns']) == 1
       and g2['menu']['footBtns'][0]['a'] == 'clear' and g2['menu']['footBtns'][0]['text'] == 'Reset 2'
       and not after_clr['open'] and after_clr['own'] == 0 and after_clr['mxvM'] is None,
       'Global #mxVw picker shows "Reset 2" when 2 strips have custom views and clears them on click',
       {'foot': g2['menu']['footBtns'], 'after': after_clr})

    # Right-clicking a strip's pan control (.mxp) shows the same 40x24 W9PAN icons
    pan_box = J(R, f"""(() => {{
      const p = document.querySelector('#mixWin .mx[data-id="{t0_id}"] .mxp');
      if (!p) return null;
      const r = p.getBoundingClientRect();
      return {{ cx: r.left + r.width / 2, cy: r.top + r.height / 2, w: r.width, h: r.height }};
    }})()""")
    ok(pan_box is not None and pan_box['w'] > 4 and pan_box['h'] > 4,
       'Track strip pan control (.mxp) is visible for context menu check', pan_box)
    pg.mouse.click(pan_box['cx'], pan_box['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    pan_ctx = J(R, r"""(() => {
      const c = document.getElementById('ctxm');
      if (!c || c.hidden) return { open: false };
      const svgs = [...c.querySelectorAll('svg[viewBox="0 0 40 24"]')];
      const txt = c.textContent;
      return {
        open: true,
        svgCount: svgs.length,
        hasHead: txt.includes('Pan control'),
        hasCentre: txt.includes('Centre this channel'),
        hasField: txt.includes('Stereo field behind pan'),
      };
    })()""")
    R("closeMenu();")
    ok(pan_ctx['open'] and pan_ctx['svgCount'] == 4 and pan_ctx['hasHead']
       and pan_ctx['hasCentre'] and pan_ctx['hasField'],
       'Right-clicking strip pan control (.mxp) shows Pan control menu with the 4 40x24 W9PAN icons', pan_ctx)

    # =========================================================================
    # 7. Tile right-click options menu, Escape stacking, viewport clamp,
    #    outside click, invalid id, and auto-close when Mixer hides
    # =========================================================================
    pg.mouse.click(box0['cx'], box0['cy'], button='right')
    pg.evaluate(WAIT_FRAME)
    pg.locator('#w9m .w9t[data-w9v="wave"]').click(button='right')
    pg.evaluate(WAIT_FRAME)
    ctx_sub = J(R, r"""(() => {
      const c = document.getElementById('ctxm');
      return {
        w9mOpen: !!document.getElementById('w9m'),
        ctxOpen: !!(c && !c.hidden),
        hasClasses: !!(c && c.classList.contains('mxvm') && c.classList.contains('mxvo')),
        hasWaveHead: !!(c && c.textContent.includes('Waveform colours')),
      };
    })()""")
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    after_esc1 = J(R, "({w9mOpen: !!document.getElementById('w9m'), ctxHidden: document.getElementById('ctxm').hidden})")
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    after_esc2 = J(R, "({w9mOpen: !!document.getElementById('w9m'), w9mNull: W9.m === null})")
    ok(ctx_sub['w9mOpen'] and ctx_sub['ctxOpen'] and ctx_sub['hasClasses'] and ctx_sub['hasWaveHead']
       and after_esc1['w9mOpen'] and after_esc1['ctxHidden']
       and not after_esc2['w9mOpen'] and after_esc2['w9mNull'],
       'Right-clicking a tile opens its #ctxm colours menu; first Escape closes #ctxm only, second closes #w9m',
       {'sub': ctx_sub, 'esc1': after_esc1, 'esc2': after_esc2})

    # Viewport clamping near bottom-right corner + outside pointerdown closes #w9m
    R("w9Menu(window.innerWidth - 5, window.innerHeight - 5, null);")
    pg.evaluate(WAIT_FRAME)
    clamped = J(R, "({rect: window.__ovh12Inspect().menu.rect, vw: window.innerWidth, vh: window.innerHeight})")
    pg.mouse.click(10, 10)
    pg.evaluate(WAIT_FRAME)
    after_out = J(R, "({open: !!document.getElementById('w9m'), w9mNull: W9.m === null})")
    ok(clamped['rect']['left'] >= 3 and clamped['rect']['top'] >= 3
       and clamped['rect']['right'] <= clamped['vw'] - 4
       and clamped['rect']['bottom'] <= clamped['vh'] - 4
       and not after_out['open'] and after_out['w9mNull'],
       '#w9m clamps inside the viewport at the bottom-right edge and closes on outside pointerdown',
       {'clamped': clamped, 'afterOut': after_out})

    # Invalid track id does not open #w9m
    R("w9Menu(300, 300, 'nonexistent-ovh12-id');")
    pg.evaluate(WAIT_FRAME)
    bad_id = J(R, "({open: !!document.getElementById('w9m'), w9mNull: W9.m === null})")
    ok(not bad_id['open'] and bad_id['w9mNull'],
       'w9Menu with an unknown track id does not create #w9m', bad_id)

    # Hiding #mixWin closes #w9m automatically via drawMixer
    pg.locator('#mxVw').click()
    pg.evaluate(WAIT_FRAME)
    open_before_hide = J(R, "!!document.getElementById('w9m')")
    R("document.getElementById('mixWin').hidden = true;")
    pg.wait_for_function("() => !document.getElementById('w9m')", timeout=3000)
    closed_on_hide = J(R, "({open: !!document.getElementById('w9m'), w9mNull: W9.m === null})")
    R("openMixer();")
    pg.evaluate(WAIT_FRAME)
    ok(open_before_hide and not closed_on_hide['open'] and closed_on_hide['w9mNull'],
       'Hiding #mixWin automatically closes an open #w9m picker on the next mixer tick',
       {'before': open_before_hide, 'after': closed_on_hide})

    # =========================================================================
    # 8. Solid glass, Light performance mode (body.lite), and Light theme
    # =========================================================================
    R("UI.gl = Object.assign({}, UI.gl || {}, { lv: 'solid' }); gleApply(); w9Menu(280, 220, null);")
    pg.evaluate(WAIT_FRAME)
    solid_st = J(R, "({gls: document.body.classList.contains('gls'), m: window.__ovh12Inspect().menu})")
    R("w9Close(); UI.gl = window.__ovh12Save.gl ? JSON.parse(JSON.stringify(window.__ovh12Save.gl)) : {}; gleApply();")
    pg.evaluate(WAIT_FRAME)
    ok(solid_st['gls'] and solid_st['m']['backdropFilter'] == 'none'
       and solid_st['m']['bgRGBA'] is not None and solid_st['m']['bgRGBA'][3] >= 0.99,
       'Solid glass mode (body.gls) renders #w9m with solid background and no backdrop-filter',
       {'gls': solid_st['gls'], 'bg': solid_st['m']['bg'], 'bf': solid_st['m']['backdropFilter']})

    R("if (typeof pmSetStop === 'function') pmSetStop(1); w9Menu(280, 220, null);")
    pg.evaluate(WAIT_FRAME)
    lite_open = J(R, "({lite: document.body.classList.contains('lite'), bf: window.__ovh12Inspect().menu.backdropFilter, tiles: window.__ovh12Inspect().menu.mainTiles.length})")
    pg.locator('#w9m .w9ar[data-w9o="fun"]').click()
    pg.evaluate(WAIT_FRAME)
    lite_fun = J(R, "window.__ovh12Inspect().menu.funTiles.length")
    R(r"""(() => {
      w9Close();
      const q = window.__ovh12Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(lite_open['lite'] and lite_open['bf'] == 'none' and lite_open['tiles'] == 6 and lite_fun == 5,
       'Light performance mode (body.lite) keeps #w9m and Fun sub-menu working with no backdrop-filter',
       {'open': lite_open, 'funTiles': lite_fun})

    has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
    if has_light_tm:
        R("window.__ovh12PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); w9Menu(280, 220, null);")
        pg.evaluate(WAIT_FRAME)
        ltm = J(R, "window.__ovh12Inspect()")
        R("w9Close(); if (window.__ovh12PrevTm && window.__ovh12PrevTm.id) lfTmPick(window.__ovh12PrevTm.id, window.__ovh12PrevTm.mode || 'dark');")
        pg.evaluate(WAIT_FRAME)
        ok(ltm['exists'] and ltm['menu']['backdropFilter'] == 'none'
           and len(ltm['menu']['mainTiles']) == 6 and ltm['menu']['rect']['w'] > 200,
           'Light theme renders #w9m cleanly with all 6 tiles and no backdrop-filter',
           {'tiles': len(ltm['menu']['mainTiles']), 'bf': ltm['menu']['backdropFilter'], 'w': ltm['menu']['rect']['w']})

    # =========================================================================
    # Final cleanup & zero console/page errors
    # =========================================================================
    R(r"""(() => {
      w9Close();
      closeMenu();
      tipHide();
      const q = window.__ovh12Save;
      if (q) {
        UI.mxView = q.mxView;
        if (q.mxOpt) UI.mxOpt = q.mxOpt; else delete UI.mxOpt;
        if (q.mxs) UI.mxs = q.mxs; else delete UI.mxs;
        UI.mxCompact = q.mxCompact;
        if (q.mxvM !== undefined) S.mxvM = q.mxvM; else delete S.mxvM;
        for (const [id, v] of q.trackMxv) {
          const t = S.tracks.find(x => x.id === id);
          if (t) { if (v !== undefined) t.mxv = v; else delete t.mxv; }
        }
        saveUI();
        mxsApply();
      }
      const w = document.getElementById('mixWin');
      if (w) w.hidden = true;
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
