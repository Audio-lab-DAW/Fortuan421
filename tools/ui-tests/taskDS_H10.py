#!/usr/bin/env python3
# for: task GEM-27
# target: task DS H10 (lane A, heavy list H10 — MIDI notes zoomed out: crisp 1-device-px ticks when nw < 3 pts, 1-device-px gap when nw >= 3 pts, device-pixel snapped x, dimmer muted notes, v0.396)
"""Task DS H10 (lane A, heavy list H10 — MIDI notes zoomed out):
   - Presence & Fractals MIDI clips:
     * miniNotes, drawClip, drawClipC, drawArr, clipGeom, CLC exist.
     * Fractals demo provides Kick (31 notes, len 0.25) and Bass (92 notes, len 0.145) clips without envelopes.
   - Direct miniNotes geometry contract (fillRect & globalAlpha spy):
     * Notes narrower than 3 CSS points (nw < 3) draw as crisp 1-device-pixel ticks (rw === px) with nx snapped
       to device pixels (px = 1 / ((window.devicePixelRatio || 1) * ZOOM)).
     * Notes >= 3 CSS points draw with width Math.max(px, nw - px), leaving an exact 1-device-pixel gap (px)
       between back-to-back touching notes (rect[i].x + rect[i].w === rect[i+1].x - px).
     * Clip offset (c.off) and clip length (c.len) skip out-of-range notes and clamp straddling notes.
     * Guard rails: empty notes, w < 2, or h < 2 emit zero fillRect calls.
     * Vertical layout: single-pitch clips center vertically (nh = min(5, h)); multi-pitch clips order pitches
       strictly top-to-bottom from highest to lowest pitch.
     * Muted notes (n.m = true) draw with globalAlpha === 0.3, unmuted with 1, and globalAlpha resets to 1.
   - Fractals demo on #arr (dpr = 1):
     * Zoomed out (V.ppb = 8): Kick and Bass emit snapped 1-device-px ticks via drawArr/drawClipC; real pixel
       readback on #arr confirms 31 separate Kick ticks and 92 separate Bass ticks (NOT one solid bar).
     * Very far out (V.ppb = 2.5): Kick (spacing ~2.4 px) still separates into 31 crisp ticks, while Bass
       16th-notes (< 1 device px apart) naturally merge without error.
     * Zoomed in (V.ppb = 32): Kick and Bass notes grow into wider bars (> 1 device px wide) separated by
       clean background gaps.
     * Touching back-to-back notes clip on #arr (V.ppb = 10, nw = 9.0 exact): 4 distinct bars separated by
       exact 1-device-pixel background hairlines.
   - Real Ctrl+wheel zoom on #arr zooms V.ppb out and back in smoothly and updates clip rendering.
   - Muted notes visually dimmer on #arr:
     * Muting odd notes updates clipSig automatically; spy confirms 0.3 vs 1.0 alpha; real pixel readback on
       #arr confirms muted note bars are visibly dimmer than unmuted note bars (not invisible), and unmuting
       restores full contrast.
   - 90% interface scale (ZOOM = 0.9), Light performance mode (body.lite), Light theme (tm-light):
     * Crisp 1-device-pixel ticks remain separate on #arr across all three modes.
   - Retina / HiDPI (device_scale_factor = 2):
     * px = 0.5 CSS points; nw < 3 draws 0.5 CSS pt (= 1 device px) ticks; nw >= 3 leaves 0.5 CSS pt (= 1 device
       px) hairline gaps; real pixel readback on #arr confirms 31 Kick and 92 Bass crisp 1-device-px ticks at
       V.ppb = 8 and wide bars at V.ppb = 32.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskDS_H10.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function miniNotes(' not in SRC or ('task DS H10' not in SRC and 'nw<3?px:Math.max(px,nw-px)' not in SRC):
    print('DS H10 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsh10i')){"
    "sessionStorage.setItem('dsh10i','1');"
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


def open_ctx(b, dpr=1):
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=dpr)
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
    return ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


# Spy on miniNotes directly with a mock canvas 2D context
DIRECT_CONTRACT_JS = r"""(() => {
  const dpr = window.devicePixelRatio || 1;
  const px = 1 / (dpr * ZOOM);
  const runCase = (c, x, y, w, h) => {
    const rects = [];
    const g = {
      fillStyle: '',
      globalAlpha: 1,
      fillRect(rx, ry, rw, rh) {
        rects.push({
          x: rx,
          y: ry,
          w: rw,
          h: rh,
          a: this.globalAlpha,
          col: this.fillStyle,
        });
      },
    };
    miniNotes(g, c, x, y, w, h, '#ffddaa');
    return { rects, endAlpha: g.globalAlpha };
  };

  // 1. Narrow notes (nw < 3 pts): 0.5, 1.0, 2.0, 2.95 pts
  const narrow = runCase(
    {
      off: 0,
      len: 100,
      notes: [
        { p: 60, s: 1.3, l: 0.5, v: 1 },
        { p: 60, s: 10.7, l: 1.0, v: 1 },
        { p: 60, s: 25.4, l: 2.0, v: 1 },
        { p: 60, s: 40.2, l: 2.95, v: 1 },
      ],
    },
    10.3, 20, 100, 30
  );

  // 2. Threshold 2.95 vs 3.0 and wider touching notes (nw = 3.0, 6.0, 12.0)
  const thresh = runCase(
    {
      off: 0,
      len: 100,
      notes: [
        { p: 60, s: 0, l: 2.95, v: 1 },
        { p: 60, s: 10, l: 3.0, v: 1 },
        { p: 60, s: 30, l: 6.0, v: 1 },
        { p: 60, s: 36, l: 6.0, v: 1 },
        { p: 60, s: 42, l: 12.0, v: 1 },
      ],
    },
    10, 20, 100, 30
  );

  // 3. Clip offset (c.off = 4, c.len = 8) & boundary clamping
  const offset = runCase(
    {
      off: 4,
      len: 8,
      notes: [
        { p: 60, s: 0, l: 3, v: 1 },    // fully before off -> skip
        { p: 60, s: 3, l: 2, v: 1 },    // straddles off -> [4, 5], len 1 -> nw = 10
        { p: 60, s: 6, l: 2, v: 1 },    // inside -> [6, 8], len 2 -> nw = 20
        { p: 60, s: 11, l: 4, v: 1 },   // straddles off+len -> [11, 12], len 1 -> nw = 10
        { p: 60, s: 12, l: 2, v: 1 },   // starts at off+len -> skip
      ],
    },
    10, 20, 80, 30
  );

  // 4. Guards: empty notes, w < 2, h < 2
  const gEmpty = runCase({ off: 0, len: 4, notes: [] }, 10, 20, 80, 30);
  const gTinyW = runCase({ off: 0, len: 4, notes: [{ p: 60, s: 0, l: 1, v: 1 }] }, 10, 20, 1.5, 30);
  const gTinyH = runCase({ off: 0, len: 4, notes: [{ p: 60, s: 0, l: 1, v: 1 }] }, 10, 20, 80, 1.5);

  // 5. Multi-pitch vertical order & muted alpha
  const multi = runCase(
    {
      off: 0,
      len: 4,
      notes: [
        { p: 72, s: 0, l: 1, v: 1, m: false },
        { p: 60, s: 1, l: 1, v: 1, m: true },
        { p: 48, s: 2, l: 1, v: 1, m: false },
      ],
    },
    10, 20, 40, 30
  );

  return { dpr, zoom: ZOOM, px, narrow, thresh, offset, gEmpty, gTinyW, gTinyH, multi };
})()"""


# Spy on miniNotes during real drawArr() for a given clip id, plus real #arr pixel readback
SCAN_CLIP_JS = r"""((trackIdx, clipIdx, ppb, vx, clearCache) => {
  const t = S.tracks[trackIdx];
  const c = t && t.clips ? t.clips[clipIdx] : null;
  if (!t || !c) return { err: 'missing track/clip' };

  selClear();
  hovC = null;
  pos = 0;
  V.th = 64;
  V.y = 0;
  V.ppb = ppb;
  V.x = vx;
  clampV();

  const calls = [];
  const _mn = miniNotes;
  miniNotes = function(g, clip, x, y, w, h, col) {
    if (clip && clip.id === c.id) {
      const _fr = g.fillRect;
      g.fillRect = function(rx, ry, rw, rh) {
        calls.push({
          x: +rx.toFixed(4),
          y: +ry.toFixed(3),
          w: +rw.toFixed(4),
          h: +rh.toFixed(3),
          a: +g.globalAlpha.toFixed(3),
        });
        return _fr.apply(this, arguments);
      };
      try { return _mn.apply(this, arguments); }
      finally { g.fillRect = _fr; }
    }
    return _mn.apply(this, arguments);
  };

  try {
    if (clearCache) CLC.clear();
    UVT.force = 1;
    drawArr();
  } finally {
    miniNotes = _mn;
  }

  const d = (window.devicePixelRatio || 1) * ZOOM;
  const px = 1 / d;
  const G = clipGeom(trackIdx, c);
  const g2 = arr.getContext('2d');
  const x0 = Math.max(0, Math.floor((G.x + 1.5) * d));
  const x1 = Math.min(arr.width, Math.ceil((G.x + G.w - 1.5) * d));
  const midY = Math.max(0, Math.min(arr.height - 1, Math.floor((G.by + 3 + (G.bh - 6) / 2) * d)));
  const bgY = Math.max(0, Math.min(arr.height - 1, Math.floor((G.by + 6) * d)));
  const spanW = Math.max(0, x1 - x0);
  const rowN = spanW > 0 ? g2.getImageData(x0, midY, spanW, 1).data : new Uint8ClampedArray(0);
  const rowB = spanW > 0 ? g2.getImageData(x0, bgY, spanW, 1).data : new Uint8ClampedArray(0);

  const dists = [];
  let maxDist = 0;
  for (let i = 0; i < spanW; i++) {
    const o = i * 4;
    const dist = Math.abs(rowN[o] - rowB[o]) + Math.abs(rowN[o + 1] - rowB[o + 1]) + Math.abs(rowN[o + 2] - rowB[o + 2]);
    dists.push(dist);
    if (dist > maxDist) maxDist = dist;
  }
  const thr = Math.max(12, maxDist * 0.35);
  const runs = [];
  let cur = 0, runStart = -1;
  for (let i = 0; i < spanW; i++) {
    if (dists[i] > thr) {
      if (cur === 0) runStart = i;
      cur++;
    } else if (cur > 0) {
      runs.push({ start: runStart, w: cur });
      cur = 0;
    }
  }
  if (cur > 0) runs.push({ start: runStart, w: cur });
  const ws = runs.map(r => r.w).sort((a, b) => a - b);
  const sumW = ws.reduce((a, b) => a + b, 0);
  const gapPx = spanW - sumW;

  // Gap distances immediately between consecutive runs
  const betweenGapMin = [];
  for (let i = 0; i + 1 < runs.length; i++) {
    const gStart = runs[i].start + runs[i].w;
    const gEnd = runs[i + 1].start;
    let mn = 999;
    for (let k = gStart; k < gEnd; k++) if (dists[k] < mn) mn = dists[k];
    betweenGapMin.push(mn);
  }

  // Device-pixel snap error across spy calls
  let maxSnapErr = 0;
  let minCallW = 1e9, maxCallW = 0;
  for (const r of calls) {
    const err = Math.abs(r.x / px - Math.round(r.x / px));
    if (err > maxSnapErr) maxSnapErr = err;
    if (r.w < minCallW) minCallW = r.w;
    if (r.w > maxCallW) maxCallW = r.w;
  }

  return {
    dpr: window.devicePixelRatio || 1,
    zoom: ZOOM,
    d: +d.toFixed(4),
    px: +px.toFixed(5),
    ppb: V.ppb,
    clipNotes: c.notes.length,
    cached: CLC.has(c.id),
    G: { x: +G.x.toFixed(1), w: +G.w.toFixed(1), by: +G.by.toFixed(1), bh: +G.bh.toFixed(1) },
    callCount: calls.length,
    minCallW: calls.length ? +minCallW.toFixed(5) : 0,
    maxCallW: calls.length ? +maxCallW.toFixed(5) : 0,
    maxSnapErr: +maxSnapErr.toFixed(6),
    spanW,
    maxDist,
    runCount: runs.length,
    minRunW: ws.length ? ws[0] : 0,
    medRunW: ws.length ? ws[Math.floor(ws.length / 2)] : 0,
    maxRunW: ws.length ? ws[ws.length - 1] : 0,
    gapPx,
    betweenGapMax: betweenGapMin.length ? Math.max(...betweenGapMin) : -1,
    runsPreview: runs.slice(0, 6),
    alphas: [...new Set(calls.map(r => r.a))].sort(),
  };
})"""


with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = None
    ctx2 = None
    try:
        ctx, pg, R, logs = open_ctx(b, dpr=1)
        print('version', R("VERSION"))

        # Save baseline UI / view state so we leave the project untouched
        R(r"""(() => {
          window.__dsh10Save = {
            ppb: V.ppb,
            x: V.x,
            y: V.y,
            th: V.th,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
          };
          UI.scale = 100;
          applyScale();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence of DS H10 helpers & Fractals Kick / Bass MIDI clips
        # =====================================================================
        pres = J(R, r"""(() => {
          const ki = S.tracks.findIndex(t => t && t.name === 'Kick' && t.clips && t.clips.some(c => c.notes && c.notes.length));
          const bi = S.tracks.findIndex(t => t && t.name === 'Bass' && t.clips && t.clips.some(c => c.notes && c.notes.length));
          const kcIdx = ki >= 0 ? S.tracks[ki].clips.findIndex(c => c.notes && c.notes.length >= 20 && !c.env) : -1;
          const bcIdx = bi >= 0 ? S.tracks[bi].clips.findIndex(c => c.notes && c.notes.length >= 60 && !c.env) : -1;
          return {
            miniNotes: typeof miniNotes,
            drawClip: typeof drawClip,
            drawClipC: typeof drawClipC,
            drawArr: typeof drawArr,
            clipGeom: typeof clipGeom,
            CLC: typeof CLC === 'object' && typeof CLC.clear === 'function',
            ki, kcIdx,
            kStart: kcIdx >= 0 ? S.tracks[ki].clips[kcIdx].start : -1,
            kNotes: kcIdx >= 0 ? S.tracks[ki].clips[kcIdx].notes.length : 0,
            bi, bcIdx,
            bStart: bcIdx >= 0 ? S.tracks[bi].clips[bcIdx].start : -1,
            bNotes: bcIdx >= 0 ? S.tracks[bi].clips[bcIdx].notes.length : 0,
          };
        })()""")
        ok(pres['miniNotes'] == 'function' and pres['drawClip'] == 'function'
           and pres['drawClipC'] == 'function' and pres['drawArr'] == 'function'
           and pres['clipGeom'] == 'function' and pres['CLC']
           and pres['ki'] >= 0 and pres['kcIdx'] >= 0 and pres['kNotes'] >= 20
           and pres['bi'] >= 0 and pres['bcIdx'] >= 0 and pres['bNotes'] >= 60,
           'DS H10 drawing helpers exist and Fractals Kick/Bass MIDI clips are ready',
           pres)

        ki, kc_idx, k_start = pres['ki'], pres['kcIdx'], pres['kStart']
        bi, bc_idx, b_start = pres['bi'], pres['bcIdx'], pres['bStart']

        # =====================================================================
        # 2. Direct miniNotes geometry contract (dpr = 1, ZOOM = 1 -> px = 1)
        # =====================================================================
        dc = J(R, DIRECT_CONTRACT_JS)
        px = dc['px']

        nr = dc['narrow']['rects']
        nr_snap_ok = all(abs(r['x'] / px - round(r['x'] / px)) < 1e-6 for r in nr)
        nr_w_ok = all(abs(r['w'] - px) < 1e-6 for r in nr)
        ok(len(nr) == 4 and nr_snap_ok and nr_w_ok and dc['narrow']['endAlpha'] == 1,
           'miniNotes draws nw < 3 pts as crisp 1-device-pixel ticks snapped to device pixels',
           {'px': px, 'rects': nr})

        tr = dc['thresh']['rects']
        # tr[0]: nw=2.95 -> px; tr[1]: nw=3.0 -> 3.0-px; tr[2]: nw=6.0 -> 6.0-px; tr[3]: touching at s=36 -> gap === px
        gap_touch = (tr[3]['x'] - (tr[2]['x'] + tr[2]['w'])) if len(tr) >= 4 else -1
        gap_touch2 = (tr[4]['x'] - (tr[3]['x'] + tr[3]['w'])) if len(tr) >= 5 else -1
        ok(len(tr) == 5
           and abs(tr[0]['w'] - px) < 1e-6
           and abs(tr[1]['w'] - (3.0 - px)) < 1e-6
           and abs(tr[2]['w'] - (6.0 - px)) < 1e-6
           and abs(tr[4]['w'] - (12.0 - px)) < 1e-6
           and abs(gap_touch - px) < 1e-6
           and abs(gap_touch2 - px) < 1e-6,
           'miniNotes switches at nw >= 3 pts to (nw - px) leaving an exact 1-device-pixel gap between touching notes',
           {'px': px, 'widths': [r['w'] for r in tr], 'gaps': [gap_touch, gap_touch2]})

        offr = dc['offset']['rects']
        ok(len(offr) == 3
           and abs(offr[0]['x'] - 10) < 1e-6 and abs(offr[0]['w'] - (10 - px)) < 1e-6
           and abs(offr[1]['x'] - 30) < 1e-6 and abs(offr[1]['w'] - (20 - px)) < 1e-6
           and abs(offr[2]['x'] - 80) < 1e-6 and abs(offr[2]['w'] - (10 - px)) < 1e-6
           and len(dc['gEmpty']['rects']) == 0
           and len(dc['gTinyW']['rects']) == 0
           and len(dc['gTinyH']['rects']) == 0,
           'miniNotes clamps straddling notes to [c.off, c.off+c.len], skips outside notes, and guards empty/tiny clips',
           {'offsetRects': offr, 'guards': [len(dc['gEmpty']['rects']), len(dc['gTinyW']['rects']), len(dc['gTinyH']['rects'])]})

        mr = dc['multi']['rects']
        # Single-pitch centering check from narrow[0]: y=20, h=30, nh=5 -> ny = 20 + (30-5)/2 = 32.5
        ok(abs(nr[0]['y'] - 32.5) < 1e-6 and abs(nr[0]['h'] - 5) < 1e-6
           and len(mr) == 3
           and mr[0]['y'] < mr[1]['y'] < mr[2]['y']
           and abs(mr[0]['a'] - 1.0) < 1e-6
           and abs(mr[1]['a'] - 0.3) < 1e-6
           and abs(mr[2]['a'] - 1.0) < 1e-6
           and dc['multi']['endAlpha'] == 1,
           'miniNotes centers single pitch, orders multi-pitch top-to-bottom, dims muted notes (alpha 0.3) and restores alpha',
           {'singleY': nr[0]['y'], 'multiYs': [r['y'] for r in mr], 'alphas': [r['a'] for r in mr], 'endA': dc['multi']['endAlpha']})

        # =====================================================================
        # 3. Fractals zoomed out (V.ppb = 8, dpr = 1): Kick & Bass separate fine ticks on #arr
        # =====================================================================
        k_out = J(R, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 8, {k_start - 8}, true)")
        b_out = J(R, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 8, {b_start - 8}, true)")
        ok(k_out['callCount'] == k_out['clipNotes']
           and abs(k_out['minCallW'] - 1.0) < 1e-4 and abs(k_out['maxCallW'] - 1.0) < 1e-4
           and k_out['maxSnapErr'] < 1e-4
           and k_out['maxDist'] >= 18
           and k_out['runCount'] == k_out['clipNotes']
           and k_out['medRunW'] == 1 and k_out['maxRunW'] <= 2
           and k_out['gapPx'] >= 180 and k_out['betweenGapMax'] <= 3,
           'Fractals Kick zoomed out (V.ppb=8): 31 separate 1-device-px ticks on #arr with crisp background gaps',
           {k: k_out[k] for k in ('clipNotes', 'callCount', 'minCallW', 'maxCallW', 'maxDist', 'runCount', 'medRunW', 'maxRunW', 'gapPx', 'betweenGapMax')})

        ok(b_out['callCount'] == b_out['clipNotes']
           and abs(b_out['minCallW'] - 1.0) < 1e-4 and abs(b_out['maxCallW'] - 1.0) < 1e-4
           and b_out['maxSnapErr'] < 1e-4
           and b_out['maxDist'] >= 18
           and b_out['runCount'] >= b_out['clipNotes'] - 2
           and b_out['medRunW'] == 1 and b_out['maxRunW'] <= 2
           and b_out['gapPx'] >= 120 and b_out['betweenGapMax'] <= 3,
           'Fractals Bass zoomed out (V.ppb=8): 92 separate 1-device-px ticks on #arr, not one solid bar',
           {k: b_out[k] for k in ('clipNotes', 'callCount', 'minCallW', 'maxCallW', 'maxDist', 'runCount', 'medRunW', 'maxRunW', 'gapPx', 'betweenGapMax')})

        # =====================================================================
        # 4. Fractals very far out (V.ppb = 2.5, dpr = 1): Kick stays separate while sub-pixel Bass merges
        # =====================================================================
        k_far = J(R, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 2.5, {k_start - 16}, true)")
        b_far = J(R, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 2.5, {b_start - 16}, true)")
        ok(k_far['runCount'] == k_far['clipNotes'] and k_far['medRunW'] == 1 and k_far['gapPx'] >= 30
           and b_far['callCount'] == b_far['clipNotes']
           and b_far['runCount'] < b_far['clipNotes'] // 3 and b_far['maxRunW'] >= 6,
           'Fractals very far out (V.ppb=2.5): Kick notes (>2 px apart) stay separate ticks while sub-pixel Bass notes (<1 px apart) merge cleanly',
           {'kickRuns': k_far['runCount'], 'kickMedW': k_far['medRunW'],
            'bassRuns': b_far['runCount'], 'bassMaxW': b_far['maxRunW']})

        # =====================================================================
        # 5. Fractals zoomed in (V.ppb = 32, dpr = 1): notes grow into wider bars with gaps
        # =====================================================================
        k_in = J(R, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 32, {k_start - 2}, true)")
        b_in = J(R, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 32, {b_start - 2}, true)")
        ok(k_in['minCallW'] > 5.5 and k_in['runCount'] == k_in['clipNotes']
           and k_in['medRunW'] >= 6 and k_in['gapPx'] >= 650
           and b_in['minCallW'] > 3.0 and b_in['runCount'] == b_in['clipNotes']
           and b_in['medRunW'] >= 3 and b_in['gapPx'] >= 500,
           'Fractals zoomed in (V.ppb=32): Kick and Bass notes grow into wider bars with clean gaps between notes',
           {'kick': (k_in['minCallW'], k_in['runCount'], k_in['medRunW'], k_in['gapPx']),
            'bass': (b_in['minCallW'], b_in['runCount'], b_in['medRunW'], b_in['gapPx'])})

        # =====================================================================
        # 6. Touching back-to-back notes on #arr (V.ppb = 10, nw = 9.0 exact -> 8 px bars + 1 px hairline gaps)
        # =====================================================================
        touch = J(R, r"""((trackIdx) => {
          const t = S.tracks[trackIdx];
          const tmp = {
            id: '__dsh10_touch',
            name: 'Touch',
            start: 16,
            len: 4,
            off: 0,
            mute: false,
            notes: [
              { p: 60, s: 0, l: 1, v: 1 },
              { p: 60, s: 1, l: 1, v: 1 },
              { p: 60, s: 2, l: 1, v: 1 },
              { p: 60, s: 3, l: 1, v: 1 },
            ],
          };
          t.clips.push(tmp);
          const idx = t.clips.length - 1;
          try {
            return (""" + SCAN_CLIP_JS + r""")(trackIdx, idx, 10, 10, true);
          } finally {
            t.clips.pop();
            CLC.delete(tmp.id);
          }
        })""" + f"({ki})")
        gap_widths = [
            touch['runsPreview'][i + 1]['start'] - (touch['runsPreview'][i]['start'] + touch['runsPreview'][i]['w'])
            for i in range(len(touch['runsPreview']) - 1)
        ]
        ok(touch['runCount'] == 4
           and touch['minRunW'] == 8 and touch['maxRunW'] == 8
           and gap_widths == [1, 1, 1]
           and touch['betweenGapMax'] <= 3,
           'touching back-to-back notes rendered on #arr leave exact 1-device-pixel hairline gaps between 8-px bars',
           {'runs': touch['runsPreview'], 'gapWidths': gap_widths, 'gapMaxDist': touch['betweenGapMax']})

        # =====================================================================
        # 7. Real Ctrl+wheel zoom on #arr smoothly zooms out and back in
        # =====================================================================
        R(f"V.ppb = 24; V.x = {k_start - 4}; V.y = 0; clampV(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        wpt = J(R, "(() => { const r = arr.getBoundingClientRect(); return { x: Math.round(r.left + (X0 + 260) * ZOOM), y: Math.round(r.top + (AY + 80) * ZOOM) }; })()")
        pg.mouse.move(wpt['x'], wpt['y'])
        pg.keyboard.down('Control')
        pg.mouse.wheel(0, 320)
        pg.wait_for_timeout(240)
        pg.evaluate(WAIT_FRAME)
        ppb_out = J(R, "V.ppb")
        pg.mouse.wheel(0, -480)
        pg.wait_for_timeout(240)
        pg.evaluate(WAIT_FRAME)
        pg.keyboard.up('Control')
        ppb_in = J(R, "V.ppb")
        ok(ppb_out < 22.5 and ppb_in > ppb_out + 2.0,
           'Ctrl+wheel zooming over #arr zooms out and back in smoothly',
           {'start': 24, 'out': round(ppb_out, 2), 'in': round(ppb_in, 2)})

        # =====================================================================
        # 8. Muted notes visually dimmer on #arr & clipSig invalidation
        # =====================================================================
        mute_res = J(R, r"""((trackIdx, clipIdx, vx) => {
          const t = S.tracks[trackIdx];
          const c = t.clips[clipIdx];
          const prevM = c.notes.map(n => !!n.m);
          selClear();
          hovC = null;
          pos = 0;
          V.th = 64;
          V.y = 0;
          V.ppb = 32;
          V.x = vx;
          clampV();
          CLC.clear();
          UVT.force = 1;
          drawArr();
          const sigBefore = clipSig(t, c);

          // Mute every odd note and re-render WITHOUT calling CLC.clear() (clipSig must invalidate CLC)
          for (let i = 0; i < c.notes.length; i++) c.notes[i].m = (i % 2 === 1);
          const sigAfter = clipSig(t, c);

          const alphas = [];
          const _mn = miniNotes;
          miniNotes = function(g, clip) {
            if (clip && clip.id === c.id) {
              const _fr = g.fillRect;
              g.fillRect = function() { alphas.push(+g.globalAlpha.toFixed(2)); return _fr.apply(this, arguments); };
              try { return _mn.apply(this, arguments); }
              finally { g.fillRect = _fr; }
            }
            return _mn.apply(this, arguments);
          };
          try {
            UVT.force = 1;
            drawArr();
          } finally {
            miniNotes = _mn;
          }

          const d = (window.devicePixelRatio || 1) * ZOOM;
          const G = clipGeom(trackIdx, c);
          const g2 = arr.getContext('2d');
          const midY = Math.floor((G.by + 3 + (G.bh - 6) / 2) * d);
          const bgY = Math.floor((G.by + 6) * d);
          const dstX = Math.round((G.x - 4) * d);
          const wIn = G.w - 4;
          const sampleNoteDist = n => {
            const nxIn = Math.round((6 + (n.s - (c.off || 0)) / c.len * wIn) * d);
            const sx = dstX + nxIn + Math.floor(3 * d);
            if (sx < 0 || sx >= arr.width) return -1;
            const pN = g2.getImageData(sx, midY, 1, 1).data;
            const pB = g2.getImageData(sx, bgY, 1, 1).data;
            return Math.abs(pN[0] - pB[0]) + Math.abs(pN[1] - pB[1]) + Math.abs(pN[2] - pB[2]);
          };

          const unmutedD = [], mutedD = [];
          for (let i = 0; i < c.notes.length; i++) {
            const dist = sampleNoteDist(c.notes[i]);
            if (dist >= 0) (i % 2 === 1 ? mutedD : unmutedD).push(dist);
          }

          // Restore original mute flags and verify brightness returns
          for (let i = 0; i < c.notes.length; i++) {
            if (prevM[i]) c.notes[i].m = true;
            else delete c.notes[i].m;
          }
          const sigRestored = clipSig(t, c);
          UVT.force = 1;
          drawArr();
          const restoredOddD = [];
          for (let i = 1; i < c.notes.length; i += 2) {
            const dist = sampleNoteDist(c.notes[i]);
            if (dist >= 0) restoredOddD.push(dist);
          }

          const avg = a => a.length ? +(a.reduce((x, y) => x + y, 0) / a.length).toFixed(1) : 0;
          return {
            sigChanged: sigAfter !== sigBefore,
            sigRestored: sigRestored === sigBefore,
            alphaCount: alphas.length,
            evenAlphasOk: alphas.filter((_, i) => i % 2 === 0).every(a => a === 1),
            oddAlphasOk: alphas.filter((_, i) => i % 2 === 1).every(a => a === 0.3),
            unmutedAvg: avg(unmutedD),
            unmutedMin: unmutedD.length ? Math.min(...unmutedD) : 0,
            mutedAvg: avg(mutedD),
            mutedMax: mutedD.length ? Math.max(...mutedD) : 0,
            mutedMin: mutedD.length ? Math.min(...mutedD) : 0,
            restoredOddAvg: avg(restoredOddD),
          };
        })""" + f"({ki}, {kc_idx}, {k_start - 2})")
        ok(mute_res['sigChanged'] and mute_res['sigRestored']
           and mute_res['alphaCount'] == k_out['clipNotes']
           and mute_res['evenAlphasOk'] and mute_res['oddAlphasOk']
           and mute_res['unmutedAvg'] >= 25
           and mute_res['mutedMin'] >= 4
           and mute_res['mutedMax'] < mute_res['unmutedMin'] * 0.65
           and mute_res['mutedAvg'] < mute_res['unmutedAvg'] * 0.55
           and abs(mute_res['restoredOddAvg'] - mute_res['unmutedAvg']) <= 5,
           'muted notes automatically invalidate clip cache, draw at alpha 0.3, render visibly dimmer on #arr, and restore cleanly',
           mute_res)

        # =====================================================================
        # 9. 90% interface scale (ZOOM=0.9), Light performance mode, and Light theme (tm-light)
        # =====================================================================
        R("UI.scale = 90; applyScale(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        k_90 = J(R, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 10, {k_start - 6}, true)")
        b_90 = J(R, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 10, {b_start - 6}, true)")
        R("UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        ok(abs(k_90['zoom'] - 0.9) < 1e-2
           and abs(k_90['minCallW'] - 1 / 0.9) < 1e-3
           and k_90['maxSnapErr'] < 1e-4
           and k_90['runCount'] == k_90['clipNotes'] and k_90['medRunW'] == 1
           and abs(b_90['minCallW'] - 1 / 0.9) < 1e-3
           and b_90['runCount'] >= b_90['clipNotes'] - 2 and b_90['medRunW'] == 1,
           'at 90% interface scale (ZOOM=0.9), px = 1/0.9 snaps to device pixels and Kick/Bass ticks stay crisp 1-px marks',
           {'k90': (k_90['minCallW'], k_90['runCount'], k_90['medRunW']),
            'b90': (b_90['minCallW'], b_90['runCount'], b_90['medRunW'])})

        # Light performance mode (body.lite)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        k_lite = J(R, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 8, {k_start - 8}, true)")
        b_lite = J(R, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 8, {b_start - 8}, true)")
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        ok(k_lite['runCount'] == k_lite['clipNotes'] and k_lite['medRunW'] == 1 and k_lite['maxDist'] >= 18
           and b_lite['runCount'] >= b_lite['clipNotes'] - 2 and b_lite['medRunW'] == 1 and b_lite['maxDist'] >= 18,
           'Light performance mode preserves crisp separate 1-device-px Kick and Bass ticks on #arr',
           {'kLite': (k_lite['runCount'], k_lite['medRunW'], k_lite['maxDist']),
            'bLite': (b_lite['runCount'], b_lite['medRunW'], b_lite['maxDist'])})

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsh10PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            pg.evaluate(WAIT_FRAME)
            k_lt = J(R, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 8, {k_start - 8}, true)")
            b_lt = J(R, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 8, {b_start - 8}, true)")
            R("if (window.__dsh10PrevTm && window.__dsh10PrevTm.id) lfTmPick(window.__dsh10PrevTm.id, window.__dsh10PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(200)
            ok(k_lt['runCount'] == k_lt['clipNotes'] and k_lt['medRunW'] == 1 and k_lt['maxDist'] >= 18
               and b_lt['runCount'] >= b_lt['clipNotes'] - 2 and b_lt['medRunW'] == 1 and b_lt['maxDist'] >= 18,
               'Light theme (tm-light) preserves crisp separate 1-device-px Kick and Bass ticks on #arr',
               {'kLt': (k_lt['runCount'], k_lt['medRunW'], k_lt['maxDist']),
                'bLt': (b_lt['runCount'], b_lt['medRunW'], b_lt['maxDist'])})

        # Restore baseline state in dpr=1 context
        R(r"""(() => {
          const sv = window.__dsh10Save;
          if (sv) {
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            applyScale();
            V.ppb = sv.ppb;
            V.x = sv.x;
            V.y = sv.y;
            V.th = sv.th;
            clampV();
            CLC.clear();
            dirty = true;
            delete window.__dsh10Save;
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(len(logs) == 0, 'zero console errors/warnings and zero page errors (1x context)', logs[:5])

        # =====================================================================
        # 10. Retina / HiDPI (device_scale_factor = 2): 0.5 CSS pt = 1 device pixel
        # =====================================================================
        ctx2, pg2, R2, logs2 = open_ctx(b, dpr=2)
        R2("UI.scale = 100; applyScale(); 0")
        pg2.wait_for_timeout(120)
        pg2.evaluate(WAIT_FRAME)

        dc2 = J(R2, DIRECT_CONTRACT_JS)
        px2 = dc2['px']
        tr2 = dc2['thresh']['rects']
        gap2 = (tr2[3]['x'] - (tr2[2]['x'] + tr2[2]['w'])) if len(tr2) >= 4 else -1
        ok(dc2['dpr'] == 2 and abs(px2 - 0.5) < 1e-6
           and all(abs(r['w'] - 0.5) < 1e-6 for r in dc2['narrow']['rects'])
           and abs(tr2[1]['w'] - 2.5) < 1e-6
           and abs(tr2[2]['w'] - 5.5) < 1e-6
           and abs(gap2 - 0.5) < 1e-6,
           'at Retina 2x (dpr=2), px = 0.5 CSS pts: narrow ticks are 0.5 pt (1 device px) and wider notes leave 0.5 pt (1 device px) gap',
           {'dpr': dc2['dpr'], 'px': px2, 'widths': [r['w'] for r in tr2], 'gap': gap2})

        k2_out = J(R2, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 8, {k_start - 8}, true)")
        b2_out = J(R2, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 8, {b_start - 8}, true)")
        k2_in = J(R2, f"{SCAN_CLIP_JS}({ki}, {kc_idx}, 32, {k_start - 2}, true)")
        b2_in = J(R2, f"{SCAN_CLIP_JS}({bi}, {bc_idx}, 32, {b_start - 2}, true)")
        ok(abs(k2_out['minCallW'] - 0.5) < 1e-4 and k2_out['maxSnapErr'] < 1e-4
           and k2_out['runCount'] == k2_out['clipNotes'] and k2_out['medRunW'] == 1 and k2_out['maxRunW'] <= 2
           and abs(b2_out['minCallW'] - 0.5) < 1e-4 and b2_out['maxSnapErr'] < 1e-4
           and b2_out['runCount'] == b2_out['clipNotes'] and b2_out['medRunW'] == 1 and b2_out['maxRunW'] <= 2
           and k2_in['runCount'] == k2_in['clipNotes'] and k2_in['medRunW'] >= 13
           and b2_in['runCount'] == b2_in['clipNotes'] and b2_in['medRunW'] >= 7,
           'at Retina 2x on #arr, Fractals Kick and Bass render 1-device-px ticks at V.ppb=8 and wide bars at V.ppb=32',
           {'kOut': (k2_out['runCount'], k2_out['medRunW'], k2_out['maxRunW']),
            'bOut': (b2_out['runCount'], b2_out['medRunW'], b2_out['maxRunW']),
            'kIn': (k2_in['runCount'], k2_in['medRunW']),
            'bIn': (b2_in['runCount'], b2_in['medRunW'])})

        ok(len(logs2) == 0, 'zero console errors/warnings and zero page errors (2x Retina context)', logs2[:5])
    finally:
        if ctx2:
            ctx2.close()
        if ctx:
            ctx.close()
        b.close()

print(f"{N[0]} checks, {len(FAIL)} failed", flush=True)
sys.exit(1 if FAIL else 0)
