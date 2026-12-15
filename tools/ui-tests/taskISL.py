#!/usr/bin/env python3
# for: task GEM-63
# target: task ISZ (14 Dec 2026, v1.472) & task ISL (14-15 Dec 2026, v1.473/v1.485/v1.486: Interface size slider redesign, see-through Settings while dragging, resize on release only, ISL.txt performance report line)
"""Task ISZ & task ISL (Interface size slider redesign, see-through drag fade & resize on release):
   - Presence & clean boot state:
     * ISZ (on, fill, init), ISL (on, win, begin, input, unfade, real, txt, init), applyScale,
       syncLook, lfAutoScale, ltpMore, SFB.open, SFB.show, tmApply are all defined.
     * Style sheets #iszCss and #islCss exist in <head>; html has class 'isz'; #setScale has no
       'list' attribute (native datalist ticks stripped by ISZ.init).
     * Initial ISL state: a=false, n=0, card=null, no .islDrag on #set, ISL.txt() reports
       'Interface size (task ISL): not changed since the app started', and ltpMore(null)
       includes ISL.txt().
   - Task ISZ layout, typography & fill calculation in Settings > Look > Theme:
     * .stfsc card is visible at the top of Look > Theme with <h4>, #setScale, and #setScaleO.
     * ST8 COMPUTER badge (.stfsc > h4 .st8t) and the 75%/200% end spans (.row.trow > span)
       are hidden (display: none), leaving only ONE visible value readout (#setScaleO).
     * <h4>, #setScale, and #setScaleO align on one horizontal centre line; #setScaleO uses
       tabular-nums and min-width >= 58 px.
     * ISZ.fill() (and syncLook wrapper) writes exact --iszp calc() strings across 75..200 %.
     * Light theme (tmApply('chart') -> html.isz.tm-light) switches h4 opacity to 1 and applies
       light #setScaleO surface/ink; restoring the dark theme restores dark opacity (0.82).
   - Task ISL live mouse drag (see-through Settings + no mid-drag resize + single resize on release):
     * Dragging #setScale from 100 % toward 150 % activates ISL.a=true, #set.islDrag, and
       .stfsc.islCard while updating #setScaleO and --iszp live.
     * Mid-drag: #set .setw computed visibility is 'hidden', .stfsc.islCard / #setScale /
       #setScaleO stay 'visible', #set backdrop is transparent, and NO mid-drag resize occurs
       (ZOOM=1, html.style.zoom='1', ISL.n=0, body.style.transform='').
     * On mouse release: ISL.a=false, .islDrag and .islCard removed, #set .setw visible again,
       real resize runs once (ISL.n=1, ZOOM=UI.scale/100, html.style.zoom matches,
       body.style.height matches calc(100dvh / ZOOM), ISL.ms >= 0, ISL.txt() & ltpMore updated).
   - Keyboard arrows (ArrowRight / ArrowLeft) on focused #setScale:
     * Step by +/-5 %, update #setScaleO and --iszp, run ISL.real() cleanly without getting
       stuck faded (ISL.a=false, no .islDrag, ZOOM matches).
   - Double-click reset (DCR on #setScale):
     * Resets scale to lfAutoScale(), sets UI.scaleAuto=true, updates readout & --iszp, runs
       ISL.real(), and leaves Settings unfaded.
   - Window blur safety unfade:
     * Active drag state (ISL.begin()) is cleanly cleared by window 'blur' (ISL.a=false,
       .islDrag and .islCard removed, #set .setw visible again).
   - Kill switches (UI.islX=false and UI.iszX=false):
     * UI.islX=false disables drag fade on input, appends ' (fade off)' to ISL.txt(), and still
       resizes on change.
     * UI.iszX=false + ISZ.init() removes html.isz so old end numbers and COMPUTER badge return;
       re-enabling restores html.isz and hides them again.
   - Clean teardown & zero console or page errors.
   python3 tools/ui-tests/taskISL.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const ISZ=' not in SRC or 'const ISL=' not in SRC:
    print('task ISZ/ISL (Interface size slider & drag fade) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
INIT = r"""(() => {
  if (!sessionStorage.getItem('isli')) {
    sessionStorage.setItem('isli', '1');
    localStorage.setItem('audiolab-ui', JSON.stringify({
      order: ['arr', 'fx', 'tr', 'map'],
      splash: false,
      lat3: 1,
      glassChecked: 1,
      wsShow: false,
      p1pAuto: false,
      scale: 100,
      scaleAuto: false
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


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run('typeof ISZ===\"object\"&&typeof ISL===\"object\"&&typeof SFB===\"object\"')}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def boot(p):
    b = p.chromium.launch(args=ARGS)
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and '404' not in m.text
            and 'Failed to load resource' not in m.text
            and 'fetching the script' not in m.text
            and 'icons.json' not in m.text
            and 'native' not in m.text.lower()
        ):
            logs.append(m.type + ': ' + m.text[:240])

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
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded')
    wait_ready(pg)
    R = lambda code: pg.evaluate("c=>AudioLab.run(c)", code)
    return b, pg, logs, R


def main():
    with sync_playwright() as p:
        b, pg, logs, R = boot(p)
        try:
            # --------------------------------------------------------------
            # 1. Presence & initial boot state
            # --------------------------------------------------------------
            init_st = J(R, r"""(() => {
              const i = document.getElementById('setScale');
              const setEl = document.getElementById('set');
              const txt = ISL.txt();
              const more = typeof ltpMore === 'function' ? ltpMore(null) : [];
              return {
                syms: {
                  ISZ: typeof ISZ === 'object' && typeof ISZ.on === 'function' && typeof ISZ.fill === 'function' && typeof ISZ.init === 'function',
                  ISL: typeof ISL === 'object' && typeof ISL.on === 'function' && typeof ISL.win === 'function'
                    && typeof ISL.begin === 'function' && typeof ISL.input === 'function'
                    && typeof ISL.unfade === 'function' && typeof ISL.real === 'function'
                    && typeof ISL.txt === 'function' && typeof ISL.init === 'function',
                  applyScale: typeof applyScale === 'function',
                  syncLook: typeof syncLook === 'function',
                  lfAutoScale: typeof lfAutoScale === 'function',
                  ltpMore: typeof ltpMore === 'function',
                  SFB: typeof SFB === 'object' && typeof SFB.open === 'function' && typeof SFB.show === 'function',
                  tmApply: typeof tmApply === 'function',
                },
                iszCss: !!document.getElementById('iszCss'),
                islCss: !!document.getElementById('islCss'),
                htmlIsz: document.documentElement.classList.contains('isz'),
                iszOn: ISZ.on(),
                islOn: ISL.on(),
                hasListAttr: i ? i.hasAttribute('list') : null,
                islA: ISL.a,
                islN: ISL.n,
                islCard: ISL.card !== null,
                setDrag: setEl ? setEl.classList.contains('islDrag') : null,
                txt,
                inReport: more.indexOf(txt) >= 0,
              };
            })()""")
            ok(
                all(init_st['syms'].values()) and init_st['iszCss'] and init_st['islCss'],
                'ISZ, ISL, style sheets (#iszCss, #islCss) and Settings helpers are installed',
                init_st['syms'],
            )
            ok(
                init_st['htmlIsz'] is True
                and init_st['iszOn'] is True
                and init_st['islOn'] is True
                and init_st['hasListAttr'] is False,
                'boot enables html.isz, ISZ.on(), ISL.on() and strips native list attribute from #setScale',
                init_st,
            )
            ok(
                init_st['islA'] is False
                and init_st['islN'] == 0
                and init_st['islCard'] is False
                and init_st['setDrag'] is False
                and init_st['txt'] == 'Interface size (task ISL): not changed since the app started'
                and init_st['inReport'] is True,
                'initial ISL state is idle and ltpMore() includes the untouched ISL.txt() line',
                (init_st['islA'], init_st['islN'], init_st['txt'], init_st['inReport']),
            )

            # --------------------------------------------------------------
            # 2. Task ISZ layout, hidden marks/ends, alignment, --iszp fill & light theme
            # --------------------------------------------------------------
            R(r"""(() => {
              window.__islOrigTheme = UI.tmTheme || 'orbit';
              UI.scale = 100;
              UI.scaleAuto = false;
              applyScale();
              SFB.open();
              SFB.show('look', 'theme');
              syncLook();
            })()""")
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(120)

            isz_lay = J(R, r"""(() => {
              const card = document.querySelector('#setBody .stfsc');
              const h4 = card && card.querySelector(':scope > h4');
              const badge = h4 && h4.querySelector('.st8t');
              const spans = card ? [...card.querySelectorAll('.scalecard .row.trow > span')] : [];
              const sl = document.getElementById('setScale');
              const out = document.getElementById('setScaleO');
              const cs = el => el ? getComputedStyle(el) : null;
              const rc = el => { const r = el.getBoundingClientRect(); return { x: r.left, y: r.top, w: r.width, h: r.height, cy: r.top + r.height / 2 }; };
              return {
                cardVisible: !!(card && card.offsetWidth > 200 && card.offsetHeight >= 44),
                h4Text: h4 ? h4.textContent.trim() : '',
                h4Opacity: h4 ? parseFloat(cs(h4).opacity) : null,
                badgePresent: !!badge,
                badgeDisplay: badge ? cs(badge).display : null,
                spanCount: spans.length,
                spanDisplays: spans.map(s => cs(s).display),
                outText: out ? out.textContent.trim() : '',
                outDisplay: out ? cs(out).display : '',
                outMinW: out ? parseFloat(cs(out).minWidth) : 0,
                outTabNum: out ? cs(out).fontVariantNumeric : '',
                outBgDark: out ? cs(out).backgroundColor : '',
                h4Rect: h4 ? rc(h4) : null,
                slRect: sl ? rc(sl) : null,
                outRect: out ? rc(out) : null,
              };
            })()""")
            ok(
                isz_lay['cardVisible']
                and 'Interface size' in isz_lay['h4Text']
                and isz_lay['outText'] == '100%'
                and isz_lay['outDisplay'] != 'none'
                and isz_lay['outMinW'] >= 58
                and 'tabular-nums' in isz_lay['outTabNum'],
                'Settings > Look > Theme shows the redesigned Interface size card with tabular-nums value box',
                isz_lay,
            )
            ok(
                isz_lay['spanCount'] == 2
                and all(d == 'none' for d in isz_lay['spanDisplays'])
                and (not isz_lay['badgePresent'] or isz_lay['badgeDisplay'] == 'none'),
                'ISZ hides the 75%/200% end numbers and the COMPUTER badge so only one value shows',
                (isz_lay['badgePresent'], isz_lay['badgeDisplay'], isz_lay['spanDisplays']),
            )
            cy_vals = [
                isz_lay['h4Rect']['cy'],
                isz_lay['slRect']['cy'],
                isz_lay['outRect']['cy'],
            ]
            ok(
                max(cy_vals) - min(cy_vals) <= 4.0,
                'label, slider and value box align on one horizontal centre line (within 4 px)',
                [round(v, 2) for v in cy_vals],
            )

            # Check --iszp fill calculation across all 6 canonical values via syncLook()
            fills = J(R, r"""(() => {
              const sl = document.getElementById('setScale');
              const out = document.getElementById('setScaleO');
              const vals = [75, 100, 125, 150, 175, 200];
              const res = [];
              for (const v of vals) {
                UI.scale = v;
                syncLook();
                const p = (v - 75) / 125;
                const exp = 'calc(' + (p * 100).toFixed(2) + '% - ' + (p * 16).toFixed(1) + 'px + 8px)';
                res.push({
                  v,
                  got: sl.style.getPropertyValue('--iszp'),
                  exp,
                  out: out.textContent.trim(),
                });
              }
              UI.scale = 100;
              syncLook();
              return res;
            })()""")
            ok(
                all(r['got'] == r['exp'] and r['out'] == f"{r['v']}%" for r in fills),
                'ISZ.fill() via syncLook() sets exact --iszp track fill and readout from 75% to 200%',
                fills,
            )

            # Check light theme overrides (html.isz.tm-light)
            light_st = J(R, r"""(() => {
              tmApply('chart', { quiet: true });
              const h4 = document.querySelector('#setBody .stfsc > h4');
              const out = document.getElementById('setScaleO');
              const light = {
                tmLight: document.documentElement.classList.contains('tm-light'),
                h4Opacity: h4 ? parseFloat(getComputedStyle(h4).opacity) : null,
                outBg: out ? getComputedStyle(out).backgroundColor : '',
              };
              tmApply(window.__islOrigTheme || 'orbit', { quiet: true });
              const dark = {
                tmLight: document.documentElement.classList.contains('tm-light'),
                h4Opacity: h4 ? parseFloat(getComputedStyle(h4).opacity) : null,
                outBg: out ? getComputedStyle(out).backgroundColor : '',
              };
              return { light, dark };
            })()""")
            ok(
                light_st['light']['tmLight'] is True
                and abs(light_st['light']['h4Opacity'] - 1.0) < 0.01
                and light_st['light']['outBg'] != light_st['dark']['outBg']
                and light_st['dark']['tmLight'] is False
                and abs(light_st['dark']['h4Opacity'] - 0.82) < 0.02,
                'light theme (html.isz.tm-light) switches label opacity to 1 and light value-box styling, and restores dark',
                light_st,
            )

            # --------------------------------------------------------------
            # 3. Task ISL live mouse drag: see-through Settings, NO mid-drag resize, resize on release
            # --------------------------------------------------------------
            geom = J(R, r"""(() => {
              ISL.n = 0;
              ISL.ms = 0;
              UI.scale = 100;
              UI.scaleAuto = false;
              applyScale();
              syncLook();
              const sl = document.getElementById('setScale');
              sl.scrollIntoView({ block: 'center' });
              const r = sl.getBoundingClientRect();
              return {
                x: r.left,
                y: r.top,
                w: r.width,
                h: r.height,
                zoom: document.documentElement.style.zoom,
                ZOOM,
              };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                geom['w'] > 120 and geom['h'] > 10 and geom['ZOOM'] == 1 and geom['zoom'] == '1',
                'pre-drag slider geometry ready at 100% zoom',
                geom,
            )

            fx = lambda v: geom['x'] + 8.0 + (geom['w'] - 16.0) * (v - 75.0) / 125.0
            cy = geom['y'] + geom['h'] / 2.0

            pg.mouse.move(fx(100), cy)
            pg.mouse.down()
            for v in range(105, 151, 5):
                pg.mouse.move(fx(v), cy)
                pg.wait_for_timeout(16)
            pg.evaluate(WAIT_FRAME)

            mid = J(R, r"""(() => {
              const w = document.getElementById('set');
              const setw = w && w.querySelector('.setw');
              const card = document.querySelector('#setBody .stfsc');
              const sl = document.getElementById('setScale');
              const out = document.getElementById('setScaleO');
              const val = +sl.value;
              const p = (val - 75) / 125;
              const expFill = 'calc(' + (p * 100).toFixed(2) + '% - ' + (p * 16).toFixed(1) + 'px + 8px)';
              return {
                val,
                uiScale: UI.scale,
                outText: out.textContent.trim(),
                fill: sl.style.getPropertyValue('--iszp'),
                expFill,
                islA: ISL.a,
                islN: ISL.n,
                islCardIsStfsc: ISL.card === card,
                setHasDrag: w.classList.contains('islDrag'),
                cardHasCls: card.classList.contains('islCard'),
                setBg: getComputedStyle(w).backgroundColor,
                setwVis: getComputedStyle(setw).visibility,
                cardVis: getComputedStyle(card).visibility,
                slVis: getComputedStyle(sl).visibility,
                outVis: getComputedStyle(out).visibility,
                htmlZoom: document.documentElement.style.zoom,
                ZOOM,
                bodyTf: document.body.style.transform,
              };
            })()""")
            ok(
                mid['val'] >= 135
                and mid['uiScale'] == mid['val']
                and mid['outText'] == f"{mid['val']}%"
                and mid['fill'] == mid['expFill'],
                'mid-drag updates slider value, readout and --iszp fill live',
                (mid['val'], mid['uiScale'], mid['outText'], mid['fill']),
            )
            ok(
                mid['islA'] is True
                and mid['setHasDrag'] is True
                and mid['cardHasCls'] is True
                and mid['islCardIsStfsc'] is True
                and mid['setwVis'] == 'hidden'
                and mid['cardVis'] == 'visible'
                and mid['slVis'] == 'visible'
                and mid['outVis'] == 'visible'
                and mid['setBg'] in ('rgba(0, 0, 0, 0)', 'transparent'),
                'mid-drag makes Settings see-through (.islDrag hides .setw, .islCard keeps Interface size card visible)',
                (mid['islA'], mid['setHasDrag'], mid['setwVis'], mid['cardVis'], mid['setBg']),
            )
            ok(
                mid['ZOOM'] == 1
                and mid['htmlZoom'] == '1'
                and mid['islN'] == 0
                and mid['bodyTf'] == '',
                'mid-drag performs NO resize and NO body stretch transform (resize on release only)',
                (mid['ZOOM'], mid['htmlZoom'], mid['islN'], mid['bodyTf']),
            )

            # Release mouse -> unfade + single real resize
            pg.mouse.up()
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(160)

            rel = J(R, r"""(() => {
              const w = document.getElementById('set');
              const setw = w && w.querySelector('.setw');
              const txt = ISL.txt();
              const more = ltpMore(null);
              return {
                val: +document.getElementById('setScale').value,
                uiScale: UI.scale,
                islA: ISL.a,
                islN: ISL.n,
                islMs: ISL.ms,
                islCardNull: ISL.card === null,
                setHasDrag: w.classList.contains('islDrag'),
                anyCardCls: !!document.querySelector('.islCard'),
                setwVis: getComputedStyle(setw).visibility,
                ZOOM,
                htmlZoom: document.documentElement.style.zoom,
                bodyH: document.body.style.height,
                txt,
                inReport: more.indexOf(txt) >= 0,
              };
            })()""")
            exp_zoom = rel['uiScale'] / 100.0
            ok(
                rel['islA'] is False
                and rel['setHasDrag'] is False
                and rel['islCardNull'] is True
                and rel['anyCardCls'] is False
                and rel['setwVis'] == 'visible',
                'releasing the slider unfades Settings cleanly and restores .setw visibility',
                (rel['islA'], rel['setHasDrag'], rel['islCardNull'], rel['setwVis']),
            )
            ok(
                rel['islN'] == 1
                and abs(rel['ZOOM'] - exp_zoom) < 1e-6
                and abs(float(rel['htmlZoom']) - exp_zoom) < 1e-6
                and f"/ {rel['htmlZoom']}" in rel['bodyH'],
                'releasing the slider runs exactly one real resize (ISL.n=1, ZOOM and body height updated)',
                (rel['islN'], rel['uiScale'], rel['ZOOM'], rel['htmlZoom'], rel['bodyH']),
            )
            ok(
                isinstance(rel['islMs'], (int, float))
                and rel['islMs'] >= 0
                and 'last resize took' in rel['txt']
                and '(1 since the app started)' in rel['txt']
                and f"size {rel['uiScale']} %" in rel['txt']
                and '(fade off)' not in rel['txt']
                and rel['inReport'] is True,
                'ISL.ms and ISL.txt() record the resize duration/count/size and appear in ltpMore()',
                (rel['islMs'], rel['txt'], rel['inReport']),
            )

            # --------------------------------------------------------------
            # 4. Keyboard adjustment (ArrowRight / ArrowLeft)
            # --------------------------------------------------------------
            R("document.getElementById('setScale').focus()")
            before_key = rel['uiScale']
            pg.keyboard.press('ArrowRight')
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(100)
            after_right = J(R, r"""(() => ({
              val: +document.getElementById('setScale').value,
              uiScale: UI.scale,
              out: document.getElementById('setScaleO').textContent.trim(),
              islA: ISL.a,
              islN: ISL.n,
              setDrag: document.getElementById('set').classList.contains('islDrag'),
              ZOOM,
            }))()""")
            ok(
                after_right['val'] == min(200, before_key + 5)
                and after_right['uiScale'] == after_right['val']
                and after_right['out'] == f"{after_right['val']}%"
                and after_right['islA'] is False
                and after_right['setDrag'] is False
                and after_right['islN'] == 2
                and abs(after_right['ZOOM'] - after_right['val'] / 100.0) < 1e-6,
                'ArrowRight steps scale by +5%, resizes once, and leaves Settings unfaded',
                after_right,
            )

            pg.keyboard.press('ArrowLeft')
            pg.evaluate(WAIT_FRAME)
            pg.wait_for_timeout(100)
            after_left = J(R, r"""(() => ({
              val: +document.getElementById('setScale').value,
              uiScale: UI.scale,
              islA: ISL.a,
              islN: ISL.n,
              setDrag: document.getElementById('set').classList.contains('islDrag'),
              ZOOM,
            }))()""")
            ok(
                after_left['val'] == before_key
                and after_left['uiScale'] == before_key
                and after_left['islA'] is False
                and after_left['setDrag'] is False
                and after_left['islN'] == 3
                and abs(after_left['ZOOM'] - before_key / 100.0) < 1e-6,
                'ArrowLeft steps scale back by -5%, resizes once, and leaves Settings unfaded',
                after_left,
            )

            # --------------------------------------------------------------
            # 5. Double-click reset (DCR on #setScale)
            # --------------------------------------------------------------
            dcr = J(R, r"""(() => {
              const auto = lfAutoScale();
              const sl = document.getElementById('setScale');
              if (+sl.value === auto) {
                UI.scale = auto === 140 ? 120 : 140;
                UI.scaleAuto = false;
                applyScale();
                syncLook();
              }
              const n0 = ISL.n;
              sl.dispatchEvent(new MouseEvent('dblclick', { bubbles: true, cancelable: true }));
              const p = (auto - 75) / 125;
              const expFill = 'calc(' + (p * 100).toFixed(2) + '% - ' + (p * 16).toFixed(1) + 'px + 8px)';
              return {
                auto,
                val: +sl.value,
                uiScale: UI.scale,
                scaleAuto: UI.scaleAuto,
                out: document.getElementById('setScaleO').textContent.trim(),
                fill: sl.style.getPropertyValue('--iszp'),
                expFill,
                islA: ISL.a,
                islNDelta: ISL.n - n0,
                setDrag: document.getElementById('set').classList.contains('islDrag'),
                ZOOM,
              };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                dcr['val'] == dcr['auto']
                and dcr['uiScale'] == dcr['auto']
                and dcr['scaleAuto'] is True
                and dcr['out'] == f"{dcr['auto']}%"
                and dcr['fill'] == dcr['expFill']
                and dcr['islA'] is False
                and dcr['setDrag'] is False
                and dcr['islNDelta'] == 1
                and abs(dcr['ZOOM'] - dcr['auto'] / 100.0) < 1e-6,
                'double-clicking #setScale resets to lfAutoScale(), sets UI.scaleAuto=true, updates --iszp, and unfades',
                dcr,
            )

            # --------------------------------------------------------------
            # 6. Window blur safety unfade
            # --------------------------------------------------------------
            blur_st = J(R, r"""(() => {
              const w = document.getElementById('set');
              const setw = w.querySelector('.setw');
              ISL.begin();
              const during = {
                a: ISL.a,
                drag: w.classList.contains('islDrag'),
                card: !!document.querySelector('.islCard'),
                setwVis: getComputedStyle(setw).visibility,
              };
              window.dispatchEvent(new Event('blur'));
              const after = {
                a: ISL.a,
                drag: w.classList.contains('islDrag'),
                card: !!document.querySelector('.islCard'),
                cardNull: ISL.card === null,
                setwVis: getComputedStyle(setw).visibility,
              };
              return { during, after };
            })()""")
            ok(
                blur_st['during']['a'] is True
                and blur_st['during']['drag'] is True
                and blur_st['during']['card'] is True
                and blur_st['during']['setwVis'] == 'hidden'
                and blur_st['after']['a'] is False
                and blur_st['after']['drag'] is False
                and blur_st['after']['card'] is False
                and blur_st['after']['cardNull'] is True
                and blur_st['after']['setwVis'] == 'visible',
                'window blur clears an active drag fade (ISL.a=false, .islDrag and .islCard removed)',
                blur_st,
            )

            # --------------------------------------------------------------
            # 7. Kill switches: UI.islX = false and UI.iszX = false
            # --------------------------------------------------------------
            ks_isl = J(R, r"""(() => {
              UI.islX = false;
              const onOff = ISL.on();
              const txtOff = ISL.txt();
              const sl = document.getElementById('setScale');
              const w = document.getElementById('set');
              const n0 = ISL.n;
              const z0 = ZOOM;
              sl.value = '130';
              sl.dispatchEvent(new Event('input', { bubbles: true }));
              const afterInput = {
                uiScale: UI.scale,
                out: document.getElementById('setScaleO').textContent.trim(),
                islA: ISL.a,
                setDrag: w.classList.contains('islDrag'),
                zoomSame: ZOOM === z0,
              };
              sl.dispatchEvent(new Event('change', { bubbles: true }));
              const afterChange = {
                islNDelta: ISL.n - n0,
                ZOOM,
                islA: ISL.a,
              };
              delete UI.islX;
              return { onOff, txtOff, afterInput, afterChange, onBack: ISL.on() };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                ks_isl['onOff'] is False
                and ks_isl['txtOff'].endswith(' (fade off)')
                and ks_isl['afterInput']['uiScale'] == 130
                and ks_isl['afterInput']['out'] == '130%'
                and ks_isl['afterInput']['islA'] is False
                and ks_isl['afterInput']['setDrag'] is False
                and ks_isl['afterInput']['zoomSame'] is True
                and ks_isl['afterChange']['islNDelta'] == 1
                and abs(ks_isl['afterChange']['ZOOM'] - 1.3) < 1e-6
                and ks_isl['onBack'] is True,
                'UI.islX=false disables drag fade and tags ISL.txt() with (fade off) while keeping resize on release',
                ks_isl,
            )

            ks_isz = J(R, r"""(() => {
              const card = document.querySelector('#setBody .stfsc');
              const spans = [...card.querySelectorAll('.scalecard .row.trow > span')];
              const badge = card.querySelector(':scope > h4 .st8t');
              UI.iszX = false;
              ISZ.init();
              const off = {
                on: ISZ.on(),
                htmlIsz: document.documentElement.classList.contains('isz'),
                spanDisplays: spans.map(s => getComputedStyle(s).display),
                badgeDisplay: badge ? getComputedStyle(badge).display : null,
              };
              delete UI.iszX;
              ISZ.init();
              const on = {
                on: ISZ.on(),
                htmlIsz: document.documentElement.classList.contains('isz'),
                spanDisplays: spans.map(s => getComputedStyle(s).display),
                badgeDisplay: badge ? getComputedStyle(badge).display : null,
              };
              return { off, on };
            })()""")
            ok(
                ks_isz['off']['on'] is False
                and ks_isz['off']['htmlIsz'] is False
                and all(d != 'none' for d in ks_isz['off']['spanDisplays'])
                and (ks_isz['off']['badgeDisplay'] is None or ks_isz['off']['badgeDisplay'] != 'none')
                and ks_isz['on']['on'] is True
                and ks_isz['on']['htmlIsz'] is True
                and all(d == 'none' for d in ks_isz['on']['spanDisplays'])
                and (ks_isz['on']['badgeDisplay'] is None or ks_isz['on']['badgeDisplay'] == 'none'),
                'UI.iszX=false + ISZ.init() restores the old slider chrome and re-enabling restores html.isz',
                ks_isz,
            )

            # --------------------------------------------------------------
            # 8. Clean teardown & zero console or page errors
            # --------------------------------------------------------------
            closed = J(R, r"""(() => {
              delete UI.islX;
              delete UI.iszX;
              UI.scale = 100;
              UI.scaleAuto = false;
              applyScale();
              syncLook();
              saveUINow();
              delete window.__islOrigTheme;
              const x = document.getElementById('setX');
              if (x) x.click();
              return {
                hidden: document.getElementById('set').hidden,
                ZOOM,
                islA: ISL.a,
              };
            })()""")
            pg.evaluate(WAIT_FRAME)
            ok(
                closed['hidden'] is True and closed['ZOOM'] == 1 and closed['islA'] is False,
                'clean teardown restores 100% zoom and closes Settings',
                closed,
            )
            ok(len(logs) == 0, 'zero console or page errors', logs[:5])
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed', flush=True)
    if FAIL:
        print('FAILED:', FAIL, flush=True)
        sys.exit(1)


if __name__ == '__main__':
    main()
