#!/usr/bin/env python3
# for: task GEM-24
# target: task DS-A1 (lane A, picks L5 R3 P1 T2 Z2, AG2 — shared fading grid, dual ruler, engraved separators, playhead, Auto snap, v0.458)
"""Task DS-A1 (lane A, picks L5 R3 P1 T2 Z2, AG2 — grid and ruler):
   - Presence & LOOK.gl tokens:
     * dsA1Fade, dsA1Snap, dsA1Bands, dsA1Lines, dsA1Ruler, stSnapA, snapA, phDraw, lkGrid, lkPR exist.
     * lkT().gl exposes phrase > beat > six > 0 and band > 0.
   - dsA1Fade(sp) (Z2 — smooth fade over one octave 8..16 px):
     * 0 at sp <= 8, 0.5 at sp = 8*sqrt(2), 1 at sp >= 16, strictly monotonic across (8, 16) with no pop.
   - dsA1Bands (L5 — alternating 1 / 4 / 16 bar bands with smooth cross-fade):
     * Zoomed in (ppb=20): 1-bar alternating bands on odd bars (bars 1, 3, 5...).
     * Cross-fade zone (ppb=9): 1-bar and 4-bar bands active together (no pop).
     * Mid zoom (ppb=6): 4-bar alternating bands (bars 4..7, 12..15...).
     * Zoomed far out (ppb=1.5): 16-bar alternating bands (bars 16..31, 48..63...).
     * Non-4/4 time signature (3/4): bands follow barStart/barPos (3-beat width).
   - dsA1Lines (shared fading hairlines):
     * Every line is 1 device px wide (hp = 1/DPX) and snapped to device pixels.
     * Zoom progression (ppb=6 -> 12 -> 24 -> 56): coarse bars + 4-bar phrase hierarchy -> fading beats ->
       fading eighths -> fading sixteenths.
     * UI.subTicks=false hides sixteenths; UI.bars4=false equalises 4-bar lines to bar alpha; UI.gridB scales
       alpha (0 draws nothing).
     * Real mouse wheel zoom over #arr changes V.ppb smoothly without errors.
   - dsA1Ruler (R3 — dual ruler):
     * Top edge (y = TY): bar ticks (9 px) & bar numbers, fading beat (6 px), eighth (4.5 px), sixteenth (3.5 px)
       ticks; beat labels like "2.3" appear when ppb >= 46; bar numbers thin out smoothly when zoomed out.
     * Bottom edge (y = TY + RUL): min:sec in 1-2-5 steps with major (5 px) and minor (3 px) ticks; follows
       tempo map (secOf/beatOf) and non-4/4 time signatures; UI.subTicks=false hides sixteenth ticks.
   - Auto snap (dsA1Snap / stSnapA / snapA) & real clip drag:
     * dsA1Snap() returns 4 / 1 / 0.5 / 0.25 beats across zoom thresholds and respects UI.subTicks.
     * stSnapA follows Auto snap when UI.arSnap is auto/unset, explicit modes when set, and Alt free drag.
     * Real mouse drag of a MIDI clip with Snap on Auto snaps to 0.25 beats at ppb=52 and 1 beat at ppb=14.
   - Engraved track separators (T2):
     * Each visible track row ends with a 1-device-px dark TH.sep line followed by a 1-device-px light highlight.
   - Playhead (P1 — phDraw):
     * Default 'hair' with UI.ph.w unset draws 2 device px at k < 1.5 and 3 device px at k >= 1.5; explicit
       UI.ph.w overrides to 1/k + (w - 1); 'line' shape adds its triangular cap; live #arrPhC paints pixels.
   - Piano roll shared grid (drawPR):
     * Opening a real MIDI clip invokes the same dsA1Lines function with LKP.hp and zoom-fading beats/sub-beats.
   - Settings UI (#setSub, #setBars), 90% zoom, Light performance mode, Light theme (tm-light), and zero
     console/page errors.
   python3 tools/ui-tests/taskDS_A1.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function dsA1Fade(' not in SRC or 'function dsA1Ruler(' not in SRC:
    print('DS-A1 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsa1i')){"
    "sessionStorage.setItem('dsa1i','1');"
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


SPY_GRID_JS = r"""((ppb, vx) => {
  const bands = [], lines = [];
  const _b = dsA1Bands, _l = dsA1Lines;
  const parseA = s => {
    const m = /rgba?\([^,]+,[^,]+,[^,]+(?:,\s*([0-9.]+))?\)/.exec(String(s));
    return m ? (m[1] === undefined ? 1 : parseFloat(m[1])) : -1;
  };
  dsA1Bands = function(g, o) {
    const _fr = g.fillRect;
    g.fillRect = function(x, y, rw, rh) {
      bands.push({ x: +x.toFixed(3), w: +rw.toFixed(3), a: +parseA(g.fillStyle).toFixed(4), fs: String(g.fillStyle) });
      return _fr.apply(this, arguments);
    };
    try { return _b.apply(this, arguments); }
    finally { g.fillRect = _fr; }
  };
  dsA1Lines = function(g, o) {
    const _fr = g.fillRect;
    g.fillRect = function(x, y, rw, rh) {
      lines.push({ x: +x.toFixed(3), w: +rw.toFixed(4), a: +parseA(g.fillStyle).toFixed(4), beat: +((x - X0) / o.ppb + V.x).toFixed(4), fs: String(g.fillStyle) });
      return _fr.apply(this, arguments);
    };
    try { return _l.apply(this, arguments); }
    finally { g.fillRect = _fr; }
  };
  try {
    V.ppb = ppb;
    V.x = vx;
    clampV();
    UVT.force = 1;
    drawArr();
  } finally {
    dsA1Bands = _b;
    dsA1Lines = _l;
  }
  return { X0, DPX, hp: lkGrid(DPX).hp, ppb: V.ppb, vx: V.x, bands, lines };
})"""


SPY_RULER_JS = r"""((ppb, vx) => {
  const ticks = [], texts = [];
  const _r = dsA1Ruler;
  dsA1Ruler = function(g, w, b0, b1) {
    const _fr = g.fillRect, _ft = g.fillText;
    g.fillRect = function(x, y, rw, rh) {
      if (y >= TY - 0.5 && y < TY + RUL + 0.5 && y + rh <= TY + RUL + 0.5) {
        ticks.push({ x: +x.toFixed(3), y: +y.toFixed(2), w: +rw.toFixed(4), h: +rh.toFixed(2), a: +g.globalAlpha.toFixed(3) });
      }
      return _fr.apply(this, arguments);
    };
    g.fillText = function(t, x, y) {
      if (y >= TY && y <= TY + RUL + 0.5) {
        texts.push({ t: String(t), x: +x.toFixed(2), y: +y.toFixed(2), a: +g.globalAlpha.toFixed(3), font: String(g.font) });
      }
      return _ft.apply(this, arguments);
    };
    try { return _r.apply(this, arguments); }
    finally { g.fillRect = _fr; g.fillText = _ft; }
  };
  try {
    V.ppb = ppb;
    V.x = vx;
    clampV();
    UVT.force = 1;
    drawArr();
  } finally {
    dsA1Ruler = _r;
  }
  return { X0, TY, RUL, DPX, ppb: V.ppb, vx: V.x, ticks, texts };
})"""


with sync_playwright() as p:
    b, pg, R, logs = boot(p)
    try:
        print('version', R("VERSION"))

        # Save baseline UI / song state to restore cleanly at end
        R(r"""(() => {
          window.__dsa1Save = {
            ph: UI.ph ? Object.assign({}, UI.ph) : undefined,
            gridB: UI.gridB,
            subTicks: UI.subTicks,
            bars4: UI.bars4,
            arSnap: UI.arSnap,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
            bpm: S.bpm,
            tempo: S.tempo ? JSON.parse(JSON.stringify(S.tempo)) : null,
            tempoRamp0: S.tempoRamp0,
            sigs: S.sigs ? JSON.parse(JSON.stringify(S.sigs)) : null,
            loop: S.loop,
            loopRange: S.loopRange ? Object.assign({}, S.loopRange) : null,
            vx: V.x,
            vy: V.y,
            ppb: V.ppb,
            th: V.th,
            pos: pos,
          };
          UI.gridB = 30;
          UI.subTicks = true;
          UI.bars4 = true;
          delete UI.arSnap;
          S.bpm = 120;
          S.tempo = null;
          S.tempoRamp0 = false;
          S.tempoV = (S.tempoV || 0) + 1;
          S.sigs = null;
          S.sigV = (S.sigV || 0) + 1;
          S.loopRange = null;
          S.loop = false;
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence & LOOK.gl tokens
        # =====================================================================
        meta = J(R, r"""({
          fns: [
            typeof dsA1Fade,
            typeof dsA1Snap,
            typeof dsA1Bands,
            typeof dsA1Lines,
            typeof dsA1Ruler,
            typeof stSnapA,
            typeof snapA,
            typeof phDraw,
            typeof lkGrid,
            typeof lkPR,
          ],
          gl: lkT().gl,
        })""")
        gl = meta['gl'] or {}
        ok(all(x == 'function' for x in meta['fns'])
           and gl.get('phrase', 0) > gl.get('beat', 0) > gl.get('six', 0) > 0
           and gl.get('band', 0) > 0,
           'DS-A1 helpers and LOOK.gl hierarchy (phrase > beat > six > 0, band > 0) exist',
           meta)

        # =====================================================================
        # 2. dsA1Fade(sp) smoothstep over one octave (8..16 px)
        # =====================================================================
        fade = J(R, r"""(() => {
          const pts = [];
          for (let s = 8; s <= 16; s += 0.5) pts.push([s, dsA1Fade(s)]);
          let mono = true, maxStep = 0;
          for (let i = 1; i < pts.length; i++) {
            const d = pts[i][1] - pts[i - 1][1];
            if (d <= 0) mono = false;
            if (d > maxStep) maxStep = d;
          }
          return {
            z0: dsA1Fade(0),
            zNeg: dsA1Fade(-10),
            z8: dsA1Fade(8),
            mid: dsA1Fade(8 * Math.SQRT2),
            z16: dsA1Fade(16),
            z64: dsA1Fade(64),
            mono,
            maxStep: +maxStep.toFixed(4),
          };
        })()""")
        ok(fade['z0'] == 0 and fade['zNeg'] == 0 and fade['z8'] == 0
           and abs(fade['mid'] - 0.5) < 1e-6
           and fade['z16'] == 1 and fade['z64'] == 1
           and fade['mono'] and fade['maxStep'] < 0.15,
           'dsA1Fade fades smoothly from 0 at 8 px to 1 at 16 px (0.5 at 8*sqrt(2), monotonic, no pop)',
           fade)

        # =====================================================================
        # 3. dsA1Bands: 1-bar, cross-fade, 4-bar, 16-bar & 3/4 time signature
        # =====================================================================
        b_1 = J(R, f"{SPY_GRID_JS}(20, 0)")
        b_xf = J(R, f"{SPY_GRID_JS}(9, 0)")
        b_4 = J(R, f"{SPY_GRID_JS}(6, 0)")
        b_16 = J(R, f"{SPY_GRID_JS}(1.5, 0)")

        w1 = sorted(set(round(x['w']) for x in b_1['bands']))
        wxf = sorted(set(round(x['w']) for x in b_xf['bands']))
        w4 = sorted(set(round(x['w']) for x in b_4['bands']))
        w16 = sorted(set(round(x['w']) for x in b_16['bands']))

        # Check odd-bar placement at ppb=20 (bar 1 starts at beat 4 -> X0 + 80; bar 3 at beat 12 -> X0 + 240)
        b1_xs = [round(x['x'] - b_1['X0']) for x in b_1['bands'][:3]]
        b4_xs = [round(x['x'] - b_4['X0']) for x in b_4['bands'][:2]]
        b16_xs = [round(x['x'] - b_16['X0']) for x in b_16['bands'][:2]]

        ok(len(b_1['bands']) >= 3 and w1 == [80] and b1_xs == [80, 240, 400],
           'dsA1Bands draws 1-bar alternating bands on odd bars when zoomed in (ppb=20, width 80 px)',
           {'widths': w1, 'firstXs': b1_xs, 'count': len(b_1['bands'])})

        ok(len(wxf) == 2 and abs(wxf[0] - 36) <= 1 and abs(wxf[1] - 144) <= 1,
           'dsA1Bands cross-fades 1-bar (36 px) and 4-bar (144 px) bands simultaneously at ppb=9 (no pop)',
           {'widths': wxf, 'sample': b_xf['bands'][:4]})

        ok(len(b_4['bands']) >= 2 and w4 == [96] and b4_xs == [96, 288]
           and len(b_16['bands']) >= 2 and w16 == [96] and b16_xs == [96, 288],
           'dsA1Bands transitions to 4-bar bands at ppb=6 and 16-bar bands at ppb=1.5',
           {'w4': w4, 'b4_xs': b4_xs, 'w16': w16, 'b16_xs': b16_xs})

        # Non-4/4 time signature (3/4): 1-bar bands are 3 beats (60 px) wide on bars 1, 3, 5...
        R("S.sigs = [{ b: 0, n: 3, d: 4 }]; S.sigV = (S.sigV || 0) + 1; 0")
        b_34 = J(R, f"{SPY_GRID_JS}(20, 0)")
        R("S.sigs = null; S.sigV = (S.sigV || 0) + 1; 0")
        w34 = sorted(set(round(x['w']) for x in b_34['bands']))
        b34_xs = [round(x['x'] - b_34['X0']) for x in b_34['bands'][:3]]
        ok(w34 == [60] and b34_xs == [60, 180, 300],
           'dsA1Bands respects 3/4 time signature (3-beat / 60 px alternating bands)',
           {'widths': w34, 'firstXs': b34_xs})

        # =====================================================================
        # 4. dsA1Lines: device-pixel hairlines, zoom progression, settings & wheel zoom
        # =====================================================================
        l_6 = b_4  # already captured at ppb=6
        l_12 = J(R, f"{SPY_GRID_JS}(12, 0)")
        l_24 = J(R, f"{SPY_GRID_JS}(24, 0)")
        l_56 = J(R, f"{SPY_GRID_JS}(56, 0)")

        def line_kinds(res):
            """Classify lines at beat >= 0 by musical grid level."""
            pos_lines = [x for x in res['lines'] if x['beat'] >= -1e-4]
            phrase = [x for x in pos_lines if abs(x['beat'] / 16 - round(x['beat'] / 16)) < 1e-3]
            bar = [x for x in pos_lines if abs(x['beat'] / 4 - round(x['beat'] / 4)) < 1e-3 and x not in phrase]
            beat = [x for x in pos_lines if abs(x['beat'] - round(x['beat'])) < 1e-3 and abs(x['beat'] / 4 - round(x['beat'] / 4)) >= 1e-3]
            eighth = [x for x in pos_lines if abs(x['beat'] * 2 - round(x['beat'] * 2)) < 1e-3 and abs(x['beat'] - round(x['beat'])) >= 1e-3]
            six = [x for x in pos_lines if abs(x['beat'] * 4 - round(x['beat'] * 4)) < 1e-3 and abs(x['beat'] * 2 - round(x['beat'] * 2)) >= 1e-3]
            all_hp = all(abs(x['w'] - res['hp']) < 1e-3 for x in pos_lines)
            all_snapped = all(abs(x['x'] * res['DPX'] - round(x['x'] * res['DPX'])) < 1e-2 for x in pos_lines)
            return {
                'n': len(pos_lines),
                'all_hp': all_hp,
                'all_snapped': all_snapped,
                'phrase_n': len(phrase),
                'phrase_a': phrase[0]['a'] if phrase else 0,
                'bar_n': len(bar),
                'bar_a': bar[0]['a'] if bar else 0,
                'beat_n': len(beat),
                'beat_a': beat[0]['a'] if beat else 0,
                'eighth_n': len(eighth),
                'eighth_a': eighth[0]['a'] if eighth else 0,
                'six_n': len(six),
                'six_a': six[0]['a'] if six else 0,
            }

        k6 = line_kinds(l_6)
        k12 = line_kinds(l_12)
        k24 = line_kinds(l_24)
        k56 = line_kinds(l_56)

        ok(all(k['all_hp'] and k['all_snapped'] and k['n'] > 0 for k in (k6, k12, k24, k56)),
           'dsA1Lines draws every line at exact 1-device-px width snapped to device pixels across all zooms',
           {'k6': (k6['n'], k6['all_hp'], k6['all_snapped']), 'k56': (k56['n'], k56['all_hp'], k56['all_snapped'])})

        ok(k6['phrase_n'] > 0 and k6['bar_n'] > 0 and k6['beat_n'] == 0 and k6['eighth_n'] == 0 and k6['six_n'] == 0
           and k6['phrase_a'] > k6['bar_a'] > 0,
           'at ppb=6, dsA1Lines draws only bars with stronger 4-bar phrase lines (no beat/sub-beat lines)',
           k6)

        ok(k12['beat_n'] > 0 and k12['eighth_n'] == 0 and k12['six_n'] == 0
           and 0 < k12['beat_a'] < k24['beat_a']
           and k24['eighth_n'] > 0 and k24['six_n'] == 0
           and k56['six_n'] > 0 and k56['phrase_a'] > k56['beat_a'] > k56['eighth_a'] > k56['six_a'] > 0,
           'dsA1Lines fades in beats (ppb=12), eighths (ppb=24), and sixteenths (ppb=56) in strict visual hierarchy',
           {'k12': (k12['beat_n'], k12['beat_a'], k12['eighth_n']),
            'k24': (k24['beat_a'], k24['eighth_n'], k24['eighth_a'], k24['six_n']),
            'k56': (k56['phrase_a'], k56['beat_a'], k56['eighth_a'], k56['six_a'], k56['six_n'])})

        # Grid settings: subTicks=false, bars4=false, gridB=0 / 60
        R("UI.subTicks = false; 0")
        k56_nosub = line_kinds(J(R, f"{SPY_GRID_JS}(56, 0)"))
        R("UI.subTicks = true; UI.bars4 = false; 0")
        k20_nob4 = line_kinds(J(R, f"{SPY_GRID_JS}(20, 0)"))
        R("UI.bars4 = true; UI.gridB = 0; 0")
        g0 = J(R, f"{SPY_GRID_JS}(20, 0)")
        R("UI.gridB = 60; 0")
        k20_g60 = line_kinds(J(R, f"{SPY_GRID_JS}(20, 0)"))
        R("UI.gridB = 30; 0")
        k20_g30 = line_kinds(J(R, f"{SPY_GRID_JS}(20, 0)"))

        ok(k56_nosub['six_n'] == 0 and k56_nosub['eighth_n'] > 0
           and abs(k20_nob4['phrase_a'] - k20_nob4['bar_a']) < 1e-4
           and len(g0['bands']) == 0 and len(g0['lines']) == 0
           and k20_g60['phrase_a'] > k20_g30['phrase_a'] * 1.7,
           'UI.subTicks=false drops sixteenths, UI.bars4=false flattens 4-bar accent, UI.gridB=0 clears grid and 60 boosts alpha',
           {'nosub_six': k56_nosub['six_n'], 'nob4': (k20_nob4['phrase_a'], k20_nob4['bar_a']),
            'g0': (len(g0['bands']), len(g0['lines'])), 'g30_vs_60': (k20_g30['phrase_a'], k20_g60['phrase_a'])})

        # Real mouse wheel zoom over #arr smoothly updates V.ppb
        R("V.ppb = 20; V.x = 0; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        wpt = J(R, "(() => { const r = arr.getBoundingClientRect(); return { x: Math.round(r.left + (X0 + 260) * ZOOM), y: Math.round(r.top + (AY + 80) * ZOOM) }; })()")
        pg.mouse.move(wpt['x'], wpt['y'])
        pg.keyboard.down('Control')
        pg.mouse.wheel(0, -180)
        pg.wait_for_timeout(220)
        pg.evaluate(WAIT_FRAME)
        ppb_zoomed_in = J(R, "V.ppb")
        pg.mouse.wheel(0, 360)
        pg.wait_for_timeout(220)
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.up('Control')
        ppb_zoomed_out = J(R, "V.ppb")
        R("V.th = window.__dsa1Save.th; clampV(); dirty = true; 0")
        ok(ppb_zoomed_in > 20.5 and ppb_zoomed_out < ppb_zoomed_in - 1.0,
           'Ctrl+wheel zooming on #arr zooms V.ppb in and back out smoothly',
           {'start': 20, 'in': round(ppb_zoomed_in, 2), 'out': round(ppb_zoomed_out, 2)})

        # =====================================================================
        # 5. dsA1Ruler (R3): dual ruler — bars/beats top edge, 1-2-5 min:sec bottom edge
        # =====================================================================
        r_mid = J(R, f"{SPY_RULER_JS}(20, 0)")
        r_in = J(R, f"{SPY_RULER_JS}(64, 0)")
        r_out = J(R, f"{SPY_RULER_JS}(2, 0)")

        def split_ruler(r):
            ty, by = r['TY'], r['TY'] + r['RUL']
            top_ticks = [t for t in r['ticks'] if abs(t['y'] - ty) < 0.6]
            bot_ticks = [t for t in r['ticks'] if abs((t['y'] + t['h']) - by) < 0.6]
            top_txt = [t for t in r['texts'] if abs(t['y'] - (ty + 10)) < 1.5]
            bot_txt = [t for t in r['texts'] if abs(t['y'] - (by - 3)) < 1.5]
            return top_ticks, bot_ticks, top_txt, bot_txt

        m_tt, m_bt, m_tx, m_bx = split_ruler(r_mid)
        m_th = sorted(set(t['h'] for t in m_tt))
        m_bh = sorted(set(t['h'] for t in m_bt))
        m_top_labels = [t['t'] for t in m_tx]
        m_bot_labels = [t['t'] for t in m_bx]
        ok(9 in m_th and 6 in m_th and 5 in m_bh and 3 in m_bh
           and ['1', '2', '3', '4'] == m_top_labels[:4]
           and not any('.' in s for s in m_top_labels)
           and ['0:00', '0:02', '0:04', '0:06'] == m_bot_labels[:4]
           and all('monospace' in t['font'] for t in m_bx[:4]),
           'dsA1Ruler at ppb=20 draws top bar (9 px) + beat (6 px) ticks & bar numbers, and bottom 1-2-5 min:sec (0:00, 0:02, 0:04...)',
           {'topH': m_th, 'botH': m_bh, 'topL': m_top_labels[:6], 'botL': m_bot_labels[:6]})

        i_tt, i_bt, i_tx, i_bx = split_ruler(r_in)
        i_th = sorted(set(t['h'] for t in i_tt))
        i_top_labels = [t['t'] for t in i_tx]
        i_bot_labels = [t['t'] for t in i_bx]
        ok(all(h in i_th for h in (3.5, 4.5, 6, 9))
           and all(lbl in i_top_labels for lbl in ('1', '1.2', '1.3', '1.4', '2', '2.2', '2.3'))
           and ['0:00.0', '0:00.5', '0:01.0'] == i_bot_labels[:3],
           'dsA1Ruler zoomed in (ppb=64) shows 9/6/4.5/3.5 px ticks, beat labels ("1.2".."2.3"), and 0.5 s tenths on bottom edge',
           {'topH': i_th, 'topL': i_top_labels[:12], 'botL': i_bot_labels[:6]})

        o_tt, o_bt, o_tx, o_bx = split_ruler(r_out)
        o_th = sorted(set(t['h'] for t in o_tt))
        o_top_labels = [t['t'] for t in o_tx]
        o_bot_labels = [t['t'] for t in o_bx]
        ok(9 in o_th and 6 not in o_th and 3.5 not in o_th
           and '1' in o_top_labels and '2' not in o_top_labels
           and ['0:00', '0:15', '0:30', '0:45', '1:00'] == o_bot_labels[:5],
           'dsA1Ruler zoomed out (ppb=2) thins bar numbers, drops beat ticks, and steps bottom edge by 15 s (0:00..1:00)',
           {'topH': o_th, 'topL': o_top_labels[:8], 'botL': o_bot_labels[:6]})

        # Tempo map, 3/4 signature, and UI.subTicks=false on ruler
        R("S.tempo = [{ b: 8, bpm: 60, ramp: false }]; S.tempoV = (S.tempoV || 0) + 1; 0")
        r_tmp = J(R, f"{SPY_RULER_JS}(32, 0)")
        R("S.tempo = null; S.tempoV = (S.tempoV || 0) + 1; S.sigs = [{ b: 0, n: 3, d: 4 }]; S.sigV = (S.sigV || 0) + 1; 0")
        r_34 = J(R, f"{SPY_RULER_JS}(64, 0)")
        R("S.sigs = null; S.sigV = (S.sigV || 0) + 1; UI.subTicks = false; 0")
        r_nosub = J(R, f"{SPY_RULER_JS}(64, 0)")
        R("UI.subTicks = true; 0")

        _, _, _, tmp_bx = split_ruler(r_tmp)
        tmp_map = {t['t']: t['x'] for t in tmp_bx}
        # At ppb=32: 120 BPM on beats 0..8 = 4 s (128 px per 2 s), then 60 BPM from beat 8 = 1 s/beat (64 px per 2 s)
        dx_fast = tmp_map.get('0:04', 0) - tmp_map.get('0:02', 0) if '0:02' in tmp_map and '0:04' in tmp_map else 0
        dx_slow = tmp_map.get('0:06', 0) - tmp_map.get('0:04', 0) if '0:04' in tmp_map and '0:06' in tmp_map else 0
        _, _, r34_tx, _ = split_ruler(r_34)
        r34_lbls = [t['t'] for t in r34_tx]
        ns_tt, _, _, _ = split_ruler(r_nosub)
        ns_th = sorted(set(t['h'] for t in ns_tt))

        ok(abs(dx_fast - 128) <= 2 and abs(dx_slow - 64) <= 2
           and '1.2' in r34_lbls and '1.3' in r34_lbls and '1.4' not in r34_lbls and '2.2' in r34_lbls
           and 3.5 not in ns_th and 4.5 in ns_th and 6 in ns_th,
           'dsA1Ruler follows tempo map (secOf/beatOf), 3/4 beat labels (no 1.4), and UI.subTicks=false (drops 3.5 px ticks)',
           {'dx_fast': dx_fast, 'dx_slow': dx_slow, 'r34': r34_lbls[:8], 'nosubH': ns_th})

        # =====================================================================
        # 6. Auto snap (dsA1Snap / stSnapA / snapA) & real clip drag
        # =====================================================================
        snap_res = J(R, r"""(() => {
          const svSnap = UI.arSnap, svSub = UI.subTicks, svP = V.ppb;
          delete UI.arSnap;
          UI.subTicks = true;
          V.ppb = 8; const s8 = dsA1Snap(), a8 = stSnapA(2.3);
          V.ppb = 14; const s14 = dsA1Snap(), a14 = stSnapA(2.3);
          V.ppb = 26; const s26 = dsA1Snap(), a26 = stSnapA(2.3);
          V.ppb = 52; const s52 = dsA1Snap(), a52 = stSnapA(2.37);
          UI.subTicks = false;
          const s52NoSub = dsA1Snap();
          UI.subTicks = true;
          UI.arSnap = 'beat';
          const fixedBeat = stSnapA(2.37);
          const altFree = snapA(2.37, true);
          UI.arSnap = svSnap; UI.subTicks = svSub; V.ppb = svP;
          return { s8, a8, s14, a14, s26, a26, s52, a52, s52NoSub, fixedBeat, altFree };
        })()""")
        ok(snap_res['s8'] == 4 and snap_res['a8'] == 4
           and snap_res['s14'] == 1 and snap_res['a14'] == 2
           and snap_res['s26'] == 0.5 and snap_res['a26'] == 2.5
           and snap_res['s52'] == 0.25 and snap_res['a52'] == 2.25
           and snap_res['s52NoSub'] == 0.5
           and snap_res['fixedBeat'] == 2 and abs(snap_res['altFree'] - 2.37) < 1e-9,
           'dsA1Snap/stSnapA/snapA follow visible grid (4 -> 1 -> 0.5 -> 0.25), respect subTicks, explicit snap, and Alt free drag',
           snap_res)

        # Real mouse drag of a MIDI clip with Auto snap at ppb=52 (0.25 beat) and ppb=14 (1 beat)
        drag_info = J(R, r"""(() => {
          delete UI.arSnap;
          UI.subTicks = true;
          let ti = -1, clip = null;
          for (let i = 0; i < S.tracks.length; i++) {
            const t = S.tracks[i];
            if (t.frz || HIDT.has(t) || t.kind !== 'inst') continue;
            const c = t.clips.find(q => q.notes && q.len >= 2);
            if (c) { ti = i; clip = c; break; }
          }
          if (!clip) return null;
          V.ppb = 52;
          V.x = Math.max(0, clip.start - 2);
          layoutRows();
          V.y = Math.max(0, (TRY[ti] || 0) - 40);
          clampV();
          selClear();
          UVT.force = 1;
          drawArr();
          const G = clipGeom(ti, clip);
          const mx = G.x + Math.min(G.w * 0.5, 80);
          const my = G.by + G.bh * 0.5;
          const hit = arrHit(mx, my);
          const r = arr.getBoundingClientRect();
          return {
            ti,
            cid: clip.id,
            s0: clip.start,
            zone: hit.zone,
            hitCid: hit.c ? hit.c.id : null,
            sx: r.left + mx * ZOOM,
            sy: r.top + my * ZOOM,
            dx52: Math.round(1.27 * 52 * ZOOM),
          };
        })()""")
        ok(drag_info is not None and drag_info['zone'] == 'move' and drag_info['hitCid'] == drag_info['cid'],
           'found an unobstructed MIDI clip in #arr with hit zone "move" for Auto-snap drag test',
           drag_info)

        if drag_info and drag_info['zone'] == 'move':
            pg.mouse.move(drag_info['sx'], drag_info['sy'])
            pg.mouse.down()
            pg.mouse.move(drag_info['sx'] + drag_info['dx52'], drag_info['sy'], steps=8)
            pg.mouse.up()
            pg.evaluate(WAIT_FRAME)
            s_after_52 = J(R, f"(() => {{ const c = S.tracks[{drag_info['ti']}].clips.find(q => q.id === {json.dumps(drag_info['cid'])}); return c ? c.start : -1; }})()")
            R("undo(); dirty = true; 0")
            pg.evaluate(WAIT_FRAME)

            # Now zoom out to ppb=14 (dsA1Snap() === 1 beat) and drag by ~2.35 beats
            drag14 = J(R, r"""((ti, cid) => {
              const c = S.tracks[ti].clips.find(q => q.id === cid);
              V.ppb = 14;
              V.x = Math.max(0, c.start - 4);
              clampV();
              selClear();
              UVT.force = 1;
              drawArr();
              const G = clipGeom(ti, c);
              const mx = G.x + Math.min(G.w * 0.5, 40);
              const my = G.by + G.bh * 0.5;
              const hit = arrHit(mx, my);
              const r = arr.getBoundingClientRect();
              return { s0: c.start, zone: hit.zone, sx: r.left + mx * ZOOM, sy: r.top + my * ZOOM, dx14: Math.round(2.35 * 14 * ZOOM) };
            })(%d, %s)""" % (drag_info['ti'], json.dumps(drag_info['cid'])))
            pg.mouse.move(drag14['sx'], drag14['sy'])
            pg.mouse.down()
            pg.mouse.move(drag14['sx'] + drag14['dx14'], drag14['sy'], steps=8)
            pg.mouse.up()
            pg.evaluate(WAIT_FRAME)
            s_after_14 = J(R, f"(() => {{ const c = S.tracks[{drag_info['ti']}].clips.find(q => q.id === {json.dumps(drag_info['cid'])}); return c ? c.start : -1; }})()")
            R("undo(); dirty = true; 0")
            pg.evaluate(WAIT_FRAME)

            delta52 = round(s_after_52 - drag_info['s0'], 4)
            delta14 = round(s_after_14 - drag14['s0'], 4)
            ok(abs(delta52 - 1.25) < 1e-4 and abs(s_after_52 * 4 - round(s_after_52 * 4)) < 1e-6
               and abs(delta14 - 2.0) < 1e-4 and abs(s_after_14 - round(s_after_14)) < 1e-6,
               'dragging a clip with Auto snap lands on 0.25-beat step at ppb=52 (+1.25) and 1-beat step at ppb=14 (+2)',
               {'s0': drag_info['s0'], 'after52': s_after_52, 'delta52': delta52, 'after14': s_after_14, 'delta14': delta14})

        # =====================================================================
        # 7. Engraved track separators (T2)
        # =====================================================================
        sep_res = J(R, r"""(() => {
          V.y = 0; V.x = 0; V.ppb = 20; clampV();
          const g = arr.getContext('2d');
          const _fr = g.fillRect;
          const hits = [];
          g.fillRect = function(x, y, rw, rh) {
            if (x === 0 && rw >= arr.width / DPX - 1 && rh <= 2 && y >= AY - 1) {
              hits.push({ y: +y.toFixed(3), h: +rh.toFixed(4), fs: String(g.fillStyle) });
            }
            return _fr.apply(this, arguments);
          };
          try { UVT.force = 1; drawArr(); }
          finally { g.fillRect = _fr; }
          const hp = lkGrid(DPX).hp;
          const norm = s => { const c = document.createElement('canvas').getContext('2d'); c.fillStyle = s; return c.fillStyle; };
          const expSep = norm(TH.sep);
          const expHi = norm(TH.gr ? 'rgba(255,255,255,.3)' : 'rgba(255,255,255,.05)');
          let pairs = 0;
          for (let i = 0; i < hits.length - 1; i++) {
            const a = hits[i], b = hits[i + 1];
            if (Math.abs(a.h - hp) < 1e-3 && Math.abs(b.h - hp) < 1e-3
                && Math.abs((b.y - a.y) - hp) < 1e-2
                && a.fs === expSep && b.fs === expHi) pairs++;
          }
          return { hp, pairs, expSep, expHi, total: hits.length };
        })()""")
        ok(sep_res['pairs'] >= 3,
           'track rows draw engraved T2 separators (1-device-px TH.sep dark line + 1-device-px faint light line beneath)',
           sep_res)

        # =====================================================================
        # 8. Playhead (P1): 2 device px at 1x, 3 device px at >=1.5x, UI.ph.w override, cap on 'line', live #arrPhC
        # =====================================================================
        ph_res = J(R, r"""(() => {
          const svPh = UI.ph ? Object.assign({}, UI.ph) : undefined;
          const svZ = ZOOM;
          const rec = (s, wd, z, phObj) => {
            ZOOM = z;
            UI.ph = phObj;
            const rects = [], polys = [];
            let cur = [];
            const mock = {
              fillStyle: '', globalAlpha: 1,
              fillRect(x, y, w, h) { rects.push({ x: +x.toFixed(4), y, w: +w.toFixed(4), h }); },
              beginPath() { cur = []; },
              moveTo(x, y) { cur.push(['M', x, y]); },
              lineTo(x, y) { cur.push(['L', x, y]); },
              fill() { if (cur.length) polys.push(cur.slice()); },
              createLinearGradient() { return { addColorStop() {} }; },
            };
            phDraw(mock, 100.3, 20, 300, '#3ecf8e', s, wd);
            return { rects, polys };
          };
          const hair1x = rec('hair', 1, 1.0, { s: 'hair' });
          const hair175 = rec('hair', 1, 1.75, { s: 'hair' });
          const hairW1 = rec('hair', 1, 1.0, { s: 'hair', w: 1 });
          const hairW3 = rec('hair', 3, 1.0, { s: 'hair', w: 3 });
          const lineCap = rec('line', 1, 1.0, { s: 'line' });
          ZOOM = svZ;
          if (svPh === undefined) delete UI.ph; else UI.ph = svPh;

          // Live #arrPhC pixel check when playhead is in view
          pos = 8; V.x = 0; V.ppb = 20; clampV();
          UVT.force = 1; drawArr();
          const phc = document.getElementById('arrPhC');
          let lit = 0;
          if (phc && phc.width > 0 && phc.height > 20) {
            const d = phc.getContext('2d').getImageData(0, 10, phc.width, 1).data;
            for (let i = 3; i < d.length; i += 4) if (d[i] > 180) lit++;
          }
          return { hair1x, hair175, hairW1, hairW3, lineCap, lit };
        })()""")
        ok(len(ph_res['hair1x']['rects']) == 1 and abs(ph_res['hair1x']['rects'][0]['w'] - 2.0) < 1e-3
           and len(ph_res['hair175']['rects']) == 1 and abs(ph_res['hair175']['rects'][0]['w'] * 1.75 - 3.0) < 1e-2
           and abs(ph_res['hairW1']['rects'][0]['w'] - 1.0) < 1e-3
           and abs(ph_res['hairW3']['rects'][0]['w'] - 3.0) < 1e-3
           and len(ph_res['lineCap']['rects']) == 1 and len(ph_res['lineCap']['polys']) == 1
           and ph_res['lit'] >= 2,
           'phDraw (P1) draws crisp 2 device px at 1x / 3 device px at 1.75x until UI.ph.w is set, cap on "line", and live #arrPhC paints pixels',
           {'w1x': ph_res['hair1x']['rects'][0]['w'], 'w175_dev': round(ph_res['hair175']['rects'][0]['w'] * 1.75, 2),
            'wSet1': ph_res['hairW1']['rects'][0]['w'], 'wSet3': ph_res['hairW3']['rects'][0]['w'],
            'capPolys': len(ph_res['lineCap']['polys']), 'livePx': ph_res['lit']})

        # =====================================================================
        # 9. Piano Roll shared grid (drawPR calls dsA1Lines)
        # =====================================================================
        opened = J(R, r"""(() => {
          for (const t of S.tracks) {
            if (t.kind === 'inst' && t.clips.length) {
              const c = t.clips.find(q => q.notes);
              if (c) { openPR(t, c); return { ok: true, tid: t.id, cid: c.id }; }
            }
          }
          return { ok: false };
        })()""")
        pg.wait_for_timeout(320)
        pg.evaluate(WAIT_FRAME)

        pr_res = J(R, r"""(() => {
          const isOpen = !!PR.open && document.getElementById('pr').classList.contains('open');
          if (!isOpen) return { isOpen: false };
          const probe = ppb => {
            PR.ppb = ppb; PR.x = 0; clampPR();
            let calls = 0;
            const xs = [];
            const _l = dsA1Lines;
            dsA1Lines = function(g, o) {
              calls++;
              const _fr = g.fillRect;
              g.fillRect = function(x, y, rw, rh) {
                xs.push({ b: +((x - KEYW) / o.ppb + PR.x).toFixed(4), w: +rw.toFixed(4) });
                return _fr.apply(this, arguments);
              };
              try { return _l.apply(this, arguments); }
              finally { g.fillRect = _fr; }
            };
            try { drawPR(); }
            finally { dsA1Lines = _l; }
            return { calls, hp: lkPR().hp, n: xs.length,
                     hasBeat: xs.some(q => Math.abs(q.b - Math.round(q.b)) < 1e-3 && Math.abs(q.b / 4 - Math.round(q.b / 4)) >= 1e-3),
                     hasSix: xs.some(q => Math.abs(q.b * 4 - Math.round(q.b * 4)) < 1e-3 && Math.abs(q.b * 2 - Math.round(q.b * 2)) >= 1e-3),
                     allHp: xs.length > 0 && xs.every(q => Math.abs(q.w - lkPR().hp) < 1e-3) };
          };
          const p12 = probe(12);
          const p56 = probe(56);
          closePR();
          return { isOpen, p12, p56 };
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(opened['ok'] and pr_res.get('isOpen')
           and pr_res['p12']['calls'] == 1 and pr_res['p12']['allHp'] and pr_res['p12']['hasBeat'] and not pr_res['p12']['hasSix']
           and pr_res['p56']['calls'] == 1 and pr_res['p56']['allHp'] and pr_res['p56']['hasBeat'] and pr_res['p56']['hasSix'],
           'Piano Roll drawPR uses shared dsA1Lines with LKP.hp and zoom-fading beats/sixteenths',
           pr_res)

        # =====================================================================
        # 10. Settings UI (#setSub, #setBars), 90% zoom, Light performance mode & Light theme
        # =====================================================================
        R("openSettings('appearance'); 0")
        pg.evaluate(WAIT_FRAME)
        sub_el = pg.locator('#setSub')
        bars_el = pg.locator('#setBars')
        sub_el.scroll_into_view_if_needed()
        pg.evaluate(WAIT_FRAME)
        sub_el.click()
        bars_el.click()
        pg.evaluate(WAIT_FRAME)
        ui_toggled = J(R, "({ sub: UI.subTicks, bars: UI.bars4, snap52: (V.ppb = 52, dsA1Snap()) })")
        sub_el.click()
        bars_el.click()
        pg.evaluate(WAIT_FRAME)
        ui_restored = J(R, "({ sub: UI.subTicks, bars: UI.bars4, snap52: (V.ppb = 52, dsA1Snap()) })")
        R("closeSet(); 0")
        pg.evaluate(WAIT_FRAME)
        ok(ui_toggled['sub'] is False and ui_toggled['bars'] is False and ui_toggled['snap52'] == 0.5
           and ui_restored['sub'] is True and ui_restored['bars'] is True and ui_restored['snap52'] == 0.25,
           'Settings > Appearance > #setSub & #setBars update UI.subTicks / UI.bars4 and Auto snap live',
           {'off': ui_toggled, 'on': ui_restored})

        # 90% interface scale (ZOOM = 0.9)
        R("UI.scale = 90; applyScale(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        z_res = J(R, f"{SPY_GRID_JS}(20, 0)")
        R("UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        ok(abs(z_res['DPX'] - 0.9) < 1e-2 and len(z_res['lines']) > 0
           and all(abs(x['w'] - z_res['hp']) < 1e-3 for x in z_res['lines']),
           'at 90% interface scale (ZOOM=0.9), dsA1Lines uses updated 1/DPX hairline width cleanly',
           {'DPX': z_res['DPX'], 'hp': round(z_res['hp'], 4), 'lines': len(z_res['lines'])})

        # Light performance mode
        R("pmSetStop(1); 0")
        pg.evaluate(WAIT_FRAME)
        lite_grid = J(R, f"{SPY_GRID_JS}(20, 0)")
        lite_rul = J(R, f"{SPY_RULER_JS}(20, 0)")
        is_lite = J(R, "document.body.classList.contains('lite')")
        R("pmSetOn(false); 0")
        pg.evaluate(WAIT_FRAME)
        ok(is_lite and len(lite_grid['bands']) > 0 and len(lite_grid['lines']) > 0 and len(lite_rul['texts']) > 0,
           'Light performance mode (pmSetStop(1)) keeps DS-A1 bands, lines, and dual ruler rendering cleanly',
           {'lite': is_lite, 'bands': len(lite_grid['bands']), 'lines': len(lite_grid['lines']), 'rulTxt': len(lite_rul['texts'])})

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsa1PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            lt_grid = J(R, f"{SPY_GRID_JS}(20, 0)")
            lt_rul = J(R, f"{SPY_RULER_JS}(20, 0)")
            lt_meta = J(R, "({ isLight: document.documentElement.classList.contains('tm-light'), gr: TH.gr || '' })")
            R("if (window.__dsa1PrevTm && window.__dsa1PrevTm.id) lfTmPick(window.__dsa1PrevTm.id, window.__dsa1PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(200)
            ok(lt_meta['isLight'] and bool(lt_meta['gr'])
               and len(lt_grid['bands']) > 0 and len(lt_grid['lines']) > 0 and len(lt_rul['texts']) > 0
               and lt_meta['gr'] in lt_grid['lines'][0]['fs'],
               'Light theme (tm-light) draws DS-A1 bands, lines (in theme ink TH.gr), and dual ruler cleanly',
               {'meta': lt_meta, 'bands': len(lt_grid['bands']), 'lines': len(lt_grid['lines']), 'sampleFs': lt_grid['lines'][0]['fs'] if lt_grid['lines'] else ''})

        # Restore baseline state & check zero console/page errors
        R(r"""(() => {
          if (typeof PR === 'object' && PR.open) closePR();
          if (document.getElementById('set') && !document.getElementById('set').hidden) closeSet();
          const sv = window.__dsa1Save;
          if (sv) {
            if (sv.ph === undefined) delete UI.ph; else UI.ph = sv.ph;
            if (sv.gridB === undefined) delete UI.gridB; else UI.gridB = sv.gridB;
            if (sv.subTicks === undefined) delete UI.subTicks; else UI.subTicks = sv.subTicks;
            if (sv.bars4 === undefined) delete UI.bars4; else UI.bars4 = sv.bars4;
            if (sv.arSnap === undefined) delete UI.arSnap; else UI.arSnap = sv.arSnap;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            S.bpm = sv.bpm;
            S.tempo = sv.tempo;
            S.tempoRamp0 = sv.tempoRamp0;
            S.tempoV = (S.tempoV || 0) + 1;
            S.sigs = sv.sigs;
            S.sigV = (S.sigV || 0) + 1;
            S.loop = sv.loop;
            S.loopRange = sv.loopRange;
            V.x = sv.vx;
            V.y = sv.vy;
            V.ppb = sv.ppb;
            V.th = sv.th;
            pos = sv.pos;
            applyScale();
            saveUI();
            dirty = true;
            delete window.__dsa1Save;
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors/warnings and zero page errors', logs[:5])
    finally:
        b.close()

print(f"{N[0]} checks, {len(FAIL)} failed", flush=True)
sys.exit(1 if FAIL else 0)
