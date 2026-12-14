#!/usr/bin/env python3
# for: task GEM-60
# target: task DAH (14 Dec 2026, v1.442: hovering a clip hides the folded automation drawn over it)
"""Task DAH (hovering a clip hides folded automation drawn over it):
   - Presence & Fractals baseline:
     * dsAutoOver, dsAutoCol, dsAutoIds, drawClipC, drawClip, clipGeom, arrHit, arrPt,
       CLC, UV, GVZ, UI, S, V, UVT exist; UI.dah defaults to on (UI.dah !== false).
     * Fractals demo loads Kick and Bass tracks with cutoff envelopes and closed lanes.
   - Direct dsAutoOver canvas 2D contract (mock context spy):
     * Unhovered (hovC = null): draws 2.4 px dark halos + 1 px coloured hairlines for both
       clip envelopes (vol, cut) and track-owned S.pauto over the clip body.
     * Hovered (hovC = c.id, default UI.dah unset and UI.dah = true): returns immediately
       with 0 strokes and 0 save/clip/restore calls (hides both clip envelopes and S.pauto).
     * Other clip hovered (hovC = sibling.id): c still draws all halos and hairlines.
     * Opt-out (UI.dah = false): even when hovC === c.id, dsAutoOver still draws all halos
       and hairlines normally.
     * Existing guard rails still hold when unhovered or UI.dah === false (open lanes,
       G.bh < 16, G.w < 6, c.envOff[k], aqoOff(id)).
   - Real mouse hover on #arr (MIDI clips: Fractals Kick 17 & Bass 17):
     * Pointer off #arr: hovC === null; both Kick 17 and Bass 17 render purple (#b583ff)
       folded cutoff hairlines (spy + #arr pixel readback).
     * Real mouse move onto Kick 17 body: hovC === kickClip.id; Kick 17 gets 0 dsAutoOver
       strokes and its purple hairline disappears on #arr (verified against hovered UI.dah=false
       pixel readback where all hover chrome is identical), while Bass 17 keeps its hairline.
     * Real mouse move from Kick 17 directly onto Bass 17: hovC === bassClip.id; Kick 17's
       hairline immediately returns (0 curve delta vs unhovered Kick 17) while Bass 17's
       hairline hides (0 spy strokes + pixel readback).
     * Real mouse move to empty arrangement space: hovC === null; both hairlines return.
     * Real mouse hover Kick 17 then leave #arr onto #fx / #tr (pointerleave): hovC === null
       and Kick 17's hairline returns.
   - Selection vs hover independence:
     * Selecting Kick 17 (selC = kickClip.id) with pointer away (hovC === null) keeps its
       folded automation visible.
     * Hovering the selected clip hides its folded automation; leaving restores it while
       preserving selC.
   - Opt-out switch (UI.dah = false) with real mouse hover:
     * With UI.dah = false, hovering Kick 17 keeps its halo + #b583ff hairline drawn (spy +
       real #arr pixel readback vs hovered UI.dah = true with identical hover chrome).
   - Audio clip with folded clip envelope + track-level S.pauto:
     * Full-scale synthetic audio clip (lgqTarget === 1, no quiet-wave zoom) with env.vol
       (#ffe08a) and track S.pauto (t:<id>:vol): hovering hides both hairlines (0 spy strokes
       and real #arr pixel readback vs UI.dah = false); moving away restores both.
   - All drawClipC rendering paths honour task DAH:
     * Cached CLC path: CLC canvas holds no hairlines; hover hides dsAutoOver cleanly;
       unhover draws hairlines over the cached clip.
     * Clipped-left uncached path (G.x < X0 + 0.5): hover hides dsAutoOver, unhover restores.
     * UV.hold pinch/zoom hold path: hover hides dsAutoOver on hovered clip only.
     * GVZ.on zoom path: hover hides dsAutoOver on hovered clip only.
   - Zero extra loops / idle stability, 90% scale (ZOOM=0.9), UI.tracksRight = true,
     Light performance mode (body.lite), Light theme (tm-light), and zero console/page errors.
   python3 tools/ui-tests/taskDAH.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'UI.dah!==false' not in SRC or 'function dsAutoOver(' not in SRC:
    print('task DAH (hover clip hides folded automation) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = (
    "if(!sessionStorage.getItem('dahi')){"
    "sessionStorage.setItem('dahi','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1,wsShow:false}))"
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


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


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
    pg.wait_for_function("()=>AudioLab.run('S.tracks.some(t=>t.name===\"Kick\")')", timeout=30000)
    pg.wait_for_timeout(600)
    return ctx, pg, R, logs


# Direct mock-context unit contract for dsAutoOver hover-hide & UI.dah opt-out
DIRECT_DAH_JS = r"""(() => {
  const t = S.tracks[0];
  const prevPpb = V.ppb;
  const prevHov = hovC;
  const prevDah = UI.dah;
  const prevAcol = S.acol ? JSON.parse(JSON.stringify(S.acol)) : null;
  const prevPauto = S.pauto ? JSON.parse(JSON.stringify(S.pauto)) : null;
  const prevPautoOff = S.pautoOff ? JSON.parse(JSON.stringify(S.pautoOff)) : null;
  const prevLanes = t.lanes ? t.lanes.slice() : null;

  const makeMock = () => {
    const strokes = [];
    let saves = 0, clips = 0, bal = 0;
    const g = {
      strokeStyle: '',
      lineWidth: 0,
      lineJoin: '',
      save() { saves++; bal++; },
      restore() { bal--; },
      beginPath() {},
      rect() {},
      clip() { clips++; },
      moveTo() {},
      lineTo() {},
      bezierCurveTo() {},
      stroke() {
        strokes.push({ style: String(this.strokeStyle).toLowerCase(), lw: this.lineWidth });
      },
    };
    return { g, strokes, stats: () => ({ n: strokes.length, saves, clips, bal }) };
  };

  try {
    V.ppb = 10;
    S.acol = {};
    t.lanes = [];
    const pid = 't:' + t.id + ':vol';
    S.pauto = { [pid]: [{ b: 64, v: 0.2 }, { b: 96, v: 0.85 }] };
    delete S.pautoOff;
    delete t._dsAo;

    const c = {
      id: 'dah_clip_a',
      start: 64,
      len: 32,
      env: {
        vol: [{ b: 0, v: 0.75 }, { b: 32, v: 0.25 }],
        cut: [{ b: 0, v: 0.3 }, { b: 16, v: 0.7 }, { b: 32, v: 0.9 }],
      },
      envOff: {},
    };
    const G = { x: 200, y: 100, w: 320, h: 64, top: 14, by: 114, bh: 50 };

    // 1. Unhovered + default UI.dah (undefined) -> draws 3 halos + 3 hairlines
    delete UI.dah;
    hovC = null;
    const mIdle = makeMock();
    dsAutoOver(mIdle.g, t, c, G);

    // 2. Hovered + default UI.dah (undefined) -> 0 strokes, 0 save/clip
    hovC = c.id;
    const mHovDef = makeMock();
    dsAutoOver(mHovDef.g, t, c, G);

    // 3. Hovered + explicit UI.dah = true -> 0 strokes, 0 save/clip
    UI.dah = true;
    hovC = c.id;
    const mHovTrue = makeMock();
    dsAutoOver(mHovTrue.g, t, c, G);

    // 4. Sibling hovered (hovC = 'dah_clip_b') -> c still draws all 6 strokes
    hovC = 'dah_clip_b';
    const mSibling = makeMock();
    dsAutoOver(mSibling.g, t, c, G);

    // 5. Opt-out UI.dah = false while hovered -> still draws all 6 strokes
    UI.dah = false;
    hovC = c.id;
    const mOptOut = makeMock();
    dsAutoOver(mOptOut.g, t, c, G);

    // 6. Existing guards still hold when UI.dah = false & hovered
    t.lanes = ['vol'];
    const mLane = makeMock();
    dsAutoOver(mLane.g, t, c, G);
    t.lanes = [];
    const mShort = makeMock();
    dsAutoOver(mShort.g, t, c, { ...G, bh: 15, h: 29 });
    const mNarrow = makeMock();
    dsAutoOver(mNarrow.g, t, c, { ...G, w: 5 });

    // 7. Disabled envOff & aqoOff when unhovered -> only vol remains (2 strokes)
    delete UI.dah;
    hovC = null;
    c.envOff = { cut: true };
    S.pautoOff = { [pid]: 1 };
    delete t._dsAo;
    const mOff = makeMock();
    dsAutoOver(mOff.g, t, c, G);

    return {
      idle: { ...mIdle.stats(), styles: mIdle.strokes.map(s => s.style), lws: mIdle.strokes.map(s => s.lw) },
      hovDef: mHovDef.stats(),
      hovTrue: mHovTrue.stats(),
      sibling: mSibling.stats(),
      optOut: { ...mOptOut.stats(), styles: mOptOut.strokes.map(s => s.style) },
      guards: { lane: mLane.strokes.length, short: mShort.strokes.length, narrow: mNarrow.strokes.length },
      off: { n: mOff.strokes.length, styles: mOff.strokes.map(s => s.style) },
    };
  } finally {
    V.ppb = prevPpb;
    hovC = prevHov;
    if (prevDah === undefined) delete UI.dah; else UI.dah = prevDah;
    if (prevAcol) S.acol = prevAcol; else delete S.acol;
    if (prevPauto) S.pauto = prevPauto; else delete S.pauto;
    if (prevPautoOff) S.pautoOff = prevPautoOff; else delete S.pautoOff;
    if (prevLanes) t.lanes = prevLanes; else delete t.lanes;
    delete t._dsAo;
  }
})()"""


# Read #arr pixels along a clip's folded curve (without mutating hovC or selC)
SAMPLE_CLIP_CURVE_JS = r"""((ti, ci, k, isPauto) => {
  const t = S.tracks[ti];
  const c = t && t.clips[ci];
  if (!t || !c) return { err: 'missing track/clip' };
  const pts = isPauto ? (S.pauto && S.pauto[k]) : (c.env && c.env[k]);
  if (!pts || !pts.length) return { err: 'missing points' };
  const def = isPauto ? 0.5 : ENVDEF[k];

  const d = (window.devicePixelRatio || 1) * ZOOM;
  const G = clipGeom(ti, c);
  const g2 = arr.getContext('2d');
  const W = arr.width;
  const H = arr.height;
  const samples = [];
  // Stay inside interior beats [4 .. c.len - 4] away from left/right hover edge handles
  const b0 = Math.min(4, c.len * 0.2);
  const b1 = Math.max(b0 + 1, c.len - 4);
  const step = Math.max(1, (b1 - b0) / 11);
  for (let b = b0; b <= b1 + 1e-6; b += step) {
    const xCss = G.x + b * V.ppb;
    const evalB = isPauto ? c.start + b : b;
    const yCss = envY(G, envAt(pts, evalB, def));
    const ctrlYCss = yCss > G.by + G.bh * 0.5 ? G.by + 6 : G.by + G.bh - 6;
    const xp = Math.round(xCss * d);
    const yp = Math.round(yCss * d);
    const cp = Math.round(ctrlYCss * d);
    if (xp < 4 || xp >= W - 4 || yp < 3 || yp >= H - 3 || cp < 3 || cp >= H - 3) continue;
    if (Math.abs(cp - yp) < Math.max(6, Math.round(7 * d))) continue;
    const band = [];
    for (let dy = -2; dy <= 2; dy++) {
      const p = g2.getImageData(xp, yp + dy, 1, 1).data;
      band.push([p[0], p[1], p[2]]);
    }
    const ctrl = g2.getImageData(xp, cp, 1, 1).data;
    samples.push({ b: +b.toFixed(2), xp, yp, band, ctrl: [ctrl[0], ctrl[1], ctrl[2]] });
  }
  return {
    count: samples.length,
    hovC,
    selC,
    dah: UI.dah !== false,
    G: { x: G.x, y: G.y, w: G.w, h: G.h, by: G.by, bh: G.bh },
    samples,
  };
})"""


# Compute viewport client coordinates for a point inside clip body or empty area
CLIP_CLIENT_PT_JS = r"""((ti, ci, fx, fy) => {
  layoutRows();
  const t = S.tracks[ti];
  const c = t && t.clips[ci];
  if (!t || !c) return null;
  const G = clipGeom(ti, c);
  const r = arr.getBoundingClientRect();
  const z = ZOOM;
  const ax = G.x + G.w * fx;
  const ay = G.by + G.bh * fy;
  const H = arrHit(ax, ay);
  return {
    ax, ay,
    cx: r.left + ax * z,
    cy: r.top + ay * z,
    hitCid: H && H.c ? H.c.id : null,
    hitZone: H ? H.zone : null,
    wantCid: c.id,
    G: { x: G.x, y: G.y, w: G.w, h: G.h, by: G.by, bh: G.bh },
  };
})"""


# Spy on dsAutoOver calls across a forced redraw without changing hover state
SPY_DRAW_JS = r"""((cids) => {
  const want = new Set(cids);
  const seen = {};
  for (const id of cids) seen[id] = { calls: 0, strokes: [] };
  const _orig = dsAutoOver;
  dsAutoOver = function(g, t, c, G) {
    if (c && want.has(c.id)) {
      seen[c.id].calls++;
      const _st = g.stroke;
      g.stroke = function() {
        seen[c.id].strokes.push({ style: String(g.strokeStyle).toLowerCase(), lw: g.lineWidth });
        return _st.apply(this, arguments);
      };
      try { return _orig.apply(this, arguments); }
      finally { g.stroke = _st; }
    }
    return _orig.apply(this, arguments);
  };
  try {
    UVT.force = 1;
    drawArr();
  } finally {
    dsAutoOver = _orig;
  }
  return { hovC, dah: UI.dah !== false, seen };
})"""


def compare_curve(a_snap, b_snap):
    """Compare two SAMPLE_CLIP_CURVE_JS captures column-by-column."""
    n = min(len(a_snap['samples']), len(b_snap['samples']))
    curve_diffs = []
    ctrl_diffs = []
    dr_list, dg_list, db_list = [], [], []
    for i in range(n):
        sa, sb = a_snap['samples'][i], b_snap['samples'][i]
        best_diff = -1
        best_rgb = (0, 0, 0)
        for j in range(min(len(sa['band']), len(sb['band']))):
            ra, ga, ba = sa['band'][j]
            rb, gb, bb = sb['band'][j]
            diff = abs(ra - rb) + abs(ga - gb) + abs(ba - bb)
            if diff > best_diff:
                best_diff = diff
                best_rgb = (ra - rb, ga - gb, ba - bb)
        curve_diffs.append(best_diff)
        dr_list.append(best_rgb[0])
        dg_list.append(best_rgb[1])
        db_list.append(best_rgb[2])
        ca, cb = sa['ctrl'], sb['ctrl']
        ctrl_diffs.append(abs(ca[0] - cb[0]) + abs(ca[1] - cb[1]) + abs(ca[2] - cb[2]))
    cs = sorted(curve_diffs)
    ct = sorted(ctrl_diffs)
    return {
        'n': n,
        'hits25': sum(1 for x in curve_diffs if x >= 25),
        'medCurve': cs[n // 2] if n else 0,
        'maxCurve': max(curve_diffs) if n else 0,
        'medCtrl': ct[n // 2] if n else 0,
        'avgDR': round(sum(dr_list) / n, 1) if n else 0,
        'avgDG': round(sum(dg_list) / n, 1) if n else 0,
        'avgDB': round(sum(db_list) / n, 1) if n else 0,
    }


def move_and_settle(pg, cx, cy):
    pg.mouse.move(cx, cy)
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(40)
    pg.evaluate(WAIT_FRAME)


with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = None
    try:
        ctx, pg, R, logs = open_ctx(b, dpr=1)

        # Save baseline UI/view state for clean restoration
        R(r"""(() => {
          window.__dahSave = {
            scale: UI.scale,
            tracksRight: UI.tracksRight,
            dah: UI.dah,
            pm: UI.pm,
            liteMan: UI.liteMan,
            ppb: V.ppb,
            x: V.x,
            y: V.y,
            th: V.th,
          };
          UI.scale = 100;
          UI.tracksRight = false;
          delete UI.dah;
          applyScale();
          applyLayout();
          return 0;
        })()""")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence & Fractals baseline
        # =====================================================================
        pres = J(R, r"""(() => {
          const ki = S.tracks.findIndex(t => t.name === 'Kick');
          const bi = S.tracks.findIndex(t => t.name === 'Bass');
          const kt = S.tracks[ki];
          const bt = S.tracks[bi];
          const kci = kt ? kt.clips.findIndex(c => c.env && c.env.cut && c.env.cut.length >= 2) : -1;
          const bci = bt ? bt.clips.findIndex(c => c.env && c.env.cut && c.env.cut.length >= 2) : -1;
          return {
            hasFns: typeof dsAutoOver === 'function'
              && typeof dsAutoCol === 'function'
              && typeof dsAutoIds === 'function'
              && typeof drawClipC === 'function'
              && typeof drawClip === 'function'
              && typeof clipGeom === 'function'
              && typeof arrHit === 'function'
              && typeof arrPt === 'function'
              && CLC instanceof Map
              && typeof UV === 'object'
              && typeof GVZ === 'object'
              && typeof UVT === 'object',
            dahDefaultOn: UI.dah !== false,
            ki, bi, kci, bci,
            kCid: kt && kt.clips[kci] ? kt.clips[kci].id : null,
            bCid: bt && bt.clips[bci] ? bt.clips[bci].id : null,
            kStart: kt && kt.clips[kci] ? kt.clips[kci].start : -1,
            kLen: kt && kt.clips[kci] ? kt.clips[kci].len : 0,
          };
        })()""")
        ok(pres['hasFns'] and pres['dahDefaultOn']
           and pres['ki'] >= 0 and pres['bi'] >= 0 and pres['kci'] >= 0 and pres['bci'] >= 0,
           'task DAH helpers exist, UI.dah defaults to on, and Fractals Kick/Bass cutoff clips loaded',
           pres)

        ki, bi = pres['ki'], pres['bi']
        kci, bci = pres['kci'], pres['bci']
        k_cid, b_cid = pres['kCid'], pres['bCid']
        k_start = pres['kStart']

        # =====================================================================
        # 2. Direct dsAutoOver canvas 2D contract (mock context spy)
        # =====================================================================
        dc = J(R, DIRECT_DAH_JS)
        ok(dc['idle']['n'] == 6 and dc['idle']['bal'] == 0 and dc['idle']['saves'] == 1 and dc['idle']['clips'] == 1
           and dc['idle']['lws'][:3] == [2.4, 2.4, 2.4] and dc['idle']['lws'][3:] == [1, 1, 1],
           'dsAutoOver unhovered draws 3 dark halos + 3 coloured hairlines for clip envelopes and S.pauto',
           dc['idle'])
        ok(dc['hovDef'] == {'n': 0, 'saves': 0, 'clips': 0, 'bal': 0}
           and dc['hovTrue'] == {'n': 0, 'saves': 0, 'clips': 0, 'bal': 0},
           'dsAutoOver skips immediately (0 strokes, 0 save/clip) when c.id === hovC and UI.dah !== false',
           {'hovDef': dc['hovDef'], 'hovTrue': dc['hovTrue']})
        ok(dc['sibling']['n'] == 6 and dc['sibling']['bal'] == 0,
           'dsAutoOver still draws folded automation on non-hovered clips when another clip is hovered',
           dc['sibling'])
        ok(dc['optOut']['n'] == 6 and dc['optOut']['bal'] == 0
           and dc['optOut']['styles'] == dc['idle']['styles'],
           'dsAutoOver draws folded automation normally while hovered when UI.dah === false (old look)',
           dc['optOut'])
        ok(dc['guards'] == {'lane': 0, 'short': 0, 'narrow': 0}
           and dc['off']['n'] == 2 and dc['off']['styles'] == ['rgba(0,0,0,.4)', '#ffe08a'],
           'dsAutoOver preserves lane-open, height/width, envOff, and aqoOff guards',
           {'guards': dc['guards'], 'off': dc['off']})

        # =====================================================================
        # 3. Position view on Kick 17 & Bass 17 (lanes closed, pointer off #arr)
        # =====================================================================
        R(f"""(() => {{
          for (const t of S.tracks) t.lanes = [];
          delete S.acol;
          selClear();
          selC = null;
          hovC = null;
          pos = 0;
          V.x = {max(0, k_start - 4)};
          V.ppb = 10;
          V.th = 68;
          V.y = 0;
          clampV();
          layoutRows();
          renderHeaders();
          CLC.clear();
          UVT.force = 1;
          drawArr();
          return 0;
        }})()""")
        pg.evaluate(WAIT_FRAME)

        # Find a safe point outside #arr (in #fx or #tr) and an empty point inside #arr
        pts_layout = J(R, r"""(() => {
          const outEl = document.getElementById('fx') || document.getElementById('tr');
          const or = outEl ? outEl.getBoundingClientRect() : null;
          const ar = arr.getBoundingClientRect();
          const z = ZOOM;
          // Empty arrangement point: beat (V.x + 1.5), track 0 body (before Kick 17 at start 64)
          const ax = X0 + 1.5 * V.ppb;
          const ay = AY + (TRY[0] ?? 0) - V.y + 30;
          const h = arrHit(ax, ay);
          return {
            out: or ? { cx: or.left + Math.min(40, or.width * 0.5), cy: or.top + Math.min(20, or.height * 0.5) } : null,
            empty: { cx: ar.left + ax * z, cy: ar.top + ay * z, hitCid: h && h.c ? h.c.id : null },
          };
        })()""")
        ok(pts_layout['out'] is not None and pts_layout['empty']['hitCid'] is None,
           'outside-#arr (#fx/#tr) and empty-arrangement pointer targets resolved cleanly',
           pts_layout)

        out_x, out_y = pts_layout['out']['cx'], pts_layout['out']['cy']
        empty_x, empty_y = pts_layout['empty']['cx'], pts_layout['empty']['cy']

        # Move mouse outside #arr to establish clean unhovered baseline
        move_and_settle(pg, out_x, out_y)
        k_pt = J(R, f"{CLIP_CLIENT_PT_JS}({ki}, {kci}, 0.5, 0.5)")
        b_pt = J(R, f"{CLIP_CLIENT_PT_JS}({bi}, {bci}, 0.5, 0.5)")
        ok(k_pt['hitCid'] == k_cid and b_pt['hitCid'] == b_cid,
           'Kick 17 and Bass 17 viewport hit coordinates map cleanly to their clips',
           {'kick': k_pt, 'bass': b_pt})

        spy_idle = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")
        k_unhov = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        b_unhov = J(R, f"{SAMPLE_CLIP_CURVE_JS}({bi}, {bci}, 'cut', false)")
        ok(spy_idle['hovC'] is None
           and len(spy_idle['seen'][k_cid]['strokes']) == 2
           and len(spy_idle['seen'][b_cid]['strokes']) == 2
           and spy_idle['seen'][k_cid]['strokes'][1]['style'] == '#b583ff'
           and spy_idle['seen'][b_cid]['strokes'][1]['style'] == '#b583ff',
           'unhovered baseline draws dark halo + #b583ff cutoff hairline on both Kick 17 and Bass 17',
           spy_idle)

        # =====================================================================
        # 4. Real mouse hover on Kick 17 -> hides Kick 17 hairline, keeps Bass 17
        # =====================================================================
        move_and_settle(pg, k_pt['cx'], k_pt['cy'])
        k_hov_on = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        b_while_kh = J(R, f"{SAMPLE_CLIP_CURVE_JS}({bi}, {bci}, 'cut', false)")
        spy_kh = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")

        # Pure same-hover-chrome comparison: UI.dah=false while still hovering Kick 17
        R("UI.dah = false; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)
        k_hov_off = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        spy_kh_optout = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")
        R("delete UI.dah; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)

        k_hov_vs_optout = compare_curve(k_hov_off, k_hov_on)
        b_untouched = compare_curve(b_unhov, b_while_kh)
        ok(k_hov_on['hovC'] == k_cid
           and len(spy_kh['seen'][k_cid]['strokes']) == 0
           and len(spy_kh['seen'][b_cid]['strokes']) == 2,
           'real mouse hover on Kick 17 sets hovC and suppresses dsAutoOver on Kick 17 while Bass 17 keeps drawing',
           spy_kh)
        ok(k_hov_vs_optout['n'] >= 8
           and k_hov_vs_optout['hits25'] >= int(k_hov_vs_optout['n'] * 0.75)
           and k_hov_vs_optout['medCurve'] >= 25
           and k_hov_vs_optout['medCtrl'] == 0
           and b_untouched['n'] >= 8 and b_untouched['maxCurve'] == 0 and b_untouched['medCtrl'] == 0,
           'real #arr pixels: hovering Kick 17 removes its purple hairline cleanly (0 off-curve diff) while Bass 17 stays identical',
           {'kickDelta': k_hov_vs_optout, 'bassDelta': b_untouched})
        ok(len(spy_kh_optout['seen'][k_cid]['strokes']) == 2
           and spy_kh_optout['seen'][k_cid]['strokes'][1]['style'] == '#b583ff',
           'UI.dah = false restores Kick 17 folded hairline even while hovC === kickClip.id',
           spy_kh_optout)

        # =====================================================================
        # 5. Move real mouse from Kick 17 -> Bass 17 -> empty -> Kick 17 -> pointerleave
        # =====================================================================
        move_and_settle(pg, b_pt['cx'], b_pt['cy'])
        k_after_b = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        b_hov_on = J(R, f"{SAMPLE_CLIP_CURVE_JS}({bi}, {bci}, 'cut', false)")
        spy_bh = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")

        R("UI.dah = false; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)
        b_hov_off = J(R, f"{SAMPLE_CLIP_CURVE_JS}({bi}, {bci}, 'cut', false)")
        R("delete UI.dah; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)

        k_restored = compare_curve(k_unhov, k_after_b)
        b_hov_delta = compare_curve(b_hov_off, b_hov_on)
        ok(b_hov_on['hovC'] == b_cid
           and len(spy_bh['seen'][k_cid]['strokes']) == 2
           and len(spy_bh['seen'][b_cid]['strokes']) == 0
           and k_restored['maxCurve'] == 0
           and b_hov_delta['n'] >= 8 and b_hov_delta['hits25'] >= int(b_hov_delta['n'] * 0.75)
           and b_hov_delta['medCtrl'] == 0,
           'moving pointer from Kick 17 onto Bass 17 restores Kick 17 hairline (0 px diff) and hides Bass 17 hairline',
           {'spy': spy_bh, 'kickRestored': k_restored, 'bassDelta': b_hov_delta})

        # Move to empty arrangement space -> hovC clears, both hairlines return
        move_and_settle(pg, empty_x, empty_y)
        b_after_empty = J(R, f"{SAMPLE_CLIP_CURVE_JS}({bi}, {bci}, 'cut', false)")
        spy_empty = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")
        b_restored_empty = compare_curve(b_unhov, b_after_empty)
        ok(spy_empty['hovC'] is None
           and len(spy_empty['seen'][k_cid]['strokes']) == 2
           and len(spy_empty['seen'][b_cid]['strokes']) == 2
           and b_restored_empty['maxCurve'] == 0,
           'moving pointer to empty arrangement space clears hovC and restores folded automation on both clips',
           {'spy': spy_empty, 'bassRestored': b_restored_empty})

        # Hover Kick 17, then leave #arr onto #fx/#tr (pointerleave) -> hovC clears, hairline returns
        move_and_settle(pg, k_pt['cx'], k_pt['cy'])
        hov_before_leave = J(R, "hovC")
        move_and_settle(pg, out_x, out_y)
        k_after_leave = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        spy_leave = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")
        k_restored_leave = compare_curve(k_unhov, k_after_leave)
        ok(hov_before_leave == k_cid and spy_leave['hovC'] is None
           and len(spy_leave['seen'][k_cid]['strokes']) == 2
           and k_restored_leave['maxCurve'] == 0,
           'leaving #arr (pointerleave) clears hovC and restores Kick 17 folded automation',
           {'before': hov_before_leave, 'after': spy_leave['hovC'], 'kickRestored': k_restored_leave})

        # =====================================================================
        # 6. Selection vs hover independence (selC alone does NOT hide hairlines)
        # =====================================================================
        R(f"selClear(); selC = {json.dumps(k_cid)}; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)
        spy_sel_unhov = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid])})")
        k_sel_unhov = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")

        move_and_settle(pg, k_pt['cx'], k_pt['cy'])
        spy_sel_hov = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid])})")
        k_sel_hov = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        R("UI.dah = false; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)
        k_sel_hov_optout = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        R("delete UI.dah; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)

        move_and_settle(pg, out_x, out_y)
        sel_after_leave = J(R, "({ selC, hovC })")
        k_sel_restored = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
        R("selClear(); selC = null; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)

        sel_delta = compare_curve(k_sel_hov_optout, k_sel_hov)
        sel_back = compare_curve(k_sel_unhov, k_sel_restored)
        ok(spy_sel_unhov['hovC'] is None
           and len(spy_sel_unhov['seen'][k_cid]['strokes']) == 2
           and spy_sel_hov['hovC'] == k_cid
           and len(spy_sel_hov['seen'][k_cid]['strokes']) == 0
           and sel_delta['hits25'] >= int(sel_delta['n'] * 0.75)
           and sel_after_leave == {'selC': k_cid, 'hovC': None}
           and sel_back['maxCurve'] == 0,
           'selecting a clip alone keeps folded automation visible; hovering hides it and leaving restores it while keeping selC',
           {'selDelta': sel_delta, 'selBack': sel_back, 'after': sel_after_leave})

        # =====================================================================
        # 7. Real mouse hover with UI.dah = false persists across pointer moves
        # =====================================================================
        R("UI.dah = false; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)
        move_and_settle(pg, k_pt['cx'], k_pt['cy'])
        spy_real_optout = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid])})")
        move_and_settle(pg, out_x, out_y)
        R("delete UI.dah; UVT.force = 1; drawArr(); 0")
        pg.evaluate(WAIT_FRAME)
        ok(spy_real_optout['hovC'] == k_cid and spy_real_optout['dah'] is False
           and len(spy_real_optout['seen'][k_cid]['strokes']) == 2,
           'real mouse hover with UI.dah = false keeps folded automation drawn over the hovered clip',
           spy_real_optout)

        # =====================================================================
        # 8. Audio clip with folded clip envelope + track-level S.pauto
        # =====================================================================
        aud_setup = J(R, f"""(() => {{
          ensureCtx();
          const sr = ctx.sampleRate || 44100;
          const len = Math.floor(sr * 4);
          const buf = ctx.createBuffer(1, len, sr);
          const ch = buf.getChannelData(0);
          for (let i = 0; i < len; i++) ch[i] = 0.92 * Math.sin(2 * Math.PI * 220 * i / sr);
          const bid = 'dah_aud_buf';
          BUFS.set(bid, {{ buf, peaks: peaks(buf) }});
          const tid = 'dah_aud_trk';
          const cid = 'dah_aud_clip';
          const pid = 't:' + tid + ':vol';
          const trk = {{
            id: tid, name: 'DAH Audio', kind: 'audio', color: '#3b82f6',
            vol: 0, pan: 0, mute: false, solo: false, lanes: [], fx: [], sends: [],
            clips: [{{
              id: cid, name: 'DAH Wave', start: {k_start}, len: 32, off: 0,
              buf: bid, gain: 0, fi: 0, fo: 0,
              env: {{ vol: [{{ b: 0, v: 0.25 }}, {{ b: 16, v: 0.78 }}, {{ b: 32, v: 0.3 }}] }},
              envOff: {{}},
            }}],
          }};
          S.tracks.unshift(trk);
          S.pauto = S.pauto || {{}};
          S.pauto[pid] = [{{ b: {k_start}, v: 0.8 }}, {{ b: {k_start + 16}, v: 0.22 }}, {{ b: {k_start + 32}, v: 0.72 }}];
          delete S.pautoOff;
          V.y = 0;
          clampV();
          layoutRows();
          renderHeaders();
          CLC.clear();
          UVT.force = 1;
          drawArr();
          const lgq = typeof lgqTarget === 'function' ? lgqTarget(trk.clips[0]) : 1;
          return {{ tid, cid, bid, pid, lgq }};
        }})()""")
        pg.evaluate(WAIT_FRAME)

        try:
            a_cid = aud_setup['cid']
            a_pid = aud_setup['pid']
            a_pt = J(R, f"{CLIP_CLIENT_PT_JS}(0, 0, 0.5, 0.5)")
            move_and_settle(pg, out_x, out_y)
            spy_a_idle = J(R, f"{SPY_DRAW_JS}({json.dumps([a_cid])})")
            a_vol_idle = J(R, f"{SAMPLE_CLIP_CURVE_JS}(0, 0, 'vol', false)")

            move_and_settle(pg, a_pt['cx'], a_pt['cy'])
            spy_a_hov = J(R, f"{SPY_DRAW_JS}({json.dumps([a_cid])})")
            a_vol_hov = J(R, f"{SAMPLE_CLIP_CURVE_JS}(0, 0, 'vol', false)")
            a_pa_hov = J(R, f"{SAMPLE_CLIP_CURVE_JS}(0, 0, {json.dumps(a_pid)}, true)")

            R("UI.dah = false; UVT.force = 1; drawArr(); 0")
            pg.evaluate(WAIT_FRAME)
            a_vol_opt = J(R, f"{SAMPLE_CLIP_CURVE_JS}(0, 0, 'vol', false)")
            a_pa_opt = J(R, f"{SAMPLE_CLIP_CURVE_JS}(0, 0, {json.dumps(a_pid)}, true)")
            R("delete UI.dah; UVT.force = 1; drawArr(); 0")
            pg.evaluate(WAIT_FRAME)

            move_and_settle(pg, out_x, out_y)
            a_vol_back = J(R, f"{SAMPLE_CLIP_CURVE_JS}(0, 0, 'vol', false)")

            a_vol_delta = compare_curve(a_vol_opt, a_vol_hov)
            a_pa_delta = compare_curve(a_pa_opt, a_pa_hov)
            a_vol_restored = compare_curve(a_vol_idle, a_vol_back)
            ok(a_pt['hitCid'] == a_cid
               and len(spy_a_idle['seen'][a_cid]['strokes']) == 4
               and spy_a_hov['hovC'] == a_cid
               and len(spy_a_hov['seen'][a_cid]['strokes']) == 0
               and a_vol_delta['n'] >= 8 and a_vol_delta['hits25'] >= int(a_vol_delta['n'] * 0.7)
               and a_pa_delta['n'] >= 8 and a_pa_delta['hits25'] >= int(a_pa_delta['n'] * 0.7)
               and a_vol_restored['maxCurve'] == 0,
               'audio clip: hovering hides both folded clip envelope and track-level S.pauto hairlines, leaving restores them',
               {'idleN': len(spy_a_idle['seen'][a_cid]['strokes']), 'hovN': len(spy_a_hov['seen'][a_cid]['strokes']),
                'volDelta': a_vol_delta, 'paDelta': a_pa_delta, 'restored': a_vol_restored})
        finally:
            R(f"""(() => {{
              const idx = S.tracks.findIndex(t => t.id === {json.dumps(aud_setup['tid'])});
              if (idx >= 0) S.tracks.splice(idx, 1);
              BUFS.delete({json.dumps(aud_setup['bid'])});
              if (S.pauto) delete S.pauto[{json.dumps(aud_setup['pid'])}];
              hovC = null;
              clampV();
              layoutRows();
              renderHeaders();
              CLC.clear();
              UVT.force = 1;
              drawArr();
              return 0;
            }})()""")
            pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 9. All drawClipC rendering paths honour task DAH
        #    (CLC cache purity, clipped-left G.x < X0+0.5, UV.hold, GVZ.on)
        # =====================================================================
        paths_res = J(R, f"""(() => {{
          const kt = S.tracks[{ki}], kc = kt.clips[{kci}];
          const bt = S.tracks[{bi}], bc = bt.clips[{bci}];
          const prevX = V.x, prevHov = hovC, prevHold = UV.hold, prevGvz = GVZ.on, prevPpb = GVZ.ppb;

          const runSpy = () => {{
            const out = {{ k: 0, b: 0 }};
            const _orig = dsAutoOver;
            dsAutoOver = function(g, t, c, G) {{
              if (c && (c.id === kc.id || c.id === bc.id)) {{
                const key = c.id === kc.id ? 'k' : 'b';
                const _st = g.stroke;
                g.stroke = function() {{ out[key]++; return _st.apply(this, arguments); }};
                try {{ return _orig.apply(this, arguments); }}
                finally {{ g.stroke = _st; }}
              }}
              return _orig.apply(this, arguments);
            }};
            try {{ UVT.force = 1; drawArr(); }}
            finally {{ dsAutoOver = _orig; }}
            return out;
          }};

          try {{
            // (a) Cached CLC path + verify CLC canvas never bakes hairlines
            V.x = {max(0, k_start - 4)};
            clampV(); layoutRows();
            CLC.clear();
            hovC = null;
            const cachedIdle = runSpy();
            const hasCache = CLC.has(kc.id);
            const ce = CLC.get(kc.id);
            const cacheBefore = ce ? Array.from(ce.cv.getContext('2d').getImageData(0, 0, Math.min(40, ce.cv.width), Math.min(40, ce.cv.height)).data) : [];
            hovC = kc.id;
            const cachedHov = runSpy();
            const G0 = clipGeom({ki}, kc);

            // (b) Clipped-left uncached path: scroll so G.x < X0 + 0.5
            V.x = kc.start + 6;
            clampV(); layoutRows();
            const GLeft = clipGeom({ki}, kc);
            hovC = kc.id;
            const leftHov = runSpy();
            hovC = null;
            const leftIdle = runSpy();

            // (c) UV.hold pinch/zoom hold path (requires cached CLC with uvw/uvd)
            V.x = {max(0, k_start - 4)};
            clampV(); layoutRows();
            hovC = null;
            UV.hold = false;
            GVZ.on = false;
            UVT.force = 1; drawArr();
            const holdReady = !!(CLC.get(kc.id) && CLC.get(kc.id).uvw);
            UV.hold = true;
            hovC = kc.id;
            const holdHov = runSpy();
            hovC = null;
            const holdIdle = runSpy();
            UV.hold = false;

            // (d) GVZ.on zoom path (drawArr computes GVZ.on from GVZ.t < 160ms; call drawClipC directly with GVZ.on=true)
            const tmp = document.createElement('canvas');
            tmp.width = 1600; tmp.height = 600;
            const tg = tmp.getContext('2d');
            GVZ.on = true;
            const GZ = clipGeom({ki}, kc);
            const GZB = clipGeom({bi}, bc);
            const countDirect = (t, c, G) => {{
              let n = 0;
              const _orig = dsAutoOver;
              dsAutoOver = function(g) {{
                const _st = g.stroke;
                g.stroke = function() {{ n++; return _st.apply(this, arguments); }};
                try {{ return _orig.apply(this, arguments); }}
                finally {{ g.stroke = _st; }}
              }};
              try {{ drawClipC(tg, t, c, G, 600); }}
              finally {{ dsAutoOver = _orig; }}
              return n;
            }};
            hovC = kc.id;
            const gvzK = countDirect(kt, kc, GZ);
            const gvzB = countDirect(bt, bc, GZB);
            hovC = null;
            const gvzKIdle = countDirect(kt, kc, GZ);
            GVZ.on = false;

            return {{
              hasCache, cacheSampleLen: cacheBefore.length,
              cachedOk: G0.x >= X0 + 0.5,
              cachedIdle, cachedHov,
              leftClipped: GLeft.x < X0 + 0.5,
              leftHov, leftIdle,
              holdReady, holdHov, holdIdle,
              gvzK, gvzB, gvzKIdle,
            }};
          }} finally {{
            V.x = prevX;
            hovC = prevHov;
            UV.hold = prevHold;
            GVZ.on = prevGvz;
            GVZ.ppb = prevPpb;
            clampV(); layoutRows();
            UVT.force = 1; drawArr();
          }}
        }})()""")
        ok(paths_res['hasCache'] and paths_res['cachedOk']
           and paths_res['cachedIdle'] == {'k': 2, 'b': 2}
           and paths_res['cachedHov'] == {'k': 0, 'b': 2}
           and paths_res['leftClipped']
           and paths_res['leftHov'] == {'k': 0, 'b': 2}
           and paths_res['leftIdle'] == {'k': 2, 'b': 2}
           and paths_res['holdReady']
           and paths_res['holdHov'] == {'k': 0, 'b': 2}
           and paths_res['holdIdle'] == {'k': 2, 'b': 2}
           and paths_res['gvzK'] == 0 and paths_res['gvzB'] == 2 and paths_res['gvzKIdle'] == 2,
           'all drawClipC paths (CLC cache, clipped-left, UV.hold, GVZ.on) honour task DAH hover hide',
           paths_res)

        # =====================================================================
        # 10. Zero extra loops / idle stability while hovering a clip
        # =====================================================================
        move_and_settle(pg, k_pt['cx'], k_pt['cy'])
        R(r"""(() => {
          window.__dahIdleN = 0;
          window.__dahOrigDraw = drawArr;
          drawArr = function(ph) {
            if (!ph) window.__dahIdleN++;
            return window.__dahOrigDraw.apply(this, arguments);
          };
          return 0;
        })()""")
        pg.wait_for_timeout(350)
        idle_draws = J(R, r"""(() => {
          const n = window.__dahIdleN;
          if (window.__dahOrigDraw) { drawArr = window.__dahOrigDraw; delete window.__dahOrigDraw; }
          delete window.__dahIdleN;
          return { n, hovC };
        })()""")
        move_and_settle(pg, out_x, out_y)
        ok(idle_draws['hovC'] == k_cid and idle_draws['n'] == 0,
           'hovering a clip starts no animation loop or idle drawArr redraws (0 full redraws over 350 ms)',
           idle_draws)

        # =====================================================================
        # 11. 90% scale (ZOOM=0.9), UI.tracksRight = true, Light perf mode, Light theme
        # =====================================================================
        def check_mode_hover(label):
            out_pt = J(R, r"""(() => {
              const outEl = document.getElementById('fx') || document.getElementById('tr');
              const or = outEl ? outEl.getBoundingClientRect() : null;
              return or ? { cx: or.left + Math.min(40, or.width * 0.5), cy: or.top + Math.min(20, or.height * 0.5) } : { cx: 10, cy: 980 };
            })()""")
            move_and_settle(pg, out_pt['cx'], out_pt['cy'])
            pt = J(R, f"{CLIP_CLIENT_PT_JS}({ki}, {kci}, 0.5, 0.5)")
            u_snap = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
            move_and_settle(pg, pt['cx'], pt['cy'])
            h_snap = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
            h_spy = J(R, f"{SPY_DRAW_JS}({json.dumps([k_cid, b_cid])})")
            R("UI.dah = false; UVT.force = 1; drawArr(); 0")
            pg.evaluate(WAIT_FRAME)
            o_snap = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
            R("delete UI.dah; UVT.force = 1; drawArr(); 0")
            pg.evaluate(WAIT_FRAME)
            move_and_settle(pg, out_pt['cx'], out_pt['cy'])
            r_snap = J(R, f"{SAMPLE_CLIP_CURVE_JS}({ki}, {kci}, 'cut', false)")
            d_hov = compare_curve(o_snap, h_snap)
            d_back = compare_curve(u_snap, r_snap)
            ok(pt['hitCid'] == k_cid
               and h_snap['hovC'] == k_cid
               and len(h_spy['seen'][k_cid]['strokes']) == 0
               and len(h_spy['seen'][b_cid]['strokes']) == 2
               and d_hov['n'] >= 8 and d_hov['hits25'] >= int(d_hov['n'] * 0.7) and d_hov['medCtrl'] <= 2
               and d_back['maxCurve'] == 0,
               f'{label}: real mouse hover hides Kick 17 folded automation cleanly and leave restores it',
               {'pt': pt['hitCid'], 'hovDelta': d_hov, 'backDelta': d_back})

        # 90% interface scale
        R("UI.scale = 90; applyScale(); 0")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)
        check_mode_hover('90% scale (ZOOM=0.9)')
        R("UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)

        # UI.tracksRight = true
        R("UI.tracksRight = true; applyLayout(); UVT.force = 1; drawArr(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        check_mode_hover('UI.tracksRight = true')
        R("UI.tracksRight = false; applyLayout(); UVT.force = 1; drawArr(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        # Light performance mode (body.lite)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        check_mode_hover('Light performance mode (body.lite)')
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dahPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            pg.evaluate(WAIT_FRAME)
            check_mode_hover('Light theme (tm-light)')
            R("if (window.__dahPrevTm && window.__dahPrevTm.id) lfTmPick(window.__dahPrevTm.id, window.__dahPrevTm.mode || 'dark'); delete window.__dahPrevTm; 0")
            pg.wait_for_timeout(200)

        # =====================================================================
        # 12. Clean restoration & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const sv = window.__dahSave;
          if (sv) {
            UI.scale = sv.scale;
            UI.tracksRight = sv.tracksRight;
            if (sv.dah === undefined) delete UI.dah; else UI.dah = sv.dah;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            applyScale();
            applyLayout();
            V.ppb = sv.ppb;
            V.x = sv.x;
            V.y = sv.y;
            V.th = sv.th;
            clampV();
            hovC = null;
            selClear();
            selC = null;
            for (const t of S.tracks) t.lanes = [];
            delete S.acol;
            renderHeaders();
            CLC.clear();
            dirty = true;
            delete window.__dahSave;
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(len(logs) == 0, 'zero console errors/warnings and zero page errors', logs[:5])
    finally:
        if ctx:
            ctx.close()
        b.close()

print(f"{N[0]} checks, {len(FAIL)} failed", flush=True)
sys.exit(1 if FAIL else 0)
