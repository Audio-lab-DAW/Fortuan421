#!/usr/bin/env python3
# for: task GEM-43
# target: task TNT (10 Dec 2026, v1.028: half Dark tint on track headers, wider Frosting range, no blur flicker while moving windows)
"""Task TNT (half Dark tint on track headers, wider Frosting range, no blur flicker while moving windows):
   - Presence, constants & math:
     * tntGain, tntApply, tntGrow, mxgDk, gleSync, gxFr, uvPWatch, uvPFlats,
       uvPUnwatch exist; TNT is an object; TNT_M === 320.
     * AudioLabGlass.BLUR is { light: 2, regular: 3, heavy: 5 } (wider Frosting
       range: Light 3->2, Regular 4->3, Heavy unchanged at 5).
     * tntGain() clamps UI.gDark to [0, 90] and returns (1 - v/2) / (1 - v) for
       v > 0 (1 at 0, 1.125 at 20%, 1.5 at 50%, 3.0 at 80%, 5.5 at 90%/120%).
     * tntGrow([x, y, w, h]) expands every edge by TNT_M (320 CSS px) without
       mutating the input array.
     * gxFr() returns 0.6 (light), 1.2 (regular), 3 (heavy) for the 2D ruler
       strip blur behind track headers (#lfhrb).
   - Half Dark tint on track headers ('hglass') vs full Dark tint elsewhere:
     * At UI.gDark = 0: mxgDk() injects empty #mxgDkCss (no filter pass on
       #glassCv/.glfCv/.dvgCv), computed filter on #glassCv is 'none',
       TNT.k === 1, TNT.g === GLE.g.
     * Driving Settings > Glass > Dark tint (#setGDark) to 50%: updates UI.gDark,
       #setGDarkO ('50%'), #mxgDkCss ('brightness(0.500)'), computed filter on
       #glassCv ('brightness(0.5)'), and sets TNT.k === 1.5 on 'hglass' ONLY
       (other docked panels like 'tr'/'fxglass'/'fxband' never receive gain).
     * Changing UI.gDark directly and running gleSync() detects TNT.k mismatch
       and re-applies gain; repeating tntApply() with unchanged k & g is a cached
       no-op.
     * Rebuilding GLE.g (Solid -> Glass via gleSet('lv', ...)) creates a fresh
       engine instance and gleSync() re-applies hglass gain via GLE.g !== TNT.g.
     * lfHrFix compatibility: updatePanel('hglass', { gain }) passes through
       untouched when lfHrFeed() has wrapped GLE.g.updatePanel.
   - Direct WebGL2 AudioLabGlass shader verification (panel `gain` + `BLUR`):
     * Standalone 320x160 WebGL2 engine verifies panel option `gain` (uniform gn):
       default (omitted) matches gain=1.0, gain=1.5 lifts mid-dark backdrop 1.5x
       (so with CSS brightness(0.5) it lands at 0.75x = half Dark tint), gain=2.0
       lifts 2.0x, gain=0.5 halves, and resetting gain=1.0 matches baseline.
     * Pyramid level plans (g.info.levels): at level 'glass', light=[4],
       regular=[4, 8], heavy=[4, 8, 16, 32]; at level 'light', light=[8],
       regular=[8], heavy=[8, 16, 32].
     * Real rendered step-edge contrast decreases strictly light > regular > heavy
       under both look=0 (dual-Kawase) and look=1 (Gaussian + tent up).
     * Live app gleSet('blur', ...) propagates to GLE.g.info.blur / info.levels,
       gxFr(), and GF2 (UVP.s = 1 at light/regular, 0.35 at heavy).
   - No blur flicker while moving a floating window (tntGrow + uvPWatch + uvPFlats):
     * Unit check: uvPWatch(T) marks a previously unwatched target with an
       existing cached canvas (T.cv && !T.mo && !T.dirty) dirty immediately so
       stale copies repaint before a window reaches them; calling uvPWatch(T)
       while already watching (T.mo active) is an early-return no-op.
     * Live floating glass (#lufsPop.pinned) at three positions relative to
       #hdrcol (UVP target 'hd'):
       1) Far (> 320 px away): 'hd' is unwatched (mo === null), no canvas painted,
          not in L.flats.
       2) Near (within TNT_M = 320 px, NOT overlapping #hdrcol): 'hd' is watched
          and pre-rendered (T.cv ready, T.ver >= 1), while 'p:hd' is NOT yet
          uploaded to L.flats (since window does not overlap 'hd').
       3) Overlapping #hdrcol: on the VERY FIRST synchronous glfTick() frame
          (before any setTimeout uvPRun), L.flats immediately includes 'p:hd'
          using the pre-rendered canvas (zero frames with missing glass copy).
       4) Move far -> unwatch -> simulate stale flag (T.dirty = false) -> return
          to Near zone: uvPWatch marks T.dirty = true and repaints (T.ver bumps)
          before overlap.
   - 90% interface scale (ZOOM = 0.9) & Light theme ('chart'), clean state
     restoration, and zero console/page errors.
   python3 tools/ui-tests/taskTNT.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function tntGain(' not in SRC or 'function tntGrow(' not in SRC or 'function tntApply(' not in SRC:
    print('task TNT is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('tnti')) {
    sessionStorage.setItem('tnti', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false
    }));
  }
})();"""
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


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
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R(r"""(() => {
      if (typeof WS === 'object' && WS.on) wsClose();
      if (typeof TUT === 'object' && TUT.on && typeof tutSet === 'function') tutSet(false);
      if (typeof pmSetOn === 'function') pmSetOn(false);
      if (typeof lmClose === 'function') lmClose();
      if (typeof closeSet === 'function') closeSet();
      if (UI.devPop) devPop(false);
      if (UI.fxHide) devHide(false);
      if (UI.tracksRight) { UI.tracksRight = false; applyLayout(); }
      stop();
      UI.follow = false;
      return 0;
    })()""")
    R("openDemoFractals(); 0")
    pg.wait_for_function("()=>AudioLab.run('S.tracks.some(t=>t.clips&&t.clips.length>0)')", timeout=20000)
    pg.wait_for_timeout(1200)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R(r"""(() => {
      pmSetOn(false);
      UI.trans = 100;
      UI.gDark = 0;
      UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' });
      mxgDk();
      gleApply();
      applyTrans();
      dirty = true;
      return 0;
    })()""")
    pg.wait_for_timeout(350)
    pg.evaluate(WAIT_FRAME)
    return b, ctx, pg, R, logs


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)

        # Save baseline state for clean restoration at the end
        R(r"""(() => {
          window.__tntSave = {
            gDark: UI.gDark,
            trans: UI.trans,
            gl: UI.gl ? Object.assign({}, UI.gl) : null,
            scale: UI.scale,
            tracksRight: !!UI.tracksRight,
            tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
            tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null,
            pmOn: typeof PM === 'object' ? PM.on : false,
            pmStop: typeof PM === 'object' ? PM.stop : 3
          };
          return 0;
        })()""")

        # =====================================================================
        # 1. Presence, constants, tntGain(), tntGrow(), BLUR & gxFr()
        # =====================================================================
        unit = J(R, r"""(() => {
          const oDark = UI.gDark, oGl = UI.gl ? Object.assign({}, UI.gl) : null;
          try {
            const hasFns = [
              typeof tntGain, typeof tntApply, typeof tntGrow, typeof mxgDk,
              typeof gleSync, typeof gxFr, typeof uvPWatch, typeof uvPFlats, typeof uvPUnwatch
            ].every(t => t === 'function');
            const hasObj = typeof TNT === 'object' && TNT !== null && TNT_M === 320;
            const blurObj = AudioLabGlass && AudioLabGlass.BLUR
              ? { light: AudioLabGlass.BLUR.light, regular: AudioLabGlass.BLUR.regular, heavy: AudioLabGlass.BLUR.heavy }
              : null;

            // tntGain() across clamping & standard values
            const gains = {};
            for (const [k, v] of [['undef', undefined], ['null', null], ['neg', -20], ['0', 0], ['20', 20], ['50', 50], ['80', 80], ['90', 90], ['120', 120]]) {
              UI.gDark = v;
              gains[k] = tntGain();
            }

            // tntGrow() expands by TNT_M = 320 without mutating input
            const srcR = [100, 200, 300, 150];
            const grown = tntGrow(srcR);
            const srcUnchanged = srcR[0] === 100 && srcR[1] === 200 && srcR[2] === 300 && srcR[3] === 150;

            // gxFr() across Frosting presets
            const gx = {};
            for (const preset of ['light', 'regular', 'heavy']) {
              UI.gl = Object.assign({}, UI.gl || {}, { blur: preset });
              gx[preset] = gxFr();
            }

            return {
              hasFns, hasObj, blurObj, gains, grown, srcUnchanged, gx,
              gleOn: GLE.on === true,
              gleMode: GLE.g ? GLE.g.mode : null,
              hasHglass: !!(GLE.g && GLE.g.hasPanel('hglass'))
            };
          } finally {
            UI.gDark = oDark;
            UI.gl = oGl;
            mxgDk();
            gleApply();
          }
        })()""")
        ok(
            unit['hasFns'] and unit['hasObj']
            and unit['blurObj'] == {'light': 2, 'regular': 3, 'heavy': 5}
            and unit['gleOn'] and unit['gleMode'] == 'gl' and unit['hasHglass'],
            'task TNT symbols, TNT_M=320, BLUR={light:2, regular:3, heavy:5} and active WebGL2 hglass panel exist',
            {k: unit[k] for k in ('hasFns', 'hasObj', 'blurObj', 'gleOn', 'gleMode', 'hasHglass')},
        )
        g = unit['gains']
        ok(
            g['undef'] == 1 and g['null'] == 1 and g['neg'] == 1 and g['0'] == 1
            and abs(g['20'] - 1.125) < 1e-9
            and abs(g['50'] - 1.5) < 1e-9
            and abs(g['80'] - 3.0) < 1e-9
            and abs(g['90'] - 5.5) < 1e-9
            and abs(g['120'] - 5.5) < 1e-9
            and unit['grown'] == [-220, -120, 940, 790]
            and unit['srcUnchanged']
            and unit['gx'] == {'light': 0.6, 'regular': 1.2, 'heavy': 3},
            'tntGain() half-tint curve (0..90% clamped), tntGrow() 320px expansion & gxFr() (0.6 / 1.2 / 3) match spec',
            {'gains': g, 'grown': unit['grown'], 'gx': unit['gx']},
        )

        # =====================================================================
        # 2. Half Dark tint wiring: #setGDark, #mxgDkCss, tntApply, gleSync & rebuild
        # =====================================================================
        tint_chk = J(R, r"""(() => {
          const cv = document.getElementById('glassCv');
          const el = document.getElementById('setGDark');
          const out = document.getElementById('setGDarkO');
          const cssEl = () => document.getElementById('mxgDkCss');

          // 2a. Baseline gDark = 0 -> no filter pass, TNT.k = 1
          UI.gDark = 0;
          const r0 = mxgDk();
          const css0 = cssEl() ? cssEl().textContent : null;
          const flt0 = cv ? getComputedStyle(cv).filter : null;
          const tnt0 = { k: TNT.k, sameG: TNT.g === GLE.g };

          // 2b. Spy on GLE.g.updatePanel to prove only 'hglass' gets gain & caching prevents duplicate calls
          const calls = [];
          const g1 = GLE.g;
          const origUp = g1.updatePanel;
          g1.updatePanel = function(id, d) {
            if (d && 'gain' in d) calls.push({ id, gain: d.gain });
            return origUp.apply(this, arguments);
          };
          let slider50 = null, cachedNoop = false, sync40 = null;
          try {
            // Drive the real Settings > Glass > Dark tint slider to 50%
            if (el) {
              el.value = '50';
              el.dispatchEvent(new Event('input', { bubbles: true }));
            } else {
              UI.gDark = 50;
              mxgDk();
            }
            const css50 = cssEl() ? cssEl().textContent : '';
            const flt50 = cv ? getComputedStyle(cv).filter : '';
            slider50 = {
              uiDark: UI.gDark,
              outText: out ? out.textContent : null,
              hasFilterRule: css50.includes('brightness(0.500)') && css50.includes('#glassCv') && css50.includes('.glfCv') && css50.includes('.dvgCv'),
              computedFilter: flt50,
              tntK: TNT.k,
              sameG: TNT.g === GLE.g,
              callsAfter50: calls.slice()
            };

            // Calling tntApply() again with same k & g must be a no-op
            const nBefore = calls.length;
            tntApply();
            cachedNoop = calls.length === nBefore;

            // Changing UI.gDark directly to 40 and running gleSync() updates hglass gain automatically
            UI.gDark = 40;
            gleSync();
            sync40 = {
              tntK: TNT.k,
              expectedK: (1 - 0.2) / (1 - 0.4),
              lastCall: calls[calls.length - 1] || null,
              onlyHglass: calls.every(c => c.id === 'hglass')
            };
          } finally {
            g1.updatePanel = origUp;
          }

          // 2c. Engine rebuild (Solid -> Glass): new GLE.g !== TNT.g must re-apply gain on gleSync
          UI.gDark = 60;
          mxgDk();
          const oldG = GLE.g;
          gleSet('lv', 'solid');
          const midOff = !GLE.on && GLE.g === null;
          gleSet('lv', 'glass');
          const newG = GLE.g;
          const rebuild = {
            midOff,
            newEngine: !!(newG && newG !== oldG),
            hasHglass: !!(newG && newG.hasPanel('hglass')),
            tntSameNewG: TNT.g === newG,
            tntK: TNT.k,
            expectedK: (1 - 0.3) / (1 - 0.6)
          };

          // 2d. lfHrFix compatibility: gain-only patch (no rect) returns unchanged
          const lfOk = typeof lfHrFix === 'function'
            ? (() => { const d = { gain: 1.5 }; return lfHrFix(d) === d; })()
            : true;

          return { r0, css0, flt0, tnt0, hasSlider: !!el, slider50, cachedNoop, sync40, rebuild, lfOk };
        })()""")
        ok(
            tint_chk['r0'] == 0 and tint_chk['css0'] == '' and tint_chk['flt0'] == 'none'
            and tint_chk['tnt0'] == {'k': 1, 'sameG': True},
            'At UI.gDark=0: #mxgDkCss is empty (no filter pass), #glassCv filter is none, TNT.k=1',
            {k: tint_chk[k] for k in ('r0', 'css0', 'flt0', 'tnt0')},
        )
        s50 = tint_chk['slider50']
        ok(
            tint_chk['hasSlider']
            and s50['uiDark'] == 50 and s50['outText'] == '50%'
            and s50['hasFilterRule'] and 'brightness(0.5)' in s50['computedFilter']
            and abs(s50['tntK'] - 1.5) < 1e-9 and s50['sameG']
            and len(s50['callsAfter50']) == 1 and s50['callsAfter50'][0]['id'] == 'hglass'
            and abs(s50['callsAfter50'][0]['gain'] - 1.5) < 1e-9
            and tint_chk['cachedNoop'] is True,
            'Dragging #setGDark to 50% darkens glass canvases via CSS brightness(0.5) & lifts only hglass by gain=1.5 (cached)',
            {'s50': s50, 'cachedNoop': tint_chk['cachedNoop']},
        )
        ok(
            abs(tint_chk['sync40']['tntK'] - tint_chk['sync40']['expectedK']) < 1e-9
            and tint_chk['sync40']['onlyHglass']
            and tint_chk['rebuild']['midOff'] and tint_chk['rebuild']['newEngine']
            and tint_chk['rebuild']['hasHglass'] and tint_chk['rebuild']['tntSameNewG']
            and abs(tint_chk['rebuild']['tntK'] - tint_chk['rebuild']['expectedK']) < 1e-9
            and tint_chk['lfOk'],
            'gleSync() tracks UI.gDark changes and re-applies hglass gain after Solid->Glass engine rebuild (lfHrFix safe)',
            {'sync40': tint_chk['sync40'], 'rebuild': tint_chk['rebuild'], 'lfOk': tint_chk['lfOk']},
        )

        # Reset Dark tint back to 0 before shader/frosting tests
        R("UI.gDark = 0; mxgDk(); 0")

        # =====================================================================
        # 3. Direct WebGL2 AudioLabGlass shader checks: `gain` uniform & `BLUR`
        # =====================================================================
        shader_chk = J(R, r"""(() => {
          const cv = document.createElement('canvas');
          const g = AudioLabGlass.create(cv, {
            autoResize: false, dpr: 1, level: 'glass', blur: 'light', lens: 'off',
            allowSoftware: true,
            backdropColor: [0, 0, 0],
            face: { sat: 1, mul: 1, add: 0 },
            rim: { width: 0, base: 0, lit: 0 },
            kinds: { docked: { shadow: 0, tint: 0, fixed: true, edges: 'none' } }
          });
          if (!g || g.mode !== 'gl') {
            try { if (g) g.destroy(); } catch (_) {}
            return { mode: g ? g.mode : 'none', reason: g ? g.reason : 'create failed' };
          }
          try {
            g.resize(320, 160, 1);
            let tNow = 100;
            const readPx = (x, y) => {
              const px = new Uint8Array(4);
              g.gl.readPixels(x, y, 1, 1, g.gl.RGBA, g.gl.UNSIGNED_BYTE, px);
              return [px[0], px[1], px[2], px[3]];
            };
            const readRow = () => {
              const px = new Uint8Array(320 * 4);
              g.gl.readPixels(0, 80, 320, 1, g.gl.RGBA, g.gl.UNSIGNED_BYTE, px);
              return px;
            };

            // 3a. Panel `gain` uniform (gn): uniform mid-dark backdrop [0.24, 0.24, 0.24] (avoids 8-bit clipping up to gain=4)
            g.setLook(0);
            g.setBlurPreset('light');
            g.setScene({
              lanes: [],
              clips: [{ x: 0, y: 0, w: 32, h: 160, color: [0.24, 0.24, 0.24, 1], alpha: 1, titleH: 0 }],
              bg: [0.24, 0.24, 0.24, 1], titleH: 0, bodyAlpha: 1,
              scrollX: 0, scrollY: 0, zoom: 10, originX: 0, rect: [0, 0, 320, 160]
            });
            g.addPanel({ id: 'left', rect: [0, 0, 160, 160], kind: 'docked', tintAmount: 0, lens: false, edges: 'none' });
            g.addPanel({ id: 'right', rect: [160, 0, 160, 160], kind: 'docked', tintAmount: 0, lens: false, edges: 'none', gain: 1.5 });
            g.render(tNow); tNow += 50;
            const pDef = readPx(80, 80)[0];
            const p15 = readPx(240, 80)[0];

            g.updatePanel('right', { gain: 2.0 });
            g.render(tNow); tNow += 50;
            const p20 = readPx(240, 80)[0];

            g.updatePanel('right', { gain: 0.5 });
            g.render(tNow); tNow += 50;
            const p05 = readPx(240, 80)[0];

            g.updatePanel('right', { gain: 1.0 });
            g.render(tNow); tNow += 50;
            const p10 = readPx(240, 80)[0];

            // 3b. Pyramid level plans across Glass & Light levels
            const plans = { glass: {}, light: {} };
            for (const lv of ['glass', 'light']) {
              g.setLevel(lv);
              for (const b of ['light', 'regular', 'heavy']) {
                g.setBlurPreset(b);
                plans[lv][b] = g.info.levels.slice();
              }
            }

            // 3c. Rendered step-edge sharpness across light / regular / heavy (both look=0 and look=1)
            g.removePanel('left');
            g.removePanel('right');
            g.setLevel('glass');
            g.addPanel({ id: 'full', rect: [0, 0, 320, 160], kind: 'docked', tintAmount: 0, lens: false, edges: 'none', clear: 0, gain: 1 });
            g.setScene({
              lanes: [],
              clips: [{ x: 16, y: 0, w: 16, h: 160, color: [1, 1, 1, 1], alpha: 1, titleH: 0 }],
              bg: [0, 0, 0, 1], titleH: 0, bodyAlpha: 1,
              scrollX: 0, scrollY: 0, zoom: 10, originX: 0, rect: [0, 0, 320, 160]
            });

            const edgeSharpness = (lookVal) => {
              g.setLook(lookVal);
              const out = {};
              for (const b of ['light', 'regular', 'heavy']) {
                g.setBlurPreset(b);
                g.render(tNow); tNow += 50;
                const row = readRow();
                let sum = 0;
                for (let x = 128; x < 192; x++) sum += Math.abs(row[x * 4] - 127.5);
                out[b] = +(sum / 64).toFixed(2);
              }
              return out;
            };
            const sharp0 = edgeSharpness(0);
            const sharp1 = edgeSharpness(1);

            return { mode: 'gl', pDef, p15, p20, p05, p10, plans, sharp0, sharp1 };
          } finally {
            g.destroy();
          }
        })()""")
        ok(
            shader_chk.get('mode') == 'gl'
            and 54 <= shader_chk['pDef'] <= 68
            and abs(shader_chk['p15'] - shader_chk['pDef'] * 1.5) <= 3.5
            and abs(shader_chk['p20'] - shader_chk['pDef'] * 2.0) <= 4.0
            and abs(shader_chk['p05'] - shader_chk['pDef'] * 0.5) <= 3.0
            and abs(shader_chk['p10'] - shader_chk['pDef']) <= 1,
            'WebGL2 panel `gain` uniform scales glass brightness linearly (default=1, 1.5x, 2.0x, 0.5x, reset=1)',
            {k: shader_chk.get(k) for k in ('mode', 'pDef', 'p15', 'p20', 'p05', 'p10')},
        )
        ok(
            shader_chk.get('mode') == 'gl'
            and shader_chk['plans']['glass'] == {'light': [4], 'regular': [4, 8], 'heavy': [4, 8, 16, 32]}
            and shader_chk['plans']['light'] == {'light': [8], 'regular': [8], 'heavy': [8, 16, 32]}
            and shader_chk['sharp0']['light'] > shader_chk['sharp0']['regular'] > shader_chk['sharp0']['heavy']
            and shader_chk['sharp0']['light'] - shader_chk['sharp0']['heavy'] >= 20
            and shader_chk['sharp1']['light'] > shader_chk['sharp1']['regular'] > shader_chk['sharp1']['heavy']
            and shader_chk['sharp1']['light'] - shader_chk['sharp1']['heavy'] >= 20,
            'Wider Frosting BLUR={2,3,5} produces [4]/[4,8]/[4,8,16,32] pyramids and strictly stronger blur light->regular->heavy',
            {'plans': shader_chk.get('plans'), 'sharp0': shader_chk.get('sharp0'), 'sharp1': shader_chk.get('sharp1')},
        )

        # Live app Frosting propagation: gleSet('blur', ...) -> GLE.g.info, gxFr(), GF2 (UVP.s)
        live_blur = J(R, r"""(() => {
          const res = {};
          for (const b of ['light', 'regular', 'heavy']) {
            gleSet('blur', b);
            res[b] = {
              gleBlur: gleBlur(),
              infoBlur: GLE.g ? GLE.g.info.blur : null,
              levels: GLE.g ? GLE.g.info.levels.slice() : null,
              gxFr: gxFr(),
              uvpS: UVP.s
            };
          }
          gleSet('blur', 'light');
          return res;
        })()""")
        ok(
            live_blur['light'] == {'gleBlur': 'light', 'infoBlur': 'light', 'levels': [4], 'gxFr': 0.6, 'uvpS': 1}
            and live_blur['regular'] == {'gleBlur': 'regular', 'infoBlur': 'regular', 'levels': [4, 8], 'gxFr': 1.2, 'uvpS': 1}
            and live_blur['heavy'] == {'gleBlur': 'heavy', 'infoBlur': 'heavy', 'levels': [4, 8, 16, 32], 'gxFr': 3, 'uvpS': 0.35},
            'Live gleSet(blur) updates GLE.g pyramid levels, gxFr() 2D blur factor, and GF2 UVP.s cleanly',
            live_blur,
        )

        # =====================================================================
        # 4. No blur flicker while moving windows: uvPWatch + tntGrow + uvPFlats
        # =====================================================================
        # 4a. Unit contract for uvPWatch(T): marks stale cached canvas dirty on re-watch, no-op when already watching
        watch_unit = J(R, r"""(() => {
          const fakeEl = document.createElement('div');
          const fakeCv = document.createElement('canvas');
          const T = { k: '__tnt_test', el: fakeEl, cv: fakeCv, mo: null, dirty: false, parts: null };
          uvPWatch(T);
          const afterWatch = { hasMo: !!T.mo, dirty: T.dirty === true };
          // While already watching, clearing dirty and calling uvPWatch again must early-return without re-dirtying
          T.dirty = false;
          const moRef = T.mo;
          uvPWatch(T);
          const whileWatching = { sameMo: T.mo === moRef, dirtyStayedFalse: T.dirty === false };
          uvPUnwatch(T);
          const afterUnwatch = { moCleared: T.mo === null, dirtyAfterUnwatch: T.dirty === true };
          // Simulate stale canvas (dirty cleared externally while unwatched) -> re-watching marks dirty
          T.dirty = false;
          uvPWatch(T);
          const onRewatch = { hasMo: !!T.mo, dirtyMarked: T.dirty === true };
          uvPUnwatch(T);
          return { afterWatch, whileWatching, afterUnwatch, onRewatch };
        })()""")
        ok(
            watch_unit['afterWatch'] == {'hasMo': True, 'dirty': True}
            and watch_unit['whileWatching'] == {'sameMo': True, 'dirtyStayedFalse': True}
            and watch_unit['afterUnwatch'] == {'moCleared': True, 'dirtyAfterUnwatch': True}
            and watch_unit['onRewatch'] == {'hasMo': True, 'dirtyMarked': True},
            'uvPWatch() marks existing cached canvases dirty when re-watching and early-returns when already watching',
            watch_unit,
        )

        # 4b. Live floating glass (#lufsPop.pinned): Far -> Near (pre-rendered within TNT_M) -> Overlapping (instant flat)
        R("if (typeof lmClose === 'function') lmClose(); lmOpen(); 0")
        pg.wait_for_timeout(80)
        far_chk = J(R, r"""(() => {
          lfLmPin(true);
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const hdEl = document.getElementById('hdrcol');
          if (!pop || !T_hd || !hdEl) return { ready: false };

          // Place #lufsPop.pinned FAR to the right (> TNT_M = 320 CSS px clear of #hdrcol)
          const hdR = glfR(hdEl.getBoundingClientRect());
          const farLeft = Math.min(Math.round(innerWidth / ZOOM - 430), Math.round(hdR[0] + hdR[2] + TNT_M + 180));
          const midTop = Math.round(hdR[1] + 70);
          pop.style.left = farLeft + 'px';
          pop.style.top = midTop + 'px';

          // Start 'hd' from a clean unwatched, unpainted state
          uvPUnwatch(T_hd);
          T_hd.cv = null; T_hd.g = null; T_hd.ver = 0; T_hd.hit = false; T_hd.want = false;
          ltGlfDirty();
          GLF.cand = null;
          GLF.slowT = 0;
          dirty = true;
          return { ready: true, hdR, farLeft, midTop };
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(260)
        pg.evaluate(WAIT_FRAME)

        far_state = J(R, r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const winR = glfR(pop.getBoundingClientRect());
          const L = GLF.L.find(x => x && x.vis) || GLF.L[0];
          return {
            glfAct: GLF.act,
            hasLayer: !!L,
            winR,
            hdR: T_hd.R,
            ovlDirect: !!(T_hd.R && glfOvl(winR, T_hd.R)),
            ovlGrown: !!(T_hd.R && glfOvl(tntGrow(winR), T_hd.R)),
            watching: !!T_hd.mo,
            hasCv: !!T_hd.cv,
            ver: T_hd.ver || 0,
            inFlats: !!(L && L.flats && L.flats.has('p:hd'))
          };
        })()""")
        ok(
            far_chk['ready'] and far_state['glfAct'] and far_state['hasLayer']
            and far_state['hdR'] is not None
            and far_state['ovlDirect'] is False and far_state['ovlGrown'] is False
            and far_state['watching'] is False and far_state['hasCv'] is False
            and far_state['inFlats'] is False,
            'Far floating window (>320px from #hdrcol): GLF active, #hdrcol stays unwatched, unpainted & not in flats',
            far_state,
        )

        # Move #lufsPop.pinned into the NEAR proximity band (120px right of #hdrcol: inside TNT_M=320, NOT overlapping)
        R(r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const nearLeft = Math.round(T_hd.R[0] + T_hd.R[2] + 120);
          pop.style.left = nearLeft + 'px';
          ltGlfDirty();
          GLF.cand = null;
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(320)
        pg.evaluate(WAIT_FRAME)

        near_state = J(R, r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const winR = glfR(pop.getBoundingClientRect());
          const L = GLF.L.find(x => x && x.vis) || GLF.L[0];
          return {
            winR,
            hdR: T_hd.R,
            ovlDirect: glfOvl(winR, T_hd.R),
            ovlGrown: glfOvl(tntGrow(winR), T_hd.R),
            watching: !!T_hd.mo,
            hasCv: !!T_hd.cv,
            cvSize: T_hd.cv ? [T_hd.cv.width, T_hd.cv.height] : null,
            ver: T_hd.ver || 0,
            inFlats: !!(L && L.flats && L.flats.has('p:hd'))
          };
        })()""")
        ok(
            near_state['ovlDirect'] is False and near_state['ovlGrown'] is True
            and near_state['watching'] is True and near_state['hasCv'] is True
            and near_state['ver'] >= 1
            and near_state['inFlats'] is False,
            'Near floating window (inside 320px tntGrow band, no overlap): #hdrcol is pre-rendered & watched, not yet in L.flats',
            near_state,
        )

        # Move #lufsPop.pinned OVER #hdrcol and verify synchronous first-frame flat attachment (ZERO flicker frames)
        overlap_sync = J(R, r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const L = GLF.L.find(x => x && x.vis) || GLF.L[0];
          const beforeInFlats = !!(L && L.flats && L.flats.has('p:hd'));
          const verBefore = T_hd.ver || 0;
          pop.style.left = Math.round(T_hd.R[0] + 20) + 'px';
          ltGlfDirty();
          GLF.cand = null;
          glfTick(performance.now());
          const winR = glfR(pop.getBoundingClientRect());
          const L2 = GLF.L.find(x => x && x.vis) || GLF.L[0];
          return {
            beforeInFlats,
            ovlDirect: glfOvl(winR, T_hd.R),
            inFlatsFirstFrame: !!(L2 && L2.flats && L2.flats.has('p:hd')),
            uvpvVer: L2 && L2.uvpv ? L2.uvpv.get('p:hd') : null,
            verBefore
          };
        })()""")
        ok(
            overlap_sync['beforeInFlats'] is False
            and overlap_sync['ovlDirect'] is True
            and overlap_sync['inFlatsFirstFrame'] is True
            and overlap_sync['uvpvVer'] == overlap_sync['verBefore'],
            'Crossing onto #hdrcol attaches pre-rendered p:hd flat on the very first glfTick() frame (no missing-copy flicker)',
            overlap_sync,
        )

        # 4c. Move far away (unwatches but keeps T_hd.cv) -> simulate stale copy -> approach again -> repaints before overlap
        R(r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          pop.style.left = Math.min(Math.round(innerWidth / ZOOM - 430), Math.round(T_hd.R[0] + T_hd.R[2] + TNT_M + 180)) + 'px';
          ltGlfDirty();
          GLF.cand = null;
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        stale_setup = J(R, r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const unwatched = T_hd.mo === null;
          const keptCv = !!T_hd.cv;
          const verBefore = T_hd.ver || 0;
          // Clear dirty and age T.t so re-watching via uvPWatch(T) must mark dirty & trigger a fresh repaint
          T_hd.dirty = false;
          T_hd.t = performance.now() - UVP.dt - 50;
          pop.style.left = Math.round(T_hd.R[0] + T_hd.R[2] + 100) + 'px';
          ltGlfDirty();
          GLF.cand = null;
          dirty = true;
          return { unwatched, keptCv, verBefore };
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(320)
        pg.evaluate(WAIT_FRAME)

        stale_after = J(R, r"""(() => {
          const pop = document.getElementById('lufsPop');
          const T_hd = UVP.T.find(t => t.k === 'hd');
          const winR = glfR(pop.getBoundingClientRect());
          return {
            ovlDirect: glfOvl(winR, T_hd.R),
            ovlGrown: glfOvl(tntGrow(winR), T_hd.R),
            watching: !!T_hd.mo,
            verAfter: T_hd.ver || 0
          };
        })()""")
        ok(
            stale_setup['unwatched'] and stale_setup['keptCv']
            and stale_after['ovlDirect'] is False and stale_after['ovlGrown'] is True
            and stale_after['watching'] is True
            and stale_after['verAfter'] > stale_setup['verBefore'],
            'Returning near an unwatched cached copy triggers uvPWatch() dirty repaint before the window overlaps it',
            {'setup': stale_setup, 'after': stale_after},
        )
        R("lmClose(); 0")

        # =====================================================================
        # 5. 90% scale (ZOOM = 0.9) & Light theme ('chart')
        # =====================================================================
        R(r"""(() => {
          UI.scale = 90;
          applyScale();
          if (typeof lfTmPick === 'function' && typeof TM_THEMES === 'object'
              && TM_THEMES.chart && TM_THEMES.chart.sets && TM_THEMES.chart.sets.light) {
            lfTmPick('chart', 'light');
          }
          UI.gDark = 40;
          mxgDk();
          gleSet('blur', 'regular');
          gleSync();
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(200)

        scale_light = J(R, r"""(() => {
          const cv = document.getElementById('glassCv');
          const css = document.getElementById('mxgDkCss');
          return {
            zoom: ZOOM,
            isLight: document.documentElement.classList.contains('tm-light'),
            gleOn: GLE.on === true,
            tntK: TNT.k,
            expectedK: (1 - 0.2) / (1 - 0.4),
            sameG: TNT.g === GLE.g,
            cssHas600: !!(css && css.textContent.includes('brightness(0.600)')),
            flt: cv ? getComputedStyle(cv).filter : '',
            blur: gleBlur(),
            levels: GLE.g ? GLE.g.info.levels.slice() : null,
            gxFr: gxFr()
          };
        })()""")
        ok(
            abs(scale_light['zoom'] - 0.9) < 0.02
            and scale_light['isLight'] and scale_light['gleOn']
            and abs(scale_light['tntK'] - scale_light['expectedK']) < 1e-9
            and scale_light['sameG']
            and scale_light['cssHas600'] and 'brightness(0.6)' in scale_light['flt']
            and scale_light['blur'] == 'regular' and scale_light['levels'] == [4, 8]
            and scale_light['gxFr'] == 1.2,
            '90% scale + Light theme (chart) preserves half Dark tint (TNT.k=4/3, brightness 0.6) and Regular Frosting ([4,8], gxFr=1.2)',
            scale_light,
        )

        # =====================================================================
        # 6. Restore baseline state & assert zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const sv = window.__tntSave;
          if (!sv) return 0;
          if (typeof lmClose === 'function') lmClose();
          UI.gDark = sv.gDark;
          UI.trans = sv.trans;
          UI.gl = sv.gl;
          UI.scale = sv.scale;
          UI.tracksRight = sv.tracksRight;
          applyScale();
          applyLayout();
          if (sv.tmId && sv.tmMode && typeof lfTmPick === 'function') lfTmPick(sv.tmId, sv.tmMode);
          else if (sv.tmId && typeof tmApply === 'function') tmApply(sv.tmId);
          if (sv.pmOn && typeof pmSetStop === 'function') pmSetStop(sv.pmStop);
          else if (typeof pmSetOn === 'function') pmSetOn(false);
          mxgDk();
          gleApply();
          applyTrans();
          dirty = true;
          delete window.__tntSave;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(150)

        ok(len(logs) == 0, 'zero console/page errors during task TNT suite', logs[:8])
        b.close()

    print(f"\nTOTAL: {N[0] - len(FAIL)}/{N[0]} passed" + (f", FAIL: {FAIL}" if FAIL else ""))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
