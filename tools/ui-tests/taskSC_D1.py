#!/usr/bin/env python3
# for: task GEM-33
# target: task SC-D1 (lane G, science look: W5 update moons & W6 export spectrogram, v0.438)
"""Task SC-D1 (lane G, science look — W5 update moons & W6 export spectrogram):
   - Presence, defaults, CSS & clean rest state:
     * SCI_DEF.W5 === 'normal', SCI_DEF.W6 === 'normal', SCI.level('W5') === 1,
       SCI.level('W6') === 1 in dark mode.
     * scMoons, scUpdOff, scUpdSync, scExpBegin, scExpFeed, SCD exist;
       SCE_NC === 240, SCE_NB === 48, SCE_N === 1024, SCE_HW.length === 1024.
     * CSS rules exist for #scUpdC (72x46, pointer-events:none), body.lite #scUpdC
       (display:none), #scExC (absolute inset:0, pointer-events:none), and
       body.lite #scExC (display:none).
     * At rest: SCD.u === null, SCD.e === null, no #scUpdC or #scExC in DOM.
   - W5 exact scMoons(g, w, h, t, k) geometry & 4:2:1 resonance math (spy):
     * 3 orbit circles centred at (w/2, h/2 - 3) with R=[9, 15, 21] in LB (0.34*k).
     * Central amber dot (r=2.6, AM 0.95*k) and 3 moons with angular velocities
       W=[4, 2, 1] (exact 4:2:1 ratio over dt=1s), radii [1.8, 1.8, 2.2], colours
       [OR, CY, OR].
     * '4:2:1' centred mono label at (w/2, h-4) at Normal (k=1), omitted at Faint (k=0.45).
   - W5 Updates window lifecycle, motion states & live pixels:
     * updOpen() (with offline stubbed updLook/updNotes) mounts single #scUpdC
       (aria-hidden="true", 72x46, pointer-events:none) inside .updh right before
       .updx (which stays hit-testable), creates moving SCI.view (place:'W5',
       move:true, k:1), renders blue/cyan/amber pixels, and animates while checking.
     * Resolving check (UPD.busy='') switches SCD.u.move=false, stops SCI.running(),
       and holds frames and pixel hash constant with a still picture visible.
     * UPD.busy='down' and UPD.busy='apply' resume motion; clearing UPD.busy=''
       stops motion again.
     * Non-Ambient motion ('signal', 'trans') & AT.reduce=true render a still moon
       picture with zero ongoing frames; aoLevel(2) freezes frames and aoFront resumes.
     * UI.scOn=false and UI.scW={W5:'off'} clear #scUpdC and stop timer; updPaint()
       with UI.scOn=false removes #scUpdC and stops SCD.u; re-enabling restores W5.
     * Light performance mode (body.lite via pmSetStop(1)) hides #scUpdC (display:none,
       SCI.level('W5')=0, SCI.running()=false); pmSetOn(false) restores live moons.
     * updClose() removes #updDlg, stops SCD.u, and restores SCI.views() to baseline.
   - W6 Export spectrogram: guards, out-of-order fixed columns, amber front, labels & zero timer:
     * Hidden #exWave skips creation (SCD.e === null).
     * Feeding out-of-order chunks (n=4: k=2 @ 4 kHz peak 0.50 -> k=0 @ 440 Hz peak 0.25
       -> k=1 -> k=3) mounts single #scExC (aria-hidden="true", move:false, place:'W6'),
       writes columns at fixed positions in E.S.c ([120..180) then [0..60)) with higher
       vertical frequency centroid for 4 kHz than 440 Hz, advances contiguous front E.fr
       (0 -> 0.25 -> 0.75 -> 1.0), tracks running max peak E.pk (~0.50), and runs ZERO
       per-frame timer (SCI.running()===false, E.v.fr constant while idle).
     * Paint spy checks drawImage box (0, 5, w, h-24), amber front line at
       Math.round(E.fr*w)+0.5 ONLY when 0 < E.fr < 1, Hz labels ('100', '1K', '10K'),
       '×<speed> REALTIME' (only when el > 0.3), 'PEAK -6.0 DB' at Normal (k=1), and
       all labels omitted at Faint (k=0.45).
     * Live #scExC shows coloured spectrogram pixels and keeps bottom strip clear for
       #exWt/#exWp.
     * UI.scOn=false, UI.scW={W6:'off'}, and Light mode (body.lite) hide/clear W6 and
       prevent new export tokens from creating SCD.e; leaving restores W6.
   - W6 end-to-end renderMixChunked integration & bit-identical audio guarantee:
     * Real renderMixChunked (n=2 chunks on a temporary stereo sine track) triggers
       scExpFeed, populates SCD.e (n=2, done=2, fr=1, pk~0.5) and live #scExC pixels,
       leaves SCI.running()===false, and returns bit-identical audio samples with
       UI.scOn=true vs UI.scOn=false (max sample delta === 0).
   - 90% interface scale (ZOOM=0.9) and Light theme (tm-light) render W5 & W6 cleanly.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskSC_D1.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function scMoons(' not in SRC or 'function scExpFeed(' not in SRC or 'function scUpdSync(' not in SRC:
    print('SC-D1 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  if (!sessionStorage.getItem('scd1i')) {
    sessionStorage.setItem('scd1i', '1');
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
  window.__scd1SpyCtx = function() {
    const ops = { strokes: [], fills: [], texts: [], images: [], lines: [] };
    let curArc = null, curPath = [];
    const ctx = {
      lineWidth: 1,
      strokeStyle: '',
      fillStyle: '',
      globalAlpha: 1,
      imageSmoothingEnabled: true,
      font: '',
      textAlign: 'left',
      textBaseline: 'alphabetic',
      letterSpacing: '0px',
      save() {},
      restore() {},
      beginPath() { curArc = null; curPath = []; },
      arc(x, y, r, sa, ea) { curArc = { x, y, r, sa, ea }; },
      rect(x, y, w, h) { curPath.push(['R', x, y, w, h]); },
      clip() {},
      moveTo(x, y) { curPath.push(['M', x, y]); },
      lineTo(x, y) { curPath.push(['L', x, y]); },
      stroke() {
        if (curArc) {
          ops.strokes.push({ kind: 'arc', style: this.strokeStyle, lw: this.lineWidth, ...curArc });
        } else {
          ops.lines.push({ style: this.strokeStyle, lw: this.lineWidth, pts: curPath.slice() });
        }
      },
      fill() {
        if (curArc) {
          ops.fills.push({ kind: 'arc', style: this.fillStyle, ...curArc });
        }
      },
      fillText(text, x, y) {
        ops.texts.push({
          text: String(text), x, y,
          align: this.textAlign,
          baseline: this.textBaseline,
          font: this.font,
          style: this.fillStyle,
        });
      },
      drawImage(img, x, y, w, h) {
        ops.images.push({
          x, y, w, h,
          alpha: this.globalAlpha,
          smooth: this.imageSmoothingEnabled,
          iw: img && img.width,
          ih: img && img.height,
        });
      },
    };
    return { ctx, ops };
  };

  window.__scd1ScanCanvas = function(cv, yFrac0, yFrac1) {
    if (!cv || !cv.width || !cv.height) {
      return { nonZero: 0, cool: 0, cyan: 0, amber: 0, bright: 0, maxA: 0 };
    }
    const cw = cv.width, ch = cv.height;
    const iy0 = Math.max(0, Math.floor((yFrac0 || 0) * ch));
    const iy1 = Math.min(ch, Math.ceil((yFrac1 == null ? 1 : yFrac1) * ch));
    if (iy1 <= iy0) return { nonZero: 0, cool: 0, cyan: 0, amber: 0, bright: 0, maxA: 0 };
    const d = cv.getContext('2d').getImageData(0, iy0, cw, iy1 - iy0).data;
    let nonZero = 0, cool = 0, cyan = 0, amber = 0, bright = 0, maxA = 0;
    for (let i = 0; i < d.length; i += 4) {
      const r = d[i], g = d[i + 1], b = d[i + 2], a = d[i + 3];
      if (a >= 6) {
        nonZero++;
        if (a > maxA) maxA = a;
        if (b > r + 20 && b > g) cool++;
        if (g > r + 60 && b > r + 60 && b - g < 70) cyan++;
        if (r > b + 40 && g > b + 20) amber++;
        if (r + g + b > 120) bright++;
      }
    }
    return { nonZero, cool, cyan, amber, bright, maxA };
  };

  window.__scd1HashCanvas = function(cv) {
    if (!cv || !cv.width || !cv.height) return null;
    const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
    let h = 2166136261 >>> 0, nz = 0;
    for (let i = 0; i < d.length; i += 4) {
      if (d[i + 3] > 0) nz++;
      h = Math.imul(h ^ d[i] ^ (d[i + 1] << 8) ^ (d[i + 2] << 16) ^ (d[i + 3] << 24), 16777619) >>> 0;
    }
    return { hash: h, nz, cw: cv.width, ch: cv.height };
  };

  window.__scd1ScanW5 = function() {
    const dlg = document.getElementById('updDlg');
    const cv = dlg && dlg.querySelector('#scUpdC');
    const closeBtn = dlg && dlg.querySelector('.updx');
    if (!dlg || !cv) {
      return {
        hasDlg: !!dlg,
        exists: false,
        count: dlg ? dlg.querySelectorAll('#scUpdC').length : 0,
        hasV: !!SCD.u,
        views: SCI.views(),
        running: SCI.running(),
      };
    }
    const cs = getComputedStyle(cv);
    const r = cv.getBoundingClientRect();
    return {
      hasDlg: true,
      exists: true,
      count: dlg.querySelectorAll('#scUpdC').length,
      ariaHidden: cv.getAttribute('aria-hidden'),
      beforeClose: !!(closeBtn && cv.nextElementSibling === closeBtn),
      sameRef: !!(SCD.u && SCD.u.cv === cv),
      viewOn: !!(SCD.u && SCD.u.on),
      viewPlace: SCD.u ? SCD.u.place : null,
      viewMove: SCD.u ? SCD.u.move : null,
      viewK: SCD.u ? SCD.u.k : null,
      viewFr: SCD.u ? SCD.u.fr : null,
      w: cv.clientWidth, h: cv.clientHeight,
      rw: r.width, rh: r.height,
      cw: cv.width, ch: cv.height,
      display: cs.display, pe: cs.pointerEvents,
      running: SCI.running(),
      views: SCI.views(),
      px: window.__scd1ScanCanvas(cv),
    };
  };

  window.__scd1ScanSpecRange = function(c, x0, x1) {
    if (!c || !c.width || !c.height) return { active: 0, meanY: -1, maxSum: 0 };
    const ix0 = Math.max(0, x0 | 0), ix1 = Math.min(c.width, x1 | 0);
    const w = ix1 - ix0, h = c.height;
    if (w <= 0) return { active: 0, meanY: -1, maxSum: 0 };
    const d = c.getContext('2d').getImageData(ix0, 0, w, h).data;
    let active = 0, wSum = 0, ySum = 0, maxSum = 0;
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < w; x++) {
        const p = (y * w + x) * 4;
        const dr = Math.abs(d[p] - 5) + Math.abs(d[p + 1] - 7) + Math.abs(d[p + 2] - 13);
        if (dr > maxSum) maxSum = dr;
        if (dr > 60) {
          active++;
          wSum += dr;
          ySum += y * dr;
        }
      }
    }
    return { active, meanY: wSum > 0 ? ySum / wSum : -1, maxSum };
  };

  window.__scd1MakeSineBuf = function(sr, durSec, freqHz, amp) {
    const len = Math.max(2048, Math.round(sr * durSec));
    const buf = new AudioBuffer({ numberOfChannels: 2, length: len, sampleRate: sr });
    const L = buf.getChannelData(0), R = buf.getChannelData(1);
    const w = 2 * Math.PI * freqHz / sr;
    for (let i = 0; i < len; i++) {
      const v = amp * Math.sin(w * i);
      L[i] = v;
      R[i] = v;
    }
    return buf;
  };

  return 0;
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        R(HELPERS_JS)

        # Save baseline state & select an instrument track so W2 is inactive
        R(r"""(() => {
          window.__scd1Save = {
            scOn: UI.scOn,
            scW: UI.scW ? Object.assign({}, UI.scW) : undefined,
            lkMotion: UI.lkMotion,
            scale: UI.scale,
            pm: UI.pm ? Object.assign({}, UI.pm) : undefined,
            liteMan: UI.liteMan,
            aoVisuals: UI.aoVisuals,
            scOrb: UI.scOrb,
            updLook: updLook,
            updNotes: updNotes,
          };
          UI.scOn = true;
          delete UI.scW;
          UI.lkMotion = 'ambient';
          UI.aoVisuals = false;
          if (UI.scOrb && typeof scOrbSet === 'function') scOrbSet(false);
          AT.reduce = false;
          lkApply();
          const inst = S.tracks.find(t => t.kind === 'inst' && t.inst);
          if (inst) { selT = inst.id; renderFx(); }
          return 0;
        })()""")
        pg.wait_for_timeout(150)

        # =====================================================================
        # 1. Presence, defaults, CSS & clean rest state
        # =====================================================================
        pres = J(R, r"""(() => {
          const cssRules = [];
          for (const ss of document.styleSheets) {
            try {
              for (const r of ss.cssRules) {
                const t = r.cssText || '';
                if (t.includes('scUpdC') || t.includes('scExC')) cssRules.push(t);
              }
            } catch (e) {}
          }
          return {
            defW5: SCI_DEF.W5,
            defW6: SCI_DEF.W6,
            lvW5: SCI.level('W5'),
            lvW6: SCI.level('W6'),
            hasMoons: typeof scMoons === 'function',
            hasUpdOff: typeof scUpdOff === 'function',
            hasUpdSync: typeof scUpdSync === 'function',
            hasExpBegin: typeof scExpBegin === 'function',
            hasExpFeed: typeof scExpFeed === 'function',
            hasSCD: typeof SCD === 'object' && SCD !== null,
            sceNc: SCE_NC,
            sceNb: SCE_NB,
            sceN: SCE_N,
            sceHwLen: SCE_HW && SCE_HW.length,
            atRest: SCD.u === null && SCD.e === null && !document.getElementById('scUpdC') && !document.getElementById('scExC'),
            viewsBefore: SCI.views(),
            runningBefore: SCI.running(),
            hasUpdCss: cssRules.some(s => s.includes('#scUpdC') && s.includes('72px') && s.includes('46px') && s.includes('pointer-events: none')),
            hasUpdLiteCss: cssRules.some(s => s.includes('lite') && s.includes('#scUpdC') && s.includes('none')),
            hasExCss: cssRules.some(s => s.includes('#scExC') && s.includes('absolute') && s.includes('pointer-events: none')),
            hasExLiteCss: cssRules.some(s => s.includes('lite') && s.includes('#scExC') && s.includes('none')),
          };
        })()""")
        views_before = pres['viewsBefore']
        ok(
            pres['defW5'] == 'normal' and pres['defW6'] == 'normal'
            and abs(pres['lvW5'] - 1.0) < 1e-6 and abs(pres['lvW6'] - 1.0) < 1e-6
            and pres['sceNc'] == 240 and pres['sceNb'] == 48 and pres['sceN'] == 1024 and pres['sceHwLen'] == 1024,
            'SCI_DEF.W5 and SCI_DEF.W6 default to "normal" (SCI.level === 1) with SCE constants (240x48, N=1024)',
            pres,
        )
        ok(
            pres['hasMoons'] and pres['hasUpdOff'] and pres['hasUpdSync']
            and pres['hasExpBegin'] and pres['hasExpFeed'] and pres['hasSCD']
            and pres['atRest'] and (not pres['runningBefore'])
            and pres['hasUpdCss'] and pres['hasUpdLiteCss'] and pres['hasExCss'] and pres['hasExLiteCss'],
            'SC-D1 functions, CSS rules (#scUpdC, #scExC, body.lite), and clean rest state',
            pres,
        )

        # =====================================================================
        # 2. W5 exact scMoons(g, w, h, t, k) geometry & 4:2:1 resonance math
        # =====================================================================
        moons_spy = J(R, r"""(() => {
          const s0 = window.__scd1SpyCtx();
          scMoons(s0.ctx, 72, 46, 0, 1);
          const s1 = window.__scd1SpyCtx();
          scMoons(s1.ctx, 72, 46, 1, 1);
          const sf = window.__scd1SpyCtx();
          scMoons(sf.ctx, 72, 46, 0, 0.45);
          return { t0: s0.ops, t1: s1.ops, faint: sf.ops };
        })()""")

        st0 = moons_spy['t0']['strokes']
        fl0 = moons_spy['t0']['fills']
        fl1 = moons_spy['t1']['fills']
        tx0 = moons_spy['t0']['texts']
        stf = moons_spy['faint']['strokes']
        txf = moons_spy['faint']['texts']

        # Check angular steps between t=0 and t=1: b = 2*pi/8 = pi/4; W = [4, 2, 1] -> dAngle = [pi, pi/2, pi/4]
        def moon_ang(dot):
            return math.atan2(dot['y'] - 20.0, dot['x'] - 36.0)

        def ang_diff(a0, a1):
            return (a1 - a0) % (2 * math.pi)

        da = [ang_diff(moon_ang(fl0[i + 1]), moon_ang(fl1[i + 1])) for i in range(3)] if len(fl0) == 4 and len(fl1) == 4 else []
        ok(
            len(st0) == 3
            and [s['r'] for s in st0] == [9, 15, 21]
            and all(abs(s['x'] - 36) < 1e-6 and abs(s['y'] - 20) < 1e-6 and s['style'] == 'rgba(110,160,255,0.340)' for s in st0)
            and len(fl0) == 4
            and abs(fl0[0]['x'] - 36) < 1e-6 and abs(fl0[0]['y'] - 20) < 1e-6
            and abs(fl0[0]['r'] - 2.6) < 1e-6 and fl0[0]['style'] == 'rgba(255,182,39,0.950)'
            and [fl0[1]['r'], fl0[2]['r'], fl0[3]['r']] == [1.8, 1.8, 2.2]
            and [fl0[1]['style'], fl0[2]['style'], fl0[3]['style']] == ['rgba(255,196,60,0.950)', 'rgba(76,201,240,0.950)', 'rgba(255,196,60,0.950)']
            and len(da) == 3
            and abs(da[0] - math.pi) < 1e-4
            and abs(da[1] - math.pi / 2.0) < 1e-4
            and abs(da[2] - math.pi / 4.0) < 1e-4
            and len(tx0) == 1 and tx0[0]['text'] == '4:2:1' and abs(tx0[0]['x'] - 36) < 1e-6 and abs(tx0[0]['y'] - 42) < 1e-6 and tx0[0]['align'] == 'center'
            and len(stf) == 3 and stf[0]['style'] == 'rgba(110,160,255,0.153)'
            and len(txf) == 0,
            'W5 scMoons draws 3 orbits R=[9,15,21], amber core, 4:2:1 resonance moons (OR/CY/OR), and 4:2:1 label at Normal only',
            {'da': [round(x, 4) for x in da], 'tx0': tx0, 'txf': txf, 'faintStroke': stf[0]['style'] if stf else None},
        )

        # =====================================================================
        # 3. W5 Updates window lifecycle, motion states & live pixels
        # =====================================================================
        R(r"""(() => {
          window.__scd1ResolveLook = null;
          updLook = () => new Promise(res => { window.__scd1ResolveLook = res; });
          updNotes = async () => [];
          updOpen();
          return 0;
        })()""")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)

        w5_open = J(R, r"""(() => {
          const s = window.__scd1ScanW5();
          const btn = document.querySelector('#updDlg .updx');
          let closeHit = false;
          if (btn) {
            const r = btn.getBoundingClientRect();
            const hit = document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2);
            closeHit = !!hit && hit.id !== 'scUpdC' && (hit === btn || btn.contains(hit));
          }
          return { ...s, busy: UPD.busy, closeHit };
        })()""")
        ok(
            w5_open['hasDlg'] and w5_open['exists'] and w5_open['count'] == 1
            and w5_open['ariaHidden'] == 'true' and w5_open['beforeClose']
            and w5_open['sameRef'] and w5_open['viewOn'] and w5_open['viewPlace'] == 'W5'
            and (w5_open['viewMove'] is True) and abs(w5_open['viewK'] - 1.0) < 1e-6
            and w5_open['w'] == 72 and w5_open['h'] == 46
            and w5_open['display'] == 'block' and w5_open['pe'] == 'none'
            and w5_open['busy'] == 'check' and w5_open['closeHit']
            and w5_open['px']['cool'] >= 50 and w5_open['px']['amber'] >= 15 and w5_open['px']['cyan'] >= 2,
            'updOpen() mounts #scUpdC (72x46, aria-hidden) before clickable .updx with live moving W5 resonance moons',
            {k: w5_open[k] for k in ('exists', 'ariaHidden', 'beforeClose', 'viewPlace', 'viewMove', 'viewK', 'w', 'h', 'busy', 'closeHit', 'px')},
        )

        # While checking (UPD.busy === 'check'): moons animate (frames + pixel hash change)
        m1 = J(R, "({ fr: SCD.u.fr, running: SCI.running(), h: window.__scd1HashCanvas(SCD.u.cv) })")
        pg.wait_for_timeout(450)
        m2 = J(R, "({ fr: SCD.u.fr, running: SCI.running(), h: window.__scd1HashCanvas(SCD.u.cv) })")
        ok(
            m1['running'] and m2['running']
            and m2['fr'] > m1['fr'] + 2
            and m1['h'] is not None and m2['h'] is not None
            and m1['h']['hash'] != m2['h']['hash'],
            'W5 moons animate continuously while Updates is checking (frames and pixels advance)',
            {'fr': [m1['fr'], m2['fr']], 'hashChanged': m1['h']['hash'] != m2['h']['hash']},
        )

        # Resolve updLook -> UPD.busy === '' -> moons stand still with zero ongoing frames
        R("window.__scd1ResolveLook({ shell: 'web', status: 'current', installed: VERSION, latest: VERSION, at: Date.now() }); 0")
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
        idle1 = J(R, "({ busy: UPD.busy, move: SCD.u.move, running: SCI.running(), fr: SCD.u.fr, sfr: SCI.frames(), h: window.__scd1HashCanvas(SCD.u.cv), px: window.__scd1ScanW5().px })")
        pg.wait_for_timeout(350)
        idle2 = J(R, "({ move: SCD.u.move, running: SCI.running(), fr: SCD.u.fr, sfr: SCI.frames(), h: window.__scd1HashCanvas(SCD.u.cv) })")
        ok(
            idle1['busy'] == '' and (idle1['move'] is False)
            and (not idle1['running']) and (not idle2['running'])
            and idle1['fr'] == idle2['fr'] and idle1['sfr'] == idle2['sfr']
            and idle1['h'] == idle2['h']
            and idle1['px']['cool'] >= 50 and idle1['px']['amber'] >= 15,
            'W5 stands still when check finishes (0 frames per second, still moon picture remains visible)',
            {'idle1': {'busy': idle1['busy'], 'move': idle1['move'], 'run': idle1['running'], 'fr': idle1['fr']}, 'idle2': {'run': idle2['running'], 'fr': idle2['fr'], 'sameHash': idle1['h'] == idle2['h']}},
        )

        # Downloading ('down') and restarting ('apply') both animate W5; clearing busy stops it again
        for state in ('down', 'apply'):
            R(f"UPD.busy = '{state}'; updPaint(); 0")
            pg.wait_for_timeout(120)
            b1 = J(R, "({ move: SCD.u.move, running: SCI.running(), fr: SCD.u.fr })")
            pg.wait_for_timeout(300)
            b2 = J(R, "({ running: SCI.running(), fr: SCD.u.fr })")
            ok(
                (b1['move'] is True) and b1['running'] and b2['running'] and b2['fr'] > b1['fr'] + 1,
                f'W5 animates during UPD.busy="{state}"',
                {'b1': b1, 'b2': b2},
            )

        # Keep UPD.busy='check' for motion-mode, freeze, toggle, and Light mode checks
        R("UPD.busy = 'check'; updPaint(); 0")
        pg.wait_for_timeout(100)

        # Non-Ambient motion & AT.reduce=true: still moons, zero ongoing frames
        for label, setup_js in (
            ('Motion=signal', "UI.lkMotion = 'signal'; AT.reduce = false; lkApply(); SCI.refresh(); 0"),
            ('Motion=trans', "UI.lkMotion = 'trans'; AT.reduce = false; lkApply(); SCI.refresh(); 0"),
            ('AT.reduce=true', "UI.lkMotion = 'ambient'; AT.reduce = true; lkApply(); SCI.refresh(); 0"),
        ):
            R(setup_js)
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            s1 = J(R, "({ still: SCI.still(), running: SCI.running(), fr: SCD.u.fr, sfr: SCI.frames(), h: window.__scd1HashCanvas(SCD.u.cv), cool: window.__scd1ScanW5().px.cool })")
            pg.wait_for_timeout(320)
            s2 = J(R, "({ running: SCI.running(), fr: SCD.u.fr, sfr: SCI.frames(), h: window.__scd1HashCanvas(SCD.u.cv) })")
            ok(
                s1['still'] and (not s1['running']) and (not s2['running'])
                and s1['cool'] >= 50 and s1['fr'] == s2['fr'] and s1['sfr'] == s2['sfr'] and s1['h'] == s2['h'],
                f'{label}: W5 renders still moons with zero ongoing frames even while busy',
                {'s1': {'still': s1['still'], 'run': s1['running'], 'fr': s1['fr'], 'cool': s1['cool']}, 'sameHash': s1['h'] == s2['h']},
            )

        R("UI.lkMotion = 'ambient'; AT.reduce = false; lkApply(); SCI.refresh(); 0")
        pg.wait_for_timeout(120)

        # Background freeze (aoLevel(2)) pauses W5; aoFront resumes
        R("aoLevel(2); 0")
        pg.wait_for_timeout(80)
        frz1 = J(R, "({ fr: SCD.u.fr, lv: AOS.lv, gate: AO.gate })")
        pg.wait_for_timeout(300)
        frz2 = J(R, "({ fr: SCD.u.fr, lv: AOS.lv, gate: AO.gate })")
        R("aoFront('test'); 0")
        pg.wait_for_timeout(300)
        frz_after = J(R, "({ fr: SCD.u.fr, lv: AOS.lv, running: SCI.running() })")
        ok(
            frz1['lv'] == 2 and frz1['gate'] and frz1['fr'] == frz2['fr']
            and frz_after['lv'] == 0 and frz_after['running'] and frz_after['fr'] > frz2['fr'] + 1,
            'W5 pauses during background freeze (aoLevel(2)) and resumes on aoFront()',
            {'frz1': frz1, 'frz2': frz2, 'after': frz_after},
        )

        # Toggles (UI.scOn=false, UI.scW.W5='off') & Light performance mode (body.lite)
        R("UI.scOn = false; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        w5_off_ref = J(R, "({ lv: SCI.level('W5'), k: SCD.u.k, running: SCI.running(), nz: window.__scd1ScanW5().px.nonZero })")
        R("updPaint(); 0")
        pg.wait_for_timeout(80)
        w5_off_paint = J(R, "window.__scd1ScanW5()")

        R("UI.scOn = true; updPaint(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        w5_back = J(R, "window.__scd1ScanW5()")

        R("UI.scW = { W5: 'off' }; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        w5_scw_off = J(R, "({ lv: SCI.level('W5'), k: SCD.u.k, running: SCI.running(), nz: window.__scd1ScanW5().px.nonZero })")
        R("delete UI.scW; SCI.refresh(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        ok(
            w5_off_ref['lv'] == 0 and w5_off_ref['k'] == 0 and (not w5_off_ref['running']) and w5_off_ref['nz'] == 0
            and (not w5_off_paint['exists']) and (not w5_off_paint['hasV']) and (not w5_off_paint['running'])
            and w5_back['exists'] and w5_back['running'] and w5_back['px']['cool'] >= 50
            and w5_scw_off['lv'] == 0 and w5_scw_off['k'] == 0 and (not w5_scw_off['running']) and w5_scw_off['nz'] == 0,
            'UI.scOn=false clears/removes W5 & stops timer; UI.scW.W5="off" clears W5; re-enabling restores W5',
            {'offRef': w5_off_ref, 'offPaint': w5_off_paint, 'backCool': w5_back.get('px', {}).get('cool'), 'scwOff': w5_scw_off},
        )

        # Light performance mode (body.lite) hides W5 completely and stops frames
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
        w5_lite1 = J(R, "({ disp: getComputedStyle(SCD.u.cv).display, lv: SCI.level('W5'), k: SCD.u.k, running: SCI.running(), fr: SCD.u.fr })")
        pg.wait_for_timeout(280)
        w5_lite2 = J(R, "({ running: SCI.running(), fr: SCD.u.fr })")
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(200)
        pg.evaluate(WAIT_FRAME)
        w5_after_lite = J(R, "({ disp: getComputedStyle(SCD.u.cv).display, lv: SCI.level('W5'), k: SCD.u.k, running: SCI.running(), fr: SCD.u.fr, cool: window.__scd1ScanW5().px.cool })")
        ok(
            w5_lite1['disp'] == 'none' and w5_lite1['lv'] == 0 and w5_lite1['k'] == 0
            and (not w5_lite1['running']) and (not w5_lite2['running']) and w5_lite1['fr'] == w5_lite2['fr']
            and w5_after_lite['disp'] == 'block' and abs(w5_after_lite['lv'] - 1.0) < 1e-6
            and w5_after_lite['running'] and w5_after_lite['fr'] > w5_lite2['fr'] and w5_after_lite['cool'] >= 50,
            'Light performance mode (body.lite) hides #scUpdC and stops W5 frames; leaving restores live moons',
            {'lite1': w5_lite1, 'lite2': w5_lite2, 'after': w5_after_lite},
        )

        # Closing Updates window stops SCD.u cleanly and leaves zero SCI views/frames
        R("UPD.busy = ''; updClose(); 0")
        pg.wait_for_timeout(120)
        w5_closed1 = J(R, "({ hasDlg: !!document.getElementById('updDlg'), hasV: !!SCD.u, views: SCI.views(), running: SCI.running(), sfr: SCI.frames() })")
        pg.wait_for_timeout(300)
        w5_closed2 = J(R, "({ sfr: SCI.frames(), running: SCI.running() })")
        ok(
            (not w5_closed1['hasDlg']) and (not w5_closed1['hasV'])
            and w5_closed1['views'] == views_before
            and (not w5_closed1['running']) and (not w5_closed2['running'])
            and w5_closed1['sfr'] == w5_closed2['sfr'],
            'updClose() ends the W5 view cleanly with zero leftover views or frames',
            {'closed1': w5_closed1, 'closed2': w5_closed2},
        )

        # =====================================================================
        # 4. W6 Export spectrogram: guards, fixed columns, contiguous front, labels & zero timer
        # =====================================================================
        R(r"""(() => {
          openSettings('export');
          const W = document.getElementById('exWave');
          W.hidden = true;
          window.__scd1BufLo = window.__scd1MakeSineBuf(44100, 1.0, 440, 0.25);
          window.__scd1BufHi = window.__scd1MakeSineBuf(44100, 1.0, 4000, 0.50);
          scExpFeed({}, 0, 4, 4 * 44100, 44100, window.__scd1BufLo, 0, 44100, performance.now() - 1000);
          window.__scd1HiddenRes = { hasE: !!SCD.e, hasCv: !!document.getElementById('scExC') };
          W.hidden = false;
          W.scrollIntoView({ block: 'nearest' });
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        hid_w6 = J(R, "window.__scd1HiddenRes")
        ok(
            (not hid_w6['hasE']) and (not hid_w6['hasCv']),
            'W6 skips creation when #exWave is hidden',
            hid_w6,
        )

        # Out-of-order chunk feeding (n=4): k=2 first (4 kHz, peak 0.50) -> k=0 (440 Hz, peak 0.25) -> k=1 -> k=3
        R(r"""(() => {
          window.__scd1Tok = { id: 'tok1' };
          window.__scd1T0 = performance.now() - 1000;
          scExpFeed(window.__scd1Tok, 2, 4, 4 * 44100, 44100, window.__scd1BufHi, 0, 44100, window.__scd1T0);
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        w6_k2 = J(R, r"""(() => {
          const W = document.getElementById('exWave');
          const cv = W && W.querySelector('#scExC');
          const cs = cv ? getComputedStyle(cv) : null;
          const E = SCD.e;
          return {
            exists: !!cv,
            count: W ? W.querySelectorAll('#scExC').length : 0,
            ariaHidden: cv && cv.getAttribute('aria-hidden'),
            display: cs && cs.display,
            pe: cs && cs.pointerEvents,
            pos: cs && cs.position,
            w: cv && cv.clientWidth,
            h: cv && cv.clientHeight,
            place: E && E.v && E.v.place,
            move: E && E.v && E.v.move,
            k: E && E.v && E.v.k,
            fr: E && E.fr,
            pk: E && E.pk,
            done: E ? [...E.done].sort((a, b) => a - b) : [],
            running: SCI.running(),
            vfr: E && E.v && E.v.fr,
            col0: E ? window.__scd1ScanSpecRange(E.S.c, 0, 60) : null,
            col1: E ? window.__scd1ScanSpecRange(E.S.c, 60, 120) : null,
            col2: E ? window.__scd1ScanSpecRange(E.S.c, 120, 180) : null,
            col3: E ? window.__scd1ScanSpecRange(E.S.c, 180, 240) : null,
          };
        })()""")
        # Wait 350 ms to verify zero per-frame animation timer while idle
        pg.wait_for_timeout(350)
        w6_k2_idle = J(R, "({ running: SCI.running(), vfr: SCD.e.v.fr })")

        ok(
            w6_k2['exists'] and w6_k2['count'] == 1 and w6_k2['ariaHidden'] == 'true'
            and w6_k2['display'] == 'block' and w6_k2['pe'] == 'none' and w6_k2['pos'] == 'absolute'
            and w6_k2['w'] >= 200 and w6_k2['h'] >= 50
            and w6_k2['place'] == 'W6' and (w6_k2['move'] is False) and abs(w6_k2['k'] - 1.0) < 1e-6
            and w6_k2['done'] == [2] and w6_k2['fr'] == 0 and abs(w6_k2['pk'] - 0.50) < 1e-3
            and w6_k2['col0']['active'] == 0 and w6_k2['col1']['active'] == 0
            and w6_k2['col2']['active'] >= 40 and w6_k2['col3']['active'] == 0
            and (not w6_k2['running']) and (not w6_k2_idle['running']) and w6_k2['vfr'] == w6_k2_idle['vfr'],
            'W6 out-of-order chunk k=2 writes fixed cols [120..180), keeps contiguous front fr=0, and runs 0 frames per second',
            {k: w6_k2[k] for k in ('exists', 'place', 'move', 'fr', 'pk', 'done', 'col0', 'col2', 'running')},
        )

        # Feed chunk k=0 (440 Hz, peak 0.25) -> contiguous front becomes 0.25; peak stays 0.50; 440 Hz lower than 4 kHz
        R("scExpFeed(window.__scd1Tok, 0, 4, 4 * 44100, 44100, window.__scd1BufLo, 0, 44100, window.__scd1T0); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)

        w6_k0_spy = J(R, r"""(() => {
          const E = SCD.e, w = E.cv.clientWidth, h = E.cv.clientHeight;
          const col0 = window.__scd1ScanSpecRange(E.S.c, 0, 60);
          const col2 = window.__scd1ScanSpecRange(E.S.c, 120, 180);

          // Spy paint at Normal (k=1) with el > 0.3s (2 chunks done = 2s audio in 1s -> ~x2.0 REALTIME)
          E.t0 = performance.now() - 1000;
          const spNorm = window.__scd1SpyCtx();
          E.v.paint(spNorm.ctx, w, h, 40, 1, E.v);

          // Spy paint at Normal when el <= 0.3s -> REALTIME label omitted
          E.t0 = performance.now();
          const spEarly = window.__scd1SpyCtx();
          E.v.paint(spEarly.ctx, w, h, 40, 1, E.v);

          // Spy paint at Faint (k=0.45) -> all labels omitted
          E.t0 = performance.now() - 1000;
          const spFaint = window.__scd1SpyCtx();
          E.v.paint(spFaint.ctx, w, h, 40, 0.45, E.v);

          // Live canvas pixel check: spectrogram region vs bottom 18px strip reserved for #exWt/#exWp
          const topPx = window.__scd1ScanCanvas(E.cv, 5 / h, (h - 19) / h);
          const botPx = window.__scd1ScanCanvas(E.cv, (h - 17) / h, 1.0);

          return {
            w, h,
            fr: E.fr,
            pk: E.pk,
            done: [...E.done].sort((a, b) => a - b),
            col0, col2,
            norm: spNorm.ops,
            earlyTexts: spEarly.ops.texts.map(x => x.text),
            faintTexts: spFaint.ops.texts.map(x => x.text),
            faintImg: spFaint.ops.images[0] || null,
            topPx, botPx,
          };
        })()""")

        w6_w = w6_k0_spy['w']
        w6_h = w6_k0_spy['h']
        w6_H = w6_h - 24
        norm_img = w6_k0_spy['norm']['images'][0] if w6_k0_spy['norm']['images'] else {}
        norm_ln = w6_k0_spy['norm']['lines'][0] if w6_k0_spy['norm']['lines'] else {}
        norm_tx = {t['text']: t for t in w6_k0_spy['norm']['texts']}
        exp_lx = round(0.25 * w6_w) + 0.5
        exp_y_1k = 5 + w6_H * (1 - math.log(1000 / 40.0) / math.log(16000 / 40.0))
        rt_keys = [k for k in norm_tx if k.endswith(' REALTIME') and k.startswith('×')]
        pk_keys = [k for k in norm_tx if k.startswith('PEAK ') and k.endswith(' DB')]

        ok(
            w6_k0_spy['done'] == [0, 2]
            and abs(w6_k0_spy['fr'] - 0.25) < 1e-6
            and abs(w6_k0_spy['pk'] - 0.50) < 1e-3
            and w6_k0_spy['col0']['active'] >= 40
            and w6_k0_spy['col0']['meanY'] > w6_k0_spy['col2']['meanY'] + 8.0,
            'W6 chunk k=0 (440 Hz) fills cols [0..60) lower on frequency axis than 4 kHz, sets fr=0.25, keeps max pk=0.50',
            {'fr': w6_k0_spy['fr'], 'pk': round(w6_k0_spy['pk'], 4), 'y440': round(w6_k0_spy['col0']['meanY'], 2), 'y4k': round(w6_k0_spy['col2']['meanY'], 2)},
        )
        ok(
            norm_img.get('x') == 0 and norm_img.get('y') == 5 and norm_img.get('w') == w6_w and norm_img.get('h') == w6_H
            and abs(norm_img.get('alpha', 0) - 0.9) < 1e-6
            and norm_ln.get('style') == 'rgba(255,182,39,0.900)'
            and norm_ln.get('pts') == [['M', exp_lx, 5], ['L', exp_lx, 5 + w6_H]]
            and '100' in norm_tx and '1K' in norm_tx and '10K' in norm_tx
            and abs(norm_tx['1K']['y'] - exp_y_1k) < 1e-2
            and norm_tx['100']['y'] > norm_tx['1K']['y'] > norm_tx['10K']['y']
            and len(rt_keys) == 1 and norm_tx[rt_keys[0]]['align'] == 'right'
            and pk_keys == ['PEAK -6.0 DB'] and norm_tx['PEAK -6.0 DB']['align'] == 'right'
            and (not any('REALTIME' in t for t in w6_k0_spy['earlyTexts']))
            and len(w6_k0_spy['faintTexts']) == 0
            and abs((w6_k0_spy['faintImg'] or {}).get('alpha', 0) - 0.57) < 1e-6
            and w6_k0_spy['topPx']['nonZero'] >= 2000 and w6_k0_spy['topPx']['amber'] >= 15
            and w6_k0_spy['botPx']['nonZero'] == 0,
            'W6 paints spectrogram in (0,5,w,h-24), amber front at fr=0.25, 100/1K/10K + REALTIME + PEAK -6.0 DB (Normal only), bottom clear',
            {'ln': norm_ln, 'rt': rt_keys, 'pk': pk_keys, 'early': w6_k0_spy['earlyTexts'], 'faint': w6_k0_spy['faintTexts'], 'botNz': w6_k0_spy['botPx']['nonZero']},
        )

        # Feed k=1 (front jumps to 0.75) and k=3 (front reaches 1.0 -> amber front line disappears)
        w6_fin = J(R, r"""(() => {
          const E = SCD.e, w = E.cv.clientWidth, h = E.cv.clientHeight;
          scExpFeed(window.__scd1Tok, 1, 4, 4 * 44100, 44100, window.__scd1BufLo, 0, 44100, window.__scd1T0);
          const fr3 = E.fr;
          const sp3 = window.__scd1SpyCtx();
          E.v.paint(sp3.ctx, w, h, 40, 1, E.v);

          scExpFeed(window.__scd1Tok, 3, 4, 4 * 44100, 44100, window.__scd1BufHi, 0, 44100, window.__scd1T0);
          const fr4 = E.fr;
          const sp4 = window.__scd1SpyCtx();
          E.v.paint(sp4.ctx, w, h, 40, 1, E.v);

          return {
            fr3,
            ln3: sp3.ops.lines[0] || null,
            fr4,
            ln4Count: sp4.ops.lines.length,
            doneCount: E.done.size,
            running: SCI.running(),
            w,
          };
        })()""")
        exp_lx3 = round(0.75 * w6_fin['w']) + 0.5
        ok(
            abs(w6_fin['fr3'] - 0.75) < 1e-6
            and w6_fin['ln3'] is not None and w6_fin['ln3']['pts'][0][1] == exp_lx3
            and abs(w6_fin['fr4'] - 1.0) < 1e-6
            and w6_fin['ln4Count'] == 0
            and w6_fin['doneCount'] == 4
            and (not w6_fin['running']),
            'W6 contiguous front jumps 0.25 -> 0.75 when gap k=1 closes, and amber line hides at fr=1.0',
            w6_fin,
        )

        # W6 toggles (UI.scOn=false, UI.scW.W6='off') & Light performance mode (body.lite)
        R("UI.scOn = false; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        w6_off_ref = J(R, "({ lv: SCI.level('W6'), k: SCD.e.v.k, nz: window.__scd1ScanCanvas(SCD.e.cv).nonZero })")
        R("scExpFeed({ id: 'tokOff' }, 0, 1, 44100, 44100, window.__scd1BufLo, 0, 44100, performance.now() - 1000); 0")
        w6_off_new = J(R, "({ hasE: !!SCD.e })")

        R("UI.scOn = true; UI.scW = { W6: 'off' }; scExpFeed({ id: 'tokW6Off' }, 0, 1, 44100, 44100, window.__scd1BufLo, 0, 44100, performance.now() - 1000); 0")
        w6_scw_off = J(R, "({ lv: SCI.level('W6'), hasE: !!SCD.e })")

        R("delete UI.scW; scExpFeed({ id: 'tokDark' }, 0, 1, 44100, 44100, window.__scd1BufHi, 0, 44100, performance.now() - 1000); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        w6_dark_ok = J(R, "({ hasE: !!SCD.e, nz: SCD.e ? window.__scd1ScanCanvas(SCD.e.cv).nonZero : 0 })")

        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        w6_lite_mid = J(R, "({ disp: getComputedStyle(document.getElementById('scExC')).display, lv: SCI.level('W6'), k: SCD.e ? SCD.e.v.k : -1 })")
        R("scExpFeed({ id: 'tokLite' }, 0, 1, 44100, 44100, window.__scd1BufHi, 0, 44100, performance.now() - 1000); 0")
        w6_lite_new = J(R, "({ hasE: !!SCD.e })")

        R("pmSetOn(false); scExpFeed({ id: 'tokAfterLite' }, 0, 1, 44100, 44100, window.__scd1BufHi, 0, 44100, performance.now() - 1000); 0")
        pg.wait_for_timeout(140)
        pg.evaluate(WAIT_FRAME)
        w6_after_lite = J(R, "({ hasE: !!SCD.e, disp: document.getElementById('scExC') ? getComputedStyle(document.getElementById('scExC')).display : null, nz: SCD.e ? window.__scd1ScanCanvas(SCD.e.cv).nonZero : 0 })")

        ok(
            w6_off_ref['lv'] == 0 and w6_off_ref['k'] == 0 and w6_off_ref['nz'] == 0
            and (not w6_off_new['hasE'])
            and w6_scw_off['lv'] == 0 and (not w6_scw_off['hasE'])
            and w6_dark_ok['hasE'] and w6_dark_ok['nz'] >= 2000
            and w6_lite_mid['disp'] == 'none' and w6_lite_mid['lv'] == 0 and w6_lite_mid['k'] == 0
            and (not w6_lite_new['hasE'])
            and w6_after_lite['hasE'] and w6_after_lite['disp'] == 'block' and w6_after_lite['nz'] >= 2000,
            'UI.scOn=false, UI.scW.W6="off", and Light performance mode (body.lite) suppress W6; leaving restores it',
            {'offRef': w6_off_ref, 'offNew': w6_off_new, 'scwOff': w6_scw_off, 'liteMid': w6_lite_mid, 'liteNew': w6_lite_new, 'after': w6_after_lite},
        )

        # =====================================================================
        # 5. W6 end-to-end renderMixChunked integration & bit-identical audio
        # =====================================================================
        e2e = json.loads(R(r"""(async () => {
          const prevMfx = S.mfx;
          const prevMaster = S.master;
          S.mfx = [];
          S.master = 0;

          const sr = 44100;
          const dur = secSpan(0, 26) + 0.5;
          const len = Math.ceil(dur * sr);
          const ab = new AudioBuffer({ numberOfChannels: 2, length: len, sampleRate: sr });
          const cL = ab.getChannelData(0), cR = ab.getChannelData(1);
          const w1 = 2 * Math.PI * 440 / sr, w2 = 2 * Math.PI * 2000 / sr;
          for (let i = 0; i < len; i++) {
            const v = 0.28 * Math.sin(w1 * i) + 0.22 * Math.sin(w2 * i);
            cL[i] = v;
            cR[i] = v;
          }
          const bufId = 'scd1_e2e_buf';
          BUFS.set(bufId, { buf: ab });
          const trk = mkTrack('audio', null, 'SC-D1 E2E');
          trk.vol = 1;
          trk.clips.push({ id: rid(), name: 'Tone', start: 0, len: 25, off: 0, buf: bufId, gain: 0, fi: 0, fo: 0 });
          S.tracks.push(trk);

          const W = document.getElementById('exWave');
          W.hidden = false;
          exProg(0.05, 'Rendering the mix…');
          if (EXA) { EXA.stop(); EXA = null; }

          UI.scOn = true;
          delete UI.scW;
          const bufOn = await renderMixChunked(sr, 0, 25, 0, false, trk.id, null, true);
          await new Promise(res => requestAnimationFrame(() => requestAnimationFrame(res)));
          const onState = {
            hasE: !!SCD.e,
            n: SCD.e ? SCD.e.n : 0,
            done: SCD.e ? SCD.e.done.size : 0,
            fr: SCD.e ? SCD.e.fr : -1,
            pk: SCD.e ? SCD.e.pk : 0,
            running: SCI.running(),
            px: SCD.e ? window.__scd1ScanCanvas(SCD.e.cv, 5 / SCD.e.cv.clientHeight, (SCD.e.cv.clientHeight - 19) / SCD.e.cv.clientHeight) : null,
          };

          UI.scOn = false;
          const bufOff = await renderMixChunked(sr, 0, 25, 0, false, trk.id, null, true);
          const offHasE = !!SCD.e;

          const a0 = bufOn.getChannelData(0), b0 = bufOff.getChannelData(0);
          const a1 = bufOn.getChannelData(1), b1 = bufOff.getChannelData(1);
          let maxDelta = 0;
          const sameLen = a0.length === b0.length && a1.length === b1.length && a0.length > 0;
          if (sameLen) {
            for (let i = 0; i < a0.length; i++) {
              const d0 = Math.abs(a0[i] - b0[i]), d1 = Math.abs(a1[i] - b1[i]);
              if (d0 > maxDelta) maxDelta = d0;
              if (d1 > maxDelta) maxDelta = d1;
            }
          }

          // Clean up temporary track, buffer & master state
          S.tracks = S.tracks.filter(t => t.id !== trk.id);
          BUFS.delete(bufId);
          S.mfx = prevMfx;
          S.master = prevMaster;
          UI.scOn = true;
          const tp = document.getElementById('exTop');
          if (tp) tp.hidden = true;

          return JSON.stringify({ onState, offHasE, sameLen, maxDelta, samples: a0.length });
        })()"""))

        ok(
            e2e['onState']['hasE']
            and e2e['onState']['n'] == 2
            and e2e['onState']['done'] == 2
            and abs(e2e['onState']['fr'] - 1.0) < 1e-6
            and e2e['onState']['pk'] > 0.40
            and (not e2e['onState']['running'])
            and (e2e['onState']['px'] or {}).get('nonZero', 0) >= 2000
            and (not e2e['offHasE'])
            and e2e['sameLen']
            and e2e['maxDelta'] == 0,
            'real renderMixChunked (n=2) populates W6 spectrogram with 0 timer and returns bit-identical audio (maxDelta=0)',
            e2e,
        )

        # =====================================================================
        # 6. 90% interface scale (ZOOM=0.9) and Light theme (tm-light)
        # =====================================================================
        R(r"""(() => {
          UI.scOn = true; delete UI.scW;
          UI.scale = 90; applyScale();
          document.getElementById('exWave').hidden = false;
          scExpFeed({ id: 'tok90' }, 0, 1, 44100, 44100, window.__scd1BufHi, 0, 44100, performance.now() - 1000);
          updOpen();
          return 0;
        })()""")
        pg.wait_for_timeout(160)
        pg.evaluate(WAIT_FRAME)
        sc_90 = J(R, "({ zoom: ZOOM, w5: window.__scd1ScanW5(), w6nz: SCD.e ? window.__scd1ScanCanvas(SCD.e.cv).nonZero : 0 })")
        R("UPD.busy = ''; updClose(); UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(120)
        ok(
            abs(sc_90['zoom'] - 0.9) < 1e-2
            and sc_90['w5']['exists'] and sc_90['w5']['px']['cool'] >= 40
            and sc_90['w6nz'] >= 1500,
            'at 90% interface scale (ZOOM=0.9), both W5 and W6 render cleanly',
            {'z': sc_90['zoom'], 'w5Cool': sc_90['w5'].get('px', {}).get('cool'), 'w6nz': sc_90['w6nz']},
        )

        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R(r"""(() => {
              window.__scd1PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() };
              lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');
              document.getElementById('exWave').hidden = false;
              scExpFeed({ id: 'tokTmLight' }, 0, 1, 44100, 44100, window.__scd1BufHi, 0, 44100, performance.now() - 1000);
              updOpen();
              return 0;
            })()""")
            pg.wait_for_timeout(160)
            pg.evaluate(WAIT_FRAME)
            lt_tm = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), w5: window.__scd1ScanW5(), w6nz: SCD.e ? window.__scd1ScanCanvas(SCD.e.cv).nonZero : 0 })")
            R("UPD.busy = ''; updClose(); if (window.__scd1PrevTm && window.__scd1PrevTm.id) lfTmPick(window.__scd1PrevTm.id, window.__scd1PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(160)
            ok(
                lt_tm['tmLight'] and lt_tm['w5']['exists'] and lt_tm['w5']['px']['cool'] >= 40
                and lt_tm['w6nz'] >= 1500,
                'Light theme (tm-light) renders W5 and W6 cleanly without errors',
                {'tmLight': lt_tm['tmLight'], 'w5Cool': lt_tm['w5'].get('px', {}).get('cool'), 'w6nz': lt_tm['w6nz']},
            )

        # =====================================================================
        # 7. Restore baseline state & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          aoFront('test');
          pmSetOn(false);
          UPD.busy = '';
          updClose();
          if (SCD.e && SCD.e.v) SCD.e.v.stop();
          SCD.e = null;
          const oldEx = document.getElementById('scExC');
          if (oldEx) oldEx.remove();
          const W = document.getElementById('exWave');
          if (W) W.hidden = true;
          if (EXA) { EXA.stop(); EXA = null; }
          closeSet();
          const sv = window.__scd1Save;
          if (sv) {
            updLook = sv.updLook;
            updNotes = sv.updNotes;
            UI.scOn = sv.scOn;
            if (sv.scW === undefined) delete UI.scW; else UI.scW = sv.scW;
            UI.lkMotion = sv.lkMotion;
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            UI.aoVisuals = sv.aoVisuals;
            AT.reduce = false;
            applyScale();
            lkApply();
            pmApply();
            if (sv.scOrb && typeof scOrbSet === 'function') scOrbSet(true);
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
