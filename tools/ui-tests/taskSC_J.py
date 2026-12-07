#!/usr/bin/env python3
# for: v0.904 (task GEM-7; API 7 Dec: no index.html commit names GEM-7, so the gate skipped this test)
# target: task SC-J (X4 scale bar, X12 held-key grid coordinates)
"""Task SC-J (lane G, science look: X4 scale bar, X12 grid coordinates):
   - Scale bar (with live fix moving it into the section row, grey and quiet, line to the
     left of the text): picks the shortest of 1 beat, 1, 2, 4, ... bars >= 48 px, reads the
     real tempo map (secOf), updates with zoom and tempo, and is masked where sections cover it.
   - Grid coordinates (X12): holding the ` key (Backquote) draws amber crosses (LOOK.unit) at
     every visible bar-line / track-line crossing with "bar · track" labels where space allows
     (bar step doubles when zoomed far out; labels hide when V.th < 26); releasing ` or
     blurring the window clears them cleanly. Ignored with modifiers, while typing in an input,
     or while the computer keyboard piano (kbOn) is active.
   - Settings > Appearance > Density and motion > "Grid coordinates on a key" (#scGridChk,
     UI.scGrid, STX id 'scgrid') switches both the scale bar and held-key coordinates off/on
     and persists to localStorage.
   python3 tools/ui-tests/taskSC_J.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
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

SPY_BAR_JS = r"""(()=>{
  const _orig = scjBar;
  const texts = [], rects = [], clips = [];
  scjBar = function(g, w) {
    const _ft = g.fillText, _fr = g.fillRect, _cl = g.clip;
    g.fillText = function(t, x, y) {
      texts.push({ t: String(t), x: +x.toFixed(2), y: +y.toFixed(2), fill: String(g.fillStyle).toLowerCase(), alpha: +g.globalAlpha.toFixed(3) });
      return _ft.apply(this, arguments);
    };
    g.fillRect = function(x, y, rw, rh) {
      rects.push({ x: +x.toFixed(2), y: +y.toFixed(2), w: +rw.toFixed(2), h: +rh.toFixed(2), fill: String(g.fillStyle).toLowerCase(), alpha: +g.globalAlpha.toFixed(3) });
      return _fr.apply(this, arguments);
    };
    g.clip = function(rule) {
      clips.push(rule || 'nonzero');
      return _cl.apply(this, arguments);
    };
    try { return _orig.apply(this, arguments); }
    finally { g.fillText = _ft; g.fillRect = _fr; g.clip = _cl; }
  };
  try { UVT.force = 1; drawArr(); }
  finally { scjBar = _orig; }
  return {
    texts,
    rects,
    clips,
    sy: TY + RUL,
    sech: SECH,
    w: arr.width / DPX,
    x0: X0,
    dpx: DPX,
    ppb: V.ppb
  };
})()"""

SPY_CROSS_JS = r"""(()=>{
  const _orig = scjCross;
  const texts = [], rects = [];
  let normUnit = '';
  {
    const c = document.createElement('canvas').getContext('2d');
    c.fillStyle = LOOK.unit;
    normUnit = String(c.fillStyle).toLowerCase();
  }
  scjCross = function(g, w, h) {
    const _ft = g.fillText, _fr = g.fillRect;
    g.fillText = function(t, x, y) {
      texts.push({ t: String(t), x: +x.toFixed(2), y: +y.toFixed(2), fill: String(g.fillStyle).toLowerCase(), alpha: +g.globalAlpha.toFixed(3) });
      return _ft.apply(this, arguments);
    };
    g.fillRect = function(x, y, rw, rh) {
      rects.push({ x: +x.toFixed(2), y: +y.toFixed(2), w: +rw.toFixed(2), h: +rh.toFixed(2), fill: String(g.fillStyle).toLowerCase(), alpha: +g.globalAlpha.toFixed(3) });
      return _fr.apply(this, arguments);
    };
    try { return _orig.apply(this, arguments); }
    finally { g.fillText = _ft; g.fillRect = _fr; }
  };
  try { UVT.force = 1; drawArr(); }
  finally { scjCross = _orig; }
  const visTracks = [];
  for (let k = 0; k < S.tracks.length; k++) {
    const t = S.tracks[k];
    if (HIDT.has(t)) continue;
    const y = AY + TRY[k] - V.y;
    if (y > arr.height / DPX + 2) break;
    if (y >= AY) visTracks.push({ k, y });
  }
  return {
    scjOn: SCJ.on,
    normUnit,
    textCount: texts.length,
    rectCount: rects.length,
    sampleTexts: texts.slice(0, 12),
    sampleRects: rects.slice(0, 8),
    badFill: texts.some(x => x.fill !== normUnit) || rects.some(x => x.fill !== normUnit),
    visTracks: visTracks.slice(0, 6),
    allLabels: texts.map(x => x.t)
  };
})()"""

def snap_box_expr(x_expr, y_expr, w_expr, h_expr):
    return (
        "(()=>{"
        "const g=arr.getContext('2d'),D=DPX;"
        f"const rx=Math.max(0,Math.floor(({x_expr})*D)),ry=Math.max(0,Math.floor(({y_expr})*D));"
        f"const rw=Math.min(arr.width-rx,Math.max(1,Math.ceil(({w_expr})*D)));"
        f"const rh=Math.min(arr.height-ry,Math.max(1,Math.ceil(({h_expr})*D)));"
        "return Array.from(g.getImageData(rx,ry,rw,rh).data);"
        "})()"
    )

def count_diff_px(a, b, tol=1):
    n = min(len(a), len(b))
    diff = 0
    for i in range(0, n, 4):
        if abs(a[i] - b[i]) > tol or abs(a[i+1] - b[i+1]) > tol or abs(a[i+2] - b[i+2]) > tol:
            diff += 1
    return diff

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. Default state, STX registration, and XT_SAFE membership
    init_st = J(R, r"""(()=>{
      const r = STX.get('scgrid');
      return {
        uiVal: UI.scGrid,
        scjOnFn: scjOn(),
        held: SCJ.on,
        safeHas: Array.isArray(XT_SAFE && XT_SAFE.K) && XT_SAFE.K.includes('scGrid'),
        reg: r ? { id: r.id, l: r.l, k: r.k, c: r.c, d: r.d, b: r.b } : null
      };
    })()""")
    ok(init_st.get('uiVal') is not False and init_st['scjOnFn'] and not init_st['held'],
       'default state: UI.scGrid is on, scjOn() is true, SCJ.on is false at rest', init_st)
    ok(init_st['reg'] == {
        'id': 'scgrid', 'l': 'Grid coordinates on a key', 'k': 'UI.scGrid',
        'c': '#scGridChk', 'd': True, 'b': 'Density and motion'
    } and init_st['safeHas'],
       'Settings table (STX) and XT_SAFE register "Grid coordinates on a key" (#scGridChk, UI.scGrid)', init_st)

    # Save song/view state for deterministic scale-bar and grid-coordinate tests
    R(r"""(()=>{
      if (play.on) stop();
      window.__scjSave = {
        bpm: S.bpm,
        tempo: JSON.parse(JSON.stringify(S.tempo || [])),
        tempoRamp0: !!S.tempoRamp0,
        sigs: JSON.parse(JSON.stringify(S.sigs || [])),
        sigN: S.sigN || 4,
        sigD: S.sigD || 4,
        sections: JSON.parse(JSON.stringify(S.sections || [])),
        vx: V.x, vy: V.y, ppb: V.ppb, th: V.th,
        tracksRight: !!UI.tracksRight,
        tempoLane: !!UI.tempoLane,
        kbPiano: !!UI.kbPiano,
        pos: pos
      };
      UI.tracksRight = false;
      UI.tempoLane = false;
      UI.kbPiano = false;
      CAPS = false;
      if (typeof kbSync === 'function') kbSync();
      pos = 0;
      S.bpm = 120;
      S.tempo = [];
      S.tempoRamp0 = false;
      S.tempoV = (S.tempoV || 0) + 1;
      S.sigs = [];
      S.sigN = 4; S.sigD = 4;
      S.sigV = (S.sigV || 0) + 1;
      S.sections = [];
      V.x = 0; V.y = 0; V.th = 54;
    })()""")

    # 2. X4 Scale bar across zoom levels (120 BPM, flat 4/4, no sections)
    zoom_cases = [
        (60.0, '1 beat = 500 ms', 60),
        (20.0, '1 bar = 2.00 s', 80),
        (8.0,  '2 bars = 4.00 s', 64),
        (2.5,  '8 bars = 16.0 s', 80),
    ]
    zoom_res = []
    for ppb, exp_txt, exp_bw in zoom_cases:
        R(f"V.ppb = {ppb}; V.x = 0;")
        info = J(R, SPY_BAR_JS)
        t0 = info['texts'][0] if info['texts'] else None
        r0 = info['rects'][0] if info['rects'] else None
        geom_ok = (
            len(info['texts']) == 1
            and len(info['rects']) == 3
            and t0['t'] == exp_txt
            and t0['fill'] == '#8d92a0'
            and abs(t0['y'] - (info['sy'] + 13)) < 0.5
            and abs(r0['w'] - exp_bw) <= 1
            and r0['x'] + r0['w'] < t0['x']
            and info['rects'][1]['h'] == 7
            and info['rects'][2]['h'] == 7
            and 'evenodd' in info['clips']
        )
        zoom_res.append({'ppb': ppb, 'got': t0['t'] if t0 else None, 'exp': exp_txt, 'bw': r0['w'] if r0 else None, 'ok': geom_ok})
    ok(all(x['ok'] for x in zoom_res),
       'scale bar updates length and time across zoom levels in section row (line left of grey text)', zoom_res)

    # 3. Scale bar follows real tempo map (S.bpm and S.tempo steps)
    R("S.bpm = 145; S.tempo = [{b: 4, bpm: 180, ramp: false}]; S.tempoV = (S.tempoV || 0) + 1; V.x = 0; V.ppb = 60;")
    t_145 = J(R, SPY_BAR_JS)
    R("V.x = 4; V.ppb = 20;")
    t_180 = J(R, SPY_BAR_JS)
    ok(
        len(t_145['texts']) == 1 and t_145['texts'][0]['t'] == '1 beat = 414 ms'
        and len(t_180['texts']) == 1 and t_180['texts'][0]['t'] == '1 bar = 1.33 s',
        'scale bar reads the real tempo map (145 BPM beat = 414 ms, 180 BPM tempo-map bar = 1.33 s)',
        {'t145': t_145['texts'], 't180': t_180['texts']}
    )

    # 4. Live canvas pixels in section row: visible when clear, masked where sections cover it
    R("S.bpm = 120; S.tempo = []; S.tempoV = (S.tempoV || 0) + 1; S.sections = []; V.x = 0; V.ppb = 20;")
    bar_geom = J(R, SPY_BAR_JS)
    bx0 = bar_geom['rects'][0]['x'] - 2
    by0 = bar_geom['sy']
    bw0 = (bar_geom['w'] - 8) - bx0
    bh0 = bar_geom['sech']
    px_clear_on = J(R, snap_box_expr(bx0, by0, bw0, bh0))

    R("UI.scGrid = false; UVT.force = 1; drawArr();")
    px_clear_off = J(R, snap_box_expr(bx0, by0, bw0, bh0))
    diff_clear = count_diff_px(px_clear_on, px_clear_off)
    ok(diff_clear > 25,
       'live canvas section row paints visible scale bar pixels when on and clears them when UI.scGrid=false',
       {'diffPx': diff_clear, 'box': [round(bx0, 1), by0, round(bw0, 1), bh0]})

    # Partial section on the left: right-end scale bar still visible
    R("UI.scGrid = true; S.sections = [{start: 0, len: 16, name: 'Intro', color: '#4cc9f0'}]; UVT.force = 1; drawArr();")
    px_left_on = J(R, snap_box_expr(bx0, by0, bw0, bh0))
    R("UI.scGrid = false; UVT.force = 1; drawArr();")
    px_left_off = J(R, snap_box_expr(bx0, by0, bw0, bh0))
    diff_left = count_diff_px(px_left_on, px_left_off)

    # Full-width section covering the right end: scale bar completely masked out by evenodd clip
    R("UI.scGrid = true; S.sections = [{start: 0, len: 256, name: 'Full', color: '#4cc9f0'}]; UVT.force = 1; drawArr();")
    px_cov_on = J(R, snap_box_expr(bx0, by0, bw0, bh0))
    R("UI.scGrid = false; UVT.force = 1; drawArr();")
    px_cov_off = J(R, snap_box_expr(bx0, by0, bw0, bh0))
    diff_cov = count_diff_px(px_cov_on, px_cov_off)
    R("UI.scGrid = true; S.sections = []; UVT.force = 1; drawArr();")
    ok(diff_left > 25 and diff_cov == 0,
       'sections mask the scale bar at their edges (visible past a left section, 0 diff pixels under a covering section)',
       {'diffWithLeftSec': diff_left, 'diffUnderCoveringSec': diff_cov})

    # 5. X12 Grid coordinates: nothing at rest, drawn while holding Backquote (`), cleared on keyup
    R("V.x = 0; V.y = 0; V.ppb = 20; V.th = 54; if(document.activeElement)document.activeElement.blur(); UVT.force = 1; drawArr();")
    pg.evaluate(WAIT_FRAME)
    rest_cross = J(R, SPY_CROSS_JS)
    ok(not rest_cross['scjOn'] and rest_cross['rectCount'] == 0 and rest_cross['textCount'] == 0
       and len(rest_cross['visTracks']) >= 2,
       'at rest (key not held): SCJ.on is false and scjCross draws nothing',
       {'scjOn': rest_cross['scjOn'], 'rects': rest_cross['rectCount'], 'texts': rest_cross['textCount'], 'visTracks': len(rest_cross['visTracks'])})

    # Choose a visible interior crossing: bar 2 (beat 4 -> X0 + 80, away from playhead at beat 0) x 2nd visible track
    vt0, vt1 = rest_cross['visTracks'][0], rest_cross['visTracks'][1]
    cross_box = J(R, f"({{x: X0 + 4 * V.ppb - 8, y: {vt1['y']} - 6, w: 46, h: 24}})")
    px_rest = J(R, snap_box_expr(cross_box['x'], cross_box['y'], cross_box['w'], cross_box['h']))

    pg.keyboard.down('Backquote')
    pg.evaluate(WAIT_FRAME)
    held_cross = J(R, SPY_CROSS_JS)
    px_held = J(R, snap_box_expr(cross_box['x'], cross_box['y'], cross_box['w'], cross_box['h']))

    exp_labels = [
        f"1 · {vt0['k'] + 1}",
        f"2 · {vt0['k'] + 1}",
        f"1 · {vt1['k'] + 1}",
        f"2 · {vt1['k'] + 1}",
    ]
    has_exp_labels = all(lbl in held_cross['allLabels'] for lbl in exp_labels)
    diff_held = count_diff_px(px_rest, px_held)
    ok(held_cross['scjOn'] and held_cross['rectCount'] >= 8 and held_cross['textCount'] >= 4
       and not held_cross['badFill'] and has_exp_labels and diff_held > 15,
       'holding Backquote (`) draws amber crosses and "bar · track" labels at bar/track crossings',
       {'rects': held_cross['rectCount'], 'texts': held_cross['textCount'], 'badFill': held_cross['badFill'],
        'exp': exp_labels, 'got': held_cross['allLabels'][:8], 'diffPx': diff_held})

    pg.keyboard.up('Backquote')
    pg.evaluate(WAIT_FRAME)
    up_cross = J(R, SPY_CROSS_JS)
    px_up = J(R, snap_box_expr(cross_box['x'], cross_box['y'], cross_box['w'], cross_box['h']))
    diff_after_up = count_diff_px(px_rest, px_up, tol=0)
    ok(not up_cross['scjOn'] and up_cross['rectCount'] == 0 and up_cross['textCount'] == 0 and diff_after_up == 0,
       'releasing Backquote clears SCJ.on and restores the exact resting pixels',
       {'scjOn': up_cross['scjOn'], 'rects': up_cross['rectCount'], 'texts': up_cross['textCount'], 'diffPx': diff_after_up})

    # 6. Zoom step doubling (4 * n * V.ppb >= 26) and narrow track height (V.th < 26 hides labels, keeps crosses)
    R("V.x = 0; V.ppb = 4; V.th = 54;")
    pg.keyboard.down('Backquote')
    pg.evaluate(WAIT_FRAME)
    zoomed_out = J(R, SPY_CROSS_JS)
    bars_shown = sorted({int(lbl.split(' · ')[0]) for lbl in zoomed_out['allLabels']})
    ok(len(bars_shown) >= 3 and all(b % 2 == 1 for b in bars_shown) and 2 not in bars_shown,
       'when zoomed far out (V.ppb=4), bar crossing step doubles (odd bars 1, 3, 5, ...)',
       {'bars': bars_shown[:8]})

    # (API 7 Dec) clampV keeps V.th >= 34 unless every track is collapsed (UI.collAll: minimum 12), so collapse for this step
    R("UI.collAll = true; V.ppb = 20; V.th = 22;")
    narrow_tr = J(R, SPY_CROSS_JS)
    R("UI.collAll = false;")
    ok(narrow_tr['rectCount'] >= 4 and narrow_tr['textCount'] == 0,
       'when track height V.th < 26, crosses stay visible and coordinate labels are omitted',
       {'rects': narrow_tr['rectCount'], 'texts': narrow_tr['textCount'], 'th': J(R, 'V.th')})

    # 7. Guards: window blur clears held state; modifiers, focused input, and keyboard piano ignore Backquote
    blur_res = J(R, r"""(()=>{
      const before = SCJ.on;
      window.dispatchEvent(new Event('blur'));
      return { before, after: SCJ.on };
    })()""")
    pg.keyboard.up('Backquote')
    pg.evaluate(WAIT_FRAME)
    ok(blur_res['before'] is True and blur_res['after'] is False,
       'window blur while Backquote is held clears SCJ.on', blur_res)

    R("V.th = 54; V.ppb = 20;")
    guard_res = J(R, r"""(()=>{
      const res = {};
      for (const mod of ['ctrlKey', 'metaKey', 'altKey']) {
        document.dispatchEvent(new KeyboardEvent('keydown', { code: 'Backquote', key: '`', [mod]: true, bubbles: true }));
        res[mod] = SCJ.on;
        document.dispatchEvent(new KeyboardEvent('keyup', { code: 'Backquote', key: '`', [mod]: true, bubbles: true }));
      }
      const inp = document.createElement('input');
      document.body.appendChild(inp);
      inp.focus();
      inp.dispatchEvent(new KeyboardEvent('keydown', { code: 'Backquote', key: '`', bubbles: true }));
      res.inInput = SCJ.on;
      inp.dispatchEvent(new KeyboardEvent('keyup', { code: 'Backquote', key: '`', bubbles: true }));
      inp.remove();
      UI.kbPiano = true;
      if (typeof kbSync === 'function') kbSync();
      document.dispatchEvent(new KeyboardEvent('keydown', { code: 'Backquote', key: '`', bubbles: true }));
      res.kbPiano = SCJ.on;
      document.dispatchEvent(new KeyboardEvent('keyup', { code: 'Backquote', key: '`', bubbles: true }));
      UI.kbPiano = false;
      if (typeof kbSync === 'function') kbSync();
      return res;
    })()""")
    ok(not any(guard_res.values()),
       'Backquote is ignored with Ctrl/Meta/Alt, while typing in an input, and while keyboard piano (kbOn) is on',
       guard_res)

    # 8. Settings > Appearance > Density and motion > "Grid coordinates on a key" (#scGridChk)
    R("openSettings('appearance')")
    pg.wait_for_selector('#scGridChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scGridChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : ''
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors')
       and 'Grid coordinates on a key' in chk_info['rowText'],
       'Settings > Appearance shows "Grid coordinates on a key" checked by default', chk_info)

    # Uncheck via the real Settings checkbox
    pg.locator('#scGridChk').scroll_into_view_if_needed()
    pg.locator('#scGridChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scGrid===false",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    saved_off = J(R, "({ui: UI.scGrid, on: scjOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scGrid})")
    bar_off = J(R, SPY_BAR_JS)
    R("if(document.activeElement)document.activeElement.blur()")
    pg.keyboard.down('Backquote')
    pg.evaluate(WAIT_FRAME)
    cross_off = J(R, SPY_CROSS_JS)
    pg.keyboard.up('Backquote')
    pg.evaluate(WAIT_FRAME)
    ok(saved_off['ui'] is False and not saved_off['on'] and saved_off['ls'] is False,
       'unchecking #scGridChk sets UI.scGrid=false, scjOn()=false, and saves to localStorage', saved_off)
    ok(len(bar_off['texts']) == 0 and len(bar_off['rects']) == 0
       and not cross_off['scjOn'] and cross_off['rectCount'] == 0 and cross_off['textCount'] == 0,
       'with "Grid coordinates on a key" off, both the scale bar and held-key coordinates stay off',
       {'barTexts': len(bar_off['texts']), 'barRects': len(bar_off['rects']),
        'crossHeld': cross_off['scjOn'], 'crossRects': cross_off['rectCount']})

    # Re-check via the real Settings checkbox
    R("openSettings('appearance')")
    pg.wait_for_selector('#scGridChk', state='visible', timeout=8000)
    pg.locator('#scGridChk').scroll_into_view_if_needed()
    pg.locator('#scGridChk').check()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scGrid===true",
            timeout=2000,
        )
    except Exception:
        pass
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    saved_on = J(R, "({ui: UI.scGrid, on: scjOn(), ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scGrid})")
    bar_on = J(R, SPY_BAR_JS)
    R("if(document.activeElement)document.activeElement.blur()")
    pg.keyboard.down('Backquote')
    pg.evaluate(WAIT_FRAME)
    cross_on = J(R, SPY_CROSS_JS)
    pg.keyboard.up('Backquote')
    pg.evaluate(WAIT_FRAME)
    ok(saved_on['ui'] is True and saved_on['on'] and saved_on['ls'] is True
       and len(bar_on['texts']) == 1 and cross_on['scjOn'] and cross_on['rectCount'] >= 8 and cross_on['textCount'] >= 4,
       're-checking #scGridChk restores both the scale bar and held-key coordinates',
       {'saved': saved_on, 'bar': bar_on['texts'], 'crossRects': cross_on['rectCount'], 'crossTexts': cross_on['textCount']})

    # 9. Light theme compatibility
    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__scjPrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')")
        pg.evaluate(WAIT_FRAME)
        bar_l = J(R, SPY_BAR_JS)
        R("if(document.activeElement)document.activeElement.blur()")
        pg.keyboard.down('Backquote')
        pg.evaluate(WAIT_FRAME)
        cross_l = J(R, SPY_CROSS_JS)
        pg.keyboard.up('Backquote')
        pg.evaluate(WAIT_FRAME)
        ok(len(bar_l['texts']) == 1 and cross_l['scjOn'] and cross_l['rectCount'] >= 8
           and cross_l['textCount'] >= 4 and not cross_l['badFill'],
           'Light theme draws the scale bar and held-key grid coordinates with the theme unit colour',
           {'bar': bar_l['texts'], 'unit': cross_l['normUnit'], 'rects': cross_l['rectCount'], 'badFill': cross_l['badFill']})
        R("if(window.__scjPrevTm&&window.__scjPrevTm.id)lfTmPick(window.__scjPrevTm.id,window.__scjPrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    # Restore saved song/view state
    R(r"""(()=>{
      const q = window.__scjSave;
      if (!q) return;
      S.bpm = q.bpm; S.tempo = q.tempo; S.tempoRamp0 = q.tempoRamp0; S.tempoV = (S.tempoV || 0) + 1;
      S.sigs = q.sigs; S.sigN = q.sigN; S.sigD = q.sigD; S.sigV = (S.sigV || 0) + 1;
      S.sections = q.sections;
      V.x = q.vx; V.y = q.vy; V.ppb = q.ppb; V.th = q.th;
      UI.tracksRight = q.tracksRight; UI.tempoLane = q.tempoLane; UI.kbPiano = q.kbPiano;
      pos = q.pos;
      if (typeof kbSync === 'function') kbSync();
      dirty = true;
    })()""")

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
