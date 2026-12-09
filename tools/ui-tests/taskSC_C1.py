#!/usr/bin/env python3
# for: task GEM-32
# target: task SC-C1 (lane G, science look: empty states W2 and W11, v0.410)
"""Task SC-C1 (lane G, science look — empty states W2 & W11):
   - Presence, defaults, CSS & initial non-empty track state:
     * SCI_DEF.W2 === 'faint', SCI_DEF.W11 === 'faint', SCI.level('W2') === 0.45,
       SCI.level('W11') === 0.45 in normal dark mode.
     * scDevField, scLane, scClip, SCI.D.field exist; CSS rules include
       #fxin.scDevE (isolation:isolate), #fxin>canvas.scDevCv (z-index:-1),
       .sciv (pointer-events:none), and body.lite .sciv (display:none).
     * On an instrument track (t.inst set): scDevV === null, no #fxin>canvas.scDevCv,
       no .scDevE class on #fxin.
   - W2 empty devices panel lifecycle & live pixels:
     * Selecting an empty audio track (addAudioTrack(): no instrument, no effects)
       mounts a single <canvas class="sciv scDevCv"> as firstElementChild of #fxin,
       adds #fxin.scDevE (isolation:isolate), and creates a moving SCI.view
       (place:'W2', move:true, k:0.45).
     * Live pixels on .scDevCv render blue dipole field lines spanning both left and
       right of the Add effect button (input side -> Add effect -> output side) plus
       orange charge dots, while .dev.add .addfxb and .dev.tdev stay clickable above
       z-index:-1 (pointer-events:none).
     * Adding an effect (mkFx('eq') + renderFx()) removes .scDevCv and .scDevE,
       sets scDevV === null, restores SCI.views() to baseline, and stops SCI timer.
     * Removing the effect brings W2 back cleanly; switching to an instrument track
       removes W2; switching back to the empty audio track restores W2.
     * Popped-out wrap guard (fxin.classList.contains('wrap') + renderFx()) skips W2;
       removing .wrap + renderFx() restores W2.
   - W2 exact SCI.D.field geometry & strength contract (spy):
     * cx = A.offsetLeft + A.offsetWidth / 2 (centred on Add effect), cy = h / 2,
       R = min(h * 0.5, 200), rot = Math.PI / 2, o.L = [0.22, 0.36, 0.55, 0.82, 1.2, 1.8],
       o.a = 0.34.
     * k = 0.45 at default faint, k = 1.0 with UI.scW = {W2:'normal'}.
   - W2 motion modes, collapsed panel pause (devHide), and background freeze:
     * Ambient motion (UI.lkMotion='ambient', AT.reduce=false): SCI.running() === true,
       scDevV.fr and t advance over ~450 ms, and canvas pixel hash changes as charges drift.
     * Collapsed devices panel (devHide(true)): #fx.collapsed hides #fxin, stops W2
       frames (scDevV.fr constant over 350 ms, SCI.running() === false); devHide(false)
       wakes W2 via the 60 ms wake hook and resumes live frames.
     * Background freeze (aoLevel(2)): holds scDevV.fr constant over 300 ms;
       aoFront('test') resumes Ambient motion.
     * Non-Ambient motion (UI.lkMotion='signal', 'trans') and AT.reduce=true:
       one still picture (t === 40) with live blue field pixels, SCI.running() === false,
       and unchanged scDevV.fr / SCI.frames() / pixel hash over 320 ms.
   - W2 toggles & Light performance mode:
     * UI.scOn=false and UI.scW={W2:'off'} clear .scDevCv to 0 pixels and stop the
       timer; re-enabling restores W2.
     * Light performance mode (body.lite via pmSetStop(1)) hides .scDevCv
       (display:none, k=0, SCI.running()=false) both mid-open and after renderFx();
       leaving Light mode (pmSetOn(false)) restores display and live pixels.
   - W11 direct 2D context geometry contracts (scLane & scClip):
     * scLane: default faint rgba(110,160,255,0.153), normal rgba(110,160,255,0.340),
       baseline at Math.round(y + V.th - 8) + 0.5 from X0 to w, beat ticks 3 px and
       bar ticks (b%4===0) 6 px; zoomed out (V.ppb=2 -> step=4) draws bar-only 6 px
       ticks; guards (UI.scOn=false, W11='off', body.lite, V.ppb<=0) draw nothing.
     * scClip: default faint rgba(255,255,255,0.135), normal rgba(255,255,255,0.300),
       dashed ([3,4], reset to []) zero line from G.x+14 to G.x+G.w-4 at Math.round(y0)+0.5,
       and three +1/0/-1 ticks from G.x+4 to G.x+10 at y0 - s*(G.bh/2 - 3);
       guards (G.bh<24, G.w<40, UI.scOn=false, W11='off', body.lite) draw nothing.
   - W11 live drawArr(false) integration, zero-timer guarantee & real pixels on #arr:
     * Empty track lane (t.clips.length===0, V.th>=30) invokes scLane inside drawArr(false)
       with zero SCI views/timers and adds measurable blue baseline/tick pixels on #arr
       versus UI.scOn=false; V.th<30 skips scLane.
     * Adding an unloaded audio clip (buf not in BUFS) stops calling scLane for that track
       and calls scClip inside drawClip (via drawArr(false) after CLC.clear()), adding
       measurable +1/0/-1 tick and dashed zero-line pixels on #arr versus UI.scOn=false.
     * Light performance mode suppresses both scLane and scClip drawing in drawArr(false).
   - 90% interface scale (ZOOM=0.9) and Light theme (tm-light):
     * Both W2 and W11 render cleanly without errors.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskSC_C1.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function scDevField(' not in SRC or 'function scLane(' not in SRC or 'function scClip(' not in SRC:
    print('SC-C1 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  if (!sessionStorage.getItem('scc1i')) {
    sessionStorage.setItem('scc1i', '1');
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
    R("if(typeof WS==='object'&&WS.on)wsClose();pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);if(UI.devPop)devPop(false);if(UI.fxHide)devHide(false);0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2000)
    return b, ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


HELPERS_JS = r"""(() => {
  window.__scc1SpyCtx = function() {
    const ops = { strokes: [], dashes: [] };
    let path = [], dash = [];
    const ctx = {
      lineWidth: 1,
      strokeStyle: '',
      save() {},
      restore() {},
      setLineDash(d) {
        dash = Array.isArray(d) ? d.slice() : [];
        ops.dashes.push(dash.slice());
      },
      beginPath() { path = []; },
      moveTo(x, y) { path.push(['M', x, y]); },
      lineTo(x, y) { path.push(['L', x, y]); },
      stroke() {
        ops.strokes.push({
          style: this.strokeStyle,
          lw: this.lineWidth,
          dash: dash.slice(),
          pts: path.slice(),
        });
      },
    };
    return { ctx, ops };
  };

  window.__scc1ScanRect = function(cv, x0, y0, x1, y1) {
    if (!cv || !cv.width || !cv.height) return { nonZero: 0, blue: 0, amber: 0, maxA: 0 };
    const cw = cv.width, ch = cv.height;
    const scX = cv.clientWidth ? cw / cv.clientWidth : 1;
    const scY = cv.clientHeight ? ch / cv.clientHeight : 1;
    const ix0 = Math.max(0, Math.floor(x0 * scX));
    const iy0 = Math.max(0, Math.floor(y0 * scY));
    const ix1 = Math.min(cw, Math.ceil(x1 * scX));
    const iy1 = Math.min(ch, Math.ceil(y1 * scY));
    if (ix1 <= ix0 || iy1 <= iy0) return { nonZero: 0, blue: 0, amber: 0, maxA: 0 };
    const d = cv.getContext('2d').getImageData(ix0, iy0, ix1 - ix0, iy1 - iy0).data;
    let nonZero = 0, blue = 0, amber = 0, maxA = 0;
    for (let i = 0; i < d.length; i += 4) {
      const r = d[i], g = d[i + 1], b = d[i + 2], a = d[i + 3];
      if (a >= 6) {
        nonZero++;
        if (a > maxA) maxA = a;
        if (b > r + 20 && b > g) blue++;
        if (r > b + 40 && g > b + 20) amber++;
      }
    }
    return { nonZero, blue, amber, maxA };
  };

  window.__scc1HashCanvas = function(cv) {
    if (!cv || !cv.width || !cv.height) return null;
    const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
    let h = 2166136261 >>> 0, nz = 0;
    for (let i = 0; i < d.length; i += 4) {
      if (d[i + 3] > 0) nz++;
      h = Math.imul(h ^ d[i] ^ (d[i + 1] << 8) ^ (d[i + 2] << 16) ^ (d[i + 3] << 24), 16777619) >>> 0;
    }
    return { hash: h, nz, cw: cv.width, ch: cv.height };
  };

  window.__scc1ScanW2 = function() {
    const fx = document.getElementById('fxin');
    const cv = fx && fx.querySelector(':scope>canvas.scDevCv');
    const add = fx && fx.querySelector(':scope>.dev.add');
    if (!fx || !cv) {
      return {
        exists: false,
        hasFx: !!fx,
        hasClass: !!(fx && fx.classList.contains('scDevE')),
        count: fx ? fx.querySelectorAll(':scope>canvas.scDevCv').length : 0,
        hasV: !!scDevV,
        views: SCI.views(),
        running: SCI.running(),
      };
    }
    const cs = getComputedStyle(cv);
    const fxCs = getComputedStyle(fx);
    const rCv = cv.getBoundingClientRect();
    const rFx = fx.getBoundingClientRect();
    const w = cv.clientWidth, h = cv.clientHeight;
    const cx = add ? add.offsetLeft + add.offsetWidth / 2 : w / 2;
    return {
      exists: true,
      hasClass: fx.classList.contains('scDevE'),
      count: fx.querySelectorAll(':scope>canvas.scDevCv').length,
      firstChild: fx.firstElementChild === cv,
      sameRef: !!(scDevV && scDevV.cv === cv),
      viewOn: !!(scDevV && scDevV.on),
      viewPlace: scDevV ? scDevV.place : null,
      viewMove: scDevV ? scDevV.move : null,
      viewDrawn: scDevV ? scDevV.drawn : null,
      viewK: scDevV ? scDevV.k : null,
      viewFr: scDevV ? scDevV.fr : null,
      w, h, cw: cv.width, ch: cv.height, cx,
      dw: Math.abs(rCv.width - rFx.width),
      dh: Math.abs(rCv.height - rFx.height),
      pos: cs.position, pe: cs.pointerEvents, z: cs.zIndex, display: cs.display,
      fxIso: fxCs.isolation, fxPos: fxCs.position,
      all: window.__scc1ScanRect(cv, 0, 0, w, h),
      leftSide: window.__scc1ScanRect(cv, 0, 0, cx, h),
      rightSide: window.__scc1ScanRect(cv, cx, 0, w, h),
    };
  };

  window.__scc1SnapArr = function(x0, y0, x1, y1) {
    const cv = document.getElementById('arr');
    if (!cv || !cv.width || !cv.height) return null;
    const scX = cv.clientWidth ? cv.width / cv.clientWidth : 1;
    const scY = cv.clientHeight ? cv.height / cv.clientHeight : 1;
    const ix0 = Math.max(0, Math.floor(x0 * scX));
    const iy0 = Math.max(0, Math.floor(y0 * scY));
    const ix1 = Math.min(cv.width, Math.ceil(x1 * scX));
    const iy1 = Math.min(cv.height, Math.ceil(y1 * scY));
    if (ix1 <= ix0 || iy1 <= iy0) return null;
    return new Uint8ClampedArray(cv.getContext('2d').getImageData(ix0, iy0, ix1 - ix0, iy1 - iy0).data);
  };

  window.__scc1DiffSnap = function(a, b) {
    if (!a || !b || a.length !== b.length) return { px: 0, blueDelta: 0, lumDelta: 0 };
    let px = 0, blueDelta = 0, lumDelta = 0;
    for (let i = 0; i < a.length; i += 4) {
      const dr = a[i] - b[i], dg = a[i + 1] - b[i + 1], db = a[i + 2] - b[i + 2];
      if (Math.abs(dr) + Math.abs(dg) + Math.abs(db) >= 8) {
        px++;
        blueDelta += db;
        lumDelta += (dr + dg + db) / 3;
      }
    }
    return { px, blueDelta: Math.round(blueDelta), lumDelta: Math.round(lumDelta) };
  };

  return 0;
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        R(HELPERS_JS)

        # Save baseline UI & view state so we leave the app clean
        R(r"""(() => {
          window.__scc1Save = {
            scOn: UI.scOn,
            scW: UI.scW ? Object.assign({}, UI.scW) : undefined,
            lkMotion: UI.lkMotion,
            scale: UI.scale,
            pm: UI.pm ? Object.assign({}, UI.pm) : undefined,
            liteMan: UI.liteMan,
            aoVisuals: UI.aoVisuals,
            fxHide: UI.fxHide,
            vx: V.x, vy: V.y, vth: V.th, vppb: V.ppb,
          };
          UI.scOn = true;
          delete UI.scW;
          UI.lkMotion = 'ambient';
          UI.aoVisuals = false;
          AT.reduce = false;
          lkApply();
          // Ensure an instrument track is selected at baseline
          const inst = S.tracks.find(t => t.kind === 'inst' && t.inst);
          if (inst) { selT = inst.id; renderFx(); }
          return 0;
        })()""")
        pg.wait_for_timeout(150)

        # =====================================================================
        # 1. Presence, defaults, CSS & initial non-empty track state
        # =====================================================================
        pres = J(R, r"""(() => {
          const cssRules = [];
          for (const ss of document.styleSheets) {
            try {
              for (const r of ss.cssRules) {
                const t = r.cssText || '';
                if (t.includes('scDev') || t.includes('.sciv')) cssRules.push(t);
              }
            } catch (e) {}
          }
          const t = curT();
          return {
            defW2: SCI_DEF.W2,
            defW11: SCI_DEF.W11,
            lvW2: SCI.level('W2'),
            lvW11: SCI.level('W11'),
            hasDevField: typeof scDevField === 'function',
            hasLane: typeof scLane === 'function',
            hasClip: typeof scClip === 'function',
            hasFieldDraw: typeof SCI.D.field === 'function',
            curHasInst: !!(t && t.inst),
            atRest: scDevV === null && !document.querySelector('#fxin>canvas.scDevCv') && !document.getElementById('fxin').classList.contains('scDevE'),
            viewsBefore: SCI.views(),
            hasIsoCss: cssRules.some(s => s.includes('#fxin.scDevE') && s.includes('isolate')),
            hasZCss: cssRules.some(s => s.includes('scDevCv') && s.includes('-1')),
            hasScivCss: cssRules.some(s => s.includes('.sciv') && s.includes('pointer-events: none')),
            hasLiteCss: cssRules.some(s => s.includes('lite') && s.includes('.sciv') && s.includes('none')),
          };
        })()""")
        views_before = pres['viewsBefore']
        ok(
            pres['defW2'] == 'faint' and pres['defW11'] == 'faint'
            and abs(pres['lvW2'] - 0.45) < 1e-6 and abs(pres['lvW11'] - 0.45) < 1e-6,
            'SCI_DEF.W2 and SCI_DEF.W11 default to "faint" (SCI.level === 0.45)',
            pres,
        )
        ok(
            pres['hasDevField'] and pres['hasLane'] and pres['hasClip'] and pres['hasFieldDraw']
            and pres['curHasInst'] and pres['atRest']
            and pres['hasIsoCss'] and pres['hasZCss'] and pres['hasScivCss'] and pres['hasLiteCss'],
            'SC-C1 functions, CSS rules (#fxin.scDevE, .scDevCv z-index:-1, .sciv, body.lite), and clean rest state on instrument track',
            pres,
        )

        # =====================================================================
        # 2. W2 empty devices panel lifecycle & live dipole pixels
        # =====================================================================
        R(r"""(() => {
          window.__scc1InstId = curT().id;
          addAudioTrack(0);
          window.__scc1AudioId = curT().id;
          return 0;
        })()""")
        pg.wait_for_timeout(180)
        pg.evaluate(WAIT_FRAME)

        w2 = J(R, "window.__scc1ScanW2()")
        ok(
            w2['exists'] and w2['hasClass'] and w2['count'] == 1 and w2['firstChild'] and w2['sameRef']
            and w2['viewOn'] and w2['viewPlace'] == 'W2' and (w2['viewMove'] is True)
            and w2['viewDrawn'] and abs(w2['viewK'] - 0.45) < 1e-6
            and w2['pos'] == 'absolute' and w2['pe'] == 'none' and w2['z'] == '-1' and w2['display'] == 'block'
            and w2['fxIso'] == 'isolate' and w2['fxPos'] == 'relative'
            and w2['dw'] <= 2.5 and w2['dh'] <= 2.5,
            'empty audio track mounts single .scDevCv as first child of #fxin.scDevE (W2 moving view, k=0.45)',
            {k: w2[k] for k in ('exists', 'hasClass', 'count', 'firstChild', 'sameRef', 'viewPlace', 'viewMove', 'viewK', 'pos', 'pe', 'z', 'fxIso', 'dw', 'dh')},
        )
        ok(
            w2['all']['blue'] >= 150
            and w2['leftSide']['blue'] >= 50
            and w2['rightSide']['blue'] >= 50
            and w2['all']['amber'] >= 12,
            'W2 renders blue dipole field lines on both input and output sides of Add effect plus drifting orange charges',
            {'all': w2['all'], 'left': w2['leftSide']['blue'], 'right': w2['rightSide']['blue'], 'cx': w2['cx']},
        )

        # Hit-testing: Add effect button and Track channel strip remain clickable above .scDevCv
        hit_w2 = J(R, r"""(() => {
          const addBtn = document.querySelector('#fxin .dev.add .addfxb');
          const tdev = document.querySelector('#fxin .dev.tdev');
          function check(el) {
            if (!el) return false;
            const r = el.getBoundingClientRect();
            const hit = document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2);
            return !!hit && !hit.classList.contains('scDevCv') && (hit === el || el.contains(hit));
          }
          return { addOk: check(addBtn), tdevOk: check(tdev) };
        })()""")
        ok(
            hit_w2['addOk'] and hit_w2['tdevOk'],
            'Add effect button and track channel strip sit above .scDevCv and receive pointer hit-testing',
            hit_w2,
        )

        # Add effect -> W2 vanishes & timer stops; remove effect -> W2 returns; switch to inst -> gone; back -> returns
        R("curT().fx.push(mkFx('eq')); renderFx(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        with_fx = J(R, "window.__scc1ScanW2()")

        R("curT().fx.length = 0; renderFx(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        after_rm = J(R, "window.__scc1ScanW2()")

        R("selT = window.__scc1InstId; renderFx(); 0")
        pg.wait_for_timeout(100)
        on_inst = J(R, "window.__scc1ScanW2()")

        R("selT = window.__scc1AudioId; renderFx(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        back_audio = J(R, "window.__scc1ScanW2()")

        ok(
            (not with_fx['exists']) and (not with_fx['hasClass']) and (not with_fx['hasV'])
            and with_fx['views'] == views_before and (not with_fx['running'])
            and after_rm['exists'] and after_rm['all']['blue'] >= 150
            and (not on_inst['exists']) and (not on_inst['hasV']) and (not on_inst['running'])
            and back_audio['exists'] and back_audio['all']['blue'] >= 150,
            'adding an effect removes W2 and stops timer; removing it restores W2; instrument track has no W2',
            {'withFx': with_fx, 'afterRmBlue': after_rm.get('all', {}).get('blue'), 'onInst': on_inst, 'backBlue': back_audio.get('all', {}).get('blue')},
        )

        # Popped-out wrap guard: #fxin.wrap skips W2 on renderFx()
        R("document.getElementById('fxin').classList.add('wrap'); renderFx(); 0")
        pg.wait_for_timeout(80)
        wrapped = J(R, "window.__scc1ScanW2()")
        R("document.getElementById('fxin').classList.remove('wrap'); renderFx(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        unwrapped = J(R, "window.__scc1ScanW2()")
        ok(
            (not wrapped['exists']) and (not wrapped['hasV']) and (not wrapped['running'])
            and unwrapped['exists'] and unwrapped['all']['blue'] >= 150,
            '#fxin.wrap (popped-out layout) suppresses W2; removing .wrap restores W2 cleanly',
            {'wrapped': wrapped, 'unwrappedBlue': unwrapped.get('all', {}).get('blue')},
        )

        # =====================================================================
        # 3. W2 exact SCI.D.field geometry & strength contract (spy)
        # =====================================================================
        spy_w2 = J(R, r"""(() => {
          const origField = SCI.D.field;
          const prevW = UI.scW;
          const prevMotion = UI.lkMotion;
          UI.lkMotion = 'signal';
          lkApply();
          const calls = [];
          SCI.D.field = function(g, cx, cy, R, rot, t, k, o) {
            calls.push({
              cx, cy, R, rot, t, k,
              L: o && o.L ? o.L.slice() : null,
              a: o && o.a,
            });
            return origField.apply(this, arguments);
          };
          function run(scW) {
            calls.length = 0;
            if (scW === undefined) delete UI.scW; else UI.scW = scW;
            const cv = scDevV.cv;
            const g = cv.getContext('2d');
            scDevV.paint(g, cv.clientWidth, cv.clientHeight, 40, SCI.level('W2'), scDevV);
            const add = document.querySelector('#fxin>.dev.add');
            return {
              w: cv.clientWidth, h: cv.clientHeight,
              addCx: add ? add.offsetLeft + add.offsetWidth / 2 : null,
              call: calls[0] || null,
            };
          }
          const faint = run(undefined);
          const normal = run({ W2: 'normal' });
          SCI.D.field = origField;
          if (prevW === undefined) delete UI.scW; else UI.scW = prevW;
          UI.lkMotion = prevMotion;
          lkApply();
          scDevV.redraw();
          return { faint, normal };
        })()""")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)

        cf = spy_w2['faint']['call'] or {}
        cn = spy_w2['normal']['call'] or {}
        exp_r = min(spy_w2['faint']['h'] * 0.5, 200.0)
        ok(
            cf and spy_w2['faint']['addCx'] is not None
            and abs(cf['cx'] - spy_w2['faint']['addCx']) < 0.5
            and abs(cf['cy'] - spy_w2['faint']['h'] / 2.0) < 1e-3
            and abs(cf['R'] - exp_r) < 1e-3
            and abs(cf['rot'] - math.pi / 2.0) < 1e-6
            and cf['L'] == [0.22, 0.36, 0.55, 0.82, 1.2, 1.8]
            and abs(cf['a'] - 0.34) < 1e-6
            and abs(cf['k'] - 0.45) < 1e-6
            and abs(cn.get('k', -1) - 1.0) < 1e-6,
            'W2 calls SCI.D.field(g, Add.cx, h/2, min(h*0.5,200), PI/2, t, k, {L:[0.22..1.8], a:0.34}) with k=0.45/1.0',
            {'exp': {'cx': spy_w2['faint']['addCx'], 'cy': spy_w2['faint']['h'] / 2.0, 'R': exp_r}, 'faint': cf, 'normK': cn.get('k')},
        )

        # =====================================================================
        # 4. W2 motion modes, collapsed panel pause (devHide), and background freeze
        # =====================================================================
        R(r"""(() => {
          UI.lkMotion = 'ambient';
          AT.reduce = false;
          lkApply();
          window.__scc1Times = [];
          window.__scc1OrigField = SCI.D.field;
          SCI.D.field = function(g, cx, cy, R, rot, t, k, o) {
            window.__scc1Times.push(t);
            return window.__scc1OrigField.apply(this, arguments);
          };
          SCI.refresh();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        amb1 = J(R, "({ fr: scDevV.fr, running: SCI.running(), h: window.__scc1HashCanvas(scDevV.cv) })")
        pg.wait_for_timeout(450)
        amb2 = J(R, r"""(() => {
          const out = {
            fr: scDevV.fr,
            running: SCI.running(),
            h: window.__scc1HashCanvas(scDevV.cv),
            ts: window.__scc1Times.slice(),
          };
          SCI.D.field = window.__scc1OrigField;
          return out;
        })()""")
        ts_list = amb2['ts']
        dt = (ts_list[-1] - ts_list[0]) if len(ts_list) >= 2 else 0.0
        ok(
            amb1['running'] and amb2['running']
            and amb2['fr'] > amb1['fr'] + 2
            and amb1['h'] is not None and amb2['h'] is not None
            and amb1['h']['hash'] != amb2['h']['hash']
            and dt > 0.15,
            'Ambient motion animates W2 continuously (frames, time, and charge-dot pixels advance)',
            {'fr': [amb1['fr'], amb2['fr']], 'hashChanged': amb1['h']['hash'] != amb2['h']['hash'], 'dt': round(dt, 3)},
        )

        # Collapse devices panel (devHide(true)) -> W2 stops drawing; devHide(false) -> wakes and resumes
        R("devHide(true); 0")
        pg.wait_for_timeout(180)
        pg.evaluate(WAIT_FRAME)
        hid1 = J(R, "({ col: document.getElementById('fx').classList.contains('collapsed'), fr: scDevV.fr, running: SCI.running() })")
        pg.wait_for_timeout(350)
        hid2 = J(R, "({ fr: scDevV.fr, running: SCI.running() })")
        R("devHide(false); 0")
        pg.wait_for_timeout(350)
        pg.evaluate(WAIT_FRAME)
        unhid = J(R, "({ col: document.getElementById('fx').classList.contains('collapsed'), fr: scDevV.fr, running: SCI.running(), blue: window.__scc1ScanW2().all.blue })")
        ok(
            hid1['col'] and (not hid1['running']) and (not hid2['running'])
            and hid1['fr'] == hid2['fr']
            and (not unhid['col']) and unhid['running']
            and unhid['fr'] > hid2['fr'] + 1 and unhid['blue'] >= 150,
            'collapsing devices panel (devHide(true)) stops W2 frames completely; devHide(false) wakes and resumes it',
            {'hid1': hid1, 'hid2': hid2, 'unhid': unhid},
        )

        # Background freeze (aoLevel(2)) holds W2 frames; aoFront resumes
        R("aoLevel(2); 0")
        pg.wait_for_timeout(80)
        frz1 = J(R, "({ fr: scDevV.fr, lv: AOS.lv, gate: AO.gate })")
        pg.wait_for_timeout(300)
        frz2 = J(R, "({ fr: scDevV.fr, lv: AOS.lv, gate: AO.gate })")
        R("aoFront('test'); 0")
        pg.wait_for_timeout(300)
        frz_after = J(R, "({ fr: scDevV.fr, lv: AOS.lv, running: SCI.running() })")
        ok(
            frz1['lv'] == 2 and frz1['gate'] and frz1['fr'] == frz2['fr']
            and frz_after['lv'] == 0 and frz_after['running'] and frz_after['fr'] > frz2['fr'] + 1,
            'background freeze (aoLevel(2)) stops W2 frames cleanly and aoFront() resumes Ambient motion',
            {'frz1': frz1, 'frz2': frz2, 'after': frz_after},
        )

        # Non-Ambient motion ('signal', 'trans') & AT.reduce=true: still dipole picture, zero ongoing frames
        for label, setup_js in (
            ('Motion=signal', "UI.lkMotion = 'signal'; AT.reduce = false; lkApply(); SCI.refresh(); 0"),
            ('Motion=trans', "UI.lkMotion = 'trans'; AT.reduce = false; lkApply(); SCI.refresh(); 0"),
            ('AT.reduce=true', "UI.lkMotion = 'ambient'; AT.reduce = true; lkApply(); SCI.refresh(); 0"),
        ):
            R(setup_js)
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            s1 = J(R, "({ still: SCI.still(), running: SCI.running(), fr: scDevV.fr, sfr: SCI.frames(), h: window.__scc1HashCanvas(scDevV.cv), blue: window.__scc1ScanW2().all.blue })")
            pg.wait_for_timeout(320)
            s2 = J(R, "({ running: SCI.running(), fr: scDevV.fr, sfr: SCI.frames(), h: window.__scc1HashCanvas(scDevV.cv) })")
            ok(
                s1['still'] and (not s1['running']) and (not s2['running'])
                and s1['blue'] >= 150
                and s1['fr'] == s2['fr'] and s1['sfr'] == s2['sfr']
                and s1['h'] == s2['h'],
                f'{label}: W2 renders one still dipole picture with zero ongoing animation frames',
                {'s1': {'still': s1['still'], 'run': s1['running'], 'fr': s1['fr'], 'blue': s1['blue']}, 's2': {'run': s2['running'], 'fr': s2['fr'], 'sameHash': s1['h'] == s2['h']}},
            )

        R("UI.lkMotion = 'ambient'; AT.reduce = false; lkApply(); SCI.refresh(); 0")
        pg.wait_for_timeout(120)

        # =====================================================================
        # 5. W2 toggles (UI.scOn=false, UI.scW.W2='off') & Light performance mode
        # =====================================================================
        R("UI.scOn = false; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        off_sc = J(R, "({ lv: SCI.level('W2'), k: scDevV.k, running: SCI.running(), nz: window.__scc1ScanW2().all.nonZero })")
        R("UI.scOn = true; UI.scW = { W2: 'off' }; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        off_w2 = J(R, "({ lv: SCI.level('W2'), k: scDevV.k, running: SCI.running(), nz: window.__scc1ScanW2().all.nonZero })")
        R("delete UI.scW; SCI.refresh(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        back_on = J(R, "({ lv: SCI.level('W2'), k: scDevV.k, running: SCI.running(), blue: window.__scc1ScanW2().all.blue })")
        ok(
            off_sc['lv'] == 0 and off_sc['k'] == 0 and (not off_sc['running']) and off_sc['nz'] == 0
            and off_w2['lv'] == 0 and off_w2['k'] == 0 and (not off_w2['running']) and off_w2['nz'] == 0
            and abs(back_on['lv'] - 0.45) < 1e-6 and abs(back_on['k'] - 0.45) < 1e-6
            and back_on['running'] and back_on['blue'] >= 150,
            'UI.scOn=false and UI.scW.W2="off" clear .scDevCv to 0 pixels and stop timer; re-enabling restores W2',
            {'scOff': off_sc, 'w2Off': off_w2, 'on': back_on},
        )

        # Light performance mode (body.lite)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        lite_mid = J(R, "({ display: getComputedStyle(scDevV.cv).display, lv: SCI.level('W2'), k: scDevV.k, running: SCI.running() })")
        R("renderFx(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        lite_fresh = J(R, "({ exists: !!document.querySelector('#fxin>canvas.scDevCv'), display: document.querySelector('#fxin>canvas.scDevCv') ? getComputedStyle(document.querySelector('#fxin>canvas.scDevCv')).display : null, lv: SCI.level('W2'), k: scDevV ? scDevV.k : -1, running: SCI.running(), nz: scDevV ? window.__scc1HashCanvas(scDevV.cv).nz : -1 })")
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        after_lite = J(R, "({ display: getComputedStyle(scDevV.cv).display, lv: SCI.level('W2'), k: scDevV.k, running: SCI.running(), blue: window.__scc1ScanW2().all.blue })")
        ok(
            lite_mid['display'] == 'none' and lite_mid['lv'] == 0 and lite_mid['k'] == 0 and (not lite_mid['running'])
            and lite_fresh['exists'] and lite_fresh['display'] == 'none' and lite_fresh['lv'] == 0 and lite_fresh['k'] == 0 and (not lite_fresh['running']) and lite_fresh['nz'] == 0
            and after_lite['display'] == 'block' and abs(after_lite['lv'] - 0.45) < 1e-6
            and abs(after_lite['k'] - 0.45) < 1e-6 and after_lite['running'] and after_lite['blue'] >= 150,
            'Light performance mode (body.lite) hides W2 (zero timer, zero pixels) mid-open and after renderFx(); leaving restores it',
            {'mid': lite_mid, 'fresh': lite_fresh, 'after': after_lite},
        )

        # =====================================================================
        # 6. W11 direct 2D context geometry contracts (scLane & scClip)
        # =====================================================================
        w11_dir = J(R, r"""(() => {
          const sv = { scOn: UI.scOn, scW: UI.scW, vx: V.x, vth: V.th, vppb: V.ppb, x0: X0, lite: document.body.classList.contains('lite') };
          UI.scOn = true; delete UI.scW; document.body.classList.remove('lite');
          V.x = 0; V.th = 64; X0 = 216;

          function runLane(ppb, scOn, scW, lite) {
            UI.scOn = scOn;
            if (scW === undefined) delete UI.scW; else UI.scW = scW;
            document.body.classList.toggle('lite', !!lite);
            V.ppb = ppb;
            const spy = window.__scc1SpyCtx();
            scLane(spy.ctx, 100, 500);
            return spy.ops;
          }
          const laneFaint = runLane(20, true, undefined, false);
          const laneZoomOut = runLane(2, true, undefined, false);
          const laneNorm = runLane(20, true, { W11: 'normal' }, false);
          const laneOffSc = runLane(20, false, undefined, false);
          const laneOffW11 = runLane(20, true, { W11: 'off' }, false);
          const laneLite = runLane(20, true, undefined, true);
          const laneZeroPpb = runLane(0, true, undefined, false);

          const G0 = { x: 100, y: 80, w: 160, h: 52, by: 96, bh: 36 };
          function runClip(G, scOn, scW, lite) {
            UI.scOn = scOn;
            if (scW === undefined) delete UI.scW; else UI.scW = scW;
            document.body.classList.toggle('lite', !!lite);
            const spy = window.__scc1SpyCtx();
            scClip(spy.ctx, G);
            return spy.ops;
          }
          const clipFaint = runClip(G0, true, undefined, false);
          const clipNorm = runClip(G0, true, { W11: 'normal' }, false);
          const clipSmallH = runClip({ ...G0, bh: 23 }, true, undefined, false);
          const clipSmallW = runClip({ ...G0, w: 39 }, true, undefined, false);
          const clipOffSc = runClip(G0, false, undefined, false);
          const clipOffW11 = runClip(G0, true, { W11: 'off' }, false);
          const clipLite = runClip(G0, true, undefined, true);

          UI.scOn = sv.scOn;
          if (sv.scW === undefined) delete UI.scW; else UI.scW = sv.scW;
          document.body.classList.toggle('lite', sv.lite);
          V.x = sv.vx; V.th = sv.vth; V.ppb = sv.vppb; X0 = sv.x0;
          return {
            laneFaint, laneZoomOut, laneNorm, laneOffSc, laneOffW11, laneLite, laneZeroPpb,
            clipFaint, clipNorm, clipSmallH, clipSmallW, clipOffSc, clipOffW11, clipLite,
          };
        })()""")

        # Check scLane faint (V.ppb=20, step=1 beat, y=100, V.th=64 -> by=156.5)
        lf_st = w11_dir['laneFaint']['strokes']
        lf_pts = lf_st[0]['pts'] if lf_st else []
        # First segment is baseline (M 216,156.5 -> L 500,156.5), followed by tick pairs (M x,156.5 -> L x,150.5 or 153.5)
        lf_ticks = [(lf_pts[i][1], lf_pts[i][2] - lf_pts[i + 1][2]) for i in range(2, len(lf_pts), 2)]
        bar_ticks = [h for _, h in lf_ticks if abs(h - 6.0) < 1e-6]
        beat_ticks = [h for _, h in lf_ticks if abs(h - 3.0) < 1e-6]
        # Zoomed out (V.ppb=2 -> step=4, bar-only 6 px ticks)
        lz_st = w11_dir['laneZoomOut']['strokes']
        lz_pts = lz_st[0]['pts'] if lz_st else []
        lz_ticks = [lz_pts[i][2] - lz_pts[i + 1][2] for i in range(2, len(lz_pts), 2)]
        ok(
            len(lf_st) == 1
            and lf_st[0]['lw'] == 1
            and lf_st[0]['style'] == 'rgba(110,160,255,0.153)'
            and lf_pts[0:2] == [['M', 216, 156.5], ['L', 500, 156.5]]
            and len(bar_ticks) >= 3 and len(beat_ticks) >= 9
            and all(x >= 216 for x, _ in lf_ticks)
            and len(lz_st) == 1 and len(lz_ticks) >= 10 and all(abs(h - 6.0) < 1e-6 for h in lz_ticks)
            and len(w11_dir['laneNorm']['strokes']) == 1
            and w11_dir['laneNorm']['strokes'][0]['style'] == 'rgba(110,160,255,0.340)'
            and len(w11_dir['laneOffSc']['strokes']) == 0
            and len(w11_dir['laneOffW11']['strokes']) == 0
            and len(w11_dir['laneLite']['strokes']) == 0
            and len(w11_dir['laneZeroPpb']['strokes']) == 0,
            'W11 scLane draws faint/normal baseline + 6px bar / 3px beat ticks (bar-only when zoomed out) and respects all guards',
            {
                'faintStyle': lf_st[0]['style'] if lf_st else None,
                'bars': len(bar_ticks), 'beats': len(beat_ticks),
                'zoomOutTicks': len(lz_ticks), 'zoomOutBarOnly': all(abs(h - 6.0) < 1e-6 for h in lz_ticks),
                'normStyle': w11_dir['laneNorm']['strokes'][0]['style'] if w11_dir['laneNorm']['strokes'] else None,
            },
        )

        # Check scClip faint (G0: x=100, w=160, by=96, bh=36 -> y0=114, hh=15 -> ticks at 129.5, 114.5, 99.5)
        cf_st = w11_dir['clipFaint']['strokes']
        cf_s0 = cf_st[0] if len(cf_st) > 0 else {}
        cf_s1 = cf_st[1] if len(cf_st) > 1 else {}
        exp_ticks = [
            ['M', 104, 129.5], ['L', 110, 129.5],
            ['M', 104, 114.5], ['L', 110, 114.5],
            ['M', 104, 99.5], ['L', 110, 99.5],
        ]
        ok(
            len(cf_st) == 2
            and cf_s0.get('style') == 'rgba(255,255,255,0.135)' and cf_s0.get('lw') == 1
            and cf_s0.get('dash') == [3, 4]
            and cf_s0.get('pts') == [['M', 114, 114.5], ['L', 256, 114.5]]
            and cf_s1.get('dash') == []
            and cf_s1.get('pts') == exp_ticks
            and w11_dir['clipFaint']['dashes'] == [[3, 4], []]
            and len(w11_dir['clipNorm']['strokes']) == 2
            and w11_dir['clipNorm']['strokes'][0]['style'] == 'rgba(255,255,255,0.300)'
            and len(w11_dir['clipSmallH']['strokes']) == 0
            and len(w11_dir['clipSmallW']['strokes']) == 0
            and len(w11_dir['clipOffSc']['strokes']) == 0
            and len(w11_dir['clipOffW11']['strokes']) == 0
            and len(w11_dir['clipLite']['strokes']) == 0,
            'W11 scClip draws dashed [3,4] zero line + +1/0/-1 ticks at left edge and respects size/toggle/Light guards',
            {'s0': cf_s0, 's1': cf_s1, 'normStyle': w11_dir['clipNorm']['strokes'][0]['style'] if w11_dir['clipNorm']['strokes'] else None},
        )

        # =====================================================================
        # 7. W11 live drawArr(false) integration, zero-timer guarantee & #arr pixels
        # =====================================================================
        # Select instrument track so W2 is inactive and SCI.running() is purely tested for W11
        w11_live = J(R, r"""(() => {
          selT = window.__scc1InstId;
          renderFx();
          UI.scOn = true; delete UI.scW;
          V.x = 0; V.y = 0; V.th = 64; V.ppb = 24;
          selC = null; SELCS.clear(); hovC = null;
          layoutRows();
          const tEmpty = S.tracks.find(t => t.id === window.__scc1AudioId);
          const idx = S.tracks.indexOf(tEmpty);
          const yLane = AY + TRY[idx] - V.y;
          const by = Math.round(yLane + V.th - 8);

          // Spy on scLane & scClip during live drawArr(false)
          const origLane = scLane, origClip = scClip;
          const calls = { lane: [], clip: [] };
          scLane = function(g, y, w) { calls.lane.push({ y, w }); return origLane.apply(this, arguments); };
          scClip = function(g, G) { calls.clip.push({ x: G.x, y: G.y, w: G.w, bh: G.bh }); return origClip.apply(this, arguments); };

          const views0 = SCI.views();
          drawArr(false);
          const laneCallsOn = calls.lane.slice();
          const runningAfter = SCI.running();
          const viewsAfter = SCI.views();
          const snapLaneOn = window.__scc1SnapArr(X0 + 8, by - 7, X0 + 260, by + 2);

          // Turn Science drawings off -> baseline vanishes on #arr
          UI.scOn = false;
          drawArr(false);
          const snapLaneOff = window.__scc1SnapArr(X0 + 8, by - 7, X0 + 260, by + 2);
          const laneDiff = window.__scc1DiffSnap(snapLaneOn, snapLaneOff);

          // Narrow track height (V.th < 30) skips scLane completely
          UI.scOn = true;
          V.th = 26;
          calls.lane.length = 0;
          drawArr(false);
          const narrowLaneCalls = calls.lane.length;
          V.th = 64;
          layoutRows();

          // Add an unloaded audio clip (buf not in BUFS) to the empty audio track
          const cMiss = mkClip({ start: 2, len: 16, name: 'Missing.wav', buf: 'scc1_missing_buf', dur: 8, gain: 0, fi: 0, fo: 0 });
          tEmpty.clips.push(cMiss);
          calls.lane.length = 0; calls.clip.length = 0;
          CLC.clear();
          drawArr(false);
          const laneCallsWithClip = calls.lane.filter(c => Math.abs(c.y - yLane) < 2).length;
          const clipCallsOn = calls.clip.slice();
          const G = clipGeom(idx, cMiss);
          const snapTicksOn = window.__scc1SnapArr(G.x + 2, G.by, G.x + 12, G.by + G.bh);
          const snapTopTickOn = window.__scc1SnapArr(G.x + 2, G.by + 1, G.x + 12, G.by + 6);
          const snapDashOn = window.__scc1SnapArr(G.x + 220, G.by + G.bh / 2 - 3, G.x + G.w - 5, G.by + G.bh / 2 + 3);

          UI.scOn = false;
          CLC.clear();
          drawArr(false);
          const snapTicksOff = window.__scc1SnapArr(G.x + 2, G.by, G.x + 12, G.by + G.bh);
          const snapTopTickOff = window.__scc1SnapArr(G.x + 2, G.by + 1, G.x + 12, G.by + 6);
          const snapDashOff = window.__scc1SnapArr(G.x + 220, G.by + G.bh / 2 - 3, G.x + G.w - 5, G.by + G.bh / 2 + 3);
          const tickDiff = window.__scc1DiffSnap(snapTicksOn, snapTicksOff);
          const topTickDiff = window.__scc1DiffSnap(snapTopTickOn, snapTopTickOff);
          const dashDiff = window.__scc1DiffSnap(snapDashOn, snapDashOff);

          // Light performance mode suppresses both scLane and scClip output on #arr
          // Compare UI.scOn=true vs UI.scOn=false both INSIDE Light mode so UI.lite clip styling stays identical
          pmSetStop(1);
          const lvLiteW11 = SCI.level('W11');
          UI.scOn = true;
          CLC.clear();
          drawArr(false);
          const snapDashLiteOn = window.__scc1SnapArr(G.x + 220, G.by + G.bh / 2 - 3, G.x + G.w - 5, G.by + G.bh / 2 + 3);
          UI.scOn = false;
          CLC.clear();
          drawArr(false);
          const snapDashLiteOff = window.__scc1SnapArr(G.x + 220, G.by + G.bh / 2 - 3, G.x + G.w - 5, G.by + G.bh / 2 + 3);
          const dashLiteDiff = window.__scc1DiffSnap(snapDashLiteOn, snapDashLiteOff);

          tEmpty.clips.length = 0;
          UI.scOn = true;
          drawArr(false);
          const snapLaneLiteOn = window.__scc1SnapArr(X0 + 8, by - 7, X0 + 260, by + 2);
          UI.scOn = false;
          drawArr(false);
          const snapLaneLiteOff = window.__scc1SnapArr(X0 + 8, by - 7, X0 + 260, by + 2);
          const laneLiteDiff = window.__scc1DiffSnap(snapLaneLiteOn, snapLaneLiteOff);
          UI.scOn = true;
          pmSetOn(false);

          scLane = origLane; scClip = origClip;
          CLC.clear();
          drawArr(false);
          return {
            idx, yLane, views0, viewsAfter, runningAfter,
            laneHit: laneCallsOn.some(c => Math.abs(c.y - yLane) < 2),
            laneDiff, narrowLaneCalls,
            laneCallsWithClip, clipCallsCount: clipCallsOn.length,
            tickDiff, topTickDiff, dashDiff, lvLiteW11,
            dashLitePx: dashLiteDiff.px, laneLitePx: laneLiteDiff.px,
          };
        })()""")
        ok(
            w11_live['laneHit']
            and w11_live['viewsAfter'] == w11_live['views0']
            and (not w11_live['runningAfter'])
            and w11_live['laneDiff']['px'] >= 150
            and w11_live['laneDiff']['blueDelta'] >= 1500
            and w11_live['narrowLaneCalls'] == 0,
            'W11 scLane runs inside drawArr(false) with zero SCI views/timers, draws blue baseline+ticks on #arr, and skips V.th<30',
            {k: w11_live[k] for k in ('laneHit', 'views0', 'viewsAfter', 'runningAfter', 'laneDiff', 'narrowLaneCalls')},
        )
        ok(
            w11_live['laneCallsWithClip'] == 0
            and w11_live['clipCallsCount'] >= 1
            and w11_live['topTickDiff']['px'] >= 5
            and w11_live['tickDiff']['px'] >= 6
            and w11_live['tickDiff']['lumDelta'] > 60
            and w11_live['dashDiff']['px'] >= 25
            and w11_live['dashDiff']['lumDelta'] > 250
            and w11_live['lvLiteW11'] == 0
            and w11_live['dashLitePx'] == 0
            and w11_live['laneLitePx'] == 0,
            'unloaded audio clip stops scLane, draws scClip (+1/0/-1 ticks & dashed zero line) on #arr, and Light mode suppresses both',
            {k: w11_live[k] for k in ('laneCallsWithClip', 'clipCallsCount', 'topTickDiff', 'tickDiff', 'dashDiff', 'lvLiteW11', 'dashLitePx', 'laneLitePx')},
        )

        # =====================================================================
        # 8. 90% interface scale (ZOOM=0.9) and Light theme (tm-light)
        # =====================================================================
        R("selT = window.__scc1AudioId; UI.scale = 90; applyScale(); renderFx(); drawArr(false); 0")
        pg.wait_for_timeout(180)
        pg.evaluate(WAIT_FRAME)
        sc_90 = J(R, "({ zoom: ZOOM, w2: window.__scc1ScanW2() })")
        R("UI.scale = 100; applyScale(); renderFx(); drawArr(false); 0")
        pg.wait_for_timeout(120)
        ok(
            abs(sc_90['zoom'] - 0.9) < 1e-2
            and sc_90['w2']['exists']
            and sc_90['w2']['dw'] <= 2.5 and sc_90['w2']['dh'] <= 2.5
            and sc_90['w2']['all']['blue'] >= 100
            and sc_90['w2']['all']['amber'] >= 8,
            'at 90% interface scale (ZOOM=0.9), W2 scales with #fxin and renders cleanly alongside W11',
            {'z': sc_90['zoom'], 'dw': sc_90['w2']['dw'], 'dh': sc_90['w2']['dh'], 'all': sc_90['w2']['all']},
        )

        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__scc1PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); renderFx(); drawArr(false); 0")
            pg.wait_for_timeout(180)
            pg.evaluate(WAIT_FRAME)
            lt_tm = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), w2: window.__scc1ScanW2() })")
            R("if (window.__scc1PrevTm && window.__scc1PrevTm.id) lfTmPick(window.__scc1PrevTm.id, window.__scc1PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(180)
            ok(
                lt_tm['tmLight'] and lt_tm['w2']['exists']
                and lt_tm['w2']['all']['blue'] >= 150,
                'Light theme (tm-light) renders W2 and W11 cleanly without errors',
                {'tmLight': lt_tm['tmLight'], 'all': lt_tm['w2']['all']},
            )

        # =====================================================================
        # 9. Restore baseline state & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          aoFront('test');
          pmSetOn(false);
          devHide(false);
          const sv = window.__scc1Save;
          if (sv) {
            UI.scOn = sv.scOn;
            if (sv.scW === undefined) delete UI.scW; else UI.scW = sv.scW;
            UI.lkMotion = sv.lkMotion;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            UI.aoVisuals = sv.aoVisuals;
            UI.fxHide = sv.fxHide;
            V.x = sv.vx; V.y = sv.vy; V.th = sv.vth; V.ppb = sv.vppb;
            AT.reduce = false;
            applyScale();
            lkApply();
            pmApply();
          }
          if (window.__scc1AudioId) {
            S.tracks = S.tracks.filter(t => t.id !== window.__scc1AudioId);
          }
          if (window.__scc1InstId) selT = window.__scc1InstId;
          CLC.clear();
          renderHeaders();
          renderFx();
          drawArr(false);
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
