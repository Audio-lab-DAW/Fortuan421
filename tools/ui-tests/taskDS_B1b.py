#!/usr/bin/env python3
# for: task GEM-22
# target: task DS-B1b (lane A, pick S3 — pop-up browser where you click, frecency per search word, Enter inserts best match, v0.466)
"""Task DS-B1b (lane A, pick S3 — pop-up browser, word frecency & type-Enter insert):
   - Presence & DS-B1b helpers:
     * DSFR_HL === 14 days (14 * 864e5 ms), dsB1FrT, dsB1FrScore, dsB1FrSort,
       dsB1FrNote, dsB1Enter, dsB1Pop exist; catalogue mode active (dsB1Cat()).
   - Pop-up placement on real click (Instrument + button, Change instrument, Effects):
     * Clicking .addrow [data-add=inst] records DSCP outside #ib, opens #ib with
       DSPOP set, applies the smaller pop-up size (min(1120px,94vw) x min(720px,88vh))
       when UI.ibSize is unset, positions the top-left near (clickX-56, clickY-18)
       clamped within 8 px of viewport edges, and focuses #dsbQ.
     * Closing without dragging restores UI.ibPos to its previous value, clears
       DSPOP and temporary width/height, and does not save the pop-up position.
     * Edge clamping at top-left and bottom-right corners keeps the sheet inside
       the viewport (8 px margin).
     * Clicking [data-s=browse] ("Change…") pops up near that click in Change mode
       with #dsbQ focused; Escape restores position without changing the track.
     * Clicking inside #ib never overwrites DSCP.
   - Keyboard / stale-click centering, manual drag & user resize precedence:
     * Opening via keyboard Command Palette (Ctrl+K -> "Instrument browser" -> Enter)
       when no click occurred in the last 1.5 s opens centred at the full sheet size
       (DSPOP === null, UI.ibPos stays {0,0}) with #dsbQ focused.
     * Dragging #ib .ibnav by hand saves UI.ibPos; closing preserves the dragged
       position, and a subsequent click keeps the browser at that saved position
       instead of popping up by the click. Double-clicking .ibnav resets UI.ibPos.
     * User-resized UI.ibSize is respected on click pop-up (DSPOP.sz === false;
       width/height stay at UI.ibSize and are not wiped on close).
   - Type-and-Enter insertion (dsB1Enter), insert index & word frecency:
     * Instrument browser opened at an explicit track index (openBrowser(null, 1)):
       typing "bass" and pressing Enter inserts the first match at index 1 and
       records UI.dsbFr.i.bass[<key>].
     * Opening again, typing "bass", choosing a later match with ArrowDown and
       pressing Enter promotes that choice to #1 on the next "bass" search AND on
       prefix queries like "ba"; picking it again increments the decayed count.
     * Pressing Enter with an empty search and no selection selects the first row
       without closing (dsB1Step(1)); a second Enter inserts it and closes.
     * Pressing Enter when the current selection is filtered out by a new query
       inserts the first visible matching row; 0 matches is a safe no-op.
     * Effects browser opened by real click on .addfxb: pops up by the click,
       typing "comp" and pressing Enter adds Compressor to the selected track and
       records into UI.dsbFr.f separately from UI.dsbFr.i.
   - Frecency unit contracts:
     * 14-day half-life decay (1x DSFR_HL -> 0.5x score, 2x DSFR_HL -> 0.25x),
       prefix matching, multi-word storage & scoring, tie-breaking by catalogue
       order, 150-word eviction cap keeping newest words, and i/f separation.
   - Zoom (0.9), Light performance mode (pmSetStop(1)), Light theme (tm-light),
     and zero console/page errors.
   python3 tools/ui-tests/taskDS_B1b.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function dsB1Pop(' not in SRC or 'function dsB1FrSort(' not in SRC:
    print('DS-B1b is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsb1bi')){"
    "sessionStorage.setItem('dsb1bi','1');"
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
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    return b, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


SNAP_IB = r"""(() => {
  const m = document.getElementById('ib');
  const sh = m && m.querySelector('.sheet');
  const r = sh ? sh.getBoundingClientRect() : { left: 0, top: 0, right: 0, bottom: 0, width: 0, height: 0 };
  const q = document.getElementById('dsbQ');
  return {
    hidden: !m || m.hidden,
    mode: ib ? ib.mode : null,
    sel: ib ? ib.sel : null,
    chg: typeof chgOn === 'function' ? chgOn() : false,
    focusId: document.activeElement ? document.activeElement.id : '',
    qVal: q ? q.value : '',
    rows: [...document.querySelectorAll('#dsbRows .dsbr')].map(el => el.dataset.k),
    rect: {
      l: Math.round(r.left * 10) / 10,
      t: Math.round(r.top * 10) / 10,
      r: Math.round(r.right * 10) / 10,
      b: Math.round(r.bottom * 10) / 10,
      w: Math.round(r.width * 10) / 10,
      h: Math.round(r.height * 10) / 10,
    },
    vw: innerWidth,
    vh: innerHeight,
    zoom: ZOOM,
    styleW: sh ? sh.style.width : '',
    styleH: sh ? sh.style.height : '',
    translate: sh ? sh.style.translate : '',
    ibPos: UI.ibPos ? { x: UI.ibPos.x, y: UI.ibPos.y } : null,
    ibSize: UI.ibSize ? { w: UI.ibSize.w, h: UI.ibSize.h } : null,
    dspop: DSPOP ? { x: DSPOP.x, y: DSPOP.y, sz: DSPOP.sz, prev: DSPOP.prev } : null,
    dscp: DSCP ? { x: DSCP.x, y: DSCP.y, age: Math.round(performance.now() - DSCP.t) } : null,
  };
})()"""

RESET_IB = r"""(() => {
  const m = document.getElementById('ib');
  if (m && !m.hidden) m.hidden = true;
  if (typeof CHG !== 'undefined' && CHG && typeof chgEnd === 'function') chgEnd(false);
  DSPOP = null;
  DSCP = null;
  UI.ibView = 'list';
  UI.ibPos = { x: 0, y: 0 };
  delete UI.ibSize;
  const sh = document.querySelector('#ib .sheet');
  if (sh) {
    sh.style.width = '';
    sh.style.height = '';
    sh.style.translate = '0px 0px';
    delete sh.dataset.user;
  }
  saveUI();
  return 0;
})()"""

with sync_playwright() as p:
    b, pg, R, logs = boot(p)
    try:
        print('version', R("VERSION"))

        # Save baseline UI state to restore cleanly at end
        R(r"""(() => {
          window.__dsb1bSave = {
            ibView: UI.ibView,
            ibPos: UI.ibPos ? Object.assign({}, UI.ibPos) : null,
            ibSize: UI.ibSize ? Object.assign({}, UI.ibSize) : null,
            dsbFr: UI.dsbFr ? JSON.parse(JSON.stringify(UI.dsbFr)) : null,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
          };
          return 0;
        })()""")
        R(RESET_IB)
        R("UI.dsbFr = { i: {}, f: {} }; saveUI(); 0")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, helpers & half-life constant
        # =====================================================================
        meta = J(R, r"""({
          hl: DSFR_HL,
          cat: dsB1Cat(),
          fns: [
            typeof dsB1FrT,
            typeof dsB1FrScore,
            typeof dsB1FrSort,
            typeof dsB1FrNote,
            typeof dsB1Enter,
            typeof dsB1Pop,
          ],
        })""")
        ok(meta['hl'] == 14 * 86400000 and meta['cat'] and all(x == 'function' for x in meta['fns']),
           'DS-B1b helpers exist, catalogue mode active, half-life is 14 days',
           meta)

        # =====================================================================
        # 2. Pop-up placement on real click (.addrow [data-add=inst]) + restore
        # =====================================================================
        btn_pt = J(R, r"""(() => {
          const btn = document.querySelector('.addrow [data-add="inst"]');
          if (!btn) return null;
          btn.scrollIntoView({ block: 'center' });
          const r = btn.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        ok(btn_pt is not None and btn_pt['x'] > 0 and btn_pt['y'] > 0,
           'Add instrument button (.addrow [data-add=inst]) is visible for real click',
           btn_pt)

        pg.mouse.click(btn_pt['x'], btn_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_pop = J(R, SNAP_IB)
        exp_l = max(8, min(s_pop['vw'] - s_pop['rect']['w'] - 8, btn_pt['x'] - 56))
        exp_t = max(8, min(s_pop['vh'] - s_pop['rect']['h'] - 8, btn_pt['y'] - 18))
        ok(not s_pop['hidden'] and s_pop['mode'] == 'inst' and s_pop['focusId'] == 'dsbQ'
           and s_pop['dspop'] is not None and s_pop['dspop']['sz'] is True
           and s_pop['rect']['w'] <= 1121 and s_pop['rect']['h'] <= 721
           and abs(s_pop['rect']['l'] - exp_l) <= 4 and abs(s_pop['rect']['t'] - exp_t) <= 4,
           'clicking + Instrument pops browser up by click at smaller sheet size with focus in #dsbQ',
           {'pt': btn_pt, 'exp': [exp_l, exp_t], 'rect': s_pop['rect'], 'focus': s_pop['focusId'], 'dspop': s_pop['dspop']})

        # Click inside #ib does NOT overwrite DSCP
        dscp_before = J(R, "DSCP ? { x: DSCP.x, y: DSCP.y, t: DSCP.t } : null")
        q_pt = J(R, r"""(() => {
          const q = document.getElementById('dsbQ');
          const r = q.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        pg.mouse.click(q_pt['x'], q_pt['y'])
        pg.evaluate(WAIT_FRAME)
        dscp_after = J(R, "DSCP ? { x: DSCP.x, y: DSCP.y, t: DSCP.t } : null")
        ok(dscp_before is not None and dscp_after == dscp_before,
           'pointerdown inside #ib leaves DSCP untouched',
           {'before': dscp_before, 'after': dscp_after})

        # Closing without dragging restores UI.ibPos & clears temporary pop-up size
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        s_cls = J(R, r"""(() => {
          const m = document.getElementById('ib'), sh = m.querySelector('.sheet');
          const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
          return {
            hidden: m.hidden,
            dspop: DSPOP,
            ibPos: UI.ibPos,
            savedPos: saved.ibPos || null,
            styleW: sh.style.width,
            styleH: sh.style.height,
            translate: sh.style.translate,
          };
        })()""")
        ok(s_cls['hidden'] and s_cls['dspop'] is None
           and s_cls['ibPos'] == {'x': 0, 'y': 0}
           and (s_cls['savedPos'] is None or s_cls['savedPos'] == {'x': 0, 'y': 0})
           and s_cls['styleW'] == '' and s_cls['styleH'] == '',
           'closing pop-up without dragging restores UI.ibPos, clears inline pop-up size, and does not persist pop-up pos',
           s_cls)

        # Edge clamping: near top-left (10,10) and near bottom-right (vw-10, vh-10)
        clamp_res = J(R, r"""(() => {
          const run = (cx, cy) => {
            DSCP = { x: cx, y: cy, t: performance.now() };
            openBrowser(null);
            const r = document.querySelector('#ib .sheet').getBoundingClientRect();
            const out = {
              l: Math.round(r.left * 10) / 10,
              t: Math.round(r.top * 10) / 10,
              r: Math.round(r.right * 10) / 10,
              b: Math.round(r.bottom * 10) / 10,
              vw: innerWidth,
              vh: innerHeight,
            };
            document.getElementById('ib').hidden = true;
            return out;
          };
          const tl = run(10, 10);
          return { tl };
        })()""")
        pg.evaluate(WAIT_FRAME)
        clamp_br = J(R, r"""(() => {
          DSCP = { x: innerWidth - 10, y: innerHeight - 10, t: performance.now() };
          openBrowser(null);
          const r = document.querySelector('#ib .sheet').getBoundingClientRect();
          const out = {
            l: Math.round(r.left * 10) / 10,
            t: Math.round(r.top * 10) / 10,
            r: Math.round(r.right * 10) / 10,
            b: Math.round(r.bottom * 10) / 10,
            vw: innerWidth,
            vh: innerHeight,
          };
          document.getElementById('ib').hidden = true;
          return out;
        })()""")
        pg.evaluate(WAIT_FRAME)
        tl = clamp_res['tl']
        ok(tl['l'] >= 7 and tl['l'] <= 12 and tl['t'] >= 7 and tl['t'] <= 12
           and clamp_br['r'] <= clamp_br['vw'] - 7 and clamp_br['b'] <= clamp_br['vh'] - 7
           and clamp_br['l'] >= 7 and clamp_br['t'] >= 7,
           'pop-up browser clamps inside viewport edges with 8 px margin at top-left and bottom-right clicks',
           {'tl': tl, 'br': clamp_br})

        # Clicking Change instrument ([data-s=browse]) pops up near the click in Change mode
        chg_pt = J(R, r"""(() => {
          const t = S.tracks.find(x => x.kind === 'inst' && x.inst && PRESETS[x.inst.preset]);
          if (!t) return null;
          selectTrack(t.id);
          renderFx();
          const b = document.querySelector('#fxin [data-s="browse"]');
          if (!b) return null;
          b.scrollIntoView({ block: 'center', inline: 'center' });
          const r = b.getBoundingClientRect();
          return { tid: t.id, preset: t.inst.preset, x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        ok(chg_pt is not None and chg_pt['x'] > 0 and chg_pt['y'] > 0,
           'instrument Change button ([data-s=browse]) is visible for real click',
           chg_pt)

        pg.mouse.click(chg_pt['x'], chg_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_chg = J(R, SNAP_IB)
        ok(not s_chg['hidden'] and s_chg['chg'] and s_chg['dspop'] is not None
           and s_chg['focusId'] == 'dsbQ' and s_chg['rect']['w'] <= 1121,
           'clicking Change… on an instrument opens Change mode popped up by click with focus in #dsbQ',
           {'chg': s_chg['chg'], 'focus': s_chg['focusId'], 'dspop': s_chg['dspop'], 'rect': s_chg['rect']})

        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        chg_after = J(R, r"""(() => {
          const t = S.tracks.find(x => x.id === %s);
          return { hidden: document.getElementById('ib').hidden, preset: t && t.inst ? t.inst.preset : null, ibPos: UI.ibPos };
        })()""" % json.dumps(chg_pt['tid']))
        ok(chg_after['hidden'] and chg_after['preset'] == chg_pt['preset'] and chg_after['ibPos'] == {'x': 0, 'y': 0},
           'Escape from popped-up Change browser keeps original instrument and restores UI.ibPos',
           chg_after)

        # =====================================================================
        # 3. Keyboard Command Palette centering, manual drag & user resize
        # =====================================================================
        # Stale click (> 1500 ms ago) + Command Palette keyboard open -> centred full sheet
        R("DSCP = { x: 100, y: 100, t: performance.now() - 2500 }; UI.ibPos = { x: 0, y: 0 }; delete UI.ibSize; 0")
        pg.keyboard.press('Control+k')
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('Instrument browser')
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        s_kb = J(R, SNAP_IB)
        cx_diff = abs((s_kb['rect']['l'] + s_kb['rect']['r']) / 2 - s_kb['vw'] / 2)
        cy_diff = abs((s_kb['rect']['t'] + s_kb['rect']['b']) / 2 - s_kb['vh'] / 2)
        ok(not s_kb['hidden'] and s_kb['dspop'] is None and s_kb['focusId'] == 'dsbQ'
           and s_kb['styleW'] == '' and s_kb['styleH'] == ''
           and s_kb['rect']['w'] > 1200 and cx_diff <= 4 and cy_diff <= 4,
           'opening via Command Palette (keyboard, stale click > 1.5 s) opens centred at full sheet size with #dsbQ focused',
           {'dspop': s_kb['dspop'], 'focus': s_kb['focusId'], 'rect': s_kb['rect'], 'cdiff': [cx_diff, cy_diff]})

        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)

        # Manual drag once -> saved position wins on subsequent click; dblclick resets
        pg.mouse.click(btn_pt['x'], btn_pt['y'])
        pg.evaluate(WAIT_FRAME)
        drag_start = J(R, r"""(() => {
          const ttl = document.querySelector('#ib .ibnav .ibttl');
          const r = ttl.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2), p0: Object.assign({}, UI.ibPos) };
        })()""")
        pg.mouse.move(drag_start['x'], drag_start['y'])
        pg.mouse.down()
        pg.mouse.move(drag_start['x'] + 95, drag_start['y'] + 42, steps=6)
        pg.mouse.up()
        pg.evaluate(WAIT_FRAME)
        dragged_pos = J(R, "Object.assign({}, UI.ibPos)")
        ok(abs(dragged_pos['x'] - drag_start['p0']['x']) > 40 or abs(dragged_pos['y'] - drag_start['p0']['y']) > 20,
           'dragging #ib .ibnav moves UI.ibPos away from pop-up coordinates',
           {'p0': drag_start['p0'], 'dragged': dragged_pos})

        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        kept_after_close = J(R, r"""(() => {
          const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
          return { ibPos: UI.ibPos, savedPos: saved.ibPos || null };
        })()""")
        ok(abs(kept_after_close['ibPos']['x'] - dragged_pos['x']) < 1
           and abs(kept_after_close['ibPos']['y'] - dragged_pos['y']) < 1
           and kept_after_close['savedPos'] is not None
           and abs(kept_after_close['savedPos']['x'] - dragged_pos['x']) < 1,
           'closing after manual drag keeps and persists the user-dragged UI.ibPos',
           kept_after_close)

        # Re-open by real click: saved manual position wins (DSPOP === null)
        pg.mouse.click(btn_pt['x'], btn_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_win = J(R, SNAP_IB)
        ok(not s_win['hidden'] and s_win['dspop'] is None
           and abs(s_win['ibPos']['x'] - dragged_pos['x']) < 1
           and abs(s_win['ibPos']['y'] - dragged_pos['y']) < 1
           and s_win['focusId'] == 'dsbQ',
           'subsequent click keeps browser at saved manual position (DSPOP null) with #dsbQ focused',
           {'dspop': s_win['dspop'], 'ibPos': s_win['ibPos'], 'expected': dragged_pos, 'focus': s_win['focusId']})

        # Double-click .ibnav .ibttl resets UI.ibPos to {0,0}
        dbl_pt = J(R, r"""(() => {
          const ttl = document.querySelector('#ib .ibnav .ibttl');
          const r = ttl.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        pg.mouse.dblclick(dbl_pt['x'], dbl_pt['y'])
        pg.evaluate(WAIT_FRAME)
        rst_pos = J(R, "Object.assign({}, UI.ibPos)")
        ok(rst_pos == {'x': 0, 'y': 0},
           'double-clicking #ib .ibnav resets UI.ibPos back to {0, 0}',
           rst_pos)
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)

        # User-resized UI.ibSize is respected during click pop-up and not wiped on close
        R("UI.ibPos = { x: 0, y: 0 }; UI.ibSize = { w: 920, h: 540 }; saveUI(); 0")
        pg.mouse.click(btn_pt['x'], btn_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_rsz = J(R, SNAP_IB)
        ok(not s_rsz['hidden'] and s_rsz['dspop'] is not None and s_rsz['dspop']['sz'] is False
           and abs(s_rsz['rect']['w'] - 920) <= 3 and abs(s_rsz['rect']['h'] - 540) <= 3,
           'pop-up preserves custom UI.ibSize instead of overwriting with default pop-up dimensions',
           {'dspop': s_rsz['dspop'], 'rect': s_rsz['rect']})
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        rsz_after = J(R, "({ w: document.querySelector('#ib .sheet').style.width, h: document.querySelector('#ib .sheet').style.height, ibSize: UI.ibSize })")
        ok(rsz_after['w'] == '920px' and rsz_after['h'] == '540px' and rsz_after['ibSize'] == {'w': 920, 'h': 540},
           'closing pop-up leaves custom UI.ibSize intact',
           rsz_after)
        R(RESET_IB)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 4. Type-and-Enter insertion, caller index, Arrow pick & word frecency
        # =====================================================================
        R("UI.dsbFr = { i: {}, f: {} }; saveUI(); 0")
        n_before = J(R, "S.tracks.length")
        R("DSCP = null; openBrowser(null, 1); 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('bass')
        pg.evaluate(WAIT_FRAME)
        rows1 = J(R, "[...document.querySelectorAll('#dsbRows .dsbr')].map(r => r.dataset.k)")
        ok(len(rows1) >= 2 and J(R, "ib.sel") is None,
           'typing "bass" filters to >= 2 instruments while ib.sel is still null',
           rows1)

        k0, k1 = rows1[0], rows1[1]
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        ins1 = J(R, r"""({
          hidden: document.getElementById('ib').hidden,
          n: S.tracks.length,
          at1: S.tracks[1] && S.tracks[1].inst ? S.tracks[1].inst.preset : null,
          fr: UI.dsbFr && UI.dsbFr.i && UI.dsbFr.i.bass ? UI.dsbFr.i.bass : null,
        })""")
        ok(ins1['hidden'] and ins1['n'] == n_before + 1 and ins1['at1'] == k0
           and ins1['fr'] is not None and k0 in ins1['fr'] and ins1['fr'][k0][0] >= 1,
           'type "bass" + Enter inserts first match at caller index 1 and records frecency',
           {'k0': k0, 'ins1': ins1})

        # Wait a short tick so next timestamp is strictly later than k0's
        pg.wait_for_timeout(40)

        # Open again, type "bass", ArrowDown twice to select k1, Enter -> inserts k1 & promotes k1
        R("DSCP = null; openBrowser(null, 1); 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('bass')
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('ArrowDown')
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('ArrowDown')
        pg.evaluate(WAIT_FRAME)
        picked = J(R, "ib.sel")
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        ins2 = J(R, r"""({
          hidden: document.getElementById('ib').hidden,
          n: S.tracks.length,
          at1: S.tracks[1] && S.tracks[1].inst ? S.tracks[1].inst.preset : null,
          fr: UI.dsbFr && UI.dsbFr.i && UI.dsbFr.i.bass ? UI.dsbFr.i.bass : null,
        })""")
        ok(picked == k1 and ins2['hidden'] and ins2['n'] == n_before + 2 and ins2['at1'] == k1
           and ins2['fr'] is not None and k1 in ins2['fr'],
           'ArrowDown to second "bass" match + Enter inserts that match at index 1 and notes frecency',
           {'k1': k1, 'picked': picked, 'ins2': ins2})

        # Next time: typing "bass" AND prefix "ba" both place k1 first!
        R("DSCP = null; openBrowser(null); 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('bass')
        pg.evaluate(WAIT_FRAME)
        rows_after = J(R, "[...document.querySelectorAll('#dsbRows .dsbr')].map(r => r.dataset.k)")
        pg.keyboard.press('Escape')  # clears #dsbQ while keeping browser open
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('ba')
        pg.evaluate(WAIT_FRAME)
        rows_prefix = J(R, "[...document.querySelectorAll('#dsbRows .dsbr')].map(r => r.dataset.k)")
        ok(rows_after and rows_after[0] == k1 and rows_prefix and rows_prefix[0] == k1,
           'previously picked "bass" sound rises to #1 for both "bass" and prefix "ba"',
           {'k1': k1, 'bass': rows_after[:4], 'ba': rows_prefix[:4]})

        # Pressing Enter now inserts k1 again and accumulates its decayed count (> 1.9)
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        fr_acc = J(R, "UI.dsbFr && UI.dsbFr.i ? { bass: UI.dsbFr.i.bass, ba: UI.dsbFr.i.ba } : null")
        ok(fr_acc is not None and fr_acc['ba'] is not None and k1 in fr_acc['ba'] and fr_acc['ba'][k1][0] >= 1,
           'Enter on prefix "ba" inserts promoted #1 and records prefix word frecency',
           fr_acc)

        # Also pick k1 a second time on exact word "bass" to verify accumulation on same word
        R("DSCP = null; openBrowser(null); 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('bass')
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        bass_k1 = J(R, "UI.dsbFr.i.bass && UI.dsbFr.i.bass[%s]" % json.dumps(k1))
        ok(bass_k1 is not None and bass_k1[0] > 1.9,
           'choosing the same sound for the same word accumulates decayed frecency count (> 1.9)',
           bass_k1)

        # Empty search + Enter with ib.sel===null selects first row without closing; second Enter inserts
        n_emp = J(R, "S.tracks.length")
        R("DSCP = null; openBrowser(null); 0")
        pg.evaluate(WAIT_FRAME)
        first_all = J(R, "document.querySelector('#dsbRows .dsbr').dataset.k")
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        emp1 = J(R, "({ hidden: document.getElementById('ib').hidden, sel: ib.sel, n: S.tracks.length })")
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        emp2 = J(R, "({ hidden: document.getElementById('ib').hidden, n: S.tracks.length, last: S.tracks[S.tracks.length - 1].inst.preset })")
        ok(not emp1['hidden'] and emp1['sel'] == first_all and emp1['n'] == n_emp
           and emp2['hidden'] and emp2['n'] == n_emp + 1 and emp2['last'] == first_all,
           'empty search: first Enter selects first row without closing; second Enter inserts it',
           {'first': first_all, 'emp1': emp1, 'emp2': emp2})

        # Current ib.sel filtered out by new query -> Enter inserts R[0] of filtered rows
        n_flt = J(R, "S.tracks.length")
        R("DSCP = null; openBrowser(null); 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('ArrowDown')
        pg.evaluate(WAIT_FRAME)
        sel_init = J(R, "ib.sel")
        # Pick a search term that does not match sel_init
        target_q = 'kick' if sel_init != 'kick' else 'reese'
        pg.keyboard.type(target_q)
        pg.evaluate(WAIT_FRAME)
        flt_rows = J(R, "[...document.querySelectorAll('#dsbRows .dsbr')].map(r => r.dataset.k)")
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        flt_after = J(R, "({ hidden: document.getElementById('ib').hidden, n: S.tracks.length, last: S.tracks[S.tracks.length - 1].inst.preset })")
        ok(sel_init not in flt_rows and len(flt_rows) >= 1
           and flt_after['hidden'] and flt_after['n'] == n_flt + 1 and flt_after['last'] == flt_rows[0],
           'when selected row is filtered out by typed query, Enter inserts the first matching row',
           {'sel_init': sel_init, 'q': target_q, 'rows': flt_rows[:3], 'after': flt_after})

        # Zero-match query + Enter is a safe no-op
        n_zero = J(R, "S.tracks.length")
        R("DSCP = null; openBrowser(null); 0")
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.type('zzzznosuchsound999')
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        z_res = J(R, "({ hidden: document.getElementById('ib').hidden, n: S.tracks.length, rows: document.querySelectorAll('#dsbRows .dsbr').length })")
        ok(not z_res['hidden'] and z_res['n'] == n_zero and z_res['rows'] == 0,
           'Enter with zero search matches keeps browser open and leaves track list untouched',
           z_res)
        pg.keyboard.press('Escape')  # clears #dsbQ
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.press('Escape')  # closes #ib
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 5. Effects browser: click pop-up, type "comp" + Enter adds Compressor
        # =====================================================================
        R(RESET_IB)
        fx_pt = J(R, r"""(() => {
          const t = S.tracks.find(x => x.kind === 'inst');
          if (!t) return null;
          selectTrack(t.id);
          renderFx();
          const b = document.querySelector('#fxin .addfxb, #fxin [data-s="fxbrowse"]');
          if (!b) return null;
          b.scrollIntoView({ block: 'center', inline: 'center' });
          const r = b.getBoundingClientRect();
          return { tid: t.id, fxLen: t.fx.length, x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        ok(fx_pt is not None and fx_pt['x'] > 0 and fx_pt['y'] > 0,
           'Add effect button (.addfxb) is visible for real click',
           fx_pt)

        pg.mouse.click(fx_pt['x'], fx_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_fx = J(R, SNAP_IB)
        ok(not s_fx['hidden'] and s_fx['mode'] == 'fx' and s_fx['focusId'] == 'dsbQ'
           and s_fx['dspop'] is not None and s_fx['rect']['w'] <= 1121,
           'clicking + Add effect opens Effects Browser popped up by click with focus in #dsbQ',
           {'mode': s_fx['mode'], 'focus': s_fx['focusId'], 'dspop': s_fx['dspop'], 'rect': s_fx['rect']})

        pg.keyboard.type('comp')
        pg.evaluate(WAIT_FRAME)
        fx_rows = J(R, "[...document.querySelectorAll('#dsbRows .dsbr')].map(r => r.dataset.k)")
        pg.keyboard.press('Enter')
        pg.evaluate(WAIT_FRAME)
        fx_after = J(R, r"""(() => {
          const t = S.tracks.find(x => x.id === %s);
          return {
            hidden: document.getElementById('ib').hidden,
            len: t ? t.fx.length : -1,
            added: t && t.fx.length ? t.fx[t.fx.length - 1].type : null,
            frF: UI.dsbFr && UI.dsbFr.f ? UI.dsbFr.f : null,
            frIHasComp: !!(UI.dsbFr && UI.dsbFr.i && UI.dsbFr.i.comp),
          };
        })()""" % json.dumps(fx_pt['tid']))
        ok(fx_rows and fx_rows[0] == 'comp' and fx_after['hidden']
           and fx_after['len'] == fx_pt['fxLen'] + 1 and fx_after['added'] == 'comp'
           and fx_after['frF'] is not None and 'comp' in fx_after['frF']
           and 'comp' in fx_after['frF']['comp'] and not fx_after['frIHasComp'],
           'Effects browser: type "comp" + Enter adds Compressor and records into UI.dsbFr.f separately from UI.dsbFr.i',
           {'rows': fx_rows[:4], 'after': fx_after})

        # =====================================================================
        # 6. Frecency unit contracts: half-life, prefix, multi-word, tie-break, 150 cap
        # =====================================================================
        unit_res = J(R, r"""(() => {
          const savedFr = UI.dsbFr ? JSON.parse(JSON.stringify(UI.dsbFr)) : null;
          const savedQ = DSB.q;
          const savedIb = ib;
          const now = Date.now();
          const T = {
            compressor: { comp: [2, now - DSFR_HL], ott: [2, now - 2 * DSFR_HL] },
            warm: { pad: [1, now] },
            pad: { pad: [1, now], strings: [1, now] },
          };
          const s1 = dsB1FrScore('comp', ['co'], T, now);
          const s2 = dsB1FrScore('ott', ['comp'], T, now);
          const s0 = dsB1FrScore('comp', ['eq'], T, now);
          const sMulti = dsB1FrScore('pad', ['wa', 'pa'], T, now);

          // Sort stability on ties and descending score ordering
          ib = { mode: 'inst' };
          UI.dsbFr = { i: { synth: { a: [1, now], b: [3, now], c: [1, now] } }, f: {} };
          DSB.q = 'syn';
          const sorted = dsB1FrSort([{ k: 'a' }, { k: 'b' }, { k: 'c' }, { k: 'd' }]).map(x => x.k);

          // Multi-word note storage + 150-word eviction cap
          UI.dsbFr = { i: {}, f: {} };
          DSB.q = '  Warm   Pad  ';
          dsB1FrNote('pad');
          const multiStored = {
            warm: !!(UI.dsbFr.i.warm && UI.dsbFr.i.warm.pad),
            pad: !!(UI.dsbFr.i.pad && UI.dsbFr.i.pad.pad),
          };

          // Fill 155 words with ascending timestamps; verify oldest 5 evicted & 150 kept
          UI.dsbFr = { i: {}, f: {} };
          for (let j = 0; j < 154; j++) {
            UI.dsbFr.i['w' + j] = { sub: [1, now - (200 - j) * 1000] };
          }
          DSB.q = 'wnewest1 wnewest2';
          dsB1FrNote('sub');
          const capKeys = Object.keys(UI.dsbFr.i);
          const capCheck = {
            len: capKeys.length,
            hasOld0: 'w0' in UI.dsbFr.i,
            hasOld5: 'w5' in UI.dsbFr.i,
            hasOld6: 'w6' in UI.dsbFr.i,
            hasNew1: 'wnewest1' in UI.dsbFr.i,
            hasNew2: 'wnewest2' in UI.dsbFr.i,
          };

          // Restore
          UI.dsbFr = savedFr || { i: {}, f: {} };
          DSB.q = savedQ;
          ib = savedIb;
          saveUI();
          return { s1, s2, s0, sMulti, sorted, multiStored, capCheck };
        })()""")
        ok(abs(unit_res['s1'] - 1.0) < 1e-4 and abs(unit_res['s2'] - 0.5) < 1e-4
           and unit_res['s0'] == 0 and abs(unit_res['sMulti'] - 2.0) < 1e-4,
           'dsB1FrScore enforces 14-day half-life decay, prefix matching, and multi-word sum',
           {k: unit_res[k] for k in ('s1', 's2', 's0', 'sMulti')})
        ok(unit_res['sorted'] == ['b', 'a', 'c', 'd'],
           'dsB1FrSort orders by score descending and breaks ties by original catalogue order',
           unit_res['sorted'])
        ok(unit_res['multiStored']['warm'] and unit_res['multiStored']['pad']
           and unit_res['capCheck']['len'] == 150
           and not unit_res['capCheck']['hasOld0'] and not unit_res['capCheck']['hasOld5']
           and unit_res['capCheck']['hasOld6']
           and unit_res['capCheck']['hasNew1'] and unit_res['capCheck']['hasNew2'],
           'dsB1FrNote stores each lowercased query word and trims oldest words at the 150-word cap',
           {'multi': unit_res['multiStored'], 'cap': unit_res['capCheck']})

        # =====================================================================
        # 7. Zoom 0.9, Light performance mode & Light theme
        # =====================================================================
        R(RESET_IB)
        R("UI.scale = 90; applyScale(); 0")
        pg.evaluate(WAIT_FRAME)
        z_pt = J(R, r"""(() => {
          const btn = document.querySelector('.addrow [data-add="inst"]');
          btn.scrollIntoView({ block: 'center' });
          const r = btn.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        pg.mouse.click(z_pt['x'], z_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_zoom = J(R, SNAP_IB)
        ok(not s_zoom['hidden'] and abs(s_zoom['zoom'] - 0.9) < 1e-3
           and s_zoom['dspop'] is not None and s_zoom['focusId'] == 'dsbQ'
           and s_zoom['rect']['l'] >= 6 and s_zoom['rect']['t'] >= 6
           and s_zoom['rect']['r'] <= s_zoom['vw'] - 6 and s_zoom['rect']['b'] <= s_zoom['vh'] - 6,
           'at 90% interface scale (ZOOM=0.9), click pop-up stays inside viewport with #dsbQ focused',
           {'zoom': s_zoom['zoom'], 'rect': s_zoom['rect'], 'focus': s_zoom['focusId']})
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        R("UI.scale = 100; applyScale(); 0")
        pg.evaluate(WAIT_FRAME)

        # Light performance mode (pmSetStop(1))
        R("pmSetStop(1); 0")
        pg.evaluate(WAIT_FRAME)
        l_pt = J(R, r"""(() => {
          const btn = document.querySelector('.addrow [data-add="inst"]');
          btn.scrollIntoView({ block: 'center' });
          const r = btn.getBoundingClientRect();
          return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
        })()""")
        pg.mouse.click(l_pt['x'], l_pt['y'])
        pg.evaluate(WAIT_FRAME)
        s_lite = J(R, SNAP_IB)
        is_lite = J(R, "document.body.classList.contains('lite')")
        ok(is_lite and not s_lite['hidden'] and s_lite['dspop'] is not None and s_lite['focusId'] == 'dsbQ',
           'Light performance mode (pmSetStop(1)) pops up browser by click with #dsbQ focused',
           {'lite': is_lite, 'dspop': s_lite['dspop'], 'focus': s_lite['focusId']})
        pg.keyboard.press('Escape')
        pg.evaluate(WAIT_FRAME)
        R("pmSetOn(false); 0")
        pg.evaluate(WAIT_FRAME)

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsb1bPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            lt_pt = J(R, r"""(() => {
              const btn = document.querySelector('.addrow [data-add="inst"]');
              btn.scrollIntoView({ block: 'center' });
              const r = btn.getBoundingClientRect();
              return { x: Math.round(r.left + r.width / 2), y: Math.round(r.top + r.height / 2) };
            })()""")
            pg.mouse.click(lt_pt['x'], lt_pt['y'])
            pg.evaluate(WAIT_FRAME)
            s_lt = J(R, SNAP_IB)
            is_lt = J(R, "document.documentElement.classList.contains('tm-light')")
            pg.keyboard.press('Escape')
            pg.evaluate(WAIT_FRAME)
            R("if (window.__dsb1bPrevTm && window.__dsb1bPrevTm.id) lfTmPick(window.__dsb1bPrevTm.id, window.__dsb1bPrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(200)
            ok(is_lt and not s_lt['hidden'] and s_lt['dspop'] is not None
               and s_lt['focusId'] == 'dsbQ' and s_lt['rect']['w'] > 600 and s_lt['rect']['h'] > 400,
               'Light theme (tm-light) pops up browser by click with readable bounds and #dsbQ focused',
               {'isLight': is_lt, 'rect': s_lt['rect'], 'focus': s_lt['focusId']})

        # Restore UI state & assert zero console/page errors
        R(r"""(() => {
          const m = document.getElementById('ib');
          if (m && !m.hidden) m.hidden = true;
          const s = window.__dsb1bSave;
          if (s) {
            UI.ibView = s.ibView;
            UI.ibPos = s.ibPos || { x: 0, y: 0 };
            if (s.ibSize) UI.ibSize = s.ibSize; else delete UI.ibSize;
            UI.dsbFr = s.dsbFr || { i: {}, f: {} };
            UI.scale = s.scale;
            if (typeof applyScale === 'function') applyScale();
            if (typeof pmApply === 'function') {
              UI.pm = s.pm && typeof s.pm === 'object' ? Object.assign({}, s.pm) : s.pm;
              UI.liteMan = s.liteMan;
              pmApply();
            }
            saveUI();
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(not logs, 'no console errors or page errors', logs[:4])
    finally:
        b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
