#!/usr/bin/env python3
# for: task GEM-39
# target: task UV H23 (lane O, parts 1 & 2: painted page copies behind glass windows, Settings & device panels following Glass transparency, light-theme header ink readability, v0.450 & v0.457)
"""Task UV H23 (lane O, glass windows show the page elements behind them & readable glass at 100 %):
   - Presence, constants, hooks & zero-cost idle state:
     * UVP (T includes tr/#tr, ft/#fxTitle, fi/#fxin, hd/#hdrcol; clr=0.55,
       dt=150, dtPlay=500, keep=10000, dtCv=1000), UVI (on=true, wmin=0.7),
       uvPDockA, uvPClr, uvPSlow, uvPWatch, uvPUnwatch, uvPPaint, uvPRun,
       uvPFlats, uvPAfter, uvLum, uvInk, UV_HOOKS.paintStats and UV_HOOKS.ink exist.
     * With no floating window open, GLF.act is false, UV_HOOKS.paintStats().watching
       is empty, and UVP.n.paint stays idle.
   - Docked-panel alpha (uvPDockA) & window clear mix (uvPClr):
     * uvPDockA('hglass') scales 0.12 -> 0.485 -> 0.85 across UI.trans 100/50/0
       and returns 0.85 at fxLevel()==='zero'; uvPDockA('tr') / uvPDockA('fxglass')
       scales 0.45 -> 0.65 -> 0.85 and 0.85 at zero.
     * uvPClr obeys GF_K (0 at every Frosting under GF 4); with GF_K restored
       ({light:1, regular:0.4, heavy:0}), uvPClr('window'/'sheet') scales
       0.55 -> 0.275 -> 0 across UI.trans 100/50/0 (0.22 at regular, 0 at heavy,
       0 at fxLevel zero) while uvPClr('menu') always returns 0.
   - Painted page copies (UVP, uvPPaint, uvPFlats, GF2) under Settings:
     * Opening Settings over #hdrcol, #fxTitle, #fxin and #tr registers flats
       'p:tr', 'p:ft', 'p:fi', 'p:hd' on GLF.L[0] with L.uvpv matching T.ver,
       active MutationObservers in UV_HOOKS.paintStats().watching, and
       non-empty painted canvases sized to Math.ceil(T.R * UVP.s).
     * Live device displays in UVP.live (#fxin canvases in GLF.disp) have
       transparent holes cleared in T('fi').cv (alpha === 0 inside the display)
       while surrounding device frames/knobs/text are painted.
     * Heavy frosting (GF2) scales UVP.s down to 0.35 and resizes copies cleanly;
       Light frosting restores GF2.base.s (1).
   - Move-no-repaint, partial-region repaint, unchanged-value skip, play cadence & cleanup:
     * Moving #set .sheet in small steps while stopped causes 0 repaints on
       static covered regions (ft, fi, hd).
     * Mutating a small node inside #tr (#posBars) triggers a partial repaint
       (UVP.n.by.tr.part increments, T.ver advances); rewriting an identical
       attribute value is ignored (0 paints, T.parts stays empty).
     * While playing with Settings covering #tr and #hdrcol, updates stay
       throttled (no per-frame runaway).
     * Closing Settings disconnects all observers (watching === []) via uvPAfter,
       and uvPAfter(now + UVP.keep + 100) frees T.cv and T.g.
   - Part 2: --uvga, --uvwmin, Settings boxes, window/sheet faces & device panels:
     * In Dark theme (Glass level), UI.trans 100 / 50 / 0 sets --uvga to
       0.000 / 0.500 / 1.000 (--uvwmin = 0.14); #set .sheet alpha progresses
       ~0.14 -> ~0.50 -> 1.00; #setBody .sbox alpha progresses ~0.50 -> ~0.62 -> ~0.74;
       device rail (body.dvg .dvrail) progresses ~0.36 -> ~0.63 -> ~0.90 (and
       .dvface ~0.42 -> ~0.68 -> ~0.94 when present).
     * Glass level Light keeps GLE.on and --uvga active; Glass level Solid sets
       GLE.on=false, body.gls, --uvga='1.000', solid #set .sheet (alpha 1),
       #setBody .sbox ~0.74, GLF.act=false and watching=[].
   - Part 2: Light-theme readability (uvLum, uvInk, UV_HOOKS.ink, --uvwmin=0.7):
     * uvLum computes sRGB relative luminance accurately.
     * In a light theme (Chart / tm-light) at Glass 100 %, --uvwmin becomes 0.7
       (#set .sheet alpha ~0.70 so grey text stays readable), html.uvink and
       html.uvinks turn on, and unselected header track names (.hdr:not(.sel) .nm)
       take dark --tm-ink (luminance < 0.2).
     * At Glass 0 % in the same light theme, html.uvink and html.uvinks turn off
       and header track names return to light ink (luminance > 0.5).
   - 90 % scale (ZOOM=0.9), clean state restoration & zero console/page errors.
   python3 tools/ui-tests/taskUV_H23.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'function uvPPaint(' not in SRC or 'function uvInk(' not in SRC or 'function uvPDockA(' not in SRC:
    print('UV H23 is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('uvh23i')) {
    sessionStorage.setItem('uvh23i', '1');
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
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=90000)
    pg.wait_for_timeout(1800)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    R("if(typeof WS==='object'&&WS.on)wsClose();pmSetOn(false);if(typeof TUT==='object'&&TUT.on&&typeof tutSet==='function')tutSet(false);if(UI.devPop)devPop(false);if(UI.fxHide)devHide(false);if(UI.tracksRight){UI.tracksRight=false;applyLayout();}stop();UI.follow=false;0")
    R("openDemoFractals()")
    pg.wait_for_timeout(2500)
    pg.evaluate("()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}")
    R(r"""(() => {
      pmSetOn(false);
      stop();
      closeSet();
      for (const w of document.querySelectorAll('.fwin:not([hidden])')) w.hidden = true;
      const tFx = S.tracks.find(t => t.fx && t.fx.length >= 2) || S.tracks.find(t => t.fx && t.fx.length >= 1) || S.tracks[0];
      if (tFx) selectTrack(tFx.id);
      UI.trans = 100;
      UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' });
      gleApply(); applyTrans();
      V.th = 76; V.ppb = 16; V.x = 0; V.y = 0;
      layoutRows(); renderHeaders(); renderFx(); dirty = true;
      return 0;
    })()""")
    pg.wait_for_timeout(500)
    pg.evaluate(WAIT_FRAME)
    return b, ctx, pg, R, logs


def main():
    with sync_playwright() as p:
        b, ctx, pg, R, logs = boot(p)

        # Snapshot baseline state for clean restoration at the end
        R(r"""(() => {
          const sh = document.querySelector('#set .sheet');
          window.__h23Save = {
            trans: UI.trans,
            gl: UI.gl ? Object.assign({}, UI.gl) : null,
            scale: UI.scale,
            tracksRight: UI.tracksRight,
            selT,
            tmId: typeof TM_HOOKS === 'object' && TM_HOOKS.id ? TM_HOOKS.id() : null,
            tmMode: typeof TM_HOOKS === 'object' && TM_HOOKS.mode ? TM_HOOKS.mode() : null,
            pmOn: typeof PM === 'object' ? PM.on : false,
            pmStop: typeof PM === 'object' ? PM.stop : 3,
            shStyle: sh ? sh.getAttribute('style') : null
          };
          return 0;
        })()""")

        # =====================================================================
        # 1. Presence, constants, hooks & zero-cost idle state (no floating window)
        # =====================================================================
        R("closeSet(); for (const w of document.querySelectorAll('.fwin:not([hidden])')) w.hidden = true; dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(150)
        p0_idle = J(R, "UVP.n.paint")
        pg.wait_for_timeout(350)
        pres = J(R, r"""(() => {
          const ks = Array.isArray(UVP.T) ? UVP.T.map(t => t.k) : [];
          const qs = Object.fromEntries((UVP.T || []).map(t => [t.k, t.q]));
          return {
            uvpOk: typeof UVP === 'object' && UVP.on === true && UVP.clr === 0.55
              && UVP.dt === 150 && UVP.dtPlay === 500 && UVP.keep === 10000 && UVP.dtCv === 1000
              && ['tr', 'ft', 'fi', 'hd'].every(k => ks.includes(k))
              && qs.tr === '#tr' && qs.ft === '#fxTitle' && qs.fi === '#fxin' && qs.hd === '#hdrcol',
            uviOk: typeof UVI === 'object' && UVI.on === true && UVI.wmin === 0.7,
            fnsOk: [
              typeof uvPDockA, typeof uvPClr, typeof uvPSlow, typeof uvPWatch, typeof uvPUnwatch,
              typeof uvPPaint, typeof uvPRun, typeof uvPFlats, typeof uvPAfter, typeof uvLum, typeof uvInk
            ].every(t => t === 'function'),
            hooksOk: typeof UV_HOOKS === 'object' && typeof UV_HOOKS.paintStats === 'function' && typeof UV_HOOKS.ink === 'function',
            gleOn: GLE.on === true && GLE.g && GLE.g.mode === 'gl',
            glfAct: GLF.act === true,
            watching: UV_HOOKS.paintStats().watching,
            paintNow: UVP.n.paint
          };
        })()""")
        ok(
            pres['uvpOk'] and pres['uviOk'] and pres['fnsOk'] and pres['hooksOk'],
            'UV H23 objects (UVP, UVI), functions and UV_HOOKS (paintStats, ink) exist',
            {k: pres[k] for k in ('uvpOk', 'uviOk', 'fnsOk', 'hooksOk')},
        )
        ok(
            pres['gleOn'] and not pres['glfAct'] and pres['watching'] == [] and pres['paintNow'] == p0_idle,
            'no floating window open: GLF inactive, 0 observers watching, 0 page-copy paints',
            {'gleOn': pres['gleOn'], 'glfAct': pres['glfAct'], 'watching': pres['watching'], 'p0': p0_idle, 'p1': pres['paintNow']},
        )

        # =====================================================================
        # 2. uvPDockA() & uvPClr() scaling across transparency, frosting & fxLevel zero
        # =====================================================================
        math_chk = J(R, r"""(() => {
          const oTrans = UI.trans, oGl = UI.gl ? Object.assign({}, UI.gl) : null;
          const oGF = typeof GF_K === 'object' ? Object.assign({}, GF_K) : null;
          const oPmOn = PM.on, oPmStop = PM.stop;
          try {
            pmSetOn(false);
            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply();

            const dockH = [100, 50, 0].map(t => { UI.trans = t; return uvPDockA('hglass'); });
            const dockTr = [100, 50, 0].map(t => { UI.trans = t; return uvPDockA('tr'); });
            const dockFx = [100, 50, 0].map(t => { UI.trans = t; return uvPDockA('fxglass'); });

            // Default GF 4: GF_K all 0 -> uvPClr returns 0
            UI.trans = 100;
            const defClr = ['window', 'sheet', 'menu'].map(k => uvPClr(k));

            // Restore H23/GF non-zero factors to check uvPClr scaling & menu exclusion
            if (typeof GF_K === 'object') { GF_K.light = 1; GF_K.regular = 0.4; GF_K.heavy = 0; }
            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply();
            const clrWin = [100, 50, 0].map(t => { UI.trans = t; return uvPClr('window'); });
            UI.trans = 100;
            const clrSheet = uvPClr('sheet');
            const clrMenu = uvPClr('menu');

            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'regular' }); gleApply();
            const clrReg = uvPClr('window');
            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'heavy' }); gleApply();
            const clrHvy = uvPClr('window');

            // fxLevel() === 'zero' forces dock alpha to 0.85 and clear to 0
            UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' });
            pmSetStop(0); gleApply();
            UI.trans = 100;
            const zeroDockH = uvPDockA('hglass');
            const zeroDockTr = uvPDockA('tr');
            const zeroClr = uvPClr('window');

            return { dockH, dockTr, dockFx, defClr, clrWin, clrSheet, clrMenu, clrReg, clrHvy, zeroDockH, zeroDockTr, zeroClr };
          } finally {
            if (oGF) Object.assign(GF_K, oGF);
            UI.trans = oTrans;
            UI.gl = oGl;
            if (oPmOn) pmSetStop(oPmStop); else pmSetOn(false);
            gleApply(); applyTrans();
          }
        })()""")
        ok(
            math_chk['dockH'] == [0.12, 0.485, 0.85]
            and math_chk['dockTr'] == [0.45, 0.65, 0.85]
            and math_chk['dockFx'] == [0.45, 0.65, 0.85]
            and math_chk['zeroDockH'] == 0.85 and math_chk['zeroDockTr'] == 0.85,
            'uvPDockA() gives hglass 0.12->0.485->0.85, tr/fxglass 0.45->0.65->0.85 & 0.85 at fxLevel zero',
            {k: math_chk[k] for k in ('dockH', 'dockTr', 'dockFx', 'zeroDockH', 'zeroDockTr')},
        )
        ok(
            math_chk['defClr'] == [0, 0, 0]
            and math_chk['clrWin'] == [0.55, 0.275, 0]
            and math_chk['clrSheet'] == 0.55 and math_chk['clrMenu'] == 0
            and abs(math_chk['clrReg'] - 0.22) < 1e-6 and math_chk['clrHvy'] == 0
            and math_chk['zeroClr'] == 0,
            'uvPClr() obeys GF_K (0 under GF 4), scales 0.55->0.275->0 for window/sheet, stays 0 for menus & zero level',
            {k: math_chk[k] for k in ('defClr', 'clrWin', 'clrSheet', 'clrMenu', 'clrReg', 'clrHvy', 'zeroClr')},
        )

        # =====================================================================
        # 3. Painted copies (UVP, uvPPaint, uvPFlats) when Settings covers #hdrcol, #fxTitle, #fxin, #tr
        # =====================================================================
        R(r"""(() => {
          window.__h23Place = () => {
            const sh = document.querySelector('#set .sheet');
            const z = ZOOM || 1;
            const rHdr = document.querySelector('#hdrcol').getBoundingClientRect();
            const rTr = document.querySelector('#tr').getBoundingClientRect();
            const rFi = document.querySelector('#fxin').getBoundingClientRect();
            const y0 = Math.max(rHdr.top + 8, rHdr.bottom - 140) / z;
            const y1 = Math.max(rTr.bottom - 4, rFi.bottom - 4) / z;
            const x0 = Math.max(8, Math.min(rHdr.left, rFi.left, rTr.left) / z + 8);
            const x1 = Math.min(innerWidth / z - 16, x0 + 760);
            sh.style.position = 'fixed';
            sh.style.margin = '0';
            sh.style.left = Math.round(x0) + 'px';
            sh.style.top = Math.round(y0) + 'px';
            sh.style.width = Math.max(520, Math.round(x1 - x0)) + 'px';
            sh.style.height = Math.max(360, Math.round(y1 - y0)) + 'px';
          };
          openSettings('appearance');
          window.__h23Place();
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(450)
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(200)

        cov = J(R, r"""(() => {
          const L0 = GLF.L && GLF.L[0];
          const watching = UV_HOOKS.paintStats().watching;
          const copies = {};
          for (const k of ['tr', 'ft', 'fi', 'hd']) {
            const T = UVP.T.find(x => x.k === k);
            const cv = T && T.cv;
            let nonZero = 0, unique = new Set();
            if (cv && cv.width > 0 && cv.height > 0) {
              const d = cv.getContext('2d').getImageData(0, 0, cv.width, cv.height).data;
              const step = Math.max(1, Math.floor((cv.width * cv.height) / 4000));
              for (let i = 0; i < d.length; i += 4 * step) {
                if (d[i + 3] > 8) {
                  nonZero++;
                  if (unique.size < 32) unique.add(((d[i] >> 4) << 8) | ((d[i + 1] >> 4) << 4) | (d[i + 2] >> 4));
                }
              }
            }
            copies[k] = {
              hasR: !!(T && T.R),
              hasCv: !!cv,
              w: cv ? cv.width : 0,
              h: cv ? cv.height : 0,
              expW: T && T.R ? Math.max(2, Math.ceil(T.R[2] * UVP.s)) : 0,
              expH: T && T.R ? Math.max(2, Math.ceil(T.R[3] * UVP.s)) : 0,
              ver: T ? (T.ver || 0) : 0,
              flatHas: !!(L0 && L0.flats && L0.flats.has('p:' + k)),
              uvpvMatch: !!(L0 && L0.uvpv && T && L0.uvpv.get('p:' + k) === T.ver),
              nonZero,
              unique: unique.size
            };
          }

          // Check live display holes cleared inside T('fi').cv
          const Tfi = UVP.T.find(x => x.k === 'fi');
          const holes = [];
          if (Tfi && Tfi.cv && Tfi.R) {
            const fg = Tfi.cv.getContext('2d'), z = ZOOM || 1, s = UVP.s;
            for (const c of document.querySelectorAll('#fxin canvas')) {
              if (!c._glfS || !UVP.live || !UVP.live.has(c._glfS)) continue;
              const r = c.getBoundingClientRect();
              if (r.width < 24 || r.height < 16) continue;
              const cx = Math.floor(((r.left + r.width / 2) / z - Tfi.R[0]) * s);
              const cy = Math.floor(((r.top + r.height / 2) / z - Tfi.R[1]) * s);
              if (cx < 2 || cy < 2 || cx >= Tfi.cv.width - 2 || cy >= Tfi.cv.height - 2) continue;
              const a = fg.getImageData(cx, cy, 1, 1).data[3];
              holes.push({ key: c._glfS, cx, cy, a });
              if (holes.length >= 4) break;
            }
          }

          return {
            glfAct: GLF.act === true,
            watching,
            uvpS: UVP.s,
            copies,
            holes,
            gxHit: typeof GXCS === 'object' ? GXCS.n.hit : null,
            gxMiss: typeof GXCS === 'object' ? GXCS.n.miss : null
          };
        })()""")
        all_four_ok = all(
            cov['copies'][k]['hasCv']
            and cov['copies'][k]['w'] == cov['copies'][k]['expW']
            and cov['copies'][k]['h'] == cov['copies'][k]['expH']
            and cov['copies'][k]['ver'] >= 1
            and cov['copies'][k]['flatHas']
            and cov['copies'][k]['uvpvMatch']
            and cov['copies'][k]['nonZero'] >= 20
            and cov['copies'][k]['unique'] >= 2
            for k in ('tr', 'ft', 'fi', 'hd')
        )
        ok(
            cov['glfAct']
            and all(k in cov['watching'] for k in ('tr', 'ft', 'fi', 'hd'))
            and all_four_ok,
            'Settings over #hdrcol/#fxTitle/#fxin/#tr watches, paints non-empty copies & registers p:tr/ft/fi/hd flats',
            {'watching': cov['watching'], 'copies': cov['copies']},
        )
        ok(
            len(cov['holes']) >= 1 and all(h['a'] == 0 for h in cov['holes']),
            'painted #fxin copy clears transparent holes for live GLF.disp device displays (no double-draw)',
            {'holes': cov['holes'], 'fiNonZero': cov['copies']['fi']['nonZero']},
        )

        # GF2 Heavy frosting scales UVP.s down to 0.35 and shrinks copy canvases; Light restores 1
        R("UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'heavy' }); gleApply(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(350)
        pg.evaluate(WAIT_FRAME)
        hvy_s = J(R, r"""(() => {
          const T = UVP.T.find(x => x.k === 'hd');
          return { s: UVP.s, w: T && T.cv ? T.cv.width : 0, expW: T && T.R ? Math.max(2, Math.ceil(T.R[2] * UVP.s)) : 0 };
        })()""")
        R("UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(350)
        pg.evaluate(WAIT_FRAME)
        lgt_s = J(R, r"""(() => {
          const T = UVP.T.find(x => x.k === 'hd');
          return { s: UVP.s, w: T && T.cv ? T.cv.width : 0, expW: T && T.R ? Math.max(2, Math.ceil(T.R[2] * UVP.s)) : 0 };
        })()""")
        ok(
            abs(hvy_s['s'] - 0.35) < 1e-6 and hvy_s['w'] == hvy_s['expW'] and hvy_s['w'] > 0
            and lgt_s['s'] == 1 and lgt_s['w'] == lgt_s['expW'] and lgt_s['w'] > hvy_s['w'],
            'GF2 Heavy frosting drops UVP.s to 0.35 and resizes copies; Light restores UVP.s=1',
            {'heavy': hvy_s, 'light': lgt_s},
        )

        # =====================================================================
        # 4. Move-no-repaint, partial-region repaint, identical-write skip, play cadence & cleanup
        # =====================================================================
        # Wait briefly so any initial full paint settles, then drag Settings in 3 steps
        pg.wait_for_timeout(200)
        R(r"""(() => {
          const snap = () => Object.fromEntries(['tr', 'ft', 'fi', 'hd'].map(k => [k, (UVP.n.by[k] && UVP.n.by[k].paint) || 0]));
          window.__h23Move0 = snap();
          const sh = document.querySelector('#set .sheet');
          window.__h23BaseL = parseFloat(sh.style.left) || 40;
          sh.style.left = (window.__h23BaseL + 12) + 'px';
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(120)
        R("document.querySelector('#set .sheet').style.left = (window.__h23BaseL + 24) + 'px'; 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(120)
        R("document.querySelector('#set .sheet').style.left = window.__h23BaseL + 'px'; 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(180)
        mv_chk = J(R, r"""(() => {
          const after = Object.fromEntries(['tr', 'ft', 'fi', 'hd'].map(k => [k, (UVP.n.by[k] && UVP.n.by[k].paint) || 0]));
          const diff = Object.fromEntries(['tr', 'ft', 'fi', 'hd'].map(k => [k, after[k] - (window.__h23Move0[k] || 0)]));
          return { before: window.__h23Move0, after, diff };
        })()""")
        ok(
            mv_chk['diff']['ft'] == 0 and mv_chk['diff']['fi'] == 0 and mv_chk['diff']['hd'] == 0,
            'moving the glass window causes 0 repaints on covered static page copies (ft, fi, hd)',
            mv_chk['diff'],
        )

        # Identical-value attribute write on #hdrin .hdr .nm (inside #hdrcol, immune to #cpuV) -> ignored
        R(r"""(() => {
          const Thd = UVP.T.find(x => x.k === 'hd');
          if (Thd) Thd.full = performance.now();
          const nm = document.querySelector('#hdrin .hdr .nm');
          if (nm) nm.setAttribute('data-uvh23', 'same');
          return 0;
        })()""")
        pg.wait_for_timeout(260)
        pg.evaluate(WAIT_FRAME)
        R(r"""(() => {
          const Thd = UVP.T.find(x => x.k === 'hd');
          window.__h23Same0 = { ver: Thd.ver, parts: Thd.parts ? Thd.parts.size : 0 };
          const nm = document.querySelector('#hdrin .hdr .nm');
          if (nm) nm.setAttribute('data-uvh23', 'same');
          return 0;
        })()""")
        pg.wait_for_timeout(220)
        pg.evaluate(WAIT_FRAME)
        same_chk = J(R, r"""(() => {
          const Thd = UVP.T.find(x => x.k === 'hd');
          const nm = document.querySelector('#hdrin .hdr .nm');
          if (nm) nm.removeAttribute('data-uvh23');
          return { v0: window.__h23Same0.ver, v1: Thd.ver, partsNow: Thd.parts ? Thd.parts.size : 0 };
        })()""")
        # Partial repaint on a small transport node (#posBars inside .lcd)
        R(r"""(() => {
          const Ttr = UVP.T.find(x => x.k === 'tr');
          if (Ttr) Ttr.full = performance.now();
          const b = UVP.n.by.tr || { paint: 0, part: 0 };
          window.__h23Part0 = { ver: Ttr.ver, part: b.part, paint: b.paint };
          const pb = document.getElementById('posBars');
          window.__h23OldPb = pb ? pb.textContent : '';
          if (pb && pb.firstChild && pb.firstChild.nodeType === 3) pb.firstChild.data = '  9. 2. 3. 120';
          else if (pb) pb.textContent = '  9. 2. 3. 120';
          return 0;
        })()""")
        pg.wait_for_timeout(300)
        pg.evaluate(WAIT_FRAME)
        part_chk = J(R, r"""(() => {
          const Ttr = UVP.T.find(x => x.k === 'tr');
          const b = UVP.n.by.tr || { paint: 0, part: 0 };
          const pb = document.getElementById('posBars');
          if (pb && window.__h23OldPb) pb.textContent = window.__h23OldPb;
          return {
            v0: window.__h23Part0.ver, v1: Ttr.ver,
            part0: window.__h23Part0.part, part1: b.part,
            paint0: window.__h23Part0.paint, paint1: b.paint
          };
        })()""")
        ok(
            same_chk['v1'] == same_chk['v0'] and same_chk['partsNow'] == 0,
            'writing an identical attribute value inside #hdrcol is ignored by MutationObserver (0 repaints)',
            same_chk,
        )
        ok(
            part_chk['v1'] > part_chk['v0'] and part_chk['part1'] > part_chk['part0'],
            'mutating #posBars triggers a partial repaint (UVP.n.by.tr.part & T.ver advance)',
            part_chk,
        )

        # Playback cadence: playing ~1.4 s updates transport/headers copy without per-frame runaway
        R("window.__h23Play0 = { tr: (UVP.n.by.tr && UVP.n.by.tr.paint) || 0, hd: (UVP.n.by.hd && UVP.n.by.hd.paint) || 0, t: performance.now() }; $('#bPlay').click(); 0")
        pg.wait_for_timeout(1400)
        play_chk = J(R, r"""(() => {
          const on = !!(play && play.on);
          const tr1 = (UVP.n.by.tr && UVP.n.by.tr.paint) || 0;
          const hd1 = (UVP.n.by.hd && UVP.n.by.hd.paint) || 0;
          const elapsed = Math.round(performance.now() - window.__h23Play0.t);
          stop();
          return {
            wasPlaying: on,
            elapsed,
            dTr: tr1 - window.__h23Play0.tr,
            dHd: hd1 - window.__h23Play0.hd
          };
        })()""")
        ok(
            play_chk['wasPlaying'] and play_chk['dTr'] >= 1 and play_chk['dTr'] <= 6 and play_chk['dHd'] <= 6,
            'while playing, covered #tr/#hd copies update at capped rate (no per-frame runaway)',
            play_chk,
        )

        # Closing Settings unwatches all copies; uvPAfter past UVP.keep frees T.cv and T.g
        R("closeSet(); dirty = true; 0")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(120)
        pg.evaluate(WAIT_FRAME)
        clean_chk = J(R, r"""(() => {
          const watchAfterClose = UV_HOOKS.paintStats().watching;
          const hadCv = UVP.T.some(t => !!t.cv);
          uvPAfter(performance.now() + UVP.keep + 500);
          const anyCvLeft = UVP.T.some(t => !!t.cv || !!t.g);
          return { watchAfterClose, hadCv, anyCvLeft, glfAct: GLF.act };
        })()""")
        ok(
            clean_chk['watchAfterClose'] == [] and clean_chk['glfAct'] is False
            and clean_chk['hadCv'] and not clean_chk['anyCvLeft'],
            'closing Settings stops all MutationObservers immediately & uvPAfter frees canvases past UVP.keep',
            clean_chk,
        )

        # =====================================================================
        # 5. Part 2: --uvga, --uvwmin, Settings boxes, window/sheet & device panels across 100 / 50 / 0 % and Solid
        # =====================================================================
        R(r"""(() => {
          UI.trans = 100;
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' });
          gleApply(); applyTrans();
          openSettings('appearance');
          // Ensure body.dvg is active by triggering dvgTick via a frame
          dvgDirty();
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(150)

        p2_dark = J(R, r"""(() => {
          const rgbaA = s => {
            const m = /rgba?\(([^)]+)\)/.exec(s || '');
            if (!m) return null;
            const p = m[1].split(/[ ,/]+/).filter(Boolean).map(parseFloat);
            return p.length > 3 ? p[3] : 1;
          };
          const H = document.documentElement;
          const sh = document.querySelector('#set .sheet');
          const sbox = document.querySelector('#setBody section:not([hidden]) .sbox') || document.querySelector('#setBody .sbox');
          const rail = document.querySelector('#fxin .dev.dvf > .devb > .dvrail');
          const face = document.querySelector('#fxin .dev.dvf.dvpic > .devb > .dvface');

          const sample = t => {
            UI.trans = t; applyTrans();
            return {
              uvga: H.style.getPropertyValue('--uvga').trim(),
              uvwmin: H.style.getPropertyValue('--uvwmin').trim(),
              sheetA: sh ? rgbaA(getComputedStyle(sh).backgroundColor) : null,
              sboxA: sbox ? rgbaA(getComputedStyle(sbox).backgroundColor) : null,
              railA: rail ? rgbaA(getComputedStyle(rail).backgroundColor) : null,
              faceA: face ? rgbaA(getComputedStyle(face).backgroundColor) : null
            };
          };
          const t100 = sample(100), t50 = sample(50), t0 = sample(0);
          UI.trans = 100; applyTrans();

          // Glass level Light
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'light' }); gleApply();
          const lvLight = {
            on: GLE.on, lv: GLE.lv,
            uvga: H.style.getPropertyValue('--uvga').trim(),
            sheetA: sh ? rgbaA(getComputedStyle(sh).backgroundColor) : null
          };

          // Glass level Solid
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'solid' }); gleApply();
          const lvSolid = {
            on: GLE.on, lv: GLE.lv,
            gls: document.body.classList.contains('gls'),
            uvga: H.style.getPropertyValue('--uvga').trim(),
            sheetA: sh ? rgbaA(getComputedStyle(sh).backgroundColor) : null,
            sboxA: sbox ? rgbaA(getComputedStyle(sbox).backgroundColor) : null
          };

          // Back to Glass
          UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply(); applyTrans();

          return {
            dvgOn: document.body.classList.contains('dvg'),
            hasSbox: !!sbox,
            hasRail: !!rail,
            hasFace: !!face,
            t100, t50, t0, lvLight, lvSolid
          };
        })()""")
        # Wait one frame after Solid check (already restored to Glass) and also check Solid stops GLF
        R("UI.gl = Object.assign({}, UI.gl || {}, { lv: 'solid' }); gleApply(); 0")
        pg.evaluate(WAIT_FRAME)
        solid_glf = J(R, "({ glfAct: GLF.act, watching: UV_HOOKS.paintStats().watching })")
        R("UI.gl = Object.assign({}, UI.gl || {}, { lv: 'glass', blur: 'light' }); gleApply(); applyTrans(); 0")
        pg.evaluate(WAIT_FRAME)

        rail_ok = (
            p2_dark['dvgOn'] and p2_dark['hasRail']
            and abs(p2_dark['t100']['railA'] - 0.36) < 0.03
            and abs(p2_dark['t50']['railA'] - 0.63) < 0.03
            and abs(p2_dark['t0']['railA'] - 0.90) < 0.03
        )
        face_ok = (not p2_dark['hasFace']) or (
            abs(p2_dark['t100']['faceA'] - 0.42) < 0.03
            and abs(p2_dark['t50']['faceA'] - 0.68) < 0.03
            and abs(p2_dark['t0']['faceA'] - 0.94) < 0.03
        )
        ok(
            p2_dark['hasSbox']
            and p2_dark['t100']['uvga'] == '0.000' and p2_dark['t100']['uvwmin'] == '0.14'
            and abs(p2_dark['t100']['sheetA'] - 0.14) < 0.03
            and abs(p2_dark['t100']['sboxA'] - 0.50) < 0.03
            and p2_dark['t50']['uvga'] == '0.500'
            and abs(p2_dark['t50']['sheetA'] - 0.50) < 0.03
            and abs(p2_dark['t50']['sboxA'] - 0.62) < 0.03
            and p2_dark['t0']['uvga'] == '1.000'
            and abs(p2_dark['t0']['sheetA'] - 1.00) < 0.03
            and abs(p2_dark['t0']['sboxA'] - 0.74) < 0.03
            and rail_ok and face_ok,
            '--uvga drives Settings sheet (0.14->0.50->1), Settings boxes (0.50->0.62->0.74) & device rails (0.36->0.63->0.90)',
            {'t100': p2_dark['t100'], 't50': p2_dark['t50'], 't0': p2_dark['t0'], 'dvgOn': p2_dark['dvgOn'], 'hasFace': p2_dark['hasFace']},
        )
        ok(
            p2_dark['lvLight']['on'] is True and p2_dark['lvLight']['lv'] == 'light'
            and p2_dark['lvLight']['uvga'] == '0.000' and abs(p2_dark['lvLight']['sheetA'] - 0.14) < 0.03
            and p2_dark['lvSolid']['on'] is False and p2_dark['lvSolid']['lv'] == 'solid'
            and p2_dark['lvSolid']['gls'] is True and p2_dark['lvSolid']['uvga'] == '1.000'
            and abs(p2_dark['lvSolid']['sheetA'] - 1.00) < 0.03
            and abs(p2_dark['lvSolid']['sboxA'] - 0.74) < 0.03
            and solid_glf['glfAct'] is False and solid_glf['watching'] == [],
            'Glass level Light keeps --uvga active; Solid forces --uvga=1, solid sheet/boxes, GLF off & 0 watchers',
            {'light': p2_dark['lvLight'], 'solid': p2_dark['lvSolid'], 'solidGlf': solid_glf},
        )

        # =====================================================================
        # 6. Part 2: Light-theme readability (uvLum, uvInk, UV_HOOKS.ink, --uvwmin = 0.7)
        # =====================================================================
        lum_chk = J(R, r"""({
          black: uvLum('#000000'),
          white: uvLum('#ffffff'),
          chartLane: uvLum('#F7F2E8'),
          darkInk: uvLum('#18191B'),
          bad: uvLum('not-a-hex')
        })""")
        ok(
            lum_chk['black'] == 0 and abs(lum_chk['white'] - 1) < 1e-6
            and lum_chk['chartLane'] > 0.85 and lum_chk['darkInk'] < 0.02
            and lum_chk['bad'] is None,
            'uvLum() computes sRGB relative luminance accurately and returns null on invalid input',
            lum_chk,
        )

        light_id = J(R, r"""(() => {
          if (typeof TM_HOOKS !== 'object' || typeof lfTmPick !== 'function') return null;
          if (typeof TM_THEMES === 'object' && TM_THEMES.chart && TM_THEMES.chart.sets && TM_THEMES.chart.sets.light) return 'chart';
          const lt = TM_HOOKS.list().find(x => x.modes.includes('light'));
          return lt ? lt.id : null;
        })()""")
        if light_id:
            R(f"lfTmPick({json.dumps(light_id)}, 'light'); UI.trans = 100; UI.gl = Object.assign({{}}, UI.gl || {{}}, {{ lv: 'glass', blur: 'light' }}); gleApply(); applyTrans(); 0")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(150)
            lt_chk = J(R, r"""(() => {
              const parseRgb = s => {
                const m = /rgba?\(([^)]+)\)/.exec(s || '');
                if (!m) return null;
                const p = m[1].split(/[ ,/]+/).filter(Boolean).map(parseFloat);
                return { r: p[0], g: p[1], b: p[2], a: p.length > 3 ? p[3] : 1 };
              };
              const rgbLum = c => {
                if (!c) return null;
                const f = x => { x /= 255; return x <= 0.04045 ? x / 12.92 : Math.pow((x + 0.055) / 1.055, 2.4); };
                return 0.2126 * f(c.r) + 0.7152 * f(c.g) + 0.0722 * f(c.b);
              };
              const H = document.documentElement;
              const sh = document.querySelector('#set .sheet');
              const nm = document.querySelector('#hdrin .hdr:not(.sel) .nm');
              const nmSel = document.querySelector('#hdrin .hdr.sel .nm');

              const at100 = {
                tmLight: H.classList.contains('tm-light'),
                uvwmin: H.style.getPropertyValue('--uvwmin').trim(),
                sheetA: sh ? parseRgb(getComputedStyle(sh).backgroundColor).a : null,
                hook: UV_HOOKS.ink(),
                nmLum: nm ? rgbLum(parseRgb(getComputedStyle(nm).color)) : null,
                nmSelLum: nmSel ? rgbLum(parseRgb(getComputedStyle(nmSel).color)) : null
              };

              UI.trans = 0; applyTrans();
              const at0 = {
                uvwmin: H.style.getPropertyValue('--uvwmin').trim(),
                sheetA: sh ? parseRgb(getComputedStyle(sh).backgroundColor).a : null,
                hook: UV_HOOKS.ink(),
                nmLum: nm ? rgbLum(parseRgb(getComputedStyle(nm).color)) : null
              };

              // Back to Orbit dark
              lfTmPick('orbit', 'dark');
              UI.trans = 100; applyTrans();
              const backDark = {
                tmLight: H.classList.contains('tm-light'),
                uvwmin: H.style.getPropertyValue('--uvwmin').trim(),
                sheetA: sh ? parseRgb(getComputedStyle(sh).backgroundColor).a : null,
                hook: UV_HOOKS.ink()
              };
              return { at100, at0, backDark };
            })()""")
            ok(
                lt_chk['at100']['tmLight'] is True
                and lt_chk['at100']['uvwmin'] == '0.7'
                and abs(lt_chk['at100']['sheetA'] - 0.70) < 0.03
                and lt_chk['at100']['hook']['ink'] is True
                and lt_chk['at100']['hook']['sel'] is True
                and lt_chk['at100']['nmLum'] is not None and lt_chk['at100']['nmLum'] < 0.2
                and lt_chk['at100']['nmSelLum'] is not None and lt_chk['at100']['nmSelLum'] < 0.2,
                'light theme at 100%: --uvwmin=0.7 keeps Settings tint (~0.70) & uvInk switches header names to dark ink',
                lt_chk['at100'],
            )
            ok(
                lt_chk['at0']['hook']['ink'] is False
                and lt_chk['at0']['hook']['sel'] is False
                and abs(lt_chk['at0']['sheetA'] - 1.00) < 0.03
                and lt_chk['at0']['nmLum'] is not None and lt_chk['at0']['nmLum'] > 0.5
                and lt_chk['backDark']['tmLight'] is False
                and lt_chk['backDark']['uvwmin'] == '0.14'
                and abs(lt_chk['backDark']['sheetA'] - 0.14) < 0.03
                and lt_chk['backDark']['hook']['ink'] is False,
                'light theme at 0% drops uvink back to light text; returning to dark theme restores --uvwmin=0.14',
                {'at0': lt_chk['at0'], 'backDark': lt_chk['backDark']},
            )

        # =====================================================================
        # 7. 90% scale (ZOOM=0.9), GXCS style-cache epoch & clean restoration
        # =====================================================================
        R(r"""(() => {
          window.__h23Ep0 = typeof GXCS === 'object' ? GXCS.ep : null;
          UI.scale = 90; applyScale();
          window.__h23Place();
          dirty = true;
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(350)
        pg.evaluate(WAIT_FRAME)
        sc_chk = J(R, r"""(() => {
          const L0 = GLF.L && GLF.L[0];
          const okCopies = ['tr', 'ft', 'fi', 'hd'].every(k => {
            const T = UVP.T.find(x => x.k === k);
            return !!(T && T.cv && T.R && T.cv.width === Math.max(2, Math.ceil(T.R[2] * UVP.s)) && L0 && L0.flats.has('p:' + k));
          });
          return {
            zoom: ZOOM,
            ep0: window.__h23Ep0,
            ep1: typeof GXCS === 'object' ? GXCS.ep : null,
            okCopies,
            watching: UV_HOOKS.paintStats().watching
          };
        })()""")
        ok(
            abs(sc_chk['zoom'] - 0.9) < 0.01
            and sc_chk['okCopies']
            and (sc_chk['ep0'] is None or sc_chk['ep1'] > sc_chk['ep0']),
            '90% UI scale keeps painted page copies sized cleanly in engine units and invalidates GXCS cache',
            sc_chk,
        )

        # Restore all saved state
        R(r"""(() => {
          stop();
          closeSet();
          const sv = window.__h23Save;
          if (!sv) return 0;
          const sh = document.querySelector('#set .sheet');
          if (sh) {
            if (sv.shStyle == null) sh.removeAttribute('style');
            else sh.setAttribute('style', sv.shStyle);
          }
          if (sv.tmId && typeof lfTmPick === 'function') lfTmPick(sv.tmId, sv.tmMode || 'dark');
          UI.scale = sv.scale; applyScale();
          UI.trans = sv.trans;
          UI.gl = sv.gl;
          UI.tracksRight = sv.tracksRight;
          applyLayout();
          if (sv.selT) selectTrack(sv.selT);
          if (sv.pmOn) pmSetStop(sv.pmStop); else pmSetOn(false);
          gleApply(); applyTrans();
          layoutRows(); renderHeaders(); renderFx();
          dirty = true;
          for (const k of ['__h23Save', '__h23Place', '__h23Move0', '__h23BaseL', '__h23Same0', '__h23Part0', '__h23OldPb', '__h23Play0', '__h23Ep0']) {
            delete window[k];
          }
          return 0;
        })()""")
        pg.evaluate(WAIT_FRAME)

        ok(len(logs) == 0, 'zero console errors or page errors', logs[:5])
        b.close()

    print(f"\nSUMMARY: {N[0] - len(FAIL)}/{N[0]} passed" + ('' if not FAIL else f" ({len(FAIL)} FAILED)"))
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
