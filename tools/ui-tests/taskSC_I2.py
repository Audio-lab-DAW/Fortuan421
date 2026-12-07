#!/usr/bin/env python3
# for: v0.904 (task API-SC1; API 7 Dec: no index.html commit names API-SC1, so the gate skipped this test)
# target: task SC-I2 (knob tick rings with amber dot and fader tick scales)
"""Task SC-I2 (lane G, science look: X2 knob rings, X1 fader scales):
   - Every knob (.kn) has an 11-tick hairline ring (.scT, major every 5th) and an
     amber dot (.scD, --unit) riding outside it at the current value.
   - Turning a knob (drag) moves the dot along the ring; double-clicking resets it.
   - The device volume fader (.tvt) and fd faders carry fine scale ticks (.scS):
     -40, -24, -12, -6, 0 (long), +6 dB for volume/master specs, quarter steps otherwise.
   - Settings > Appearance > Density and motion > "Scales and rings on controls"
     (#scRingsChk, UI.scRings) hides knob rings/dots and fader ticks without hiding
     the Shortcuts page's search bar (label.scS), and restores them when re-enabled.
   python3 tools/ui-tests/taskSC_I2.py [index.html] [out dir]"""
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
        if (m.type == 'error' and 'fetching the script' not in m.text and 'icons.json' not in m.text and 'Failed to load resource' not in m.text) or (  # for: task API (7 Dec): 'Failed to load resource' = the test's own 404s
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

KNOB_AUDIT_JS = r"""(()=>{
  const probe = document.createElement('span');
  probe.style.color = 'var(--unit, #ffb547)';
  document.body.appendChild(probe);
  const unitRgb = getComputedStyle(probe).color;
  probe.remove();
  const kns = [...document.querySelectorAll('#fxin .kn')];
  const bad = [];
  const sample = [];
  for (const el of kns) {
    const id = el.dataset.c || '';
    const C = CT.get(id);
    const svg = el.querySelector('svg');
    const scT = el.querySelector('path.scT');
    const scD = el.querySelector('circle.scD');
    if (!C || !svg || !scT || !scD) {
      bad.push({ id, why: 'missing-el', hasC: !!C, hasSvg: !!svg, hasT: !!scT, hasD: !!scD });
      continue;
    }
    const svCs = getComputedStyle(svg), tCs = getComputedStyle(scT), dCs = getComputedStyle(scD);
    const n = C.spec.n(C.get());
    const [ex, ey] = kp(-135 + 270 * n, 16.3);
    const cx = parseFloat(scD.getAttribute('cx')), cy = parseFloat(scD.getAttribute('cy'));
    const err = Math.hypot(cx - ex, cy - ey);
    const item = {
      id,
      overflow: svCs.overflow,
      dMatch: scT.getAttribute('d') === SCR_T,
      tDisp: tCs.display,
      tFill: tCs.fill,
      tStroke: tCs.stroke,
      tVec: tCs.vectorEffect,
      dDisp: dCs.display,
      dFill: dCs.fill,
      r: scD.getAttribute('r'),
      err: +err.toFixed(4),
      cx, cy
    };
    if (sample.length < 3) sample.push(item);
    if (
      item.overflow !== 'visible' || !item.dMatch || item.tDisp === 'none' || item.dDisp === 'none'
      || item.tFill !== 'none' || !item.tStroke || item.tStroke === 'none'
      || item.tVec !== 'non-scaling-stroke' || item.dFill !== unitRgb
      || item.r !== '1.15' || !(err < 0.03) || cx < 0 || cy < 0
    ) {
      bad.push(item);
    }
  }
  return { count: kns.length, unitRgb, badCount: bad.length, bad: bad.slice(0, 4), sample };
})()"""

FADER_AUDIT_JS = r"""(()=>{
  const tv = document.querySelector('#fxin .tdev .tvf[data-c="fx:vol"] .tvt');
  if (!tv) return { ok: false, why: 'no-tvt' };
  const scS = tv.querySelector(':scope > .scS');
  if (!scS) return { ok: false, why: 'no-scS' };
  const cs = getComputedStyle(scS);
  const ticks = [...scS.querySelectorAll('b')].map(b => ({
    L: b.classList.contains('L'),
    bottom: b.style.bottom,
    bottomPct: parseFloat(b.style.bottom),
    w: parseFloat(getComputedStyle(b).width),
    borderTop: getComputedStyle(b).borderTopWidth
  }));
  const expected = [-40, -24, -12, -6, 0, 6].map(d => ({
    L: d === 0,
    bottomPct: +(dbN(d) * 100).toFixed(2)
  }));
  return {
    ok: true,
    display: cs.display,
    position: cs.position,
    pointerEvents: cs.pointerEvents,
    bg: cs.backgroundColor,
    borderTop: cs.borderTopWidth,
    ticks,
    expected
  };
})()"""

TARGET_KNOB_JS = r"""(()=>{
  const el = document.querySelector('#fxin .kn[data-c="' + window.__sci2Kid + '"]');
  if (!el) return null;
  const C = CT.get(el.dataset.c);
  const d = el.querySelector('circle.scD');
  const svg = el.querySelector('svg');
  const r = (svg || el).getBoundingClientRect();
  const cx = r.left + r.width * 0.5, cy = r.top + r.height * 0.5;
  const hit = document.elementFromPoint(cx, cy);
  const n = C.spec.n(C.get());
  const [ex, ey] = kp(-135 + 270 * n, 16.3);
  return {
    id: el.dataset.c,
    x: cx,
    y: cy,
    inView: r.width >= 20 && r.height >= 20 && r.left >= 0 && r.right <= window.innerWidth && r.top >= 0 && r.bottom <= window.innerHeight,
    hitsSelf: !!(hit && el.contains(hit)),
    val: C.get(),
    def: C.spec.d,
    n,
    dotX: parseFloat(d.getAttribute('cx')),
    dotY: parseFloat(d.getAttribute('cy')),
    expX: ex,
    expY: ey
  };
})()"""

VIS_STATE_JS = r"""(()=>{
  const kns = [...document.querySelectorAll('#fxin .kn')];
  const tVis = kns.filter(k => getComputedStyle(k.querySelector('.scT')).display !== 'none').length;
  const dVis = kns.filter(k => getComputedStyle(k.querySelector('.scD')).display !== 'none').length;
  const tvS = document.querySelector('#fxin .tdev .tvt > .scS');
  const tvDisp = tvS ? getComputedStyle(tvS).display : null;
  return {
    totalKnobs: kns.length,
    tVis,
    dVis,
    tvDisp,
    offClass: document.documentElement.classList.contains('scRingsOff'),
    uiVal: UI.scRings
  };
})()"""

with sync_playwright() as p:
    b, pg, logs, R = boot(p)

    # 1. Default state and SC-I2 geometry / scale-mark helpers
    init_st = J(R, r"""(()=>{
      const segs = [...SCR_T.matchAll(/M([\d.-]+) ([\d.-]+)L([\d.-]+) ([\d.-]+)/g)].map(m => {
        const x1 = +m[1], y1 = +m[2], x2 = +m[3], y2 = +m[4];
        return +Math.hypot(x2 - x1, y2 - y1).toFixed(2);
      });
      const mv = scrMarks(SPEC_VOL);
      const mm = scrMarks(SPEC_MASTER);
      const ml = scrMarks(specD([0, 100, 50, '%']));
      return {
        uiVal: UI.scRings,
        offClass: document.documentElement.classList.contains('scRingsOff'),
        segCount: segs.length,
        segs,
        mvLen: mv.length,
        mvLongIdx: mv.findIndex(x => x[1] === 1),
        mvZero: mv[4] ? +mv[4][0].toFixed(4) : null,
        mmSame: JSON.stringify(mv) === JSON.stringify(mm),
        ml
      };
    })()""")
    ok(init_st.get('uiVal') is not False and not init_st['offClass'],
       'default state: UI.scRings is on and html has no scRingsOff class', init_st)
    expected_lens = [2.0 if i % 5 == 0 else 1.2 for i in range(11)]
    ok(init_st['segCount'] == 11 and all(abs(a - e) < 0.03 for a, e in zip(init_st['segs'], expected_lens)),
       'SCR_T has 11 tick hairlines (major every 5th at -135/0/+135 deg)', init_st['segs'])
    ok(init_st['mvLen'] == 6 and init_st['mvLongIdx'] == 4 and abs(init_st['mvZero'] - 0.82) < 1e-4
       and init_st['mmSame'] and init_st['ml'] == [[0, 1], [0.25, 0], [0.5, 1], [0.75, 0], [1, 1]],
       'scrMarks produces 6 dB marks (0 dB long) for volume/master and 5 quarter marks otherwise',
       {k: init_st[k] for k in ('mvLen', 'mvLongIdx', 'mvZero', 'mmSame', 'ml')})

    # 2. Ensure a track with a visible filter device (freq + q knobs) is selected in #fxin
    setup = J(R, r"""(()=>{
      if (UI.fxHide) { UI.fxHide = false; if (typeof applyOrder === 'function') applyOrder(); }
      const t = S.tracks[0];
      const f = mkFx('filter');
      f.kOpen = true;
      t.fx.unshift(f);
      selectTrack(t.id);
      const fx = document.getElementById('fxin');
      if (fx) fx.scrollLeft = 0;
      window.__sci2Fid = f.id;
      window.__sci2Kid = 'fx:' + f.id + ':freq';
      return { tid: t.id, fid: f.id, kid: window.__sci2Kid };
    })()""")
    pg.evaluate(WAIT_FRAME)

    # 3. Audit all knobs in #fxin: tick ring, amber dot colour, overflow:visible, exact value angle
    ka = J(R, KNOB_AUDIT_JS)
    ok(ka['count'] >= 2 and ka['badCount'] == 0,
       'every knob in #fxin shows 11-tick ring (.scT) and amber dot (.scD) at its value', ka)

    # 4. Turn the filter frequency knob by dragging: dot follows the value; double-click resets it
    k0 = J(R, TARGET_KNOB_JS)
    ok(k0 is not None and k0['inView'] and k0['hitsSelf'],
       'target filter knob is visible and directly clickable', k0)

    dy = 64 if k0['n'] > 0.5 else -64
    pg.mouse.move(k0['x'], k0['y'])
    pg.mouse.down()
    pg.mouse.move(k0['x'], k0['y'] + dy, steps=8)
    pg.mouse.up()
    pg.evaluate(WAIT_FRAME)
    k1 = J(R, TARGET_KNOB_JS)
    dot_move = math.hypot(k1['dotX'] - k0['dotX'], k1['dotY'] - k0['dotY'])
    dot_err1 = math.hypot(k1['dotX'] - k1['expX'], k1['dotY'] - k1['expY'])
    ok(abs(k1['n'] - k0['n']) > 0.15 and dot_move > 3.0 and dot_err1 < 0.03,
       'turning a knob moves its amber dot accurately along the ring',
       {'n0': round(k0['n'], 3), 'n1': round(k1['n'], 3), 'move': round(dot_move, 2), 'err': round(dot_err1, 4)})

    pg.mouse.dblclick(k1['x'], k1['y'])
    pg.evaluate(WAIT_FRAME)
    k2 = J(R, TARGET_KNOB_JS)
    dot_err2 = math.hypot(k2['dotX'] - k2['expX'], k2['dotY'] - k2['expY'])
    ok(abs(k2['val'] - k2['def']) < 1e-4 and dot_err2 < 0.03,
       'double-clicking the knob resets the value and moves the amber dot back to default',
       {'val': k2['val'], 'def': k2['def'], 'err': round(dot_err2, 4)})

    # 5. Audit device volume fader (.tvt .scS) and ctl('fd', ...) scale ticks
    fa = J(R, FADER_AUDIT_JS)
    ticks_match = (
        fa.get('ok')
        and len(fa['ticks']) == 6
        and all(
            t['L'] == e['L']
            and isinstance(t['bottom'], str) and t['bottom'].endswith('%')
            and abs(t['bottomPct'] - e['bottomPct']) < 0.05
            and abs(t['w'] - (5.0 if e['L'] else 3.0)) < 0.2
            and t['borderTop'] != '0px'
            for t, e in zip(fa['ticks'], fa['expected'])
        )
    )
    ok(ticks_match, 'device volume fader (.tvt) shows 6 dB ticks (-40..-6, long 0 dB, +6)', fa)
    ok(fa.get('ok') and fa['display'] != 'none' and fa['position'] == 'absolute'
       and fa['pointerEvents'] == 'none' and fa['bg'] == 'rgba(0, 0, 0, 0)' and fa['borderTop'] == '0px',
       'fader tick holder (.tvt .scS) is transparent and pointer-events:none (no Shortcuts search-box leak)',
       {k: fa.get(k) for k in ('display', 'position', 'pointerEvents', 'bg', 'borderTop')})

    fd_chk = J(R, r"""(()=>{
      const h1 = ctl('fd', '__sci2_fd_vol', 'Vol', SPEC_VOL, ()=>1, ()=>{});
      const h2 = ctl('fd', '__sci2_fd_lin', 'Amt', specD([0, 100, 50, '%']), ()=>50, ()=>{});
      CT.delete('__sci2_fd_vol'); CT.delete('__sci2_fd_lin');
      const parse = html => {
        const d = document.createElement('div'); d.innerHTML = html;
        const bs = [...d.querySelectorAll('.fd .scS b')];
        return { n: bs.length, longs: bs.map((b, i) => b.classList.contains('L') ? i : -1).filter(i => i >= 0) };
      };
      return { vol: parse(h1), lin: parse(h2) };
    })()""")
    ok(fd_chk['vol'] == {'n': 6, 'longs': [4]} and fd_chk['lin'] == {'n': 5, 'longs': [0, 2, 4]},
       'ctl("fd") emits 6 dB scale ticks (0 dB long) for volume and 5 quarter ticks for other specs', fd_chk)

    # 6. Settings > Appearance > Density and motion > "Scales and rings on controls"
    reg = J(R, r"""(()=>{
      const r = STX.get('rings');
      return r ? { id: r.id, l: r.l, k: r.k, c: r.c, d: r.d, b: r.b } : null;
    })()""")
    ok(reg == {'id': 'rings', 'l': 'Scales and rings on controls', 'k': 'UI.scRings', 'c': '#scRingsChk', 'd': True, 'b': 'Density and motion'},
       'Settings table (STX) registers "Scales and rings on controls" in Density and motion', reg)

    R("openSettings('appearance')")
    pg.wait_for_selector('#scRingsChk', state='visible', timeout=8000)
    chk_info = J(R, r"""(()=>{
      const c = document.getElementById('scRingsChk');
      const sec = c && c.closest('section[data-page]');
      return {
        checked: !!(c && c.checked),
        page: sec ? sec.dataset.page : null,
        rowText: c && c.closest('.row') ? c.closest('.row').textContent.trim() : ''
      };
    })()""")
    ok(chk_info['checked'] and chk_info['page'] in ('appearance', 'colors') and 'Scales and rings on controls' in chk_info['rowText'],
       'Settings > Appearance shows "Scales and rings on controls" checked by default', chk_info)

    # Switch OFF via the real Settings checkbox
    pg.locator('#scRingsChk').scroll_into_view_if_needed()
    pg.locator('#scRingsChk').uncheck()
    pg.evaluate(WAIT_FRAME)
    try:
        pg.wait_for_function(
            "()=>JSON.parse(localStorage.getItem('audiolab-ui')||'{}').scRings===false",
            timeout=2000,
        )
    except Exception:
        pass

    off_st = J(R, VIS_STATE_JS)
    saved_off = J(R, "JSON.parse(localStorage.getItem('audiolab-ui') || '{}').scRings")
    ok(off_st['uiVal'] is False and off_st['offClass'] and saved_off is False,
       'unchecking #scRingsChk sets UI.scRings=false, adds scRingsOff, and saves to localStorage',
       {'off_st': off_st, 'saved': saved_off})
    ok(off_st['totalKnobs'] >= 2 and off_st['tVis'] == 0 and off_st['dVis'] == 0,
       'turning "Scales and rings on controls" off hides all knob rings (.scT) and dots (.scD)', off_st)
    ok(off_st['tvDisp'] == 'none',
       'turning "Scales and rings on controls" off hides device volume fader ticks (.tvt .scS)', off_st)

    # Verify scRingsOff does NOT hide the Shortcuts page search box (label.scS)
    R("openSettings('keys')")
    pg.evaluate(WAIT_FRAME)
    sc_search = J(R, r"""(()=>{
      const q = document.getElementById('scQ');
      const lbl = q && q.closest('label.scS');
      if (!lbl) return { found: false };
      const cs = getComputedStyle(lbl), r = lbl.getBoundingClientRect();
      return { found: true, display: cs.display, w: Math.round(r.width), h: Math.round(r.height) };
    })()""")
    ok(sc_search.get('found') and sc_search['display'] != 'none' and sc_search['h'] > 20,
       'with "Scales and rings on controls" off, Settings > Shortcuts search box (label.scS) stays visible', sc_search)

    # Switch back ON via the real Settings checkbox
    R("openSettings('appearance')")
    pg.wait_for_selector('#scRingsChk', state='visible', timeout=8000)
    pg.locator('#scRingsChk').scroll_into_view_if_needed()
    pg.locator('#scRingsChk').check()
    R("closeSet()")
    pg.wait_for_function("()=>document.getElementById('set').hidden", timeout=5000)
    pg.evaluate(WAIT_FRAME)

    on_st = J(R, VIS_STATE_JS)
    ok(on_st['uiVal'] is True and not on_st['offClass']
       and on_st['tVis'] == on_st['totalKnobs'] and on_st['dVis'] == on_st['totalKnobs']
       and on_st['tvDisp'] != 'none',
       're-checking #scRingsChk restores all knob rings, dots, and fader ticks', on_st)

    # 7. Light performance mode (body.lite) and Light theme keep static rings and ticks visible
    R("document.body.classList.add('lite')")
    pg.evaluate(WAIT_FRAME)
    lite_st = J(R, VIS_STATE_JS)
    ok(lite_st['tVis'] == lite_st['totalKnobs'] and lite_st['dVis'] == lite_st['totalKnobs']
       and lite_st['tvDisp'] != 'none',
       'Light performance mode (body.lite) keeps static knob rings, dots, and fader ticks visible', lite_st)
    R("document.body.classList.remove('lite')")

    has_light_tm = J(R, "typeof TM_HOOKS==='object'&&typeof lfTmPick==='function'&&!!TM_HOOKS.list().find(x=>x.modes.includes('light'))")
    if has_light_tm:
        R("window.__sci2PrevTm={id:TM_HOOKS.id(),mode:TM_HOOKS.mode()};lfTmPick(TM_HOOKS.list().find(x=>x.modes.includes('light')).id,'light')")
        pg.evaluate(WAIT_FRAME)
        ka_l = J(R, KNOB_AUDIT_JS)
        fa_l = J(R, FADER_AUDIT_JS)
        ok(ka_l['count'] >= 2 and ka_l['badCount'] == 0 and fa_l.get('ok') and fa_l['display'] != 'none',
           'Light theme keeps knob rings, --unit dots, and fader ticks visible and styled',
           {'knobsBad': ka_l['badCount'], 'unitRgb': ka_l['unitRgb'], 'tvDisp': fa_l.get('display')})
        R("if(window.__sci2PrevTm&&window.__sci2PrevTm.id)lfTmPick(window.__sci2PrevTm.id,window.__sci2PrevTm.mode||'dark')")
        pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:3])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
