#!/usr/bin/env python3
# for: task GEM-13
# target: task OV S18 (lane F, overlays: the progress line, v0.456)
"""Task OV S18 (lane F, overlays: the progress line):
   - ovProg(id, f, label) drives a fixed 2 px amber progress line (#ovp) at the
     top edge of the window (z-index 99999, pointer-events: none, role="progressbar").
   - Determinate f in [0, 1): fills left-to-right (width in %, aria-valuenow),
     clamps negative / NaN values to 0, sets title and aria-label (default "Working").
   - Completion (f === 'end' or f >= 1): deletes the job and hides #ovp (.on off).
   - Indeterminate (f == null): moving 30% stripe (.ind, animation ovpS),
     no aria-valuenow attribute.
   - Concurrent jobs: determinate jobs win over indeterminate ones and the bar
     shows the minimum known fraction; label follows the last active entry.
   - Self-closing timeouts: un-updated jobs expire after 8 s (indeterminate) or
     20 s (determinate), swept by the 2 s background timer.
   - Wired callers: export progress (exProg) and opening a song file
     (openProjectBlob -> indeterminate on start, hidden when opened).
   - Reduce motion (body.lkm1 via UI.lkMotion='signal' and CSS
     prefers-reduced-motion: reduce): no transition, still 100% bar at 0.6 opacity.
   - Light performance mode (pmSetStop(1), body.lite) and Light theme compatibility,
     with zero console or page errors.
   python3 tools/ui-tests/taskOV_S18.py [index.html] [out dir]"""
import sys, os, json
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
    A = lambda c: pg.evaluate("async c=>{const f=AudioLab.run('(async()=>{'+c+'})()');return await f}", c)
    return b, pg, logs, R, A


J = lambda R, c: json.loads(R("JSON.stringify(" + c + ")"))

INSPECT_OVP_JS = r"""(() => {
  const normCol = v => {
    const s = document.createElement('span');
    s.style.color = v;
    s.style.display = 'none';
    document.body.appendChild(s);
    const out = getComputedStyle(s).color;
    s.remove();
    return out;
  };
  const el = document.getElementById('ovp');
  const keys = [...OVP.m.keys()];
  const out = {
    exists: !!el,
    inBody: !!(el && el.parentElement === document.body),
    sameRef: !!(el && OVP.el === el),
    mapSize: OVP.m.size,
    keys,
    amberToken: normCol('var(--amber, #f5a524)'),
    winW: window.innerWidth,
  };
  if (!el) return out;
  const bar = el.firstElementChild;
  const cs = getComputedStyle(el);
  const bcs = bar ? getComputedStyle(bar) : null;
  const er = el.getBoundingClientRect();
  const br = bar ? bar.getBoundingClientRect() : null;
  out.el = {
    tag: el.tagName,
    role: el.getAttribute('role'),
    on: el.classList.contains('on'),
    ind: el.classList.contains('ind'),
    title: el.title,
    ariaLabel: el.getAttribute('aria-label'),
    ariaNow: el.getAttribute('aria-valuenow'),
    childCount: el.children.length,
    childTag: bar ? bar.tagName : null,
    position: cs.position,
    top: cs.top,
    left: cs.left,
    right: cs.right,
    zIndex: cs.zIndex,
    pointerEvents: cs.pointerEvents,
    overflow: cs.overflow,
    opacity: parseFloat(cs.opacity),
    transProp: cs.transitionProperty,
    transDur: cs.transitionDuration,
    rect: { x: er.left, y: er.top, w: er.width, h: er.height },
  };
  if (bar && bcs && br) {
    out.bar = {
      inlineWidth: bar.style.width,
      display: bcs.display,
      bg: bcs.backgroundColor,
      opacity: parseFloat(bcs.opacity),
      animName: bcs.animationName,
      transProp: bcs.transitionProperty,
      transDur: bcs.transitionDuration,
      rect: { x: br.left, y: br.top, w: br.width, h: br.height },
    };
  }
  return out;
})()"""

CLEANUP_EXP_JS = r"""(() => {
  if (typeof EXA !== 'undefined' && EXA) { try { EXA.stop(); } catch (e) {} EXA = null; }
  if (typeof exFzShow === 'function') exFzShow(false);
  const tp = document.getElementById('exTop');
  if (tp) { try { clearTimeout(exTop.t); } catch (e) {} tp.hidden = true; }
  const w = document.getElementById('exWave');
  if (w) w.hidden = true;
  try { ovProg('export', 'end'); } catch (e) {}
  try { localStorage.removeItem('al-exp-last'); } catch (e) {}
})()"""


def inspect_ovp(R):
    return J(R, INSPECT_OVP_JS)


def clear_ovp(R):
    R("OVP.m.clear(); ovProgDraw();")


with sync_playwright() as p:
    b, pg, logs, R, A = boot(p)

    # Save settings we temporarily modify so cleanup leaves app state intact
    R(r"""window.__ovs18Save = {
      lkMotion: UI.lkMotion,
      pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
      liteMan: UI.liteMan,
      origProjId: PJ && PJ.cur ? PJ.cur : null,
    };""")

    # 1. API presence and clean idle state
    api = J(R, r"""({
      ovProg: typeof ovProg,
      ovProgDraw: typeof ovProgDraw,
      hasMap: typeof OVP === 'object' && OVP !== null && OVP.m instanceof Map,
      mapSize: typeof OVP === 'object' && OVP && OVP.m ? OVP.m.size : -1,
      hasEl: !!document.getElementById('ovp'),
      isOn: !!(document.getElementById('ovp') && document.getElementById('ovp').classList.contains('on')),
    })""")
    ok(api['ovProg'] == 'function' and api['ovProgDraw'] == 'function'
       and api['hasMap'] and api['mapSize'] == 0 and not api['isOn'],
       'ovProg / ovProgDraw / OVP exist and start idle with #ovp hidden', api)

    # 2. Determinate mode: lazy creation, top-edge 2 px amber geometry, ARIA & label
    R("ovProg('probe', 0.35, 'Exporting mix');")
    pg.wait_for_function(
        "()=>{const e=document.getElementById('ovp');return !!e&&parseFloat(getComputedStyle(e).opacity)>0.99}",
        timeout=3000,
    )
    st = inspect_ovp(R)
    el, bar = st.get('el', {}), st.get('bar', {})
    ok(st['exists'] and st['inBody'] and st['sameRef'] and st['mapSize'] == 1
       and el.get('tag') == 'DIV' and el.get('role') == 'progressbar'
       and el.get('on') and not el.get('ind')
       and el.get('childCount') == 1 and el.get('childTag') == 'I'
       and el.get('title') == 'Exporting mix'
       and el.get('ariaLabel') == 'Exporting mix'
       and el.get('ariaNow') == '35'
       and bar.get('inlineWidth') == '35.0%',
       'ovProg(id, 0.35, label) lazily creates #ovp, shows it with 35.0% width and ARIA',
       {'exists': st['exists'], 'el': el, 'bar': bar})

    ok(el.get('position') == 'fixed' and el.get('top') == '0px'
       and el.get('left') == '0px' and el.get('right') == '0px'
       and el.get('zIndex') == '99999' and el.get('pointerEvents') == 'none'
       and el.get('overflow') == 'hidden' and el.get('opacity', 0) > 0.99
       and abs(el['rect']['y']) < 0.5 and abs(el['rect']['x']) < 0.5
       and abs(el['rect']['w'] - st['winW']) < 2.0 and abs(el['rect']['h'] - 2.0) < 0.6
       and bar.get('display') == 'block' and bar.get('bg') == st['amberToken'],
       '#ovp is a fixed 2 px amber bar pinned to the full top edge above overlays (pointer-events: none)',
       {'pos': el.get('position'), 'z': el.get('zIndex'), 'pe': el.get('pointerEvents'),
        'rect': el.get('rect'), 'winW': st['winW'], 'bg': bar.get('bg'), 'amber': st['amberToken']})

    # 3. Clamping, rounding, fallback aria-label, and end / >=1 dismissal
    R("ovProg('probe', -0.4, 'Clamp neg');")
    neg = inspect_ovp(R)
    R("ovProg('probe', 'not-a-number', 'Clamp NaN');")
    nan = inspect_ovp(R)
    R("ovProg('probe', 0, 'Zero start');")
    zero = inspect_ovp(R)
    R("ovProg('probe', 0.426, '');")
    frac = inspect_ovp(R)
    ok(neg['el']['on'] and not neg['el']['ind'] and neg['bar']['inlineWidth'] == '0.0%' and neg['el']['ariaNow'] == '0'
       and nan['el']['on'] and not nan['el']['ind'] and nan['bar']['inlineWidth'] == '0.0%' and nan['el']['ariaNow'] == '0'
       and zero['el']['on'] and not zero['el']['ind'] and zero['bar']['inlineWidth'] == '0.0%' and zero['el']['ariaNow'] == '0'
       and frac['el']['on'] and frac['bar']['inlineWidth'] == '42.6%' and frac['el']['ariaNow'] == '43'
       and frac['el']['title'] == '' and frac['el']['ariaLabel'] == 'Working',
       'negative/NaN/0 clamp to 0.0%, fractions format to 0.1% with rounded aria-valuenow, empty label -> "Working"',
       {'neg': neg['bar']['inlineWidth'], 'nan': nan['bar']['inlineWidth'],
        'frac': (frac['bar']['inlineWidth'], frac['el']['ariaNow'], frac['el']['ariaLabel'])})

    R("ovProg('probe', 1, 'Done');")
    end1 = inspect_ovp(R)
    R("ovProg('probe', 0.5, 'Half'); ovProg('probe', 1.4, 'Over');")
    end_over = inspect_ovp(R)
    R("ovProg('probe', 0.5, 'Half'); ovProg('probe', 'end'); ovProg('missing-id', 'end');")
    end_str = inspect_ovp(R)
    pg.wait_for_function(
        "()=>{const e=document.getElementById('ovp');return !!e&&parseFloat(getComputedStyle(e).opacity)<0.01}",
        timeout=3000,
    )
    hidden_op = inspect_ovp(R)['el']['opacity']
    ok(not end1['el']['on'] and end1['mapSize'] == 0
       and not end_over['el']['on'] and end_over['mapSize'] == 0
       and not end_str['el']['on'] and end_str['mapSize'] == 0
       and hidden_op < 0.01,
       'f=1, f>1, and "end" remove the job and hide #ovp cleanly (opacity 0); ending unknown id is a no-op',
       {'end1': end1['mapSize'], 'over': end_over['mapSize'], 'str': end_str['mapSize'], 'op': hidden_op})

    # 4. Indeterminate mode (null / undefined): moving 30% stripe, no aria-valuenow, upgrade to determinate
    R("ovProg('ind1', null, 'Opening song…');")
    pg.wait_for_function(
        "()=>{const e=document.getElementById('ovp'),i=e&&e.firstElementChild;if(!e||!i)return false;"
        "const r=e.getBoundingClientRect().width,w=i.getBoundingClientRect().width;"
        "return r>0&&Math.abs(w/r-0.30)<0.04}",
        timeout=3000,
    )
    ind = inspect_ovp(R)
    R("ovProg('ind1', undefined, 'Still opening…');")
    ind_u = inspect_ovp(R)
    R("ovProg('ind1', 0.6, 'Decoding…');")
    ind_to_det = inspect_ovp(R)
    R("ovProg('ind1', 'end');")
    ok(ind['el']['on'] and ind['el']['ind'] and ind['bar']['inlineWidth'] == ''
       and ind['el']['ariaNow'] is None and ind['el']['ariaLabel'] == 'Opening song…'
       and ind['bar']['animName'] == 'ovpS'
       and abs(ind['bar']['rect']['w'] / ind['el']['rect']['w'] - 0.30) < 0.04
       and ind_u['el']['ind'] and ind_u['el']['ariaNow'] is None and ind_u['el']['ariaLabel'] == 'Still opening…'
       and ind_to_det['el']['on'] and not ind_to_det['el']['ind']
       and ind_to_det['bar']['inlineWidth'] == '60.0%' and ind_to_det['el']['ariaNow'] == '60',
       'null/undefined show indeterminate 30% animated stripe (ovpS) with no aria-valuenow, upgrading cleanly to determinate',
       {'anim': ind['bar']['animName'], 'ratio': round(ind['bar']['rect']['w'] / max(1, ind['el']['rect']['w']), 3),
        'ariaNow': ind['el']['ariaNow'], 'detW': ind_to_det['bar']['inlineWidth']})

    # 5. Concurrent jobs: min of known fractions, known beats unknown, last entry wins label
    R("ovProg('jobA', 0.7, 'Job A'); ovProg('jobB', 0.25, 'Job B');")
    c1 = inspect_ovp(R)
    R("ovProg('jobC', null, 'Job C');")
    c2 = inspect_ovp(R)
    R("ovProg('jobB', 'end');")
    c3 = inspect_ovp(R)
    R("ovProg('jobA', 'end');")
    c4 = inspect_ovp(R)
    R("ovProg('jobC', 'end');")
    c5 = inspect_ovp(R)
    ok(c1['el']['on'] and not c1['el']['ind'] and c1['bar']['inlineWidth'] == '25.0%' and c1['el']['ariaNow'] == '25'
       and c1['el']['ariaLabel'] == 'Job B'
       and c2['el']['on'] and not c2['el']['ind'] and c2['bar']['inlineWidth'] == '25.0%' and c2['el']['ariaLabel'] == 'Job C'
       and c3['el']['on'] and not c3['el']['ind'] and c3['bar']['inlineWidth'] == '70.0%' and c3['el']['ariaNow'] == '70'
       and c4['el']['on'] and c4['el']['ind'] and c4['el']['ariaNow'] is None and c4['el']['ariaLabel'] == 'Job C'
       and not c5['el']['on'] and c5['mapSize'] == 0,
       'concurrent jobs aggregate by min(known), fall back to indeterminate when only unknown jobs remain, and hide when all end',
       {'c1': c1['bar']['inlineWidth'], 'c2': (c2['el']['ind'], c2['bar']['inlineWidth']),
        'c3': c3['bar']['inlineWidth'], 'c4': (c4['el']['ind'], c4['el']['ariaNow']), 'c5': c5['mapSize']})

    # 6. Self-closing stale timeouts: 8 s indeterminate, 20 s determinate, and real 2 s watchdog timer
    stale = J(R, r"""(() => {
      OVP.m.clear();
      ovProg('sInd', null, 'Unknown wait');
      OVP.m.get('sInd').at = performance.now() - 7500;
      ovProgDraw();
      const indAlive = OVP.m.has('sInd') && OVP.el.classList.contains('on');
      OVP.m.get('sInd').at = performance.now() - 8100;
      ovProgDraw();
      const indExpired = !OVP.m.has('sInd') && !OVP.el.classList.contains('on');

      ovProg('sDet', 0.4, 'Known wait');
      OVP.m.get('sDet').at = performance.now() - 19500;
      ovProgDraw();
      const detAlive = OVP.m.has('sDet') && OVP.el.classList.contains('on');
      OVP.m.get('sDet').at = performance.now() - 20100;
      ovProgDraw();
      const detExpired = !OVP.m.has('sDet') && !OVP.el.classList.contains('on');

      ovProg('oldInd', null, 'Stale');
      ovProg('freshDet', 0.45, 'Fresh');
      OVP.m.get('oldInd').at = performance.now() - 8200;
      ovProgDraw();
      const partial = !OVP.m.has('oldInd') && OVP.m.has('freshDet')
        && OVP.el.classList.contains('on') && OVP.el.firstChild.style.width === '45.0%';
      OVP.m.clear(); ovProgDraw();
      return { indAlive, indExpired, detAlive, detExpired, partial };
    })()""")
    ok(stale['indAlive'] and stale['indExpired'] and stale['detAlive'] and stale['detExpired'] and stale['partial'],
       'stale entries expire at >8 s (indeterminate) and >20 s (determinate) while fresh concurrent jobs stay active',
       stale)

    # Real 2 s background watchdog timer closes an aged entry without manual ovProgDraw()
    R("ovProg('watchdog', null, 'Abandoned job'); OVP.m.get('watchdog').at = performance.now() - 8500;")
    pg.wait_for_function(
        "()=>{const e=document.getElementById('ovp');return !!e&&!e.classList.contains('on')}",
        timeout=5000,
    )
    wd = inspect_ovp(R)
    ok(not wd['el']['on'] and wd['mapSize'] == 0,
       'the 2 s background watchdog automatically closes an un-updated stale bar on its own',
       {'on': wd['el']['on'], 'mapSize': wd['mapSize']})

    # 7. Wired caller: Export (exProg)
    R("exProg(0.25, 'Rendering audio…');")
    pg.evaluate(WAIT_FRAME)
    ex1 = inspect_ovp(R)
    R("exProg(0.85, 'Encoding WAV…');")
    pg.evaluate(WAIT_FRAME)
    ex2 = inspect_ovp(R)
    R("exProg(1, 'Done');")
    pg.evaluate(WAIT_FRAME)
    ex3 = inspect_ovp(R)
    R(CLEANUP_EXP_JS)
    pg.evaluate(WAIT_FRAME)
    ok(ex1['el']['on'] and not ex1['el']['ind'] and 'export' in ex1['keys']
       and ex1['bar']['inlineWidth'] == '25.0%' and ex1['el']['ariaNow'] == '25'
       and ex1['el']['ariaLabel'] == 'Rendering audio…'
       and ex2['el']['on'] and ex2['bar']['inlineWidth'] == '85.0%' and ex2['el']['ariaNow'] == '85'
       and ex2['el']['ariaLabel'] == 'Encoding WAV…'
       and not ex3['el']['on'] and 'export' not in ex3['keys'] and ex3['mapSize'] == 0,
       'exProg drives ovProg("export") from 25% -> 85% and clears it at p=1',
       {'ex1': (ex1['bar']['inlineWidth'], ex1['el']['ariaLabel']),
        'ex2': (ex2['bar']['inlineWidth'], ex2['el']['ariaLabel']),
        'ex3': (ex3['el']['on'], ex3['keys'])})

    # 8. Wired caller: Opening a project file (openProjectBlob)
    open_res = A(r"""
      const p0 = curP();
      const origId = p0 ? p0.id : null;
      const blob = await packProject(p0);
      const fname = 'ov_s18_probe.audiolab';
      const file = new File([blob], fname, { lastModified: Date.now() });
      const prom = openProjectBlob(file);
      const el = document.getElementById('ovp');
      const during = {
        hasOpen: OVP.m.has('open'),
        f: OVP.m.has('open') ? OVP.m.get('open').f : 'missing',
        on: !!(el && el.classList.contains('on')),
        ind: !!(el && el.classList.contains('ind')),
        ariaLabel: el ? el.getAttribute('aria-label') : null,
        ariaNow: el ? el.getAttribute('aria-valuenow') : 'missing',
      };
      await prom;
      for (let k = 0; k < 20 && OVP.m.has('open'); k++) await new Promise(r => setTimeout(r, 50));
      const opened = PJ.list.find(q => q.file === fname);
      const after = {
        opened: !!opened,
        hasOpen: OVP.m.has('open'),
        on: !!(el && el.classList.contains('on')),
        mapSize: OVP.m.size,
      };
      if (opened) closeTab(opened.id);
      if (origId && PJ.cur !== origId && PJ.list.some(q => q.id === origId)) switchProject(origId);
      return { during, after };
    """)
    pg.evaluate(WAIT_FRAME)
    dur, aft = open_res['during'], open_res['after']
    ok(dur['hasOpen'] and dur['f'] is None and dur['on'] and dur['ind']
       and dur['ariaLabel'] == 'Opening ov_s18_probe.audiolab' and dur['ariaNow'] is None
       and aft['opened'] and not aft['hasOpen'] and not aft['on'] and aft['mapSize'] == 0,
       'openProjectBlob starts ovProg("open", null, "Opening <file>") immediately and ends it when the project opens',
       open_res)

    # 9. Reduce motion: body.lkm1 (UI.lkMotion='signal') and @media (prefers-reduced-motion: reduce)
    R("UI.lkMotion = 'signal'; lkApply(); ovProg('rm1', null, 'Calm wait');")
    pg.wait_for_function(
        "()=>{const e=document.getElementById('ovp'),i=e&&e.firstElementChild;if(!e||!i)return false;"
        "const r=e.getBoundingClientRect().width,w=i.getBoundingClientRect().width;"
        "return r>0&&Math.abs(w-r)<2&&getComputedStyle(i).animationName==='none'}",
        timeout=3000,
    )
    lkm = inspect_ovp(R)
    lkm_body = J(R, "document.body.classList.contains('lkm1')")
    ok(lkm_body and lkm['el']['on'] and lkm['el']['ind']
       and (lkm['el']['transProp'] == 'none' or lkm['el']['transDur'] == '0s')
       and lkm['bar']['animName'] == 'none'
       and abs(lkm['bar']['opacity'] - 0.6) < 0.03
       and abs(lkm['bar']['rect']['w'] - lkm['el']['rect']['w']) < 2.0,
       'Signal-only motion (body.lkm1) disables transition and renders indeterminate bar still at 100% width and 0.6 opacity',
       {'lkm1': lkm_body, 'trans': (lkm['el']['transProp'], lkm['el']['transDur']),
        'anim': lkm['bar']['animName'], 'op': lkm['bar']['opacity'],
        'bw': lkm['bar']['rect']['w'], 'ew': lkm['el']['rect']['w']})

    # Restore motion, then test OS @media (prefers-reduced-motion: reduce)
    R("UI.lkMotion = window.__ovs18Save.lkMotion || 'ambient'; lkApply();")
    pg.evaluate(WAIT_FRAME)
    pg.emulate_media(reduced_motion='reduce')
    pg.wait_for_function(
        "()=>{const e=document.getElementById('ovp'),i=e&&e.firstElementChild;if(!e||!i)return false;"
        "const r=e.getBoundingClientRect().width,w=i.getBoundingClientRect().width;"
        "return r>0&&Math.abs(w-r)<2&&getComputedStyle(i).animationName==='none'}",
        timeout=3000,
    )
    prm = inspect_ovp(R)
    pg.emulate_media(reduced_motion='no-preference')
    R("ovProg('rm1', 'end');")
    pg.evaluate(WAIT_FRAME)
    ok(prm['el']['on'] and prm['el']['ind']
       and (prm['bar']['transProp'] == 'none' or prm['bar']['transDur'] == '0s')
       and prm['bar']['animName'] == 'none'
       and abs(prm['bar']['opacity'] - 0.6) < 0.03
       and abs(prm['bar']['rect']['w'] - prm['el']['rect']['w']) < 2.0,
       '@media (prefers-reduced-motion: reduce) disables #ovp i transition and holds indeterminate stripe still at 100% / 0.6 opacity',
       {'barTrans': (prm['bar']['transProp'], prm['bar']['transDur']),
        'anim': prm['bar']['animName'], 'op': prm['bar']['opacity'],
        'bw': prm['bar']['rect']['w'], 'ew': prm['el']['rect']['w']})

    # 10. Light performance mode (pmSetStop(1), body.lite) and Light theme compatibility
    R("if (typeof pmSetStop === 'function') pmSetStop(1); ovProg('lite', 0.5, 'Light mode check');")
    pg.evaluate(WAIT_FRAME)
    lite_body = J(R, "document.body.classList.contains('lite')")
    lt = inspect_ovp(R)
    R("ovProg('lite', 'end');")
    R(r"""(() => {
      const q = window.__ovs18Save;
      if (q && q.pm && typeof pmApply === 'function') {
        UI.pm = JSON.parse(JSON.stringify(q.pm));
        UI.liteMan = q.liteMan;
        pmApply();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)
    ok(lite_body and lt['el']['on'] and not lt['el']['ind']
       and (lt['el']['transProp'] == 'none' or lt['el']['transDur'] == '0s')
       and lt['el']['opacity'] > 0.99
       and lt['bar']['inlineWidth'] == '50.0%' and lt['el']['ariaNow'] == '50',
       'Light performance mode (body.lite) disables #ovp transition and still shows 50.0% progress cleanly',
       {'lite': lite_body, 'trans': (lt['el']['transProp'], lt['el']['transDur']),
        'op': lt['el']['opacity'], 'w': lt['bar']['inlineWidth']})

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__ovs18PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light');ovProg('ltm',0.65,'Light theme');")
        pg.wait_for_function(
            "()=>{const e=document.getElementById('ovp');return !!e&&parseFloat(getComputedStyle(e).opacity)>0.99}",
            timeout=3000,
        )
        ltm = inspect_ovp(R)
        R("ovProg('ltm','end');if(window.__ovs18PrevTm&&window.__ovs18PrevTm.id)lfTmPick(window.__ovs18PrevTm.id,window.__ovs18PrevTm.mode||'dark');")
        pg.evaluate(WAIT_FRAME)
        ok(ltm['el']['on'] and ltm['el']['opacity'] > 0.99
           and ltm['bar']['inlineWidth'] == '65.0%' and ltm['el']['ariaNow'] == '65'
           and ltm['bar']['bg'] == ltm['amberToken']
           and abs(ltm['el']['rect']['h'] - 2.0) < 0.6,
           'Light theme keeps #ovp visible at 2 px with its amber fill and 65.0% width',
           {'bg': ltm['bar']['bg'], 'amber': ltm['amberToken'], 'h': ltm['el']['rect']['h'], 'w': ltm['bar']['inlineWidth']})

    # Final cleanup & error check
    clear_ovp(R)
    R("if (window.__ovs18Save) { UI.lkMotion = window.__ovs18Save.lkMotion; lkApply(); }")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
