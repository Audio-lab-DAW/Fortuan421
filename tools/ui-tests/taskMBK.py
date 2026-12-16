#!/usr/bin/env python3
# for: task GEM-78
# target: task MBK (15 Dec 2026, v1.546): MacBook Pro 2017 B1 Light three speed-ups — (1) mbkLampAll two-pass dial lamp layout in krwScan (UI.mbkKrw=false), (2) uvPPaint adaptive wait for slow copies > 8 ms (UI.mbkUvp=false), (3) vzDp 1x Visualizer resolution in Lightest body.fxmin (UI.mbkViz=false); master switch UI.mbkX=false & MBK_HOOKS.n()/lampAll/on
"""Task MBK (MacBook B1 Light speed-ups: two-pass dial lamps, adaptive glass-copy wait, 1x Lightest Visualizer):
   - Run 1 — Retina screen (device_scale_factor=2, default Full look, all 3 MBK pieces ON):
     * Presence, hooks & switches: MBK, MBK.n (lampBatch, lamps, uvpWait, uvpMs, vizLo),
       mbkOn, mbkLampAll, MBK_HOOKS (n returning a defensive copy, lampAll===mbkLampAll,
       on===mbkOn), window.uvPPaint===uvPPaint (name==='uvPPaint'), window.vzDp===vzDp.
       mbkOn('Krw'/'Uvp'/'Viz') defaults to true, obeys each per-piece flag independently,
       and returns false for all keys when master switch UI.mbkX=false.
     * Piece 1 — Two-pass dial lamps (mbkLampAll vs krwLamp, UI.mbkKrw):
       On live #fxin Compressor + OTT dials, KRW.sig=''; krwScan() increments
       MBK.n.lampBatch and MBK.n.lamps by the exact scanned dial count.
       Instrumentation of layout reads (getBoundingClientRect/getComputedStyle) vs DOM/style
       writes (append/setProperty) proves mbkLampAll performs ZERO reads after the first
       write across dials, whereas original per-dial krwLamp interleaves reads after writes.
       Full per-dial DOM/style snapshot comparison proves mbkLampAll produces 100% identical
       .krwLa/.krwLt/.krwLo/.krwMw geometry, clipPaths, CSS vars, and mirror state to
       original krwLamp (UI.mbkKrw=false), for both split (sp2=true) and non-split
       (sp2=false) dials, and skips dials without <svg> cleanly.
       UI.mbkKrw=false and UI.mbkX=false bypass mbkLampAll without incrementing counters.
     * Piece 2 — Adaptive glass page-copy throttle (uvPPaint, UI.mbkUvp):
       Deterministic synthetic copy with stepped performance.now() verifies:
       fast copies (5 ms, 8 ms boundary) do not push T.t forward or increment uvpWait/uvpMs;
       slow copies (20 ms, 200 ms) push T.t forward by ms*15 (~6% duty cycle) and increment
       uvpWait & uvpMs; UI.mbkUvp=false and UI.mbkX=false disable the extra wait;
       default combined OMT + MBK path also waits >= ms*15 and increments uvpWait.
     * Piece 3 — Visualizer 1x resolution in Lightest (vzDp, vizFrame, body.fxmin, UI.mbkViz):
       On a 2x Retina viewport with Visualizer open:
       Full effects (pmSetStop(3)) and Lighter (pmSetStop(1), body.lite without body.fxmin)
       keep vzDp()===2, VZ.dp===2, and 2x canvas backing size without incrementing vizLo;
       Lightest (pmSetStop(0), body.fxmin) drops vzDp()===1, increments vizLo, and resizes
       VZ.cv to exact 1x CSS backing pixels (VZ.dp===1);
       UI.mbkViz=false and UI.mbkX=false restore 2x while still in Lightest.
   - Run 2 — Boot with UI.mbkX=false (device_scale_factor=2, Lightest + Visualizer open):
     * MBK_HOOKS.on('Krw'/'Uvp'/'Viz') are all false; all 5 MBK.n counters stay 0;
       original krwLamp still builds #fxin .krwR/.krwLa; Visualizer stays 2x Retina under
       body.fxmin.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskMBK.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const MBK=' not in SRC or 'window.MBK_HOOKS=' not in SRC:
    print('task MBK (MacBook B1 Light speed-ups) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
WAIT_FRAME = "()=>new Promise(res=>requestAnimationFrame(()=>requestAnimationFrame(res)))"
WAIT_4_FRAMES = (
    "()=>new Promise(res=>{let n=4;const step=()=>{if(--n<=0)res();else requestAnimationFrame(step)};"
    "requestAnimationFrame(step)})"
)
FAIL = []
N = [0]


def ok(c, m, d=''):
    N[0] += 1
    print(('ok   ' if c else 'FAIL ') + m + (('   ' + str(d)[:320]) if d != '' else ''), flush=True)
    if not c:
        FAIL.append(m)


def J(R, expr):
    return json.loads(R("JSON.stringify(" + expr + ")"))


def make_ui_init(flag_key, extra_ui=None):
    ui = {
        "order": ["arr", "fx", "tr", "map"],
        "splash": False,
        "lat3": 1,
        "glassChecked": 1,
        "wsShow": False,
        "p1pAuto": False,
        "scale": 100,
        "scaleAuto": False,
        "pm": {"on": False, "st": 3, "user": True},
        "viz": False,
        "vizDock": "bottom",
    }
    if extra_ui:
        ui.update(extra_ui)
    return (
        "(()=>{"
        f"if(!sessionStorage.getItem({json.dumps(flag_key)})){{"
        f"sessionStorage.setItem({json.dumps(flag_key)},'1');"
        f"localStorage.setItem('audiolab-ui',{json.dumps(json.dumps(ui))});"
        "}"
        "})();"
    )


def attach_routes(pg, root):
    def app(r):
        u = r.request.url.split('?')[0].replace('https://app.test/', '')
        if u == 'index.html':
            return r.fulfill(status=200, content_type='text/html', body=SRC.encode('utf-8'))
        f = os.path.join(root, u)
        if os.path.isfile(f):
            ct = 'image/png' if f.endswith('.png') else 'application/octet-stream'
            return r.fulfill(status=200, content_type=ct, body=open(f, 'rb').read())
        return r.fulfill(status=404, body=b'')

    pg.route('https://app.test/**', alsong(app))


def wait_ready(pg):
    pg.wait_for_function("()=>window.AudioLab&&window.AudioLab.version", timeout=120000)
    pg.wait_for_function(
        "()=>{try{return AudioLab.run('typeof MBK===\"object\"&&typeof MBK_HOOKS===\"object\"&&typeof mbkOn===\"function\"&&typeof mbkLampAll===\"function\"&&typeof krwScan===\"function\"&&typeof krwLamp===\"function\"&&typeof uvPPaint===\"function\"&&typeof vzDp===\"function\"&&typeof vizApply===\"function\"')}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1200)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts, dpr=2):
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=dpr)
    pg = ctx.new_page()
    logs = []

    def con(m):
        if (
            m.type == 'error'
            and 'AudioContext' not in m.text
            and 'Failed to load resource' not in m.text
        ):
            logs.append('console: ' + m.text)

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)))
    attach_routes(pg, root)
    for sc in init_scripts:
        pg.add_init_script(sc)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)
    R = lambda c: pg.evaluate("c=>AudioLab.run(c)", c)
    return ctx, pg, logs, R


SETUP_FX_JS = """(() => {
    const t = S.tracks[0];
    const fc = mkFx('comp');
    fc.kOpen = true;
    const fo = mkFx('ott');
    fo.kOpen = true;
    t.fx = [fc, fo];
    selT = t.id;
    if (UI.fxHide && typeof devHide === 'function') devHide(false);
    renderFx();
    KRW.sig = '';
    krwScan();
    return {
        dials: document.querySelectorAll('#fxin .dev .kn').length,
        rows: document.querySelectorAll('#fxin .krwR').length,
        lamps: document.querySelectorAll('#fxin .dev .kn > i.krwLa').length,
    };
})()"""

root = os.path.dirname(os.path.abspath(F))

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS)

    # =========================================================================
    # Run 1: Retina viewport (dpr=2), default Full effects, all MBK pieces ON
    # =========================================================================
    print('=== Run 1: Default boot (dpr=2, all MBK pieces ON) ===', flush=True)
    ctx1, pg1, logs1, R1 = open_ctx(b, root, [make_ui_init('mbk_r1')], dpr=2)

    # --- 1. Presence, hooks & mbkOn() unit contracts ---
    pres = J(R1, """(() => {
        const snap = MBK_HOOKS.n();
        snap.lampBatch = -999;
        const fresh = MBK_HOOKS.n();
        const saved = {x: UI.mbkX, k: UI.mbkKrw, u: UI.mbkUvp, v: UI.mbkViz};
        try {
            delete UI.mbkX; delete UI.mbkKrw; delete UI.mbkUvp; delete UI.mbkViz;
            const def = [mbkOn('Krw'), mbkOn('Uvp'), mbkOn('Viz')];
            UI.mbkKrw = false;
            const noKrw = [mbkOn('Krw'), mbkOn('Uvp'), mbkOn('Viz')];
            UI.mbkKrw = true; UI.mbkUvp = false;
            const noUvp = [mbkOn('Krw'), mbkOn('Uvp'), mbkOn('Viz')];
            UI.mbkUvp = true; UI.mbkViz = false;
            const noViz = [mbkOn('Krw'), mbkOn('Uvp'), mbkOn('Viz')];
            UI.mbkViz = true; UI.mbkX = false;
            const allOff = [mbkOn('Krw'), mbkOn('Uvp'), mbkOn('Viz')];
            return {
                hasMBK: typeof MBK === 'object' && typeof MBK.n === 'object',
                keys: Object.keys(MBK.n).sort(),
                copySafe: fresh.lampBatch !== -999 && MBK.n.lampBatch === fresh.lampBatch,
                hooksLampAll: window.MBK_HOOKS.lampAll === mbkLampAll,
                hooksOn: window.MBK_HOOKS.on === mbkOn,
                winUvp: window.uvPPaint === uvPPaint && uvPPaint.name === 'uvPPaint',
                winVzDp: window.vzDp === vzDp,
                dpr: window.devicePixelRatio,
                zoom: ZOOM,
                def, noKrw, noUvp, noViz, allOff,
            };
        } finally {
            for (const [a, b] of [['mbkX','x'],['mbkKrw','k'],['mbkUvp','u'],['mbkViz','v']]) {
                if (saved[b] === undefined) delete UI[a]; else UI[a] = saved[b];
            }
        }
    })()""")
    ok(pres['hasMBK'], 'MBK state object and counters exist', pres)
    ok(
        pres['keys'] == ['lampBatch', 'lamps', 'uvpMs', 'uvpWait', 'vizLo'],
        'MBK.n has the five expected counters',
        pres['keys'],
    )
    ok(pres['copySafe'], 'MBK_HOOKS.n() returns a defensive shallow copy')
    ok(pres['hooksLampAll'] and pres['hooksOn'], 'MBK_HOOKS exposes lampAll and on')
    ok(pres['winUvp'], 'uvPPaint keeps its name and window.uvPPaint binding')
    ok(pres['winVzDp'], 'window.vzDp is bound to the MBK-wrapped vzDp')
    ok(pres['dpr'] == 2, 'Run 1 viewport runs at Retina devicePixelRatio=2', pres['dpr'])
    ok(pres['def'] == [True, True, True], 'mbkOn defaults to true for Krw/Uvp/Viz', pres['def'])
    ok(pres['noKrw'] == [False, True, True], 'UI.mbkKrw=false disables only Krw', pres['noKrw'])
    ok(pres['noUvp'] == [True, False, True], 'UI.mbkUvp=false disables only Uvp', pres['noUvp'])
    ok(pres['noViz'] == [True, True, False], 'UI.mbkViz=false disables only Viz', pres['noViz'])
    ok(pres['allOff'] == [False, False, False], 'UI.mbkX=false disables all three pieces', pres['allOff'])

    # --- 2. Piece 1: Two-pass dial lamps (mbkLampAll vs krwLamp) ---
    fx_setup = J(R1, SETUP_FX_JS)
    pg1.evaluate(WAIT_FRAME)
    ok(
        fx_setup['dials'] >= 8 and fx_setup['rows'] >= 2 and fx_setup['lamps'] >= 8,
        'Compressor + OTT mount visible dial rows and lamps in #fxin',
        fx_setup,
    )

    krw_cnt = J(R1, """(() => {
        const before = MBK_HOOKS.n();
        KRW.sig = '';
        krwScan();
        const after = MBK_HOOKS.n();
        const expected = [...document.querySelectorAll('#fxin .krwP > .kn')].filter(
            k => k.offsetWidth >= 4 && k.offsetHeight >= 4 && k.querySelector(':scope>svg')
        ).length;
        return {
            dBatch: after.lampBatch - before.lampBatch,
            dLamps: after.lamps - before.lamps,
            expected,
        };
    })()""")
    ok(
        krw_cnt['dBatch'] == 1 and krw_cnt['dLamps'] == krw_cnt['expected'] and krw_cnt['expected'] >= 8,
        'krwScan routes all scanned dials into one mbkLampAll batch',
        krw_cnt,
    )

    # Non-interleaving proof: mbkLampAll reads everything before any write; krwLamp interleaves
    pass_check = J(R1, """(() => {
        const root = document.getElementById('fxin');
        const J = [];
        for (const row of root.querySelectorAll('.krwR')) {
            const p = row.parentElement && row.parentElement.parentElement;
            if (!p) continue;
            const first = row.parentElement;
            const top = first.offsetTop;
            for (const k of p.querySelectorAll(':scope>.kn')) {
                if (Math.abs(k.offsetTop - top) < 6 && k.querySelector(':scope>svg')) {
                    J.push([k, row, row, k.classList.contains('krw2')]);
                }
            }
        }
        const strip = list => {
            for (const [k] of list) {
                for (const x of k.querySelectorAll(':scope>i.krwLp,:scope>i.krwMw')) x.remove();
                for (const t of k.querySelectorAll(':scope>span,:scope>output,:scope>svg')) {
                    t.style.clipPath = '';
                    t.style.removeProperty('--krwRd');
                    t.style.removeProperty('--krwRp');
                    t.style.removeProperty('--krwSd');
                    delete t.dataset.krwS;
                }
            }
        };
        const measure = fn => {
            const events = [];
            const origRect = Element.prototype.getBoundingClientRect;
            const origCs = window.getComputedStyle;
            const origApp = Element.prototype.append;
            const origSetP = CSSStyleDeclaration.prototype.setProperty;
            Element.prototype.getBoundingClientRect = function() {
                if (this.closest && this.closest('#fxin')) events.push('R');
                return origRect.apply(this, arguments);
            };
            window.getComputedStyle = function(el) {
                if (el && el.closest && el.closest('#fxin')) events.push('R');
                return origCs.apply(this, arguments);
            };
            Element.prototype.append = function() {
                if (this.closest && this.closest('#fxin')) events.push('W');
                return origApp.apply(this, arguments);
            };
            CSSStyleDeclaration.prototype.setProperty = function(prop) {
                if (typeof prop === 'string' && (prop.startsWith('--krw') || prop.startsWith('--lv-'))) events.push('W');
                return origSetP.apply(this, arguments);
            };
            try { fn(); }
            finally {
                Element.prototype.getBoundingClientRect = origRect;
                window.getComputedStyle = origCs;
                Element.prototype.append = origApp;
                CSSStyleDeclaration.prototype.setProperty = origSetP;
            }
            const firstW = events.indexOf('W');
            const reads = events.filter(e => e === 'R').length;
            const writes = events.filter(e => e === 'W').length;
            const readsAfterFirstWrite = firstW < 0 ? 0 : events.slice(firstW).filter(e => e === 'R').length;
            return {reads, writes, firstW, readsAfterFirstWrite};
        };
        strip(J);
        const mbk = measure(() => mbkLampAll(J));
        strip(J);
        const orig = measure(() => { for (const [k, r, v, s] of J) krwLamp(k, r, v, s); });
        KRW.sig = '';
        krwScan();
        return {n: J.length, mbk, orig};
    })()""")
    ok(
        pass_check['n'] >= 8
        and pass_check['mbk']['reads'] > 0
        and pass_check['mbk']['writes'] > 0
        and pass_check['mbk']['readsAfterFirstWrite'] == 0,
        'mbkLampAll performs zero layout reads after the first DOM/style write (true 2-pass)',
        pass_check['mbk'],
    )
    ok(
        pass_check['orig']['readsAfterFirstWrite'] > 0,
        'original krwLamp interleaves layout reads after writes across dials (control)',
        pass_check['orig'],
    )

    # Full DOM/style equivalence between mbkLampAll (UI.mbkKrw=true) and krwLamp (UI.mbkKrw=false)
    equiv = J(R1, r"""(() => {
        const snapDials = () => [...document.querySelectorAll('#fxin .krwP > .kn')].map(k => {
            const box = sel => {
                const e = k.querySelector(sel);
                if (!e) return null;
                return {
                    l: e.style.left, t: e.style.top, w: e.style.width, h: e.style.height,
                    bg: e.style.background, pow: e.dataset.lspPow || '',
                    hasLive: /^krw\d+$/.test(e.dataset.lspLive || ''),
                };
            };
            const mw = k.querySelector(':scope>i.krwMw');
            const mb = mw && mw.firstChild;
            const sp = k.querySelector(':scope>span');
            const op = k.querySelector(':scope>output');
            const sv = k.querySelector(':scope>svg');
            return {
                la: box(':scope>i.krwLa'),
                lt: box(':scope>i.krwLt'),
                lo: box(':scope>i.krwLo'),
                mw: mw ? {
                    l: mw.style.left, t: mw.style.top, w: mw.style.width, h: mw.style.height,
                    bl: mb.style.left, bt: mb.style.top, bw: mb.style.width, bh: mb.style.height,
                    to: mb.style.transformOrigin, tf: mb.style.transform,
                    col: mb.style.color, ta: mb.style.textAlign, html: mb.innerHTML,
                } : null,
                sp: sp ? {
                    clip: sp.style.clipPath,
                    rd: sp.style.getPropertyValue('--krwRd'),
                    rp: sp.style.getPropertyValue('--krwRp'),
                } : null,
                opClip: op ? op.style.clipPath : null,
                sv: sv ? {
                    s: sv.dataset.krwS || '',
                    clip: sv.style.clipPath,
                    sd: sv.style.getPropertyValue('--krwSd'),
                } : null,
                c: k._krwC,
                st: k._krwS,
            };
        });
        const cleanAll = () => {
            for (const k of document.querySelectorAll('#fxin .krwP > .kn')) {
                for (const x of k.querySelectorAll(':scope>i.krwLp,:scope>i.krwMw')) x.remove();
                for (const t of k.querySelectorAll(':scope>span,:scope>output,:scope>svg')) {
                    t.style.clipPath = '';
                    t.style.removeProperty('--krwRd');
                    t.style.removeProperty('--krwRp');
                    t.style.removeProperty('--krwSd');
                    delete t.dataset.krwS;
                }
            }
        };
        const savedK = UI.mbkKrw, savedX = UI.mbkX;
        try {
            UI.mbkX = true; UI.mbkKrw = true;
            cleanAll();
            KRW.sig = ''; krwScan();
            const mbkSnap = snapDials();

            UI.mbkKrw = false;
            const cBeforeOff = MBK_HOOKS.n();
            cleanAll();
            KRW.sig = ''; krwScan();
            const cAfterOff = MBK_HOOKS.n();
            const krwSnap = snapDials();

            // Also verify master kill switch UI.mbkX=false skips mbkLampAll
            UI.mbkKrw = true; UI.mbkX = false;
            const cBeforeX = MBK_HOOKS.n();
            KRW.sig = ''; krwScan();
            const cAfterX = MBK_HOOKS.n();

            const diffs = [];
            for (let i = 0; i < Math.max(mbkSnap.length, krwSnap.length); i++) {
                const a = JSON.stringify(mbkSnap[i]), b = JSON.stringify(krwSnap[i]);
                if (a !== b) diffs.push({i, a, b});
            }

            // Exercise non-split (sp2=false) label lamp + reflection path & missing-svg skip
            const k0 = [...document.querySelectorAll('#fxin .krwP > .kn')].find(k => {
                const sp = k.querySelector(':scope>span');
                return sp && sp.offsetHeight > 5 && k.querySelector(':scope>svg') && k.querySelector(':scope>.krwR');
            });
            const row0 = k0 && k0.querySelector(':scope>.krwR');
            const snapOne = k => {
                const sp = k.querySelector(':scope>span'), lt = k.querySelector(':scope>i.krwLt');
                return {
                    hasLt: !!lt,
                    ltBox: lt ? [lt.style.left, lt.style.top, lt.style.width, lt.style.height, lt.dataset.lspPow, lt.style.background] : null,
                    rd: sp ? sp.style.getPropertyValue('--krwRd') : '',
                    rp: sp ? sp.style.getPropertyValue('--krwRp') : '',
                    clip: sp ? sp.style.clipPath : '',
                };
            };
            UI.mbkX = true; UI.mbkKrw = true;
            cleanAll();
            mbkLampAll([[k0, row0, row0, false]]);
            const nsMbk = snapOne(k0);
            // Switching back to sp2=true removes .krwLt and clears span clipPath
            mbkLampAll([[k0, row0, row0, true]]);
            const nsClean = snapOne(k0);
            cleanAll();
            krwLamp(k0, row0, row0, false);
            const nsOrig = snapOne(k0);

            // Dial without <svg> is skipped cleanly without incrementing MBK.n.lamps
            const dummy = document.createElement('div');
            const cNoSvg0 = MBK_HOOKS.n();
            mbkLampAll([[dummy, row0, row0, true]]);
            const cNoSvg1 = MBK_HOOKS.n();

            return {
                count: mbkSnap.length,
                diffs: diffs.slice(0, 3),
                diffCount: diffs.length,
                offSkipped: cAfterOff.lampBatch === cBeforeOff.lampBatch && cAfterOff.lamps === cBeforeOff.lamps,
                xSkipped: cAfterX.lampBatch === cBeforeX.lampBatch && cAfterX.lamps === cBeforeX.lamps,
                nsSame: JSON.stringify(nsMbk) === JSON.stringify(nsOrig) && nsMbk.hasLt && nsMbk.clip.startsWith('polygon('),
                nsCleared: !nsClean.hasLt && nsClean.clip === '',
                noSvgSkipped: cNoSvg1.lampBatch === cNoSvg0.lampBatch + 1 && cNoSvg1.lamps === cNoSvg0.lamps,
                nsMbk,
            };
        } finally {
            if (savedK === undefined) delete UI.mbkKrw; else UI.mbkKrw = savedK;
            if (savedX === undefined) delete UI.mbkX; else UI.mbkX = savedX;
            KRW.sig = ''; krwScan();
        }
    })()""")
    ok(
        equiv['count'] >= 8 and equiv['diffCount'] == 0,
        'mbkLampAll produces 100% identical dial lamps, mirrors, and clips to krwLamp',
        {'count': equiv['count'], 'diffs': equiv['diffs']},
    )
    ok(equiv['offSkipped'], 'UI.mbkKrw=false bypasses mbkLampAll and uses krwLamp')
    ok(equiv['xSkipped'], 'UI.mbkX=false bypasses mbkLampAll in krwScan')
    ok(equiv['nsSame'], 'mbkLampAll matches krwLamp on non-split (sp2=false) label lamp & clip', equiv['nsMbk'])
    ok(equiv['nsCleared'], 'mbkLampAll removes .krwLt and clears span clipPath when sp2=true')
    ok(equiv['noSvgSkipped'], 'mbkLampAll skips dials without <svg> without incrementing lamps')

    # --- 3. Piece 2: Adaptive glass page-copy throttle (uvPPaint, UI.mbkUvp) ---
    uvp_res = J(R1, """(() => {
        const el = document.createElement('div');
        el.style.cssText = 'position:fixed;left:0;top:0;width:12px;height:12px;background:rgb(30,40,50);opacity:0.5;pointer-events:none;z-index:-1';
        document.body.appendChild(el);
        const origNow = performance.now.bind(performance);
        const origUvpN = Object.assign({}, UVP.n, {by: Object.assign({}, UVP.n.by)});
        const savedOmt = UI.omtUvp, savedMbkUvp = UI.mbkUvp, savedMbkX = UI.mbkX;
        const origRect = el.getBoundingClientRect.bind(el);
        let fakeNow = 500000;
        let stepMs = 0;
        let stepped = false;
        el.getBoundingClientRect = () => {
            if (!stepped) { stepped = true; fakeNow += stepMs; }
            return origRect();
        };
        const runCase = (ms, opts) => {
            if (opts.omt === undefined) delete UI.omtUvp; else UI.omtUvp = opts.omt;
            if (opts.uvp === undefined) delete UI.mbkUvp; else UI.mbkUvp = opts.uvp;
            if (opts.x === undefined) delete UI.mbkX; else UI.mbkX = opts.x;
            fakeNow = 500000;
            stepMs = ms;
            stepped = false;
            const T = {k: 'mbkTest', el, R: [0, 0, 12, 12], cv: null, t: 0, dirty: true};
            const b = MBK_HOOKS.n();
            uvPPaint(T, null);
            const a = MBK_HOOKS.n();
            return {
                t: T.t,
                dt: T.t - 500000,
                dWait: a.uvpWait - b.uvpWait,
                dMs: a.uvpMs - b.uvpMs,
            };
        };
        try {
            performance.now = () => fakeNow;
            const fast5 = runCase(5, {omt: false, uvp: true, x: true});
            const edge8 = runCase(8, {omt: false, uvp: true, x: true});
            const slow20 = runCase(20, {omt: false, uvp: true, x: true});
            const slow200 = runCase(200, {omt: false, uvp: true, x: true});
            const offPiece = runCase(25, {omt: false, uvp: false, x: true});
            const offMaster = runCase(25, {omt: false, uvp: true, x: false});
            const withOmt = runCase(20, {omt: true, uvp: true, x: true});
            return {fast5, edge8, slow20, slow200, offPiece, offMaster, withOmt};
        } finally {
            performance.now = origNow;
            el.remove();
            if (savedOmt === undefined) delete UI.omtUvp; else UI.omtUvp = savedOmt;
            if (savedMbkUvp === undefined) delete UI.mbkUvp; else UI.mbkUvp = savedMbkUvp;
            if (savedMbkX === undefined) delete UI.mbkX; else UI.mbkX = savedMbkX;
            Object.assign(UVP.n, origUvpN);
            delete UVP.n.by.mbkTest;
        }
    })()""")
    ok(
        uvp_res['fast5']['dt'] == 0 and uvp_res['fast5']['dWait'] == 0 and uvp_res['fast5']['dMs'] == 0,
        'uvPPaint fast copy (5 ms <= 8 ms) keeps its normal rate without MBK wait',
        uvp_res['fast5'],
    )
    ok(
        uvp_res['edge8']['dt'] == 0 and uvp_res['edge8']['dWait'] == 0 and uvp_res['edge8']['dMs'] == 0,
        'uvPPaint exact 8 ms boundary does not trigger MBK wait (strict > 8)',
        uvp_res['edge8'],
    )
    ok(
        uvp_res['slow20']['dt'] == 300 and uvp_res['slow20']['dWait'] == 1 and uvp_res['slow20']['dMs'] == 20,
        'uvPPaint 20 ms copy adds ms*15 (300 ms) wait and increments uvpWait/uvpMs',
        uvp_res['slow20'],
    )
    ok(
        uvp_res['slow200']['dt'] == 3000 and uvp_res['slow200']['dWait'] == 1 and uvp_res['slow200']['dMs'] == 200,
        'uvPPaint 200 ms slow-Mac copy adds ms*15 (3000 ms) wait (~6% duty cycle)',
        uvp_res['slow200'],
    )
    ok(
        uvp_res['offPiece']['dt'] == 0 and uvp_res['offPiece']['dWait'] == 0,
        'UI.mbkUvp=false disables the adaptive uvPPaint wait',
        uvp_res['offPiece'],
    )
    ok(
        uvp_res['offMaster']['dt'] == 0 and uvp_res['offMaster']['dWait'] == 0,
        'UI.mbkX=false disables the adaptive uvPPaint wait',
        uvp_res['offMaster'],
    )
    ok(
        uvp_res['withOmt']['dt'] >= 300 and uvp_res['withOmt']['dWait'] == 1,
        'uvPPaint slow copy with default OMT+MBK pushes T.t forward >= ms*15 and counts uvpWait',
        uvp_res['withOmt'],
    )

    # --- 4. Piece 3: Visualizer 1x in Lightest (vzDp, vizFrame, body.fxmin, UI.mbkViz) ---
    R1("(() => { UI.viz = true; UI.vizDock = 'bottom'; vizApply(); pmSetStop(3); VZ.last = 0; })()")
    pg1.evaluate(WAIT_4_FRAMES)
    viz_full = J(R1, """(() => {
        const b = MBK_HOOKS.n().vizLo;
        const dpCall = vzDp();
        const a = MBK_HOOKS.n().vizLo;
        const box = VZ.cv.parentElement;
        const W = Math.max(10, Math.floor(box.clientWidth));
        const H = Math.max(10, Math.floor(box.clientHeight));
        return {
            fxmin: document.body.classList.contains('fxmin'),
            dpCall, vzDp: VZ.dp,
            dVizLo: a - b,
            cw: VZ.cv.width, ch: VZ.cv.height, W, H,
        };
    })()""")
    ok(
        not viz_full['fxmin']
        and viz_full['dpCall'] == 2
        and viz_full['vzDp'] == 2
        and viz_full['dVizLo'] == 0
        and viz_full['cw'] == viz_full['W'] * 2
        and viz_full['ch'] == viz_full['H'] * 2,
        'Full effects keeps Visualizer at 2x Retina pixels and does not increment vizLo',
        viz_full,
    )

    # Lighter (pmSetStop(1): body.lite ON, body.fxmin OFF) still keeps 2x
    R1("(() => { pmSetStop(1); VZ.last = 0; })()")
    pg1.evaluate(WAIT_4_FRAMES)
    viz_lighter = J(R1, """(() => {
        const b = MBK_HOOKS.n().vizLo;
        const dpCall = vzDp();
        const a = MBK_HOOKS.n().vizLo;
        return {
            lite: document.body.classList.contains('lite'),
            fxmin: document.body.classList.contains('fxmin'),
            dpCall, vzDp: VZ.dp, dVizLo: a - b,
        };
    })()""")
    ok(
        viz_lighter['lite']
        and not viz_lighter['fxmin']
        and viz_lighter['dpCall'] == 2
        and viz_lighter['vzDp'] == 2
        and viz_lighter['dVizLo'] == 0,
        'Lighter (body.lite without body.fxmin) keeps 2x Visualizer without incrementing vizLo',
        viz_lighter,
    )

    # Lightest (pmSetStop(0): body.fxmin ON) drops Visualizer to 1x
    viz_lo_before = J(R1, "MBK_HOOKS.n().vizLo")
    R1("(() => { pmSetStop(0); VZ.last = 0; })()")
    pg1.evaluate(WAIT_4_FRAMES)
    viz_min = J(R1, """(() => {
        const dpCall = vzDp();
        const box = VZ.cv.parentElement;
        const W = Math.max(10, Math.floor(box.clientWidth));
        const H = Math.max(10, Math.floor(box.clientHeight));
        return {
            fxmin: document.body.classList.contains('fxmin'),
            dpCall, vzDp: VZ.dp,
            vizLo: MBK_HOOKS.n().vizLo,
            cw: VZ.cv.width, ch: VZ.cv.height, W, H,
        };
    })()""")
    ok(
        viz_min['fxmin']
        and viz_min['dpCall'] == 1
        and viz_min['vzDp'] == 1
        and viz_min['vizLo'] > viz_lo_before
        and viz_min['cw'] == viz_min['W']
        and viz_min['ch'] == viz_min['H'],
        'Lightest (body.fxmin) draws Visualizer at 1x CSS backing size and increments vizLo',
        viz_min,
    )

    # UI.mbkViz=false restores 2x while still in Lightest
    R1("(() => { UI.mbkViz = false; VZ.last = 0; })()")
    pg1.evaluate(WAIT_4_FRAMES)
    viz_off = J(R1, """(() => {
        const b = MBK_HOOKS.n().vizLo;
        const dpCall = vzDp();
        const a = MBK_HOOKS.n().vizLo;
        const box = VZ.cv.parentElement;
        const W = Math.max(10, Math.floor(box.clientWidth));
        return {
            fxmin: document.body.classList.contains('fxmin'),
            dpCall, vzDp: VZ.dp, dVizLo: a - b,
            cw: VZ.cv.width, W,
        };
    })()""")
    ok(
        viz_off['fxmin']
        and viz_off['dpCall'] == 2
        and viz_off['vzDp'] == 2
        and viz_off['dVizLo'] == 0
        and viz_off['cw'] == viz_off['W'] * 2,
        'UI.mbkViz=false restores 2x Visualizer resolution in Lightest',
        viz_off,
    )

    # UI.mbkX=false also restores 2x in Lightest when UI.mbkViz=true
    R1("(() => { UI.mbkViz = true; UI.mbkX = false; VZ.last = 0; })()")
    pg1.evaluate(WAIT_4_FRAMES)
    viz_xoff = J(R1, """(() => {
        const b = MBK_HOOKS.n().vizLo;
        const dpCall = vzDp();
        const a = MBK_HOOKS.n().vizLo;
        return {
            fxmin: document.body.classList.contains('fxmin'),
            dpCall, vzDp: VZ.dp, dVizLo: a - b,
        };
    })()""")
    ok(
        viz_xoff['fxmin']
        and viz_xoff['dpCall'] == 2
        and viz_xoff['vzDp'] == 2
        and viz_xoff['dVizLo'] == 0,
        'UI.mbkX=false restores 2x Visualizer resolution in Lightest',
        viz_xoff,
    )

    # Restore Run 1 UI cleanly
    R1("(() => { delete UI.mbkX; delete UI.mbkViz; UI.viz = false; vizApply(); pmSetOn(false); })()")
    pg1.evaluate(WAIT_FRAME)
    ok(len(logs1) == 0, 'Run 1 zero console/page errors', logs1)
    ctx1.close()

    # =========================================================================
    # Run 2: Boot with UI.mbkX=false (dpr=2, Lightest + Visualizer open)
    # =========================================================================
    print('=== Run 2: Boot with UI.mbkX=false (dpr=2, Lightest + Visualizer) ===', flush=True)
    ctx2, pg2, logs2, R2 = open_ctx(
        b,
        root,
        [
            make_ui_init(
                'mbk_r2',
                {
                    "mbkX": False,
                    "viz": True,
                    "vizDock": "bottom",
                    "pm": {"on": True, "st": 0, "user": True},
                },
            )
        ],
        dpr=2,
    )
    r2_fx = J(R2, SETUP_FX_JS)
    R2("(() => { if (!VZ.el || !VZ.el.isConnected) vizApply(); VZ.last = 0; })()")
    pg2.evaluate(WAIT_4_FRAMES)
    r2 = J(R2, """(() => ({
        on: [MBK_HOOKS.on('Krw'), MBK_HOOKS.on('Uvp'), MBK_HOOKS.on('Viz')],
        n: MBK_HOOKS.n(),
        fxmin: document.body.classList.contains('fxmin'),
        dpCall: vzDp(),
        vzDp: VZ.dp,
        rows: document.querySelectorAll('#fxin .krwR').length,
        lamps: document.querySelectorAll('#fxin .dev .kn > i.krwLa').length,
    }))()""")
    ok(r2['on'] == [False, False, False], 'Run 2: MBK_HOOKS.on returns false for all pieces', r2['on'])
    ok(
        r2['n'] == {'lampBatch': 0, 'lamps': 0, 'uvpWait': 0, 'uvpMs': 0, 'vizLo': 0},
        'Run 2: all five MBK.n counters stay 0 with UI.mbkX=false',
        r2['n'],
    )
    ok(
        r2['rows'] >= 2 and r2['lamps'] >= 8,
        'Run 2: original krwLamp still builds dial screens and lamps when MBK is off',
        r2_fx,
    )
    ok(
        r2['fxmin'] and r2['dpCall'] == 2 and r2['vzDp'] == 2,
        'Run 2: Visualizer stays 2x Retina in Lightest when UI.mbkX=false',
        {'fxmin': r2['fxmin'], 'dpCall': r2['dpCall'], 'vzDp': r2['vzDp']},
    )
    ok(len(logs2) == 0, 'Run 2 zero console/page errors', logs2)
    ctx2.close()
    b.close()

print(f"\nRESULT: {N[0] - len(FAIL)}/{N[0]} passed, {len(FAIL)} failed", flush=True)
if FAIL:
    print("FAILED:", FAIL)
    sys.exit(1)
