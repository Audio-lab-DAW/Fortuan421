#!/usr/bin/env python3
# for: task GEM-29
# target: task SC-E (lane G, science look: W12 idle Visualizer, W13 drag field, v0.459)
"""Task SC-E (lane G, science look — W12 idle Visualizer & W13 drag field):
   - Presence, defaults, CSS & VZD wrapping:
     * SCI_DEF.W12 === 'faint', SCI_DEF.W13 === 'faint', SCI_DEF.W14 === 'off';
       SCI.level('W12') === 0.45 and SCI.level('W13') === 0.45 in normal dark mode.
     * scVzIdle, scDgOn, scDgOff, scDg exist; VZD.spec, VZD.fft, VZD.wave are wrapped
       with .__sc preserved (pointing to INV.mod, INV.fft, wave drawer), while VZD.lev
       is untouched.
     * #scDgC does not exist in DOM at rest; CSS sets position:fixed, pointer-events:none,
       z-index:8999 (< #ov7 9000), and body.lite #scDgC { display:none }.
   - W12 direct scVzIdle(g, kind, w, h) contract (canvas 2D spy):
     * 'spec' (320x200): Lissajous 3:2 fifth (cyan rgba(76,201,240,0.225), 241 pts,
       Ax = min(w*.3, h*.42), By = h*.36), orange moving dot (rgba(255,196,60,0.45), r=1.8),
       12 amber harmonic ticks of A (55 Hz * 1..12, x=0..14 at n=1,8 and x=0..9 at others,
       exact log-freq y); no label text at faint (k=0.45), 'A 55 Hz × n' at UI.scW.W12='normal'
       (k=1); size guard (w < 60 or h < 60) draws nothing.
     * 'fft' (240x200): 12 amber harmonic ticks from right edge (w-1 to w-1-L, L=w*.25 at
       n=1,8 and w*.15 at others, exact log-freq y); no text at faint, 'A 55 Hz × n' at normal;
       size guard (h < 60) draws nothing.
     * 'wave' (300x120): dashed zero line ([3,4], reset to []) at Math.round(h/2)+.5 from
       x=14 to w-4 (rgba(255,255,255,0.135)) plus 3 solid amplitude ticks (+1, 0, -1) at x=4..10;
       size guard (h < 40) draws nothing.
     * Guards: play.on=true, UI.scOn=false, UI.scW={W12:'off'}, and body.lite (pmSetStop(1))
       emit zero draws for all panes.
     * Motion: Signal-only (body.lkstill, SCI.still()=true) pins t=40 so repeated calls draw
       identical Lissajous coordinates; Ambient (SCI.still()=false) advances phase and dot.
   - W12 live Visualizer (#vizp canvas, real pixels, no extra SCI timer):
     * Opening Visualizer does not increase SCI.views() (no extra timer).
     * In 'all' mode while stopped, UI.scOn=true vs false adds cyan/amber Lissajous pixels,
       left-edge amber harmonic ticks in the spectrogram pane, and a dashed zero line with
       +1/-1 left ticks in the waveform pane.
     * Ambient mode visibly drifts the Lissajous across frames; Signal-only freezes pixels
       identically across frames while keeping W12 visible.
     * Starting playback (play.on=true, muted tracks) removes W12 pixels and stops SCI.D.lissa
       calls; stopping playback restores them immediately.
     * Solo modes ('spec', 'fft', 'wave') each show their W12 overlay and clear on UI.scOn=false;
       'lev' mode has zero W12 diff.
     * Light performance mode (body.lite) draws zero W12 pixels and zero SCI.D.lissa calls.
     * Closing Visualizer stops VZ.raf and removes #vizp.
   - W13 file drag field (#scDgC, scDg, OV7 cooperation, real pixels, teardown):
     * Non-file dragover (text/plain) is ignored (#scDgC not created, scDg.v remains null).
     * File dragover over #arr creates #scDgC (z-index 8999 < #ov7 9000, pointer-events:none),
       registers 1 moving SCI view (SCI.running()=true in Ambient), calls SCI.D.field with
       midpoint ((px+tx)/2, (py+ly)/2), R=d/2.2, rot=atan2(dy,dx), L=[.3,.5,.8,1.2], a=.36,
       and paints real blue field lines + orange dots on #scDgC.
     * Moving the dragover pointer shifts the dipole midpoint/angle and rendered pixels.
     * Distance < 30 px from row start clears #scDgC to 0 pixels without tearing down scDg.v.
     * Internal dragleave (relatedTarget inside #arr) preserves #scDgC.
     * All 4 teardown triggers (Escape, external dragleave, dragend, drop) remove #scDgC,
       stop scDg.v, clear scDg.ev, and restore SCI.views().
     * Still mode (Signal-only) renders field lines on #scDgC via pointer-driven redraw
       without keeping SCI's animation timer running (SCI.running()=false).
     * UI.scOn=false and body.lite (pmSetStop(1)) prevent #scDgC creation while #ov7 still works;
       switching to body.lite mid-drag hides #scDgC via CSS and drops SCI.level('W13') to 0.
   - 90% interface scale (ZOOM=0.9) and Light theme (tm-light):
     * Both W12 and W13 render cleanly, and W13 scales clientX/clientY by ZOOM accurately.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskSC_E.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function scVzIdle(' not in SRC or 'function scDgOn(' not in SRC:
    print('SC-E is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('scei')){"
    "sessionStorage.setItem('scei','1');"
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
    return b, ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


HELPERS_JS = r"""(() => {
  window.__sceSpyCtx = function() {
    const ops = { strokes: [], arcs: [], texts: [], dashes: [] };
    let path = [], dash = [];
    const ctx = {
      lineWidth: 1,
      strokeStyle: '',
      fillStyle: '',
      font: '',
      textAlign: 'left',
      textBaseline: 'alphabetic',
      letterSpacing: '0px',
      save() {},
      restore() {},
      setLineDash(d) {
        dash = Array.isArray(d) ? d.slice() : [];
        ops.dashes.push(dash.slice());
      },
      beginPath() { path = []; },
      moveTo(x, y) { path.push(['M', x, y]); },
      lineTo(x, y) { path.push(['L', x, y]); },
      arc(x, y, r, a0, a1) { ops.arcs.push({ x, y, r, a0, a1, fillStyle: this.fillStyle }); },
      fill() {},
      stroke() {
        ops.strokes.push({
          style: this.strokeStyle,
          lw: this.lineWidth,
          dash: dash.slice(),
          pts: path.slice(),
        });
      },
      fillText(s, x, y) {
        ops.texts.push({ s, x, y, style: this.fillStyle, align: this.textAlign, font: this.font });
      },
    };
    return { ctx, ops };
  };

  window.__sceVizPanes = function() {
    if (!VZ.cv) return null;
    const box = VZ.cv.parentElement;
    const W = Math.max(10, Math.floor(box.clientWidth));
    const H = Math.max(10, Math.floor(box.clientHeight));
    const dp = VZ.dp || 1;
    const mode = UI.vizMode || 'all';
    const P = mode === 'all'
      ? (W >= H * 4
          ? [['spec', 0, 0, W * .3, H], ['fft', W * .3, 0, W * .3, H], ['wave', W * .6, 0, W * .3, H], ['lev', W * .9, 0, W * .1, H]]
          : W >= H * 1.6
            ? [['spec', 0, 0, W * .5, H * .5], ['fft', W * .5, 0, W * .5, H * .5], ['wave', 0, H * .5, W * .78, H * .5], ['lev', W * .78, H * .5, W * .22, H * .5]]
            : [['spec', 0, 0, W, H * .34], ['fft', 0, H * .34, W, H * .22], ['wave', 0, H * .56, W * .72, H * .44], ['lev', W * .72, H * .56, W * .28, H * .44]])
      : [[mode, 0, 0, W, H]];
    INV.merge(P);
    return { W, H, dp, cw: VZ.cv.width, ch: VZ.cv.height, panes: P };
  };

  window.__sceSnapViz = function() {
    const info = window.__sceVizPanes();
    if (!info || !VZ.cv) return null;
    const g = VZ.cv.getContext('2d');
    const data = g.getImageData(0, 0, VZ.cv.width, VZ.cv.height).data;
    return { info, data };
  };

  window.__sceDiffRect = function(a, b, x0, y0, x1, y1) {
    const cw = a.info.cw, ch = a.info.ch;
    const ix0 = Math.max(0, Math.floor(x0)), iy0 = Math.max(0, Math.floor(y0));
    const ix1 = Math.min(cw, Math.ceil(x1)), iy1 = Math.min(ch, Math.ceil(y1));
    let diff = 0, cyan = 0, amber = 0, white = 0, maxD = 0;
    for (let y = iy0; y < iy1; y++) {
      for (let x = ix0; x < ix1; x++) {
        const i = (y * cw + x) * 4;
        const dr = a.data[i] - b.data[i];
        const dg = a.data[i + 1] - b.data[i + 1];
        const db = a.data[i + 2] - b.data[i + 2];
        const ad = Math.max(Math.abs(dr), Math.abs(dg), Math.abs(db));
        if (ad >= 6) {
          diff++;
          if (ad > maxD) maxD = ad;
          if (db > dr + 6 && dg >= dr) cyan++;
          if (dr > db + 8 && dg >= db) amber++;
          if (dr >= 6 && dg >= 6 && db >= 6 && Math.abs(dr - db) <= 8) white++;
        }
      }
    }
    return { diff, cyan, amber, white, maxD };
  };

  window.__sceWaveDashCheck = function(onSnap, offSnap, pane) {
    const dp = onSnap.info.dp, cw = onSnap.info.cw;
    const px = pane[1], py = pane[2], pw = pane[3], ph = pane[4];
    const midY = Math.min(onSnap.info.ch - 1, Math.max(0, Math.round((py + Math.round(ph / 2)) * dp)));
    const xStart = Math.round((px + 16) * dp);
    const xEnd = Math.min(cw - 1, Math.round((px + pw - 6) * dp));
    let lit = 0, gap = 0, trans = 0, prevLit = null;
    for (let x = xStart; x < xEnd; x++) {
      const i = (midY * cw + x) * 4;
      const d = Math.max(
        Math.abs(onSnap.data[i] - offSnap.data[i]),
        Math.abs(onSnap.data[i + 1] - offSnap.data[i + 1]),
        Math.abs(onSnap.data[i + 2] - offSnap.data[i + 2])
      );
      const isLit = d >= 5;
      if (isLit) lit++; else gap++;
      if (prevLit !== null && isLit !== prevLit) trans++;
      prevLit = isLit;
    }
    const a = ph / 2 * 0.95;
    const tickYs = [-1, 0, 1].map(s => Math.min(onSnap.info.ch - 1, Math.max(0, Math.round((py + Math.round(ph / 2 - s * a)) * dp))));
    let ticksHit = 0;
    for (const ty of tickYs) {
      let rowLit = 0;
      for (let x = Math.round((px + 4) * dp); x <= Math.min(cw - 1, Math.round((px + 10) * dp)); x++) {
        const i = (ty * cw + x) * 4;
        const d = Math.max(
          Math.abs(onSnap.data[i] - offSnap.data[i]),
          Math.abs(onSnap.data[i + 1] - offSnap.data[i + 1]),
          Math.abs(onSnap.data[i + 2] - offSnap.data[i + 2])
        );
        if (d >= 5) rowLit++;
      }
      if (rowLit >= 3) ticksHit++;
    }
    return { lit, gap, trans, ticksHit };
  };

  window.__sceMakeWav = function(name) {
    const sr = 44100, n = 4410, dataBytes = n * 2;
    const buf = new ArrayBuffer(44 + dataBytes), dv = new DataView(buf);
    const ws = (o, s) => { for (let i = 0; i < s.length; i++) dv.setUint8(o + i, s.charCodeAt(i)); };
    ws(0, 'RIFF'); dv.setUint32(4, 36 + dataBytes, true); ws(8, 'WAVE'); ws(12, 'fmt ');
    dv.setUint32(16, 16, true); dv.setUint16(20, 1, true); dv.setUint16(22, 1, true);
    dv.setUint32(24, sr, true); dv.setUint32(28, sr * 2, true); dv.setUint16(32, 2, true); dv.setUint16(34, 16, true);
    ws(36, 'data'); dv.setUint32(40, dataBytes, true);
    return new File([buf], name || 'sce-test.wav', { type: 'audio/wav' });
  };

  window.__sceFileDT = function() {
    const dt = new DataTransfer();
    dt.items.add(window.__sceMakeWav('sce-drag.wav'));
    return dt;
  };

  window.__sceTextDT = function() {
    const dt = new DataTransfer();
    dt.setData('text/plain', 'not-a-file');
    return dt;
  };

  window.__sceDragOver = function(clientX, clientY, isFile) {
    const ev = new DragEvent('dragover', {
      bubbles: true,
      cancelable: true,
      clientX,
      clientY,
      dataTransfer: isFile ? window.__sceFileDT() : window.__sceTextDT(),
    });
    arr.dispatchEvent(ev);
    return { clientX, clientY };
  };

  window.__sceScanDg = function() {
    const cv = document.getElementById('scDgC');
    if (!cv) return { exists: false };
    const cs = getComputedStyle(cv);
    const w = cv.width, h = cv.height;
    let nonZero = 0, blue = 0, orange = 0, sumX = 0, sumY = 0;
    if (w > 0 && h > 0) {
      const d = cv.getContext('2d').getImageData(0, 0, w, h).data;
      for (let y = 0; y < h; y++) {
        for (let x = 0; x < w; x++) {
          const i = (y * w + x) * 4;
          const a = d[i + 3];
          if (a >= 8) {
            nonZero++;
            sumX += x;
            sumY += y;
            if (d[i + 2] > d[i] + 20) blue++;
            if (d[i] > d[i + 2] + 40 && d[i + 1] > d[i + 2] + 15) orange++;
          }
        }
      }
    }
    const ov = document.getElementById('ov7');
    return {
      exists: true,
      inBody: cv.parentElement === document.body,
      sameRef: scDg.cv === cv,
      hasView: !!scDg.v,
      hasEv: !!scDg.ev,
      views: SCI.views(),
      running: SCI.running(),
      w,
      h,
      pos: cs.position,
      pe: cs.pointerEvents,
      z: cs.zIndex,
      ovZ: ov ? getComputedStyle(ov).zIndex : null,
      ovOn: !!(ov && ov.classList.contains('on')),
      display: cs.display,
      nonZero,
      blue,
      orange,
      cx: nonZero ? sumX / nonZero : null,
      cy: nonZero ? sumY / nonZero : null,
    };
  };
  return 0;
})()"""

DIRECT_W12_JS = r"""(() => {
  const saved = {
    scOn: UI.scOn,
    scW: UI.scW ? Object.assign({}, UI.scW) : undefined,
    playOn: play.on,
  };
  const restore = () => {
    UI.scOn = saved.scOn;
    if (saved.scW === undefined) delete UI.scW; else UI.scW = saved.scW;
    play.on = saved.playOn;
  };
  try {
    UI.scOn = true;
    delete UI.scW;
    play.on = false;

    // 1. spec (320x200) at faint (k=0.45)
    const sp = window.__sceSpyCtx();
    scVzIdle(sp.ctx, 'spec', 320, 200);
    const lissaStroke = sp.ops.strokes[0];
    const tickStroke = sp.ops.strokes[1];
    const expectedSpecY = [];
    for (let n = 1; n <= 12; n++) {
      expectedSpecY.push(Math.round(200 - Math.log((55 * n) / 20) / Math.log(1000) * 200) + 0.5);
    }
    const specTicks = [];
    if (tickStroke) {
      for (let i = 0; i + 1 < tickStroke.pts.length; i += 2) {
        specTicks.push({
          x0: tickStroke.pts[i][1],
          y0: tickStroke.pts[i][2],
          x1: tickStroke.pts[i + 1][1],
          y1: tickStroke.pts[i + 1][2],
        });
      }
    }
    let lissaMinX = 1e9, lissaMaxX = -1e9, lissaMinY = 1e9, lissaMaxY = -1e9;
    if (lissaStroke) {
      for (const pt of lissaStroke.pts) {
        if (pt[1] < lissaMinX) lissaMinX = pt[1];
        if (pt[1] > lissaMaxX) lissaMaxX = pt[1];
        if (pt[2] < lissaMinY) lissaMinY = pt[2];
        if (pt[2] > lissaMaxY) lissaMaxY = pt[2];
      }
    }

    // 2. spec normal label (UI.scW = {W12:'normal'})
    UI.scW = { W12: 'normal' };
    const spN = window.__sceSpyCtx();
    scVzIdle(spN.ctx, 'spec', 320, 200);
    const ffN = window.__sceSpyCtx();
    scVzIdle(ffN.ctx, 'fft', 240, 200);
    delete UI.scW;

    // 3. fft (240x200) at faint
    const ff = window.__sceSpyCtx();
    scVzIdle(ff.ctx, 'fft', 240, 200);
    const fftTicks = [];
    if (ff.ops.strokes[0]) {
      const pts = ff.ops.strokes[0].pts;
      for (let i = 0; i + 1 < pts.length; i += 2) {
        fftTicks.push({ x0: pts[i][1], y0: pts[i][2], x1: pts[i + 1][1], y1: pts[i + 1][2] });
      }
    }

    // 4. wave (300x120) at faint
    const wv = window.__sceSpyCtx();
    scVzIdle(wv.ctx, 'wave', 300, 120);
    const waveDash = wv.ops.strokes[0] || null;
    const waveTick = wv.ops.strokes[1] || null;

    // 5. Size guards
    const gSpecW = window.__sceSpyCtx(); scVzIdle(gSpecW.ctx, 'spec', 59, 200);
    const gSpecH = window.__sceSpyCtx(); scVzIdle(gSpecH.ctx, 'spec', 320, 59);
    const gFftH = window.__sceSpyCtx(); scVzIdle(gFftH.ctx, 'fft', 240, 59);
    const gWaveH = window.__sceSpyCtx(); scVzIdle(gWaveH.ctx, 'wave', 300, 39);

    // 6. State guards: play.on=true, UI.scOn=false, UI.scW={W12:'off'}
    play.on = true;
    const gPlay = ['spec', 'fft', 'wave'].reduce((acc, k) => {
      const s = window.__sceSpyCtx(); scVzIdle(s.ctx, k, 320, 200);
      return acc + s.ops.strokes.length + s.ops.arcs.length + s.ops.texts.length;
    }, 0);
    play.on = false;

    UI.scOn = false;
    const gScOff = ['spec', 'fft', 'wave'].reduce((acc, k) => {
      const s = window.__sceSpyCtx(); scVzIdle(s.ctx, k, 320, 200);
      return acc + s.ops.strokes.length + s.ops.arcs.length + s.ops.texts.length;
    }, 0);
    UI.scOn = true;

    UI.scW = { W12: 'off' };
    const gWOff = ['spec', 'fft', 'wave'].reduce((acc, k) => {
      const s = window.__sceSpyCtx(); scVzIdle(s.ctx, k, 320, 200);
      return acc + s.ops.strokes.length + s.ops.arcs.length + s.ops.texts.length;
    }, 0);
    delete UI.scW;

    return {
      spec: {
        strokeCount: sp.ops.strokes.length,
        arcCount: sp.ops.arcs.length,
        textCount: sp.ops.texts.length,
        lissaStyle: lissaStroke ? lissaStroke.style : null,
        lissaPts: lissaStroke ? lissaStroke.pts.length : 0,
        lissaBounds: [lissaMinX, lissaMaxX, lissaMinY, lissaMaxY],
        dotStyle: sp.ops.arcs[0] ? sp.ops.arcs[0].fillStyle : null,
        dotR: sp.ops.arcs[0] ? sp.ops.arcs[0].r : null,
        tickStyle: tickStroke ? tickStroke.style : null,
        specTicks,
        expectedSpecY,
        normalText: spN.ops.texts[0] || null,
      },
      fft: {
        strokeCount: ff.ops.strokes.length,
        textCount: ff.ops.texts.length,
        tickStyle: ff.ops.strokes[0] ? ff.ops.strokes[0].style : null,
        fftTicks,
        normalText: ffN.ops.texts[0] || null,
      },
      wave: {
        strokeCount: wv.ops.strokes.length,
        dashStyle: waveDash ? waveDash.style : null,
        dashPattern: waveDash ? waveDash.dash : null,
        dashPts: waveDash ? waveDash.pts : [],
        tickDash: waveTick ? waveTick.dash : null,
        tickPts: waveTick ? waveTick.pts : [],
        allDashes: wv.ops.dashes,
      },
      sizeGuards: {
        specW: gSpecW.ops.strokes.length + gSpecW.ops.arcs.length,
        specH: gSpecH.ops.strokes.length + gSpecH.ops.arcs.length,
        fftH: gFftH.ops.strokes.length + gFftH.ops.arcs.length,
        waveH: gWaveH.ops.strokes.length + gWaveH.ops.arcs.length,
      },
      stateGuards: { gPlay, gScOff, gWOff },
    };
  } finally {
    restore();
  }
})()"""

LISSA_SAMPLE_JS = r"""(() => {
  const s = window.__sceSpyCtx();
  scVzIdle(s.ctx, 'spec', 320, 200);
  const st = s.ops.strokes[0];
  const dot = s.ops.arcs[0];
  return {
    still: SCI.still(),
    p0: st ? st.pts[0] : null,
    p40: st ? st.pts[40] : null,
    dot: dot ? [dot.x, dot.y] : null,
  };
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        R(HELPERS_JS)

        # Save baseline UI state for clean restoration at the end
        R(r"""(() => {
          window.__sceSave = {
            viz: UI.viz,
            vizDock: UI.vizDock,
            vizH: UI.vizH,
            vizMode: UI.vizMode,
            scOn: UI.scOn,
            scW: UI.scW ? Object.assign({}, UI.scW) : undefined,
            lkMotion: UI.lkMotion,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
          };
          UI.scale = 100;
          applyScale();
          UI.scOn = true;
          delete UI.scW;
          UI.lkMotion = 'ambient';
          lkApply();
          UI.viz = false;
          vizApply();
          scDgOff();
          ov7Hide();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence, SCI_DEF defaults, VZD wrapping, CSS & resting state
        # =====================================================================
        pres = J(R, r"""(() => {
          let hasDgCss = false, hasLiteCss = false;
          for (const sh of document.styleSheets) {
            try {
              for (const r of sh.cssRules) {
                const t = r.cssText || '';
                if (t.includes('#scDgC') && t.includes('8999') && t.includes('pointer-events: none')) hasDgCss = true;
                if (t.includes('body.lite #scDgC') && t.includes('display: none')) hasLiteCss = true;
              }
            } catch (e) {}
          }
          return {
            defW12: SCI_DEF.W12,
            defW13: SCI_DEF.W13,
            defW14: SCI_DEF.W14,
            lvW12: SCI.level('W12'),
            lvW13: SCI.level('W13'),
            hasIdle: typeof scVzIdle === 'function',
            hasDgOn: typeof scDgOn === 'function',
            hasDgOff: typeof scDgOff === 'function',
            hasDg: typeof scDg === 'object' && !!scDg,
            specWrapped: typeof VZD.spec === 'function' && VZD.spec.__sc === INV.mod,
            fftWrapped: typeof VZD.fft === 'function' && VZD.fft.__sc === INV.fft,
            waveWrapped: typeof VZD.wave === 'function' && typeof VZD.wave.__sc === 'function',
            levUntouched: typeof VZD.lev === 'function' && VZD.lev.__sc === undefined,
            dgAtRest: !document.getElementById('scDgC') && scDg.v === null && scDg.cv === null && scDg.ev === null,
            hasDgCss,
            hasLiteCss,
          };
        })()""")
        ok(
            pres['defW12'] == 'faint' and pres['defW13'] == 'faint' and pres['defW14'] == 'off'
            and abs(pres['lvW12'] - 0.45) < 1e-6 and abs(pres['lvW13'] - 0.45) < 1e-6,
            'SCI_DEF sets W12 and W13 to faint (0.45) and W14 to off',
            pres,
        )
        ok(
            pres['hasIdle'] and pres['hasDgOn'] and pres['hasDgOff'] and pres['hasDg']
            and pres['specWrapped'] and pres['fftWrapped'] and pres['waveWrapped'] and pres['levUntouched'],
            'SC-E wraps VZD.spec, VZD.fft and VZD.wave (preserving __sc) and leaves VZD.lev untouched',
            pres,
        )
        ok(
            pres['dgAtRest'] and pres['hasDgCss'] and pres['hasLiteCss'],
            '#scDgC is absent at rest and has fixed/pointer-events:none/z-index:8999 + body.lite display:none CSS',
            pres,
        )

        # =====================================================================
        # 2. W12 direct scVzIdle(g, kind, w, h) contract (canvas 2D spy)
        # =====================================================================
        w12 = J(R, DIRECT_W12_JS)
        sp = w12['spec']
        spec_ticks_ok = (
            len(sp['specTicks']) == 12
            and all(
                t['x0'] == 0
                and t['x1'] == (14 if (i + 1) in (1, 8) else 9)
                and abs(t['y0'] - sp['expectedSpecY'][i]) < 1e-4
                and abs(t['y1'] - sp['expectedSpecY'][i]) < 1e-4
                for i, t in enumerate(sp['specTicks'])
            )
        )
        lb = sp['lissaBounds']
        # Ax = min(320*0.3, 200*0.42) = 84, By = 200*0.36 = 72, center (160, 100)
        lissa_bounds_ok = (
            abs(lb[0] - (160 - 84)) < 2.0 and abs(lb[1] - (160 + 84)) < 2.0
            and abs(lb[2] - (100 - 72)) < 2.0 and abs(lb[3] - (100 + 72)) < 2.0
        )
        ok(
            sp['strokeCount'] == 2 and sp['arcCount'] == 1 and sp['textCount'] == 0
            and sp['lissaStyle'] == 'rgba(76,201,240,0.225)' and sp['lissaPts'] == 241
            and lissa_bounds_ok
            and sp['dotStyle'] == 'rgba(255,196,60,0.450)' and abs(sp['dotR'] - 1.8) < 1e-4
            and sp['tickStyle'] == 'rgba(255,182,39,0.315)' and spec_ticks_ok
            and sp['normalText'] and sp['normalText']['s'] == 'A 55 Hz × n' and sp['normalText']['x'] == 18,
            'scVzIdle(spec) draws 3:2 Lissajous + dot + 12 A-harmonic left ticks (55 Hz * 1..12, longer at n=1,8) and label only at normal',
            {'bounds': lb, 'lissaStyle': sp['lissaStyle'], 'tickCount': len(sp['specTicks']), 'normalText': sp['normalText']},
        )

        ff = w12['fft']
        fft_ticks_ok = (
            len(ff['fftTicks']) == 12
            and all(
                t['x0'] == 239
                and abs(t['x1'] - (239 - (240 * 0.25 if (i + 1) in (1, 8) else 240 * 0.15))) < 1e-4
                and abs(t['y0'] - sp['expectedSpecY'][i]) < 1e-4
                and abs(t['y1'] - sp['expectedSpecY'][i]) < 1e-4
                for i, t in enumerate(ff['fftTicks'])
            )
        )
        ok(
            ff['strokeCount'] == 1 and ff['textCount'] == 0
            and ff['tickStyle'] == 'rgba(255,182,39,0.315)' and fft_ticks_ok
            and ff['normalText'] and ff['normalText']['s'] == 'A 55 Hz × n'
            and ff['normalText']['x'] == 234 and ff['normalText']['align'] == 'right',
            'scVzIdle(fft) draws 12 A-harmonic right-edge ticks (25%/15% width) and right-aligned label only at normal',
            {'tickCount': len(ff['fftTicks']), 'normalText': ff['normalText']},
        )

        wv = w12['wave']
        wave_tick_ys = [wv['tickPts'][i][2] for i in range(0, len(wv['tickPts']), 2)]
        wave_tick_xs = [(wv['tickPts'][i][1], wv['tickPts'][i + 1][1]) for i in range(0, len(wv['tickPts']), 2)]
        ok(
            wv['strokeCount'] == 2
            and wv['dashStyle'] == 'rgba(255,255,255,0.135)'
            and wv['dashPattern'] == [3, 4]
            and wv['dashPts'] == [['M', 14, 60.5], ['L', 296, 60.5]]
            and wv['tickDash'] == []
            and wave_tick_xs == [(4, 10), (4, 10), (4, 10)]
            and wave_tick_ys == [117.5, 60.5, 3.5],
            'scVzIdle(wave) draws dashed zero line (x=14..w-4, dash [3,4]) and solid +1/0/-1 ticks (x=4..10)',
            wv,
        )

        ok(
            all(v == 0 for v in w12['sizeGuards'].values())
            and all(v == 0 for v in w12['stateGuards'].values()),
            'scVzIdle respects size guards (spec<60, fft<60, wave<40) and state guards (play.on, scOn=false, scW=off)',
            {'sizeGuards': w12['sizeGuards'], 'stateGuards': w12['stateGuards']},
        )

        # Light performance mode guard on direct scVzIdle
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(80)
        g_lite = J(R, r"""(() => {
          let tot = 0;
          for (const k of ['spec', 'fft', 'wave']) {
            const s = window.__sceSpyCtx();
            scVzIdle(s.ctx, k, 320, 200);
            tot += s.ops.strokes.length + s.ops.arcs.length + s.ops.texts.length;
          }
          return { lite: document.body.classList.contains('lite'), lv12: SCI.level('W12'), lv13: SCI.level('W13'), tot };
        })()""")
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(80)
        ok(
            g_lite['lite'] and g_lite['lv12'] == 0 and g_lite['lv13'] == 0 and g_lite['tot'] == 0,
            'Light performance mode (body.lite) sets W12/W13 level to 0 and scVzIdle draws nothing',
            g_lite,
        )

        # Motion rule on direct scVzIdle: Signal-only pins t=40, Ambient advances
        R("UI.lkMotion = 'signal'; lkApply(); 0")
        s_a = J(R, LISSA_SAMPLE_JS)
        pg.wait_for_timeout(120)
        s_b = J(R, LISSA_SAMPLE_JS)
        R("UI.lkMotion = 'ambient'; lkApply(); 0")
        a_a = J(R, LISSA_SAMPLE_JS)
        pg.wait_for_timeout(130)
        a_b = J(R, LISSA_SAMPLE_JS)
        ok(
            s_a['still'] and s_b['still'] and s_a['p0'] == s_b['p0'] and s_a['dot'] == s_b['dot']
            and (not a_a['still']) and (not a_b['still'])
            and a_a['p0'] != a_b['p0'] and a_a['dot'] != a_b['dot'],
            'scVzIdle freezes Lissajous at t=40 when Motion is Signal-only and drifts when Motion is Ambient',
            {'stillSame': s_a['dot'] == s_b['dot'], 'ambMoved': a_a['dot'] != a_b['dot']},
        )

        # =====================================================================
        # 3. W12 live Visualizer (#vizp canvas, real pixels, no extra SCI timer)
        # =====================================================================
        views_before_viz = J(R, "SCI.views()")
        R("UI.viz = true; UI.vizDock = 'bottom'; UI.vizH = 260; UI.vizMode = 'all'; UI.scOn = true; vizApply(); 0")
        pg.wait_for_timeout(180)
        pg.evaluate(WAIT_FRAME)
        views_after_viz = J(R, "SCI.views()")
        ok(
            views_after_viz == views_before_viz,
            'opening Visualizer adds zero extra SCI.view timers (W12 draws inside vizFrame)',
            {'before': views_before_viz, 'after': views_after_viz},
        )

        # Compare live #vizp canvas in 'all' mode with UI.scOn=true vs UI.scOn=false (still mode for clean diff)
        R("UI.lkMotion = 'signal'; lkApply(); UI.scOn = true; 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceVizOn1 = window.__sceSnapViz(); 0")
        pg.wait_for_timeout(180)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceVizOn2 = window.__sceSnapViz(); 0")

        # Ambient drift on live #vizp canvas
        R("UI.lkMotion = 'ambient'; lkApply(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceVizAmb1 = window.__sceSnapViz(); 0")
        pg.wait_for_timeout(200)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceVizAmb2 = window.__sceSnapViz(); 0")

        # Baseline with UI.scOn = false
        R("UI.scOn = false; 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceVizOff = window.__sceSnapViz(); UI.scOn = true; 0")

        viz_all = J(R, r"""(() => {
          const on1 = window.__sceVizOn1, on2 = window.__sceVizOn2;
          const amb1 = window.__sceVizAmb1, amb2 = window.__sceVizAmb2;
          const off = window.__sceVizOff;
          const dp = on1.info.dp;
          const sp = on1.info.panes.find(p => p[0] === 'spec');
          const wv = on1.info.panes.find(p => p[0] === 'wave');
          const lv = on1.info.panes.find(p => p[0] === 'lev');
          // Lissajous interior box inside spectrogram pane (strictly inside sgW, away from INV.fAxisV / INV.side)
          const lissa = window.__sceDiffRect(on1, off, (sp[1] + sp[3] * .38) * dp, (sp[2] + sp[4] * .12) * dp, (sp[1] + sp[3] * .62) * dp, (sp[2] + sp[4] * .88) * dp);
          // Left-edge amber harmonic ticks (x = 0..15)
          const ticks = window.__sceDiffRect(on1, off, sp[1] * dp, sp[2] * dp, (sp[1] + 15) * dp, (sp[2] + sp[4]) * dp);
          // Still vs Ambient drift in Lissajous box
          const stillDrift = window.__sceDiffRect(on1, on2, (sp[1] + sp[3] * .38) * dp, (sp[2] + sp[4] * .12) * dp, (sp[1] + sp[3] * .62) * dp, (sp[2] + sp[4] * .88) * dp);
          const ambDrift = window.__sceDiffRect(amb1, amb2, (sp[1] + sp[3] * .38) * dp, (sp[2] + sp[4] * .12) * dp, (sp[1] + sp[3] * .62) * dp, (sp[2] + sp[4] * .88) * dp);
          // Waveform dashed zero line + amplitude ticks
          const waveDash = window.__sceWaveDashCheck(on1, off, wv);
          // Levels pane untouched
          const levDiff = window.__sceDiffRect(on1, off, lv[1] * dp, lv[2] * dp, (lv[1] + lv[3]) * dp, (lv[2] + lv[4]) * dp);
          return { lissa, ticks, stillDrift: stillDrift.diff, ambDrift: ambDrift.diff, waveDash, levDiff: levDiff.diff };
        })()""")
        ok(
            viz_all['lissa']['diff'] > 80 and viz_all['lissa']['cyan'] > 60
            and viz_all['ticks']['diff'] >= 40 and viz_all['ticks']['amber'] >= 40,
            'live Visualizer All mode renders cyan Lissajous figure and left-edge amber A-harmonic ticks while stopped',
            {'lissa': viz_all['lissa'], 'ticks': viz_all['ticks']},
        )
        ok(
            viz_all['waveDash']['lit'] >= 20 and viz_all['waveDash']['gap'] >= 20
            and viz_all['waveDash']['trans'] >= 10 and viz_all['waveDash']['ticksHit'] == 3
            and viz_all['levDiff'] == 0,
            'live Visualizer All mode renders waveform dashed zero line and +1/0/-1 ticks while leaving Levels pane untouched',
            {'waveDash': viz_all['waveDash'], 'levDiff': viz_all['levDiff']},
        )
        ok(
            viz_all['stillDrift'] == 0 and viz_all['ambDrift'] > 20,
            'live Visualizer Lissajous stands pixel-still in Signal-only mode and drifts in Ambient mode',
            {'stillDrift': viz_all['stillDrift'], 'ambDrift': viz_all['ambDrift']},
        )

        # W12 disappears on Play and returns on Stop (real pixels with muted tracks + SCI.D.lissa spy)
        R(r"""(() => {
          window.__scePrevMutes = S.tracks.map(t => !!t.m);
          window.__scePrevLoop = { loop: S.loop, ls: S.loopStart, le: S.loopEnd };
          for (const t of S.tracks) t.m = true;
          S.loop = true; S.loopStart = 0; S.loopEnd = 16;
          window.__sceOrigLissa = SCI.D.lissa;
          window.__sceLissaCalls = 0;
          SCI.D.lissa = function() { window.__sceLissaCalls++; return window.__sceOrigLissa.apply(this, arguments); };
          UI.lkMotion = 'signal'; lkApply();
          UI.scOn = true;
          stop(); pos = 0; start();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        R("window.__sceLissaCalls = 0; 0")
        pg.wait_for_timeout(200)
        pg.evaluate(WAIT_FRAME)
        play_chk = J(R, r"""(() => {
          const snap = window.__sceSnapViz();
          const off = window.__sceVizOff;
          const dp = snap.info.dp;
          const sp = snap.info.panes.find(p => p[0] === 'spec');
          const wv = snap.info.panes.find(p => p[0] === 'wave');
          const lissa = window.__sceDiffRect(snap, off, (sp[1] + sp[3] * .38) * dp, (sp[2] + sp[4] * .12) * dp, (sp[1] + sp[3] * .62) * dp, (sp[2] + sp[4] * .88) * dp);
          const ticks = window.__sceDiffRect(snap, off, sp[1] * dp, sp[2] * dp, (sp[1] + 15) * dp, (sp[2] + sp[4]) * dp);
          const waveDash = window.__sceWaveDashCheck(snap, off, wv);
          return { playOn: !!play.on, lissaCalls: window.__sceLissaCalls, lissaDiff: lissa.diff, ticksDiff: ticks.diff, waveTicks: waveDash.ticksHit };
        })()""")

        R("stop(); VZ.cols = []; window.__sceLissaCalls = 0; 0")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)
        stop_chk = J(R, r"""(() => {
          const snap = window.__sceSnapViz();
          const off = window.__sceVizOff;
          const dp = snap.info.dp;
          const sp = snap.info.panes.find(p => p[0] === 'spec');
          const wv = snap.info.panes.find(p => p[0] === 'wave');
          const lissa = window.__sceDiffRect(snap, off, (sp[1] + sp[3] * .38) * dp, (sp[2] + sp[4] * .12) * dp, (sp[1] + sp[3] * .62) * dp, (sp[2] + sp[4] * .88) * dp);
          const ticks = window.__sceDiffRect(snap, off, sp[1] * dp, sp[2] * dp, (sp[1] + 15) * dp, (sp[2] + sp[4]) * dp);
          const waveDash = window.__sceWaveDashCheck(snap, off, wv);
          // Restore tracks, loop & lissa
          SCI.D.lissa = window.__sceOrigLissa;
          S.tracks.forEach((t, i) => { t.m = !!window.__scePrevMutes[i]; });
          S.loop = window.__scePrevLoop.loop; S.loopStart = window.__scePrevLoop.ls; S.loopEnd = window.__scePrevLoop.le;
          UI.lkMotion = 'ambient'; lkApply();
          return { playOn: !!play.on, lissaCalls: window.__sceLissaCalls, lissaDiff: lissa.diff, ticksDiff: ticks.diff, waveTicks: waveDash.ticksHit, waveLit: waveDash.lit };
        })()""")
        ok(
            play_chk['playOn'] and play_chk['lissaCalls'] == 0
            and play_chk['lissaDiff'] == 0 and play_chk['ticksDiff'] == 0 and play_chk['waveTicks'] == 0,
            'pressing Play immediately clears W12 Lissajous, harmonic ticks and waveform amplitude ticks from Visualizer',
            play_chk,
        )
        ok(
            (not stop_chk['playOn']) and stop_chk['lissaCalls'] > 0
            and stop_chk['lissaDiff'] > 80 and stop_chk['ticksDiff'] >= 40
            and stop_chk['waveTicks'] == 3 and stop_chk['waveLit'] >= 20,
            'pressing Stop restores W12 Lissajous, harmonic ticks and waveform dashed zero line in Visualizer',
            stop_chk,
        )

        # Solo modes: 'spec', 'fft', 'wave', 'lev'
        solo_res = {}
        for mode in ('spec', 'fft', 'wave', 'lev'):
            R(f"UI.vizMode = '{mode}'; UI.lkMotion = 'signal'; lkApply(); UI.scOn = true; vizPaintBtns(); VZ.cols = []; 0")
            pg.wait_for_timeout(100)
            pg.evaluate(WAIT_FRAME)
            R("window.__sceSoloOn = window.__sceSnapViz(); UI.scOn = false; 0")
            pg.wait_for_timeout(100)
            pg.evaluate(WAIT_FRAME)
            R("window.__sceSoloOff = window.__sceSnapViz(); UI.scOn = true; 0")
            solo_res[mode] = J(R, r"""(() => {
              const on = window.__sceSoloOn, off = window.__sceSoloOff, dp = on.info.dp;
              const p = on.info.panes[0];
              const full = window.__sceDiffRect(on, off, p[1] * dp, p[2] * dp, (p[1] + p[3]) * dp, (p[2] + p[4]) * dp);
              return { diff: full.diff, cyan: full.cyan, amber: full.amber, white: full.white };
            })()""")
        ok(
            solo_res['spec']['diff'] > 120 and solo_res['spec']['cyan'] > 60 and solo_res['spec']['amber'] >= 40
            and solo_res['fft']['diff'] > 120 and solo_res['fft']['amber'] > 100
            and solo_res['wave']['diff'] > 50 and solo_res['lev']['diff'] == 0,
            'solo Visualizer modes render W12 in spec, fft and wave panes and leave lev untouched',
            solo_res,
        )

        # Live Visualizer in Light performance mode (body.lite): zero W12 pixels
        R("UI.vizMode = 'all'; UI.lkMotion = 'ambient'; lkApply(); UI.scOn = true; vizPaintBtns(); pmSetStop(1); 0")
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceLiteOn = window.__sceSnapViz(); UI.scOn = false; 0")
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
        lite_viz = J(R, r"""(() => {
          const on = window.__sceLiteOn, off = window.__sceSnapViz();
          const d = window.__sceDiffRect(on, off, 0, 0, on.info.cw, on.info.ch);
          return { lite: document.body.classList.contains('lite'), diff: d.diff };
        })()""")
        R("UI.scOn = true; pmSetOn(false); UI.viz = false; vizApply(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        viz_closed = J(R, "({ raf: VZ.raf, elInDom: !!document.getElementById('vizp') })")
        ok(
            lite_viz['lite'] and lite_viz['diff'] == 0 and viz_closed['raf'] == 0 and not viz_closed['elInDom'],
            'Light performance mode suppresses W12 in live Visualizer, and closing Visualizer stops VZ.raf and detaches #vizp',
            {'liteViz': lite_viz, 'closed': viz_closed},
        )

        # =====================================================================
        # 4. W13 file drag field (#scDgC, scDg, OV7 cooperation, real pixels)
        # =====================================================================
        base_views = J(R, "SCI.views()")
        # Pick a clean pointer position inside #arr, well right of X0 on row 0
        arr_geo = J(R, r"""(() => {
          const r = arr.getBoundingClientRect(), z = ZOOM || 1;
          return {
            left: r.left, top: r.top, width: r.width, height: r.height, z,
            x0: X0, ay: AY, th: V.th,
            px1: Math.round(r.left + (X0 + 260) * z),
            py1: Math.round(r.top + (AY + V.th * 0.5) * z),
            px2: Math.round(r.left + (X0 + 460) * z),
            py2: Math.round(r.top + (AY + V.th * 1.5) * z),
            pxNear: Math.round(r.left + (X0 + 10) * z),
          };
        })()""")

        # 4a. Non-file dragover ignored
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, false); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        non_file = J(R, "({ exists: !!document.getElementById('scDgC'), v: !!scDg.v, views: SCI.views() })")
        ok(
            (not non_file['exists']) and (not non_file['v']) and non_file['views'] == base_views,
            'non-file dragover on #arr is ignored (no #scDgC created, SCI.views unchanged)',
            non_file,
        )

        # 4b. File dragover on #arr in Ambient mode + SCI.D.field geometry spy + real pixels
        R(r"""(() => {
          window.__sceOrigField = SCI.D.field;
          window.__sceFieldCalls = [];
          SCI.D.field = function(g, cx, cy, R, rot, t, k, o) {
            window.__sceFieldCalls.push({ cx, cy, R, rot, t, k, L: o && o.L ? o.L.slice() : null, a: o ? o.a : null });
            return window.__sceOrigField.apply(this, arguments);
          };
          return 0;
        })()""")
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        dg1 = J(R, r"""(() => {
          const scan = window.__sceScanDg();
          const last = window.__sceFieldCalls[window.__sceFieldCalls.length - 1] || null;
          const o = OV7.el, z = ZOOM || 1;
          const tx = o ? parseFloat(o.children[0].style.left) : NaN;
          const ry = o ? parseFloat(o.children[0].style.top) : NaN;
          const rh = o ? parseFloat(o.children[0].style.height) : NaN;
          const px = scDg.ev ? scDg.ev.clientX / z : NaN;
          const py = scDg.ev ? scDg.ev.clientY / z : NaN;
          const ly = ry + rh / 2, dx = tx - px, dy = ly - py, d = Math.hypot(dx, dy);
          return {
            scan,
            callCount: window.__sceFieldCalls.length,
            last,
            exp: { cx: (px + tx) / 2, cy: (py + ly) / 2, R: d / 2.2, rot: Math.atan2(dy, dx), d },
          };
        })()""")
        sc1 = dg1['scan']
        last1 = dg1['last']
        exp1 = dg1['exp']
        ok(
            sc1['exists'] and sc1['inBody'] and sc1['sameRef'] and sc1['hasView'] and sc1['hasEv']
            and sc1['ovOn'] and sc1['views'] == base_views + 1 and sc1['running']
            and sc1['pos'] == 'fixed' and sc1['pe'] == 'none' and sc1['z'] == '8999' and sc1['ovZ'] == '9000'
            and sc1['display'] == 'block',
            'file dragover on #arr mounts #scDgC beneath #ov7 (z 8999 < 9000) with 1 moving SCI view in Ambient mode',
            sc1,
        )
        ok(
            dg1['callCount'] > 0 and last1 is not None
            and abs(last1['cx'] - exp1['cx']) < 1.0 and abs(last1['cy'] - exp1['cy']) < 1.0
            and abs(last1['R'] - exp1['R']) < 1.0 and abs(last1['rot'] - exp1['rot']) < 1e-3
            and abs(last1['k'] - 0.45) < 1e-6 and last1['L'] == [0.3, 0.5, 0.8, 1.2]
            and abs(last1['a'] - 0.36) < 1e-6,
            'W13 calls SCI.D.field between pointer and OV7 row start with exact midpoint, R=d/2.2, angle and shells',
            {'last': last1, 'exp': exp1},
        )
        ok(
            sc1['nonZero'] > 80 and sc1['blue'] > 60 and sc1['orange'] >= 4,
            '#scDgC paints real blue dipole field lines and orange charge dots during file dragover',
            {'nonZero': sc1['nonZero'], 'blue': sc1['blue'], 'orange': sc1['orange'], 'cx': sc1['cx'], 'cy': sc1['cy']},
        )

        # 4c. Moving pointer shifts dipole field midpoint and pixels
        R(f"window.__sceFieldCalls = []; window.__sceDragOver({arr_geo['px2']}, {arr_geo['py2']}, true); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        dg2 = J(R, "({ scan: window.__sceScanDg(), last: window.__sceFieldCalls[window.__sceFieldCalls.length - 1] || null })")
        ok(
            dg2['last'] is not None and dg2['scan']['nonZero'] > 80
            and abs(dg2['last']['cx'] - last1['cx']) > 60
            and abs(dg2['last']['cy'] - last1['cy']) > 15
            and abs(dg2['scan']['cx'] - sc1['cx']) > 40,
            'moving file dragover pointer shifts W13 dipole geometry and rendered pixels',
            {'cx1': last1['cx'], 'cx2': dg2['last']['cx'] if dg2['last'] else None,
             'pxCx1': sc1['cx'], 'pxCx2': dg2['scan']['cx']},
        )

        # 4d. Distance < 30 px guard clears canvas without destroying scDg.v
        R(f"window.__sceFieldCalls = []; window.__sceDragOver({arr_geo['pxNear']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        dg_near = J(R, "({ scan: window.__sceScanDg(), calls: window.__sceFieldCalls.length })")
        ok(
            dg_near['scan']['exists'] and dg_near['scan']['hasView'] and dg_near['scan']['ovOn']
            and dg_near['calls'] == 0 and dg_near['scan']['nonZero'] == 0,
            'W13 draws nothing (clears #scDgC) when pointer is within 30 px of row start while keeping view alive',
            dg_near,
        )

        # 4e. Internal dragleave (relatedTarget inside #arr) does NOT tear down #scDgC
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        R("window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: arr })); 0")
        pg.wait_for_timeout(40)
        inner_leave = J(R, "({ exists: !!document.getElementById('scDgC'), hasView: !!scDg.v })")
        ok(
            inner_leave['exists'] and inner_leave['hasView'],
            'dragleave with relatedTarget inside #arr keeps #scDgC alive',
            inner_leave,
        )

        # Restore SCI.D.field spy
        R("SCI.D.field = window.__sceOrigField; 0")

        # 4f. All 4 teardown triggers: Escape, external dragleave, dragend, drop
        teardowns = {}
        triggers = [
            ('escape', "document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true }))"),
            ('dragleave', "window.dispatchEvent(new DragEvent('dragleave', { bubbles: true, relatedTarget: null }))"),
            ('dragend', "window.dispatchEvent(new DragEvent('dragend', { bubbles: true }))"),
            ('drop', "window.dispatchEvent(new DragEvent('drop', { bubbles: true }))"),
        ]
        for name, js_trig in triggers:
            R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
            pg.wait_for_timeout(80)
            pg.evaluate(WAIT_FRAME)
            before = J(R, "({ exists: !!document.getElementById('scDgC'), hasView: !!scDg.v })")
            R(js_trig + "; 0")
            pg.wait_for_timeout(60)
            after = J(R, "({ exists: !!document.getElementById('scDgC'), hasView: !!scDg.v, cv: !!scDg.cv, ev: !!scDg.ev, views: SCI.views() })")
            teardowns[name] = {'before': before, 'after': after}
        ok(
            all(
                v['before']['exists'] and v['before']['hasView']
                and (not v['after']['exists']) and (not v['after']['hasView'])
                and (not v['after']['cv']) and (not v['after']['ev'])
                and v['after']['views'] == base_views
                for v in teardowns.values()
            ),
            'Escape, external dragleave, dragend and drop each remove #scDgC, stop scDg.v and restore SCI.views()',
            {k: v['after'] for k, v in teardowns.items()},
        )

        # 4g. Still mode (Signal-only): draws on dragover without keeping SCI timer running, updates on move
        R("UI.lkMotion = 'signal'; lkApply(); 0")
        pg.wait_for_timeout(60)
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        st1 = J(R, "window.__sceScanDg()")
        R(f"window.__sceDragOver({arr_geo['px2']}, {arr_geo['py2']}, true); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        st2 = J(R, "window.__sceScanDg()")
        R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); UI.lkMotion = 'ambient'; lkApply(); 0")
        pg.wait_for_timeout(60)
        ok(
            st1['exists'] and st1['nonZero'] > 80 and (not st1['running'])
            and st2['nonZero'] > 80 and (not st2['running'])
            and abs(st2['cx'] - st1['cx']) > 40,
            'in Signal-only (still) mode W13 renders and tracks pointer moves without running SCI animation timer',
            {'st1': (st1['nonZero'], st1['running'], st1['cx']), 'st2': (st2['nonZero'], st2['running'], st2['cx'])},
        )

        # 4h. UI.scOn = false suppresses W13 while #ov7 still works
        R("UI.scOn = false; 0")
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        sc_off_dg = J(R, "({ exists: !!document.getElementById('scDgC'), hasView: !!scDg.v, ovOn: !!(OV7.el && OV7.el.classList.contains('on')) })")
        R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); UI.scOn = true; 0")
        pg.wait_for_timeout(60)
        ok(
            (not sc_off_dg['exists']) and (not sc_off_dg['hasView']) and sc_off_dg['ovOn'],
            'UI.scOn=false prevents #scDgC creation during file dragover while #ov7 still shows',
            sc_off_dg,
        )

        # 4i. Light performance mode (body.lite) suppresses W13 before and during drag
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(80)
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        lite_before = J(R, "({ exists: !!document.getElementById('scDgC'), hasView: !!scDg.v, ovOn: !!(OV7.el && OV7.el.classList.contains('on')) })")
        R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); pmSetOn(false); 0")
        pg.wait_for_timeout(80)
        # Toggle body.lite mid-drag
        R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(80)
        lite_mid = J(R, "({ exists: !!document.getElementById('scDgC'), display: document.getElementById('scDgC') ? getComputedStyle(document.getElementById('scDgC')).display : null, lv13: SCI.level('W13') })")
        R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); pmSetOn(false); 0")
        pg.wait_for_timeout(80)
        ok(
            (not lite_before['exists']) and (not lite_before['hasView']) and lite_before['ovOn']
            and lite_mid['exists'] and lite_mid['display'] == 'none' and lite_mid['lv13'] == 0,
            'Light performance mode blocks #scDgC creation before drag and hides an active #scDgC via CSS',
            {'before': lite_before, 'mid': lite_mid},
        )

        # =====================================================================
        # 5. 90% interface scale (ZOOM=0.9) and Light theme (tm-light)
        # =====================================================================
        R("UI.scale = 90; applyScale(); UI.viz = true; UI.vizDock = 'bottom'; UI.vizH = 220; UI.vizMode = 'all'; UI.lkMotion = 'signal'; lkApply(); UI.scOn = true; vizApply(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        R("window.__sce90On = window.__sceSnapViz(); UI.scOn = false; 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        w12_90 = J(R, r"""(() => {
          const on = window.__sce90On, off = window.__sceSnapViz();
          const d = window.__sceDiffRect(on, off, 0, 0, on.info.cw, on.info.ch);
          return { zoom: ZOOM, diff: d.diff };
        })()""")
        R("UI.scOn = true; UI.viz = false; vizApply(); 0")
        pg.wait_for_timeout(80)

        # W13 at 90% scale: verify coordinate division by ZOOM
        R(r"""(() => {
          window.__sceOrigField = SCI.D.field;
          window.__sceFieldCalls = [];
          SCI.D.field = function(g, cx, cy, R, rot, t, k, o) {
            window.__sceFieldCalls.push({ cx, cy, R, rot });
            return window.__sceOrigField.apply(this, arguments);
          };
          const r = arr.getBoundingClientRect(), z = ZOOM || 1;
          window.__sce90Pt = { x: Math.round(r.left + (X0 + 260) * z), y: Math.round(r.top + (AY + V.th * 0.5) * z) };
          window.__sceDragOver(window.__sce90Pt.x, window.__sce90Pt.y, true);
          return 0;
        })()""")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        R("window.__sceDragOver(window.__sce90Pt.x, window.__sce90Pt.y, true); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        w13_90 = J(R, r"""(() => {
          const scan = window.__sceScanDg();
          const last = window.__sceFieldCalls[window.__sceFieldCalls.length - 1] || null;
          const o = OV7.el, z = ZOOM || 1;
          const tx = o ? parseFloat(o.children[0].style.left) : NaN;
          const ry = o ? parseFloat(o.children[0].style.top) : NaN;
          const rh = o ? parseFloat(o.children[0].style.height) : NaN;
          const px = window.__sce90Pt.x / z, py = window.__sce90Pt.y / z, ly = ry + rh / 2;
          SCI.D.field = window.__sceOrigField;
          return { zoom: z, nonZero: scan.nonZero, last, expCx: (px + tx) / 2, expCy: (py + ly) / 2 };
        })()""")
        R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); UI.scale = 100; applyScale(); UI.lkMotion = 'ambient'; lkApply(); 0")
        pg.wait_for_timeout(120)
        ok(
            abs(w12_90['zoom'] - 0.9) < 1e-2 and w12_90['diff'] > 120
            and abs(w13_90['zoom'] - 0.9) < 1e-2 and w13_90['nonZero'] > 80
            and w13_90['last'] is not None
            and abs(w13_90['last']['cx'] - w13_90['expCx']) < 1.0
            and abs(w13_90['last']['cy'] - w13_90['expCy']) < 1.0,
            'at 90% interface scale (ZOOM=0.9), W12 renders cleanly and W13 divides pointer coordinates by ZOOM',
            {'w12': w12_90, 'w13': w13_90},
        )

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__scePrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(220)
            R("UI.viz = true; UI.vizDock = 'bottom'; UI.vizH = 220; UI.vizMode = 'all'; UI.lkMotion = 'signal'; lkApply(); UI.scOn = true; vizApply(); 0")
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            R("window.__sceLtOn = window.__sceSnapViz(); UI.scOn = false; 0")
            pg.wait_for_timeout(100)
            pg.evaluate(WAIT_FRAME)
            lt_w12 = J(R, "window.__sceDiffRect(window.__sceLtOn, window.__sceSnapViz(), 0, 0, window.__sceLtOn.info.cw, window.__sceLtOn.info.ch).diff")
            R("UI.scOn = true; UI.viz = false; vizApply(); 0")
            pg.wait_for_timeout(80)
            R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
            pg.wait_for_timeout(80)
            pg.evaluate(WAIT_FRAME)
            R(f"window.__sceDragOver({arr_geo['px1']}, {arr_geo['py1']}, true); 0")
            pg.wait_for_timeout(100)
            pg.evaluate(WAIT_FRAME)
            lt_w13 = J(R, "window.__sceScanDg().nonZero")
            R("document.dispatchEvent(new KeyboardEvent('keydown', { key: 'Escape', bubbles: true })); if (window.__scePrevTm && window.__scePrevTm.id) lfTmPick(window.__scePrevTm.id, window.__scePrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(180)
            ok(
                lt_w12 > 120 and lt_w13 > 80,
                'Light theme (tm-light) renders both W12 idle Visualizer and W13 drag field cleanly',
                {'w12Diff': lt_w12, 'w13NonZero': lt_w13},
            )

        # =====================================================================
        # 6. Restore baseline state & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          scDgOff();
          ov7Hide();
          const sv = window.__sceSave;
          if (sv) {
            UI.viz = sv.viz;
            UI.vizDock = sv.vizDock;
            UI.vizH = sv.vizH;
            UI.vizMode = sv.vizMode;
            UI.scOn = sv.scOn;
            if (sv.scW === undefined) delete UI.scW; else UI.scW = sv.scW;
            UI.lkMotion = sv.lkMotion;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            applyScale();
            lkApply();
            pmApply();
            vizApply();
          }
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        ctx.close()
        b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
