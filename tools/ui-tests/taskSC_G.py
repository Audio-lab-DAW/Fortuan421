#!/usr/bin/env python3
# for: task GEM-31
# target: task SC-G (lane G, science look: W10 project list orbits, v0.478)
"""Task SC-G (lane G, science look — W10 project list orbits on the start screen):
   - Presence, defaults, CSS & initial rest state:
     * SCI_DEF.W10 === 'faint', SCI.level('W10') === 0.45 in normal dark mode.
     * scPjOn, scPjOff, wsOpen, wsClose exist; CSS rules include .ws .wsCard with
       overflow:hidden, .sciv (absolute, inset:0, pointer-events:none), and
       body.lite .sciv (display:none).
     * At rest (start screen closed): WS.on === false, scPjV === null, no #wsS .scPjCv
       in DOM.
   - Opening via the + menu (Start screen…), DOM placement, card size & live pixels:
     * Clicking #pAdd -> "Start screen…" opens #wsS and prepends a single
       <canvas class="sciv scPjCv"> as firstElementChild of #wsS .wsCard with
       SCI.view(place:'W10', move:true, k:0.45).
     * Card width & height match lane Q's WS.F (width unchanged), overflow:hidden clips
       the left side of the orbit chart, and .scPjCv matches .wsCard dimensions.
     * Live pixels on .scPjCv:
       - Orbit zone behind Recent projects list renders faint blue rings/ticks,
         cyan trail arcs, and amber dashed cross / orange body dots.
       - Thin left-edge strip (x in [0, 10]) contains blue & amber pixels, confirming
         the circle sits further left and is cut off by the card's left edge.
       - Banner area above the clip rect (y < top) has 0 pixels; right column past the
         cross has 0 pixels.
     * Foreground text & controls (#wsList rows, #wsQ search box, .wsTile buttons) sit
       above .scPjCv and receive hit-testing (pointer-events:none on canvas).
     * Double wsOpen({}) and double scPjOn() are idempotent (single canvas & view).
   - Exact SCI.D.orbits geometry & per-project tempo-to-rate contract (spy):
     * cx = w * 0.15 (cx - R < 0, clipped at left edge), cy = top + H * 0.5 with
       top = WS.F.B + 6 and H = h - top, R = min(H * 0.62, w * 0.3),
       o.rate = 1, o.ticks = true, o.cross = true.
     * Strength scaling: k = 0.45 at faint default, k = 1.0 with UI.scW = {W10:'normal'}.
     * Recent project counts & tempos (1 rev per 4 bars => bpm * 2*PI / 960 rad/s):
       - 0 recent projects -> n = 2, rates = [120, 120] BPM.
       - 1 recent project (145 BPM) -> n = 2, rates = [145, 120] BPM.
       - 3 recent projects (75, 130, 190 BPM) -> n = 3, exact per-project rates
         (faster projects turn proportionally faster).
       - 7 recent projects -> capped at n = 5 using the first 5 projects' tempos.
       - Missing/zero BPM -> safe fallback to 120 BPM (no NaN).
   - Motion modes & background freeze:
     * Ambient motion (UI.lkMotion='ambient', AT.reduce=false): SCI.running() === true,
       frames and t advance over ~450 ms, pixel hash changes as bodies move, and faster
       projects advance further in angle than slower ones.
     * Background freeze (aoLevel(2)): holds frames (scPjV.fr constant over 300 ms);
       aoFront('test') resumes Ambient motion.
     * Non-Ambient motion (UI.lkMotion='signal' and 'trans' -> body.lkstill) and
       Reduce motion (AT.reduce=true): one still picture (t === 40) with live pixels,
       SCI.running() === false, and unchanged frames/hash over 350 ms.
   - Toggles & Light performance mode:
     * UI.scOn=false clears .scPjCv to 0 pixels (k=0, SCI.running()=false); UI.scOn=true
       restores it. UI.scW={W10:'off'} clears to 0 pixels; deleting restores it.
     * Light performance mode (body.lite via pmSetStop(1)) hides active .scPjCv
       (display:none, k=0, SCI.running()=false), keeps it hidden/empty on fresh open,
       and leaving Light mode (pmSetOn(false)) restores display and live pixels.
   - Close cleanup & rapid close/reopen race guard:
     * Closing via Escape (and via backdrop .wsBk click) removes #wsS .scPjCv and stops
       scPjV after the 200 ms fade guard (scPjV === null, SCI.views() back to baseline,
       SCI.running() === false, zero frames run behind).
     * Closing and reopening within 50 ms (before the 200 ms guard fires) keeps #wsS
       open and preserves a connected, active .scPjCv.
   - 90% interface scale (ZOOM=0.9) and Light theme (tm-light):
     * Both render W10 cleanly without clipping errors or console/page errors.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskSC_G.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function scPjOn(' not in SRC or 'function scPjOff(' not in SRC:
    print('SC-G is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  if (!sessionStorage.getItem('scgi')) {
    sessionStorage.setItem('scgi', '1');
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
    pg.evaluate("()=>{for(const i of['splash','liteNote']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("if(typeof WS==='object'&&WS.on)wsClose();pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2000)
    return b, ctx, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


HELPERS_JS = r"""(() => {
  window.__scgScanRect = function(cv, x0, y0, x1, y1) {
    if (!cv || !cv.width || !cv.height) return { nonZero: 0, blue: 0, cyan: 0, amber: 0, maxA: 0 };
    const cw = cv.width, ch = cv.height;
    const scX = cv.clientWidth ? cw / cv.clientWidth : 1;
    const scY = cv.clientHeight ? ch / cv.clientHeight : 1;
    const ix0 = Math.max(0, Math.floor(x0 * scX));
    const iy0 = Math.max(0, Math.floor(y0 * scY));
    const ix1 = Math.min(cw, Math.ceil(x1 * scX));
    const iy1 = Math.min(ch, Math.ceil(y1 * scY));
    if (ix1 <= ix0 || iy1 <= iy0) return { nonZero: 0, blue: 0, cyan: 0, amber: 0, maxA: 0 };
    const d = cv.getContext('2d').getImageData(ix0, iy0, ix1 - ix0, iy1 - iy0).data;
    let nonZero = 0, blue = 0, cyan = 0, amber = 0, maxA = 0;
    for (let i = 0; i < d.length; i += 4) {
      const r = d[i], g = d[i + 1], b = d[i + 2], a = d[i + 3];
      if (a >= 6) {
        nonZero++;
        if (a > maxA) maxA = a;
        if (b > r + 40 && g > r + 40) cyan++;
        else if (b > r + 20 && b > g) blue++;
        if (r > b + 40 && g > b + 20) amber++;
      }
    }
    return { nonZero, blue, cyan, amber, maxA };
  };

  window.__scgHashCanvas = function(cv) {
    if (!cv || !cv.width || !cv.height) return null;
    const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
    let h = 2166136261 >>> 0, nz = 0;
    for (let i = 0; i < d.length; i += 4) {
      if (d[i + 3] > 0) nz++;
      h = Math.imul(h ^ d[i] ^ (d[i + 1] << 8) ^ (d[i + 2] << 16) ^ (d[i + 3] << 24), 16777619) >>> 0;
    }
    return { hash: h, nz, cw: cv.width, ch: cv.height };
  };

  window.__scgScan = function() {
    const el = document.getElementById('wsS');
    const card = el && el.querySelector('.wsCard');
    const cv = el && el.querySelector('.scPjCv');
    if (!el || !card || !cv) {
      return {
        exists: false,
        wsOn: !!WS.on,
        hasEl: !!el,
        hasCard: !!card,
        hasCv: !!cv,
        hasV: !!scPjV,
        count: el ? el.querySelectorAll('.scPjCv').length : 0,
      };
    }
    const cs = getComputedStyle(cv);
    const cardCs = getComputedStyle(card);
    const rCv = cv.getBoundingClientRect();
    const rCard = card.getBoundingClientRect();
    const w = cv.clientWidth, h = cv.clientHeight;
    const F = WS.F;
    const top = (F ? F.B : Math.round(h * 0.28)) + 6;
    const H = h - top;
    const R = Math.min(H * 0.62, w * 0.3);
    const cx = w * 0.15;
    const rightStart = Math.min(w, Math.ceil(cx + R * 1.5 + 12));
    return {
      exists: true,
      wsOn: !!WS.on,
      elHidden: !!el.hidden,
      count: el.querySelectorAll('.scPjCv').length,
      firstChild: card.firstElementChild === cv,
      sameRef: !!(scPjV && scPjV.cv === cv),
      viewOn: !!(scPjV && scPjV.on),
      viewPlace: scPjV ? scPjV.place : null,
      viewMove: scPjV ? scPjV.move : null,
      viewDrawn: scPjV ? scPjV.drawn : null,
      viewK: scPjV ? scPjV.k : null,
      viewFr: scPjV ? scPjV.fr : null,
      w, h, cw: cv.width, ch: cv.height,
      fw: F ? F.w : null, fh: F ? F.h : null, fB: F ? F.B : null,
      cardW: card.clientWidth, cardH: card.clientHeight,
      cardOverflow: cardCs.overflow,
      dw: Math.abs(rCv.width - rCard.width),
      dh: Math.abs(rCv.height - rCard.height),
      pos: cs.position, pe: cs.pointerEvents, display: cs.display,
      top, H, R, cx,
      orbitZone: window.__scgScanRect(cv, 0, top, Math.min(w, cx + R * 1.25), h),
      leftEdge: window.__scgScanRect(cv, 0, top, 10, h),
      banner: window.__scgScanRect(cv, 0, 0, w, Math.max(0, top - 4)),
      rightClear: rightStart < w ? window.__scgScanRect(cv, rightStart, top, w, h) : { nonZero: 0, blue: 0, cyan: 0, amber: 0, maxA: 0 },
      all: window.__scgScanRect(cv, 0, 0, w, h),
    };
  };

  window.__scgMockRecent = function(bpms) {
    return bpms.map((bpm, idx) => ({
      k: 'tab',
      id: 'scg_' + idx,
      name: 'Mock ' + (idx + 1),
      t: Date.now() - idx * 1000,
      S: bpm === null ? null : (bpm === 'noS' ? undefined : { bpm, tracks: [] }),
      file: '',
      cur: idx === 0 ? 1 : 0,
    }));
  };

  return 0;
})()"""


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)
        R(HELPERS_JS)

        # Save baseline UI state so we leave the app clean
        R(r"""(() => {
          window.__scgSave = {
            scOn: UI.scOn,
            scW: UI.scW ? Object.assign({}, UI.scW) : undefined,
            lkMotion: UI.lkMotion,
            scale: UI.scale,
            pm: UI.pm ? Object.assign({}, UI.pm) : undefined,
            liteMan: UI.liteMan,
            aoVisuals: UI.aoVisuals,
          };
          UI.scOn = true;
          delete UI.scW;
          UI.lkMotion = 'ambient';
          UI.aoVisuals = false;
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
                if (t.includes('.wsCard') || t.includes('.sciv')) cssRules.push(t);
              }
            } catch (e) {}
          }
          return {
            defW10: SCI_DEF.W10,
            lvW10: SCI.level('W10'),
            hasOn: typeof scPjOn === 'function',
            hasOff: typeof scPjOff === 'function',
            hasWsOpen: typeof wsOpen === 'function',
            hasWsClose: typeof wsClose === 'function',
            wsClosed: !WS.on,
            atRest: scPjV === null && !document.querySelector('#wsS .scPjCv'),
            viewsBefore: SCI.views(),
            hasCardOverflow: cssRules.some(t => t.includes('.wsCard') && t.includes('overflow') && t.includes('hidden')),
            hasScivCss: cssRules.some(t => t.includes('.sciv') && t.includes('pointer-events: none')),
            hasLiteScivCss: cssRules.some(t => t.includes('lite') && t.includes('.sciv') && t.includes('none')),
          };
        })()""")
        views_before = pres['viewsBefore']
        ok(
            pres['defW10'] == 'faint' and abs(pres['lvW10'] - 0.45) < 1e-6,
            'SCI_DEF.W10 defaults to "faint" (SCI.level("W10") === 0.45)',
            pres,
        )
        ok(
            pres['hasOn'] and pres['hasOff'] and pres['hasWsOpen'] and pres['hasWsClose']
            and pres['wsClosed'] and pres['atRest']
            and pres['hasCardOverflow'] and pres['hasScivCss'] and pres['hasLiteScivCss'],
            'SC-G functions, CSS rules (.wsCard overflow:hidden, .sciv, body.lite .sciv), and clean resting state',
            pres,
        )

        # =====================================================================
        # 2. Open via + menu -> Start screen…, DOM placement, card size & pixels
        # =====================================================================
        pg.locator('#pAdd').click()
        pg.wait_for_timeout(120)
        clicked_ws = J(R, r"""(() => {
          const items = [...document.querySelectorAll('#ctxm button, #ctxm [role="menuitem"]')];
          const it = items.find(el => (el.textContent || '').includes('Start screen'));
          if (!it) return false;
          it.click();
          return true;
        })()""")
        pg.wait_for_timeout(180)
        pg.evaluate(WAIT_FRAME)

        sc1 = J(R, "window.__scgScan()")
        ok(
            clicked_ws and sc1['exists'] and sc1['wsOn'] and (not sc1['elHidden'])
            and sc1['count'] == 1 and sc1['firstChild'] and sc1['sameRef']
            and sc1['viewOn'] and sc1['viewPlace'] == 'W10' and (sc1['viewMove'] is True)
            and sc1['viewDrawn'] and abs(sc1['viewK'] - 0.45) < 1e-6
            and sc1['cardW'] == sc1['fw'] and sc1['cardH'] == sc1['fh']
            and sc1['cardOverflow'] == 'hidden'
            and sc1['dw'] <= 2.0 and sc1['dh'] <= 2.0
            and sc1['pos'] == 'absolute' and sc1['pe'] == 'none' and sc1['display'] == 'block',
            '+ menu -> Start screen… mounts single .scPjCv as first child of .wsCard (overflow:hidden, card width unchanged, W10 moving view)',
            {k: sc1[k] for k in ('exists', 'wsOn', 'count', 'firstChild', 'sameRef', 'viewPlace', 'viewMove', 'viewK', 'cardW', 'fw', 'cardOverflow', 'dw', 'dh', 'pe')},
        )
        ok(
            sc1['orbitZone']['blue'] >= 150
            and sc1['orbitZone']['cyan'] >= 20
            and sc1['orbitZone']['amber'] >= 20
            and sc1['leftEdge']['blue'] >= 5
            and sc1['leftEdge']['nonZero'] >= 8
            and sc1['banner']['nonZero'] == 0
            and sc1['rightClear']['nonZero'] == 0,
            'W10 renders blue rings/ticks, cyan trails & amber cross behind list, clipped at left edge, zero pixels in banner or right column',
            {
                'orbit': sc1['orbitZone'],
                'leftEdge': sc1['leftEdge'],
                'banner': sc1['banner']['nonZero'],
                'rightClear': sc1['rightClear']['nonZero'],
                'cx': sc1['cx'], 'R': sc1['R'],
            },
        )

        # Hit-testing & idempotency: foreground text/list/search/tiles stay above .scPjCv; double open/scPjOn keeps 1 canvas
        hit_idem = J(R, r"""(() => {
          const list = document.getElementById('wsList');
          const row = list && list.querySelector('.wsRow');
          const target = row || list;
          const q = document.getElementById('wsQ');
          const tile = document.querySelector('#wsS .wsTile');
          function check(el) {
            if (!el) return false;
            const r = el.getBoundingClientRect();
            const hit = document.elementFromPoint(r.left + r.width / 2, r.top + r.height / 2);
            return !!hit && !hit.classList.contains('scPjCv') && (hit === el || el.contains(hit));
          }
          const prevV = scPjV;
          wsOpen({});
          scPjOn();
          return {
            listOk: check(target),
            searchOk: check(q),
            tileOk: check(tile),
            count: document.querySelectorAll('#wsS .scPjCv').length,
            sameV: scPjV === prevV,
          };
        })()""")
        ok(
            hit_idem['listOk'] and hit_idem['searchOk'] and hit_idem['tileOk']
            and hit_idem['count'] == 1 and hit_idem['sameV'],
            'Start screen list, search input, and tiles sit above .scPjCv; double wsOpen()/scPjOn() is idempotent',
            hit_idem,
        )

        # =====================================================================
        # 3. Exact SCI.D.orbits geometry & per-project tempo-to-rate contract
        # =====================================================================
        spy_res = J(R, r"""(() => {
          const origOrbits = SCI.D.orbits;
          const origRecent = WS.recent;
          const prevW = UI.scW;
          const prevMotion = UI.lkMotion;
          // Hold still during deterministic spy checks
          UI.lkMotion = 'signal';
          lkApply();

          const calls = [];
          SCI.D.orbits = function(g, cx, cy, R, t, k, o) {
            calls.push({
              cx, cy, R, t, k,
              n: o && o.n,
              rate: o && o.rate,
              rates: o && o.rates ? o.rates.slice() : null,
              ticks: !!(o && o.ticks),
              cross: !!(o && o.cross),
            });
            return origOrbits.apply(this, arguments);
          };

          function capture(bpms, scW) {
            calls.length = 0;
            WS.recent = window.__scgMockRecent(bpms);
            if (scW === undefined) delete UI.scW; else UI.scW = scW;
            // Force immediate synchronous redraw by calling paint via a fresh SCI.refresh + direct paint check
            scPjV.k = -1;
            scPjV.drawn = false;
            const cv = scPjV.cv;
            const g = cv.getContext('2d');
            scPjV.paint(g, cv.clientWidth, cv.clientHeight, 40, SCI.level('W10'), scPjV);
            return {
              w: cv.clientWidth,
              h: cv.clientHeight,
              fB: WS.F ? WS.F.B : null,
              call: calls[0] || null,
            };
          }

          const c0 = capture([], undefined);
          const c1 = capture([145], undefined);
          const c3 = capture([75, 130, 190], undefined);
          const c3Norm = capture([75, 130, 190], { W10: 'normal' });
          const c7 = capture([80, 100, 120, 140, 160, 180, 200], undefined);
          const cBad = capture([0, null, 'noS'], undefined);

          SCI.D.orbits = origOrbits;
          WS.recent = origRecent;
          if (prevW === undefined) delete UI.scW; else UI.scW = prevW;
          UI.lkMotion = prevMotion;
          lkApply();
          scPjV.redraw();
          return { c0, c1, c3, c3Norm, c7, cBad };
        })()""")
        pg.wait_for_timeout(80)
        pg.evaluate(WAIT_FRAME)

        c3 = spy_res['c3']
        call3 = c3['call'] or {}
        exp_top = c3['fB'] + 6.0
        exp_H = c3['h'] - exp_top
        exp_R = min(exp_H * 0.62, c3['w'] * 0.3)
        exp_cx = c3['w'] * 0.15
        exp_cy = exp_top + exp_H * 0.5
        exp_rates3 = [bpm * math.pi * 2.0 / 960.0 for bpm in (75, 130, 190)]

        ok(
            call3
            and abs(call3['cx'] - exp_cx) < 1e-3
            and abs(call3['cy'] - exp_cy) < 1e-3
            and abs(call3['R'] - exp_R) < 1e-3
            and (call3['cx'] - call3['R']) < 0
            and call3['rate'] == 1
            and call3['ticks'] is True and call3['cross'] is True
            and abs(call3['k'] - 0.45) < 1e-6
            and abs((spy_res['c3Norm']['call'] or {}).get('k', -1) - 1.0) < 1e-6,
            'W10 passes exact geometry (cx=w*0.15 with cx-R<0, cy=top+H*0.5, R=min(H*0.62,w*0.3), ticks, cross, k=0.45/1.0)',
            {'exp': {'cx': exp_cx, 'cy': exp_cy, 'R': exp_R}, 'got': call3, 'normK': (spy_res['c3Norm']['call'] or {}).get('k')},
        )

        def rates_close(got, bpms):
            exp = [bpm * math.pi * 2.0 / 960.0 for bpm in bpms]
            return isinstance(got, list) and len(got) == len(exp) and all(abs(a - b) < 1e-6 for a, b in zip(got, exp))

        c0_call = spy_res['c0']['call'] or {}
        c1_call = spy_res['c1']['call'] or {}
        c7_call = spy_res['c7']['call'] or {}
        cbad_call = spy_res['cBad']['call'] or {}
        ok(
            c0_call.get('n') == 2 and rates_close(c0_call.get('rates'), [120, 120])
            and c1_call.get('n') == 2 and rates_close(c1_call.get('rates'), [145, 120])
            and call3.get('n') == 3 and rates_close(call3.get('rates'), [75, 130, 190])
            and call3['rates'][2] > call3['rates'][1] > call3['rates'][0]
            and c7_call.get('n') == 5 and rates_close(c7_call.get('rates'), [80, 100, 120, 140, 160])
            and cbad_call.get('n') == 3 and rates_close(cbad_call.get('rates'), [120, 120, 120]),
            'W10 maps recent projects (min 2, max 5) to tempo rates bpm*2*PI/960 (1 rev per 4 bars) with 120 BPM fallback',
            {
                'n0': c0_call.get('n'), 'n1': c1_call.get('n'), 'n3': call3.get('n'),
                'n7': c7_call.get('n'), 'rates3': call3.get('rates'), 'bad': cbad_call.get('rates'),
            },
        )

        # =====================================================================
        # 4. Motion modes (Ambient vs Still/Signal/Reduce) & background freeze
        # =====================================================================
        R(r"""(() => {
          window.__scgRealRecent = WS.recent;
          WS.recent = window.__scgMockRecent([60, 120, 180]);
          UI.lkMotion = 'ambient';
          AT.reduce = false;
          lkApply();
          window.__scgTimes = [];
          window.__scgOrigOrb = SCI.D.orbits;
          SCI.D.orbits = function(g, cx, cy, R, t, k, o) {
            window.__scgTimes.push({ t, r0: o && o.rates ? o.rates[0] : 0, r2: o && o.rates ? o.rates[2] : 0 });
            return window.__scgOrigOrb.apply(this, arguments);
          };
          SCI.refresh();
          return 0;
        })()""")
        pg.wait_for_timeout(120)
        amb1 = J(R, "({ fr: scPjV.fr, running: SCI.running(), h: window.__scgHashCanvas(scPjV.cv) })")
        pg.wait_for_timeout(450)
        amb2 = J(R, r"""(() => {
          const out = {
            fr: scPjV.fr,
            running: SCI.running(),
            h: window.__scgHashCanvas(scPjV.cv),
            ts: window.__scgTimes.slice(),
          };
          SCI.D.orbits = window.__scgOrigOrb;
          return out;
        })()""")
        ts_list = amb2['ts']
        dt = (ts_list[-1]['t'] - ts_list[0]['t']) if len(ts_list) >= 2 else 0.0
        d_ang_slow = dt * (ts_list[-1]['r0'] if ts_list else 0.0)
        d_ang_fast = dt * (ts_list[-1]['r2'] if ts_list else 0.0)
        ok(
            amb1['running'] and amb2['running']
            and amb2['fr'] > amb1['fr'] + 2
            and amb1['h'] is not None and amb2['h'] is not None
            and amb1['h']['hash'] != amb2['h']['hash']
            and dt > 0.15 and d_ang_fast > d_ang_slow * 2.5,
            'Ambient motion animates W10 continuously (frames & pixels advance, 180 BPM body turns 3x faster than 60 BPM)',
            {'fr': [amb1['fr'], amb2['fr']], 'hashChanged': amb1['h']['hash'] != amb2['h']['hash'], 'dt': round(dt, 3), 'dAng': [round(d_ang_slow, 4), round(d_ang_fast, 4)]},
        )

        # Background freeze (aoLevel(2)) halts W10 frames; aoFront resumes them
        R("aoLevel(2); 0")
        pg.wait_for_timeout(80)
        frz1 = J(R, "({ fr: scPjV.fr, lv: AOS.lv, gate: AO.gate })")
        pg.wait_for_timeout(300)
        frz2 = J(R, "({ fr: scPjV.fr, lv: AOS.lv, gate: AO.gate })")
        R("aoFront('test'); 0")
        pg.wait_for_timeout(300)
        frz_after = J(R, "({ fr: scPjV.fr, lv: AOS.lv, running: SCI.running() })")
        ok(
            frz1['lv'] == 2 and frz1['gate'] and frz1['fr'] == frz2['fr']
            and frz_after['lv'] == 0 and frz_after['running'] and frz_after['fr'] > frz2['fr'] + 1,
            'background freeze (aoLevel(2)) stops W10 frames cleanly and aoFront() resumes Ambient motion',
            {'frz1': frz1, 'frz2': frz2, 'after': frz_after},
        )

        # Non-Ambient motion ('signal' and 'trans' -> body.lkstill) and Reduce motion (AT.reduce=true): still picture
        for label, setup_js in (
            ('Motion=signal', "UI.lkMotion = 'signal'; AT.reduce = false; lkApply(); SCI.refresh(); 0"),
            ('Motion=trans', "UI.lkMotion = 'trans'; AT.reduce = false; lkApply(); SCI.refresh(); 0"),
            ('AT.reduce=true', "UI.lkMotion = 'ambient'; AT.reduce = true; lkApply(); SCI.refresh(); 0"),
        ):
            R(setup_js)
            pg.wait_for_timeout(120)
            pg.evaluate(WAIT_FRAME)
            s1 = J(R, "({ still: SCI.still(), running: SCI.running(), fr: scPjV.fr, sfr: SCI.frames(), h: window.__scgHashCanvas(scPjV.cv), blue: window.__scgScan().orbitZone.blue })")
            pg.wait_for_timeout(320)
            s2 = J(R, "({ running: SCI.running(), fr: scPjV.fr, sfr: SCI.frames(), h: window.__scgHashCanvas(scPjV.cv) })")
            ok(
                s1['still'] and (not s1['running']) and (not s2['running'])
                and s1['blue'] >= 150
                and s1['fr'] == s2['fr'] and s1['sfr'] == s2['sfr']
                and s1['h'] == s2['h'],
                f'{label}: W10 renders one still orbit picture with zero ongoing animation frames',
                {'s1': {'still': s1['still'], 'run': s1['running'], 'fr': s1['fr'], 'blue': s1['blue']}, 's2': {'run': s2['running'], 'fr': s2['fr'], 'sameHash': s1['h'] == s2['h']}},
            )

        # Restore Ambient motion & real WS.recent
        R("WS.recent = window.__scgRealRecent; UI.lkMotion = 'ambient'; AT.reduce = false; lkApply(); SCI.refresh(); 0")
        pg.wait_for_timeout(120)

        # =====================================================================
        # 5. UI.scOn=false, UI.scW.W10='off', and Light performance mode
        # =====================================================================
        R("UI.scOn = false; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        off_sc = J(R, "({ lv: SCI.level('W10'), k: scPjV.k, running: SCI.running(), nz: window.__scgScan().all.nonZero })")
        R("UI.scOn = true; UI.scW = { W10: 'off' }; SCI.refresh(); 0")
        pg.wait_for_timeout(100)
        pg.evaluate(WAIT_FRAME)
        off_w10 = J(R, "({ lv: SCI.level('W10'), k: scPjV.k, running: SCI.running(), nz: window.__scgScan().all.nonZero })")
        R("delete UI.scW; SCI.refresh(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        back_on = J(R, "({ lv: SCI.level('W10'), k: scPjV.k, running: SCI.running(), blue: window.__scgScan().orbitZone.blue })")
        ok(
            off_sc['lv'] == 0 and off_sc['k'] == 0 and (not off_sc['running']) and off_sc['nz'] == 0
            and off_w10['lv'] == 0 and off_w10['k'] == 0 and (not off_w10['running']) and off_w10['nz'] == 0
            and abs(back_on['lv'] - 0.45) < 1e-6 and abs(back_on['k'] - 0.45) < 1e-6
            and back_on['running'] and back_on['blue'] >= 150,
            'UI.scOn=false and UI.scW.W10="off" clear .scPjCv to 0 pixels and stop timer; re-enabling restores W10',
            {'scOff': off_sc, 'w10Off': off_w10, 'on': back_on},
        )

        # Light performance mode (body.lite)
        R("pmSetStop(1); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        lite_mid = J(R, "({ display: getComputedStyle(scPjV.cv).display, lv: SCI.level('W10'), k: scPjV.k, running: SCI.running() })")
        R("wsClose(); 0")
        pg.wait_for_timeout(280)
        R("wsOpen({}); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        lite_fresh = J(R, "({ exists: !!document.querySelector('#wsS .scPjCv'), display: document.querySelector('#wsS .scPjCv') ? getComputedStyle(document.querySelector('#wsS .scPjCv')).display : null, lv: SCI.level('W10'), k: scPjV ? scPjV.k : -1, running: SCI.running(), nz: scPjV ? window.__scgHashCanvas(scPjV.cv).nz : -1 })")
        R("pmSetOn(false); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        after_lite = J(R, "({ display: getComputedStyle(scPjV.cv).display, lv: SCI.level('W10'), k: scPjV.k, running: SCI.running(), blue: window.__scgScan().orbitZone.blue })")
        ok(
            lite_mid['display'] == 'none' and lite_mid['lv'] == 0 and lite_mid['k'] == 0 and (not lite_mid['running'])
            and lite_fresh['exists'] and lite_fresh['display'] == 'none' and lite_fresh['lv'] == 0 and lite_fresh['k'] == 0 and (not lite_fresh['running']) and lite_fresh['nz'] == 0
            and after_lite['display'] == 'block' and abs(after_lite['lv'] - 0.45) < 1e-6
            and abs(after_lite['k'] - 0.45) < 1e-6 and after_lite['running'] and after_lite['blue'] >= 150,
            'Light performance mode (body.lite) hides W10 (no rings, zero timer) both mid-open and on fresh open; leaving restores it',
            {'mid': lite_mid, 'fresh': lite_fresh, 'after': after_lite},
        )

        # =====================================================================
        # 6. Close cleanup (Escape + backdrop click) & rapid close/reopen guard
        # =====================================================================
        R("WS.q.value = ''; 0")
        pg.keyboard.press('Escape')
        pg.wait_for_timeout(320)
        closed_esc = J(R, "({ wsOn: WS.on, elHidden: document.getElementById('wsS').hidden, refNull: scPjV === null, cvExists: !!document.querySelector('#wsS .scPjCv'), views: SCI.views(), running: SCI.running(), fr: SCI.frames() })")
        pg.wait_for_timeout(300)
        closed_later = J(R, "({ views: SCI.views(), running: SCI.running(), fr: SCI.frames() })")
        ok(
            (not closed_esc['wsOn']) and closed_esc['elHidden']
            and closed_esc['refNull'] and (not closed_esc['cvExists'])
            and closed_esc['views'] == views_before and (not closed_esc['running'])
            and closed_later['views'] == views_before and (not closed_later['running'])
            and closed_later['fr'] == closed_esc['fr'],
            'closing Start screen with Escape removes .scPjCv and stops scPjV after 200 ms (nothing runs behind)',
            {'closed': closed_esc, 'later': closed_later, 'viewsBefore': views_before},
        )

        # Rapid close then reopen within 50 ms (before the 200 ms scPjOff timer fires)
        R("wsOpen({}); 0")
        pg.wait_for_timeout(120)
        R("wsClose(); 0")
        pg.wait_for_timeout(50)
        R("wsOpen({}); 0")
        pg.wait_for_timeout(300)
        pg.evaluate(WAIT_FRAME)
        rapid = J(R, "window.__scgScan()")
        ok(
            rapid['exists'] and rapid['wsOn'] and (not rapid['elHidden'])
            and rapid['count'] == 1 and rapid['sameRef'] and rapid['viewOn']
            and rapid['orbitZone']['blue'] >= 150,
            'rapid close -> reopen within 50 ms does not let the delayed 200 ms scPjOff() kill the active W10 view',
            {k: rapid[k] for k in ('exists', 'wsOn', 'elHidden', 'count', 'sameRef', 'viewOn')},
        )

        # Close via clicking backdrop .wsBk
        bk_pt = J(R, r"""(() => {
          const r = document.querySelector('#wsS .wsCard').getBoundingClientRect();
          return { x: Math.max(4, Math.floor(r.left / 2)), y: Math.max(4, Math.floor(r.top / 2)) };
        })()""")
        pg.mouse.click(bk_pt['x'], bk_pt['y'])
        pg.wait_for_timeout(320)
        closed_bk = J(R, "({ wsOn: WS.on, refNull: scPjV === null, cvExists: !!document.querySelector('#wsS .scPjCv'), views: SCI.views(), running: SCI.running() })")
        ok(
            (not closed_bk['wsOn']) and closed_bk['refNull'] and (not closed_bk['cvExists'])
            and closed_bk['views'] == views_before and (not closed_bk['running']),
            'clicking backdrop (.wsBk) closes Start screen and cleans up W10 view and canvas',
            closed_bk,
        )

        # =====================================================================
        # 7. 90% interface scale (ZOOM=0.9) and Light theme (tm-light)
        # =====================================================================
        R("UI.scale = 90; applyScale(); wsOpen({}); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        sc_90 = J(R, "({ zoom: ZOOM, sc: window.__scgScan() })")
        R("wsClose(); 0")
        pg.wait_for_timeout(280)
        R("UI.scale = 100; applyScale(); 0")
        pg.wait_for_timeout(120)
        ok(
            abs(sc_90['zoom'] - 0.9) < 1e-2
            and sc_90['sc']['exists']
            and sc_90['sc']['dw'] <= 2.5 and sc_90['sc']['dh'] <= 2.5
            and sc_90['sc']['orbitZone']['blue'] >= 100
            and sc_90['sc']['orbitZone']['amber'] >= 15
            and sc_90['sc']['banner']['nonZero'] == 0,
            'at 90% interface scale (ZOOM=0.9), W10 scales with .wsCard and renders cleanly',
            {'z': sc_90['zoom'], 'dw': sc_90['sc']['dw'], 'dh': sc_90['sc']['dh'], 'orbit': sc_90['sc']['orbitZone'], 'banner': sc_90['sc']['banner']['nonZero']},
        )

        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__scgPrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); 0")
            pg.wait_for_timeout(180)
            R("wsOpen({}); 0")
            pg.wait_for_timeout(150)
            pg.evaluate(WAIT_FRAME)
            lt_tm = J(R, "({ tmLight: document.documentElement.classList.contains('tm-light'), sc: window.__scgScan() })")
            R("wsClose(); 0")
            pg.wait_for_timeout(280)
            R("if (window.__scgPrevTm && window.__scgPrevTm.id) lfTmPick(window.__scgPrevTm.id, window.__scgPrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(180)
            ok(
                lt_tm['tmLight'] and lt_tm['sc']['exists']
                and lt_tm['sc']['orbitZone']['blue'] >= 150
                and lt_tm['sc']['banner']['nonZero'] == 0,
                'Light theme (tm-light) renders W10 cleanly without errors',
                {'tmLight': lt_tm['tmLight'], 'orbit': lt_tm['sc']['orbitZone']},
            )

        # =====================================================================
        # 8. Restore baseline state & zero console/page errors
        # =====================================================================
        R(r"""(() => {
          if (WS.on) wsClose();
          scPjOff();
          aoFront('test');
          const sv = window.__scgSave;
          if (sv) {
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
