#!/usr/bin/env python3
# for: task GEM-72
# target: task NLC (15 Dec 2026, v1.553 / v1.556 / v1.557): Extra light's unseen savings in the normal looks — baked arrangement section-name shadows & hidden-strip skip (nlcSecTxt / UI.nlcSec), cached Pro EQ output curve glow (nlcEqGlow / UI.nlcEq), Mixer shared picture canvas at 1.5x on Retina (nlcMxD / mxcGeo / UI.nlcMx15), baked 9-slice border-image for blurred inset well shadows off the Mixer open path (nlcBakeScan / nlcBakeSoon / #nlcBake / UI.nlcBake), and global kill switch (UI.nlcX)
"""Task NLC (v1.553, v1.556, v1.557 — unseen savings in normal looks & baked blurred inset shadows):
   - Run 1 — Retina screen (device_scale_factor=2, normal Full look, UI.nlcX on):
     * Presence, hooks & transform helper: NLC, NLCB, NLC_HOOKS (on, bake, n, clear),
       nlcOn, nlcDev, nlcSecTxt, nlcEqGlow, nlcMxD, nlcbSplit, nlcbParse, nlcbAlpha,
       nlcbImg, nlcBakeScan, nlcBakeSoon, and window exports match block-local fns;
       nlcOn() and all 4 piece switches default to true; nlcDev() maps scale+translate
       points and returns null on rotate, skew, and negative scale.
     * Piece 1 — Sec (section-name glow cache & hidden-strip skip):
       With SECH === 0 and 3 sections in S.sections, drawArr(false) skips drawing
       (secHidden >= 3, secMiss === 0, NLC.sec.size === 0). With SECH === 19, first
       drawArr(false) populates NLC.sec (secMiss >= 3), second drawArr(false) hits
       cache (secHit >= 3, secMiss unchanged), and looping one section ('⟲ ') misses
       only that label while hitting the other two. Direct canvas check verifies
       rendered ink+shadow parity against the direct shadowBlur=3 fallback, transform
       restoration, eighth-pixel sub-pixel quantization, rotated-transform fallback,
       160-entry cache cap reset, NLC_HOOKS.clear(), and UI.nlcSec = false fallback.
     * Piece 2 — Eq (Pro EQ output curve glow cache):
       On a Pro EQ (mkFx('eq')) drawn via vizEQ2(), first draw misses (eqMiss +1,
       NLC.eq.size === 1), identical redraw hits (eqHit +1), changing f.p.out misses
       while reusing the cached canvas for f (NLC.eq.size stays 1), repeat hits, and
       changing canvas transform misses. Direct nlcEqGlow() check verifies visual
       parity with shadowBlur=8 stroke, transform restoration, rotated fallback, and
       UI.nlcEq = false fallback.
     * Piece 3 — Mx15 (Mixer shared canvas at 1.5x on Retina):
       At devicePixelRatio === 2, nlcMxD() returns 1.5 (mx15++); opening the Mixer
       gives MXC.ok === true, MXC.k === 1.5, and MXC.cv sized to 1.5x. Setting
       UI.nlcMx15 = false restores nlcMxD() === 2 (no mx15 bump) and MXC.k === 2 at
       2x canvas size; restoring UI.nlcMx15 returns to 1.5x.
     * Piece 4 — Bake (blurred inset well shadows -> 9-slice PNG border-image):
       Unit contracts for nlcbSplit, nlcbParse, nlcbAlpha, and nlcbImg. Debounced
       nlcBakeSoon (700 ms) stays off the synchronous renderMixer() open path and
       runs automatically once the timer fires. #nlcBake is mounted in <head>,
       enabled, bakes #mixWin .mx .mxi (borderImageSource data:image/png, hard
       0-blur shadows kept in boxShadow, blurred inset parts stripped), hits its
       NLCB.sig cache on repeated nlcBakeScan(), stays stable on NLC_HOOKS.bake()
       reusing NLCB.img URLs, and skips unsafe targets (opaque border, mixed radii,
       percent radius, box smaller than 2*S+1, var() shadow, outside #mixWin/#fxin)
       while baking an eligible #fxin probe well. pmApply() and renderFx() hooks run
       cleanly. UI.nlcBake = false disables #nlcBake and restores .mx .mxi to
       borderImageSource === 'none' and all original boxShadow parts; re-enabling
       restores the baked PNG border-image.
   - Run 2 — Non-Retina screen (device_scale_factor=1, default UI.nlcX on):
     * nlcMxD() returns 1 (r < 1.75 guard: mx15 stays 0), Mixer shared canvas uses
       MXC.k === 1, and Bake still bakes .mx .mxi cleanly at scale k === 1.
   - Run 3 — Global kill switch (device_scale_factor=2, booted with UI.nlcX = false):
     * nlcOn() and all 4 piece checks return false; Sec, Eq, Mx15, and Bake all stay
       inactive (secHidden/secMiss/eqMiss/mx15 === 0, MXC.k === 2, #nlcBake disabled
       with NLCB.n === 0 and .mx .mxi keeping borderImageSource === 'none').
   - Zero console/page errors across all 3 runs.
   python3 tools/ui-tests/taskNLC.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const NLC={' not in SRC or 'window.NLC_HOOKS=' not in SRC:
    print('task NLC (unseen savings & baked inset shadows) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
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
        "mxCompact": False,
        "mxCmpMan": False,
        "mxs": {"cab": False},
        "xlt": False,
        "pm": {"on": True, "st": 3, "user": True},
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
        "()=>{try{return AudioLab.run('typeof NLC===\"object\"&&typeof NLCB===\"object\"&&typeof NLC_HOOKS===\"object\"&&typeof nlcOn===\"function\"&&typeof nlcBakeScan===\"function\"&&typeof openMixer===\"function\"')}catch(e){return false}}",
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


root = os.path.dirname(os.path.abspath(F))

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS)

    # =========================================================================
    # RUN 1: Retina (dpr=2), normal Full look, all task NLC pieces active
    # =========================================================================
    print('--- Run 1: Retina (dpr=2), default UI.nlcX on ---', flush=True)
    ctx1, pg1, logs1, R1 = open_ctx(b, root, [make_ui_init('nlc_r1')], dpr=2)

    # 1. Presence, exports, default switches & nlcDev() transform helper
    pres = J(
        R1,
        """(() => {
            const c = document.createElement('canvas');
            c.width = 100; c.height = 100;
            const g = c.getContext('2d');
            g.setTransform(2, 0, 0, 2, 10, 20);
            const pScale = nlcDev(g, 5, 7);
            g.setTransform(1, 0, 0, 1, 0, 0);
            g.rotate(0.25);
            const pRot = nlcDev(g, 5, 7);
            g.setTransform(1, 0, 0.3, 1, 0, 0);
            const pSkew = nlcDev(g, 5, 7);
            g.setTransform(-2, 0, 0, 2, 0, 0);
            const pFlip = nlcDev(g, 5, 7);
            const st = NLC_HOOKS.n();
            return {
                dpr: window.devicePixelRatio,
                pmEff: pmEff(),
                xlt: !!(UI.xlt),
                hasNLC: typeof NLC === 'object' && NLC.sec instanceof Map && NLC.eq instanceof Map,
                hasNLCB: typeof NLCB === 'object' && NLCB.img instanceof Map,
                hasFns: [
                    nlcOn, nlcDev, nlcSecTxt, nlcEqGlow, nlcMxD,
                    nlcbSplit, nlcbParse, nlcbAlpha, nlcbImg, nlcBakeScan, nlcBakeSoon
                ].every(f => typeof f === 'function'),
                hasHooks: typeof NLC_HOOKS === 'object'
                    && typeof NLC_HOOKS.on === 'function'
                    && typeof NLC_HOOKS.bake === 'function'
                    && typeof NLC_HOOKS.n === 'function'
                    && typeof NLC_HOOKS.clear === 'function',
                winEq: window.nlcSecTxt === nlcSecTxt
                    && window.nlcEqGlow === nlcEqGlow
                    && window.nlcMxD === nlcMxD
                    && window.NLC_HOOKS.on === nlcOn,
                onAll: nlcOn() && nlcOn('Sec') && nlcOn('Eq') && nlcOn('Mx15') && nlcOn('Bake'),
                statKeys: ['secHidden', 'secHit', 'secMiss', 'eqHit', 'eqMiss', 'mx15', 'sec', 'eq', 'baked', 'bakeMs']
                    .every(k => typeof st[k] === 'number'),
                pScale: pScale ? { x: pScale.x, y: pScale.y, a: pScale.t.a, d: pScale.t.d } : null,
                pRot,
                pSkew,
                pFlip,
            };
        })()""",
    )
    ok(
        pres['dpr'] == 2 and pres['pmEff'] == 3 and not pres['xlt'],
        'Run 1 boots on 2x Retina in normal Full look (pmEff=3, xlt=false)',
        pres,
    )
    ok(
        pres['hasNLC'] and pres['hasNLCB'] and pres['hasFns'] and pres['hasHooks'] and pres['winEq'],
        'NLC/NLCB state, helpers, NLC_HOOKS (on/bake/n/clear), and window exports are wired',
        pres,
    )
    ok(
        pres['onAll'] and pres['statKeys'],
        'nlcOn() and all 4 piece switches default to true; NLC_HOOKS.n() reports all counters',
        pres,
    )
    ok(
        pres['pScale'] == {'x': 20, 'y': 34, 'a': 2, 'd': 2}
        and pres['pRot'] is None
        and pres['pSkew'] is None
        and pres['pFlip'] is None,
        'nlcDev() transforms pure scale+translate points and returns null on rotate, skew, or flip',
        pres,
    )

    # 2. Piece 1 — Sec: arrangement section-name glow cache & hidden-strip skip
    sec_res = J(
        R1,
        """(() => {
            const origSecs = (S.sections || []).slice();
            const origLoop = S.loopRange;
            const origVx = V.x;
            const origPpb = V.ppb;
            const origSecShow = !!(UI.lgfSec);
            try {
                V.x = 0;
                V.ppb = 22;
                S.loopRange = null;
                S.sections = [
                    { id: rid(), name: 'Intro', start: 0, len: 8, color: '#4cc9f0' },
                    { id: rid(), name: 'Drop', start: 8, len: 8, color: '#f5c84c' },
                    { id: rid(), name: 'Outro', start: 16, len: 8, color: '#3ecf8e' },
                ];

                // Hidden section strip (SECH === 0): skips drawing completely, bumps secHidden
                lgfSecSet(false);
                NLC_HOOKS.clear();
                const s0 = NLC_HOOKS.n();
                dirty = true;
                drawArr(false);
                const s1 = NLC_HOOKS.n();
                const sechHidden = SECH;

                // Shown section strip (SECH === 19): first draw misses & populates cache
                lgfSecSet(true);
                NLC_HOOKS.clear();
                const s2 = NLC_HOOKS.n();
                dirty = true;
                drawArr(false);
                const s3 = NLC_HOOKS.n();
                const sechShown = SECH;

                // Second identical draw: cache hits, zero new misses
                dirty = true;
                drawArr(false);
                const s4 = NLC_HOOKS.n();

                // Looped first section ('⟲ Intro'): 1 miss for new label, 2 hits for unchanged ones
                S.loopRange = { a: 0, b: 8 };
                dirty = true;
                drawArr(false);
                const s5 = NLC_HOOKS.n();

                // Direct canvas checks: visual parity vs direct shadowBlur=3, transform restoration,
                // eighth-pixel quantization, rotated fallback, >160 cache cap, and UI.nlcSec=false
                const c1 = document.createElement('canvas'), c2 = document.createElement('canvas');
                c1.width = c2.width = 240; c1.height = c2.height = 60;
                const g1 = c1.getContext('2d'), g2 = c2.getContext('2d');
                for (const g of [g1, g2]) {
                    g.setTransform(2, 0, 0, 2, 0, 0);
                    g.font = '500 10px Inter,system-ui,sans-serif';
                    g.fillStyle = 'rgba(236,238,244,.92)';
                }
                const retDirect = nlcSecTxt(g1, 'Parity Test', 12.2, 18.4, 19);
                const trAfter = g1.getTransform();
                g2.shadowColor = 'rgba(0,0,0,.8)';
                g2.shadowBlur = 3;
                g2.fillText('Parity Test', 12.2, 18.4);
                const d1 = g1.getImageData(0, 0, 240, 60).data;
                const d2 = g2.getImageData(0, 0, 240, 60).data;
                let nz1 = 0, nz2 = 0, sumAbs = 0;
                for (let i = 0; i < d1.length; i += 4) {
                    if (d1[i + 3] > 8) nz1++;
                    if (d2[i + 3] > 8) nz2++;
                    sumAbs += Math.abs(d1[i] - d2[i]) + Math.abs(d1[i + 1] - d2[i + 1])
                        + Math.abs(d1[i + 2] - d2[i + 2]) + Math.abs(d1[i + 3] - d2[i + 3]);
                }
                const meanDiff = sumAbs / d1.length;

                // Eighth-pixel quantization bucket: x=10.00 (dev 20.00) vs x=10.01 (dev 20.02 -> rounds to 0)
                NLC_HOOKS.clear();
                const q0 = NLC_HOOKS.n();
                nlcSecTxt(g1, 'Quant', 10.00, 18, 19);
                nlcSecTxt(g1, 'Quant', 10.01, 18, 19);
                const q1 = NLC_HOOKS.n();

                // Rotated transform falls back (returns false)
                g1.save();
                g1.rotate(0.2);
                const rotRet = nlcSecTxt(g1, 'Rotated', 10, 18, 19);
                g1.restore();

                // Cache cap > 160 clears map so size stays bounded
                NLC_HOOKS.clear();
                for (let i = 0; i < 165; i++) nlcSecTxt(g1, 'Cap_' + i, 10, 18, 19);
                const capSize = NLC.sec.size;
                NLC_HOOKS.clear();
                const clearedSize = NLC.sec.size;

                // UI.nlcSec = false disables both hidden-skip and caching
                UI.nlcSec = false;
                const onOff = nlcOn('Sec');
                const offShownRet = nlcSecTxt(g1, 'Off', 10, 18, 19);
                const offHidRet = nlcSecTxt(g1, 'Off', 10, 18, 0);
                const bOff = NLC_HOOKS.n();
                dirty = true;
                drawArr(false);
                const aOff = NLC_HOOKS.n();
                delete UI.nlcSec;

                return {
                    sechHidden, sechShown,
                    hidDelta: s1.secHidden - s0.secHidden,
                    hidMiss: s1.secMiss - s0.secMiss,
                    hidSize: s1.sec,
                    shownMiss: s3.secMiss - s2.secMiss,
                    shownHit: s3.secHit - s2.secHit,
                    shownSize: s3.sec,
                    repeatMiss: s4.secMiss - s3.secMiss,
                    repeatHit: s4.secHit - s3.secHit,
                    loopMiss: s5.secMiss - s4.secMiss,
                    loopHit: s5.secHit - s4.secHit,
                    retDirect,
                    trOk: trAfter.a === 2 && trAfter.d === 2 && trAfter.e === 0 && trAfter.f === 0,
                    nz1, nz2, meanDiff,
                    quantMiss: q1.secMiss - q0.secMiss,
                    quantHit: q1.secHit - q0.secHit,
                    rotRet,
                    capSize,
                    clearedSize,
                    onOff,
                    offShownRet,
                    offHidRet,
                    offCountersDelta: (aOff.secHidden - bOff.secHidden) + (aOff.secMiss - bOff.secMiss) + (aOff.secHit - bOff.secHit),
                };
            } finally {
                delete UI.nlcSec;
                S.sections = origSecs;
                S.loopRange = origLoop;
                V.x = origVx;
                V.ppb = origPpb;
                lgfSecSet(origSecShow);
                NLC_HOOKS.clear();
                dirty = true;
            }
        })()""",
    )
    ok(
        sec_res['sechHidden'] == 0
        and sec_res['hidDelta'] >= 3
        and sec_res['hidMiss'] == 0
        and sec_res['hidSize'] == 0,
        'Sec hidden strip (SECH=0): skips drawing section names (secHidden >= 3, zero cache writes)',
        sec_res,
    )
    ok(
        sec_res['sechShown'] == 19
        and sec_res['shownMiss'] >= 3
        and sec_res['shownSize'] >= 3
        and sec_res['repeatMiss'] == 0
        and sec_res['repeatHit'] >= 3,
        'Sec shown strip (SECH=19): first drawArr misses & caches; second drawArr hits with 0 misses',
        sec_res,
    )
    ok(
        sec_res['loopMiss'] == 1 and sec_res['loopHit'] >= 2,
        'Sec loop prefix ("⟲ "): misses only the newly looped label while hitting unchanged labels',
        sec_res,
    )
    ok(
        sec_res['retDirect'] is True
        and sec_res['trOk']
        and sec_res['nz1'] > 80
        and sec_res['nz2'] > 80
        and abs(sec_res['nz1'] - sec_res['nz2']) / max(1, sec_res['nz2']) < 0.25
        and sec_res['meanDiff'] < 3.0,
        'Sec cached bitmap matches direct shadowBlur=3 fillText visually and restores canvas transform',
        {k: sec_res[k] for k in ('retDirect', 'trOk', 'nz1', 'nz2', 'meanDiff')},
    )
    ok(
        sec_res['quantMiss'] == 1
        and sec_res['quantHit'] == 1
        and sec_res['rotRet'] is False
        and 0 < sec_res['capSize'] <= 10
        and sec_res['clearedSize'] == 0,
        'Sec handles eighth-pixel quantization, rotated fallback, >160 cap clear, and NLC_HOOKS.clear()',
        {k: sec_res[k] for k in ('quantMiss', 'quantHit', 'rotRet', 'capSize', 'clearedSize')},
    )
    ok(
        sec_res['onOff'] is False
        and sec_res['offShownRet'] is False
        and sec_res['offHidRet'] is False
        and sec_res['offCountersDelta'] == 0,
        'UI.nlcSec=false disables Sec cache and hidden-strip skip cleanly',
        {k: sec_res[k] for k in ('onOff', 'offShownRet', 'offHidRet', 'offCountersDelta')},
    )

    # 3. Piece 2 — Eq: Pro EQ output curve glow cache (nlcEqGlow + vizEQ2)
    eq_res = J(
        R1,
        """(() => {
            const t = S.tracks[0];
            selectTrack(t.id);
            const f = mkFx('eq');
            f.p.an = 'off';
            f.p.out = 0;
            t.fx.unshift(f);
            renderFx();
            const hasEqDom = !!document.querySelector('#fxin .dev.eq2[data-id="' + f.id + '"]');
            try {
                NLC_HOOKS.clear();
                const c = document.createElement('canvas');
                c.width = 1080; c.height = 400;
                const g = c.getContext('2d');
                g.setTransform(2, 0, 0, 2, 0, 0);

                // Call 1: cache miss
                const e0 = NLC_HOOKS.n();
                vizEQ2(g, 540, 200, f, null);
                const e1 = NLC_HOOKS.n();
                const canvasRef1 = NLC.eq.get(f) && NLC.eq.get(f).c;

                // Call 2: unchanged curve -> cache hit
                vizEQ2(g, 540, 200, f, null);
                const e2 = NLC_HOOKS.n();

                // Call 3: output gain changes -> cache miss, reuses same canvas object for f
                f.p.out = 6;
                vizEQ2(g, 540, 200, f, null);
                const e3 = NLC_HOOKS.n();
                const canvasRef2 = NLC.eq.get(f) && NLC.eq.get(f).c;

                // Call 4: unchanged at +6 dB -> cache hit
                vizEQ2(g, 540, 200, f, null);
                const e4 = NLC_HOOKS.n();

                // Call 5: transform changes -> cache miss
                g.setTransform(1.5, 0, 0, 1.5, 0, 0);
                vizEQ2(g, 540, 200, f, null);
                const e5 = NLC_HOOKS.n();

                // Direct visual parity vs direct shadowBlur=8 stroke + transform restore
                const w = 240, h = 120, n = Math.ceil(w / 2);
                const mt = new Float32Array(n);
                for (let k = 0; k < n; k++) mt[k] = 1 + 0.6 * Math.sin(k / n * Math.PI * 2);
                const dy = db => h / 2 - db / 24 * (h / 2 - 12);
                const p1 = document.createElement('canvas'), p2 = document.createElement('canvas');
                p1.width = p2.width = w * 2; p1.height = p2.height = h * 2;
                const pg1 = p1.getContext('2d'), pg2 = p2.getContext('2d');
                pg1.setTransform(2, 0, 0, 2, 0, 0);
                pg2.setTransform(2, 0, 0, 2, 0, 0);
                const eqRet = nlcEqGlow(pg1, { id: 'parity-eq' }, mt, n, 1, dy, w, h);
                const trAfter = pg1.getTransform();
                pg2.beginPath();
                for (let k = 0; k < n; k++) {
                    const y = dy(clamp(20 * Math.log10(mt[k]), -30, 30));
                    k ? pg2.lineTo(k * 2, y) : pg2.moveTo(0, y);
                }
                pg2.save();
                pg2.shadowColor = 'rgba(255,210,122,.6)';
                pg2.shadowBlur = 8;
                pg2.strokeStyle = '#ffd27a';
                pg2.lineWidth = 2;
                pg2.stroke();
                pg2.restore();
                const d1 = pg1.getImageData(0, 0, w * 2, h * 2).data;
                const d2 = pg2.getImageData(0, 0, w * 2, h * 2).data;
                let nz1 = 0, nz2 = 0, sumAbs = 0;
                for (let i = 0; i < d1.length; i += 4) {
                    if (d1[i + 3] > 8) nz1++;
                    if (d2[i + 3] > 8) nz2++;
                    sumAbs += Math.abs(d1[i] - d2[i]) + Math.abs(d1[i + 1] - d2[i + 1])
                        + Math.abs(d1[i + 2] - d2[i + 2]) + Math.abs(d1[i + 3] - d2[i + 3]);
                }
                const meanDiff = sumAbs / d1.length;

                // Rotated transform fallback
                pg1.save();
                pg1.rotate(0.2);
                const rotRet = nlcEqGlow(pg1, f, mt, n, 1, dy, w, h);
                pg1.restore();

                // UI.nlcEq = false kill switch
                UI.nlcEq = false;
                const onOff = nlcOn('Eq');
                const offDirect = nlcEqGlow(pg1, f, mt, n, 1, dy, w, h);
                const bOff = NLC_HOOKS.n();
                vizEQ2(g, 540, 200, f, null);
                const aOff = NLC_HOOKS.n();
                delete UI.nlcEq;

                return {
                    hasEqDom,
                    m1: e1.eqMiss - e0.eqMiss, h1: e1.eqHit - e0.eqHit, sz1: e1.eq,
                    m2: e2.eqMiss - e1.eqMiss, h2: e2.eqHit - e1.eqHit,
                    m3: e3.eqMiss - e2.eqMiss, h3: e3.eqHit - e2.eqHit, sz3: e3.eq,
                    sameCanvas: !!canvasRef1 && canvasRef1 === canvasRef2,
                    m4: e4.eqMiss - e3.eqMiss, h4: e4.eqHit - e3.eqHit,
                    m5: e5.eqMiss - e4.eqMiss, h5: e5.eqHit - e4.eqHit,
                    eqRet,
                    trOk: trAfter.a === 2 && trAfter.d === 2 && trAfter.e === 0 && trAfter.f === 0,
                    nz1, nz2, meanDiff,
                    rotRet,
                    onOff,
                    offDirect,
                    offDelta: (aOff.eqMiss - bOff.eqMiss) + (aOff.eqHit - bOff.eqHit),
                };
            } finally {
                delete UI.nlcEq;
                const idx = t.fx.indexOf(f);
                if (idx >= 0) t.fx.splice(idx, 1);
                renderFx();
                NLC_HOOKS.clear();
            }
        })()""",
    )
    ok(
        eq_res['hasEqDom']
        and eq_res['m1'] == 1
        and eq_res['h1'] == 0
        and eq_res['sz1'] == 1
        and eq_res['m2'] == 0
        and eq_res['h2'] == 1,
        'Eq glow cache: first vizEQ2() misses (eqMiss+1), second identical draw hits (eqHit+1)',
        eq_res,
    )
    ok(
        eq_res['m3'] == 1
        and eq_res['h3'] == 0
        and eq_res['sz3'] == 1
        and eq_res['sameCanvas']
        and eq_res['m4'] == 0
        and eq_res['h4'] == 1
        and eq_res['m5'] == 1,
        'Eq glow cache: curve or transform change invalidates & reuses canvas for device f, then hits again',
        eq_res,
    )
    ok(
        eq_res['eqRet'] is True
        and eq_res['trOk']
        and eq_res['nz1'] > 500
        and eq_res['nz2'] > 500
        and abs(eq_res['nz1'] - eq_res['nz2']) / max(1, eq_res['nz2']) < 0.1
        and eq_res['meanDiff'] < 2.0,
        'Eq cached glow bitmap matches direct shadowBlur=8 curve stroke and restores transform',
        {k: eq_res[k] for k in ('eqRet', 'trOk', 'nz1', 'nz2', 'meanDiff')},
    )
    ok(
        eq_res['rotRet'] is False
        and eq_res['onOff'] is False
        and eq_res['offDirect'] is False
        and eq_res['offDelta'] == 0,
        'Eq handles rotated fallback and UI.nlcEq=false kill switch cleanly',
        {k: eq_res[k] for k in ('rotRet', 'onOff', 'offDirect', 'offDelta')},
    )

    # 4. Piece 3 — Mx15: Mixer shared canvas at 1.5x on Retina + Piece 4 Bake debounce check
    # Reset NLCB state before opening Mixer so we can verify openMixer() does NOT bake synchronously (v1.557)
    mx_open = J(
        R1,
        """(() => {
            NLCB.sig = '';
            NLCB.n = 0;
            NLCB.rules = [];
            if (NLCB.sheet) NLCB.sheet.textContent = '';
            clearTimeout(NLCB.t);
            NLCB.t = 0;
            const n0 = NLC_HOOKS.n().mx15;
            const dDirect = nlcMxD();
            const n1 = NLC_HOOKS.n().mx15;
            openMixer();
            const syncBakedAfterOpen = NLCB.n;
            const pendingTimerAfterOpen = !!NLCB.t;
            return {
                dDirect,
                mx15Inc: n1 - n0,
                syncBakedAfterOpen,
                pendingTimerAfterOpen,
            };
        })()""",
    )
    ok(
        mx_open['dDirect'] == 1.5 and mx_open['mx15Inc'] == 1,
        'Mx15: nlcMxD() returns 1.5 on 2x Retina screen and increments NLC.n.mx15',
        mx_open,
    )
    ok(
        mx_open['syncBakedAfterOpen'] == 0 and mx_open['pendingTimerAfterOpen'],
        'Bake (v1.557): openMixer()/renderMixer() defers nlcBakeScan via nlcBakeSoon (off open path)',
        mx_open,
    )

    # Wait 2 frames + flush mxcGeo so Mixer shared canvas geometry is measured
    pg1.evaluate(WAIT_FRAME)
    mx15_geo = J(
        R1,
        """(() => {
            if (typeof MTC === 'object' && MTC.mxcFlush) MTC.mxcFlush();
            const ms = document.querySelector('#mixWin .mxs');
            const mr = ms.getBoundingClientRect();
            const s = ms.offsetWidth ? mr.width / ms.offsetWidth : 1;
            const iw = ms.clientWidth, ih = ms.clientHeight;
            const onK = MXC.k;
            const onW = MXC.cv ? MXC.cv.width : 0;
            const onH = MXC.cv ? MXC.cv.height : 0;
            const exp15W = Math.max(1, Math.round(iw * s * 1.5));
            const exp15H = Math.max(1, Math.round(ih * s * 1.5));

            // Turn UI.nlcMx15 off: nlcMxD() returns 2 without incrementing mx15, MXC.k becomes 2
            UI.nlcMx15 = false;
            const cBefore = NLC_HOOKS.n().mx15;
            const dOff = nlcMxD();
            const cAfter = NLC_HOOKS.n().mx15;
            mxcGeo();
            if (typeof MTC === 'object' && MTC.mxcFlush) MTC.mxcFlush();
            const offK = MXC.k;
            const offW = MXC.cv ? MXC.cv.width : 0;
            const offH = MXC.cv ? MXC.cv.height : 0;
            const exp2W = Math.max(1, Math.round(iw * s * 2));
            const exp2H = Math.max(1, Math.round(ih * s * 2));

            // Restore UI.nlcMx15 on
            delete UI.nlcMx15;
            mxcGeo();
            if (typeof MTC === 'object' && MTC.mxcFlush) MTC.mxcFlush();
            const backK = MXC.k;
            return {
                ok: MXC.ok,
                onK, onW, onH, exp15W, exp15H,
                dOff, offInc: cAfter - cBefore,
                offK, offW, offH, exp2W, exp2H,
                backK,
                ratio: (onW * onH) / Math.max(1, offW * offH),
            };
        })()""",
    )
    ok(
        mx15_geo['ok']
        and mx15_geo['onK'] == 1.5
        and mx15_geo['onW'] == mx15_geo['exp15W']
        and mx15_geo['onH'] == mx15_geo['exp15H'],
        'Mx15: Mixer shared picture canvas runs at 1.5x on Retina (exact 1.5x pixel size)',
        mx15_geo,
    )
    ok(
        mx15_geo['dOff'] == 2
        and mx15_geo['offInc'] == 0
        and mx15_geo['offK'] == 2
        and mx15_geo['offW'] == mx15_geo['exp2W']
        and mx15_geo['offH'] == mx15_geo['exp2H']
        and mx15_geo['backK'] == 1.5
        and 0.54 <= mx15_geo['ratio'] <= 0.59,
        'UI.nlcMx15=false restores 2x Mixer canvas (~0.56x pixel savings with Mx15 on) and toggles back',
        mx15_geo,
    )

    # 5. Piece 4 — Bake: wait for 700 ms nlcBakeSoon() debounce & verify helper units + live baking
    pg1.wait_for_function("()=>!!document.getElementById('lspMxCss')", timeout=15000)
    pg1.wait_for_timeout(950)

    bake_units = J(
        R1,
        """(() => {
            const sp = nlcbSplit('inset 0 3px 4px -1px rgba(0, 0, 0, .6), 0 1px 0 rgba(255,255,255,.075),');
            const pSoft = nlcbParse('inset 0 3px 4px -1px rgba(0,0,0,.6)!important');
            const pHard = nlcbParse('0 1px 0 rgba(255,255,255,.075)');
            const pBad = nlcbParse('inset 0 1px 2px');
            const al = [
                nlcbAlpha('rgba(0, 0, 0, 0)'),
                nlcbAlpha('rgb(0 0 0 / 0)'),
                nlcbAlpha('rgba(0,0,0,.5)'),
                nlcbAlpha('rgb(255,255,255)'),
                nlcbAlpha('#ff00aa'),
            ];
            const img = nlcbImg([pSoft], 5, 1.5, 2, 17);
            const ig = img.getContext('2d');
            const id = ig.getImageData(0, 0, img.width, img.height).data;
            let edgeAlpha = 0, centerAlpha = 0;
            const cx = Math.floor(img.width / 2), cy = Math.floor(img.height / 2);
            centerAlpha = id[(cy * img.width + cx) * 4 + 3];
            for (let y = 0; y < 20; y++) {
                const a = id[(y * img.width + cx) * 4 + 3];
                if (a > edgeAlpha) edgeAlpha = a;
            }
            return {
                spLen: sp.length,
                sp0: sp[0],
                sp1: sp[1],
                pSoft,
                pHard,
                pBad,
                al,
                imgW: img.width,
                imgH: img.height,
                expW: Math.round((2 * 17 + 4) * 2),
                edgeAlpha,
                centerAlpha,
            };
        })()""",
    )
    ok(
        bake_units['spLen'] == 2
        and 'rgba(0, 0, 0, .6)' in bake_units['sp0']
        and 'rgba(255,255,255,.075)' in bake_units['sp1'],
        'nlcbSplit() splits multi-shadows while keeping nested rgba() commas intact',
        bake_units,
    )
    ok(
        bake_units['pSoft'] is not None
        and bake_units['pSoft']['inset'] is True
        and bake_units['pSoft']['x'] == 0
        and bake_units['pSoft']['y'] == 3
        and bake_units['pSoft']['b'] == 4
        and bake_units['pSoft']['s'] == -1
        and '!important' not in bake_units['pSoft']['src']
        and bake_units['pHard'] is not None
        and bake_units['pHard']['inset'] is False
        and bake_units['pHard']['b'] == 0
        and bake_units['pBad'] is None,
        'nlcbParse() extracts inset/x/y/blur/spread/color, strips !important, and rejects colorless input',
        bake_units,
    )
    ok(
        bake_units['al'] == [0, 0, 0.5, 1, 1]
        and bake_units['imgW'] == bake_units['expW']
        and bake_units['imgH'] == bake_units['expW']
        and bake_units['edgeAlpha'] > 20
        and bake_units['centerAlpha'] == 0,
        'nlcbAlpha() handles rgba/rgb-slash/hex and nlcbImg() bakes shadow at edges with clear interior',
        bake_units,
    )

    bake_live = J(
        R1,
        r"""(() => {
            const st = document.getElementById('nlcBake');
            const mxi = document.querySelector('#mixWin .mx .mxi');
            const cs = mxi ? getComputedStyle(mxi) : null;
            const shParts = cs && cs.boxShadow && cs.boxShadow !== 'none' ? nlcbSplit(cs.boxShadow) : [];
            const parsedParts = shParts.map(nlcbParse);
            const hasAnyBlur = parsedParts.some(x => x && x.inset && x.b > 0.5);
            const mxiRule = (NLCB.rules || []).find(r => /\.mxi\b/.test(r[0]));

            // Signature cache hit: immediate nlcBakeScan() should not change NLCB.t0
            const t0Before = NLCB.t0;
            nlcBakeScan();
            const t0AfterSame = NLCB.t0;

            // Forced re-scan via NLC_HOOKS.bake(): reuses cached PNG URLs & keeps rule count stable
            const imgCountBefore = NLCB.img.size;
            const rulesRe = NLC_HOOKS.bake();
            const imgCountAfter = NLCB.img.size;
            const mxiRuleAfter = rulesRe.find(r => /\.mxi\b/.test(r[0]));
            const csAfter = mxi ? getComputedStyle(mxi) : null;

            return {
                hasSheet: !!st && st === NLCB.sheet,
                sheetDisabled: !!(st && st.sheet && st.sheet.disabled),
                nBaked: NLCB.n,
                hookBaked: NLC_HOOKS.n().baked,
                bakeMs: NLCB.ms,
                hasNotGuard: !!(st && st.textContent.includes(':not(#nlcBakeX)')),
                hasPngUrl: !!(st && st.textContent.includes('border-image:url(data:image/png;base64,')),
                hasStretch: !!(st && st.textContent.includes('stretch!important')),
                mxiRule,
                mxiBorderImg: cs ? cs.borderImageSource.slice(0, 32) : '',
                mxiShadowCount: shParts.length,
                hasAnyBlur,
                sigHitSameT0: t0Before === t0AfterSame,
                imgReused: imgCountBefore > 0 && imgCountAfter === imgCountBefore,
                rescanStable: rulesRe.length === NLCB.n && !!mxiRuleAfter,
                rescanBorderImg: csAfter ? csAfter.borderImageSource.slice(0, 32) : '',
            };
        })()""",
    )
    ok(
        bake_live['hasSheet']
        and not bake_live['sheetDisabled']
        and bake_live['nBaked'] >= 1
        and bake_live['hookBaked'] == bake_live['nBaked']
        and bake_live['hasNotGuard']
        and bake_live['hasPngUrl']
        and bake_live['hasStretch'],
        'Bake debounced scan auto-populates #nlcBake with PNG 9-slice border-image rules',
        bake_live,
    )
    ok(
        bake_live['mxiRule'] is not None
        and bake_live['mxiRule'][1] >= 3
        and bake_live['mxiRule'][2] >= 1
        and bake_live['mxiRule'][3] >= 14
        and bake_live['mxiBorderImg'].startswith('url("data:image/png;base64,')
        and bake_live['mxiShadowCount'] == 4
        and not bake_live['hasAnyBlur'],
        'Bake moves Mixer .mx .mxi blurred inset shadows to PNG border-image while keeping 4 hard shadows',
        bake_live,
    )
    ok(
        bake_live['sigHitSameT0']
        and bake_live['imgReused']
        and bake_live['rescanStable']
        and bake_live['rescanBorderImg'].startswith('url("data:image/png;base64,'),
        'Bake caches by NLCB.sig on idle calls and reuses NLCB.img URLs stably on NLC_HOOKS.bake()',
        bake_live,
    )

    # 6. Bake safety filters: eligible #fxin well baked; unsafe rules skipped
    bake_filters = J(
        R1,
        """(() => {
            const st = document.createElement('style');
            st.id = 'nlcTestRules';
            st.textContent = [
                '#fxin .nlc-ok{width:96px;height:64px;border:1px solid transparent;border-radius:6px;box-shadow:inset 0 2px 4px rgba(0,0,0,.6),inset 0 -1px 0 rgba(255,255,255,.1)}',
                '#fxin .nlc-border{width:96px;height:64px;border:1px solid rgba(255,255,255,.35);border-radius:6px;box-shadow:inset 0 2px 4px rgba(0,0,0,.6)}',
                '#fxin .nlc-radii{width:96px;height:64px;border:0;border-radius:8px 4px 8px 4px;box-shadow:inset 0 2px 4px rgba(0,0,0,.6)}',
                '#fxin .nlc-pct{width:96px;height:64px;border:0;border-radius:50%;box-shadow:inset 0 2px 4px rgba(0,0,0,.6)}',
                '#fxin .nlc-tiny{width:12px;height:12px;border:0;border-radius:3px;box-shadow:inset 0 3px 6px rgba(0,0,0,.6)}',
                '#fxin .nlc-var{width:96px;height:64px;border:0;border-radius:6px;box-shadow:inset 0 2px 4px var(--nlc-c,rgba(0,0,0,.6))}',
                'body>.nlc-out{width:96px;height:64px;border:0;border-radius:6px;box-shadow:inset 0 2px 4px rgba(0,0,0,.6)}',
            ].join('\\n');
            document.head.appendChild(st);
            const fxin = document.getElementById('fxin');
            const mk = (parent, cls) => {
                const d = document.createElement('div');
                d.className = cls;
                d.style.position = 'fixed';
                d.style.left = '-9999px';
                parent.appendChild(d);
                return d;
            };
            const els = {
                okEl: mk(fxin, 'nlc-ok'),
                borderEl: mk(fxin, 'nlc-border'),
                radiiEl: mk(fxin, 'nlc-radii'),
                pctEl: mk(fxin, 'nlc-pct'),
                tinyEl: mk(fxin, 'nlc-tiny'),
                varEl: mk(fxin, 'nlc-var'),
                outEl: mk(document.body, 'nlc-out'),
            };
            try {
                NLCB.csig = '';
                NLC_HOOKS.bake();
                const res = {};
                for (const [k, el] of Object.entries(els)) {
                    const cs = getComputedStyle(el);
                    res[k] = {
                        bi: cs.borderImageSource.slice(0, 32),
                        shCount: cs.boxShadow === 'none' ? 0 : nlcbSplit(cs.boxShadow).length,
                    };
                }
                return res;
            } finally {
                for (const el of Object.values(els)) el.remove();
                st.remove();
                NLCB.csig = '';
                NLC_HOOKS.bake();
            }
        })()""",
    )
    ok(
        bake_filters['okEl']['bi'].startswith('url("data:image/png;base64,')
        and bake_filters['okEl']['shCount'] == 1,
        'Bake accepts eligible #fxin well (transparent border, uniform radius) and keeps hard inset shadow',
        bake_filters['okEl'],
    )
    ok(
        all(
            bake_filters[k]['bi'] == 'none'
            for k in ('borderEl', 'radiiEl', 'pctEl', 'tinyEl', 'varEl', 'outEl')
        ),
        'Bake skips opaque-border, mixed-radius, %-radius, undersized, var()-shadow, and outside-#mixWin/#fxin rules',
        bake_filters,
    )

    # 7. Bake hooks (pmApply, renderFx) & UI.nlcBake = false kill switch
    bake_toggle = J(
        R1,
        """(() => {
            const mxi = document.querySelector('#mixWin .mx .mxi');
            // pmApply wrapper runs nlcBakeScan cleanly across look stop changes
            pmSetStop(2);
            const afterStop2 = !!(NLCB.sheet && !NLCB.sheet.sheet.disabled);
            pmSetStop(3);
            const afterStop3 = !!(NLCB.sheet && !NLCB.sheet.sheet.disabled);

            // renderFx wrapper schedules nlcBakeSoon timer
            clearTimeout(NLCB.t);
            NLCB.t = 0;
            renderFx();
            const fxScheduled = !!NLCB.t;
            clearTimeout(NLCB.t);

            // UI.nlcBake = false disables #nlcBake and restores original shadows on .mx .mxi
            UI.nlcBake = false;
            NLC_HOOKS.bake();
            const offDisabled = !!(NLCB.sheet && NLCB.sheet.sheet.disabled);
            const csOff = mxi ? getComputedStyle(mxi) : null;
            const offBi = csOff ? csOff.borderImageSource : '';
            const offShCount = csOff && csOff.boxShadow !== 'none' ? nlcbSplit(csOff.boxShadow).length : 0;

            // Restore UI.nlcBake on
            delete UI.nlcBake;
            NLC_HOOKS.bake();
            const onEnabled = !!(NLCB.sheet && !NLCB.sheet.sheet.disabled);
            const csOn = mxi ? getComputedStyle(mxi) : null;
            const onBi = csOn ? csOn.borderImageSource.slice(0, 32) : '';
            const onShCount = csOn && csOn.boxShadow !== 'none' ? nlcbSplit(csOn.boxShadow).length : 0;

            return {
                afterStop2, afterStop3, fxScheduled,
                offDisabled, offBi, offShCount,
                onEnabled, onBi, onShCount,
            };
        })()""",
    )
    ok(
        bake_toggle['afterStop2'] and bake_toggle['afterStop3'] and bake_toggle['fxScheduled'],
        'pmApply() and renderFx() NLC hooks run cleanly and schedule debounced bake',
        bake_toggle,
    )
    ok(
        bake_toggle['offDisabled']
        and bake_toggle['offBi'] == 'none'
        and bake_toggle['offShCount'] == 7
        and bake_toggle['onEnabled']
        and bake_toggle['onBi'].startswith('url("data:image/png;base64,')
        and bake_toggle['onShCount'] == 4,
        'UI.nlcBake=false disables #nlcBake (restoring all 7 original .mxi shadows) and re-enables cleanly',
        bake_toggle,
    )

    ok(not logs1, 'Run 1: zero console/page errors', logs1[:4])
    ctx1.close()

    # =========================================================================
    # RUN 2: Non-Retina screen (dpr=1) — Mx15 stays at 1x, Bake works at k=1
    # =========================================================================
    print('--- Run 2: Non-Retina (dpr=1), default UI.nlcX on ---', flush=True)
    ctx2, pg2, logs2, R2 = open_ctx(b, root, [make_ui_init('nlc_r2')], dpr=1)

    r2_open = J(
        R2,
        """(() => {
            const dDirect = nlcMxD();
            openMixer();
            return { dpr: window.devicePixelRatio, dDirect, mx15: NLC_HOOKS.n().mx15 };
        })()""",
    )
    pg2.evaluate(WAIT_FRAME)
    pg2.wait_for_function("()=>!!document.getElementById('lspMxCss')", timeout=15000)
    pg2.wait_for_timeout(950)
    r2_post = J(
        R2,
        """(() => {
            if (typeof MTC === 'object' && MTC.mxcFlush) MTC.mxcFlush();
            const mxi = document.querySelector('#mixWin .mx .mxi');
            const cs = mxi ? getComputedStyle(mxi) : null;
            return {
                mxcOk: MXC.ok,
                mxcK: MXC.k,
                mx15: NLC_HOOKS.n().mx15,
                baked: NLCB.n,
                mxiBi: cs ? cs.borderImageSource.slice(0, 32) : '',
            };
        })()""",
    )
    ok(
        r2_open['dpr'] == 1
        and r2_open['dDirect'] == 1
        and r2_post['mxcOk']
        and r2_post['mxcK'] == 1
        and r2_post['mx15'] == 0,
        'Run 2 (1x screen): Mx15 leaves devicePixelRatio=1 untouched (MXC.k=1, mx15=0)',
        {'open': r2_open, 'post': r2_post},
    )
    ok(
        r2_post['baked'] >= 1 and r2_post['mxiBi'].startswith('url("data:image/png;base64,'),
        'Run 2 (1x screen): Bake still bakes Mixer .mx .mxi wells cleanly at scale k=1',
        r2_post,
    )
    ok(not logs2, 'Run 2: zero console/page errors', logs2[:4])
    ctx2.close()

    # =========================================================================
    # RUN 3: Retina (dpr=2) booted with global kill switch UI.nlcX = false
    # =========================================================================
    print('--- Run 3: Retina (dpr=2), global kill switch UI.nlcX=false ---', flush=True)
    ctx3, pg3, logs3, R3 = open_ctx(b, root, [make_ui_init('nlc_r3', {'nlcX': False})], dpr=2)

    r3_pre = J(
        R3,
        """(() => {
            // Exercise Sec (hidden & shown) and Eq with UI.nlcX === false
            S.sections = [
                { id: rid(), name: 'KillA', start: 0, len: 8, color: '#4cc9f0' },
                { id: rid(), name: 'KillB', start: 8, len: 8, color: '#f5c84c' },
            ];
            lgfSecSet(false);
            dirty = true; drawArr(false);
            lgfSecSet(true);
            dirty = true; drawArr(false);

            const t = S.tracks[0];
            const f = mkFx('eq');
            f.p.an = 'off';
            const c = document.createElement('canvas');
            c.width = 600; c.height = 200;
            const g = c.getContext('2d');
            g.setTransform(2, 0, 0, 2, 0, 0);
            vizEQ2(g, 300, 100, f, null);

            const dMx = nlcMxD();
            openMixer();
            return {
                nlcX: UI.nlcX,
                anyOn: nlcOn() || nlcOn('Sec') || nlcOn('Eq') || nlcOn('Mx15') || nlcOn('Bake'),
                dMx,
            };
        })()""",
    )
    pg3.evaluate(WAIT_FRAME)
    pg3.wait_for_function("()=>!!document.getElementById('lspMxCss')", timeout=15000)
    pg3.wait_for_timeout(950)
    r3_post = J(
        R3,
        """(() => {
            if (typeof MTC === 'object' && MTC.mxcFlush) MTC.mxcFlush();
            NLC_HOOKS.bake();
            const mxi = document.querySelector('#mixWin .mx .mxi');
            const cs = mxi ? getComputedStyle(mxi) : null;
            const st = document.getElementById('nlcBake');
            return {
                stats: NLC_HOOKS.n(),
                mxcOk: MXC.ok,
                mxcK: MXC.k,
                sheetDisabled: !!(st && st.sheet && st.sheet.disabled),
                mxiBi: cs ? cs.borderImageSource : '',
                mxiShCount: cs && cs.boxShadow !== 'none' ? nlcbSplit(cs.boxShadow).length : 0,
            };
        })()""",
    )
    ok(
        r3_pre['nlcX'] is False and not r3_pre['anyOn'],
        'Run 3 (UI.nlcX=false): nlcOn() and all 4 piece checks return false',
        r3_pre,
    )
    ok(
        r3_pre['dMx'] == 2
        and r3_post['mxcOk']
        and r3_post['mxcK'] == 2
        and r3_post['stats']['secHidden'] == 0
        and r3_post['stats']['secMiss'] == 0
        and r3_post['stats']['secHit'] == 0
        and r3_post['stats']['eqMiss'] == 0
        and r3_post['stats']['eqHit'] == 0
        and r3_post['stats']['mx15'] == 0
        and r3_post['stats']['sec'] == 0
        and r3_post['stats']['eq'] == 0,
        'Run 3 (UI.nlcX=false): Sec, Eq, and Mx15 all stay completely inactive (MXC.k=2, all counters 0)',
        r3_post['stats'],
    )
    ok(
        r3_post['stats']['baked'] == 0
        and r3_post['sheetDisabled']
        and r3_post['mxiBi'] == 'none'
        and r3_post['mxiShCount'] == 7,
        'Run 3 (UI.nlcX=false): Bake stays disabled (#nlcBake disabled, .mx .mxi keeps all 7 shadows)',
        r3_post,
    )
    ok(not logs3, 'Run 3: zero console/page errors', logs3[:4])
    ctx3.close()

    b.close()

print(f'\nResult: {N[0] - len(FAIL)}/{N[0]} passed, {len(FAIL)} failed', flush=True)
sys.exit(1 if FAIL else 0)
