#!/usr/bin/env python3
# for: task GEM-25
# target: task DS H1 (lane A, heavy list H1 — channel window design rule: grab-bar tab above top-right, auto-fit to devices, edge resize snapping, track-switch resize, keep-on-screen clamp, v0.362)
"""Task DS H1 (lane A, heavy list H1 — channel window design rule):
   - Presence of DS H1 helpers:
     * dsDevMeas, dsDevFit, dsDevApply, dsDevSig, dsDevAuto, dsDevRzFit, dsDevRzEnd, devAutoSize, devPop, devDockHooks, ovReach.
   - Pop-out via real upward pointer drag from the docked devices bar (#fxHide):
     * Dragging #fxHide up past 8 px pops #devWin out (#fx.popped, #fxin.wrap inside #devWin>.fwb, UI.devPop===true).
     * Grab bar (#devWin>.fwh) sits as its own 34 px tab strictly above the window's top-right corner
       (fwh.bottom <= devWin.top + 1, right edges aligned, zero overlap with .dev cards).
     * Tab contains Back to panel (.dvdock) and Close (.fwc); .fwt is hidden; #devWin has overflow:visible,
       border-top-right-radius:0, min-width:240px, min-height:150px.
   - Auto-fit at pop (dsDevFit / dsDevApply):
     * #devWin size matches dsDevFit(w, null, null), never exceeds all-in-a-row width or viewport height cap,
       sets w._dsSig === dsDevSig(), and fits devices without unwanted scroll.
   - Edge resizing (.rz-e right edge & .rz-s bottom edge):
     * Right edge narrower: devices wrap into more rows, height auto-grows to fit the stack, width snaps
       tightly to the widest row (no empty right margin), UI.devFitAuto stays true.
     * Right edge wider (far past all devices): devices line back up into fewer rows, height shrinks back,
       width caps at all-in-a-row fit and never grows bigger than all devices.
     * Bottom edge down past last device: height snaps back to the devices (never grows bigger), UI.devFitAuto===true.
     * Bottom edge up smaller than devices: height shrinks smaller, #fxin scrolls vertically, UI.devFitAuto becomes false,
       and switching tracks leaves the user's smaller size untouched.
     * Bottom edge back down to/past fit height: snaps to fit and restores UI.devFitAuto===true.
   - Track switching & device chain changes (dsDevAuto):
     * Clicking another track with a different device count resizes #devWin to fit the new track's devices.
     * Adding an FX device expands #devWin; removing it shrinks #devWin back.
   - Keep-on-screen rule (y >= 38 + ovReach):
     * Dragging #devWin>.fwh grip straight to the top edge (y=4) clamps #devWin top >= 38 both mid-drag
       and after release so the 34 px tab never leaves the screen (fwh.top >= 2).
     * Forcing #devWin off-screen and running ovReach() pulls the grab tab back inside the viewport.
   - Back to panel (.dvdock) & Close (.fwc):
     * Clicking .dvdock docks #fxin back into #fx with UI.devPop===false and UI.fxHide===false.
     * Clicking .fwc on a popped #devWin closes it and collapses #fx (UI.devPop===false, UI.fxHide===true).
   - 90% interface scale, Light performance mode, Light theme (tm-light), and zero console/page errors.
   python3 tools/ui-tests/taskDS_H1.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function dsDevFit(' not in SRC or 'function dsDevApply(' not in SRC:
    print('DS H1 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsh1i')){"
    "sessionStorage.setItem('dsh1i','1');"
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
            and 'AudioContext' not in m.text
        ):
            logs.append(f"{m.type}: {m.text[:240]}")

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:240]))
    pg.route(
        'https://app.test/**',
        alsong(
            lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
            if r.request.url.endswith('.html')
            else r.fulfill(status=404, body='')
        ),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000)
    pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    return b, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


MEAS_STATE_JS = r"""(() => {
  const w = document.getElementById('devWin');
  if (!w) return { exists: false };
  const f = document.getElementById('fxin');
  const h = w.querySelector(':scope > .fwh');
  const b = w.querySelector(':scope > .fwb');
  const wr = w.getBoundingClientRect();
  const hr = h ? h.getBoundingClientRect() : null;
  const br = b ? b.getBoundingClientRect() : null;
  const z = ZOOM || 1;
  const ks = [...f.children].filter(k => k.tagName !== 'svg' && k.offsetWidth);
  const tops = ks.map(k => Math.round(k.getBoundingClientRect().top / z / 24));
  const rows = new Set(tops).size;
  const maxCardW = ks.length ? Math.max(...ks.map(k => k.getBoundingClientRect().width / z)) : 0;
  let overlapAny = false;
  if (hr) {
    for (const k of ks) {
      const kr = k.getBoundingClientRect();
      if (hr.right > kr.left + 1 && hr.left < kr.right - 1 && hr.bottom > kr.top + 1 && hr.top < kr.bottom - 1) {
        overlapAny = true;
      }
    }
  }
  const prevW = w.style.width;
  const all = dsDevMeas(w, innerWidth / z - 8);
  const fit = dsDevFit(w, null, null);
  w.style.width = prevW;
  const curM = (() => {
    const pw = w.style.width;
    const m = dsDevMeas(w, w.offsetWidth);
    w.style.width = pw;
    return m;
  })();
  return {
    exists: true,
    hidden: !!w.hidden,
    devPop: !!UI.devPop,
    devFitAuto: UI.devFitAuto,
    sig: dsDevSig(),
    winSig: w._dsSig || '',
    w: w.offsetWidth,
    h: w.offsetHeight,
    left: w.offsetLeft,
    top: w.offsetTop,
    wr: { left: +wr.left.toFixed(1), top: +wr.top.toFixed(1), right: +wr.right.toFixed(1), bottom: +wr.bottom.toFixed(1) },
    hr: hr ? { left: +hr.left.toFixed(1), top: +hr.top.toFixed(1), right: +hr.right.toFixed(1), bottom: +hr.bottom.toFixed(1), w: +hr.width.toFixed(1), h: +hr.height.toFixed(1) } : null,
    br: br ? { top: +br.top.toFixed(1), bottom: +br.bottom.toFixed(1) } : null,
    overlapAny,
    nCards: ks.length,
    rows,
    maxCardW: Math.round(maxCardW),
    all,
    fit,
    curM,
    scrollH: f.scrollHeight,
    clientH: f.clientHeight,
    scrollW: f.scrollWidth,
    clientW: f.clientWidth,
    hasDvdock: !!w.querySelector('.fwh .dvdock'),
    hasFwdock: !!w.querySelector('.fwh .fwdock'),
    hasClose: !!w.querySelector('.fwh .fwc'),
    dvdockText: (w.querySelector('.fwh .dvdock') || {}).textContent || '',
    fwtDisp: h && h.querySelector('.fwt') ? getComputedStyle(h.querySelector('.fwt')).display : '',
    cs: {
      ov: getComputedStyle(w).overflow,
      btrr: getComputedStyle(w).borderTopRightRadius,
      minW: parseFloat(getComputedStyle(w).minWidth) || 0,
      minH: parseFloat(getComputedStyle(w).minHeight) || 0,
      fwbOv: b ? getComputedStyle(b).overflow : '',
      fwhTop: h ? parseFloat(getComputedStyle(h).top) : 0,
      fwhH: h ? parseFloat(getComputedStyle(h).height) : 0,
    },
    inDevWin: !!(b && b.contains(f)),
    fxPopped: document.getElementById('fx').classList.contains('popped'),
    fxWrap: f.classList.contains('wrap'),
    zoom: z,
    vw: Math.round(innerWidth / z),
    vh: Math.round(innerHeight / z),
  };
})()"""


with sync_playwright() as p:
    b, pg, R, logs = boot(p)
    try:
        print('version', R("VERSION"))

        # Save baseline UI / song state and ensure clean docked starting state
        R(r"""(() => {
          window.__dsh1Save = {
            devPop: !!UI.devPop,
            fxHide: !!UI.fxHide,
            devFitAuto: UI.devFitAuto,
            win: UI.win ? JSON.parse(JSON.stringify(UI.win)) : undefined,
            winSized: UI.winSized ? JSON.parse(JSON.stringify(UI.winSized)) : undefined,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
            selT: selT,
          };
          if (UI.devPop) devPop(false);
          if (UI.fxHide) devHide(false);
          delete UI.devFitAuto;
          if (UI.winSized) delete UI.winSized.devWin;
          if (UI.win) delete UI.win.devWin;
          UI.scale = 100;
          applyScale();
          saveUI();
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence of DS H1 helpers
        # =====================================================================
        fns = J(R, r"""({
          dsDevMeas: typeof dsDevMeas,
          dsDevFit: typeof dsDevFit,
          dsDevApply: typeof dsDevApply,
          dsDevSig: typeof dsDevSig,
          dsDevAuto: typeof dsDevAuto,
          dsDevRzFit: typeof dsDevRzFit,
          dsDevRzEnd: typeof dsDevRzEnd,
          devAutoSize: typeof devAutoSize,
          devPop: typeof devPop,
          devDockHooks: typeof devDockHooks,
          ovReach: typeof ovReach,
        })""")
        ok(all(v == 'function' for v in fns.values()),
           'DS H1 window sizing, hook, and keep-on-screen helper functions exist',
           fns)

        # Pick two visible tracks with different device counts for track-switch checks
        tracks_info = J(R, r"""(() => {
          const vis = S.tracks.filter(t => !HIDT.has(t) && t.kind !== 'master');
          const scored = vis.map(t => ({
            id: t.id,
            name: t.name,
            kind: t.kind,
            nFx: (t.fx || []).length,
            hasInst: !!t.inst,
            score: (t.inst ? 1 : 0) + (t.fx || []).length,
          }));
          scored.sort((a, b) => b.score - a.score);
          return { total: scored.length, richest: scored[0] || null, lightest: scored[scored.length - 1] || null };
        })()""")
        ok(tracks_info['total'] >= 2 and tracks_info['richest'] is not None,
           'loaded song has multiple visible tracks for channel window testing',
           tracks_info)

        if tracks_info['richest']:
            R(f"selectTrack({json.dumps(tracks_info['richest']['id'])}); 0")
            pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 2. Pop out by real upward pointer drag from #fxHide + grab-bar tab geometry
        # =====================================================================
        hide_pt = J(R, r"""(() => {
          const el = document.getElementById('fxHide');
          if (!el) return null;
          const r = el.getBoundingClientRect();
          return { x: r.left + r.width / 2, y: r.top + r.height / 2, w: r.width, h: r.height };
        })()""")
        ok(hide_pt is not None and hide_pt['w'] > 4 and hide_pt['h'] > 4,
           'docked devices panel exposes visible #fxHide drag handle',
           hide_pt)

        if hide_pt and hide_pt['w'] > 4:
            pg.mouse.move(hide_pt['x'], hide_pt['y'])
            pg.mouse.down()
            # Drop at y=420 (middle of viewport, outside both top and bottom dock drop zones)
            pg.mouse.move(800, 420, steps=12)
            pg.mouse.up()
            pg.wait_for_timeout(180)
            pg.evaluate(WAIT_FRAME)
            R("rzScan(); 0")
            pg.evaluate(WAIT_FRAME)

        st0 = J(R, MEAS_STATE_JS)
        ok(st0.get('exists') and not st0.get('hidden') and st0.get('devPop')
           and st0.get('inDevWin') and st0.get('fxPopped') and st0.get('fxWrap'),
           'dragging #fxHide upward pops devices into floating #devWin with #fxin.wrap inside .fwb',
           {k: st0.get(k) for k in ('exists', 'hidden', 'devPop', 'inDevWin', 'fxPopped', 'fxWrap')})

        hr, wr, cs = st0.get('hr') or {}, st0.get('wr') or {}, st0.get('cs') or {}
        ok(hr and wr
           and hr['bottom'] <= wr['top'] + 1.5
           and abs(hr['right'] - wr['right']) <= 2.5
           and abs(hr['h'] - 34) <= 1.5
           and not st0.get('overlapAny')
           and st0.get('hasDvdock') and 'Back to panel' in st0.get('dvdockText', '')
           and st0.get('hasClose') and st0.get('fwtDisp') == 'none'
           and cs.get('ov') == 'visible' and cs.get('btrr') in ('0px', '0')
           and cs.get('minW', 0) >= 240 and cs.get('minH', 0) >= 150
           and cs.get('fwbOv') == 'hidden',
           'grab bar (.fwh) is a 34 px tab strictly above #devWin top-right with Back to panel + Close and zero overlap over devices',
           {'wr': wr, 'hr': hr, 'overlapAny': st0.get('overlapAny'), 'dvdock': st0.get('dvdockText'), 'cs': cs})

        ok(abs(st0['w'] - st0['fit'][0]) <= 3 and abs(st0['h'] - st0['fit'][1]) <= 3
           and st0['w'] <= st0['all']['r'] + 3
           and st0['h'] <= min(st0['curM']['b'], st0['vh'] - 48) + 3
           and st0['winSig'] == st0['sig']
           and st0['top'] >= 38,
           'initial pop-out auto-fits #devWin tightly to track devices (dsDevFit/dsDevApply, never larger than devices)',
           {'size': (st0['w'], st0['h']), 'fit': st0['fit'], 'all': st0['all'], 'top': st0['top']})

        # =====================================================================
        # 3. Prepare a clean multi-device track (all.r in [620, 1280], >= 3 cards)
        #    for deterministic right-edge stack/row and bottom-edge scroll tests
        # =====================================================================
        prep = J(R, r"""(() => {
          const w = document.getElementById('devWin');
          const z = ZOOM || 1, vw = innerWidth / z;
          const prevId = selT;
          let picked = null;
          for (const t of S.tracks) {
            if (HIDT.has(t) || t.kind === 'master') continue;
            selectTrack(t.id);
            const all = dsDevMeas(w, vw - 8);
            const ks = [...fxin.children].filter(k => k.tagName !== 'svg' && k.offsetWidth);
            const maxW = ks.length ? Math.max(...ks.map(k => k.getBoundingClientRect().width / z)) : 0;
            if (ks.length >= 3 && all.r >= 620 && all.r <= 1280 && maxW + 180 < all.r) {
              picked = { id: t.id, name: t.name, added: 0, all, n: ks.length, maxW: Math.round(maxW) };
              break;
            }
          }
          if (!picked) {
            // Add temporary FX on a clean track so we have a guaranteed 3+ card chain that fits in 1 row <= 1280 px
            const t = S.tracks.find(q => !HIDT.has(q) && q.kind === 'audio')
              || S.tracks.find(q => !HIDT.has(q) && q.kind !== 'master')
              || S.tracks[0];
            selectTrack(t.id);
            const origFx = JSON.parse(JSON.stringify(t.fx || []));
            window.__dsh1OrigFx = { tid: t.id, fx: origFx };
            t.fx = [mkFx('eq'), mkFx('comp'), mkFx('delay')];
            renderFx();
            let all = dsDevMeas(w, vw - 8);
            if (all.r > 1280) {
              t.fx = [mkFx('eq'), mkFx('comp')];
              renderFx();
              all = dsDevMeas(w, vw - 8);
            }
            const ks = [...fxin.children].filter(k => k.tagName !== 'svg' && k.offsetWidth);
            const maxW = ks.length ? Math.max(...ks.map(k => k.getBoundingClientRect().width / z)) : 0;
            picked = { id: t.id, name: t.name, added: t.fx.length, all, n: ks.length, maxW: Math.round(maxW) };
          }
          delete UI.devFitAuto;
          dsDevApply(w, null, null);
          w.style.left = '40px';
          w.style.top = '80px';
          rzScan();
          return picked;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        st_base = J(R, MEAS_STATE_JS)
        ok(st_base['nCards'] >= 3 and st_base['rows'] == 1
           and abs(st_base['w'] - st_base['all']['r']) <= 4,
           'prepared multi-device track fits all devices in a single row for edge-resize tests',
           {'track': prep['name'], 'nCards': st_base['nCards'], 'rows': st_base['rows'],
            'w': st_base['w'], 'h': st_base['h'], 'all': st_base['all'], 'maxCardW': st_base['maxCardW']})

        # =====================================================================
        # 4. Right edge (.rz-e) drag narrower -> stacks & grows taller;
        #    then drag wider past all devices -> lines up in 1 row & caps at all.r
        # =====================================================================
        # Target width wider than the widest single card (+75 px padding/border) yet well below full row
        narrow_target_w = max(280, st_base['maxCardW'] + 75)
        rze = J(R, "(() => { const r = document.querySelector('#devWin > .rz-e').getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; })()")
        dx_narrow = narrow_target_w - st_base['w']
        pg.mouse.move(rze['x'], rze['y'])
        pg.mouse.down()
        pg.mouse.move(rze['x'] + dx_narrow, rze['y'], steps=12)
        pg.mouse.up()
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)

        st_narrow = J(R, MEAS_STATE_JS)
        ok(st_narrow['rows'] >= 2
           and st_narrow['w'] <= narrow_target_w + 2
           and abs(st_narrow['w'] - st_narrow['curM']['r']) <= 4
           and st_narrow['h'] > st_base['h'] + 40
           and abs(st_narrow['h'] - min(st_narrow['curM']['b'], st_narrow['vh'] - 48)) <= 4
           and st_narrow['devFitAuto'] is True,
           'dragging right edge narrower stacks devices into 2+ rows, snaps width tightly, auto-grows height, keeps devFitAuto=true',
           {'targetW': narrow_target_w, 'narrow': (st_narrow['w'], st_narrow['h'], st_narrow['rows']),
            'base': (st_base['w'], st_base['h']), 'curM': st_narrow['curM'], 'auto': st_narrow['devFitAuto']})

        # Drag right edge far wider (+240 px past all.r) -> lines back up into 1 row, caps at all.r
        rze2 = J(R, "(() => { const r = document.querySelector('#devWin > .rz-e').getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; })()")
        overshoot_w = min(st_base['vw'] - 80, st_base['all']['r'] + 240)
        dx_wide = overshoot_w - st_narrow['w']
        pg.mouse.move(rze2['x'], rze2['y'])
        pg.mouse.down()
        pg.mouse.move(rze2['x'] + dx_wide, rze2['y'], steps=12)
        pg.mouse.up()
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)

        st_wide = J(R, MEAS_STATE_JS)
        ok(st_wide['rows'] == 1
           and st_wide['w'] <= st_base['all']['r'] + 3
           and abs(st_wide['w'] - st_base['all']['r']) <= 4
           and st_wide['w'] < overshoot_w - 40
           and st_wide['h'] < st_narrow['h'] - 40
           and st_wide['devFitAuto'] is True,
           'dragging right edge wider past all devices lines them back up in 1 row, shrinks height, and never grows wider than all devices',
           {'overshootW': overshoot_w, 'wide': (st_wide['w'], st_wide['h'], st_wide['rows']),
            'allR': st_base['all']['r'], 'auto': st_wide['devFitAuto']})

        # =====================================================================
        # 5. Bottom edge (.rz-s): down past last device snaps back; up smaller scrolls & pauses devFitAuto
        # =====================================================================
        rzs = J(R, "(() => { const r = document.querySelector('#devWin > .rz-s').getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; })()")
        pg.mouse.move(rzs['x'], rzs['y'])
        pg.mouse.down()
        pg.mouse.move(rzs['x'], rzs['y'] + 260, steps=10)
        pg.mouse.up()
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)

        st_down = J(R, MEAS_STATE_JS)
        cap_down = min(st_down['curM']['b'], st_down['vh'] - 48)
        ok(abs(st_down['h'] - cap_down) <= 4
           and st_down['h'] < st_wide['h'] + 20
           and st_down['devFitAuto'] is True,
           'dragging bottom edge down past the last device snaps back to the devices (never grows taller) with devFitAuto=true',
           {'h': st_down['h'], 'cap': cap_down, 'beforeH': st_wide['h'], 'auto': st_down['devFitAuto']})

        # Drag bottom edge UP to shrink smaller than the devices (target ~155 px, >= min-height 150)
        rzs2 = J(R, "(() => { const r = document.querySelector('#devWin > .rz-s').getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; })()")
        shrink_target_h = 155
        dy_up = shrink_target_h - st_down['h']
        pg.mouse.move(rzs2['x'], rzs2['y'])
        pg.mouse.down()
        pg.mouse.move(rzs2['x'], rzs2['y'] + dy_up, steps=10)
        pg.mouse.up()
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)

        st_small = J(R, MEAS_STATE_JS)
        ok(st_small['h'] < st_down['h'] - 30
           and st_small['h'] >= 150
           and st_small['scrollH'] > st_small['clientH'] + 20
           and st_small['devFitAuto'] is False,
           'dragging bottom edge up allows a smaller scrolling window and sets UI.devFitAuto=false',
           {'smallH': st_small['h'], 'beforeH': st_down['h'], 'scrollH': st_small['scrollH'],
            'clientH': st_small['clientH'], 'auto': st_small['devFitAuto']})

        # While devFitAuto===false, switching to another track keeps the user's smaller size
        other_tid = tracks_info['lightest']['id'] if tracks_info['lightest'] and tracks_info['lightest']['id'] != prep['id'] else tracks_info['richest']['id']
        R(f"selectTrack({json.dumps(other_tid)}); 0")
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
        st_paused = J(R, MEAS_STATE_JS)
        ok(abs(st_paused['w'] - st_small['w']) <= 2 and abs(st_paused['h'] - st_small['h']) <= 2
           and st_paused['devFitAuto'] is False,
           'with UI.devFitAuto=false, switching tracks does not override the user-shrunk window size',
           {'small': (st_small['w'], st_small['h']), 'afterSwitch': (st_paused['w'], st_paused['h']), 'auto': st_paused['devFitAuto']})

        # Switch back to prep track and drag bottom edge back DOWN past fit height -> re-enables UI.devFitAuto=true
        R(f"selectTrack({json.dumps(prep['id'])}); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        rzs3 = J(R, "(() => { const r = document.querySelector('#devWin > .rz-s').getBoundingClientRect(); return { x: r.left + r.width / 2, y: r.top + r.height / 2 }; })()")
        pg.mouse.move(rzs3['x'], rzs3['y'])
        pg.mouse.down()
        pg.mouse.move(rzs3['x'], rzs3['y'] + 260, steps=10)
        pg.mouse.up()
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)

        st_refit = J(R, MEAS_STATE_JS)
        ok(st_refit['devFitAuto'] is True
           and abs(st_refit['h'] - min(st_refit['curM']['b'], st_refit['vh'] - 48)) <= 4,
           'dragging bottom edge back down to fit height re-enables UI.devFitAuto=true',
           {'h': st_refit['h'], 'cap': min(st_refit['curM']['b'], st_refit['vh'] - 48), 'auto': st_refit['devFitAuto']})

        # =====================================================================
        # 6. Track switching (real click on track header) & adding/removing FX auto-resize #devWin
        # =====================================================================
        # Move #devWin to the right of #hdrcol so track headers on the left are unobstructed
        R("(() => { const w = document.getElementById('devWin'); w.style.left = '360px'; w.style.top = '160px'; return 0; })()")
        pg.evaluate(WAIT_FRAME)

        # Find a track whose device count differs most from the current prep track
        diff_tr = J(R, r"""((curId) => {
          const cur = curT();
          const curScore = cur ? ((cur.inst ? 1 : 0) + (cur.fx || []).length) : 0;
          const cands = S.tracks.filter(t => t.id !== curId && !HIDT.has(t) && t.kind !== 'master');
          cands.sort((a, b) => {
            const da = Math.abs(((a.inst ? 1 : 0) + (a.fx || []).length) - curScore);
            const db = Math.abs(((b.inst ? 1 : 0) + (b.fx || []).length) - curScore);
            return db - da;
          });
          const best = cands[0] ? { id: cands[0].id, name: cands[0].name } : null;
          if (!best) return null;
          const hdr = document.querySelector(`#hdrin .hdr[data-id="${best.id}"]`);
          if (hdr) hdr.scrollIntoView({ block: 'nearest' });
          const r = hdr ? hdr.getBoundingClientRect() : null;
          const cx = r ? r.left + Math.min(70, r.width * 0.4) : 0;
          const cy = r ? r.top + r.height / 2 : 0;
          const hit = r ? document.elementFromPoint(cx, cy) : null;
          const clickable = !!(hit && hdr && hdr.contains(hit));
          return { id: best.id, name: best.name, clickable, x: cx, y: cy };
        })(%s)""" % json.dumps(prep['id']))

        if diff_tr and diff_tr['clickable']:
            pg.mouse.click(diff_tr['x'], diff_tr['y'])
        elif diff_tr:
            R(f"selectTrack({json.dumps(diff_tr['id'])}); 0")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)

        st_other = J(R, MEAS_STATE_JS)
        ok(diff_tr is not None
           and abs(st_other['w'] - st_other['fit'][0]) <= 4
           and abs(st_other['h'] - st_other['fit'][1]) <= 4
           and st_other['winSig'] == st_other['sig']
           and (abs(st_other['w'] - st_refit['w']) > 20 or abs(st_other['h'] - st_refit['h']) > 20),
           'clicking another track automatically resizes #devWin to fit that track’s devices (dsDevAuto)',
           {'from': (prep['name'], st_refit['w'], st_refit['h']),
            'to': (diff_tr['name'] if diff_tr else None, st_other['w'], st_other['h'], st_other['fit']),
            'clicked': diff_tr['clickable'] if diff_tr else False})

        # Adding an FX device to the selected track expands #devWin; removing it shrinks it back
        R("(() => { const t = curT(); window.__dsh1AddLen = t.fx.length; t.fx.push(mkFx('eq')); renderFx(); return 0; })()")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)
        st_added = J(R, MEAS_STATE_JS)
        R("(() => { const t = curT(); t.fx.length = window.__dsh1AddLen; delete window.__dsh1AddLen; renderFx(); return 0; })()")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)
        st_removed = J(R, MEAS_STATE_JS)
        ok((st_added['w'] > st_other['w'] + 30 or st_added['h'] > st_other['h'] + 30)
           and abs(st_added['w'] - st_added['fit'][0]) <= 4
           and abs(st_removed['w'] - st_other['w']) <= 4
           and abs(st_removed['h'] - st_other['h']) <= 4,
           'adding an FX expands #devWin to include it and removing it shrinks #devWin back (dsDevAuto)',
           {'before': (st_other['w'], st_other['h']), 'added': (st_added['w'], st_added['h']), 'removed': (st_removed['w'], st_removed['h'])})

        # =====================================================================
        # 7. Keep-on-screen rule: dragging #devWin>.fwh to y=4 clamps top >= 38;
        #    and ovReach() pulls an off-screen grab tab back inside viewport
        # =====================================================================
        R("(() => { const w = document.getElementById('devWin'); w.style.left = '260px'; w.style.top = '180px'; return 0; })()")
        pg.evaluate(WAIT_FRAME)
        grip = J(R, r"""(() => {
          const h = document.querySelector('#devWin > .fwh');
          const r = h.getBoundingClientRect();
          const x = r.left + 14, y = r.top + r.height / 2;
          const el = document.elementFromPoint(x, y);
          return { x, y, onHandle: !!(el && h.contains(el) && !el.closest('button')) };
        })()""")
        ok(grip['onHandle'], 'left grip region of #devWin > .fwh is unobstructed and free of buttons', grip)

        pg.mouse.move(grip['x'], grip['y'])
        pg.mouse.down()
        pg.mouse.move(grip['x'], 4, steps=12)
        pg.evaluate(WAIT_FRAME)
        mid_top = J(R, r"""(() => {
          const w = document.getElementById('devWin');
          const wr = w.getBoundingClientRect();
          const hr = w.querySelector(':scope > .fwh').getBoundingClientRect();
          return { wTop: +wr.top.toFixed(1), hTop: +hr.top.toFixed(1) };
        })()""")
        pg.mouse.up()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        end_top = J(R, r"""(() => {
          const w = document.getElementById('devWin');
          const wr = w.getBoundingClientRect();
          const hr = w.querySelector(':scope > .fwh').getBoundingClientRect();
          return { offTop: w.offsetTop, wTop: +wr.top.toFixed(1), hTop: +hr.top.toFixed(1) };
        })()""")
        ok(mid_top['wTop'] >= 37.5 and mid_top['hTop'] >= 2.5
           and end_top['offTop'] >= 38 and end_top['hTop'] >= 2.5,
           'dragging #devWin up to the top of the screen clamps y >= 38 so the 34 px tab never leaves the screen',
           {'mid': mid_top, 'after': end_top})

        # ovReach recovery when shoved off-screen
        reach_res = J(R, r"""(() => {
          const w = document.getElementById('devWin');
          w.style.top = '-80px';
          w.style.left = '-900px';
          ovReach();
          const hr = w.querySelector(':scope > .fwh').getBoundingClientRect();
          return { hTop: +hr.top.toFixed(1), hRight: +hr.right.toFixed(1), hLeft: +hr.left.toFixed(1), hW: +hr.width.toFixed(1) };
        })()""")
        ok(reach_res['hTop'] >= -0.5 and reach_res['hRight'] >= min(reach_res['hW'], 220) - 2,
           'ovReach pulls a stuck off-screen #devWin grab tab back inside the viewport',
           reach_res)

        # =====================================================================
        # 8. 90% interface scale, Light performance mode, Light theme while popped out
        # =====================================================================
        R("UI.scale = 90; applyScale(); dsDevApply(document.getElementById('devWin'), null, null); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        st_90 = J(R, MEAS_STATE_JS)
        R("UI.scale = 100; applyScale(); dsDevApply(document.getElementById('devWin'), null, null); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        ok(abs(st_90['zoom'] - 0.9) < 1e-2
           and abs(st_90['w'] - st_90['fit'][0]) <= 4
           and st_90['hr']['bottom'] <= st_90['wr']['top'] + 1.5
           and not st_90['overlapAny'],
           'at 90% interface scale (ZOOM=0.9), dsDevApply fits cleanly and the tab stays above #devWin without overlap',
           {'zoom': st_90['zoom'], 'w': st_90['w'], 'fit': st_90['fit'], 'hr': st_90['hr'], 'wr': st_90['wr']})

        # Light performance mode
        R("pmSetStop(1); dsDevApply(document.getElementById('devWin'), null, null); 0")
        pg.evaluate(WAIT_FRAME)
        st_lite = J(R, "({ lite: document.body.classList.contains('lite'), st: " + MEAS_STATE_JS + " })")
        R("pmSetOn(false); 0")
        pg.evaluate(WAIT_FRAME)
        ok(st_lite['lite'] and not st_lite['st']['hidden']
           and st_lite['st']['hr']['bottom'] <= st_lite['st']['wr']['top'] + 1.5
           and abs(st_lite['st']['w'] - st_lite['st']['fit'][0]) <= 4,
           'Light performance mode keeps #devWin tab geometry and device auto-fit intact',
           {'lite': st_lite['lite'], 'w': st_lite['st']['w'], 'fit': st_lite['st']['fit']})

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsh1PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            st_lt = J(R, "({ isLight: document.documentElement.classList.contains('tm-light'), st: " + MEAS_STATE_JS + " })")
            R("if (window.__dsh1PrevTm && window.__dsh1PrevTm.id) lfTmPick(window.__dsh1PrevTm.id, window.__dsh1PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(200)
            ok(st_lt['isLight'] and not st_lt['st']['hidden']
               and st_lt['st']['hr']['bottom'] <= st_lt['st']['wr']['top'] + 1.5
               and not st_lt['st']['overlapAny'],
               'Light theme (tm-light) keeps #devWin tab above top-right with zero overlap',
               {'isLight': st_lt['isLight'], 'hr': st_lt['st']['hr'], 'wr': st_lt['st']['wr']})

        # =====================================================================
        # 9. Back to panel (.dvdock) and Close (.fwc) buttons
        # =====================================================================
        R("(() => { const w = document.getElementById('devWin'); w.style.left = '120px'; w.style.top = '140px'; return 0; })()")
        pg.evaluate(WAIT_FRAME)
        pg.locator('#devWin > .fwh .dvdock').click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        docked = J(R, r"""({
          devPop: !!UI.devPop,
          fxHide: !!UI.fxHide,
          winHidden: !!document.getElementById('devWin').hidden,
          inFx: document.getElementById('fx').contains(document.getElementById('fxin')),
          fxPopped: document.getElementById('fx').classList.contains('popped'),
          fxWrap: document.getElementById('fxin').classList.contains('wrap'),
        })""")
        ok(not docked['devPop'] and not docked['fxHide'] and docked['winHidden']
           and docked['inFx'] and not docked['fxPopped'] and not docked['fxWrap'],
           'clicking Back to panel (.dvdock) returns #fxin to the docked panel with panel shown',
           docked)

        # Pop again via devPop(true) and close via .fwc -> hides #devWin and collapses #fx
        R("devPop(true); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        pg.locator('#devWin > .fwh .fwc').click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        closed = J(R, r"""({
          devPop: !!UI.devPop,
          fxHide: !!UI.fxHide,
          winHidden: !!document.getElementById('devWin').hidden,
          fxCollapsed: document.getElementById('fx').classList.contains('collapsed'),
          inFx: document.getElementById('fx').contains(document.getElementById('fxin')),
        })""")
        ok(not closed['devPop'] and closed['fxHide'] and closed['winHidden']
           and closed['fxCollapsed'] and closed['inFx'],
           'clicking Close (.fwc) closes #devWin, returns #fxin to #fx, and collapses the panel',
           closed)

        # =====================================================================
        # 10. Restore baseline state & assert zero console/page errors
        # =====================================================================
        R(r"""(() => {
          if (window.__dsh1OrigFx) {
            const t = S.tracks.find(q => q.id === window.__dsh1OrigFx.tid);
            if (t) t.fx = window.__dsh1OrigFx.fx;
            delete window.__dsh1OrigFx;
          }
          const sv = window.__dsh1Save;
          if (sv) {
            if (sv.devPop) devPop(true); else devPop(false);
            devHide(sv.fxHide);
            if (sv.devFitAuto === undefined) delete UI.devFitAuto; else UI.devFitAuto = sv.devFitAuto;
            if (sv.win === undefined) delete UI.win; else UI.win = sv.win;
            if (sv.winSized === undefined) delete UI.winSized; else UI.winSized = sv.winSized;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            if (sv.selT) selectTrack(sv.selT);
            applyScale();
            saveUI();
            dirty = true;
            delete window.__dsh1Save;
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors/warnings and zero page errors', logs[:5])
    finally:
        b.close()

print(f"{N[0]} checks, {len(FAIL)} failed", flush=True)
sys.exit(1 if FAIL else 0)
