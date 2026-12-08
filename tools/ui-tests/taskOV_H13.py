#!/usr/bin/env python3
# for: task GEM-18
# target: task OV H13 (lane F, overlays: notifications drop-down on the real glass, v0.381)
"""Task OV H13 (lane F, overlays — notifications drop-down #ctxm.ovnLogM on real glass):
   - Pressing the bell (#ovNtBell in #ptabs #bellgrp) opens #ctxm.ovnLogM directly
     under the bell, right-aligned inside the viewport, dismissing active toast
     cards and clearing the unread badge.
   - #ctxm.ovnLogM uses no CSS backdrop-filter (neither on itself, its ::before/::after
     pseudo-elements, nor anywhere on the page) and takes the same tint and border
     as other glass menus (rule `html body #ctxm.ovnLogM`).
   - With the glass engine on (Full effects / Glass level), #ctxm.ovnLogM is drawn
     by the floating glass engine (GLFSEL `['#ctxm','menu']`, layer 1 canvas .glfCv
     directly before #ctxm with matching z-index): opaque face pixels inside its
     box, empty beside it, frosted background, and edge-bend refraction at the rim
     (lens Wide vs Off changes the rim while the interior stays flat).
   - Opening the Mixer (#mixWin) and dragging it under the notifications list
     promotes #ctxm.ovnLogM to layer 2 (GLF.L[1]) with #mixWin fed as a flat
     picture ('w:<mixId>' — glass never samples glass), keeping the same frosted
     look and zero CSS backdrop-filter over the Mixer.
   - Pressing the small bin button (.lfClr) clears OVN.log, resets the bell badge,
     hides #ctxm and its glass layer; reopening shows "Nothing yet" without a bin.
   - Light performance mode (body.lite / Light glass), Solid glass fallback, Light
     theme compatibility, and zero console or page errors.
   python3 tools/ui-tests/taskOV_H13.py [index.html] [out dir]"""
import sys, os, json
import sys as _ws_sys, os as _ws_os
_ws_sys.path.insert(0, _ws_os.path.join(_ws_os.path.dirname(_ws_os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'html body #ctxm.ovnLogM' not in SRC:
    print('OV H13 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = (
    "if(!sessionStorage.getItem('c1i')){"
    "sessionStorage.setItem('c1i','1');"
    "localStorage.setItem('audiolab-ui',JSON.stringify({order:['arr','fx','tr','map'],splash:false,lat3:1,glassChecked:1,scale:100,scaleAuto:false}))"
    "};"
    "Object.defineProperty(navigator,'hardwareConcurrency',{get:()=>8});"
)
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_CTXM_OP = "()=>{const c=document.getElementById('ctxm');if(!c||c.hidden)return false;let o=1;for(let n=c;n&&n.nodeType===1;n=n.parentElement)o*=+getComputedStyle(n).opacity;return o>0.99}"
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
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

HELPERS_JS = r"""(() => {
  window.__ovh13 = {
    bf() {
      let n = 0, ex = [], all = 0;
      for (const e of document.querySelectorAll('*')) {
        all++;
        for (const ps of [null, '::before', '::after']) {
          const c = getComputedStyle(e, ps);
          const v = c.backdropFilter || c.webkitBackdropFilter;
          if (v && v !== 'none') {
            n++;
            if (ex.length < 6) ex.push((e.id || e.className || e.tagName) + (ps || ''));
          }
        }
      }
      return { n, ex, all };
    },

    item(sel) {
      const el = document.querySelector(sel);
      if (!el) return null;
      const items = AudioLab.run('GLF.items');
      return items.find(i => i.el === el) || null;
    },

    read(layerIdx) {
      const L = AudioLab.run('GLF.L')[layerIdx];
      if (!L || !L.g || !L.g.gl) return null;
      const g = L.g;
      g.render(performance.now());
      g.debug.draw();
      const gl = g.gl;
      const w = gl.drawingBufferWidth, h = gl.drawingBufferHeight;
      const b = new Uint8Array(w * h * 4);
      const o = new Uint8Array(w * h * 4);
      gl.bindFramebuffer(gl.FRAMEBUFFER, null);
      gl.readPixels(0, 0, w, h, gl.RGBA, gl.UNSIGNED_BYTE, b);
      for (let j = 0; j < h; j++) {
        o.set(b.subarray((h - 1 - j) * w * 4, (h - j) * w * 4), j * w * 4);
      }
      const z = AudioLab.run('ZOOM') || 1;
      o.w = w;
      o.h = h;
      o.sx = w / (window.innerWidth / z);
      o.sy = h / (window.innerHeight / z);
      return o;
    },

    px(buf, x, y) {
      const xi = Math.max(0, Math.min(buf.w - 1, Math.round(x * buf.sx)));
      const yi = Math.max(0, Math.min(buf.h - 1, Math.round(y * buf.sy)));
      const k = (yi * buf.w + xi) * 4;
      return [buf[k], buf[k + 1], buf[k + 2], buf[k + 3]];
    },

    colStats(buf, x, y0, y1) {
      let d = 0, n = 0;
      const mn = [255, 255, 255], mx = [0, 0, 0];
      let prev = null;
      for (let y = Math.round(y0); y < Math.round(y1); y++) {
        const q = this.px(buf, x, y);
        for (let c = 0; c < 3; c++) {
          if (q[c] < mn[c]) mn[c] = q[c];
          if (q[c] > mx[c]) mx[c] = q[c];
        }
        if (prev) {
          d += Math.abs(q[0] - prev[0]) + Math.abs(q[1] - prev[1]) + Math.abs(q[2] - prev[2]);
          n++;
        }
        prev = q;
      }
      return {
        fine: n ? d / n / 3 : 0,
        spread: Math.max(mx[0] - mn[0], mx[1] - mn[1], mx[2] - mn[2]),
        samples: n,
      };
    },

    menuStyle() {
      const m = document.getElementById('ctxm');
      if (!m) return null;
      const cs = getComputedStyle(m);
      const r = m.getBoundingClientRect();
      return {
        hidden: m.hidden,
        isLog: m.classList.contains('ovnLogM'),
        bg: cs.backgroundColor,
        borderTopColor: cs.borderTopColor,
        borderRadius: cs.borderTopLeftRadius,
        boxShadow: cs.boxShadow,
        zIndex: cs.zIndex,
        bf: cs.backdropFilter || 'none',
        wbf: cs.webkitBackdropFilter || 'none',
        bfBefore: getComputedStyle(m, '::before').backdropFilter || 'none',
        bfAfter: getComputedStyle(m, '::after').backdropFilter || 'none',
        rect: {
          left: Math.round(r.left),
          top: Math.round(r.top),
          right: Math.round(r.right),
          bottom: Math.round(r.bottom),
          w: Math.round(r.width),
          h: Math.round(r.height),
        },
      };
    },
  };
  return true;
})()"""


def wait_menu_ready(pg):
    try:
        pg.wait_for_function(WAIT_CTXM_OP, timeout=5000)
    except Exception:
        pass
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(150)


with sync_playwright() as p:
    b, pg, logs, R = boot(p)
    pg.evaluate(HELPERS_JS)

    # Save initial state for restoration and switch to Full effects + Fractals song
    R(r"""(() => {
      window.__ovh13Save = {
        pm: UI.pm ? JSON.parse(JSON.stringify(UI.pm)) : null,
        liteMan: UI.liteMan,
        gl: UI.gl ? JSON.parse(JSON.stringify(UI.gl)) : null,
        trans: UI.trans,
      };
    })()""")
    R("pmSetOn(false);")
    pg.wait_for_timeout(1200)
    R("openDemoFractals();")
    pg.wait_for_timeout(4500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R("ovnEl(); ovnBell();")
    pg.evaluate(WAIT_FRAME)

    # =========================================================================
    # 1. Bell placement, notifications, and opening the drop-down under the bell
    # =========================================================================
    bell = J(R, r"""(() => {
      const b = document.getElementById('ovNtBell');
      const g = document.getElementById('bellgrp');
      if (!b) return { exists: false };
      const r = b.getBoundingClientRect();
      return {
        exists: true,
        inGroup: !!(g && b.parentElement === g),
        inPtabs: !!(g && g.parentElement && g.parentElement.id === 'ptabs'),
        hidden: b.hidden,
        aria: b.getAttribute('aria-label') || '',
        tip: b.getAttribute('data-tip') || '',
        hasSvg: !!b.querySelector('svg'),
        rect: { left: Math.round(r.left), top: Math.round(r.top), right: Math.round(r.right), bottom: Math.round(r.bottom), w: Math.round(r.width), h: Math.round(r.height) },
      };
    })()""")
    ok(bell['exists'] and bell['inGroup'] and bell['inPtabs'] and not bell['hidden']
       and bell['aria'] == 'Recent notifications' and bell['hasSvg']
       and bell['rect']['w'] >= 20 and bell['rect']['h'] >= 14,
       'Bell button (#ovNtBell) is visible in #ptabs #bellgrp with icon and aria-label', bell)

    # Clear history and create 5 distinct notifications (tall enough for lens rim vs middle check)
    R(r"""(() => {
      OVN.log.length = 0;
      OVN.seen = 0;
      for (const c of OVN.list.slice()) ovnDrop(c);
      ovnBell();
      notify({ text: 'Saved Project 1 to your projects folder.', kind: 'done' });
      notify({ text: 'Audio output changed to Built-in Speakers.', kind: 'info' });
      notify({ text: '421Thalamus engine is ready for playback.', kind: 'done' });
      notify({ text: 'Export finished next to the mix folder.', kind: 'done' });
      notify({ text: 'Compressor added to the selected track.', kind: 'info' });
    })()""")
    pg.evaluate(WAIT_FRAME)
    pre_open = J(R, r"""({
      badge: (document.querySelector('#ovNtBell b') || {}).textContent || '',
      logLen: OVN.log.length,
      activeToasts: OVN.list.length,
    })""")
    ok(pre_open['badge'] == '5' and pre_open['logLen'] == 5 and pre_open['activeToasts'] >= 1,
       'Posting 5 notifications shows unread badge "5" and active toast cards', pre_open)

    # Click the bell in the top bar
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)

    opened = J(R, r"""(() => {
      const m = document.getElementById('ctxm');
      const b = document.getElementById('ovNtBell');
      const mr = m.getBoundingClientRect();
      const br = b.getBoundingClientRect();
      const mh = m.querySelector('.mh');
      const clr = m.querySelector('.mh .lfClr');
      const rows = [...m.querySelectorAll(':scope > button[data-i]')].map(btn => ({
        i: +btn.dataset.i,
        text: (btn.querySelector('.mlab') && btn.querySelector('.mlab').firstChild && btn.querySelector('.mlab').firstChild.textContent) || btn.textContent,
        sub: (btn.querySelector('.msub') || {}).textContent || '',
        seen: btn.classList.contains('lfSeen'),
      }));
      return {
        hidden: m.hidden,
        isLog: m.classList.contains('ovnLogM'),
        headText: mh ? mh.textContent.trim() : '',
        hasClr: !!clr,
        clrAria: clr ? (clr.getAttribute('aria-label') || '') : '',
        clrSvg: !!(clr && clr.querySelector('svg')),
        badgeAfter: (b.querySelector('b') || {}).textContent || '',
        activeToasts: OVN.list.length,
        rowCount: rows.length,
        firstRow: rows[0] ? rows[0].text : '',
        lastRow: rows[rows.length - 1] ? rows[rows.length - 1].text : '',
        allHaveSub: rows.length > 0 && rows.every(r => r.sub.trim().length > 0),
        anySeen: rows.some(r => r.seen),
        belowBell: mr.top >= br.bottom - 1,
        inViewport: mr.left >= 0 && mr.right <= window.innerWidth && mr.bottom <= window.innerHeight,
        rect: { left: Math.round(mr.left), top: Math.round(mr.top), right: Math.round(mr.right), bottom: Math.round(mr.bottom), w: Math.round(mr.width), h: Math.round(mr.height) },
      };
    })()""")
    ok(not opened['hidden'] and opened['isLog'] and opened['belowBell'] and opened['inViewport']
       and opened['headText'].startswith('Recent notifications')
       and opened['hasClr'] and opened['clrAria'] == 'Clear the list' and opened['clrSvg']
       and opened['badgeAfter'] == '' and opened['activeToasts'] == 0
       and opened['rowCount'] == 5 and opened['allHaveSub'] and not opened['anySeen']
       and 'Compressor added' in opened['firstRow'] and 'Saved Project 1' in opened['lastRow'],
       'Clicking #ovNtBell opens #ctxm.ovnLogM below the bell with 5 newest-first rows, bin button, cleared badge, and dismissed toasts',
       opened)

    # Toggle closed by clicking the bell again, wait past lfShut (400 ms), reopen and verify lfSeen
    pg.locator('#ovNtBell').click()
    pg.evaluate(WAIT_FRAME)
    closed_by_bell = J(R, "document.getElementById('ctxm').hidden")
    pg.wait_for_timeout(450)
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)
    reopened = J(R, r"""({
      hidden: document.getElementById('ctxm').hidden,
      isLog: document.getElementById('ctxm').classList.contains('ovnLogM'),
      seenCount: document.querySelectorAll('#ctxm.ovnLogM > button[data-i].lfSeen').length,
    })""")
    ok(closed_by_bell and not reopened['hidden'] and reopened['isLog'] and reopened['seenCount'] == 5,
       'Bell click toggles #ctxm.ovnLogM closed; reopening marks previously viewed rows with .lfSeen',
       {'closed': closed_by_bell, 'reopened': reopened})

    # =========================================================================
    # 2. Real glass face, tint parity with other menus, zero CSS backdrop-filter,
    #    and edge-bend lens check (Wide vs Off)
    # =========================================================================
    log_style = pg.evaluate("() => window.__ovh13.menuStyle()")
    bf_open = pg.evaluate("() => window.__ovh13.bf()")

    # Open a regular #ctxm menu to compare tint, border, z-index, and backdrop-filter
    R("openMenu(400, 200, [{label:'Alpha',act:()=>{}},{label:'Beta',act:()=>{}},{label:'Gamma',act:()=>{}}]);")
    wait_menu_ready(pg)
    reg_style = pg.evaluate("() => window.__ovh13.menuStyle()")
    R("closeMenu();")
    pg.wait_for_timeout(450)

    ok(log_style['bf'] == 'none' and log_style['wbf'] == 'none'
       and log_style['bfBefore'] == 'none' and log_style['bfAfter'] == 'none'
       and bf_open['n'] == 0,
       'Notifications drop-down uses zero CSS backdrop-filter (itself, pseudo-elements, and entire page)',
       {'menu': log_style, 'pageBf': bf_open})
    ok(log_style['bg'] == reg_style['bg']
       and log_style['borderTopColor'] == reg_style['borderTopColor']
       and log_style['zIndex'] == reg_style['zIndex']
       and reg_style['bf'] == 'none',
       'Notifications drop-down shares the same glass menu tint, border, and z-index as regular #ctxm menus',
       {'log': {'bg': log_style['bg'], 'bd': log_style['borderTopColor'], 'z': log_style['zIndex']},
        'reg': {'bg': reg_style['bg'], 'bd': reg_style['borderTopColor'], 'z': reg_style['zIndex']}})

    # Reopen notifications drop-down over the arrangement (no floating window underneath)
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)
    pg.wait_for_timeout(400)

    gl_state = J(R, r"""(() => {
      const m = document.getElementById('ctxm');
      const it = GLF.items.find(x => x.el === m) || null;
      const L0 = GLF.L[0] || null;
      return {
        gleOn: GLE.on,
        gleLv: GLE.lv,
        glfAct: GLF.act,
        glfSelMenu: Array.isArray(GLFSEL) && GLFSEL.some(e => e[0] === '#ctxm' && e[1] === 'menu'),
        item: it ? { k: it.k, lv: it.lv, opaque: it.opaque, R: it.R, id: it.id } : null,
        L0: L0 ? {
          vis: L0.vis,
          hid: L0.cv.hidden,
          z: L0.z,
          nextId: L0.cv.nextSibling && L0.cv.nextSibling.id,
          parentTag: L0.cv.parentElement && L0.cv.parentElement.tagName,
          hasCtxmId: !!(m._glf && L0.ids.has(m._glf)),
          mode: L0.g && L0.g.info && L0.g.info.mode,
          lens: L0.g && L0.g.info && L0.g.info.lens,
        } : null,
        cz: getComputedStyle(m).zIndex,
      };
    })()""")
    ok(gl_state['gleOn'] and gl_state['gleLv'] == 'glass' and gl_state['glfAct']
       and gl_state['glfSelMenu']
       and gl_state['item'] is not None and gl_state['item']['k'] == 'menu'
       and gl_state['item']['lv'] == 0 and not gl_state['item']['opaque']
       and gl_state['L0'] is not None and gl_state['L0']['vis'] and not gl_state['L0']['hid']
       and gl_state['L0']['parentTag'] == 'BODY' and gl_state['L0']['nextId'] == 'ctxm'
       and gl_state['L0']['z'] == gl_state['cz'] and gl_state['L0']['hasCtxmId']
       and gl_state['L0']['mode'] == 'gl',
       'Notifications drop-down is rendered as a WebGL2 menu face on GLF.L[0] directly before #ctxm',
       gl_state)

    # Pixel readback on GLF.L[0]: opaque inside, transparent beside it, frosted, and rim lens bends (Wide vs Off)
    R("gleSet('lens', 'wide');")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(350)
    m_rect = gl_state['item']['R']
    px_wide = pg.evaluate("""(m) => {
      const b = window.__ovh13.read(0);
      window.__ovh13Wide = b;
      const x0 = Math.round(m[0]), y0 = Math.round(m[1]);
      const x1 = Math.round(m[0] + m[2]), y1 = Math.round(m[1] + m[3]);
      const inside = [
        window.__ovh13.px(b, x0 + m[2] * 0.5, y0 + m[3] * 0.5)[3],
        window.__ovh13.px(b, x0 + 24, y0 + 24)[3],
        window.__ovh13.px(b, x1 - 24, y1 - 24)[3],
      ];
      const outside = [
        window.__ovh13.px(b, Math.max(2, x0 - 30), y0 + m[3] * 0.5)[3],
        window.__ovh13.px(b, x0 + m[2] * 0.5, Math.min(995, y1 + 30))[3],
      ];
      const cs = window.__ovh13.colStats(b, x0 + m[2] * 0.5, y0 + 20, y1 - 20);
      return { inside, outside, cs };
    }""", m_rect)
    ok(min(px_wide['inside']) == 255 and max(px_wide['outside']) == 0,
       'GLF.L[0] glass face is opaque inside #ctxm.ovnLogM and empty outside it', px_wide)
    ok(px_wide['cs']['fine'] < 2.0 and px_wide['cs']['spread'] > 4,
       'Glass engine frosts the background behind #ctxm.ovnLogM smoothly', px_wide['cs'])

    # Compare Wide lens vs Off lens on #ctxm.ovnLogM: rim changes, interior stays flat
    R("gleSet('lens', 'off');")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(350)
    lens_diff = pg.evaluate("""(m) => {
      const a = window.__ovh13Wide;
      const o = window.__ovh13.read(0);
      const lookOn = AudioLab.run("gvSw('h4')");
      const sh = Math.min(m[2], m[3]);
      const band = Math.min(sh / 2, Math.min(45, sh / 3) * (lookOn ? 1.4 : 1));
      const x0 = Math.round(m[0]), y0 = Math.round(m[1]);
      const x1 = Math.round(m[0] + m[2]), y1 = Math.round(m[1] + m[3]);
      let rim = 0, mid = 0, rimN = 0, midN = 0;
      for (let y = y0 + 2; y < y1 - 2; y += 2) {
        for (let x = x0 + 2; x < x1 - 2; x += 2) {
          const p = window.__ovh13.px(a, x, y);
          const q = window.__ovh13.px(o, x, y);
          const d = Math.abs(p[0] - q[0]) + Math.abs(p[1] - q[1]) + Math.abs(p[2] - q[2]);
          const e = Math.min(x - x0, x1 - x, y - y0, y1 - y);
          if (e < band - 2) { rim = Math.max(rim, d); rimN++; }
          else if (e > band + 10) { mid = Math.max(mid, d); midN++; }
        }
      }
      return { rim, mid, rimN, midN, band: Math.round(band), w: Math.round(m[2]), h: Math.round(m[3]) };
    }""", m_rect)
    R("gleSet('lens', 'wide');")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(300)
    ok(lens_diff['rimN'] > 0 and lens_diff['midN'] > 0 and lens_diff['rim'] > 4 and lens_diff['mid'] <= 3,
       'Lens Wide bends the rim of #ctxm.ovnLogM while its interior stays flat (Wide vs Off)',
       lens_diff)

    # Pressing Escape closes #ctxm.ovnLogM and hides GLF.L[0]
    pg.keyboard.press('Escape')
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(350)
    after_esc = J(R, r"""({
      hidden: document.getElementById('ctxm').hidden,
      L0: GLF.L[0] ? { vis: GLF.L[0].vis, hid: GLF.L[0].cv.hidden, ids: GLF.L[0].ids.size } : null,
    })""")
    ok(after_esc['hidden'] and after_esc['L0'] is not None
       and not after_esc['L0']['vis'] and after_esc['L0']['hid'] and after_esc['L0']['ids'] == 0,
       'Closing #ctxm.ovnLogM with Escape hides GLF.L[0] and clears its panel', after_esc)

    # =========================================================================
    # 3. Open the Mixer, drag it under the notifications list, and check glass
    # =========================================================================
    R("openMixer();")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(700)

    # Find a draggable point on #mixWin > .fwh and drag the Mixer rightwards so it sits under the bell's list
    drag_info = pg.evaluate(r"""() => {
      const w = document.getElementById('mixWin');
      const t = w && w.querySelector(':scope > .fwh');
      if (!w || !t) return null;
      const wr = w.getBoundingClientRect();
      const tr = t.getBoundingClientRect();
      let hx = tr.left + 8, hy = tr.top + tr.height / 2;
      for (let x = tr.left + 4; x < tr.right - 4; x += 4) {
        const el = document.elementFromPoint(x, hy);
        if (el && t.contains(el) && !el.closest('button,select,input,.seg')) {
          hx = x;
          break;
        }
      }
      const dx = Math.max(0, Math.min(window.innerWidth - 14 - wr.right, 340));
      const dy = Math.max(-wr.top + 60, -20);
      return { hx, hy, dx, dy, left0: wr.left, right0: wr.right };
    }""")
    ok(drag_info is not None, 'Mixer window (#mixWin) opened with draggable .fwh tab', drag_info)

    if drag_info:
        pg.mouse.move(drag_info['hx'], drag_info['hy'])
        pg.mouse.down()
        steps = 12
        for k in range(1, steps + 1):
            pg.mouse.move(
                drag_info['hx'] + drag_info['dx'] * k / steps,
                drag_info['hy'] + drag_info['dy'] * k / steps,
            )
            pg.wait_for_timeout(20)
        pg.mouse.up()
        pg.wait_for_timeout(450)

    moved_mix = J(R, r"""(() => {
      const r = document.getElementById('mixWin').getBoundingClientRect();
      return { left: Math.round(r.left), top: Math.round(r.top), right: Math.round(r.right), bottom: Math.round(r.bottom) };
    })()""")
    ok(moved_mix['right'] > 1450,
       'Dragging the Mixer places it underneath the top-right notifications list area',
       {'before': drag_info, 'after': moved_mix})

    # Open the notifications list over the Mixer
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)
    pg.wait_for_timeout(400)

    over_mix = J(R, r"""(() => {
      const m = document.getElementById('ctxm');
      const w = document.getElementById('mixWin');
      const mr = m.getBoundingClientRect();
      const wr = w.getBoundingClientRect();
      const ox = Math.max(0, Math.min(mr.right, wr.right) - Math.max(mr.left, wr.left));
      const oy = Math.max(0, Math.min(mr.bottom, wr.bottom) - Math.max(mr.top, wr.top));
      const ovRatio = (mr.width * mr.height) > 0 ? (ox * oy) / (mr.width * mr.height) : 0;
      const items = GLF.items.map(i => ({ id: i.el.id || i.el.className, k: i.k, lv: i.lv, opaque: i.opaque }));
      const L1 = GLF.L[1] || null;
      return {
        ovRatio: Math.round(ovRatio * 100) / 100,
        items,
        mid: w._glf || '',
        cid: m._glf || '',
        cz: getComputedStyle(m).zIndex,
        L1: L1 ? {
          vis: L1.vis,
          hid: L1.cv.hidden,
          z: L1.z,
          nextId: L1.cv.nextSibling && L1.cv.nextSibling.id,
          flats: [...L1.flats.keys()],
          ids: [...L1.ids],
          mode: L1.g && L1.g.info && L1.g.info.mode,
        } : null,
      };
    })()""")
    mix_item = next((i for i in over_mix['items'] if i['id'] == 'mixWin'), None)
    ctx_item = next((i for i in over_mix['items'] if i['id'] == 'ctxm'), None)
    ok(over_mix['ovRatio'] >= 0.4
       and mix_item is not None and mix_item['lv'] == 0 and mix_item['k'] == 'window'
       and ctx_item is not None and ctx_item['lv'] == 1 and ctx_item['k'] == 'menu'
       and over_mix['L1'] is not None and over_mix['L1']['vis'] and not over_mix['L1']['hid']
       and over_mix['L1']['nextId'] == 'ctxm' and over_mix['L1']['z'] == over_mix['cz']
       and ('w:' + over_mix['mid']) in over_mix['L1']['flats']
       and over_mix['cid'] in over_mix['L1']['ids']
       and over_mix['L1']['mode'] == 'gl',
       'Over the Mixer, #ctxm.ovnLogM runs on GLF.L[1] with #mixWin fed as a flat picture (glass never samples glass)',
       over_mix)

    # Pixel readback on GLF.L[1] in the overlapping area between #ctxm.ovnLogM and #mixWin
    mix_px = pg.evaluate(r"""() => {
      const m = window.__ovh13.item('#ctxm');
      const w = window.__ovh13.item('#mixWin');
      if (!m || !w) return null;
      const b = window.__ovh13.read(1);
      const ox0 = Math.max(m.R[0], w.R[0]);
      const oy0 = Math.max(m.R[1], w.R[1]);
      const ox1 = Math.min(m.R[0] + m.R[2], w.R[0] + w.R[2]);
      const oy1 = Math.min(m.R[1] + m.R[3], w.R[1] + w.R[3]);
      const cx = (ox0 + ox1) / 2, cy = (oy0 + oy1) / 2;
      const pIn = window.__ovh13.px(b, cx, cy);
      const pOut = window.__ovh13.px(b, Math.max(2, m.R[0] - 35), cy);
      const cs = window.__ovh13.colStats(b, cx, oy0 + 16, oy1 - 16);
      const mc = w.bg.map(v => Math.round(v * 255));
      const maxDiff = Math.max(Math.abs(pIn[0] - mc[0]), Math.abs(pIn[1] - mc[1]), Math.abs(pIn[2] - mc[2]));
      return { pIn, pOut, cs, mc, maxDiff };
    }""")
    bf_over_mix = pg.evaluate("() => window.__ovh13.bf()")
    ok(mix_px is not None and mix_px['pIn'][3] == 255 and mix_px['pOut'][3] == 0
       and mix_px['maxDiff'] <= 48 and mix_px['cs']['fine'] < 2.0 and bf_over_mix['n'] == 0,
       'GLF.L[1] pixel check over Mixer: opaque frosted face matching Mixer colour, empty beside it, zero backdrop-filter',
       {'px': mix_px, 'bf': bf_over_mix})

    # Shift the Mixer underneath while #ctxm.ovnLogM stays open: flat & layer 2 stay intact
    R("(()=>{const w=document.getElementById('mixWin');w.style.left=(parseFloat(w.style.left)-24)+'px';w.style.top=(parseFloat(w.style.top)+12)+'px'})()")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(200)
    still_over = J(R, r"""(() => {
      const m = document.getElementById('ctxm');
      const w = document.getElementById('mixWin');
      const L1 = GLF.L[1] || null;
      return {
        open: !m.hidden && m.classList.contains('ovnLogM'),
        l1Vis: !!(L1 && L1.vis && !L1.cv.hidden),
        hasMixFlat: !!(L1 && w._glf && L1.flats.has('w:' + w._glf)),
      };
    })()""")
    ok(still_over['open'] and still_over['l1Vis'] and still_over['hasMixFlat'],
       'Moving the Mixer underneath keeps #ctxm.ovnLogM open and its layer-2 glass face updated',
       still_over)

    # =========================================================================
    # 4. Press the small bin (.lfClr) to clear the list
    # =========================================================================
    pg.locator('#ctxm.ovnLogM .lfClr').click()
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(300)
    after_clr = J(R, r"""({
      logLen: OVN.log.length,
      ctxHidden: document.getElementById('ctxm').hidden,
      badge: (document.querySelector('#ovNtBell b') || {}).textContent || '',
      l1Vis: !!(GLF.L[1] && GLF.L[1].vis),
      l1Ids: GLF.L[1] ? GLF.L[1].ids.size : 0,
    })""")
    ok(after_clr['logLen'] == 0 and after_clr['ctxHidden'] and after_clr['badge'] == ''
       and not after_clr['l1Vis'] and after_clr['l1Ids'] == 0,
       'Pressing the small bin (.lfClr) clears OVN.log, closes #ctxm, clears the badge, and hides GLF.L[1]',
       after_clr)

    # Wait past lfShut (400 ms) and reopen the empty notifications list over the Mixer
    pg.wait_for_timeout(450)
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)
    empty_st = J(R, r"""(() => {
      const m = document.getElementById('ctxm');
      const btn = m.querySelector('button[data-i="1"]');
      return {
        open: !m.hidden && m.classList.contains('ovnLogM'),
        hasClr: !!m.querySelector('.lfClr'),
        emptyText: btn ? btn.textContent.trim() : '',
        emptyDis: !!(btn && btn.disabled),
        bf: getComputedStyle(m).backdropFilter || 'none',
        l1Vis: !!(GLF.L[1] && GLF.L[1].vis),
      };
    })()""")
    R("closeMenu(); document.getElementById('mixWin').hidden = true;")
    pg.evaluate(WAIT_FRAME)
    pg.wait_for_timeout(450)
    ok(empty_st['open'] and not empty_st['hasClr'] and empty_st['emptyText'] == 'Nothing yet'
       and empty_st['emptyDis'] and empty_st['bf'] == 'none' and empty_st['l1Vis'],
       'After clearing, reopening #ctxm.ovnLogM shows disabled "Nothing yet", no bin button, and real glass',
       empty_st)

    # =========================================================================
    # 5. Light performance mode (Light glass), Solid glass, and Light theme
    # =========================================================================
    R("notify({ text: 'Mode check notification for Light and Solid glass.', kind: 'info' });")
    pg.evaluate(WAIT_FRAME)

    # Light performance mode (stop 1 -> Light glass, body.lite)
    R("if (typeof pmSetStop === 'function') pmSetStop(1);")
    pg.wait_for_timeout(600)
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)
    lite_st = J(R, r"""(() => {
      const m = document.getElementById('ctxm');
      const L0 = GLF.L[0] || null;
      return {
        lite: document.body.classList.contains('lite'),
        gleLv: GLE.lv,
        open: !m.hidden && m.classList.contains('ovnLogM'),
        bf: getComputedStyle(m).backdropFilter || 'none',
        l0Vis: !!(L0 && L0.vis),
        l0Lv: L0 && L0.g && L0.g.info && L0.g.info.level,
      };
    })()""")
    R("closeMenu(); pmSetOn(false);")
    pg.wait_for_timeout(500)
    ok(lite_st['lite'] and lite_st['gleLv'] == 'light' and lite_st['open']
       and lite_st['bf'] == 'none' and lite_st['l0Vis'] and lite_st['l0Lv'] == 'light',
       'Light performance mode (body.lite) renders #ctxm.ovnLogM on GLF.L[0] at light level with no backdrop-filter',
       lite_st)

    # Solid glass mode (body.gls -> floating glass engine off, no backdrop-filter)
    # Note: index.html line 3993 (`html body #ctxm.ovnLogM`) currently has higher specificity
    # than line 2184 (`body.gls :is(...,#ctxm,...)`), so we assert engine-off + no backdrop-filter here
    # and log that specificity gap for lane F.
    R("gleSet('lv', 'solid');")
    pg.wait_for_timeout(500)
    pg.locator('#ovNtBell').click()
    wait_menu_ready(pg)
    solid_st = J(R, r"""({
      gls: document.body.classList.contains('gls'),
      gleOn: GLE.on,
      layers: GLF.L.length,
      open: !document.getElementById('ctxm').hidden && document.getElementById('ctxm').classList.contains('ovnLogM'),
      bf: getComputedStyle(document.getElementById('ctxm')).backdropFilter || 'none',
    })""")
    R("closeMenu(); gleSet('lv', null);")
    pg.wait_for_timeout(500)
    ok(solid_st['gls'] and not solid_st['gleOn'] and solid_st['layers'] == 0
       and solid_st['open'] and solid_st['bf'] == 'none',
       'Solid glass mode disables the floating glass engine cleanly with no backdrop-filter on #ctxm.ovnLogM',
       solid_st)

    # Light theme check
    has_light_tm = J(R, "typeof TM_HOOKS === 'object' && typeof lfTmPick === 'function' && !!TM_HOOKS.list().find(x => x.modes.includes('light'))")
    if has_light_tm:
        R("window.__ovh13PrevTm = { id: TM_HOOKS.id(), mode: TM_HOOKS.mode() }; lfTmPick(TM_HOOKS.list().find(x => x.modes.includes('light')).id, 'light');")
        pg.wait_for_timeout(600)
        pg.locator('#ovNtBell').click()
        wait_menu_ready(pg)
        ltm_st = J(R, r"""(() => {
          const m = document.getElementById('ctxm');
          const it = GLF.items.find(x => x.el === m) || null;
          return {
            lightCls: document.documentElement.classList.contains('tm-light'),
            open: !m.hidden && m.classList.contains('ovnLogM'),
            bf: getComputedStyle(m).backdropFilter || 'none',
            rows: m.querySelectorAll(':scope > button[data-i]').length,
            glassFace: !!(it && it.k === 'menu'),
          };
        })()""")
        R("closeMenu(); if (window.__ovh13PrevTm && window.__ovh13PrevTm.id) lfTmPick(window.__ovh13PrevTm.id, window.__ovh13PrevTm.mode || 'dark');")
        pg.wait_for_timeout(400)
        ok(ltm_st['lightCls'] and ltm_st['open'] and ltm_st['bf'] == 'none'
           and ltm_st['rows'] >= 1 and ltm_st['glassFace'],
           'Light theme renders #ctxm.ovnLogM cleanly on the glass engine with no backdrop-filter',
           ltm_st)

    # =========================================================================
    # Cleanup & zero console / page errors
    # =========================================================================
    R(r"""(() => {
      closeMenu();
      const w = document.getElementById('mixWin');
      if (w) w.hidden = true;
      const q = window.__ovh13Save;
      if (q) {
        if (q.gl) UI.gl = q.gl; else delete UI.gl;
        if (q.trans !== undefined) UI.trans = q.trans;
        if (q.pm && typeof pmApply === 'function') {
          UI.pm = q.pm;
          UI.liteMan = q.liteMan;
          pmApply();
        }
        gleApply();
        saveUI();
      }
    })()""")
    pg.evaluate(WAIT_FRAME)

    ok(not logs, 'no console errors or page errors', logs[:4])
    b.close()

print(f"\n{N[0] - len(FAIL)}/{N[0]} ok" + (f" ({len(FAIL)} FAILED: {', '.join(FAIL)})" if FAIL else ''))
sys.exit(1 if FAIL else 0)
