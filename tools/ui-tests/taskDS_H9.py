#!/usr/bin/env python3
# for: task GEM-28
# target: task DS H9 (lane A, heavy list H9 — automation shown over clips: on-clip envShow & hit zone removed, closed-lane 1 px hairlines with dark halo over clips via dsAutoOver, per-automation colours in S.acol via dsAutoCol/dsAutoPick, clip menu & Envelopes window toggle lanes, v0.439)
"""Task DS H9 (lane A, heavy list H9 — automation shown over clips):
   - Presence & Fractals baseline:
     * dsAutoCol, dsAutoPick, dsAutoIds, dsAutoOver, DSACP, ENVCOL, ENVK, drawClipC, drawClip,
       drawLanes, laneInfo, laneMenu, envItems, openEnvEditor, arrHit, CLC, autoAllToggle exist.
     * Fractals demo loads Kick (track 1) and Bass (track 2) with Kick 17 / Bass 17 cutoff envelopes
       and closed lanes.
   - Per-automation colour model (S.acol, dsAutoCol, DSACP):
     * Fixed four envelopes keep ENVCOL (#ffe08a, #8fe3ff, #b583ff, #ff9a8a) without polluting S.acol.
     * Recorded parameter keys ('p:...') auto-assign sequential DSACP[(4 + n) % len] colours into S.acol
       and return the exact same colour on repeat calls.
     * Overrides in S.acol[k] take priority for both fixed and parameter keys and reflect in laneInfo(k).col.
   - Direct dsAutoOver canvas 2D contract & guard rails (mock context spy):
     * Clips to (G.x + 1, G.by + 1, G.w - 2, G.y + G.h - G.by - 2) with lineJoin === 'round'.
     * Draws all pass-0 dark halos (rgba(0,0,0,.4), lineWidth 2.4) before all pass-1 coloured hairlines
       (dsAutoCol(k), lineWidth 1) across both clip envelopes and track-owned S.pauto curves.
     * Guard rails: skips when t.lanes.length > 0, G.bh < 16, G.w < 6, c.envOff[k], aqoOff(id), or empty.
   - On-clip envShow drawing & hit zones removed (hairlines are view-only):
     * Setting c.envShow = 'cut' neither draws yellow/purple on-clip automation inside drawClip nor creates
       'envpt'/'envline' hit zones in arrHit (returns zone === 'move' right on the hairline & knot points).
   - Fractals demo on #arr (Test step 1):
     * With lanes closed (and after #bAut right-click autoAllToggle('hide')), Kick 17 and Bass 17 render
       purple (#b583ff) cutoff hairlines over their clips via dsAutoOver after CLC drawImage (hairlines are
       not baked into CLC cache; cache key stays stable when S.acol changes).
     * Real #arr pixel readback along Kick 17 and Bass 17 cutoff trajectories confirms visible purple
       hairlines on the curve and zero delta off-curve; zero dsAutoOver calls per frame while idle.
   - Opening a lane hides hairlines on that track & enables lane editing (Test step 2):
     * Right-click Kick's .lnb -> laneMenu opens -> clicking Volume opens Kick's vol lane (.lhd[data-ek="vol"]).
     * Kick's on-clip hairlines disappear (both spy and #arr pixel readback), while Bass (lanes closed) keeps
       its purple cutoff hairlines.
     * Real pointer click inside Kick's Volume lane over Kick 17 adds a volume point and draws the lane.
     * Right-click Kick's .lnb -> Show > None closes Kick's lanes; Kick 17 now shows both vol (#ffe08a) and
       cut (#b583ff) hairlines.
   - Lane header colour dot (.evd) updates lane & clip hairlines (Test step 3):
     * Clicking .lhd[data-ek="cut"] .evd opens dsAutoPick('cut') (<input type="color"> initialised to #b583ff).
     * Picking #00ff88 updates S.acol.cut, dsAutoCol('cut'), laneInfo('cut').col, and .lhd --ec, removes
       the input on 'change', persists in JSON(S), and turns Kick 17 & Bass 17 clip hairlines bright green
       on #arr (verified by real pixel readback).
   - Clip menu & Envelopes window toggle lanes instead of envShow (Test step 4):
     * envItems(c) drops 'Clear shown envelope' and uses dsAutoCol(k) dots & track-lane check state.
     * Real right-click on Kick 17 -> Show envelope -> Envelope: Filter cutoff opens Kick's cut lane without
       setting c.envShow; clicking it again closes the lane.
     * Envelopes window (#envWin) has zero [data-eo="show"] eye buttons, uses dsAutoCol(k) on .evr rows,
       and toggles track lanes via [data-eo="lane"].
   - Recorded parameter automation (S.pauto) hairlines & aqoOff suppression.
   - 90% interface scale (ZOOM=0.9), Light performance mode (body.lite), Light theme (tm-light), and zero
     console/page errors.
   python3 tools/ui-tests/taskDS_H9.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function dsAutoOver(' not in SRC or 'function dsAutoCol(' not in SRC:
    print('DS H9 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsh9i')){"
    "sessionStorage.setItem('dsh9i','1');"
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


# Colour model contract: fixed ENVCOL, auto-assigned DSACP for p: keys, and S.acol overrides
COLOUR_MODEL_JS = r"""(() => {
  const prevAcol = S.acol ? JSON.parse(JSON.stringify(S.acol)) : null;
  try {
    S.acol = {};
    const fixed = {};
    for (const k of ENVK) fixed[k] = dsAutoCol(k);
    const fixedPolluted = Object.keys(S.acol).length;

    const p1 = dsAutoCol('p:t:demo:paramA');
    const p2 = dsAutoCol('p:t:demo:paramB');
    const p3 = dsAutoCol('p:t:demo:paramC');
    const p1Again = dsAutoCol('p:t:demo:paramA');
    const savedKeys = Object.keys(S.acol).sort();

    S.acol.cut = '#00ff88';
    const cutOverride = dsAutoCol('cut');
    const cutLaneCol = laneInfo('cut').col;
    delete S.acol.cut;
    const cutRestored = dsAutoCol('cut');

    return {
      fixed,
      envcol: Object.assign({}, ENVCOL),
      fixedPolluted,
      dsacp4: DSACP[4],
      dsacp5: DSACP[5],
      dsacp6: DSACP[6],
      p1, p2, p3, p1Again,
      savedKeys,
      cutOverride,
      cutLaneCol,
      cutRestored,
    };
  } finally {
    if (prevAcol) S.acol = prevAcol;
    else delete S.acol;
  }
})()"""


# Direct dsAutoOver canvas 2D spy: pass order, halo/hairline styles, clip rect, S.pauto, guard rails
DIRECT_DSAUTOOVER_JS = r"""(() => {
  const prevAcol = S.acol ? JSON.parse(JSON.stringify(S.acol)) : null;
  const prevPauto = S.pauto ? JSON.parse(JSON.stringify(S.pauto)) : null;
  const prevPautoOff = S.pautoOff ? JSON.parse(JSON.stringify(S.pautoOff)) : null;
  const prevPpb = V.ppb;
  const t = S.tracks[1];
  const prevLanes = t.lanes ? t.lanes.slice() : null;

  const makeMock = () => {
    const strokes = [];
    const clips = [];
    let curPath = [];
    let saved = 0;
    const g = {
      strokeStyle: '',
      lineWidth: 0,
      lineJoin: '',
      save() { saved++; },
      restore() { saved--; },
      beginPath() { curPath = []; },
      rect(x, y, w, h) { curPath.push(['rect', x, y, w, h]); },
      clip() { clips.push(curPath.slice()); },
      moveTo(x, y) { curPath.push(['M', +x.toFixed(2), +y.toFixed(2)]); },
      lineTo(x, y) { curPath.push(['L', +x.toFixed(2), +y.toFixed(2)]); },
      stroke() {
        strokes.push({
          style: this.strokeStyle,
          lw: this.lineWidth,
          join: this.lineJoin,
          pts: curPath.slice(),
        });
      },
    };
    return { g, strokes, clips, balance: () => saved };
  };

  try {
    V.ppb = 10;
    S.acol = {};
    t.lanes = [];
    const pid = 't:' + t.id + ':vol';
    S.pauto = { [pid]: [{ b: 64, v: 0.2 }, { b: 96, v: 0.9 }] };
    delete S.pautoOff;
    delete t._dsAo;

    const c = {
      start: 64,
      len: 32,
      env: {
        vol: [{ b: 0, v: 0.8 }, { b: 32, v: 0.3 }],
        cut: [{ b: 0, v: 0.5 }, { b: 16, v: 0.65 }, { b: 32, v: 0.8 }],
      },
      envOff: {},
    };
    const G = { x: 200, y: 100, w: 320, h: 64, top: 14, by: 114, bh: 50 };

    // 1. Multi-curve: 2 clip envelopes + 1 track-owned S.pauto -> 3 halos then 3 hairlines
    const mMulti = makeMock();
    dsAutoOver(mMulti.g, t, c, G);

    // 2. Disabled clip envelope (envOff.cut = true) + disabled pauto (aqoOff = true) -> only vol left
    c.envOff = { cut: true };
    S.pautoOff = { [pid]: 1 };
    delete t._dsAo;
    const mOff = makeMock();
    dsAutoOver(mOff.g, t, c, G);

    // 3. Guard: open lane suppresses all hairlines
    c.envOff = {};
    delete S.pautoOff;
    delete t._dsAo;
    t.lanes = ['vol'];
    const mLaneOpen = makeMock();
    dsAutoOver(mLaneOpen.g, t, c, G);

    // 4. Guard: G.bh < 16 suppresses hairlines
    t.lanes = [];
    const mShort = makeMock();
    dsAutoOver(mShort.g, t, c, { ...G, bh: 15, h: 29 });

    // 5. Guard: G.w < 6 suppresses hairlines
    const mNarrow = makeMock();
    dsAutoOver(mNarrow.g, t, c, { ...G, w: 5 });

    // 6. Guard: clip with no envelopes & no S.pauto emits zero strokes
    S.pauto = {};
    delete t._dsAo;
    const mEmpty = makeMock();
    dsAutoOver(mEmpty.g, t, { start: 64, len: 32, env: {} }, G);

    const pCol = dsAutoCol('p:' + pid);
    return {
      multi: {
        n: mMulti.strokes.length,
        styles: mMulti.strokes.map(s => s.style),
        lws: mMulti.strokes.map(s => s.lw),
        joins: mMulti.strokes.map(s => s.join),
        clip: mMulti.clips[0] && mMulti.clips[0][0],
        bal: mMulti.balance(),
        cutFirstY: mMulti.strokes[4] && mMulti.strokes[4].pts[0] && mMulti.strokes[4].pts[0][2],
        cutLastY: mMulti.strokes[4] && mMulti.strokes[4].pts[mMulti.strokes[4].pts.length - 1][2],
        pFirstY: mMulti.strokes[5] && mMulti.strokes[5].pts[0] && mMulti.strokes[5].pts[0][2],
        pLastY: mMulti.strokes[5] && mMulti.strokes[5].pts[mMulti.strokes[5].pts.length - 1][2],
        expCut0: +envY(G, 0.5).toFixed(2),
        expCut1: +envY(G, 0.8).toFixed(2),
        expP0: +envY(G, 0.2).toFixed(2),
        expP1: +envY(G, 0.9).toFixed(2),
        pCol,
      },
      off: {
        n: mOff.strokes.length,
        styles: mOff.strokes.map(s => s.style),
      },
      guards: {
        laneOpen: mLaneOpen.strokes.length,
        short: mShort.strokes.length,
        narrow: mNarrow.strokes.length,
        empty: mEmpty.strokes.length,
      },
    };
  } finally {
    V.ppb = prevPpb;
    if (prevAcol) S.acol = prevAcol; else delete S.acol;
    if (prevPauto) S.pauto = prevPauto; else delete S.pauto;
    if (prevPautoOff) S.pautoOff = prevPautoOff; else delete S.pautoOff;
    if (prevLanes) t.lanes = prevLanes; else delete t.lanes;
    delete t._dsAo;
  }
})()"""


# Verify drawClip does not paint envShow and arrHit never returns envpt/envline
NO_ONCLIP_JS = r"""((ti, ci) => {
  const t = S.tracks[ti];
  const c = t.clips[ci];
  const prevShow = c.envShow;
  const prevLanes = t.lanes ? t.lanes.slice() : null;
  try {
    t.lanes = [];
    V.x = Math.max(0, c.start - 4);
    V.ppb = 10;
    V.th = 68;
    V.y = 0;
    clampV();
    layoutRows();
    const G = clipGeom(ti, c);

    // 1. Spy on drawClip with c.envShow = 'cut'
    c.envShow = 'cut';
    const strokes = [];
    const arcs = [];
    const origCanvas = document.createElement('canvas');
    origCanvas.width = 600;
    origCanvas.height = 120;
    const g = origCanvas.getContext('2d');
    const _st = g.stroke.bind(g);
    const _ar = g.arc.bind(g);
    g.stroke = function() {
      strokes.push({ style: String(g.strokeStyle).toLowerCase(), lw: g.lineWidth });
      return _st();
    };
    g.arc = function(x, y, r) {
      arcs.push({ x, y, r, fill: String(g.fillStyle).toLowerCase() });
      return _ar.apply(this, arguments);
    };
    drawClip(g, t, c, { ...G, x: 10, y: 10, by: 10 + G.top }, 600);

    // 2. Check arrHit right on the cutoff curve midpoint AND on knot point #2
    const pts = c.env.cut;
    const midB = 16;
    const midX = G.x + midB * V.ppb;
    const midY = envY(G, envAt(pts, midB, ENVDEF.cut));
    const knot = pts[2];
    const knotX = G.x + knot.b * V.ppb;
    const knotY = envY(G, knot.v);

    const hMidShow = arrHit(midX, midY);
    const hKnotShow = arrHit(knotX, knotY);
    c.envShow = null;
    const hMidNull = arrHit(midX, midY);
    const hKnotNull = arrHit(knotX, knotY);

    return {
      envStrokeInDrawClip: strokes.filter(s => s.style === '#b583ff' || s.style === '#ffe08a').length,
      envArcsInDrawClip: arcs.length,
      hMidShow: hMidShow && { cid: hMidShow.c && hMidShow.c.id, zone: hMidShow.zone },
      hKnotShow: hKnotShow && { cid: hKnotShow.c && hKnotShow.c.id, zone: hKnotShow.zone },
      hMidNull: hMidNull && { cid: hMidNull.c && hMidNull.c.id, zone: hMidNull.zone },
      hKnotNull: hKnotNull && { cid: hKnotNull.c && hKnotNull.c.id, zone: hKnotNull.zone },
      wantCid: c.id,
    };
  } finally {
    c.envShow = prevShow;
    if (prevLanes) t.lanes = prevLanes; else delete t.lanes;
  }
})"""


# Capture #arr pixels along a clip's cutoff curve (and an off-curve control row) at odd beats
SAMPLE_CURVE_JS = r"""((ti, ci, k) => {
  const t = S.tracks[ti];
  const c = t.clips[ci];
  const pts = c && c.env && c.env[k];
  if (!t || !c || !pts || !pts.length) return { err: 'missing clip/env' };

  selClear();
  hovC = null;
  pos = 0;
  layoutRows();
  UVT.force = 1;
  drawArr();

  const d = (window.devicePixelRatio || 1) * ZOOM;
  const G = clipGeom(ti, c);
  const g2 = arr.getContext('2d');
  const W = arr.width;
  const H = arr.height;
  const samples = [];
  for (let b = 3; b <= c.len - 3; b += 2) {
    const xCss = G.x + b * V.ppb;
    const yCss = envY(G, envAt(pts, b, ENVDEF[k]));
    const ctrlYCss = yCss > G.by + G.bh * 0.5 ? G.by + 5 : G.by + G.bh - 5;
    const xp = Math.round(xCss * d);
    const yp = Math.round(yCss * d);
    const cp = Math.round(ctrlYCss * d);
    if (xp < 2 || xp >= W - 2 || yp < 3 || yp >= H - 3 || cp < 2 || cp >= H - 2) continue;
    if (Math.abs(cp - yp) < Math.max(6, Math.round(7 * d))) continue;
    const band = [];
    for (let dy = -2; dy <= 2; dy++) {
      const p = g2.getImageData(xp, yp + dy, 1, 1).data;
      band.push([p[0], p[1], p[2]]);
    }
    const ctrl = g2.getImageData(xp, cp, 1, 1).data;
    samples.push({ b, xp, yp, band, ctrl: [ctrl[0], ctrl[1], ctrl[2]] });
  }
  return { count: samples.length, d, G: { x: G.x, y: G.y, w: G.w, h: G.h, by: G.by, bh: G.bh }, samples };
})"""


def compare_curve(on_snap, off_snap):
    """Compare two SAMPLE_CURVE_JS snapshots column-by-column."""
    n = min(len(on_snap['samples']), len(off_snap['samples']))
    curve_diffs = []
    ctrl_diffs = []
    dr_list = []
    dg_list = []
    db_list = []
    for i in range(n):
        sa = on_snap['samples'][i]
        sb = off_snap['samples'][i]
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
        ca = sa['ctrl']
        cb = sb['ctrl']
        ctrl_diffs.append(abs(ca[0] - cb[0]) + abs(ca[1] - cb[1]) + abs(ca[2] - cb[2]))
    curve_diffs_sorted = sorted(curve_diffs)
    ctrl_diffs_sorted = sorted(ctrl_diffs)
    return {
        'n': n,
        'hits25': sum(1 for x in curve_diffs if x >= 25),
        'medCurve': curve_diffs_sorted[n // 2] if n else 0,
        'maxCurve': max(curve_diffs) if n else 0,
        'medCtrl': ctrl_diffs_sorted[n // 2] if n else 0,
        'avgDR': round(sum(dr_list) / n, 1) if n else 0,
        'avgDG': round(sum(dg_list) / n, 1) if n else 0,
        'avgDB': round(sum(db_list) / n, 1) if n else 0,
    }


with sync_playwright() as p:
    b = p.chromium.launch(args=ARGS)
    ctx = None
    try:
        ctx, pg, R, logs = open_ctx(b, dpr=1)

        # Save baseline view/UI state for clean restoration
        R(r"""(() => {
          window.__dsh9Save = {
            scale: UI.scale,
            pm: UI.pm,
            liteMan: UI.liteMan,
            ppb: V.ppb,
            x: V.x,
            y: V.y,
            th: V.th,
          };
          UI.scale = 100;
          applyScale();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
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
          const anyLanes = S.tracks.some(t => t.lanes && t.lanes.length > 0);
          return {
            hasFns: typeof dsAutoCol === 'function'
              && typeof dsAutoPick === 'function'
              && typeof dsAutoIds === 'function'
              && typeof dsAutoOver === 'function'
              && Array.isArray(DSACP) && DSACP.length >= 8
              && typeof ENVCOL === 'object'
              && Array.isArray(ENVK)
              && typeof drawClipC === 'function'
              && typeof drawClip === 'function'
              && typeof drawLanes === 'function'
              && typeof laneInfo === 'function'
              && typeof laneMenu === 'function'
              && typeof envItems === 'function'
              && typeof openEnvEditor === 'function'
              && typeof arrHit === 'function'
              && typeof autoAllToggle === 'function'
              && CLC instanceof Map,
            ki, bi, kci, bci,
            kId: kt && kt.id,
            bId: bt && bt.id,
            kClip: kt && kt.clips[kci] && { name: kt.clips[kci].name, start: kt.clips[kci].start, len: kt.clips[kci].len, pts: kt.clips[kci].env.cut.length },
            bClip: bt && bt.clips[bci] && { name: bt.clips[bci].name, start: bt.clips[bci].start, len: bt.clips[bci].len, pts: bt.clips[bci].env.cut.length },
            anyLanes,
          };
        })()""")
        ok(pres['hasFns'] and pres['ki'] >= 0 and pres['bi'] >= 0 and pres['kci'] >= 0 and pres['bci'] >= 0,
           'DS H9 helpers exist and Fractals Kick & Bass clips carry cutoff envelopes',
           pres)

        ki, bi = pres['ki'], pres['bi']
        kci, bci = pres['kci'], pres['bci']
        k_id, b_id = pres['kId'], pres['bId']
        k_start = pres['kClip']['start']

        # =====================================================================
        # 2. Per-automation colour model (S.acol, dsAutoCol, DSACP)
        # =====================================================================
        cm = J(R, COLOUR_MODEL_JS)
        ok(cm['fixed']['vol'] == '#ffe08a' and cm['fixed']['pan'] == '#8fe3ff'
           and cm['fixed']['cut'] == '#b583ff' and cm['fixed']['res'] == '#ff9a8a'
           and cm['fixedPolluted'] == 0
           and cm['p1'] == cm['dsacp4'] and cm['p2'] == cm['dsacp5'] and cm['p3'] == cm['dsacp6']
           and len({cm['p1'], cm['p2'], cm['p3']}) == 3
           and cm['p1Again'] == cm['p1']
           and len(cm['savedKeys']) == 3
           and cm['cutOverride'] == '#00ff88' and cm['cutLaneCol'] == '#00ff88'
           and cm['cutRestored'] == '#b583ff',
           'dsAutoCol keeps ENVCOL defaults, assigns sequential DSACP colours into S.acol for p: keys, and honours overrides',
           cm)

        # =====================================================================
        # 3. Direct dsAutoOver canvas 2D contract & guard rails
        # =====================================================================
        dc = J(R, DIRECT_DSAUTOOVER_JS)
        mu = dc['multi']
        ok(mu['n'] == 6
           and mu['bal'] == 0
           and mu['clip'] == ['rect', 201, 115, 318, 48]
           and all(j == 'round' for j in mu['joins'])
           and mu['styles'][:3] == ['rgba(0,0,0,.4)', 'rgba(0,0,0,.4)', 'rgba(0,0,0,.4)']
           and mu['lws'][:3] == [2.4, 2.4, 2.4]
           and mu['styles'][3:] == ['#ffe08a', '#b583ff', mu['pCol']]
           and mu['lws'][3:] == [1, 1, 1]
           and abs(mu['cutFirstY'] - mu['expCut0']) < 0.05
           and abs(mu['cutLastY'] - mu['expCut1']) < 0.05
           and abs(mu['pFirstY'] - mu['expP0']) < 0.05
           and abs(mu['pLastY'] - mu['expP1']) < 0.05,
           'dsAutoOver clips inside clip body, draws all 2.4 px dark halos before all 1 px coloured hairlines for envelopes and S.pauto',
           mu)
        ok(dc['off']['n'] == 2 and dc['off']['styles'] == ['rgba(0,0,0,.4)', '#ffe08a']
           and dc['guards'] == {'laneOpen': 0, 'short': 0, 'narrow': 0, 'empty': 0},
           'dsAutoOver skips envOff, aqoOff, open lanes, G.bh < 16, G.w < 6, and empty clips',
           {'off': dc['off'], 'guards': dc['guards']})

        # =====================================================================
        # 4. On-clip envShow drawing & hit zones are gone (hairlines view-only)
        # =====================================================================
        noc = J(R, f"{NO_ONCLIP_JS}({ki}, {kci})")
        ok(noc['envStrokeInDrawClip'] == 0 and noc['envArcsInDrawClip'] == 0
           and noc['hMidShow'] == {'cid': noc['wantCid'], 'zone': 'move'}
           and noc['hKnotShow'] == {'cid': noc['wantCid'], 'zone': 'move'}
           and noc['hMidNull'] == {'cid': noc['wantCid'], 'zone': 'move'}
           and noc['hKnotNull'] == {'cid': noc['wantCid'], 'zone': 'move'},
           'on-clip envShow drawing and envpt/envline hit zones are removed (hairlines are view-only)',
           noc)

        # =====================================================================
        # 5. Fractals demo on #arr: close all lanes -> Kick & Bass purple hairlines,
        #    CLC cache purity, real pixel readback, and zero idle redraws (Test step 1)
        # =====================================================================
        # Verify #bAut right-click closes all lanes when a lane is open
        baut_res = J(R, f"""(() => {{
          const t = S.tracks[{ki}];
          t.lanes = ['vol'];
          renderHeaders();
          AUTHID = null; AUTPREV = null;
          const b = document.getElementById('bAut');
          b.dispatchEvent(new MouseEvent('contextmenu', {{ bubbles: true, cancelable: true }}));
          const closedAll = S.tracks.every(q => !q.lanes || !q.lanes.length);
          AUTHID = null; AUTPREV = null;
          return {{ closedAll }};
        }})()""")
        ok(baut_res['closedAll'], 'right-clicking #bAut closes all open automation lanes across tracks', baut_res)

        # Position view on Kick 17 & Bass 17 (start 64, len 32)
        R(f"""(() => {{
          for (const t of S.tracks) t.lanes = [];
          delete S.acol;
          V.x = {k_start - 4};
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

        # Spy on dsAutoOver during drawArr() and verify CLC cache does not depend on S.acol
        spy_frx = J(R, f"""(() => {{
          const kt = S.tracks[{ki}], kc = kt.clips[{kci}];
          const bt = S.tracks[{bi}], bc = bt.clips[{bci}];
          const seen = {{ kick: [], bass: [] }};
          const _orig = dsAutoOver;
          dsAutoOver = function(g, t, c, G) {{
            if (c && (c.id === kc.id || c.id === bc.id)) {{
              const bucket = c.id === kc.id ? seen.kick : seen.bass;
              const _st = g.stroke;
              g.stroke = function() {{
                bucket.push({{ style: String(g.strokeStyle).toLowerCase(), lw: g.lineWidth }});
                return _st.apply(this, arguments);
              }};
              try {{ return _orig.apply(this, arguments); }}
              finally {{ g.stroke = _st; }}
            }}
            return _orig.apply(this, arguments);
          }};
          try {{
            UVT.force = 1;
            drawArr();
            const kEntry1 = CLC.get(kc.id);
            const key1 = kEntry1 ? kEntry1.key : null;
            const cv1 = kEntry1 ? kEntry1.cv : null;
            S.acol = {{ cut: '#00ff88' }};
            UVT.force = 1;
            drawArr();
            const kEntry2 = CLC.get(kc.id);
            const key2 = kEntry2 ? kEntry2.key : null;
            const sameCanvas = !!cv1 && kEntry2 && kEntry2.cv === cv1;
            delete S.acol;
            UVT.force = 1;
            drawArr();
            return {{
              kickFirst2: seen.kick.slice(0, 2),
              bassFirst2: seen.bass.slice(0, 2),
              kickAfterCol: seen.kick.slice(2, 4),
              keyStable: !!key1 && key1 === key2,
              sameCanvas,
            }};
          }} finally {{
            dsAutoOver = _orig;
            delete S.acol;
          }}
        }})()""")
        ok(len(spy_frx['kickFirst2']) == 2
           and spy_frx['kickFirst2'][0]['lw'] == 2.4
           and spy_frx['kickFirst2'][1] == {'style': '#b583ff', 'lw': 1}
           and len(spy_frx['bassFirst2']) == 2
           and spy_frx['bassFirst2'][1] == {'style': '#b583ff', 'lw': 1}
           and spy_frx['kickAfterCol'][1] == {'style': '#00ff88', 'lw': 1}
           and spy_frx['keyStable'] and spy_frx['sameCanvas'],
           'drawArr invokes dsAutoOver with halo + purple hairline on Kick & Bass without baking hairlines into CLC',
           spy_frx)

        # Real #arr pixel readback: purple hairline ON vs envOff OFF on Kick 17 and Bass 17
        k_on = J(R, f"{SAMPLE_CURVE_JS}({ki}, {kci}, 'cut')")
        b_on = J(R, f"{SAMPLE_CURVE_JS}({bi}, {bci}, 'cut')")
        R(f"""(() => {{
          S.tracks[{ki}].clips[{kci}].envOff = {{ cut: true }};
          S.tracks[{bi}].clips[{bci}].envOff = {{ cut: true }};
          return 0;
        }})()""")
        k_off = J(R, f"{SAMPLE_CURVE_JS}({ki}, {kci}, 'cut')")
        b_off = J(R, f"{SAMPLE_CURVE_JS}({bi}, {bci}, 'cut')")
        R(f"""(() => {{
          S.tracks[{ki}].clips[{kci}].envOff = {{}};
          S.tracks[{bi}].clips[{bci}].envOff = {{}};
          UVT.force = 1; drawArr();
          return 0;
        }})()""")
        k_cmp = compare_curve(k_on, k_off)
        b_cmp = compare_curve(b_on, b_off)
        ok(k_cmp['n'] >= 10 and k_cmp['hits25'] >= int(k_cmp['n'] * 0.8) and k_cmp['medCtrl'] <= 2 and k_cmp['avgDB'] > 10
           and b_cmp['n'] >= 10 and b_cmp['hits25'] >= int(b_cmp['n'] * 0.8) and b_cmp['medCtrl'] <= 2 and b_cmp['avgDR'] > 10,
           'real #arr pixel readback shows purple cutoff hairlines along Kick 17 and Bass 17 trajectories with zero off-curve delta',
           {'kick': k_cmp, 'bass': b_cmp})

        # Idle stillness: nothing drawn per frame by dsAutoOver while idle
        R("""(() => {
          dirty = false;
          window.__dsh9Idle = 0;
          window.__dsh9OrigAO = dsAutoOver;
          dsAutoOver = function() { window.__dsh9Idle++; return window.__dsh9OrigAO.apply(this, arguments); };
          return 0;
        })()""")
        pg.wait_for_timeout(280)
        idle_calls = J(R, """(() => {
          const n = window.__dsh9Idle;
          dsAutoOver = window.__dsh9OrigAO;
          delete window.__dsh9OrigAO;
          delete window.__dsh9Idle;
          return n;
        })()""")
        ok(idle_calls == 0, 'dsAutoOver does zero work per frame while idle', idle_calls)

        # =====================================================================
        # 6. Open a lane (right-click track lane button -> Volume): hairlines hide on
        #    Kick, remain on Bass, editing works in lane, Show > None closes (Test step 2)
        # =====================================================================
        lnb = pg.locator(f'#hdrin .hdr[data-id="{k_id}"] .lnb')
        lnb.click(button='right')
        pg.wait_for_timeout(120)
        menu_info = J(R, r"""(() => {
          const m = document.getElementById('ctxm');
          if (!m || m.hidden) return { open: false };
          const head = (m.querySelector('.mh') || {}).textContent || '';
          const btns = [...m.querySelectorAll('button[data-i]')].map(b => ({
            text: ((b.querySelector('.mlab') && b.querySelector('.mlab').firstChild && b.querySelector('.mlab').firstChild.textContent) || b.textContent).trim(),
            icCol: (b.querySelector('.mic span') && b.querySelector('.mic span').style.color) || '',
          }));
          const chips = [...m.querySelectorAll('[data-ci]')].map(c => c.textContent.trim());
          return { open: true, head, btns, chips };
        })()""")
        ok(menu_info['open'] and 'Kick' in menu_info['head']
           and any(x['text'] == 'Volume' and x['icCol'] for x in menu_info['btns'])
           and 'None' in menu_info['chips'],
           'right-clicking track lane button opens laneMenu with coloured envelope icons and Show > None',
           menu_info)

        # Click Volume in laneMenu
        pg.locator('#ctxm button[data-i]', has_text='Volume').first.click()
        pg.wait_for_timeout(120)
        R("closeMenu(); 0")
        pg.evaluate(WAIT_FRAME)

        lane_open_state = J(R, f"""(() => {{
          const t = S.tracks[{ki}];
          const lhd = document.querySelector('#hdrin .lhd[data-id="{k_id}"][data-ek="vol"]');
          const evd = lhd && lhd.querySelector('.evd');
          return {{
            lanes: (t.lanes || []).slice(),
            hasLhd: !!lhd,
            ec: lhd ? lhd.style.getPropertyValue('--ec').trim().toLowerCase() : '',
            evdCursor: evd ? getComputedStyle(evd).cursor : '',
          }};
        }})()""")
        ok('vol' in lane_open_state['lanes'] and lane_open_state['hasLhd']
           and lane_open_state['ec'] == '#ffe08a' and lane_open_state['evdCursor'] == 'pointer',
           'picking Volume in laneMenu opens the vol lane header with #ffe08a colour and clickable .evd dot',
           lane_open_state)

        # With Kick's vol lane open: Kick emits 0 dsAutoOver strokes & pixel diff vs envOff drops to 0;
        # Bass (lanes closed) STILL renders its purple cutoff hairline!
        k_with_lane = J(R, f"{SAMPLE_CURVE_JS}({ki}, {kci}, 'cut')")
        b_still_on = J(R, f"{SAMPLE_CURVE_JS}({bi}, {bci}, 'cut')")
        k_lane_cmp = compare_curve(k_with_lane, k_off)
        b_still_cmp = compare_curve(b_still_on, b_off)
        spy_lane_open = J(R, f"""(() => {{
          const kc = S.tracks[{ki}].clips[{kci}], bc = S.tracks[{bi}].clips[{bci}];
          let kStrokes = 0, bStrokes = 0;
          const _orig = dsAutoOver;
          dsAutoOver = function(g, t, c, G) {{
            const _st = g.stroke;
            g.stroke = function() {{
              if (c && c.id === kc.id) kStrokes++;
              if (c && c.id === bc.id) bStrokes++;
              return _st.apply(this, arguments);
            }};
            try {{ return _orig.apply(this, arguments); }}
            finally {{ g.stroke = _st; }}
          }};
          try {{ UVT.force = 1; drawArr(); }}
          finally {{ dsAutoOver = _orig; }}
          return {{ kStrokes, bStrokes }};
        }})()""")
        ok(spy_lane_open['kStrokes'] == 0 and spy_lane_open['bStrokes'] == 2
           and k_lane_cmp['medCurve'] <= 2 and k_lane_cmp['hits25'] == 0
           and b_still_cmp['hits25'] >= int(b_still_cmp['n'] * 0.8),
           'opening a lane on Kick hides Kick clip hairlines while Bass (closed lanes) keeps its hairlines',
           {'spy': spy_lane_open, 'kickVsOff': k_lane_cmp, 'bassVsOff': b_still_cmp})

        # Edit directly in Kick's open Volume lane via real Playwright click on #arr
        pt_target = J(R, f"""(() => {{
          layoutRows();
          const t = S.tracks[{ki}], c = t.clips[{kci}];
          const b = c.start + 12;
          const xCss = X0 + (b - V.x) * V.ppb;
          const yCss = AY + TRY[{ki}] + V.th + LH * 0.5 - V.y;
          const la = laneAt(xCss, yCss);
          const r = arr.getBoundingClientRect();
          return {{
            laOk: !!la && la.t === t && la.k === 'vol',
            cx: r.left + xCss * ZOOM,
            cy: r.top + yCss * ZOOM,
            ptsBefore: (c.env && c.env.vol) ? c.env.vol.length : 0,
          }};
        }})()""")
        pg.mouse.click(pt_target['cx'], pt_target['cy'])
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        after_edit = J(R, f"""(() => {{
          const c = S.tracks[{ki}].clips[{kci}];
          const pts = (c.env && c.env.vol) || [];
          return {{ count: pts.length, first: pts[0] || null }};
        }})()""")
        ok(pt_target['laOk'] and after_edit['count'] == pt_target['ptsBefore'] + 1
           and after_edit['first'] is not None
           and abs(after_edit['first']['b'] - 12) <= 1.0
           and 0.25 <= after_edit['first']['v'] <= 0.75,
           'clicking in the open Volume lane edits clip automation directly',
           {'target': pt_target, 'after': after_edit})

        # Close Kick's lanes via right-click .lnb -> Show > None chip; verify BOTH vol & cut hairlines now draw
        lnb.click(button='right')
        pg.wait_for_timeout(120)
        pg.locator('#ctxm [data-ci]', has_text='None').first.click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        both_after_none = J(R, f"""(() => {{
          const t = S.tracks[{ki}], kc = t.clips[{kci}];
          const cols = [];
          const _orig = dsAutoOver;
          dsAutoOver = function(g, tr, c, G) {{
            if (c && c.id === kc.id) {{
              const _st = g.stroke;
              g.stroke = function() {{
                if (g.lineWidth === 1) cols.push(String(g.strokeStyle).toLowerCase());
                return _st.apply(this, arguments);
              }};
              try {{ return _orig.apply(this, arguments); }}
              finally {{ g.stroke = _st; }}
            }}
            return _orig.apply(this, arguments);
          }};
          try {{ UVT.force = 1; drawArr(); }}
          finally {{ dsAutoOver = _orig; }}
          return {{
            lanes: (t.lanes || []).slice(),
            lhdCount: document.querySelectorAll('#hdrin .lhd[data-id="{k_id}"]').length,
            hairlineCols: cols,
          }};
        }})()""")
        ok(both_after_none['lanes'] == [] and both_after_none['lhdCount'] == 0
           and both_after_none['hairlineCols'] == ['#ffe08a', '#b583ff'],
           'Show > None closes Kick lanes and Kick 17 draws both vol (#ffe08a) and cut (#b583ff) hairlines',
           both_after_none)

        # Remove temporary vol point so Kick 17 stays clean for colour pixel tests
        R(f"delete S.tracks[{ki}].clips[{kci}].env.vol; UVT.force = 1; drawArr(); 0")

        # =====================================================================
        # 7. Clicking the lane header colour dot (.evd) changes lane AND clip hairlines (Test step 3)
        # =====================================================================
        R(f"S.tracks[{ki}].lanes = ['cut']; renderHeaders(); 0")
        pg.evaluate(WAIT_FRAME)
        # Intercept native OS color picker dialog while keeping the real <input type="color"> creation
        R(r"""(() => {
          window.__dsh9OrigClick = HTMLInputElement.prototype.click;
          window.__dsh9ColorInp = null;
          HTMLInputElement.prototype.click = function() {
            if (this.type === 'color') {
              window.__dsh9ColorInp = this;
              return;
            }
            return window.__dsh9OrigClick.apply(this, arguments);
          };
          return 0;
        })()""")
        pg.locator(f'#hdrin .lhd[data-id="{k_id}"][data-ek="cut"] .evd').click()
        pg.wait_for_timeout(100)
        pick_res = J(R, f"""(() => {{
          const inp = window.__dsh9ColorInp;
          const hadInput = !!inp && inp.type === 'color' && inp.isConnected;
          const initVal = inp ? inp.value.toLowerCase() : '';
          let afterInputEc = '', removedOnChange = false;
          if (inp) {{
            inp.value = '#00ff88';
            inp.dispatchEvent(new Event('input', {{ bubbles: true }}));
            const lhd = document.querySelector('#hdrin .lhd[data-id="{k_id}"][data-ek="cut"]');
            afterInputEc = lhd ? lhd.style.getPropertyValue('--ec').trim().toLowerCase() : '';
            inp.dispatchEvent(new Event('change', {{ bubbles: true }}));
            removedOnChange = !inp.isConnected;
          }}
          if (window.__dsh9OrigClick) {{
            HTMLInputElement.prototype.click = window.__dsh9OrigClick;
            delete window.__dsh9OrigClick;
          }}
          delete window.__dsh9ColorInp;
          const serialized = JSON.parse(JSON.stringify(S)).acol;
          return {{
            hadInput,
            initVal,
            afterInputEc,
            removedOnChange,
            acolCut: S.acol && S.acol.cut,
            dsCol: dsAutoCol('cut'),
            laneCol: laneInfo('cut').col,
            serializedCut: serialized && serialized.cut,
          }};
        }})()""")
        ok(pick_res['hadInput'] and pick_res['initVal'] == '#b583ff'
           and pick_res['afterInputEc'] == '#00ff88'
           and pick_res['removedOnChange']
           and pick_res['acolCut'] == '#00ff88'
           and pick_res['dsCol'] == '#00ff88'
           and pick_res['laneCol'] == '#00ff88'
           and pick_res['serializedCut'] == '#00ff88',
           'clicking .evd dot opens colour input, updates lane header --ec, S.acol.cut, and dsAutoCol, and cleans up on change',
           pick_res)

        # Close Kick's cut lane and verify real #arr pixels turned bright green (#00ff88) on BOTH Kick & Bass
        R(f"S.tracks[{ki}].lanes = []; renderHeaders(); 0")
        pg.evaluate(WAIT_FRAME)
        k_green = J(R, f"{SAMPLE_CURVE_JS}({ki}, {kci}, 'cut')")
        b_green = J(R, f"{SAMPLE_CURVE_JS}({bi}, {bci}, 'cut')")
        k_gr_vs_off = compare_curve(k_green, k_off)
        b_gr_vs_off = compare_curve(b_green, b_off)
        k_gr_vs_purp = compare_curve(k_green, k_on)
        b_gr_vs_purp = compare_curve(b_green, b_on)
        ok(k_gr_vs_off['hits25'] >= int(k_gr_vs_off['n'] * 0.8) and k_gr_vs_off['avgDG'] > 30
           and b_gr_vs_off['hits25'] >= int(b_gr_vs_off['n'] * 0.8) and b_gr_vs_off['avgDG'] > 30
           and k_gr_vs_purp['avgDG'] > 25 and k_gr_vs_purp['medCtrl'] <= 2
           and b_gr_vs_purp['avgDG'] > 25 and b_gr_vs_purp['medCtrl'] <= 2,
           'picked colour (#00ff88) updates cutoff hairlines on both Kick and Bass clips on #arr',
           {'kVsOff': k_gr_vs_off, 'bVsOff': b_gr_vs_off, 'kVsPurp': k_gr_vs_purp, 'bVsPurp': b_gr_vs_purp})

        # =====================================================================
        # 8. Clip right-click menu & Envelopes window toggle lanes instead of envShow (Test step 4)
        # =====================================================================
        env_items_meta = J(R, f"""(() => {{
          const c = S.tracks[{ki}].clips[{kci}];
          const items = envItems(c);
          return {{
            labels: items.map(x => x.label),
            hasClearShown: items.some(x => /Clear shown/i.test(x.label || '')),
            cutItem: items.find(x => x.label === 'Envelope: Filter cutoff'),
          }};
        }})()""")
        ok(not env_items_meta['hasClearShown']
           and env_items_meta['cutItem'] is not None
           and env_items_meta['cutItem']['dot'] == '#00ff88'
           and env_items_meta['cutItem']['check'] is False,
           'envItems drops Clear shown envelope, uses dsAutoCol dot (#00ff88), and tracks lane state',
           env_items_meta)

        # Right-click Kick 17 on #arr -> Show envelope -> Envelope: Filter cutoff
        clip_pt = J(R, f"""(() => {{
          layoutRows();
          const c = S.tracks[{ki}].clips[{kci}];
          const G = clipGeom({ki}, c);
          const r = arr.getBoundingClientRect();
          return {{ cx: r.left + (G.x + G.w * 0.5) * ZOOM, cy: r.top + (G.by + G.bh * 0.5) * ZOOM }};
        }})()""")
        pg.mouse.click(clip_pt['cx'], clip_pt['cy'], button='right')
        pg.wait_for_timeout(160)
        pg.locator('#ctxm button[data-i]', has_text='Show envelope').first.click()
        pg.wait_for_timeout(120)
        sub_labels = J(R, "[...document.querySelectorAll('#ctxm button[data-i]')].map(b => b.textContent.trim())")
        pg.locator('#ctxm button[data-i]', has_text='Envelope: Filter cutoff').first.click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        after_cm_on = J(R, f"""(() => ({{
          lanes: (S.tracks[{ki}].lanes || []).slice(),
          envShow: S.tracks[{ki}].clips[{kci}].envShow,
          hasLhd: !!document.querySelector('#hdrin .lhd[data-id="{k_id}"][data-ek="cut"]'),
        }}))()""")
        ok(any('Envelope: Filter cutoff' in s for s in sub_labels)
           and 'cut' in after_cm_on['lanes'] and after_cm_on['hasLhd']
           and after_cm_on['envShow'] is None,
           'clip right-click > Show envelope > Envelope: Filter cutoff opens the track lane without setting envShow',
           {'sub': sub_labels, 'after': after_cm_on})

        # Right-click Kick 17 again -> Show envelope -> Envelope: Filter cutoff closes the lane
        pg.mouse.click(clip_pt['cx'], clip_pt['cy'], button='right')
        pg.wait_for_timeout(160)
        pg.locator('#ctxm button[data-i]', has_text='Show envelope').first.click()
        pg.wait_for_timeout(120)
        pg.locator('#ctxm button[data-i]', has_text='Envelope: Filter cutoff').first.click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        after_cm_off = J(R, f"""(() => ({{
          lanes: (S.tracks[{ki}].lanes || []).slice(),
          envShow: S.tracks[{ki}].clips[{kci}].envShow,
        }}))()""")
        ok('cut' not in after_cm_off['lanes'] and after_cm_off['envShow'] is None,
           'clip right-click > Show envelope > Envelope: Filter cutoff a second time closes the lane',
           after_cm_off)

        # Open Envelopes window: no [data-eo="show"] eye, custom --ec on .evr, [data-eo="lane"] toggles track lane
        R(f"openEnvEditor(S.tracks[{ki}], S.tracks[{ki}].clips[{kci}]); 0")
        pg.wait_for_timeout(160)
        env_win_check = J(R, r"""(() => {
          const w = document.getElementById('envWin');
          if (!w) return { open: false };
          const cutRow = w.querySelector('.evr[data-ek="cut"]');
          return {
            open: !w.hidden,
            showEyeCount: w.querySelectorAll('[data-eo="show"]').length,
            laneBtnCount: w.querySelectorAll('[data-eo="lane"]').length,
            cutRowEc: cutRow ? cutRow.style.getPropertyValue('--ec').trim().toLowerCase() : '',
          };
        })()""")
        pg.locator('#envWin .evr[data-ek="pan"] [data-eo="lane"]').click()
        pg.wait_for_timeout(100)
        pan_on = J(R, f"({{ lanes: (S.tracks[{ki}].lanes || []).slice(), envShow: S.tracks[{ki}].clips[{kci}].envShow }})")
        pg.locator('#envWin .evr[data-ek="pan"] [data-eo="lane"]').click()
        pg.wait_for_timeout(100)
        pan_off = J(R, f"({{ lanes: (S.tracks[{ki}].lanes || []).slice(), envShow: S.tracks[{ki}].clips[{kci}].envShow }})")
        R("const w = document.getElementById('envWin'); if (w) { const x = w.querySelector('.fwc'); if (x) x.click(); else w.hidden = true; } ENVW = null; 0")
        ok(env_win_check['open'] and env_win_check['showEyeCount'] == 0
           and env_win_check['laneBtnCount'] == 4
           and env_win_check['cutRowEc'] == '#00ff88'
           and 'pan' in pan_on['lanes'] and pan_on['envShow'] is None
           and 'pan' not in pan_off['lanes'] and pan_off['envShow'] is None,
           'Envelopes window removes Show-on-clip eye, uses dsAutoCol on .evr rows, and toggles track lanes cleanly',
           {'win': env_win_check, 'panOn': pan_on, 'panOff': pan_off})

        # =====================================================================
        # 9. Recorded parameter automation (S.pauto) hairlines & aqoOff suppression
        # =====================================================================
        R(f"""(() => {{
          delete S.acol;
          const t = S.tracks[{ki}];
          t.lanes = [];
          const pid = 't:' + t.id + ':vol';
          S.pauto = S.pauto || {{}};
          S.pauto[pid] = [{{ b: {k_start}, v: 0.25 }}, {{ b: {k_start + 32}, v: 0.85 }}];
          delete S.pautoOff;
          delete t._dsAo;
          renderHeaders();
          return 0;
        }})()""")
        pg.evaluate(WAIT_FRAME)
        pauto_res = J(R, f"""(() => {{
          const t = S.tracks[{ki}], kc = t.clips[{kci}];
          const pid = 't:' + t.id + ':vol';
          const idsOn = dsAutoIds(t).slice();
          const pCol = dsAutoCol('p:' + pid);
          const menuItems = paMenuItems(t, () => {{}});
          const strokesOn = [];
          const strokesOff = [];
          const _orig = dsAutoOver;
          let target = strokesOn;
          dsAutoOver = function(g, tr, c, G) {{
            if (c && c.id === kc.id) {{
              const _st = g.stroke;
              g.stroke = function() {{
                if (g.lineWidth === 1) target.push(String(g.strokeStyle).toLowerCase());
                return _st.apply(this, arguments);
              }};
              try {{ return _orig.apply(this, arguments); }}
              finally {{ g.stroke = _st; }}
            }}
            return _orig.apply(this, arguments);
          }};
          try {{
            UVT.force = 1; drawArr();
            S.pautoOff = {{ [pid]: 1 }};
            delete t._dsAo;
            const idsOff = dsAutoIds(t).slice();
            target = strokesOff;
            UVT.force = 1; drawArr();
            return {{
              pid,
              idsOn,
              idsOff,
              pCol,
              menuHasCol: menuItems.some(x => x.ic && x.ic.toLowerCase().includes(pCol.toLowerCase())),
              strokesOn,
              strokesOff,
            }};
          }} finally {{
            dsAutoOver = _orig;
            delete S.pauto[pid];
            delete S.pautoOff;
            delete S.acol;
            delete t._dsAo;
          }}
        }})()""")
        ok(pauto_res['pid'] in pauto_res['idsOn']
           and pauto_res['pid'] not in pauto_res['idsOff']
           and pauto_res['menuHasCol']
           and pauto_res['pCol'].lower() in pauto_res['strokesOn']
           and '#b583ff' in pauto_res['strokesOn']
           and pauto_res['pCol'].lower() not in pauto_res['strokesOff']
           and '#b583ff' in pauto_res['strokesOff'],
           'recorded S.pauto draws in its own DSACP colour over clips and disappears when muted via aqoOff',
           pauto_res)

        # =====================================================================
        # 10. 90% scale (ZOOM=0.9), Light performance mode (body.lite), Light theme (tm-light)
        # =====================================================================
        def check_mode_hairlines(label):
            R(f"S.tracks[{ki}].clips[{kci}].envOff = {{}}; S.tracks[{bi}].clips[{bci}].envOff = {{}}; 0")
            kon = J(R, f"{SAMPLE_CURVE_JS}({ki}, {kci}, 'cut')")
            bon = J(R, f"{SAMPLE_CURVE_JS}({bi}, {bci}, 'cut')")
            R(f"S.tracks[{ki}].clips[{kci}].envOff = {{ cut: true }}; S.tracks[{bi}].clips[{bci}].envOff = {{ cut: true }}; 0")
            kof = J(R, f"{SAMPLE_CURVE_JS}({ki}, {kci}, 'cut')")
            bof = J(R, f"{SAMPLE_CURVE_JS}({bi}, {bci}, 'cut')")
            R(f"S.tracks[{ki}].clips[{kci}].envOff = {{}}; S.tracks[{bi}].clips[{bci}].envOff = {{}}; UVT.force = 1; drawArr(); 0")
            kc_m = compare_curve(kon, kof)
            bc_m = compare_curve(bon, bof)
            ok(kc_m['n'] >= 10 and kc_m['hits25'] >= int(kc_m['n'] * 0.8) and kc_m['medCtrl'] <= 2
               and bc_m['n'] >= 10 and bc_m['hits25'] >= int(bc_m['n'] * 0.8) and bc_m['medCtrl'] <= 2,
               f'{label}: Kick and Bass cutoff hairlines remain crisp and readable on #arr',
               {'kick': kc_m, 'bass': bc_m})

        # 90% interface scale
        R("UI.scale = 90; applyScale(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        check_mode_hairlines('90% scale (ZOOM=0.9)')
        R("UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)

        # Light performance mode (body.lite)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        check_mode_hairlines('Light performance mode (body.lite)')
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsh9PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(250)
            pg.evaluate(WAIT_FRAME)
            check_mode_hairlines('Light theme (tm-light)')
            R("if (window.__dsh9PrevTm && window.__dsh9PrevTm.id) lfTmPick(window.__dsh9PrevTm.id, window.__dsh9PrevTm.mode || 'dark'); delete window.__dsh9PrevTm; 0")
            pg.wait_for_timeout(200)

        # Restore baseline state
        R(r"""(() => {
          const sv = window.__dsh9Save;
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
            for (const t of S.tracks) t.lanes = [];
            delete S.acol;
            renderHeaders();
            CLC.clear();
            dirty = true;
            delete window.__dsh9Save;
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
