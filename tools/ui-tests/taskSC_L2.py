#!/usr/bin/env python3
# for: v0.907 (task GEM-12; API 7 Dec: no index.html commit names GEM-12, so the gate would skip this test; 21/21 headless)
# API 7 Dec: UI.scSun is undefined by default, so JSON drops 'uiDef': read it with .get
# target: task SC-L2 (X14 sunrise arc on Render progress)
"""Task SC-L2 (lane G, science look: X14 sunrise arc):
   - The big Render progress of an export (the 64 px slot of mdExpSet: '#exFz .fzr')
     is drawn as a sunrise arc (.scsun): horizon line (.sh), semicircle track (.s0)
     with 11 ticks every 10% (.sk, major at 0/50/100%), amber progress arc (.s1)
     growing left to right, and the sel dot (.sn) as the sun at its head.
   - Plain SVG with theme tokens (--tm-dis, --tm-unit, --tm-sel), nothing animated,
     still on the left horizon when progress is unknown (p == null -> role="img").
   - Small progress slots ('#exTop' and '#exWave', 16 px) keep the orbit loader
     (.mdorb) and never get .scsun.
   - scSun(px, p, lab) clamps width >= 28 px, clamps progress to [0, 1], escapes
     unsafe label characters, and sets ARIA attributes.
   - scSunSet(root, p) updates .s1 dasharray, .sn position, and ARIA attributes,
     upgrades unknown-progress role="img" to role="progressbar", memoizes by
     0.1% string (el.__p), and safely ignores missing/null roots.
   - Settings > Appearance > Density and motion > "Sunrise arc on long jobs"
     (#scSunChk, UI.scSun, STX id 'scsun', XT_SAFE key 'scSun', XT_SET_NS
     'appearance.scsun') toggles it off/on, removes any stale loader from
     '#exFz .fzr', and persists to localStorage; off restores the 64 px orbit
     loader (.mdorb.mdoE).
   - Also checks Light performance mode (pmSetStop(1)) and Light theme token
     compatibility, and leaves zero console/page errors.
   python3 tools/ui-tests/taskSC_L2.py [index.html] [out dir]"""
import sys, os, json, math
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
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
        ):
            logs.append(m.type + ': ' + m.text[:200])
    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)[:300]))
    pg.route(
        'https://app.test/**',
        alsong(lambda r: r.fulfill(status=200, content_type='text/html', body=SRC)
               if r.request.url.endswith('.html') else r.fulfill(status=404, body='')),
    )
    pg.add_init_script(INIT)
    pg.goto('https://app.test/index.html')
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_timeout(3500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return b, pg, logs, R

J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

CLEANUP_EXP_JS = r"""(()=>{
  if (typeof EXA !== 'undefined' && EXA) { try { EXA.stop(); } catch(e) {} EXA = null; }
  if (typeof exFzShow === 'function') exFzShow(false);
  const tp = document.getElementById('exTop');
  if (tp) { try { clearTimeout(exTop.t); } catch(e) {} tp.hidden = true; }
  const w = document.getElementById('exWave');
  if (w) w.hidden = true;
  try { ovProg('export', 'end'); } catch(e) {}
  try { localStorage.removeItem('al-exp-last'); } catch(e) {}
})()"""

INSPECT_SUN_JS = r"""(sel) => {
  const normCol = v => {
    if (!v) return '';
    const d = document.createElement('span');
    d.style.color = v;
    d.style.display = 'none';
    document.body.appendChild(d);
    const out = getComputedStyle(d).color;
    d.remove();
    return out;
  };
  const parseDash = el => {
    const raw = (el && (el.style.strokeDasharray || el.getAttribute('style') || '')) || '';
    const m = raw.match(/-?\d+(?:\.\d+)?/g);
    return m ? m.slice(0, 2).map(Number) : [];
  };
  const host = document.querySelector(sel);
  if (!host) return { missingHost: true };
  const sun = host.querySelector('.scsun');
  const orb = host.querySelector('.mdorb');
  const firstCls = host.firstElementChild ? String(host.firstElementChild.getAttribute('class') || '') : '';
  const tokens = {
    dis: normCol('var(--tm-dis, #7B7D88)'),
    unit: normCol('var(--tm-unit, #ffb547)'),
    sel: normCol('var(--tm-sel, #f5c84c)'),
  };
  const res = {
    hasSun: !!sun,
    sunCount: host.querySelectorAll('.scsun').length,
    hasOrb: !!orb,
    orbCount: host.querySelectorAll('.mdorb').length,
    orbCls: orb ? String(orb.getAttribute('class') || '') : '',
    orbVal: orb ? orb.getAttribute('aria-valuenow') : null,
    orbRole: orb ? orb.getAttribute('role') : null,
    firstCls,
    tokens,
  };
  if (sun) {
    const sh = sun.querySelector('.sh');
    const sk = sun.querySelector('.sk');
    const s0 = sun.querySelector('.s0');
    const s1 = sun.querySelector('.s1');
    const sn = sun.querySelector('.sn');
    const title = sun.querySelector('title');
    const sr = sun.getBoundingClientRect();
    const nr = sn ? sn.getBoundingClientRect() : null;
    const anims = [sun, sh, sk, s0, s1, sn].filter(Boolean).map(e => getComputedStyle(e).animationName);
    res.sun = {
      viewBox: sun.getAttribute('viewBox'),
      widthStyle: sun.style.width,
      role: sun.getAttribute('role'),
      ariaLabel: sun.getAttribute('aria-label'),
      ariaMin: sun.getAttribute('aria-valuemin'),
      ariaMax: sun.getAttribute('aria-valuemax'),
      ariaNow: sun.getAttribute('aria-valuenow'),
      title: title ? title.textContent : null,
      shD: sh ? sh.getAttribute('d') : null,
      s0D: s0 ? s0.getAttribute('d') : null,
      s0Len: s0 ? s0.getAttribute('pathLength') : null,
      s1D: s1 ? s1.getAttribute('d') : null,
      s1Len: s1 ? s1.getAttribute('pathLength') : null,
      s1Dash: parseDash(s1),
      cx: sn ? parseFloat(sn.getAttribute('cx')) : null,
      cy: sn ? parseFloat(sn.getAttribute('cy')) : null,
      rect: { w: +sr.width.toFixed(2), h: +sr.height.toFixed(2) },
      snRect: nr ? {
        cx: +(nr.left + nr.width / 2).toFixed(2),
        cy: +(nr.top + nr.height / 2).toFixed(2),
        w: +nr.width.toFixed(2),
        h: +nr.height.toFixed(2),
      } : null,
      anims,
      cols: {
        sh: sh ? getComputedStyle(sh).stroke : '',
        sk: sk ? getComputedStyle(sk).stroke : '',
        s0: s0 ? getComputedStyle(s0).stroke : '',
        s1: s1 ? getComputedStyle(s1).stroke : '',
        sn: sn ? getComputedStyle(sn).fill : '',
      },
    };
  }
  return res;
}"""

def inspect_sun(R, sel):
    return J(R, f"({INSPECT_SUN_JS})({json.dumps(sel)})")

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # Save initial UI/theme/perf state so we restore cleanly at the end
    R(r"""window.__scl2Save = {
      scSun: UI.scSun,
      pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
      liteMan: UI.liteMan,
    };""")

    # 1. API, Settings metadata, XT_SAFE/XT_SET_NS registration, and checkbox placement
    api = J(R, r"""(()=>{
      const row = typeof STX !== 'undefined' && STX.get('scsun');
      const chk = document.getElementById('scSunChk');
      const pmChk = document.getElementById('scPmChk');
      const prevRow = pmChk && pmChk.closest('.row');
      const curRow = chk && chk.closest('.row');
      return {
        fns: {
          scsunOn: typeof scsunOn === 'function',
          scSun: typeof scSun === 'function',
          scSunSet: typeof scSunSet === 'function',
          mdExpSet: typeof mdExpSet === 'function',
          exProg: typeof exProg === 'function',
          exFzShow: typeof exFzShow === 'function',
        },
        scsunOnDef: scsunOn(),
        uiDef: UI.scSun,
        stx: row ? { id: row.id, l: row.l, pg: row.pg, ap: row.ap, b: row.b, k: row.k, c: row.c, t: row.t, d: row.d, h: row.h } : null,
        xtSafe: typeof XT_SAFE === 'object' && Array.isArray(XT_SAFE.K) && XT_SAFE.K.includes('scSun'),
        xtNs: typeof XT_SET_NS === 'object' ? XT_SET_NS.scsun : null,
        hasChk: !!chk,
        chkChecked: !!(chk && chk.checked),
        afterPm: !!(prevRow && curRow && prevRow.nextElementSibling === curRow),
        rowTitle: curRow ? curRow.title : '',
        rowText: curRow ? curRow.textContent.trim() : '',
        hasExFz: !!document.querySelector('#exFz .fzr'),
        hasExWave: !!document.getElementById('exWave'),
      };
    })()""")
    ok(all(api['fns'].values()) and api['scsunOnDef'] is True and api.get('uiDef') is not False,
       'SC-L2 functions exist and sunrise arc is enabled by default', api['fns'])
    ok(api['stx'] is not None
       and api['stx']['l'] == 'Sunrise arc on long jobs'
       and api['stx']['k'] == 'UI.scSun'
       and api['stx']['c'] == '#scSunChk'
       and api['stx']['ap'] == 'appearance'
       and api['stx']['b'] == 'Density and motion'
       and api['stx']['d'] is True
       and api['xtSafe'] and api['xtNs'] == 'appearance.scsun',
       'SC-L2 setting registered in STX, XT_SAFE, and XT_SET_NS',
       {'stx': api['stx'], 'xtSafe': api['xtSafe'], 'xtNs': api['xtNs']})
    ok(api['hasChk'] and api['chkChecked'] and api['afterPm']
       and 'Sunrise arc on long jobs' in api['rowText']
       and api['stx'] and api['rowTitle'] == api['stx']['h']
       and api['hasExFz'] and api['hasExWave'],
       '#scSunChk is checked by default right after #scPmChk with help tooltip, and export hosts exist',
       {'hasChk': api['hasChk'], 'afterPm': api['afterPm'], 'rowText': api['rowText']})

    # 2. Pure scSun(px, p, lab) markup, geometry, 11 ticks, clamping, unknown progress, and escaping
    pure = J(R, r"""(()=>{
      const parseSvg = html => {
        const d = document.createElement('div');
        d.innerHTML = html;
        const svg = d.querySelector('svg.scsun');
        if (!svg) return null;
        const sh = svg.querySelector('.sh');
        const sk = svg.querySelector('.sk');
        const s0 = svg.querySelector('.s0');
        const s1 = svg.querySelector('.s1');
        const sn = svg.querySelector('.sn');
        const rawDash = (s1 && (s1.style.strokeDasharray || s1.getAttribute('style') || '')) || '';
        const dm = rawDash.match(/-?\d+(?:\.\d+)?/g);
        return {
          width: svg.style.width,
          viewBox: svg.getAttribute('viewBox'),
          role: svg.getAttribute('role'),
          ariaLabel: svg.getAttribute('aria-label'),
          ariaMin: svg.getAttribute('aria-valuemin'),
          ariaMax: svg.getAttribute('aria-valuemax'),
          ariaNow: svg.getAttribute('aria-valuenow'),
          title: svg.querySelector('title') ? svg.querySelector('title').textContent : null,
          shD: sh ? sh.getAttribute('d') : null,
          skD: sk ? sk.getAttribute('d') : null,
          s0D: s0 ? s0.getAttribute('d') : null,
          s0Len: s0 ? s0.getAttribute('pathLength') : null,
          s1D: s1 ? s1.getAttribute('d') : null,
          s1Len: s1 ? s1.getAttribute('pathLength') : null,
          dash: dm ? dm.slice(0, 2).map(Number) : [],
          cx: sn ? parseFloat(sn.getAttribute('cx')) : null,
          cy: sn ? parseFloat(sn.getAttribute('cy')) : null,
        };
      };
      return {
        p0: parseSvg(scSun(64, 0, 'Render progress')),
        p25: parseSvg(scSun(64, 0.25, 'Render progress')),
        p50: parseSvg(scSun(64, 0.5, 'Render progress')),
        p75: parseSvg(scSun(64, 0.75, 'Render progress')),
        p100: parseSvg(scSun(64, 1, 'Render progress')),
        unknown: parseSvg(scSun(64, null, 'Preparing')),
        minW1: parseSvg(scSun(12, 0.5, 'Tiny')),
        minW2: parseSvg(scSun(0, 0.5, '')),
        negP: parseSvg(scSun(48, -0.4, 'Clamp low')),
        hiP: parseSvg(scSun(48, 1.7, 'Clamp high')),
        nanP: parseSvg(scSun(48, NaN, 'Clamp nan')),
        esc: parseSvg(scSun(64, 0.2, 'Render <mix> & "stems"')),
      };
    })()""")

    p25 = pure['p25']
    # Parse tick segments from .sk path: 11 ticks from i=0..10 (every 10%), major at 0/50/100%
    import re
    ticks = re.findall(r'M(-?\d+(?:\.\d+)?)\s+(-?\d+(?:\.\d+)?)L(-?\d+(?:\.\d+)?)\s+(-?\d+(?:\.\d+)?)', p25['skD'] or '')
    ticks_ok = len(ticks) == 11
    if ticks_ok:
        for idx, (x0, y0, x1, y1) in enumerate(ticks):
            x0, y0, x1, y1 = float(x0), float(y0), float(x1), float(y1)
            r0 = math.hypot(x0, y0)
            r1 = math.hypot(x1, y1)
            seg_len = math.hypot(x1 - x0, y1 - y0)
            exp_len = 2.6 if idx % 5 == 0 else 1.4
            if abs(r0 - 17.6) > 0.06 or abs(r1 - (17.6 + exp_len)) > 0.06 or abs(seg_len - exp_len) > 0.06:
                ticks_ok = False
                break
    ok(p25['width'] == '64px' and p25['viewBox'] == '-22 -22 44 25'
       and p25['role'] == 'progressbar' and p25['ariaLabel'] == 'Render progress'
       and p25['ariaMin'] == '0' and p25['ariaMax'] == '100' and p25['ariaNow'] == '25'
       and p25['title'] == 'Render progress'
       and p25['shD'] == 'M-21 0H21'
       and p25['s0D'] == 'M-16 0A16 16 0 0 1 16 0' and p25['s0Len'] == '100'
       and p25['s1D'] == 'M-16 0A16 16 0 0 1 16 0' and p25['s1Len'] == '100'
       and ticks_ok,
       'scSun produces horizon, semicircle track/arc, 11 ticks (10% steps, major at 0/50/100%), and ARIA progressbar attrs',
       {'width': p25['width'], 'viewBox': p25['viewBox'], 'tickCount': len(ticks), 'ticks_ok': ticks_ok})

    # Verify exact sun path coordinates from left horizon -> zenith -> right horizon
    pts = [
        (0.0, pure['p0'], -16.0, 0.0, 0.0, '0'),
        (0.25, pure['p25'], -16.0 * math.cos(math.pi * 0.25), -16.0 * math.sin(math.pi * 0.25), 25.0, '25'),
        (0.5, pure['p50'], 0.0, -16.0, 50.0, '50'),
        (0.75, pure['p75'], -16.0 * math.cos(math.pi * 0.75), -16.0 * math.sin(math.pi * 0.75), 75.0, '75'),
        (1.0, pure['p100'], 16.0, 0.0, 100.0, '100'),
    ]
    path_ok = all(
        abs(item['cx'] - ex) < 0.05 and abs(item['cy'] - ey) < 0.05
        and len(item['dash']) == 2 and abs(item['dash'][0] - edash) < 0.15 and abs(item['dash'][1] - 100.0) < 0.15
        and item['ariaNow'] == enow
        and abs(math.hypot(item['cx'], item['cy']) - 16.0) < 0.05
        and item['cy'] <= 0.02
        for _, item, ex, ey, edash, enow in pts
    )
    mono_x = all(pts[i][1]['cx'] < pts[i + 1][1]['cx'] for i in range(len(pts) - 1))
    ok(path_ok and mono_x,
       'sun rises left-to-right along radius-16 upper semicircle and amber arc dasharray tracks progress 0->100%',
       [(q, it['cx'], it['cy'], it['dash']) for q, it, *_ in pts])

    unk = pure['unknown']
    ok(unk['role'] == 'img' and unk['ariaMin'] is None and unk['ariaMax'] is None and unk['ariaNow'] is None
       and abs(unk['cx'] - (-16.0)) < 0.05 and abs(unk['cy']) < 0.05
       and unk['dash'][:1] == [0.0],
       'unknown progress (p == null) renders role="img" with sun waiting still on the left horizon',
       {'role': unk['role'], 'ariaNow': unk['ariaNow'], 'cx': unk['cx'], 'cy': unk['cy'], 'dash': unk['dash']})

    ok(pure['minW1']['width'] == '28px' and pure['minW2']['width'] == '28px'
       and pure['minW2']['ariaLabel'] == 'Working' and pure['minW2']['title'] == 'Working'
       and pure['negP']['ariaNow'] == '0' and abs(pure['negP']['cx'] - (-16.0)) < 0.05
       and pure['hiP']['ariaNow'] == '100' and abs(pure['hiP']['cx'] - 16.0) < 0.05
       and pure['nanP']['ariaNow'] == '0' and abs(pure['nanP']['cx'] - (-16.0)) < 0.05
       and pure['esc']['ariaLabel'] == 'Render mix  stems' and pure['esc']['title'] == 'Render mix  stems',
       'scSun clamps width >= 28 px, clamps progress to [0, 1]/NaN->0, defaults empty label, and strips unsafe chars',
       {'minW': [pure['minW1']['width'], pure['minW2']['width']],
        'clamp': [pure['negP']['ariaNow'], pure['hiP']['ariaNow'], pure['nanP']['ariaNow']],
        'esc': pure['esc']['ariaLabel']})

    # 3. scSunSet(root, p): safe guards, unknown->known upgrade, stepping, memoization, clamping
    set_res = J(R, r"""(()=>{
      const parseDash = el => {
        const raw = (el && (el.style.strokeDasharray || el.getAttribute('style') || '')) || '';
        const m = raw.match(/-?\d+(?:\.\d+)?/g);
        return m ? m.slice(0, 2).map(Number) : [];
      };
      let safeNoop = true;
      try {
        scSunSet(null, 0.5);
        scSunSet(undefined, 0.5);
        scSunSet(document.createElement('div'), 0.5);
      } catch (e) { safeNoop = false; }

      const host = document.createElement('div');
      host.innerHTML = scSun(64, null, 'Render progress');
      const svg = host.querySelector('.scsun');
      const s1 = svg.querySelector('.s1');
      const sn = svg.querySelector('.sn');

      // Upgrade unknown (role=img) -> known progress (0.35)
      scSunSet(host, 0.35);
      const afterUpgrade = {
        role: svg.getAttribute('role'),
        min: svg.getAttribute('aria-valuemin'),
        max: svg.getAttribute('aria-valuemax'),
        now: svg.getAttribute('aria-valuenow'),
        dash: parseDash(s1),
        cx: parseFloat(sn.getAttribute('cx')),
        cy: parseFloat(sn.getAttribute('cy')),
      };

      // Step to 0.50, then test memoization (same rounded 0.1% value skips DOM writes)
      scSunSet(host, 0.5);
      svg.setAttribute('aria-valuenow', 'sentinel');
      scSunSet(host, 0.5002); // rounds to '50.0' === el.__p
      const memoSkipped = svg.getAttribute('aria-valuenow') === 'sentinel';

      // Next distinct value updates normally
      scSunSet(host, 0.8);
      const at80 = {
        now: svg.getAttribute('aria-valuenow'),
        dash: parseDash(s1),
        cx: parseFloat(sn.getAttribute('cx')),
        cy: parseFloat(sn.getAttribute('cy')),
      };

      // Clamping out-of-range inputs
      scSunSet(host, -0.25);
      const atLow = { now: svg.getAttribute('aria-valuenow'), cx: parseFloat(sn.getAttribute('cx')) };
      scSunSet(host, 1.9);
      const atHigh = { now: svg.getAttribute('aria-valuenow'), cx: parseFloat(sn.getAttribute('cx')) };

      return { safeNoop, afterUpgrade, memoSkipped, at80, atLow, atHigh };
    })()""")
    exp35_x = -16.0 * math.cos(math.pi * 0.35)
    exp35_y = -16.0 * math.sin(math.pi * 0.35)
    exp80_x = -16.0 * math.cos(math.pi * 0.8)
    exp80_y = -16.0 * math.sin(math.pi * 0.8)
    au = set_res['afterUpgrade']
    a80 = set_res['at80']
    ok(set_res['safeNoop']
       and au['role'] == 'progressbar' and au['min'] == '0' and au['max'] == '100' and au['now'] == '35'
       and au['dash'][:2] == [35.0, 100.0]
       and abs(au['cx'] - exp35_x) < 0.05 and abs(au['cy'] - exp35_y) < 0.05,
       'scSunSet safely ignores missing roots and upgrades unknown-progress SVG to progressbar at 35%',
       au)
    ok(set_res['memoSkipped']
       and a80['now'] == '80' and a80['dash'][:2] == [80.0, 100.0]
       and abs(a80['cx'] - exp80_x) < 0.05 and abs(a80['cy'] - exp80_y) < 0.05
       and set_res['atLow']['now'] == '0' and abs(set_res['atLow']['cx'] - (-16.0)) < 0.05
       and set_res['atHigh']['now'] == '100' and abs(set_res['atHigh']['cx'] - 16.0) < 0.05,
       'scSunSet memoizes unchanged 0.1% steps, updates arc/sun cleanly, and clamps out-of-range values',
       {'memoSkipped': set_res['memoSkipped'], 'at80': a80, 'low': set_res['atLow'], 'high': set_res['atHigh']})

    # 4. Live export Render progress (#exFz .fzr via exFzShow + exProg) vs small 16 px orbit loaders
    R("exFzShow(true); exProg(0.1, 'Rendering the mix…', '10% test');")
    pg.evaluate(WAIT_FRAME)
    fz10 = inspect_sun(R, '#exFz .fzr')
    top10 = inspect_sun(R, '#exTop')
    wave10 = inspect_sun(R, '#exWave')

    ok(fz10['hasSun'] and fz10['sunCount'] == 1 and not fz10['hasOrb']
       and 'scsun' in fz10['firstCls']
       and fz10['sun']['ariaLabel'] == 'Render progress'
       and fz10['sun']['ariaNow'] == '10'
       and fz10['sun']['s1Dash'][:2] == [10.0, 100.0],
       'exProg renders a single .scsun sunrise arc at the start of #exFz .fzr (no .mdorb)',
       {'hasSun': fz10['hasSun'], 'hasOrb': fz10['hasOrb'], 'firstCls': fz10['firstCls'],
        'now': fz10.get('sun', {}).get('ariaNow'), 'dash': fz10.get('sun', {}).get('s1Dash')})

    ok(top10['hasOrb'] and not top10['hasSun'] and 'mdo16' in top10['orbCls'] and top10['orbVal'] == '10'
       and wave10['hasOrb'] and not wave10['hasSun'] and 'mdo16' in wave10['orbCls'] and wave10['orbVal'] == '10',
       'small 16 px export progress slots (#exTop, #exWave) keep the orbit loader (.mdorb.mdo16) and never get .scsun',
       {'top': {'orb': top10['orbCls'], 'sun': top10['hasSun'], 'val': top10['orbVal']},
        'wave': {'orb': wave10['orbCls'], 'sun': wave10['hasSun'], 'val': wave10['orbVal']}})

    s10 = fz10['sun']
    exp_h = 64.0 * 25.0 / 44.0
    ok(abs(s10['rect']['w'] - 64.0) < 2.0 and abs(s10['rect']['h'] - exp_h) < 2.0
       and all(a == 'none' for a in s10['anims'])
       and s10['cols']['sh'] == fz10['tokens']['dis']
       and s10['cols']['sk'] == fz10['tokens']['dis']
       and s10['cols']['s0'] == fz10['tokens']['dis']
       and s10['cols']['s1'] == fz10['tokens']['unit']
       and s10['cols']['sn'] == fz10['tokens']['sel'],
       'visible #exFz .fzr .scsun has 64x36.4 aspect box, zero CSS animations, and exact theme token colours',
       {'rect': s10['rect'], 'anims': s10['anims'], 'cols': s10['cols'], 'tokens': fz10['tokens']})

    # Advance progress 10% -> 50% -> 90% and verify real rendered SVG sun bounding box moves right and peaks at 50%
    R("exProg(0.5, 'Rendering the mix…', '50% test');")
    pg.evaluate(WAIT_FRAME)
    fz50 = inspect_sun(R, '#exFz .fzr')
    R("exProg(0.9, 'Rendering the mix…', '90% test');")
    pg.evaluate(WAIT_FRAME)
    fz90 = inspect_sun(R, '#exFz .fzr')

    r10, r50, r90 = fz10['sun']['snRect'], fz50['sun']['snRect'], fz90['sun']['snRect']
    ok(fz50['sunCount'] == 1 and fz90['sunCount'] == 1
       and fz50['sun']['ariaNow'] == '50' and fz90['sun']['ariaNow'] == '90'
       and fz50['sun']['s1Dash'][:2] == [50.0, 100.0] and fz90['sun']['s1Dash'][:2] == [90.0, 100.0]
       and r10['cx'] + 15.0 < r50['cx'] and r50['cx'] + 15.0 < r90['cx']
       and r50['cy'] + 10.0 < r10['cy'] and r50['cy'] + 10.0 < r90['cy']
       and abs(r10['cy'] - r90['cy']) < 2.0,
       'rendered sun dot moves rightward across the screen and rises to zenith at 50% before descending at 90%',
       {'r10': r10, 'r50': r50, 'r90': r90})

    # Close export overlay cleanly before opening Settings
    R(CLEANUP_EXP_JS)
    pg.evaluate(WAIT_FRAME)

    # 5. Settings > Appearance > Density and motion > "Sunrise arc on long jobs" (#scSunChk)
    R("openSettings('appearance')")
    pg.wait_for_selector('#scSunChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scSunChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : '',
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors')
       and 'Sunrise arc on long jobs' in chk_info['rowText'],
       'Settings > Appearance shows "Sunrise arc on long jobs" checked by default', chk_info)

    # Uncheck via real user interaction
    pg.locator('#scSunChk').scroll_into_view_if_needed()
    pg.locator('#scSunChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scSun===false",
            timeout=2000,
        )
    except Exception:
        pass
    after_uncheck_dom = J(R, r"""({
      ui: UI.scSun,
      on: scsunOn(),
      ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scSun,
      fzrHasLoader: !!document.querySelector('#exFz .fzr .mdorb, #exFz .fzr .scsun'),
    })""")
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    ok(after_uncheck_dom['ui'] is False and after_uncheck_dom['on'] is False
       and after_uncheck_dom['ls'] is False and not after_uncheck_dom['fzrHasLoader'],
       'unchecking #scSunChk saves UI.scSun=false and clears any existing loader from #exFz .fzr',
       after_uncheck_dom)

    # With UI.scSun=false, Render progress falls back to the 64 px orbit loader (.mdorb.mdoE.mdp)
    R("exFzShow(true); exProg(0.45, 'Rendering the mix…', '45% orbit fallback');")
    pg.evaluate(WAIT_FRAME)
    fz_off = inspect_sun(R, '#exFz .fzr')
    top_off = inspect_sun(R, '#exTop')
    ok(not fz_off['hasSun'] and fz_off['hasOrb'] and fz_off['orbCount'] == 1
       and 'mdoE' in fz_off['orbCls'] and 'mdp' in fz_off['orbCls']
       and fz_off['orbRole'] == 'progressbar' and fz_off['orbVal'] == '45'
       and top_off['hasOrb'] and not top_off['hasSun'],
       'with Sunrise arc off, #exFz .fzr falls back to the 64 px orbit loader (.mdorb.mdoE.mdp) at 45%',
       {'fz': {'hasSun': fz_off['hasSun'], 'orbCls': fz_off['orbCls'], 'val': fz_off['orbVal']},
        'top': {'hasOrb': top_off['hasOrb'], 'hasSun': top_off['hasSun']}})

    R(CLEANUP_EXP_JS)
    pg.evaluate(WAIT_FRAME)

    # Re-check via Settings checkbox -> clears .mdorb and restores .scsun on next progress update
    R("openSettings('appearance')")
    pg.wait_for_selector('#scSunChk', state='visible', timeout=8000)
    pg.locator('#scSunChk').scroll_into_view_if_needed()
    pg.locator('#scSunChk').check()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scSun===true",
            timeout=2000,
        )
    except Exception:
        pass
    after_recheck_dom = J(R, r"""({
      ui: UI.scSun,
      on: scsunOn(),
      ls: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scSun,
      fzrHasLoader: !!document.querySelector('#exFz .fzr .mdorb, #exFz .fzr .scsun'),
    })""")
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    R("exFzShow(true); exProg(0.6, 'Rendering the mix…', '60% sunrise restored');")
    pg.evaluate(WAIT_FRAME)
    fz_on = inspect_sun(R, '#exFz .fzr')
    ok(after_recheck_dom['ui'] is True and after_recheck_dom['on'] is True
       and after_recheck_dom['ls'] is True and not after_recheck_dom['fzrHasLoader']
       and fz_on['hasSun'] and not fz_on['hasOrb'] and fz_on['sun']['ariaNow'] == '60',
       're-checking #scSunChk saves UI.scSun=true, clears .mdorb, and restores the sunrise arc at 60%',
       {'recheck': after_recheck_dom, 'hasSun': fz_on['hasSun'], 'now': fz_on.get('sun', {}).get('ariaNow')})

    # 6. Direct live swap inside mdExpSet when UI.scSun flips with an existing loader present
    R("UI.scSun = false; mdExpSet(0.25);")
    pg.evaluate(WAIT_FRAME)
    swap_off = inspect_sun(R, '#exFz .fzr')
    R("UI.scSun = true; mdExpSet(0.75);")
    pg.evaluate(WAIT_FRAME)
    swap_on = inspect_sun(R, '#exFz .fzr')
    ok(not swap_off['hasSun'] and swap_off['hasOrb'] and swap_off['orbVal'] == '25'
       and swap_on['hasSun'] and not swap_on['hasOrb'] and swap_on['sun']['ariaNow'] == '75',
       'mdExpSet swaps cleanly between .scsun and .mdorb in-place without leaving duplicate loaders',
       {'off': {'sun': swap_off['hasSun'], 'orb': swap_off['hasOrb'], 'val': swap_off['orbVal']},
        'on': {'sun': swap_on['hasSun'], 'orb': swap_on['hasOrb'], 'now': swap_on.get('sun', {}).get('ariaNow')}})

    # 7. Light performance mode (pmSetStop(1)) and Light theme compatibility
    R("if (typeof pmSetStop === 'function') pmSetStop(1); mdExpSet(0.4);")
    pg.evaluate(WAIT_FRAME)
    lite_on = J(R, "!!UI.lite")
    fz_lite = inspect_sun(R, '#exFz .fzr')
    ok(lite_on and fz_lite['hasSun'] and not fz_lite['hasOrb']
       and fz_lite['sun']['ariaNow'] == '40'
       and abs(fz_lite['sun']['rect']['w'] - 64.0) < 2.0
       and all(a == 'none' for a in fz_lite['sun']['anims']),
       'Light performance mode (pmSetStop(1)) keeps the sunrise arc rendering and updating cleanly',
       {'lite': lite_on, 'now': fz_lite.get('sun', {}).get('ariaNow'), 'rect': fz_lite.get('sun', {}).get('rect')})

    R(r"""(()=>{
      const q = window.__scl2Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__scl2PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light');mdExpSet(0.5);")
        pg.evaluate(WAIT_FRAME)
        fz_ltm = inspect_sun(R, '#exFz .fzr')
        sl = fz_ltm['sun']
        ok(fz_ltm['hasSun'] and not fz_ltm['hasOrb'] and sl['ariaNow'] == '50'
           and sl['cols']['sh'] == fz_ltm['tokens']['dis']
           and sl['cols']['sk'] == fz_ltm['tokens']['dis']
           and sl['cols']['s0'] == fz_ltm['tokens']['dis']
           and sl['cols']['s1'] == fz_ltm['tokens']['unit']
           and sl['cols']['sn'] == fz_ltm['tokens']['sel'],
           'Light theme renders sunrise arc with Light theme semantic tokens (--tm-dis, --tm-unit, --tm-sel)',
           {'cols': sl['cols'], 'tokens': fz_ltm['tokens']})
        R("if(window.__scl2PrevTm&&window.__scl2PrevTm.id)lfTmPick(window.__scl2PrevTm.id,window.__scl2PrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    # Cleanup export UI and restore saved UI.scSun
    R(CLEANUP_EXP_JS)
    R("if (window.__scl2Save) { UI.scSun = window.__scl2Save.scSun; saveUI(); }")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
