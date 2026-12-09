#!/usr/bin/env python3
# for: task GEM-30
# target: task SC-F (lane G, science look: W9 freeze stamp, W4 Settings header, v0.470)
"""Task SC-F (lane G, science look — W9 freeze stamp & W4 Settings header):
   - Presence, defaults, CSS & initial rest state:
     * SCI_DEF.W9 === 'faint', SCI_DEF.W4 === 'faint', SCI_DEF.W3 === 'off' (user's pick),
       SCI_DEF.W14 === 'off'; SCI.level('W9') === 0.45, SCI.level('W4') === 0.45,
       SCI.level('W3') === 0 in normal dark mode.
     * scFzOn, scFzOff, scStHead exist; at rest neither #scFzC nor #set .scStCv is in DOM
       (scFzC === null, scStV === null).
     * CSS rules for #scFzC (fixed fullscreen, pointer-events:none, z-index:99999,
       display:none in body.lite), #set .setw (isolation:isolate, position:relative),
       and #set .scStCv (position:absolute, inset:0, pointer-events:none, z-index:-1,
       display:none in body.lite).
   - W9 direct scFzOn() canvas 2D geometry contract (spy on getContext):
     * Default faint (k=0.45): 4 amber corner L-brackets (L=22, m=12) and 4 edge centre
       crosses (rgba(255,182,39,0.360), lw=1); dashed orbit circle ([2,2], reset to [],
       rgba(110,160,255,0.315), r=7 at (cx-62, cy=h-36)); orange body dot (r=1.8 at
       angle -0.9, rgba(255,196,60,0.900)); label 'HOLD · IN BACKGROUND' at (cx-48, cy),
       9px JetBrains Mono, left/middle, letterSpacing 0.12em, rgba(255,182,39,0.427).
     * Normal override (UI.scW={W9:'normal'}, k=1): alphas scale to 0.800 / 0.700 / 0.950.
     * Guards: UI.scOn=false, UI.scW={W9:'off'}, and body.lite create no #scFzC;
       double scFzOn() is idempotent; scFzOff() removes #scFzC cleanly and is idempotent.
   - W9 live pixels & AO background freeze lifecycle (aoLevel / aoFront + emulated blur):
     * aoLevel(1) does not show #scFzC; aoLevel(2) creates #scFzC with zero extra SCI views,
       renders real amber pixels at all 4 corners and all 4 edge midpoints, renders blue
       orbit + orange dot + amber text at bottom centre, and keeps viewport centre clear.
     * While frozen at level 2, pixel hash and SCI.frames() stay completely unchanged.
     * Returning via aoLevel(1) or aoFront() removes #scFzC at once.
     * Emulated background blur (nothing playing) reaches AOS.lv===2 and shows #scFzC
       automatically, then focus/front removes #scFzC at once; blurring while playing
       holds at AOS.lv===1 without showing #scFzC.
     * Light performance mode (body.lite) hides an active #scFzC via CSS and blocks new
       #scFzC creation when entering level 2.
   - W4 Settings header orbit corner (openSettings, scStHead, scStV, #set .scStCv):
     * Opening Settings prepends <canvas class="sciv scStCv"> as firstElementChild of
       #set .sheet, creates still SCI.view (place:'W4', move:false), and keeps text/close
       button interactive above z-index:-1 (pointer-events:none).
     * Spy on SCI.D.corner verifies exact arguments: cx=w+14, cy=-14, W=min(340, w*0.42),
       kEff=min(1, k*1.6) (0.72 at faint, 1.0 at normal), t=3.
     * Real pixels on #set .scStCv appear in the top-right orbit corner (blue rings/ticks)
       while the bottom-left area stays completely clear.
     * Still view: zero ongoing SCI timer (SCI.running()===false) and zero extra frames
       over 350 ms even in Ambient motion mode; closing and reopening Settings keeps the
       single canvas without duplicating it.
     * UI.scOn=false clears #set .scStCv to 0 pixels and UI.scOn=true restores it;
       Light performance mode (body.lite) hides #set .scStCv via CSS and drops SCI.level('W4')
       to 0, and returning to normal restores display and pixels.
   - 90% interface scale (ZOOM=0.9) and Light theme (tm-light):
     * Both W9 (#scFzC) and W4 (#set .scStCv) scale and render cleanly without errors.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskSC_F.py [index.html] [out dir]"""
import sys, os, json, math, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function scFzOn(' not in SRC or 'function scStHead(' not in SRC:
    print('SC-F is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  const T = window.__scfAo = { hidden: false, focus: true };
  Object.defineProperty(Document.prototype, 'visibilityState', { configurable: true, get() { return T.hidden ? 'hidden' : 'visible'; } });
  Object.defineProperty(Document.prototype, 'hidden', { configurable: true, get() { return T.hidden; } });
  Document.prototype.hasFocus = function() { return T.focus && !T.hidden; };
  window.__scfGo = function(kind) {
    if (kind === 'front') {
      T.hidden = false; T.focus = true;
      document.dispatchEvent(new Event('visibilitychange'));
      window.dispatchEvent(new Event('pageshow'));
      window.dispatchEvent(new Event('focus'));
    } else if (kind === 'blur') {
      T.focus = false;
      window.dispatchEvent(new Event('blur'));
      document.documentElement.dispatchEvent(new MouseEvent('mouseleave'));
    }
  };
  if (!sessionStorage.getItem('scfi')) {
    sessionStorage.setItem('scfi', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({ order: ['arr', 'fx', 'tr', 'map'], splash: false, lat3: 1, glassChecked: 1 }));
  }
})();"""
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
    pg.wait_for_timeout(2000)
    return b, ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


HELPERS_JS = r"""(() => {
  window.__scfSpyCtx = function() {
    const ops = { transforms: [], strokes: [], fills: [], arcs: [], texts: [], dashes: [] };
    let path = [], dash = [], lastArc = null;
    const ctx = {
      lineWidth: 1,
      strokeStyle: '',
      fillStyle: '',
      font: '',
      textAlign: 'left',
      textBaseline: 'alphabetic',
      letterSpacing: '0px',
      setTransform(a, b, c, d, e, f) { ops.transforms.push([a, b, c, d, e, f]); },
      save() {},
      restore() {},
      setLineDash(d) {
        dash = Array.isArray(d) ? d.slice() : [];
        ops.dashes.push(dash.slice());
      },
      beginPath() { path = []; lastArc = null; },
      moveTo(x, y) { path.push(['M', x, y]); },
      lineTo(x, y) { path.push(['L', x, y]); },
      arc(x, y, r, a0, a1) {
        lastArc = { x, y, r, a0, a1 };
        path.push(['A', x, y, r, a0, a1]);
        ops.arcs.push({ x, y, r, a0, a1, strokeStyle: this.strokeStyle, fillStyle: this.fillStyle, dash: dash.slice() });
      },
      fill() {
        ops.fills.push({ style: this.fillStyle, arc: lastArc ? Object.assign({}, lastArc) : null });
      },
      stroke() {
        ops.strokes.push({
          style: this.strokeStyle,
          lw: this.lineWidth,
          dash: dash.slice(),
          pts: path.slice(),
          arc: lastArc ? Object.assign({}, lastArc) : null,
        });
      },
      fillText(s, x, y) {
        ops.texts.push({
          s, x, y,
          style: this.fillStyle,
          align: this.textAlign,
          baseline: this.textBaseline,
          font: this.font,
          ls: this.letterSpacing,
        });
      },
    };
    return { ctx, ops };
  };

  window.__scfScanRect = function(cv, x0, y0, x1, y1) {
    if (!cv || !cv.width || !cv.height) return { nonZero: 0, amber: 0, blue: 0, orange: 0, maxA: 0 };
    const cw = cv.width, ch = cv.height;
    const scX = cv.clientWidth ? cw / cv.clientWidth : 1;
    const scY = cv.clientHeight ? ch / cv.clientHeight : 1;
    const ix0 = Math.max(0, Math.floor(x0 * scX));
    const iy0 = Math.max(0, Math.floor(y0 * scY));
    const ix1 = Math.min(cw, Math.ceil(x1 * scX));
    const iy1 = Math.min(ch, Math.ceil(y1 * scY));
    if (ix1 <= ix0 || iy1 <= iy0) return { nonZero: 0, amber: 0, blue: 0, orange: 0, maxA: 0 };
    const d = cv.getContext('2d').getImageData(ix0, iy0, ix1 - ix0, iy1 - iy0).data;
    let nonZero = 0, amber = 0, blue = 0, orange = 0, maxA = 0;
    for (let i = 0; i < d.length; i += 4) {
      const r = d[i], g = d[i + 1], b = d[i + 2], a = d[i + 3];
      if (a >= 6) {
        nonZero++;
        if (a > maxA) maxA = a;
        if (r > b + 40 && g > b + 20) amber++;
        if (b > r + 20 && b > g) blue++;
        if (r > b + 50 && g > b + 35 && a >= 80) orange++;
      }
    }
    return { nonZero, amber, blue, orange, maxA };
  };

  window.__scfHashCanvas = function(cv) {
    if (!cv || !cv.width || !cv.height) return null;
    const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
    let h = 2166136261 >>> 0, nz = 0;
    for (let i = 0; i < d.length; i += 4) {
      if (d[i + 3] > 0) nz++;
      h = Math.imul(h ^ d[i] ^ (d[i + 1] << 8) ^ (d[i + 2] << 16) ^ (d[i + 3] << 24), 16777619) >>> 0;
    }
    return { hash: h, nz, cw: cv.width, ch: cv.height };
  };

  window.__scfScanFz = function() {
    const cv = document.getElementById('scFzC');
    if (!cv) return { exists: false, refNull: scFzC === null };
    const cs = getComputedStyle(cv);
    const w = cv.clientWidth, h = cv.clientHeight;
    const m = 12, L = 22, cx = w / 2, cy = h - m - 24;
    return {
      exists: true,
      inBody: cv.parentElement === document.body,
      sameRef: scFzC === cv,
      w, h, cw: cv.width, ch: cv.height,
      pos: cs.position, pe: cs.pointerEvents, z: cs.zIndex, display: cs.display,
      tl: window.__scfScanRect(cv, m - 2, m - 2, m + L + 3, m + L + 3),
      tr: window.__scfScanRect(cv, w - m - L - 3, m - 2, w - m + 3, m + L + 3),
      bl: window.__scfScanRect(cv, m - 2, h - m - L - 3, m + L + 3, h - m + 3),
      br: window.__scfScanRect(cv, w - m - L - 3, h - m - L - 3, w - m + 3, h - m + 3),
      topMid: window.__scfScanRect(cv, w / 2 - 6, m - 6, w / 2 + 7, m + 7),
      botMid: window.__scfScanRect(cv, w / 2 - 6, h - m - 6, w / 2 + 7, h - m + 7),
      leftMid: window.__scfScanRect(cv, m - 6, h / 2 - 6, m + 7, h / 2 + 7),
      rightMid: window.__scfScanRect(cv, w - m - 6, h / 2 - 6, w - m + 7, h / 2 + 7),
      orbit: window.__scfScanRect(cv, cx - 72, cy - 10, cx - 52, cy + 10),
      label: window.__scfScanRect(cv, cx - 50, cy - 10, cx + 120, cy + 10),
      center: window.__scfScanRect(cv, w * 0.35, h * 0.35, w * 0.65, h * 0.65),
    };
  };

  window.__scfScanSt = function() {
    const sh = document.querySelector('#set .sheet');
    const cv = document.querySelector('#set .scStCv');
    if (!sh || !cv) return { exists: false, shExists: !!sh, hasV: !!scStV };
    const cs = getComputedStyle(cv);
    const shCs = getComputedStyle(sh);
    const rCv = cv.getBoundingClientRect();
    const rSh = sh.getBoundingClientRect();
    const w = cv.clientWidth, h = cv.clientHeight;
    const W = Math.min(340, w * 0.42);
    return {
      exists: true,
      count: document.querySelectorAll('#set .scStCv').length,
      firstChild: sh.firstElementChild === cv,
      sameRef: !!(scStV && scStV.cv === cv),
      viewOn: !!(scStV && scStV.on),
      viewPlace: scStV ? scStV.place : null,
      viewMove: scStV ? scStV.move : null,
      viewDrawn: scStV ? scStV.drawn : null,
      viewK: scStV ? scStV.k : null,
      viewFr: scStV ? scStV.fr : null,
      w, h, cw: cv.width, ch: cv.height,
      dw: Math.abs(rCv.width - rSh.width),
      dh: Math.abs(rCv.height - rSh.height),
      pos: cs.position, pe: cs.pointerEvents, z: cs.zIndex, display: cs.display,
      shIso: shCs.isolation, shPos: shCs.position,
      topRight: window.__scfScanRect(cv, Math.max(0, w - W), 0, w, Math.min(h, W)),
      botLeft: window.__scfScanRect(cv, 0, Math.min(h, W + 40), Math.max(0, w - W - 40), h),
      all: window.__scfScanRect(cv, 0, 0, w, h),
    };
  };

  return 0;
})()"""

DIRECT_W9_JS = r"""(() => {
  const prevOn = UI.scOn;
  const prevW = UI.scW ? Object.assign({}, UI.scW) : undefined;
  const prevLite = document.body.classList.contains('lite');
  scFzOff();
  UI.scOn = true;
  delete UI.scW;
  document.body.classList.remove('lite');

  function runSpy() {
    scFzOff();
    const spy = window.__scfSpyCtx();
    const origGetCtx = HTMLCanvasElement.prototype.getContext;
    let cw = 0, ch = 0, clientW = 0, clientH = 0, created = false;
    HTMLCanvasElement.prototype.getContext = function(type) {
      if (this.id === 'scFzC' && type === '2d') {
        created = true;
        cw = this.width; ch = this.height;
        clientW = this.clientWidth; clientH = this.clientHeight;
        return spy.ctx;
      }
      return origGetCtx.apply(this, arguments);
    };
    try {
      scFzOn();
    } finally {
      HTMLCanvasElement.prototype.getContext = origGetCtx;
    }
    const domCount = document.querySelectorAll('#scFzC').length;
    scFzOff();
    return { created, domCount, cw, ch, w: clientW, h: clientH, ops: spy.ops };
  }

  const faint = runSpy();
  UI.scW = { W9: 'normal' };
  const normal = runSpy();

  // Guards: UI.scOn=false, W9='off', body.lite
  delete UI.scW;
  UI.scOn = false;
  scFzOn();
  const guardScOff = { exists: !!document.getElementById('scFzC'), refNull: scFzC === null };

  UI.scOn = true;
  UI.scW = { W9: 'off' };
  scFzOn();
  const guardW9Off = { exists: !!document.getElementById('scFzC'), refNull: scFzC === null };

  delete UI.scW;
  document.body.classList.add('lite');
  scFzOn();
  const guardLite = { exists: !!document.getElementById('scFzC'), refNull: scFzC === null };
  document.body.classList.remove('lite');

  // Idempotency of scFzOn & scFzOff
  scFzOn();
  const cv1 = scFzC;
  scFzOn();
  const idemOn = { count: document.querySelectorAll('#scFzC').length, same: scFzC === cv1 };
  scFzOff();
  scFzOff();
  const idemOff = { count: document.querySelectorAll('#scFzC').length, refNull: scFzC === null };

  // Restore
  UI.scOn = prevOn;
  if (prevW === undefined) delete UI.scW; else UI.scW = prevW;
  if (prevLite) document.body.classList.add('lite');
  return { faint, normal, guardScOff, guardW9Off, guardLite, idemOn, idemOff };
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        R(HELPERS_JS)

        # Save baseline UI & AO settings so we leave the app clean
        R(r"""(() => {
          window.__scfSave = {
            scOn: UI.scOn,
            scW: UI.scW ? Object.assign({}, UI.scW) : undefined,
            lkMotion: UI.lkMotion,
            scale: UI.scale,
            pm: UI.pm ? Object.assign({}, UI.pm) : undefined,
            liteMan: UI.liteMan,
            aoFreeze: UI.aoFreeze,
            keepAwake: UI.keepAwake,
            aog: { boot: AOG.boot, db: AOG.db, grace: AOG.grace, ring: AOG.ring },
          };
          UI.scOn = true;
          delete UI.scW;
          UI.lkMotion = 'ambient';
          AT.reduce = false;
          lkApply();
          return 0;
        })()""")
        pg.wait_for_timeout(120)

        # =====================================================================
        # 1. Presence, defaults, CSS & initial rest state
        # =====================================================================
        pres = J(R, r"""(() => {
          const cssRules = [];
          for (const ss of document.styleSheets) {
            try {
              for (const r of ss.cssRules) {
                const t = r.cssText || '';
                if (t.includes('#scFzC') || t.includes('.scStCv') || t.includes('#set .setw')) cssRules.push(t);
              }
            } catch (e) {}
          }
          return {
            defW9: SCI_DEF.W9,
            defW4: SCI_DEF.W4,
            defW3: SCI_DEF.W3,
            defW14: SCI_DEF.W14,
            lvW9: SCI.level('W9'),
            lvW4: SCI.level('W4'),
            lvW3: SCI.level('W3'),
            hasFzOn: typeof scFzOn === 'function',
            hasFzOff: typeof scFzOff === 'function',
            hasStHead: typeof scStHead === 'function',
            fzAtRest: !document.getElementById('scFzC') && scFzC === null,
            stAtRest: !document.querySelector('#set .scStCv') && scStV === null,
            setHidden: !!document.getElementById('set').hidden,
            hasFzCss: cssRules.some(t => t.includes('#scFzC') && t.includes('99999')),
            hasFzLiteCss: cssRules.some(t => t.includes('lite') && t.includes('#scFzC') && t.includes('none')),
            hasStIsoCss: cssRules.some(t => t.includes('#set .setw') && t.includes('isolate')),
            hasStZCss: cssRules.some(t => t.includes('.scStCv') && t.includes('-1')),
          };
        })()""")
        ok(
            pres['defW9'] == 'faint' and pres['defW4'] == 'faint'
            and pres['defW3'] == 'off' and pres['defW14'] == 'off'
            and abs(pres['lvW9'] - 0.45) < 1e-6 and abs(pres['lvW4'] - 0.45) < 1e-6
            and pres['lvW3'] == 0,
            'SCI_DEF defaults W9=faint, W4=faint, W3=off, W14=off with expected SCI.level()',
            pres,
        )
        ok(
            pres['hasFzOn'] and pres['hasFzOff'] and pres['hasStHead']
            and pres['fzAtRest'] and pres['stAtRest'] and pres['setHidden']
            and pres['hasFzCss'] and pres['hasFzLiteCss']
            and pres['hasStIsoCss'] and pres['hasStZCss'],
            'SC-F functions, CSS rules, and clean resting state (neither #scFzC nor .scStCv in DOM)',
            pres,
        )

        # =====================================================================
        # 2. W9 direct scFzOn() canvas 2D geometry contract
        # =====================================================================
        w9d = J(R, DIRECT_W9_JS)
        ft = w9d['faint']
        w, h = ft['w'], ft['h']
        cx, cy = w / 2.0, h - 12.0 - 24.0
        strokes = ft['ops']['strokes']
        s0 = strokes[0] if len(strokes) > 0 else {}
        s1 = strokes[1] if len(strokes) > 1 else {}
        fills = ft['ops']['fills']
        f0 = fills[0] if len(fills) > 0 else {}
        texts = ft['ops']['texts']
        t0 = texts[0] if len(texts) > 0 else {}

        # Verify 4 corner brackets + 4 edge centre crosshairs = 28 path ops in stroke 0
        pts0 = s0.get('pts', [])
        exp_tl = [['M', 34.5, 12.5], ['L', 12.5, 12.5], ['L', 12.5, 34.5]]
        exp_br = [['M', w - 34 + 0.5, h - 12 + 0.5], ['L', w - 12 + 0.5, h - 12 + 0.5], ['L', w - 12 + 0.5, h - 34 + 0.5]]
        ok(
            ft['created'] and ft['domCount'] == 1 and w >= 1200 and h >= 700
            and len(strokes) == 2
            and s0.get('style') == 'rgba(255,182,39,0.360)' and s0.get('lw') == 1 and s0.get('dash') == []
            and len(pts0) == 28
            and pts0[0:3] == exp_tl and pts0[9:12] == exp_br,
            'W9 scFzOn() faint draws 4 amber corner brackets (L=22, m=12) + 4 edge centre crosses',
            {'w': w, 'h': h, 'strokes': len(strokes), 's0Style': s0.get('style'), 'pts0Len': len(pts0), 'tl': pts0[0:3], 'br': pts0[9:12]},
        )

        # Verify dashed orbit, stationary orange body dot, and 'HOLD · IN BACKGROUND' stamp
        arc1 = s1.get('arc') or {}
        dot_arc = f0.get('arc') or {}
        exp_dx = cx - 62.0 + math.cos(-0.9) * 7.0
        exp_dy = cy + math.sin(-0.9) * 7.0
        ok(
            s1.get('dash') == [2, 2]
            and ft['ops']['dashes'][-1:] == [[]]
            and s1.get('style') == 'rgba(110,160,255,0.315)'
            and abs(arc1.get('x', -1) - (cx - 62.0)) < 1e-3
            and abs(arc1.get('y', -1) - cy) < 1e-3
            and abs(arc1.get('r', -1) - 7.0) < 1e-3
            and f0.get('style') == 'rgba(255,196,60,0.900)'
            and abs(dot_arc.get('x', -1) - exp_dx) < 1e-3
            and abs(dot_arc.get('y', -1) - exp_dy) < 1e-3
            and abs(dot_arc.get('r', -1) - 1.8) < 1e-3
            and len(texts) == 1
            and t0.get('s') == 'HOLD · IN BACKGROUND'
            and abs(t0.get('x', -1) - (cx - 48.0)) < 1e-3
            and abs(t0.get('y', -1) - cy) < 1e-3
            and t0.get('style') == 'rgba(255,182,39,0.427)'
            and t0.get('align') == 'left' and t0.get('baseline') == 'middle'
            and '9px' in t0.get('font', '') and 'JetBrains Mono' in t0.get('font', '')
            and t0.get('ls') == '0.12em',
            'W9 scFzOn() faint draws dashed orbit (r=7), still orange dot, and "HOLD · IN BACKGROUND" stamp',
            {'s1': s1, 'f0': f0, 't0': t0},
        )

        # Normal strength scaling & guards
        nm = w9d['normal']
        nm_s = nm['ops']['strokes']
        nm_t = nm['ops']['texts']
        ok(
            len(nm_s) == 2
            and nm_s[0]['style'] == 'rgba(255,182,39,0.800)'
            and nm_s[1]['style'] == 'rgba(110,160,255,0.700)'
            and len(nm_t) == 1 and nm_t[0]['style'] == 'rgba(255,182,39,0.950)',
            'W9 scFzOn() normal strength (UI.scW.W9="normal") scales bracket, orbit, and text alphas to k=1',
            {'s0': nm_s[0]['style'] if nm_s else None, 's1': nm_s[1]['style'] if len(nm_s) > 1 else None, 't0': nm_t[0]['style'] if nm_t else None},
        )
        ok(
            (not w9d['guardScOff']['exists']) and w9d['guardScOff']['refNull']
            and (not w9d['guardW9Off']['exists']) and w9d['guardW9Off']['refNull']
            and (not w9d['guardLite']['exists']) and w9d['guardLite']['refNull']
            and w9d['idemOn']['count'] == 1 and w9d['idemOn']['same']
            and w9d['idemOff']['count'] == 0 and w9d['idemOff']['refNull'],
            'W9 guards (UI.scOn=false, W9=off, body.lite) block creation; scFzOn/scFzOff are idempotent',
            {'scOff': w9d['guardScOff'], 'w9Off': w9d['guardW9Off'], 'lite': w9d['guardLite'], 'on': w9d['idemOn'], 'off': w9d['idemOff']},
        )

        # =====================================================================
        # 3. W9 live pixels & AO lifecycle (aoLevel/aoFront + emulated blur)
        # =====================================================================
        views_before = J(R, "SCI.views()")
        R("aoLevel(1); 0")
        pg.wait_for_timeout(80)
        lv1_scan = J(R, "window.__scfScanFz()")
        ok(
            (not lv1_scan['exists']) and lv1_scan['refNull'],
            'aoLevel(1) does not show #scFzC (only level 2 freeze shows the stamp)',
            lv1_scan,
        )

        R("aoLevel(2); 0")
        pg.wait_for_timeout(120)
        lv2_scan = J(R, "window.__scfScanFz()")
        lv2_views = J(R, "SCI.views()")
        lv2_h1 = J(R, "({ h: window.__scfHashCanvas(document.getElementById('scFzC')), fr: SCI.frames(), running: SCI.running() })")
        pg.wait_for_timeout(350)
        lv2_h2 = J(R, "({ h: window.__scfHashCanvas(document.getElementById('scFzC')), fr: SCI.frames(), running: SCI.running() })")

        ok(
            lv2_scan['exists'] and lv2_scan['inBody'] and lv2_scan['sameRef']
            and lv2_scan['pos'] == 'fixed' and lv2_scan['pe'] == 'none'
            and lv2_scan['z'] == '99999' and lv2_scan['display'] == 'block'
            and lv2_views == views_before,
            'aoLevel(2) mounts fullscreen #scFzC (z-index 99999, pointer-events:none) with zero extra SCI views',
            {'scan': {k: lv2_scan[k] for k in ('exists', 'inBody', 'sameRef', 'pos', 'pe', 'z', 'display', 'w', 'h')}, 'views': [views_before, lv2_views]},
        )
        ok(
            lv2_scan['tl']['amber'] >= 30 and lv2_scan['tr']['amber'] >= 30
            and lv2_scan['bl']['amber'] >= 30 and lv2_scan['br']['amber'] >= 30
            and lv2_scan['topMid']['amber'] >= 8 and lv2_scan['botMid']['amber'] >= 8
            and lv2_scan['leftMid']['amber'] >= 8 and lv2_scan['rightMid']['amber'] >= 8
            and lv2_scan['orbit']['blue'] >= 6 and lv2_scan['orbit']['orange'] >= 3
            and lv2_scan['label']['amber'] >= 40
            and lv2_scan['center']['nonZero'] == 0,
            'W9 live #scFzC renders amber corners/crosses, blue orbit + orange dot + amber label, and clear centre',
            {
                'corners': [lv2_scan['tl']['amber'], lv2_scan['tr']['amber'], lv2_scan['bl']['amber'], lv2_scan['br']['amber']],
                'mids': [lv2_scan['topMid']['amber'], lv2_scan['botMid']['amber'], lv2_scan['leftMid']['amber'], lv2_scan['rightMid']['amber']],
                'orbit': lv2_scan['orbit'],
                'label': lv2_scan['label'],
                'center': lv2_scan['center']['nonZero'],
            },
        )
        ok(
            lv2_h1['h'] == lv2_h2['h'] and lv2_h1['fr'] == lv2_h2['fr'] and (not lv2_h2['running']),
            'W9 draws once on freezing and does zero work while frozen (hash & SCI.frames constant)',
            {'t1': lv2_h1, 't2': lv2_h2},
        )

        # Wake to level 1 -> removes #scFzC; back to level 2 -> reappears; aoFront -> removes #scFzC
        R("aoLevel(1); 0")
        pg.wait_for_timeout(60)
        wake_lv1 = J(R, "({ exists: !!document.getElementById('scFzC'), refNull: scFzC === null })")
        R("aoLevel(2); 0")
        pg.wait_for_timeout(60)
        re_lv2 = J(R, "({ exists: !!document.getElementById('scFzC'), nz: window.__scfHashCanvas(document.getElementById('scFzC')).nz })")
        R("aoFront('test'); 0")
        pg.wait_for_timeout(80)
        after_front = J(R, "({ exists: !!document.getElementById('scFzC'), refNull: scFzC === null, lv: AOS.lv, aobg: document.documentElement.classList.contains('aobg') })")
        ok(
            (not wake_lv1['exists']) and wake_lv1['refNull']
            and re_lv2['exists'] and re_lv2['nz'] > 100
            and (not after_front['exists']) and after_front['refNull']
            and after_front['lv'] == 0 and (not after_front['aobg']),
            'aoLevel(1) and aoFront() remove #scFzC immediately; re-entering aoLevel(2) restores it',
            {'lv1': wake_lv1, 'reLv2': re_lv2, 'front': after_front},
        )

        # Light performance mode (body.lite) with #scFzC
        R("aoLevel(2); 0")
        pg.wait_for_timeout(60)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(80)
        fz_lite_mid = J(R, "({ exists: !!document.getElementById('scFzC'), display: document.getElementById('scFzC') ? getComputedStyle(document.getElementById('scFzC')).display : null, lvW9: SCI.level('W9') })")
        R("aoFront('test'); 0")
        pg.wait_for_timeout(60)
        R("aoLevel(2); 0")
        pg.wait_for_timeout(60)
        fz_lite_new = J(R, "({ exists: !!document.getElementById('scFzC'), refNull: scFzC === null, lv: AOS.lv })")
        R("aoFront('test'); pmSetOn(false); 0")
        pg.wait_for_timeout(80)
        ok(
            fz_lite_mid['exists'] and fz_lite_mid['display'] == 'none' and fz_lite_mid['lvW9'] == 0
            and (not fz_lite_new['exists']) and fz_lite_new['refNull'] and fz_lite_new['lv'] == 2,
            'Light mode hides an active #scFzC via CSS and prevents creating #scFzC when freezing in Light mode',
            {'mid': fz_lite_mid, 'new': fz_lite_new},
        )

        # Emulated real background blur -> automatic level 2 freeze -> #scFzC -> focus return -> gone
        R(r"""(() => {
          UI.aoFreeze = true;
          UI.keepAwake = false;
          for (const t of S.tracks) { t.arm = false; t.rec = false; }
          AOG.boot = 0; AOG.db = 50; AOG.grace = 120; AOG.ring = 150;
          AOS.busyT = -1e9; AOS.wk = -1e9; AOS.midiT = -1e9; AOS.inT = -1e9; AOS.over = false;
          AOS.jobs.clear();
          LHIT = -9;
          window.__scfGo('blur');
          return 0;
        })()""")
        t0 = time.time()
        blur_lv2 = None
        while time.time() - t0 < 4.0:
            st = J(R, "({ lv: AOS.lv, why: AOS.why, exists: !!document.getElementById('scFzC') })")
            if st['lv'] == 2 and st['exists']:
                blur_lv2 = st
                break
            pg.wait_for_timeout(80)
        blur_pixels = J(R, "window.__scfScanFz()") if blur_lv2 else {'exists': False}
        R("window.__scfGo('front'); 0")
        pg.wait_for_timeout(120)
        blur_front = J(R, "({ lv: AOS.lv, fg: AOS.fg, exists: !!document.getElementById('scFzC'), refNull: scFzC === null })")
        ok(
            blur_lv2 is not None and blur_lv2['lv'] == 2 and blur_lv2['exists']
            and blur_pixels.get('tl', {}).get('amber', 0) >= 30
            and blur_pixels.get('label', {}).get('amber', 0) >= 40
            and blur_front['lv'] == 0 and blur_front['fg']
            and (not blur_front['exists']) and blur_front['refNull'],
            'real background blur (idle) reaches AOS.lv=2 with #scFzC stamp, and focus removes it at once',
            {'lv2': blur_lv2, 'front': blur_front},
        )

        # Emulated blur while playing (muted tracks): stays at level 1, no #scFzC
        R(r"""(() => {
          window.__scfMutes = S.tracks.map(t => !!t.mute);
          for (const t of S.tracks) t.mute = true;
          start();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        R("AOS.inT = -1e9; AOS.over = false; window.__scfGo('blur'); 0")
        pg.wait_for_timeout(800)
        blur_play = J(R, "({ play: play.on, lv: AOS.lv, why: AOS.why, exists: !!document.getElementById('scFzC') })")
        R(r"""(() => {
          stop();
          LHIT = -9;
          if (window.__scfMutes) S.tracks.forEach((t, i) => { t.mute = window.__scfMutes[i]; });
          window.__scfGo('front');
          const sv = window.__scfSave.aog;
          AOG.boot = sv.boot; AOG.db = sv.db; AOG.grace = sv.grace; AOG.ring = sv.ring;
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        ok(
            blur_play['play'] and blur_play['lv'] == 1 and blur_play['why'] == 'playing' and (not blur_play['exists']),
            'background blur while playing stays at AOS.lv=1 without showing #scFzC',
            blur_play,
        )

        # =====================================================================
        # 4. W4 Settings header orbit corner (openSettings, scStHead, scStV)
        # =====================================================================
        R("openSettings(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        st1 = J(R, "window.__scfScanSt()")
        ok(
            st1['exists'] and st1['count'] == 1 and st1['firstChild'] and st1['sameRef']
            and st1['viewOn'] and st1['viewPlace'] == 'W4' and (st1['viewMove'] is False)
            and st1['viewDrawn'] and abs(st1['viewK'] - 0.45) < 1e-6
            and st1['pos'] == 'absolute' and st1['pe'] == 'none' and st1['z'] == '-1' and st1['display'] == 'block'
            and st1['shIso'] == 'isolate' and st1['shPos'] == 'relative'
            and st1['dw'] <= 2.0 and st1['dh'] <= 2.0,
            'openSettings() mounts single .scStCv as first child of #set .sheet (z-index:-1, isolation:isolate, W4 still view)',
            {k: st1[k] for k in ('exists', 'count', 'firstChild', 'sameRef', 'viewPlace', 'viewMove', 'viewDrawn', 'viewK', 'pos', 'pe', 'z', 'shIso', 'shPos', 'dw', 'dh')},
        )
        ok(
            st1['topRight']['blue'] >= 80
            and st1['botLeft']['nonZero'] == 0,
            'W4 renders faint blue orbit rings/ticks in top-right corner while leaving bottom-left clear',
            {'topRight': st1['topRight'], 'botLeft': st1['botLeft']},
        )

        # Spy on SCI.D.corner arguments (faint & normal)
        R(r"""(() => {
          window.__scfOrigCorner = SCI.D.corner;
          window.__scfCornerCalls = [];
          SCI.D.corner = function(g, cx, cy, W, k, t) {
            window.__scfCornerCalls.push({ cx, cy, W, k, t });
            return window.__scfOrigCorner.apply(this, arguments);
          };
          scStV.redraw();
          return 0;
        })()""")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        R("UI.scW = { W4: 'normal' }; SCI.refresh(); 0")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        corner_spy = J(R, r"""(() => {
          const calls = window.__scfCornerCalls.slice();
          SCI.D.corner = window.__scfOrigCorner;
          delete UI.scW;
          SCI.refresh();
          const cv = document.querySelector('#set .scStCv');
          return { calls, w: cv ? cv.clientWidth : 0, h: cv ? cv.clientHeight : 0 };
        })()""")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)
        c_faint = corner_spy['calls'][0] if len(corner_spy['calls']) > 0 else {}
        c_norm = corner_spy['calls'][-1] if len(corner_spy['calls']) > 1 else {}
        exp_W = min(340.0, corner_spy['w'] * 0.42)
        ok(
            len(corner_spy['calls']) >= 2
            and abs(c_faint.get('cx', -1) - (corner_spy['w'] + 14.0)) < 1e-3
            and abs(c_faint.get('cy', 999) - (-14.0)) < 1e-3
            and abs(c_faint.get('W', -1) - exp_W) < 1e-3
            and abs(c_faint.get('k', -1) - 0.72) < 1e-3
            and c_faint.get('t') == 3
            and abs(c_norm.get('k', -1) - 1.0) < 1e-3
            and c_norm.get('t') == 3,
            'W4 calls SCI.D.corner(g, w+14, -14, min(340, w*0.42), min(1, k*1.6), 3) for faint (0.72) and normal (1.0)',
            {'w': corner_spy['w'], 'expW': exp_W, 'faint': c_faint, 'normal': c_norm},
        )

        # Still view: zero ongoing SCI timer / frames even in Ambient mode; header text & Close button clickable above canvas
        st_fr1 = J(R, "({ vfr: scStV.fr, sfr: SCI.frames(), running: SCI.running() })")
        pg.wait_for_timeout(350)
        st_fr2 = J(R, "({ vfr: scStV.fr, sfr: SCI.frames(), running: SCI.running() })")
        hit_top = J(R, r"""(() => {
          const title = document.querySelector('#set .sh b');
          const close = document.getElementById('setX');
          const rt = title.getBoundingClientRect(), rc = close.getBoundingClientRect();
          const elT = document.elementFromPoint(rt.left + rt.width / 2, rt.top + rt.height / 2);
          const elC = document.elementFromPoint(rc.left + rc.width / 2, rc.top + rc.height / 2);
          return {
            titleOk: elT === title || title.contains(elT),
            closeOk: elC === close || close.contains(elC),
            notCanvas: !(elT && elT.classList && elT.classList.contains('scStCv')) && !(elC && elC.classList && elC.classList.contains('scStCv')),
          };
        })()""")
        ok(
            st_fr1['vfr'] == st_fr2['vfr'] and st_fr1['sfr'] == st_fr2['sfr'] and (not st_fr2['running'])
            and hit_top['titleOk'] and hit_top['closeOk'] and hit_top['notCanvas'],
            'W4 is strictly still (zero extra frames, SCI.running()=false in Ambient) and stays behind header/Close button',
            {'fr1': st_fr1, 'fr2': st_fr2, 'hit': hit_top},
        )

        # Close and reopen Settings: no duplicate .scStCv, same scStV, pixels intact
        R("closeSet(); 0")
        pg.wait_for_timeout(80)
        R("openSettings(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_reopen = J(R, "window.__scfScanSt()")
        ok(
            st_reopen['exists'] and st_reopen['count'] == 1 and st_reopen['sameRef']
            and st_reopen['topRight']['blue'] >= 80,
            'closing and reopening Settings reuses the single .scStCv without duplicates and keeps W4 visible',
            {'count': st_reopen['count'], 'sameRef': st_reopen['sameRef'], 'topRight': st_reopen['topRight']},
        )

        # UI.scOn=false clears W4 canvas; UI.scOn=true restores pixels
        R("UI.scOn = false; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        st_off = J(R, "window.__scfScanSt()")
        R("UI.scOn = true; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        st_on = J(R, "window.__scfScanSt()")
        ok(
            st_off['viewK'] == 0 and st_off['all']['nonZero'] == 0
            and abs(st_on['viewK'] - 0.45) < 1e-6 and st_on['topRight']['blue'] >= 80,
            'UI.scOn=false clears W4 .scStCv to 0 pixels and UI.scOn=true restores it',
            {'off': {'k': st_off['viewK'], 'nz': st_off['all']['nonZero']}, 'on': {'k': st_on['viewK'], 'blue': st_on['topRight']['blue']}},
        )

        # Light performance mode (body.lite) hides W4 while Settings is open; turning Light mode off restores it
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_lite = J(R, "({ display: getComputedStyle(document.querySelector('#set .scStCv')).display, lvW4: SCI.level('W4'), k: scStV.k })")
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        st_dark = J(R, "window.__scfScanSt()")
        ok(
            st_lite['display'] == 'none' and st_lite['lvW4'] == 0 and st_lite['k'] == 0
            and st_dark['display'] == 'block' and abs(st_dark['viewK'] - 0.45) < 1e-6
            and st_dark['topRight']['blue'] >= 80,
            'Light mode hides W4 .scStCv (display:none, k=0) and leaving Light mode restores it',
            {'lite': st_lite, 'dark': {'display': st_dark['display'], 'k': st_dark['viewK'], 'blue': st_dark['topRight']['blue']}},
        )

        # =====================================================================
        # 5. 90% interface scale (ZOOM=0.9) and Light theme (tm-light)
        # =====================================================================
        R("UI.scale = 90; applyScale(); SCI.refresh(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        w4_90 = J(R, "({ zoom: ZOOM, st: window.__scfScanSt() })")
        R("closeSet(); aoLevel(2); 0")
        pg.wait_for_timeout(100)
        w9_90 = J(R, "({ zoom: ZOOM, fz: window.__scfScanFz() })")
        R("aoFront('test'); UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(120)
        ok(
            abs(w4_90['zoom'] - 0.9) < 1e-2 and w4_90['st']['topRight']['blue'] >= 60
            and w4_90['st']['dw'] <= 2.5 and w4_90['st']['dh'] <= 2.5
            and abs(w9_90['zoom'] - 0.9) < 1e-2
            and w9_90['fz']['tl']['amber'] >= 20 and w9_90['fz']['br']['amber'] >= 20
            and w9_90['fz']['label']['amber'] >= 30,
            'at 90% interface scale (ZOOM=0.9), both W4 Settings corner and W9 freeze stamp render cleanly',
            {'w4': {'z': w4_90['zoom'], 'blue': w4_90['st']['topRight']['blue'], 'dw': w4_90['st']['dw']}, 'w9': {'z': w9_90['zoom'], 'tl': w9_90['fz']['tl']['amber'], 'label': w9_90['fz']['label']['amber']}},
        )

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__scfPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(200)
            R("openSettings(); SCI.refresh(); 0")
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            lt_w4 = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), blue: window.__scfScanSt().topRight.blue })")
            R("closeSet(); aoLevel(2); 0")
            pg.wait_for_timeout(100)
            lt_w9 = J(R, "({ tl: window.__scfScanFz().tl.amber, label: window.__scfScanFz().label.amber })")
            R("aoFront('test'); if (window.__scfPrevTm && window.__scfPrevTm.id) lfTmPick(window.__scfPrevTm.id, window.__scfPrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(180)
            ok(
                lt_w4['tmLight'] and lt_w4['blue'] >= 80
                and lt_w9['tl'] >= 30 and lt_w9['label'] >= 40,
                'Light theme (tm-light) renders both W4 Settings header and W9 freeze stamp cleanly',
                {'w4': lt_w4, 'w9': lt_w9},
            )

        # =====================================================================
        # 6. Restore baseline state & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          scFzOff();
          aoFront('test');
          closeSet();
          const sv = window.__scfSave;
          if (sv) {
            UI.scOn = sv.scOn;
            if (sv.scW === undefined) delete UI.scW; else UI.scW = sv.scW;
            UI.lkMotion = sv.lkMotion;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            UI.aoFreeze = sv.aoFreeze;
            UI.keepAwake = sv.keepAwake;
            AOG.boot = sv.aog.boot; AOG.db = sv.aog.db; AOG.grace = sv.aog.grace; AOG.ring = sv.aog.ring;
            applyScale();
            lkApply();
            pmApply();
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
