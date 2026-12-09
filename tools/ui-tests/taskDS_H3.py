#!/usr/bin/env python3
# for: task GEM-26
# target: task DS H3 (lane A, heavy list H3 — device tabs placement: free-floating tabs only against the arrangement, own 25 px bar when Transport/Map/other panel sits between or devices are outside the docks, hide eye #lfEye, v0.395)
"""Task DS H3 (lane A, heavy list H3 — device tabs placement):
   - Presence of DS H3 helpers & DOM:
     * dsTabMode, applyLayout, #fx, #fxTitle, #dockT, #dockB, #topOut, #botOut, #tr, #mapw, #lfEye.
   - Normal layout ['arr', 'fx', 'tr', 'map'] (bottom devices directly against arrangement):
     * body.fx-top===false, body.dstabbar===false, #fx in #dockB.
     * #fx has no 25 px tab-bar margin; #fxTitle floats free over #main with transparent background
       (alpha===0), box-shadow:none, border-radius:0px, positioned above #fx.
   - Transport between Tracks and Devices ['arr', 'tr', 'fx', 'map']:
     * body.fx-top===false, body.dstabbar===true, #fx in #dockB after #tr.
     * #fx gets margin-top:25px; #fxTitle gets its own 25 px bar (non-transparent surface background,
       translate:none, left:0px, right:0px, top border-radius 10px, bottom 0px, box-shadow!==none,
       align-items:center, .fxmst margin-bottom:0px).
     * Geometry: #fxTitle sits cleanly under #tr and directly above #fx with zero overlap on #tr.
   - Map between Tracks and Devices ['arr', 'map', 'fx', 'tr'] (UI.mapOff=false):
     * #fx moves to #botOut (outside #dockB) -> body.dstabbar===true, #fx margin-top:25px,
       #fxTitle gets its own bar below #mapw with zero overlap on #mapw.
   - Devices at top directly against arrangement:
     * ['fx', 'arr', 'tr', 'map'] and ['tr', 'fx', 'arr', 'map']:
       body.fx-top===true, body.dstabbar===false, #fx in #dockT.
       #fxTitle floats free below #fx over #main with transparent background and no 25 px bottom margin.
   - Transport between top Devices and Tracks ['fx', 'tr', 'arr', 'map']:
     * body.fx-top===true, body.dstabbar===true, #fx in #dockT before #tr.
     * #fx gets margin-top:0px and margin-bottom:25px; #fxTitle sits below #fx and above #tr
       with zero overlap on #tr, non-transparent surface background, translate:none,
       bottom border-radius 10px, top 0px.
   - Map between top Devices and Tracks ['fx', 'map', 'arr', 'tr'] (UI.mapOff=false):
     * #fx moves to #topOut (outside #dockT) -> body.fx-top===true, body.dstabbar===true,
       #fx margin-bottom:25px, #fxTitle gets its own bar between #fx and #mapw with zero overlap on #mapw.
   - MutationObserver & ignored siblings:
     * In ['arr', 'tr', 'fx', 'map'], hiding #tr (tr.hidden=true) automatically drops body.dstabbar to false;
       unhiding #tr automatically restores body.dstabbar to true (without calling applyLayout).
     * In normal layout ['arr', 'fx', 'tr', 'map'], #pr in #dockB before #fx is ignored so body.dstabbar stays false.
   - Collapsed (#fx.collapsed) and Popped-out (#fx.popped) while body.dstabbar===true:
     * Collapsing #fx drops the 25 px bar margin and hides #fxTitle (no stray 25 px gap).
     * Popping #fx out hides #fx in the dock without leaving a 25 px bar gap.
   - Hide eye (#lfEye) next to Master in #fxTitle:
     * Sits directly after .fxmst; clicking it hides .fxsw and .fxmst (UI.tabsOff=true, #fxTitle.lftabsoff,
       aria-pressed="true") while keeping #lfEye visible; clicking again restores the tabs.
   - 90% interface scale, Light performance mode, Light theme (tm-light), and zero console/page errors.
   python3 tools/ui-tests/taskDS_H3.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function dsTabMode(' not in SRC or 'dstabbar' not in SRC:
    print('DS H3 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = ["--autoplay-policy=no-user-gesture-required", "--use-angle=swiftshader", "--enable-unsafe-swiftshader"]
INIT = (
    "if(!sessionStorage.getItem('dsh3i')){"
    "sessionStorage.setItem('dsh3i','1');"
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
    return b, pg, R, logs


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


MEAS_JS = r"""(() => {
  const B = document.body;
  const fx = document.getElementById('fx');
  const title = document.getElementById('fxTitle');
  const tr = document.getElementById('tr');
  const mapw = document.getElementById('mapw');
  const main = document.getElementById('main');
  const mst = title ? title.querySelector(':scope > .fxmst') : null;
  const sw = title ? title.querySelector(':scope > .fxsw') : null;
  const eye = document.getElementById('lfEye');
  const hideBtn = document.getElementById('fxHide');
  const rect = el => {
    if (!el) return null;
    const r = el.getBoundingClientRect();
    return {
      left: +r.left.toFixed(1),
      top: +r.top.toFixed(1),
      right: +r.right.toFixed(1),
      bottom: +r.bottom.toFixed(1),
      w: +r.width.toFixed(1),
      h: +r.height.toFixed(1),
    };
  };
  const parseAlpha = bg => {
    if (!bg || bg === 'transparent' || bg === 'none') return 0;
    const m = bg.match(/rgba?\(([^)]+)\)/);
    if (!m) return 1;
    const parts = m[1].split(/[,\s/]+/).filter(Boolean);
    return parts.length >= 4 ? parseFloat(parts[3]) : 1;
  };
  const fcs = fx ? getComputedStyle(fx) : null;
  const tcs = title ? getComputedStyle(title) : null;
  const mcs = mst ? getComputedStyle(mst) : null;
  const z = ZOOM || 1;
  return {
    order: Array.isArray(UI.order) ? UI.order.slice() : [],
    dstabbar: B.classList.contains('dstabbar'),
    fxTop: B.classList.contains('fx-top'),
    mapTop: B.classList.contains('map-top'),
    nomap: B.classList.contains('nomap'),
    lite: B.classList.contains('lite'),
    isLight: document.documentElement.classList.contains('tm-light'),
    zoom: z,
    fxParent: fx && fx.parentElement ? fx.parentElement.id : '',
    trParent: tr && tr.parentElement ? tr.parentElement.id : '',
    mapParent: mapw && mapw.parentElement ? mapw.parentElement.id : '',
    fxCollapsed: !!(fx && fx.classList.contains('collapsed')),
    fxPopped: !!(fx && fx.classList.contains('popped')),
    fxDsh: !!(fx && fx.classList.contains('dsh')),
    fxMarginTop: fcs ? parseFloat(fcs.marginTop) || 0 : 0,
    fxMarginBottom: fcs ? parseFloat(fcs.marginBottom) || 0 : 0,
    fxDisplay: fcs ? fcs.display : '',
    tDisplay: tcs ? tcs.display : '',
    tBg: tcs ? tcs.backgroundColor : '',
    tAlpha: tcs ? parseAlpha(tcs.backgroundColor) : 0,
    tTranslate: tcs ? tcs.translate : '',
    tLeft: tcs ? tcs.left : '',
    tRight: tcs ? tcs.right : '',
    tAlign: tcs ? tcs.alignItems : '',
    tShadow: tcs ? tcs.boxShadow : '',
    tRadii: tcs ? [
      parseFloat(tcs.borderTopLeftRadius) || 0,
      parseFloat(tcs.borderTopRightRadius) || 0,
      parseFloat(tcs.borderBottomRightRadius) || 0,
      parseFloat(tcs.borderBottomLeftRadius) || 0,
    ] : [0, 0, 0, 0],
    mstMarginBottom: mcs ? parseFloat(mcs.marginBottom) || 0 : 0,
    fxR: rect(fx),
    titleR: rect(title),
    trR: rect(tr),
    mapR: rect(mapw),
    mainR: rect(main),
    hideR: rect(hideBtn),
    eyePresent: !!eye,
    eyeAfterMst: !!(mst && eye && mst.nextElementSibling === eye),
    tabsOff: !!UI.tabsOff,
    lftabsoff: !!(title && title.classList.contains('lftabsoff')),
    eyePressed: eye ? eye.getAttribute('aria-pressed') : null,
    eyeW: eye ? eye.offsetWidth : 0,
    swDisp: sw ? getComputedStyle(sw).display : '',
    mstDisp: mst ? getComputedStyle(mst).display : '',
  };
})()"""


def set_order(R, pg, order, map_off=False):
    R(
        f"UI.order = {json.dumps(order)}; "
        f"UI.mapOff = {'true' if map_off else 'false'}; "
        f"UI.cfMapHide = false; "
        f"if (typeof cfMapApply === 'function') cfMapApply(); "
        f"applyLayout(); renderMini(); 0"
    )
    pg.wait_for_timeout(120)
    pg.evaluate(WAIT_FRAME)


with sync_playwright() as p:
    b, pg, R, logs = boot(p)
    try:
        print('version', R("VERSION"))

        # Save baseline UI state and normalize to clean docked, visible devices + visible map
        R(r"""(() => {
          window.__dsh3Save = {
            order: Array.isArray(UI.order) ? UI.order.slice() : ['arr', 'fx', 'tr', 'map'],
            mapOff: !!UI.mapOff,
            cfMapHide: !!UI.cfMapHide,
            fxHide: !!UI.fxHide,
            devPop: !!UI.devPop,
            tabsOff: !!UI.tabsOff,
            scale: UI.scale,
            pm: UI.pm && typeof UI.pm === 'object' ? Object.assign({}, UI.pm) : UI.pm,
            liteMan: UI.liteMan,
          };
          if (UI.devPop) devPop(false);
          if (UI.fxHide) devHide(false);
          if (UI.tabsOff) {
            const eye = document.getElementById('lfEye');
            if (eye) eye.click();
          }
          UI.cfMapHide = false;
          if (typeof cfMapApply === 'function') cfMapApply();
          UI.scale = 100;
          applyScale();
          UI.order = ['arr', 'fx', 'tr', 'map'];
          UI.mapOff = false;
          applyLayout();
          saveUI();
          return 0;
        })()""")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)

        # =====================================================================
        # 1. Presence of DS H3 helpers & DOM elements
        # =====================================================================
        pres = J(R, r"""({
          dsTabMode: typeof dsTabMode,
          applyLayout: typeof applyLayout,
          fx: !!document.getElementById('fx'),
          fxTitle: !!document.getElementById('fxTitle'),
          dockT: !!document.getElementById('dockT'),
          dockB: !!document.getElementById('dockB'),
          topOut: !!document.getElementById('topOut'),
          botOut: !!document.getElementById('botOut'),
          tr: !!document.getElementById('tr'),
          mapw: !!document.getElementById('mapw'),
          lfEye: !!document.getElementById('lfEye'),
        })""")
        ok(pres['dsTabMode'] == 'function' and pres['applyLayout'] == 'function'
           and all(pres[k] is True for k in ('fx', 'fxTitle', 'dockT', 'dockB', 'topOut', 'botOut', 'tr', 'mapw', 'lfEye')),
           'DS H3 helper functions (dsTabMode, applyLayout) and layout dock/tab elements exist',
           pres)

        # =====================================================================
        # 2. Normal layout ['arr', 'fx', 'tr', 'map']: free-floating tabs over arrangement
        # =====================================================================
        set_order(R, pg, ['arr', 'fx', 'tr', 'map'], map_off=False)
        st_norm = J(R, MEAS_JS)
        ok(not st_norm['dstabbar'] and not st_norm['fxTop']
           and st_norm['fxParent'] == 'dockB'
           and st_norm['fxMarginTop'] == 0 and st_norm['fxMarginBottom'] <= 0
           and st_norm['tAlpha'] == 0
           and st_norm['tShadow'] == 'none'
           and st_norm['tRadii'] == [0, 0, 0, 0]
           and st_norm['titleR']['top'] < st_norm['fxR']['top'] - 15
           and st_norm['titleR']['top'] >= st_norm['mainR']['top']
           and st_norm['titleR']['bottom'] <= st_norm['mainR']['bottom'],
           'normal layout [arr, fx, tr, map]: tabs float free above #fx over arrangement with no bar',
           {k: st_norm[k] for k in ('dstabbar', 'fxTop', 'fxParent', 'fxMarginTop', 'tAlpha', 'tShadow', 'tRadii', 'titleR', 'fxR')})

        # =====================================================================
        # 3. Transport between Tracks and Devices ['arr', 'tr', 'fx', 'map']: own 25 px bar under transport
        # =====================================================================
        set_order(R, pg, ['arr', 'tr', 'fx', 'map'], map_off=False)
        st_tr_bot = J(R, MEAS_JS)
        ok(st_tr_bot['dstabbar'] and not st_tr_bot['fxTop']
           and st_tr_bot['fxParent'] == 'dockB'
           and abs(st_tr_bot['fxMarginTop'] - 25) <= 0.5
           and st_tr_bot['tAlpha'] > 0.5
           and st_tr_bot['tTranslate'] == 'none'
           and st_tr_bot['tLeft'] == '0px' and st_tr_bot['tRight'] == '0px'
           and st_tr_bot['tAlign'] == 'center'
           and st_tr_bot['tShadow'] != 'none'
           and st_tr_bot['tRadii'] == [10, 10, 0, 0]
           and st_tr_bot['mstMarginBottom'] <= 0.5
           and abs(st_tr_bot['titleR']['h'] - 25) <= 2
           and st_tr_bot['titleR']['top'] >= st_tr_bot['trR']['bottom'] - 1.5
           and abs(st_tr_bot['titleR']['bottom'] - st_tr_bot['fxR']['top']) <= 2,
           'layout [arr, tr, fx, map]: tabs get their own 25 px bar cleanly under Transport with zero overlap',
           {'dstabbar': st_tr_bot['dstabbar'], 'mTop': st_tr_bot['fxMarginTop'], 'tBg': st_tr_bot['tBg'],
            'tRadii': st_tr_bot['tRadii'], 'tTr': st_tr_bot['tTranslate'], 'trR': st_tr_bot['trR'],
            'titleR': st_tr_bot['titleR'], 'fxR': st_tr_bot['fxR']})

        # =====================================================================
        # 4. Map between Tracks and Devices ['arr', 'map', 'fx', 'tr']: devices in #botOut -> own 25 px bar
        # =====================================================================
        set_order(R, pg, ['arr', 'map', 'fx', 'tr'], map_off=False)
        st_map_bot = J(R, MEAS_JS)
        ok(st_map_bot['dstabbar'] and not st_map_bot['fxTop']
           and st_map_bot['fxParent'] == 'botOut'
           and abs(st_map_bot['fxMarginTop'] - 25) <= 0.5
           and st_map_bot['tAlpha'] > 0.5
           and st_map_bot['tTranslate'] == 'none'
           and st_map_bot['tRadii'] == [10, 10, 0, 0]
           and st_map_bot['mapR']['h'] > 10
           and st_map_bot['titleR']['top'] >= st_map_bot['mapR']['bottom'] - 1.5
           and abs(st_map_bot['titleR']['bottom'] - st_map_bot['fxR']['top']) <= 2,
           'layout [arr, map, fx, tr]: devices outside #dockB (#botOut) get their own 25 px tab bar below Map',
           {'dstabbar': st_map_bot['dstabbar'], 'fxParent': st_map_bot['fxParent'], 'mTop': st_map_bot['fxMarginTop'],
            'mapR': st_map_bot['mapR'], 'titleR': st_map_bot['titleR'], 'fxR': st_map_bot['fxR']})

        # =====================================================================
        # 5. Devices at top directly against arrangement: ['fx', 'arr', 'tr', 'map'] and ['tr', 'fx', 'arr', 'map']
        # =====================================================================
        set_order(R, pg, ['fx', 'arr', 'tr', 'map'], map_off=False)
        st_top_free = J(R, MEAS_JS)
        ok(st_top_free['fxTop'] and not st_top_free['dstabbar']
           and st_top_free['fxParent'] == 'dockT'
           and st_top_free['fxMarginTop'] == 0 and st_top_free['fxMarginBottom'] <= 0
           and st_top_free['tAlpha'] == 0
           and st_top_free['tShadow'] == 'none'
           and st_top_free['tRadii'] == [0, 0, 0, 0]
           and st_top_free['titleR']['top'] >= st_top_free['fxR']['bottom'] - 2
           and st_top_free['titleR']['bottom'] <= st_top_free['mainR']['bottom'],
           'layout [fx, arr, tr, map]: top devices directly against arrangement keep tabs floating free below #fx',
           {'fxTop': st_top_free['fxTop'], 'dstabbar': st_top_free['dstabbar'], 'fxParent': st_top_free['fxParent'],
            'mBot': st_top_free['fxMarginBottom'], 'tAlpha': st_top_free['tAlpha'],
            'fxR': st_top_free['fxR'], 'titleR': st_top_free['titleR']})

        # Transport ABOVE top devices is NOT between devices and arrangement -> tabs still float free
        set_order(R, pg, ['tr', 'fx', 'arr', 'map'], map_off=False)
        st_tr_above_top = J(R, MEAS_JS)
        ok(st_tr_above_top['fxTop'] and not st_tr_above_top['dstabbar']
           and st_tr_above_top['fxParent'] == 'dockT'
           and st_tr_above_top['tAlpha'] == 0
           and st_tr_above_top['fxMarginBottom'] <= 0
           and st_tr_above_top['titleR']['top'] >= st_tr_above_top['fxR']['bottom'] - 2,
           'layout [tr, fx, arr, map]: Transport above top devices does not sit between devices and tracks -> tabs stay free',
           {'fxTop': st_tr_above_top['fxTop'], 'dstabbar': st_tr_above_top['dstabbar'],
            'tAlpha': st_tr_above_top['tAlpha'], 'mBot': st_tr_above_top['fxMarginBottom']})

        # =====================================================================
        # 6. Transport between top Devices and Tracks ['fx', 'tr', 'arr', 'map']: own 25 px bar below #fx, above #tr
        # =====================================================================
        set_order(R, pg, ['fx', 'tr', 'arr', 'map'], map_off=False)
        st_tr_top = J(R, MEAS_JS)
        ok(st_tr_top['fxTop'] and st_tr_top['dstabbar']
           and st_tr_top['fxParent'] == 'dockT'
           and st_tr_top['fxMarginTop'] == 0
           and abs(st_tr_top['fxMarginBottom'] - 25) <= 0.5
           and st_tr_top['tAlpha'] > 0.5
           and st_tr_top['tTranslate'] == 'none'
           and st_tr_top['tLeft'] == '0px' and st_tr_top['tRight'] == '0px'
           and st_tr_top['tShadow'] != 'none'
           and st_tr_top['tRadii'] == [0, 0, 10, 10]
           and abs(st_tr_top['titleR']['h'] - 25) <= 2
           and abs(st_tr_top['titleR']['top'] - st_tr_top['fxR']['bottom']) <= 2
           and st_tr_top['titleR']['bottom'] <= st_tr_top['trR']['top'] + 1.5,
           'layout [fx, tr, arr, map]: top devices with Transport between get their own 25 px bar above Transport (bottom radius 10 px)',
           {'fxTop': st_tr_top['fxTop'], 'dstabbar': st_tr_top['dstabbar'], 'mBot': st_tr_top['fxMarginBottom'],
            'tRadii': st_tr_top['tRadii'], 'fxR': st_tr_top['fxR'], 'titleR': st_tr_top['titleR'], 'trR': st_tr_top['trR']})

        # =====================================================================
        # 7. Map between top Devices and Tracks ['fx', 'map', 'arr', 'tr']: devices in #topOut -> own 25 px bar
        # =====================================================================
        set_order(R, pg, ['fx', 'map', 'arr', 'tr'], map_off=False)
        st_map_top = J(R, MEAS_JS)
        ok(st_map_top['fxTop'] and st_map_top['dstabbar']
           and st_map_top['fxParent'] == 'topOut'
           and st_map_top['fxMarginTop'] == 0
           and abs(st_map_top['fxMarginBottom'] - 25) <= 0.5
           and st_map_top['tAlpha'] > 0.5
           and st_map_top['tTranslate'] == 'none'
           and st_map_top['tRadii'] == [0, 0, 10, 10]
           and st_map_top['mapR']['h'] > 10
           and abs(st_map_top['titleR']['top'] - st_map_top['fxR']['bottom']) <= 2
           and st_map_top['titleR']['bottom'] <= st_map_top['mapR']['top'] + 1.5,
           'layout [fx, map, arr, tr]: top devices outside #dockT (#topOut) get their own 25 px bar above Map',
           {'fxTop': st_map_top['fxTop'], 'dstabbar': st_map_top['dstabbar'], 'fxParent': st_map_top['fxParent'],
            'mBot': st_map_top['fxMarginBottom'], 'fxR': st_map_top['fxR'], 'titleR': st_map_top['titleR'], 'mapR': st_map_top['mapR']})

        # =====================================================================
        # 8. MutationObserver reactivity (#tr hidden/shown) and ignored #pr sibling
        # =====================================================================
        set_order(R, pg, ['arr', 'tr', 'fx', 'map'], map_off=False)
        R("document.getElementById('tr').hidden = true; 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_tr_hid = J(R, MEAS_JS)
        R("document.getElementById('tr').hidden = false; 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_tr_unhid = J(R, MEAS_JS)
        ok(not st_tr_hid['dstabbar'] and st_tr_unhid['dstabbar'],
           'MutationObserver automatically updates body.dstabbar when #tr between tracks and devices is hidden and shown again',
           {'hidden': st_tr_hid['dstabbar'], 'shown': st_tr_unhid['dstabbar']})

        # Ignored #pr sibling in normal layout ['arr', 'fx', 'tr', 'map']
        set_order(R, pg, ['arr', 'fx', 'tr', 'map'], map_off=False)
        pr_check = J(R, r"""(() => {
          const fx = document.getElementById('fx');
          const pr = document.getElementById('pr');
          const prevIsPr = !!(fx && pr && fx.previousElementSibling === pr);
          dsTabMode();
          return { prevIsPr, dstabbar: document.body.classList.contains('dstabbar') };
        })()""")
        ok(pr_check['prevIsPr'] and not pr_check['dstabbar'],
           'dsTabMode ignores #pr directly before #fx in #dockB so normal layout stays free-floating',
           pr_check)

        # =====================================================================
        # 9. Collapsed (#fx.collapsed) and Popped-out (#fx.popped) while body.dstabbar===true
        # =====================================================================
        set_order(R, pg, ['arr', 'tr', 'fx', 'map'], map_off=False)
        R("devHide(true); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_col = J(R, MEAS_JS)
        R("devHide(false); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        ok(st_col['dstabbar'] and st_col['fxCollapsed']
           and st_col['fxMarginTop'] == 0 and st_col['tDisplay'] == 'none',
           'when body.dstabbar is active, collapsing #fx drops the 25 px bar margin and hides #fxTitle',
           {'dstabbar': st_col['dstabbar'], 'collapsed': st_col['fxCollapsed'],
            'mTop': st_col['fxMarginTop'], 'tDisp': st_col['tDisplay']})

        R("devPop(true); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        st_pop = J(R, MEAS_JS)
        R("devPop(false); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        ok(st_pop['dstabbar'] and st_pop['fxPopped'] and st_pop['fxDisplay'] == 'none',
           'when body.dstabbar is active, popping #fx out hides #fx cleanly with no stray bar gap',
           {'dstabbar': st_pop['dstabbar'], 'popped': st_pop['fxPopped'], 'fxDisp': st_pop['fxDisplay']})

        # =====================================================================
        # 10. Hide eye (#lfEye) next to Master in both bar mode and free-floating mode
        # =====================================================================
        st_eye0 = J(R, MEAS_JS)
        ok(st_eye0['eyePresent'] and st_eye0['eyeAfterMst']
           and not st_eye0['tabsOff'] and not st_eye0['lftabsoff']
           and st_eye0['eyePressed'] == 'false' and st_eye0['eyeW'] >= 16,
           'hide eye (#lfEye) sits directly after Master in #fxTitle and starts active/unpressed',
           {k: st_eye0[k] for k in ('eyePresent', 'eyeAfterMst', 'tabsOff', 'lftabsoff', 'eyePressed', 'eyeW')})

        pg.locator('#lfEye').click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_eye_off = J(R, MEAS_JS)
        ok(st_eye_off['tabsOff'] and st_eye_off['lftabsoff']
           and st_eye_off['eyePressed'] == 'true'
           and st_eye_off['swDisp'] == 'none' and st_eye_off['mstDisp'] == 'none'
           and st_eye_off['eyeW'] >= 16,
           'clicking #lfEye hides track tabs and Master (.fxsw, .fxmst) while keeping #lfEye visible',
           {k: st_eye_off[k] for k in ('tabsOff', 'lftabsoff', 'eyePressed', 'swDisp', 'mstDisp', 'eyeW')})

        pg.locator('#lfEye').click()
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_eye_on = J(R, MEAS_JS)
        ok(not st_eye_on['tabsOff'] and not st_eye_on['lftabsoff']
           and st_eye_on['eyePressed'] == 'false'
           and st_eye_on['swDisp'] != 'none' and st_eye_on['mstDisp'] != 'none',
           'clicking #lfEye again brings track tabs and Master back',
           {k: st_eye_on[k] for k in ('tabsOff', 'lftabsoff', 'eyePressed', 'swDisp', 'mstDisp')})

        # =====================================================================
        # 11. 90% interface scale, Light performance mode, and Light theme (tm-light)
        # =====================================================================
        set_order(R, pg, ['arr', 'tr', 'fx', 'map'], map_off=False)
        R("UI.scale = 90; applyScale(); dsTabMode(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        st_90 = J(R, MEAS_JS)
        R("UI.scale = 100; applyScale(); dsTabMode(); 0")
        pg.wait_for_timeout(150)
        pg.evaluate(WAIT_FRAME)
        ok(abs(st_90['zoom'] - 0.9) < 1e-2
           and st_90['dstabbar']
           and abs(st_90['fxMarginTop'] - 25) <= 0.5
           and st_90['tAlpha'] > 0.5
           and abs(st_90['titleR']['h'] / st_90['zoom'] - 25) <= 2.5
           and st_90['titleR']['top'] >= st_90['trR']['bottom'] - 2
           and abs(st_90['titleR']['bottom'] - st_90['fxR']['top']) <= 2.5,
           'at 90% interface scale (ZOOM=0.9), body.dstabbar keeps the 25 px tab bar aligned under Transport with zero overlap',
           {'zoom': st_90['zoom'], 'mTop': st_90['fxMarginTop'], 'trR': st_90['trR'], 'titleR': st_90['titleR'], 'fxR': st_90['fxR']})

        # Light performance mode (body.lite)
        R("pmSetStop(1); dsTabMode(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        st_lite = J(R, MEAS_JS)
        R("pmSetOn(false); dsTabMode(); 0")
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        ok(st_lite['lite'] and st_lite['dstabbar']
           and abs(st_lite['fxMarginTop'] - 25) <= 0.5
           and st_lite['tAlpha'] > 0.5
           and st_lite['titleR']['top'] >= st_lite['trR']['bottom'] - 1.5,
           'Light performance mode preserves body.dstabbar 25 px tab bar and non-transparent bar surface',
           {'lite': st_lite['lite'], 'dstabbar': st_lite['dstabbar'], 'tBg': st_lite['tBg'],
            'trR': st_lite['trR'], 'titleR': st_lite['titleR']})

        # Light theme (tm-light)
        has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
        if has_light_tm:
            R("window.__dsh3PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light'); dsTabMode(); 0")
            pg.wait_for_timeout(250)
            pg.evaluate(WAIT_FRAME)
            st_lt = J(R, MEAS_JS)
            R("if (window.__dsh3PrevTm && window.__dsh3PrevTm.id) lfTmPick(window.__dsh3PrevTm.id, window.__dsh3PrevTm.mode || 'dark'); 0")
            pg.wait_for_timeout(200)
            ok(st_lt['isLight'] and st_lt['dstabbar']
               and abs(st_lt['fxMarginTop'] - 25) <= 0.5
               and st_lt['tAlpha'] > 0.5
               and st_lt['titleR']['top'] >= st_lt['trR']['bottom'] - 1.5,
               'Light theme (tm-light) preserves body.dstabbar 25 px tab bar and alignment under Transport',
               {'isLight': st_lt['isLight'], 'dstabbar': st_lt['dstabbar'], 'tBg': st_lt['tBg'],
                'trR': st_lt['trR'], 'titleR': st_lt['titleR']})

        # =====================================================================
        # 12. Restore baseline UI state & assert zero console/page errors
        # =====================================================================
        R(r"""(() => {
          const sv = window.__dsh3Save;
          if (sv) {
            if (sv.devPop) devPop(true); else devPop(false);
            devHide(sv.fxHide);
            if (!!UI.tabsOff !== !!sv.tabsOff) {
              const eye = document.getElementById('lfEye');
              if (eye) eye.click();
            }
            UI.order = sv.order;
            UI.mapOff = sv.mapOff;
            UI.cfMapHide = !!sv.cfMapHide;
            if (typeof cfMapApply === 'function') cfMapApply();
            UI.scale = sv.scale;
            UI.pm = sv.pm;
            UI.liteMan = sv.liteMan;
            applyScale();
            applyLayout();
            renderMini();
            saveUI();
            dirty = true;
            delete window.__dsh3Save;
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors/warnings and zero page errors', logs[:5])
    finally:
        b.close()

print(f"{N[0]} checks, {len(FAIL)} failed", flush=True)
sys.exit(1 if FAIL else 0)
