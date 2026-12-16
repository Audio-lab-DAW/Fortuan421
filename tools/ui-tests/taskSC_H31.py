#!/usr/bin/env python3
# for: task GEM-37
# target: task SC H31 e, f and g (lane G, ten-set contrast table, outer-orbit loader mdOrb/mdOrbSet/mdOrbDraw/mdExpSet/mdJob, eight Fortuan splash drawings in Start screen drawings…, A0 and C2 placements, v0.490 & v0.495)
"""Task SC H31 e, f and g (lane G, Fortuan branding & science look):
   - H31 e (contrast table across ten colour sets):
     * Every colour set in TM_THEMES has ink, sel and accent contrast >= 3.0:1
       against its splash ground (bg) and against its icon tile (lifted to 28%
       accent/sel over bg where luminance < 0.01).
   - H31 f (the loader "the outer orbit fills"):
     * mdOrb(px, p, lab) builds a plain ring (16, 24 or 40 px, viewBox -20 -20 40 40)
       below 60 px and the mark's tilted ellipse (tilt 0.42, rotate(-18), viewBox
       -18 -9.5 36 19, aspect 36/19) from 60 px wide.
     * Known progress (p != null) sets role="progressbar", ARIA bounds, .mdp,
       counter-clockwise .o1 stroke-dasharray from the right end, and .nu dot at
       (rx*cos(a), -ry*sin(a)); unknown progress (p == null) hides .o1, sets
       role="img", and animates .nu with mdoD (2 s linear infinite) unless
       prefers-reduced-motion: reduce holds it still.
     * mdOrbSet(root, p) safely ignores missing roots, upgrades unknown -> known,
       memoizes unchanged 0.1% steps (el.__p), and clamps out-of-range inputs.
     * mdExpSet(p) uses the 64 px tilted ellipse in #exFz .fzr when UI.scSun is
       off and 16 px rings in #exTop and #exWave; mdJob/mdJobEnd manage #mdJob
       with a 24 px orbit loader.
     * mdOrbDraw(g, cx, cy, px, p, t) draws the canvas version counter-clockwise,
       caches theme tokens in MDC once per theme change (invalidated via
       TM_HOOKS.applied), and sweeps the dot with t when p == null.
     * Colours follow --tm-dis, --tm-unit and --tm-sel across Dark and Light themes.
   - H31 g (A0 & C2 placements, eight Fortuan splash drawings in Start screen):
     * All eight Fortuan drawings (fg1..fg6, fw1, fw2) appear in WS.SET, WS.BAND,
       WS.NAME, wsFn/wsPal, and Settings > General > 'Start screen drawings…'
       (#wsDraw) with checkbox and 'Only this one'.
     * Picking 'Only this one' on a Fortuan drawing makes the start screen render
       it (WS.d.prog===1, WS.d.dpr>0, WS.d.still===WS.still, non-empty canvas),
       and theme changes redraw still Fortuan drawings via TM_HOOKS.applied.
     * Splash carry-over into wsOpen({from}) keeps a Fortuan drawing when it is
       enabled in wsDrawOn() and ignores it when disabled.
     * A0 (top view + 4:2:1) appears in the start screen's empty list (#wsList
       .wsNone, 44 px, no duplicates on refill) and beside About > Sound engine's
       heading (26 px).
     * C2 (two views: from above & tilted 24.8°, turned 18°) sits at the bottom
       of About > Sound engine (320 x 132 px, honest caption) and repaints on
       theme change via TM_HOOKS.applied.
   - Clean restoration & zero console/page errors.
   python3 tools/ui-tests/taskSC_H31.py [index.html] [out dir]"""
import sys, os, json, math
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function mdOrbHead(' not in SRC or 'function scA0(' not in SRC or 'function scC2(' not in SRC:
    print('SC H31 f/g is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = r"""(() => {
  if (!sessionStorage.getItem('sch31i')) {
    sessionStorage.setItem('sch31i', '1');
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

FORTUAN_KINDS = ['fg1', 'fg2', 'fg3', 'fg4', 'fg5', 'fg6', 'fw1', 'fw2']


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


CLEANUP_EXP_JS = r"""(() => {
  if (typeof EXA !== 'undefined' && EXA) { try { EXA.stop(); } catch (e) {} EXA = null; }
  if (typeof exFzShow === 'function') exFzShow(false);
  const tp = document.getElementById('exTop');
  if (tp) { try { clearTimeout(exTop.t); } catch (e) {} tp.hidden = true; }
  const w = document.getElementById('exWave');
  if (w) w.hidden = true;
  try { ovProg('export', 'end'); } catch (e) {}
  try { localStorage.removeItem('al-exp-last'); } catch (e) {}
  return 0;
})()"""


def main():
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
        pg = ctx.new_page()
        logs = []

        def on_console(m):
            if (
                m.type == 'error'
                and 'fetching the script' not in m.text
                and 'icons.json' not in m.text
                and 'Failed to load resource' not in m.text
            ):
                logs.append('console.error: ' + m.text[:240])

        pg.on('console', on_console)
        pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:280]))
        pg.route(
            'https://app.test/**',
            alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
                   if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
        )
        pg.add_init_script(INIT)
        pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
        pg.wait_for_function("() => window.AudioLab && window.AudioLab.version", timeout=90000)
        pg.wait_for_timeout(1400)

        R = lambda code: pg.evaluate("c => window.AudioLab.run(c)", code)
        R(r"""(() => {
          if (typeof hideSplash === 'function') try { hideSplash(); } catch (_) {}
          if (typeof wsClose === 'function') try { wsClose(); } catch (_) {}
          for (const id of ['splash', 'liteNote']) {
            const el = document.getElementById(id);
            if (el) el.remove();
          }
          if (typeof pmSetOn === 'function') pmSetOn(false);
          window.__h31Save = {
            scSun: UI.scSun,
            wsDraw: Array.isArray(UI.wsDraw) ? UI.wsDraw.slice() : undefined,
            tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
            tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null,
            wsKindLS: localStorage.getItem('audiolab-ws-kind'),
            wsLastLS: localStorage.getItem('audiolab-ws-last')
          };
          localStorage.removeItem('audiolab-ws-kind');
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence & hooks (H31 f + H31 g)
        # =====================================================================
        pres = J(R, r"""({
          MD1_ORB: typeof MD1_ORB === 'object' && typeof MD1_ORB.r === 'string' && typeof MD1_ORB.e === 'string',
          mdOrbPx: typeof mdOrbPx === 'function',
          mdOrbHead: typeof mdOrbHead === 'function',
          mdOrb: typeof mdOrb === 'function',
          mdOrbSet: typeof mdOrbSet === 'function',
          MDC: typeof MDC === 'object' && MDC !== null,
          mdOrbCols: typeof mdOrbCols === 'function',
          mdOrbDraw: typeof mdOrbDraw === 'function',
          mdJob: typeof mdJob === 'function',
          mdJobEnd: typeof mdJobEnd === 'function',
          mdExpSet: typeof mdExpSet === 'function',
          MD1_HOOKS: typeof MD1_HOOKS === 'object'
            && MD1_HOOKS.orb === mdOrb
            && MD1_HOOKS.orbSet === mdOrbSet
            && MD1_HOOKS.orbDraw === mdOrbDraw
            && MD1_HOOKS.job === mdJob
            && MD1_HOOKS.jobEnd === mdJobEnd,
          SCFG: typeof SCFG === 'object' && typeof SCFG.un === 'function',
          scA0: typeof scA0 === 'function',
          scC2: typeof scC2 === 'function',
          scC2Html: typeof scC2Html === 'function',
          scFgPaint: typeof scFgPaint === 'function',
          scFgEmpty: typeof scFgEmpty === 'function',
          scFgInit: typeof scFgInit === 'function',
          splbgKinds: typeof SPLBG === 'object' && Array.isArray(SPLBG.KINDS) ? SPLBG.KINDS.slice() : null,
          splbgRetheme: typeof SPLBG === 'object' && typeof SPLBG.retheme === 'function',
          wsSetHasAll: typeof WS === 'object' && Array.isArray(WS.SET)
            && ['fg1','fg2','fg3','fg4','fg5','fg6','fw1','fw2'].every(k => WS.SET.includes(k))
        })""")
        ok(
            all(v is True for k, v in pres.items() if k != 'splbgKinds')
            and pres['splbgKinds'] == FORTUAN_KINDS,
            'all SC H31 f & g functions, hooks, SCFG theme listener and Fortuan SPLBG.KINDS exist',
            {k: v for k, v in pres.items() if v is not True},
        )

        # =====================================================================
        # 2. SC H31 e — Contrast table across all ten colour sets in TM_THEMES
        # =====================================================================
        contrast = J(R, r"""(() => {
          const hx = h => {
            h = String(h || '').replace('#', '');
            if (h.length === 3) h = h.replace(/./g, c => c + c);
            return [0, 2, 4].map(i => parseInt(h.substr(i, 2), 16));
          };
          const mix = (a, b, t) => hx(a).map((v, i) => Math.round(v * t + hx(b)[i] * (1 - t)));
          const lum = a => {
            const c = (Array.isArray(a) ? a : hx(a)).map(v => {
              v /= 255;
              return v <= 0.03928 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4);
            });
            return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
          };
          const cr = (a, b) => {
            const x = lum(a), y = lum(b);
            return (Math.max(x, y) + 0.05) / (Math.min(x, y) + 0.05);
          };
          const sat = h => {
            const c = hx(h), M = Math.max(...c), m = Math.min(...c);
            return M ? (M - m) / M : 0;
          };
          const rows = [], bad = [], lifted = [];
          for (const k in TM_THEMES) {
            for (const mode in TM_THEMES[k].sets) {
              const t = TM_THEMES[k].sets[mode].t, bg = t.bg;
              let tile = hx(bg), isLift = false;
              if (lum(bg) < 0.01) {
                const tint = sat(t.accent) > 0.25 ? t.accent : t.sel;
                tile = mix(tint, bg, 0.28);
                isLift = true;
                lifted.push(k + '/' + mode);
              }
              const r = [
                cr(t.ink, bg), cr(t.sel, bg), cr(t.accent, bg), cr(t.unit, bg),
                cr(t.ink, tile), cr(t.sel, tile), cr(t.accent, tile)
              ];
              r.forEach((v, i) => {
                if (v < 3 && i !== 3) bad.push(k + '/' + mode + ' #' + i + '=' + v.toFixed(2));
              });
              rows.push({ id: k + '/' + mode, lift: isLift, minMark: +Math.min(r[0], r[1], r[2], r[4], r[5], r[6]).toFixed(2) });
            }
          }
          return { count: rows.length, bad, lifted, minAll: Math.min(...rows.map(x => x.minMark)) };
        })()""")
        ok(
            contrast['count'] >= 10
            and not contrast['bad']
            and contrast['minAll'] >= 3.0
            and all(x in contrast['lifted'] for x in ('orbit/dark', 'space/dark', 'nucleus/dark', 'rutherford/dark', 'patent/dark')),
            'H31 e: all 10 theme colour sets achieve >= 3.0:1 mark contrast on ground and lifted dark icon tiles',
            contrast,
        )

        # =====================================================================
        # 3. SC H31 f — Pure mdOrb(px, p, lab) ring vs ellipse, geometry, ARIA
        # =====================================================================
        pure_orb = J(R, r"""(() => {
          const parseOrb = html => {
            const d = document.createElement('div');
            d.innerHTML = html;
            const svg = d.querySelector('svg.mdorb');
            if (!svg) return null;
            const g = svg.querySelector('g');
            const o0 = svg.querySelector('.o0');
            const o1 = svg.querySelector('.o1');
            const nu = svg.querySelector('.nu');
            const rawDash = (o1 && (o1.style.strokeDasharray || o1.getAttribute('style') || '')) || '';
            const dm = rawDash.match(/-?\d+(?:\.\d+)?/g);
            return {
              cls: String(svg.getAttribute('class') || ''),
              width: svg.style.width,
              viewBox: svg.getAttribute('viewBox'),
              role: svg.getAttribute('role'),
              ariaLabel: svg.getAttribute('aria-label'),
              ariaMin: svg.getAttribute('aria-valuemin'),
              ariaMax: svg.getAttribute('aria-valuemax'),
              ariaNow: svg.getAttribute('aria-valuenow'),
              title: svg.querySelector('title') ? svg.querySelector('title').textContent : null,
              gTransform: g ? g.getAttribute('transform') : null,
              o0D: o0 ? o0.getAttribute('d') : null,
              o0Len: o0 ? o0.getAttribute('pathLength') : null,
              o1D: o1 ? o1.getAttribute('d') : null,
              o1Len: o1 ? o1.getAttribute('pathLength') : null,
              dash: dm ? dm.slice(0, 2).map(Number) : [],
              cx: nu ? parseFloat(nu.getAttribute('cx')) : null,
              cy: nu ? parseFloat(nu.getAttribute('cy')) : null
            };
          };
          return {
            pxBuckets: [12, 16, 19, 20, 24, 31, 32, 40, 59].map(mdOrbPx),
            r16: parseOrb(mdOrb(16, 0.25, 'Ring 16')),
            r24: parseOrb(mdOrb(24, 0.5, 'Ring 24')),
            r40: parseOrb(mdOrb(40, 0.75, 'Ring 40')),
            r59: parseOrb(mdOrb(59, 0.1, 'Ring 59')),
            e60: parseOrb(mdOrb(60, 0.25, 'Ellipse 60')),
            e64p0: parseOrb(mdOrb(64, 0, 'Render progress')),
            e64p25: parseOrb(mdOrb(64, 0.25, 'Render progress')),
            e64p50: parseOrb(mdOrb(64, 0.5, 'Render progress')),
            e64p75: parseOrb(mdOrb(64, 0.75, 'Render progress')),
            e64p100: parseOrb(mdOrb(64, 1, 'Render progress')),
            rUnk: parseOrb(mdOrb(24, null, 'Checking')),
            eUnk: parseOrb(mdOrb(64, null, 'Preparing')),
            clampLow: parseOrb(mdOrb(24, -0.5, '')),
            clampHi: parseOrb(mdOrb(24, 1.8, 'Hi')),
            clampNaN: parseOrb(mdOrb(24, NaN, 'NaN')),
            esc: parseOrb(mdOrb(24, 0.3, 'Split <stems> & "mix"'))
          };
        })()""")

        ok(
            pure_orb['pxBuckets'] == [16, 16, 16, 24, 24, 24, 40, 40, 40]
            and 'mdo16' in pure_orb['r16']['cls'] and pure_orb['r16']['viewBox'] == '-20 -20 40 40' and pure_orb['r16']['gTransform'] is None
            and 'mdo24' in pure_orb['r24']['cls'] and 'mdo40' in pure_orb['r40']['cls'] and 'mdo40' in pure_orb['r59']['cls']
            and 'mdoE' in pure_orb['e60']['cls'] and pure_orb['e60']['width'] == '60px'
            and pure_orb['e60']['viewBox'] == '-18 -9.5 36 19' and pure_orb['e60']['gTransform'] == 'rotate(-18)'
            and 'mdoE' in pure_orb['e64p25']['cls'] and pure_orb['e64p25']['width'] == '64px'
            and pure_orb['r16']['o0D'] == pure_orb['r16']['o1D'] and 'A15,15' in pure_orb['r16']['o0D']
            and pure_orb['e60']['o0D'] == pure_orb['e60']['o1D'] and 'A16,6.72' in pure_orb['e60']['o0D'],
            'H31 f: mdOrb uses plain ring (16/24/40 px) below 60 px and tilted 0.42 ellipse (-18 deg) from 60 px',
            {'buckets': pure_orb['pxBuckets'], 'r59': pure_orb['r59']['cls'], 'e60': pure_orb['e60']['cls']},
        )

        # Verify counter-clockwise dot progression on both ring (r=15) and ellipse (rx=16, ry=6.72)
        ring_ccw = (
            abs(pure_orb['r16']['cx'] - 0.0) < 0.05 and abs(pure_orb['r16']['cy'] - (-15.0)) < 0.05  # 25% = top
            and abs(pure_orb['r24']['cx'] - (-15.0)) < 0.05 and abs(pure_orb['r24']['cy'] - 0.0) < 0.05  # 50% = left
            and abs(pure_orb['r40']['cx'] - 0.0) < 0.05 and abs(pure_orb['r40']['cy'] - 15.0) < 0.05  # 75% = bottom
        )
        ell_pts = [
            (pure_orb['e64p0'], 16.0, 0.0, 0.0, '0'),
            (pure_orb['e64p25'], 0.0, -6.72, 25.0, '25'),
            (pure_orb['e64p50'], -16.0, 0.0, 50.0, '50'),
            (pure_orb['e64p75'], 0.0, 6.72, 75.0, '75'),
            (pure_orb['e64p100'], 16.0, 0.0, 100.0, '100'),
        ]
        ell_ccw = all(
            abs(it['cx'] - ex) < 0.05 and abs(it['cy'] - ey) < 0.05
            and it['dash'][:2] == [ed, 100.0]
            and it['role'] == 'progressbar' and it['ariaMin'] == '0' and it['ariaMax'] == '100' and it['ariaNow'] == en
            for it, ex, ey, ed, en in ell_pts
        )
        ok(
            ring_ccw and ell_ccw,
            'H31 f: known progress grows counter-clockwise from right end (0->25->50->75->100%) on ring and ellipse',
            {'ring': [(pure_orb[k]['cx'], pure_orb[k]['cy']) for k in ('r16', 'r24', 'r40')],
             'ellipse': [(it['cx'], it['cy'], it['dash']) for it, *_ in ell_pts]},
        )

        ok(
            pure_orb['rUnk']['role'] == 'img' and 'mdp' not in pure_orb['rUnk']['cls']
            and pure_orb['rUnk']['ariaNow'] is None and pure_orb['rUnk']['cx'] == 0 and pure_orb['rUnk']['cy'] == 0
            and pure_orb['eUnk']['role'] == 'img' and 'mdp' not in pure_orb['eUnk']['cls']
            and 'mdoE' in pure_orb['eUnk']['cls'] and pure_orb['eUnk']['ariaNow'] is None
            and pure_orb['clampLow']['ariaNow'] == '0' and pure_orb['clampLow']['ariaLabel'] == 'Working'
            and pure_orb['clampHi']['ariaNow'] == '100' and pure_orb['clampNaN']['ariaNow'] == '0'
            and pure_orb['esc']['ariaLabel'] == 'Split stems  mix' and pure_orb['esc']['title'] == 'Split stems  mix',
            'H31 f: unknown progress uses role="img" without .mdp; mdOrb clamps progress, defaults empty label & escapes',
            {'rUnk': pure_orb['rUnk']['role'], 'eUnk': pure_orb['eUnk']['cls'], 'esc': pure_orb['esc']['ariaLabel']},
        )

        # =====================================================================
        # 4. SC H31 f — mdOrbSet(root, p): guards, upgrade, memoization, clamping
        # =====================================================================
        orb_set = J(R, r"""(() => {
          const parseDash = el => {
            const raw = (el && (el.style.strokeDasharray || el.getAttribute('style') || '')) || '';
            const m = raw.match(/-?\d+(?:\.\d+)?/g);
            return m ? m.slice(0, 2).map(Number) : [];
          };
          let safeNoop = true;
          try {
            mdOrbSet(null, 0.5);
            mdOrbSet(undefined, 0.5);
            mdOrbSet(document.createElement('div'), 0.5);
          } catch (e) { safeNoop = false; }

          const host = document.createElement('div');
          host.innerHTML = mdOrb(64, null, 'Render');
          const svg = host.querySelector('.mdorb');
          const o1 = svg.querySelector('.o1');
          const nu = svg.querySelector('.nu');

          // Upgrade unknown ellipse -> known 25%
          mdOrbSet(host, 0.25);
          const upg = {
            hasMdp: svg.classList.contains('mdp'),
            role: svg.getAttribute('role'),
            min: svg.getAttribute('aria-valuemin'),
            max: svg.getAttribute('aria-valuemax'),
            now: svg.getAttribute('aria-valuenow'),
            dash: parseDash(o1),
            cx: parseFloat(nu.getAttribute('cx')),
            cy: parseFloat(nu.getAttribute('cy'))
          };

          // Direct SVG element root + memoization on el.__p
          mdOrbSet(svg, 0.5);
          svg.setAttribute('aria-valuenow', 'sentinel');
          mdOrbSet(svg, 0.5002); // rounds to '50.0' === el.__p
          const memoSkipped = svg.getAttribute('aria-valuenow') === 'sentinel';

          // Next step + clamping
          mdOrbSet(svg, 0.75);
          const at75 = {
            now: svg.getAttribute('aria-valuenow'),
            dash: parseDash(o1),
            cx: parseFloat(nu.getAttribute('cx')),
            cy: parseFloat(nu.getAttribute('cy'))
          };
          mdOrbSet(svg, -0.3);
          const atLow = svg.getAttribute('aria-valuenow');
          mdOrbSet(svg, 1.9);
          const atHi = svg.getAttribute('aria-valuenow');
          return { safeNoop, upg, memoSkipped, at75, atLow, atHi };
        })()""")
        ok(
            orb_set['safeNoop']
            and orb_set['upg']['hasMdp'] and orb_set['upg']['role'] == 'progressbar'
            and orb_set['upg']['min'] == '0' and orb_set['upg']['max'] == '100' and orb_set['upg']['now'] == '25'
            and orb_set['upg']['dash'][:2] == [25.0, 100.0]
            and abs(orb_set['upg']['cx']) < 0.05 and abs(orb_set['upg']['cy'] - (-6.72)) < 0.05
            and orb_set['memoSkipped']
            and orb_set['at75']['now'] == '75' and orb_set['at75']['dash'][:2] == [75.0, 100.0]
            and abs(orb_set['at75']['cx']) < 0.05 and abs(orb_set['at75']['cy'] - 6.72) < 0.05
            and orb_set['atLow'] == '0' and orb_set['atHi'] == '100',
            'H31 f: mdOrbSet ignores missing roots, upgrades unknown->progressbar, memoizes 0.1% steps & clamps',
            orb_set,
        )

        # =====================================================================
        # 5. SC H31 f — Live DOM CSS motion, Reduce motion, theme tokens, mdExpSet & mdJob
        # =====================================================================
        R(r"""(() => {
          let h = document.getElementById('__h31OrbHost');
          if (h) h.remove();
          h = document.createElement('div');
          h.id = '__h31OrbHost';
          h.style.cssText = 'position:fixed;left:12px;top:12px;z-index:2147483600;display:flex;gap:12px;align-items:center;pointer-events:none';
          h.innerHTML = mdOrb(24, null, 'Unk ring') + mdOrb(64, null, 'Unk ell') + mdOrb(64, 0.35, 'Known ell');
          document.body.appendChild(h);
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        INSPECT_ORB_HOST = r"""(() => {
          const normCol = v => {
            const s = document.createElement('span');
            s.style.color = v;
            s.style.display = 'none';
            document.body.appendChild(s);
            const c = getComputedStyle(s).color;
            s.remove();
            return c;
          };
          const h = document.getElementById('__h31OrbHost');
          const svgs = [...h.querySelectorAll('svg.mdorb')];
          const read = svg => {
            const o0 = svg.querySelector('.o0'), o1 = svg.querySelector('.o1'), nu = svg.querySelector('.nu');
            const c0 = getComputedStyle(o0), c1 = getComputedStyle(o1), cn = getComputedStyle(nu);
            const r = svg.getBoundingClientRect();
            return {
              cls: String(svg.getAttribute('class') || ''),
              rect: { w: +r.width.toFixed(1), h: +r.height.toFixed(1) },
              o0Stroke: c0.stroke,
              o0Opacity: parseFloat(c0.opacity),
              o1Display: c1.display,
              o1Stroke: c1.stroke,
              nuFill: cn.fill,
              nuAnim: cn.animationName,
              nuDur: cn.animationDuration,
              nuOffsetPath: cn.offsetPath
            };
          };
          return {
            tokens: {
              dis: normCol('var(--tm-dis, #7B7D88)'),
              unit: normCol('var(--tm-unit, #ffb547)'),
              sel: normCol('var(--tm-sel, #f5c84c)')
            },
            ringUnk: read(svgs[0]),
            ellUnk: read(svgs[1]),
            ellKnown: read(svgs[2])
          };
        })()"""

        live_orb = J(R, INSPECT_ORB_HOST)
        ok(
            live_orb['ringUnk']['o1Display'] == 'none'
            and live_orb['ringUnk']['nuAnim'] == 'mdoD' and live_orb['ringUnk']['nuDur'] == '2s'
            and 'path(' in live_orb['ringUnk']['nuOffsetPath']
            and live_orb['ellUnk']['o1Display'] == 'none'
            and live_orb['ellUnk']['nuAnim'] == 'mdoD' and live_orb['ellUnk']['nuDur'] == '2s'
            and '6.72' in live_orb['ellUnk']['nuOffsetPath']
            and live_orb['ellKnown']['o1Display'] != 'none'
            and live_orb['ellKnown']['nuAnim'] == 'none'
            and abs(live_orb['ellKnown']['rect']['w'] - 64.0) < 2.0
            and abs(live_orb['ellKnown']['rect']['h'] - (64.0 * 19.0 / 36.0)) < 2.0
            and live_orb['ellKnown']['o0Stroke'] == live_orb['tokens']['dis']
            and abs(live_orb['ellKnown']['o0Opacity'] - 0.55) < 0.03
            and live_orb['ellKnown']['o1Stroke'] == live_orb['tokens']['unit']
            and live_orb['ellKnown']['nuFill'] == live_orb['tokens']['sel'],
            'H31 f: live DOM loader animates unknown dot (2 s), hides .o1, stops when known, and uses --tm-* tokens',
            live_orb,
        )

        # Reduce motion holds unknown-progress loaders still
        pg.emulate_media(reduced_motion='reduce')
        pg.evaluate(WAIT_FRAME)
        rm_orb = J(R, INSPECT_ORB_HOST)
        pg.emulate_media(reduced_motion='no-preference')
        pg.evaluate(WAIT_FRAME)
        ok(
            rm_orb['ringUnk']['nuAnim'] == 'none' and rm_orb['ellUnk']['nuAnim'] == 'none',
            'H31 f: prefers-reduced-motion: reduce holds unknown-progress orbit loaders still',
            {'ringAnim': rm_orb['ringUnk']['nuAnim'], 'ellAnim': rm_orb['ellUnk']['nuAnim']},
        )

        # Export slots (UI.scSun=false -> 64 px ellipse in #exFz .fzr, 16 px rings in #exTop & #exWave) + mdJob
        R("UI.scSun = false; exFzShow(true); exProg(0.4, 'Rendering…', '40%'); mdJob('h31_job', 'Splitting stems', null); 0")
        pg.evaluate(WAIT_FRAME)
        slots_1 = J(R, r"""(() => {
          const rd = sel => {
            const h = document.querySelector(sel);
            const o = h && h.querySelector('.mdorb');
            const r = o ? o.getBoundingClientRect() : null;
            return {
              has: !!o,
              cls: o ? String(o.getAttribute('class') || '') : '',
              val: o ? o.getAttribute('aria-valuenow') : null,
              role: o ? o.getAttribute('role') : null,
              w: r ? +r.width.toFixed(1) : 0,
              h: r ? +r.height.toFixed(1) : 0
            };
          };
          const jb = document.getElementById('mdJob');
          return {
            fz: rd('#exFz .fzr'),
            top: rd('#exTop'),
            wave: rd('#exWave'),
            jobHidden: jb ? jb.hidden : true,
            jobOrb: rd('#mdJob'),
            jobTxt: jb && jb.querySelector('span') ? jb.querySelector('span').textContent : '',
            jobPct: jb && jb.querySelector('b') ? jb.querySelector('b').textContent : ''
          };
        })()""")
        R("mdJob('h31_job', 'Splitting stems', 0.65); 0")
        pg.evaluate(WAIT_FRAME)
        slots_2 = J(R, r"""(() => {
          const jb = document.getElementById('mdJob');
          const o = jb && jb.querySelector('.mdorb');
          const res = {
            cls: o ? String(o.getAttribute('class') || '') : '',
            val: o ? o.getAttribute('aria-valuenow') : null,
            pct: jb && jb.querySelector('b') ? jb.querySelector('b').textContent : ''
          };
          mdJobEnd('h31_job');
          res.hiddenAfterEnd = jb ? jb.hidden : true;
          return res;
        })()""")
        R(CLEANUP_EXP_JS)
        pg.evaluate(WAIT_FRAME)
        ok(
            slots_1['fz']['has'] and 'mdoE' in slots_1['fz']['cls'] and slots_1['fz']['val'] == '40'
            and abs(slots_1['fz']['w'] - 64.0) < 2.0 and abs(slots_1['fz']['h'] - (64.0 * 19.0 / 36.0)) < 2.0
            and slots_1['top']['has'] and 'mdo16' in slots_1['top']['cls'] and slots_1['top']['val'] == '40'
            and slots_1['wave']['has'] and 'mdo16' in slots_1['wave']['cls'] and slots_1['wave']['val'] == '40'
            and not slots_1['jobHidden'] and 'mdo24' in slots_1['jobOrb']['cls'] and 'mdp' not in slots_1['jobOrb']['cls']
            and slots_1['jobTxt'] == 'Splitting stems' and slots_1['jobPct'] == ''
            and 'mdp' in slots_2['cls'] and slots_2['val'] == '65' and slots_2['pct'] == '65%'
            and slots_2['hiddenAfterEnd'] is True,
            'H31 f: mdExpSet renders 64 px ellipse in #exFz .fzr (UI.scSun=false) & 16 px rings in #exTop/#exWave; mdJob updates & hides',
            {'s1': slots_1, 's2': slots_2},
        )

        # =====================================================================
        # 6. SC H31 f — Canvas mdOrbDraw & theme invalidation (Dark -> Light -> Dark #2)
        # =====================================================================
        cv_orb = J(R, r"""(() => {
          const sample = (p, t) => {
            const cv = document.createElement('canvas');
            cv.width = 60; cv.height = 60;
            const g = cv.getContext('2d');
            mdOrbDraw(g, 30, 30, 40, p, t);
            const d = g.getImageData(0, 0, 60, 60).data;
            let total = 0, q1 = 0, q2 = 0, q3 = 0, q4 = 0, strong = 0;
            for (let y = 0; y < 60; y++) {
              for (let x = 0; x < 60; x++) {
                const a = d[(y * 60 + x) * 4 + 3];
                if (a > 20) total++;
                if (a > 190) {
                  strong++;
                  if (x >= 30 && y < 30) q1++;      // upper-right (0..25% CCW)
                  else if (x < 30 && y < 30) q2++;  // upper-left (25..50% CCW)
                  else if (x < 30 && y >= 30) q3++; // lower-left (50..75% CCW)
                  else q4++;                        // lower-right (75..100% CCW)
                }
              }
            }
            return { total, strong, q1, q2, q3, q4 };
          };
          const s0 = sample(0, 0);
          const s25 = sample(0.25, 0);
          const s75 = sample(0.75, 0);
          const u0 = sample(null, 0);
          const u500 = sample(null, 500); // 1/4 lap of 2000 ms -> top
          return {
            mdc: { on: MDC.on, dis: MDC.dis, unit: MDC.unit, sel: MDC.sel },
            s0, s25, s75, u0, u500
          };
        })()""")
        ok(
            cv_orb['mdc']['on'] == 1 and bool(cv_orb['mdc']['dis']) and bool(cv_orb['mdc']['unit']) and bool(cv_orb['mdc']['sel'])
            and cv_orb['s0']['total'] > 40
            and cv_orb['s25']['q1'] > cv_orb['s0']['q1'] + 15
            and cv_orb['s25']['q1'] > cv_orb['s25']['q4']
            and cv_orb['s75']['strong'] > cv_orb['s25']['strong'] + 40
            and cv_orb['s75']['q2'] > 10 and cv_orb['s75']['q3'] > 10
            and cv_orb['u500']['q1'] + cv_orb['u500']['q2'] > cv_orb['u0']['q1'] + cv_orb['u0']['q2']
            and cv_orb['u0']['strong'] > 5 and cv_orb['u500']['strong'] > 5,
            'H31 f: mdOrbDraw paints track + CCW arc + moving unknown dot and populates MDC theme cache',
            {'mdc': cv_orb['mdc'], 's0': cv_orb['s0'], 's25': cv_orb['s25'], 's75': cv_orb['s75'], 'u0': cv_orb['u0'], 'u500': cv_orb['u500']},
        )

        # Theme changes: Light theme + a second Dark theme update SVG tokens and invalidate MDC
        tm_picks = J(R, r"""(() => {
          if (typeof TM_HOOKS !== 'object' || typeof lfTmPick !== 'function') return null;
          const list = TM_HOOKS.list();
          const curId = TM_HOOKS.id();
          const light = list.find(x => x.modes.includes('light'));
          const dark2 = list.find(x => x.id !== curId && x.modes.includes('dark'));
          return { curId, light: light ? light.id : null, dark2: dark2 ? dark2.id : null };
        })()""")
        if tm_picks and tm_picks['light'] and tm_picks['dark2']:
            tm_light_clr = J(R, f"(() => {{ lfTmPick({json.dumps(tm_picks['light'])}, 'light'); return MDC.dis === ''; }})()")
            pg.evaluate(WAIT_FRAME)
            tm_light = J(R, r"""(() => {
              const cv = document.createElement('canvas'); cv.width = 40; cv.height = 40;
              mdOrbDraw(cv.getContext('2d'), 20, 20, 24, 0.5, 0);
              return { mdc: { dis: MDC.dis, unit: MDC.unit, sel: MDC.sel }, live: """ + INSPECT_ORB_HOST + r""" };
            })()""")
            tm_dark2_clr = J(R, f"(() => {{ lfTmPick({json.dumps(tm_picks['dark2'])}, 'dark'); return MDC.dis === ''; }})()")
            pg.evaluate(WAIT_FRAME)
            tm_dark2 = J(R, r"""(() => {
              const cv = document.createElement('canvas'); cv.width = 40; cv.height = 40;
              mdOrbDraw(cv.getContext('2d'), 20, 20, 24, 0.5, 0);
              return { mdc: { dis: MDC.dis, unit: MDC.unit, sel: MDC.sel }, live: """ + INSPECT_ORB_HOST + r""" };
            })()""")
            R("if (window.__h31Save && window.__h31Save.tmId) lfTmPick(window.__h31Save.tmId, window.__h31Save.tmMode || 'dark'); 0")
            pg.evaluate(WAIT_FRAME)
            ok(
                tm_light_clr is True and bool(tm_light['mdc']['dis'])
                and tm_light['live']['ellKnown']['o0Stroke'] == tm_light['live']['tokens']['dis']
                and tm_light['live']['ellKnown']['o1Stroke'] == tm_light['live']['tokens']['unit']
                and tm_light['live']['ellKnown']['nuFill'] == tm_light['live']['tokens']['sel']
                and tm_dark2_clr is True and bool(tm_dark2['mdc']['dis'])
                and tm_dark2['live']['ellKnown']['o0Stroke'] == tm_dark2['live']['tokens']['dis']
                and tm_dark2['live']['ellKnown']['o1Stroke'] == tm_dark2['live']['tokens']['unit']
                and tm_dark2['live']['ellKnown']['nuFill'] == tm_dark2['live']['tokens']['sel']
                and (tm_light['mdc']['dis'] != cv_orb['mdc']['dis'] or tm_light['mdc']['sel'] != cv_orb['mdc']['sel']),
                'H31 f: Light theme and second Dark theme update SVG loader colours and invalidate/re-read MDC cache once',
                {'lightClr': tm_light_clr, 'dark2Clr': tm_dark2_clr, 'lightMdc': tm_light['mdc'], 'dark2Mdc': tm_dark2['mdc'], 'origMdc': cv_orb['mdc']},
            )
        R("const h = document.getElementById('__h31OrbHost'); if (h) h.remove(); 0")

        # =====================================================================
        # 7. SC H31 g — Eight Fortuan splash drawings in Settings & Start screen
        # =====================================================================
        ws_meta = J(R, r"""(() => {
          const ks = ['fg1','fg2','fg3','fg4','fg5','fg6','fw1','fw2'];
          return {
            total: WS.SET.length,
            allInSet: ks.every(k => WS.SET.includes(k)),
            bandsOk: ks.every(k => Math.abs((WS.BAND[k] || 0) - 0.78) < 1e-6),
            namesOk: ks.every(k => typeof WS.NAME[k] === 'string' && WS.NAME[k].startsWith('Fortuan ')),
            fnsOk: ks.every(k => typeof wsFn(k) === 'function' && wsFn(k) === SPLBG.FN[k]),
            palsOk: ks.every(k => wsPal(k) === SPLBG.PAL[k])
          };
        })()""")
        ok(
            ws_meta['total'] >= 34 and ws_meta['allInSet'] and ws_meta['bandsOk']
            and ws_meta['namesOk'] and ws_meta['fnsOk'] and ws_meta['palsOk'],
            'H31 g: all 8 Fortuan splash drawings registered in WS.SET (34+), WS.BAND, WS.NAME, wsFn and wsPal',
            ws_meta,
        )

        # Settings > General > Start screen drawings… (#wsDraw)
        R("wsDrawSet(WS.SET); openSettings('general'); 0")
        pg.wait_for_selector('#wsDraw', state='visible', timeout=8000)
        R("document.getElementById('wsDraw').open = true; 0")
        pg.evaluate(WAIT_FRAME)
        draw_ui = J(R, r"""(() => {
          const box = document.getElementById('wsDraw');
          const ks = ['fg1','fg2','fg3','fg4','fg5','fg6','fw1','fw2'];
          const rows = ks.map(k => ({
            k,
            chk: !!box.querySelector('input[data-k="' + k + '"]'),
            only: !!box.querySelector('button[data-only="' + k + '"]')
          }));
          return {
            totalInputs: box.querySelectorAll('input[data-k]').length,
            allRowsOk: rows.every(r => r.chk && r.only),
            rows
          };
        })()""")
        ok(
            draw_ui['totalInputs'] == ws_meta['total'] and draw_ui['allRowsOk'],
            'H31 g: Settings > General > Start screen drawings… lists all 8 Fortuan drawings with checkbox & Only this one',
            {'totalInputs': draw_ui['totalInputs'], 'allRowsOk': draw_ui['allRowsOk']},
        )

        # Click 'Only this one' on fg1, close Settings, open Start screen -> renders fg1
        pg.locator('#wsDraw button[data-only="fg1"]').scroll_into_view_if_needed()
        pg.locator('#wsDraw button[data-only="fg1"]').click()
        pg.evaluate(WAIT_FRAME)
        only_fg1 = J(R, r"""(() => {
          const c = document.querySelector('#wsDraw input[data-k="fg1"]');
          const n = document.querySelector('#wsDraw .wsdrN');
          return {
            uiDraw: UI.wsDraw,
            checked: !!(c && c.checked),
            disabled: !!(c && c.disabled),
            summary: n ? n.textContent.trim() : ''
          };
        })()""")
        R("closeSet(); 0")
        pg.wait_for_function("() => document.getElementById('set').hidden", timeout=5000)

        R("wsOpen({}); 0")
        pg.wait_for_selector('#wsS:not([hidden])', state='visible', timeout=5000)
        pg.evaluate(WAIT_FRAME)
        ws_fg1 = J(R, r"""(() => {
          WS.still = true;
          wsFinal();
          const cv = WS.cv;
          const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
          let nz = 0, sum = 0;
          for (let i = 0; i < d.length; i += 16) {
            if (d[i + 3] > 8) { nz++; sum += d[i] + d[i + 1] + d[i + 2]; }
          }
          return {
            kind: WS.kind,
            dataK: WS.el ? WS.el.dataset.k : null,
            prog: WS.d.prog,
            dpr: WS.d.dpr,
            still: WS.d.still,
            ink: WS.el ? WS.el.style.getPropertyValue('--wsink').trim() : '',
            nz,
            avg: nz ? +(sum / (nz * 3)).toFixed(1) : 0
          };
        })()""")
        ok(
            only_fg1['uiDraw'] == ['fg1'] and only_fg1['checked'] and only_fg1['disabled']
            and ('1 of ' + str(ws_meta['total'])) in only_fg1['summary']
            and ws_fg1['kind'] == 'fg1' and ws_fg1['dataK'] == 'fg1'
            and ws_fg1['prog'] == 1 and ws_fg1['dpr'] > 0 and ws_fg1['still'] is True
            and ws_fg1['nz'] > 200,
            'H31 g: Only this one (fg1) locks switch and opens Start screen drawing fg1 (hairlines, prog=1, non-empty canvas)',
            {'only': only_fg1, 'ws': ws_fg1},
        )

        # Theme change while Start screen shows still fg1 redraws with new theme colours
        if tm_picks and tm_picks['light']:
            R(f"lfTmPick({json.dumps(tm_picks['light'])}, 'light'); 0")
            pg.evaluate(WAIT_FRAME)
            ws_fg1_light = J(R, r"""(() => {
              const cv = WS.cv;
              const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
              let nz = 0, sum = 0;
              for (let i = 0; i < d.length; i += 16) {
                if (d[i + 3] > 8) { nz++; sum += d[i] + d[i + 1] + d[i + 2]; }
              }
              return {
                ink: WS.el ? WS.el.style.getPropertyValue('--wsink').trim() : '',
                nz,
                avg: nz ? +(sum / (nz * 3)).toFixed(1) : 0
              };
            })()""")
            R("if (window.__h31Save && window.__h31Save.tmId) lfTmPick(window.__h31Save.tmId, window.__h31Save.tmMode || 'dark'); 0")
            pg.evaluate(WAIT_FRAME)
            ok(
                ws_fg1_light['nz'] > 200
                and ws_fg1_light['ink'] != ws_fg1['ink']
                and abs(ws_fg1_light['avg'] - ws_fg1['avg']) > 5.0,
                'H31 g: theme change redraws a still Fortuan start-screen drawing with the new theme colours',
                {'dark': {'ink': ws_fg1['ink'], 'avg': ws_fg1['avg']},
                 'light': {'ink': ws_fg1_light['ink'], 'avg': ws_fg1_light['avg']}},
            )

        # =====================================================================
        # 8. SC H31 g — A0 placement (1): Start screen empty project list
        # =====================================================================
        ws_empty = J(R, r"""(() => {
          WS.q.value = '__h31g_no_matching_project__';
          wsFill();
          // Call scFgEmpty directly and refill to verify no duplicate canvas.scA0
          scFgEmpty();
          wsFill();
          scFgEmpty();
          const none = document.querySelector('#wsList .wsNone');
          const cvs = none ? [...none.querySelectorAll('canvas.scA0')] : [];
          const cv = cvs[0] || null;
          let nz = 0;
          if (cv && cv.width && cv.height) {
            const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
            for (let i = 3; i < d.length; i += 4) if (d[i] > 10) nz++;
          }
          const res = {
            hasNone: !!none,
            count: cvs.length,
            isFirst: !!(none && cv && none.firstElementChild === cv),
            cls: cv ? cv.className : '',
            dataPx: cv ? cv.dataset.px : null,
            ariaHidden: cv ? cv.getAttribute('aria-hidden') : null,
            cssW: cv ? cv.style.width : '',
            cssH: cv ? cv.style.height : '',
            nz
          };
          WS.q.value = '';
          wsClose();
          return res;
        })()""")
        ok(
            ws_empty['hasNone'] and ws_empty['count'] == 1 and ws_empty['isFirst']
            and 'scA0e' in ws_empty['cls'] and ws_empty['dataPx'] == '44'
            and ws_empty['ariaHidden'] == 'true'
            and ws_empty['cssW'] == '44px' and ws_empty['cssH'] == str(round(44 * 1.3)) + 'px'
            and ws_empty['nz'] > 60,
            'H31 g: Start screen empty list (.wsNone) prepends one 44 px A0 canvas with painted pixels (no duplicates)',
            ws_empty,
        )

        # =====================================================================
        # 9. SC H31 g — Splash carry-over into wsOpen({from})
        # =====================================================================
        carry = J(R, r"""(() => {
          const fake = document.createElement('div');
          fake.id = 'splash';
          fake.style.cssText = 'position:fixed;left:0;top:0;width:577px;height:427px;pointer-events:none;opacity:0';
          fake.innerHTML = '<canvas style="width:577px;height:427px"></canvas>';
          document.body.appendChild(fake);
          let res;
          try {
            SPLBG.attach(fake, 'fg3');
            wsDrawSet(['fg1', 'fg3']);
            wsOpen({ from: fake });
            const whenOn = { kind: WS.kind, carried: !!(WS.spl && WS.spl.k === 'fg3') };
            wsClose();

            SPLBG.attach(fake, 'fg3');
            wsDrawSet(['fg1']);
            wsOpen({ from: fake });
            const whenOff = { kind: WS.kind, carried: !!WS.spl };
            wsClose();
            res = { whenOn, whenOff };
          } finally {
            try { SPLBG.stop(); } catch (_) {}
            fake.remove();
            wsDrawSet(WS.SET);
          }
          return res;
        })()""")
        ok(
            carry['whenOn']['carried'] is True and carry['whenOn']['kind'] == 'fg3'
            and carry['whenOff']['carried'] is False and carry['whenOff']['kind'] == 'fg1',
            'H31 g: splash Fortuan drawing carries into Start screen when enabled in wsDrawOn() and skips when disabled',
            carry,
        )

        # =====================================================================
        # 10. SC H31 g — A0 & C2 placements in About > Sound engine tab + theme repaint
        # =====================================================================
        R("UI.abaX=false;showAbout(); 0")
        pg.wait_for_selector('#ab2dTabE', state='visible', timeout=8000)
        pg.locator('#ab2dTabE').click()
        pg.wait_for_selector('#ab2eP:not([hidden])', state='visible', timeout=5000)
        pg.evaluate(WAIT_FRAME)

        INSPECT_ABOUT_E = r"""(() => {
          const P = document.getElementById('ab2eP');
          const top = P && P.querySelector('.ab2dTop');
          const a0 = top && top.querySelector('canvas.scA0');
          const h = top && top.querySelector('.ab2dH');
          const fig = P && P.querySelector('figure.scC2f');
          const c2 = fig && fig.querySelector('canvas.scC2');
          const cap = fig && fig.querySelector('figcaption');
          const stats = cv => {
            if (!cv || !cv.width || !cv.height) return { nz: 0, left: 0, right: 0, sum: 0 };
            const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
            const half = cv.width >> 1;
            let nz = 0, left = 0, right = 0, sum = 0;
            for (let y = 0; y < cv.height; y++) {
              for (let x = 0; x < cv.width; x++) {
                const i = (y * cv.width + x) * 4;
                if (d[i + 3] > 10) {
                  nz++;
                  sum += d[i] + d[i + 1] + d[i + 2];
                  if (x < half) left++; else right++;
                }
              }
            }
            return { nz, left, right, avg: nz ? +(sum / (nz * 3)).toFixed(1) : 0 };
          };
          return {
            a0Has: !!a0,
            a0BeforeH: !!(a0 && h && a0.nextElementSibling === h),
            a0Px: a0 ? a0.dataset.px : null,
            a0AriaHidden: a0 ? a0.getAttribute('aria-hidden') : null,
            a0Css: a0 ? [a0.style.width, a0.style.height] : null,
            a0Stats: stats(a0),
            c2Has: !!c2,
            c2Role: c2 ? c2.getAttribute('role') : null,
            c2AriaLabel: c2 ? c2.getAttribute('aria-label') : '',
            c2Css: c2 ? [c2.style.width, c2.style.height] : null,
            c2Stats: stats(c2),
            c2AtBottom: !!(P && fig && P.lastElementChild === fig),
            capText: cap ? cap.textContent.trim() : ''
          };
        })()"""

        about_dark = J(R, INSPECT_ABOUT_E)
        ok(
            about_dark['a0Has'] and about_dark['a0BeforeH'] and about_dark['a0Px'] == '26'
            and about_dark['a0AriaHidden'] == 'true'
            and about_dark['a0Css'] == ['26px', str(round(26 * 1.3)) + 'px']
            and about_dark['a0Stats']['nz'] > 40,
            'H31 g: About > Sound engine places painted 26 px A0 canvas right beside the heading',
            {k: about_dark[k] for k in ('a0Has', 'a0BeforeH', 'a0Px', 'a0Css', 'a0Stats')},
        )
        ok(
            about_dark['c2Has'] and about_dark['c2AtBottom'] and about_dark['c2Role'] == 'img'
            and 'two views' in about_dark['c2AriaLabel'].lower()
            and about_dark['c2Css'] == ['320px', '132px']
            and about_dark['c2Stats']['left'] > 200 and about_dark['c2Stats']['right'] > 200
            and '3, 5 and 7 units' in about_dark['capText']
            and '4 : 2 : 1' in about_dark['capText']
            and 'arrangement, not a real one' in about_dark['capText'],
            'H31 g: About > Sound engine places C2 two-view drawing (320x132) & honest caption at the bottom',
            {k: about_dark[k] for k in ('c2Has', 'c2AtBottom', 'c2Css', 'c2Stats', 'capText')},
        )

        # Theme change while About > Sound engine is open repaints C2 via TM_HOOKS.applied
        if tm_picks and tm_picks['light']:
            R(f"lfTmPick({json.dumps(tm_picks['light'])}, 'light'); 0")
            pg.evaluate(WAIT_FRAME)
            about_light = J(R, INSPECT_ABOUT_E)
            R("if (window.__h31Save && window.__h31Save.tmId) lfTmPick(window.__h31Save.tmId, window.__h31Save.tmMode || 'dark'); 0")
            pg.evaluate(WAIT_FRAME)
            ok(
                about_light['c2Stats']['nz'] > 400
                and abs(about_light['c2Stats']['avg'] - about_dark['c2Stats']['avg']) > 20.0,
                'H31 g: switching theme repaints About > Sound engine C2 canvas via TM_HOOKS.applied',
                {'darkAvg': about_dark['c2Stats']['avg'], 'lightAvg': about_light['c2Stats']['avg']},
            )

        # Close About cleanly
        R("if (typeof hideSplash === 'function') hideSplash(); const sp = document.getElementById('splash'); if (sp) sp.remove(); 0")
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 11. Pure scA0 & scC2 direct rendering with custom dark/light token sets
        # =====================================================================
        direct_marks = J(R, r"""(() => {
          const td = { bg: '#101214', ink: '#ececf1', sel: '#f5c84c', accent: '#4c8dff', unit: '#ffb547', dis: '#7B7D88' };
          const tl = { bg: '#E2D9C6', ink: '#1B1A17', sel: '#8B5E00', accent: '#1F5FA8', unit: '#7A4C00', dis: '#6B6458' };
          const sig = cv => {
            const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
            let nz = 0, sum = 0;
            for (let i = 0; i < d.length; i += 4) {
              if (d[i + 3] > 10) { nz++; sum += d[i] + d[i + 1] + d[i + 2]; }
            }
            return { w: cv.style.width, h: cv.style.height, nz, avg: nz ? +(sum / (nz * 3)).toFixed(1) : 0 };
          };
          const a = document.createElement('canvas');
          scA0(a, 44, td); const aDark = sig(a);
          scA0(a, 44, tl); const aLight = sig(a);
          const c = document.createElement('canvas');
          scC2(c, 320, 132, td); const cDark = sig(c);
          scC2(c, 320, 132, tl); const cLight = sig(c);
          return { aDark, aLight, cDark, cLight };
        })()""")
        ok(
            direct_marks['aDark']['w'] == '44px' and direct_marks['aDark']['h'] == '57px'
            and direct_marks['aDark']['nz'] > 80 and direct_marks['aLight']['nz'] > 80
            and abs(direct_marks['aDark']['avg'] - direct_marks['aLight']['avg']) > 30.0
            and direct_marks['cDark']['w'] == '320px' and direct_marks['cDark']['h'] == '132px'
            and direct_marks['cDark']['nz'] > 400 and direct_marks['cLight']['nz'] > 400
            and abs(direct_marks['cDark']['avg'] - direct_marks['cLight']['avg']) > 30.0,
            'H31 g: direct scA0 and scC2 render exact CSS dimensions and distinct pixels for dark vs light tokens',
            direct_marks,
        )

        # =====================================================================
        # 12. Restore all saved state & check zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const s = window.__h31Save;
          if (!s) return 0;
          UI.scSun = s.scSun;
          if (s.wsDraw) wsDrawSet(s.wsDraw); else wsDrawSet(WS.SET);
          if (s.wsKindLS == null) localStorage.removeItem('audiolab-ws-kind');
          else localStorage.setItem('audiolab-ws-kind', s.wsKindLS);
          if (s.wsLastLS == null) localStorage.removeItem('audiolab-ws-last');
          else localStorage.setItem('audiolab-ws-last', s.wsLastLS);
          if (s.tmId && typeof lfTmPick === 'function') lfTmPick(s.tmId, s.tmMode || 'dark');
          try { saveUI(); } catch (_) {}
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(not logs, 'no console errors or page errors', logs[:3])
        b.close()

    print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
