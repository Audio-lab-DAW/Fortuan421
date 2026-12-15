#!/usr/bin/env python3
# for: task GEM-73
# target: task BAK (15 Dec 2026, v1.555 / v1.558 / v1.560): bake static drawing — glass edge light skipped while --edge is 0 (bakEdge / html.bakE0 / #bakCss / UI.bakEdge), filmstrip device dials on Retina & opt-in on 1x (BKF / bakKf* / paintCtl / renderFx / tmApply / pmApply / applyScale / UI.bakDial), opaque arrangement canvas #arr with alpha:false at boot (task BAK Solid / window.__bakSolid / UI.bakSolid), and global kill switch (UI.bakX)
"""Task BAK (v1.555 Edge, v1.558 Dial filmstrips, v1.560 Solid #arr):
   - Run 1 — Retina screen (device_scale_factor=2, normal Full look, UI.edge=0, UI.bakX on):
     * Presence, hooks & CSS: BAK, BKF, BAK_HOOKS (n, edge, dials), bakOn, bakEdge,
       bakKfId, bakKfKids, bakKfSt, bakKfSt2, bakKfDraw, bakKfAtlas, bakKfVal,
       bakKfPos, bakKfOff, bakKfOne, bakKfWant, bakKfScan, bakKfSoon all exist;
       bakOn() and all 3 piece checks return true; bakKfWant() is true at dpr=2;
       #bakCss targets all 5 panel selectors (.lg, .fwin, #ctxm, .modal>div, .setw)
       for ::before and ::after under html.bakE0; .kn>svg.bakKs hiding rule is mounted.
     * Piece 3 — Solid (#arr opaque alpha:false):
       window.__bakSolid === 1, BAK_HOOKS.n().solid === true, #arr 2d context has
       getContextAttributes().alpha === false, while #map and a fresh canvas keep
       alpha === true.
     * Piece 1 — Edge (glass edge light off while --edge is 0):
       At default UI.edge=0 (--edge='0.00'), html.bakE0 is set, BAK.n.edge >= 1, and
       ::before / ::after on #fx, #tr, #hglass compute to display:none. Raising
       UI.edge=60 + applyTrans() removes html.bakE0, bumps BAK.n.edge, and restores
       ::before / ::after display. Returning UI.edge=0 + applyTrans() restores
       html.bakE0, and a repeat applyTrans() is idempotent (no counter bump).
       In Lighter look (pmSetStop(1), fxGet().edge=false) even UI.edge=60 keeps
       --edge='0.00' and html.bakE0 ON. UI.bakEdge=false disables html.bakE0 while
       --edge is 0; deleting UI.bakEdge restores it.
     * Piece 2 — Dial filmstrips (256-frame atlas on #fxin .kn):
       Adding comp (4 unipolar dials) and ott (4 bipolar dials) on track 0 and
       scanning bakes all #fxin .kn dials: .bakKf class, data-bkf id, hidden
       <svg class="bakKs" aria-hidden="true"> (display:none) holding .kv/.ki/.scD,
       visible <svg> keeping hidden .scT/.kb (visibility:hidden !important) plus
       .bakScD placeholder, blob: PNG background-image with content-box origin/clip
       and 16*cw x 16*ch background-size. Identically styled dials share one atlas
       (kfUse > kfBake). paintCtl() skips unchanged values (kfSkip++) and moves
       background-position on value changes (kfMove++), covering n=0 and n=1
       boundaries while still updating hidden .kv/.ki geometry inside .bakKs.
       Unit contracts: bakKfId stability, bakKfKids rejection of unknown children,
       bakKfSt preserving hidden visibility on static rings, bakKfDraw rendering
       non-empty pixels for unipolar & bipolar arcs (left vs right of 12 o'clock),
       and bakKfOne skipping custom dials with non-transparent svg background.
       Theme change via tmApply('chart') rebakes to new atlas keys, and switching
       back to 'orbit' hits the cache without extra kfBake; toggling html.scRingsOff
       triggers a re-bake. UI.bakDial=false + BAK_HOOKS.dials() cleanly restores all
       SVG children in original order, removes .bakKs/.bakScD/inline background-*
       and bumps kfOff; re-enabling re-bakes from cache. XLT_DPR0() keeps bakKfWant()
       true on Retina even if window.devicePixelRatio is 1.
   - Run 2 — Non-Retina screen (device_scale_factor=1, default UI.bakX on):
     * Edge (html.bakE0) and Solid (#arr alpha:false) are active at 1x, while
       bakKfWant() defaults to false (0 baked dials, kfBake === 0).
     * Opt-in UI.bakDial=true enables filmstrip baking on 1x (dials bake cleanly),
       and UI.bakDial=false cleanly restores them.
   - Run 3 — Per-piece Solid off (device_scale_factor=2, booted with UI.bakSolid=false):
     * window.__bakSolid is undefined, BAK_HOOKS.n().solid === false, #arr 2d context
       keeps alpha === true, while Edge (html.bakE0) and Dial (bakKfWant() === true)
       remain active.
   - Run 4 — Global kill switch (device_scale_factor=2, booted with UI.bakX=false):
     * bakOn(), all 3 piece checks, and bakKfWant() return false; Solid is off (#arr
       alpha === true), Edge is off (no html.bakE0, #fx::before display !== 'none'),
       and Dial stays off after renderFx() + BAK_HOOKS.dials() (0 .bakKf, kfBake === 0).
   - Zero console/page errors across all 4 runs.
   python3 tools/ui-tests/taskBAK.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const BAK={' not in SRC or 'window.BAK_HOOKS=' not in SRC:
    print('task BAK (baked static drawing) is not in this index.html yet: nothing to test')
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
        "edge": 0,
        "fxHide": False,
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
        "()=>{try{return AudioLab.run('typeof BAK===\"object\"&&typeof BKF===\"object\"&&typeof BAK_HOOKS===\"object\"&&typeof bakOn===\"function\"&&typeof bakEdge===\"function\"&&typeof bakKfScan===\"function\"&&typeof renderFx===\"function\"')}catch(e){return false}}",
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
    const kns = [...document.querySelectorAll('#fxin .kn')];
    let uni = 0, bi = 0, vis = 0;
    for (const el of kns) {
        const v = bakKfVal(el);
        const sv = el.querySelector(':scope>svg:not(.bakKs)');
        const r = sv ? sv.getBoundingClientRect() : {width: 0, height: 0};
        if (r.width > 2 && r.height > 2) vis++;
        if (v) { if (v.bi) bi++; else uni++; }
    }
    return {total: kns.length, vis, uni, bi};
})()"""

WAIT_BAKED_JS = """()=>{try{return AudioLab.run('(()=>{const kns=[...document.querySelectorAll("#fxin .kn")].filter(el=>{const sv=el.querySelector(":scope>svg:not(.bakKs)");if(!sv)return false;const r=sv.getBoundingClientRect();return r.width>2&&r.height>2&&bakKfVal(el)});const b=[...document.querySelectorAll("#fxin .kn.bakKf")];const ready=[...BKF.cache.values()].every(a=>a.url&&a.url.startsWith("blob:"));return kns.length>0&&b.length>=kns.length&&ready})()')}catch(e){return false}}"""

root = os.path.dirname(os.path.abspath(F))

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS)

    # =========================================================================
    # RUN 1: Retina (dpr=2), normal Full look, UI.edge=0, all BAK pieces active
    # =========================================================================
    print('--- Run 1: Retina (dpr=2), default UI.bakX on ---', flush=True)
    ctx1, pg1, logs1, R1 = open_ctx(b, root, [make_ui_init('bak_r1')], dpr=2)

    # 1. Presence, exports, hooks, CSS & default switches
    pres = J(
        R1,
        """(() => {
            const st = document.getElementById('bakCss');
            const cssText = st ? st.textContent : '';
            const ksRule = [...document.head.querySelectorAll('style')].some(
                s => (s.textContent || '').includes('.kn>svg.bakKs{display:none!important}')
            );
            const panels = ['.lg', '.fwin', '#ctxm', '.modal>div', '.setw'];
            const allSelectors = panels.every(
                p => cssText.includes('html.bakE0 ' + p + '::before') && cssText.includes('html.bakE0 ' + p + '::after')
            );
            const n = BAK_HOOKS.n();
            return {
                hasBAK: typeof BAK === 'object' && !!BAK.n,
                hasBKF: typeof BKF === 'object' && BKF.N === 256 && BKF.C === 16 && BKF.cache instanceof Map,
                hasFns: [
                    bakOn, bakEdge, bakKfId, bakKfKids, bakKfSt, bakKfSt2, bakKfDraw,
                    bakKfAtlas, bakKfVal, bakKfPos, bakKfOff, bakKfOne, bakKfWant,
                    bakKfScan, bakKfSoon
                ].every(f => typeof f === 'function'),
                hooksMatch: BAK_HOOKS.edge === bakEdge && BAK_HOOKS.dials === bakKfScan && typeof BAK_HOOKS.n === 'function',
                onAll: bakOn(),
                onEdge: bakOn('Edge'),
                onDial: bakOn('Dial'),
                onSolid: bakOn('Solid'),
                wantDial: bakKfWant(),
                dpr: window.devicePixelRatio,
                dpr0: window.XLT_DPR0 ? XLT_DPR0() : window.devicePixelRatio,
                hasCss: !!(st && st.parentNode === document.head),
                allSelectors,
                cssHides: cssText.includes('{display:none!important}'),
                ksRule,
                statKeys: Object.keys(n).sort(),
                n,
            };
        })()""",
    )
    ok(
        pres['hasBAK'] and pres['hasBKF'] and pres['hasFns'] and pres['hooksMatch'],
        'Run 1: BAK, BKF, all 15 bak* helpers, and BAK_HOOKS (n, edge, dials) present',
        pres,
    )
    ok(
        pres['onAll']
        and pres['onEdge']
        and pres['onDial']
        and pres['onSolid']
        and pres['wantDial']
        and pres['dpr0'] >= 1.5,
        'Run 1: bakOn() and all 3 pieces default to true; bakKfWant() is true on Retina (dpr=2)',
        pres,
    )
    ok(
        pres['hasCss'] and pres['allSelectors'] and pres['cssHides'] and pres['ksRule'],
        'Run 1: #bakCss targets all 5 glass panels (::before & ::after) under html.bakE0 and .bakKs rule is mounted',
        pres,
    )
    ok(
        pres['statKeys'] == ['edge', 'kfBake', 'kfCache', 'kfMove', 'kfOff', 'kfScan', 'kfSkip', 'kfUse', 'solid'],
        'Run 1: BAK_HOOKS.n() exposes all expected counter keys',
        pres['statKeys'],
    )

    # 2. Piece 3 — Solid (#arr opaque alpha:false at boot)
    solid1 = J(
        R1,
        """(() => {
            const arrEl = document.getElementById('arr');
            const mapEl = document.getElementById('map');
            const fresh = document.createElement('canvas');
            const arrAttr = arrEl.getContext('2d').getContextAttributes();
            const mapAttr = mapEl.getContext('2d').getContextAttributes();
            const freshAttr = fresh.getContext('2d').getContextAttributes();
            return {
                flag: window.__bakSolid,
                statSolid: BAK_HOOKS.n().solid,
                arrAlpha: arrAttr ? arrAttr.alpha : null,
                mapAlpha: mapAttr ? mapAttr.alpha : null,
                freshAlpha: freshAttr ? freshAttr.alpha : null,
            };
        })()""",
    )
    ok(
        solid1['flag'] == 1
        and solid1['statSolid'] is True
        and solid1['arrAlpha'] is False
        and solid1['mapAlpha'] is True
        and solid1['freshAlpha'] is True,
        'Run 1 Solid: #arr 2d context has alpha:false (__bakSolid=1) while #map and fresh canvases keep alpha:true',
        solid1,
    )

    # 3. Piece 1 — Edge (glass edge light off while --edge is 0)
    edge1 = J(
        R1,
        """(() => {
            const r = document.documentElement;
            const dOf = sel => {
                const el = document.querySelector(sel);
                return el ? [getComputedStyle(el, '::before').display, getComputedStyle(el, '::after').display] : null;
            };
            const init = {
                varVal: r.style.getPropertyValue('--edge'),
                hasE0: r.classList.contains('bakE0'),
                cnt: BAK.n.edge,
                fx: dOf('#fx'),
                tr: dOf('#tr'),
                hg: dOf('#hglass'),
            };
            // Turn edge light on (Full look has fxGet().edge === true)
            UI.edge = 60;
            applyTrans();
            const on60 = {
                varVal: r.style.getPropertyValue('--edge'),
                hasE0: r.classList.contains('bakE0'),
                cnt: BAK.n.edge,
                fx: dOf('#fx'),
            };
            // Return edge light to 0
            UI.edge = 0;
            applyTrans();
            const back0 = {
                varVal: r.style.getPropertyValue('--edge'),
                hasE0: r.classList.contains('bakE0'),
                cnt: BAK.n.edge,
                fx: dOf('#fx'),
            };
            // Idempotent repeat while still 0
            applyTrans();
            const repeat0Cnt = BAK.n.edge;
            // Lighter look (pmSetStop(1)) forces fxGet().edge=false -> --edge stays 0 even with UI.edge=60
            UI.edge = 60;
            pmSetStop(1);
            const lite60 = {
                fxEdge: !!fxGet().edge,
                varVal: r.style.getPropertyValue('--edge'),
                hasE0: r.classList.contains('bakE0'),
            };
            // Restore Full look with UI.edge=0
            UI.edge = 0;
            pmSetStop(3);
            const full0 = {
                fxEdge: !!fxGet().edge,
                varVal: r.style.getPropertyValue('--edge'),
                hasE0: r.classList.contains('bakE0'),
            };
            // Per-piece kill switch UI.bakEdge=false while --edge is 0
            UI.bakEdge = false;
            BAK_HOOKS.edge();
            const pieceOff = {
                hasE0: r.classList.contains('bakE0'),
                fx: dOf('#fx'),
            };
            delete UI.bakEdge;
            BAK_HOOKS.edge();
            const pieceBack = {
                hasE0: r.classList.contains('bakE0'),
                fx: dOf('#fx'),
            };
            return {init, on60, back0, repeat0Cnt, lite60, full0, pieceOff, pieceBack};
        })()""",
    )
    ok(
        edge1['init']['hasE0'] is True
        and edge1['init']['cnt'] >= 1
        and edge1['init']['fx'] == ['none', 'none']
        and edge1['init']['tr'] == ['none', 'none']
        and edge1['init']['hg'] == ['none', 'none'],
        'Run 1 Edge: default UI.edge=0 sets html.bakE0 and hides ::before/::after on #fx, #tr, #hglass',
        edge1['init'],
    )
    ok(
        edge1['on60']['hasE0'] is False
        and float(edge1['on60']['varVal']) > 0
        and edge1['on60']['cnt'] == edge1['init']['cnt'] + 1
        and edge1['on60']['fx'][0] != 'none'
        and edge1['on60']['fx'][1] != 'none',
        'Run 1 Edge: UI.edge=60 + applyTrans() clears html.bakE0, bumps BAK.n.edge, and restores ::before/::after',
        edge1['on60'],
    )
    ok(
        edge1['back0']['hasE0'] is True
        and edge1['back0']['cnt'] == edge1['on60']['cnt'] + 1
        and edge1['back0']['fx'] == ['none', 'none']
        and edge1['repeat0Cnt'] == edge1['back0']['cnt'],
        'Run 1 Edge: returning UI.edge=0 restores html.bakE0 and hides ::before/::after; repeat applyTrans() is idempotent',
        {'back0': edge1['back0'], 'repeat0Cnt': edge1['repeat0Cnt']},
    )
    ok(
        edge1['lite60']['fxEdge'] is False
        and edge1['lite60']['varVal'] == '0.00'
        and edge1['lite60']['hasE0'] is True
        and edge1['full0']['fxEdge'] is True
        and edge1['full0']['hasE0'] is True,
        'Run 1 Edge: Lighter look (fxGet().edge=false) keeps --edge=0.00 and html.bakE0 ON even when UI.edge=60',
        {'lite60': edge1['lite60'], 'full0': edge1['full0']},
    )
    ok(
        edge1['pieceOff']['hasE0'] is False
        and edge1['pieceOff']['fx'][0] != 'none'
        and edge1['pieceBack']['hasE0'] is True
        and edge1['pieceBack']['fx'] == ['none', 'none'],
        'Run 1 Edge: UI.bakEdge=false disables html.bakE0 while --edge=0; restoring UI.bakEdge re-enables it',
        {'off': edge1['pieceOff'], 'back': edge1['pieceBack']},
    )

    # 4. Piece 2 — Dial filmstrips: setup comp (unipolar) + ott (bipolar) on track 0
    fx_setup = J(R1, SETUP_FX_JS)
    ok(
        fx_setup['vis'] >= 8 and fx_setup['uni'] >= 4 and fx_setup['bi'] >= 4,
        'Run 1 Dial setup: #fxin has visible unipolar (comp) and bipolar (ott) dials',
        fx_setup,
    )
    pg1.evaluate(WAIT_FRAME)
    R1("BAK_HOOKS.dials()")
    pg1.wait_for_function(WAIT_BAKED_JS, timeout=15000)

    dial_dom = J(
        R1,
        """(() => {
            const kns = [...document.querySelectorAll('#fxin .kn.bakKf')];
            const bad = [];
            const ids = new Set();
            let uniBaked = 0, biBaked = 0, withScD = 0;
            for (const el of kns) {
                const B = el._bkf;
                const v = bakKfVal(el);
                const sv = el.querySelector(':scope>svg:not(.bakKs)');
                const hold = el.querySelector(':scope>svg.bakKs');
                if (!B || !v || !sv || !hold) { bad.push(['missing', el.dataset.c]); continue; }
                if (v.bi) biBaked++; else uniBaked++;
                ids.add(el.getAttribute('data-bkf'));
                const hDisp = getComputedStyle(hold).display;
                const hAria = hold.getAttribute('aria-hidden');
                const bi = sv.style.getPropertyValue('background-image');
                const br = sv.style.getPropertyValue('background-repeat');
                const bo = sv.style.getPropertyValue('background-origin');
                const bc = sv.style.getPropertyValue('background-clip');
                const bs = sv.style.getPropertyValue('background-size').trim().split(/\\s+/).map(parseFloat);
                const bp = sv.style.getPropertyValue('background-position').trim().split(/\\s+/).map(parseFloat);
                const expSize = [BKF.C * B.cw, Math.ceil(BKF.N / BKF.C) * B.ch];
                const expPos = [-(B.i % BKF.C) * B.cw, -Math.floor(B.i / BKF.C) * B.ch];
                const holdHasKv = !!hold.querySelector('.kv');
                const holdHasKi = !!hold.querySelector('.ki');
                const svHasKv = !!sv.querySelector('.kv');
                const svHasKi = !!sv.querySelector('.ki');
                const staticHidden = [...sv.children].every(c =>
                    c.style.getPropertyValue('visibility') === 'hidden' &&
                    c.style.getPropertyPriority('visibility') === 'important'
                );
                if (hold.querySelector('.scD')) {
                    withScD++;
                    if (!sv.querySelector('.bakScD')) bad.push(['noBakScD', el.dataset.c]);
                }
                if (hDisp !== 'none' || hAria !== 'true') bad.push(['holdStyle', el.dataset.c, hDisp, hAria]);
                if (!/^url\\(["']?blob:/.test(bi)) bad.push(['badBgImg', el.dataset.c, bi]);
                if (br !== 'no-repeat' || bo !== 'content-box' || bc !== 'content-box') bad.push(['badBgBox', el.dataset.c, br, bo, bc]);
                if (bs.length !== 2 || Math.abs(bs[0] - expSize[0]) > 0.05 || Math.abs(bs[1] - expSize[1]) > 0.05) bad.push(['badSize', el.dataset.c, bs, expSize]);
                if (bp.length !== 2 || Math.abs(bp[0] - expPos[0]) > 0.05 || Math.abs(bp[1] - expPos[1]) > 0.05) bad.push(['badPos', el.dataset.c, bp, expPos]);
                if (!holdHasKv || !holdHasKi || svHasKv || svHasKi) bad.push(['kidsMove', el.dataset.c, holdHasKv, holdHasKi, svHasKv, svHasKi]);
                if (!staticHidden) bad.push(['staticVis', el.dataset.c]);
            }
            const n = BAK_HOOKS.n();
            return {
                bakedCount: kns.length,
                uniBaked,
                biBaked,
                withScD,
                uniqueAtlases: ids.size,
                bad,
                n,
                cacheSize: BKF.cache.size,
            };
        })()""",
    )
    ok(
        dial_dom['bakedCount'] >= 8
        and dial_dom['uniBaked'] >= 4
        and dial_dom['biBaked'] >= 4
        and not dial_dom['bad'],
        'Run 1 Dial DOM: all unipolar & bipolar dials baked with .bakKs hidden copy, hidden static ring + .bakScD, and blob: PNG atlas',
        dial_dom,
    )
    ok(
        dial_dom['n']['kfBake'] >= 2
        and dial_dom['n']['kfUse'] > dial_dom['n']['kfBake']
        and dial_dom['uniqueAtlases'] < dial_dom['bakedCount']
        and dial_dom['n']['kfCache'] == dial_dom['cacheSize'],
        'Run 1 Dial sharing: identically styled dials share one pre-drawn filmstrip atlas (kfUse > kfBake)',
        {'baked': dial_dom['bakedCount'], 'atlases': dial_dom['uniqueAtlases'], 'n': dial_dom['n']},
    )

    # 5. Live paintCtl() updates (kfSkip on unchanged, kfMove + background-position + hidden SVG geometry on change)
    dial_move = J(
        R1,
        """(() => {
            const el = document.querySelector('#fxin .kn.bakKf');
            const C = CT.get(el.dataset.c);
            const B = el._bkf;
            const origV = C.get();
            const posOf = () => B.sv.style.getPropertyValue('background-position').trim().split(/\\s+/).map(parseFloat);
            // 1) Unchanged value -> kfSkip increments, kfMove unchanged
            const s0 = BAK.n.kfSkip, m0 = BAK.n.kfMove, i0 = B.i;
            paintCtl(el);
            const skipRes = {dSkip: BAK.n.kfSkip - s0, dMove: BAK.n.kfMove - m0, sameI: B.i === i0};
            // 2) Move to n=0 (min boundary -> frame 0 -> 0px, 0px)
            const m1 = BAK.n.kfMove;
            C.set(C.spec.v(0));
            paintCtl(el);
            const at0 = {
                i: B.i,
                pos: posOf(),
                dMove: BAK.n.kfMove - m1,
                kvD: el.querySelector('.bakKs .kv').getAttribute('d') || '',
                kiX2: parseFloat(el.querySelector('.bakKs .ki').getAttribute('x2')),
                kiY2: parseFloat(el.querySelector('.bakKs .ki').getAttribute('y2')),
            };
            // 3) Move to n=0.5 (mid -> frame 128 -> col 0, row 8)
            const m2 = BAK.n.kfMove;
            C.set(C.spec.v(0.5));
            paintCtl(el);
            const expMid = [-(B.i % BKF.C) * B.cw, -Math.floor(B.i / BKF.C) * B.ch];
            const atMid = {
                i: B.i,
                pos: posOf(),
                expPos: expMid,
                dMove: BAK.n.kfMove - m2,
                kvD: el.querySelector('.bakKs .kv').getAttribute('d') || '',
                kiX2: parseFloat(el.querySelector('.bakKs .ki').getAttribute('x2')),
                kiY2: parseFloat(el.querySelector('.bakKs .ki').getAttribute('y2')),
            };
            // 4) Move to n=1 (max boundary -> frame 255 -> col 15, row 15)
            const m3 = BAK.n.kfMove;
            C.set(C.spec.v(1));
            paintCtl(el);
            const expMax = [-15 * B.cw, -15 * B.ch];
            const at1 = {
                i: B.i,
                pos: posOf(),
                expPos: expMax,
                dMove: BAK.n.kfMove - m3,
                kvD: el.querySelector('.bakKs .kv').getAttribute('d') || '',
            };
            // Restore original value
            C.set(origV);
            paintCtl(el);
            return {skipRes, at0, atMid, at1};
        })()""",
    )
    ok(
        dial_move['skipRes']['dSkip'] == 1
        and dial_move['skipRes']['dMove'] == 0
        and dial_move['skipRes']['sameI'] is True,
        'Run 1 Dial paintCtl: unchanged value hits kfSkip without touching background-position',
        dial_move['skipRes'],
    )
    ok(
        dial_move['at0']['i'] == 0
        and abs(dial_move['at0']['pos'][0]) < 0.05
        and abs(dial_move['at0']['pos'][1]) < 0.05
        and dial_move['atMid']['i'] == round(0.5 * 255)
        and abs(dial_move['atMid']['pos'][0] - dial_move['atMid']['expPos'][0]) < 0.05
        and abs(dial_move['atMid']['pos'][1] - dial_move['atMid']['expPos'][1]) < 0.05
        and dial_move['at1']['i'] == 255
        and abs(dial_move['at1']['pos'][0] - dial_move['at1']['expPos'][0]) < 0.05
        and abs(dial_move['at1']['pos'][1] - dial_move['at1']['expPos'][1]) < 0.05
        and dial_move['atMid']['dMove'] == 1
        and dial_move['at1']['dMove'] == 1,
        'Run 1 Dial paintCtl: n=0, n=0.5, n=1 map to exact filmstrip frames (0, 128, 255) and background-position',
        dial_move,
    )
    ok(
        dial_move['at0']['kvD'] != dial_move['at1']['kvD']
        and abs(dial_move['atMid']['kiX2'] - 18.0) < 0.2
        and dial_move['atMid']['kiY2'] < 10.0,
        'Run 1 Dial paintCtl: hidden SVG .kv/.ki inside .bakKs still update geometry for KRW & callers',
        {'at0_kv': dial_move['at0']['kvD'], 'atMid_ki': [dial_move['atMid']['kiX2'], dial_move['atMid']['kiY2']], 'at1_kv': dial_move['at1']['kvD']},
    )

    # 6. Unit contracts: bakKfId, bakKfKids, bakKfSt, bakKfDraw (unipolar & bipolar), custom-bg skip
    units = J(
        R1,
        """(() => {
            // bakKfId stability
            const idA1 = bakKfId('__bak_test_key_A__');
            const idA2 = bakKfId('__bak_test_key_A__');
            const idB = bakKfId('__bak_test_key_B__');
            BKF.ids.delete('__bak_test_key_A__');
            BKF.ids.delete('__bak_test_key_B__');

            // bakKfKids accepts standard children and rejects unknown child
            const ns = 'http://www.w3.org/2000/svg';
            const svGood = document.createElementNS(ns, 'svg');
            for (const cls of ['scT', 'scD', 'kb', 'kv', 'ki']) {
                const c = document.createElementNS(ns, cls === 'scD' ? 'circle' : cls === 'ki' ? 'line' : 'path');
                c.setAttribute('class', cls);
                svGood.appendChild(c);
            }
            const goodKids = bakKfKids(svGood);
            const extra = document.createElementNS(ns, 'rect');
            extra.setAttribute('class', 'customRing');
            svGood.appendChild(extra);
            const badKids = bakKfKids(svGood);

            // bakKfSt reads static ring visibility as 'visible' even while hidden by BAK, and restores hidden!important
            const baked = document.querySelector('#fxin .kn.bakKf');
            const kb = baked.querySelector(':scope>svg:not(.bakKs) .kb');
            const stKb = bakKfSt(kb);
            const kbStillHidden = kb.style.getPropertyValue('visibility') === 'hidden' &&
                kb.style.getPropertyPriority('visibility') === 'important';

            // bakKfDraw: verify unipolar & bipolar pixel drawing (left vs right half around 12 o'clock)
            const parts = [
                {k: 'kb', d: ARCBG, r: 1.15, u: 1, s: {d: 'inline', v: 'visible', st: 'rgb(58,59,68)', sw: '3px', lc: 'round', lj: 'miter', f: 'none', o: 1, fo: 1, ve: 'none'}},
                {k: 'kv', d: '', r: 1.15, u: 1, s: {d: 'inline', v: 'visible', st: 'rgb(255,157,46)', sw: '3px', lc: 'round', lj: 'miter', f: 'none', o: 1, fo: 1, ve: 'none'}},
                {k: 'ki', d: '', r: 1.15, u: 1, s: {d: 'inline', v: 'visible', st: 'rgb(236,237,242)', sw: '2px', lc: 'round', lj: 'miter', f: 'none', o: 1, fo: 1, ve: 'none'}},
                {k: 'scD', d: '', r: 1.15, u: 1, s: {d: 'inline', v: 'visible', st: 'none', sw: '0px', lc: 'butt', lj: 'miter', f: 'rgb(255,181,71)', o: 1, fo: 1, ve: 'none'}},
            ];
            const countOrange = (nVal, bi) => {
                const cv = document.createElement('canvas');
                cv.width = 72; cv.height = 72;
                const g = cv.getContext('2d');
                g.setTransform(2, 0, 0, 2, 0, 0);
                bakKfDraw(g, parts, nVal, bi);
                const d = g.getImageData(0, 0, 72, 72).data;
                let left = 0, right = 0, totalAlpha = 0;
                for (let y = 0; y < 72; y++) {
                    for (let x = 0; x < 72; x++) {
                        const idx = (y * 72 + x) * 4;
                        if (d[idx + 3] > 20) totalAlpha++;
                        // Orange value arc / amber dot has high R and low B
                        if (d[idx + 3] > 80 && d[idx] > 180 && d[idx + 2] < 110) {
                            if (x < 34) left++;
                            else if (x > 38) right++;
                        }
                    }
                }
                return {left, right, totalAlpha};
            };
            const uniLow = countOrange(0.2, false);
            const uniHigh = countOrange(0.85, false);
            const biLeft = countOrange(0.2, true);
            const biRight = countOrange(0.8, true);

            // bakKfOne skips a dial whose <svg> has an opaque background-color
            const fx = document.getElementById('fxin');
            const probeId = '__bak_probe_bg__';
            CT.set(probeId, {kind: 'kn', spec: {n: v => v, v: n => n, f: v => String(v), d: 0.5, bi: false}, get: () => 0.5, set: () => {}});
            const wrap = document.createElement('div');
            wrap.className = 'kn';
            wrap.dataset.c = probeId;
            wrap.innerHTML = '<span>Probe</span><svg viewBox="0 0 36 36" style="width:30px;height:30px;background-color:rgb(20,24,30)"><path class="kb" d="' + ARCBG + '"/><path class="kv"/><line class="ki" x1="18" y1="18" x2="18" y2="9"/></svg><output>0.5</output>';
            fx.appendChild(wrap);
            bakKfOne(wrap);
            const bgSkipped = !wrap.classList.contains('bakKf') && !wrap._bkf;
            wrap.remove();
            CT.delete(probeId);

            return {
                idStable: idA1 === idA2 && idA1 !== idB && /^k\\d+$/.test(idA1),
                goodLen: goodKids ? goodKids.length : -1,
                badNull: badKids === null,
                kbVis: stKb.v,
                kbStillHidden,
                uniLow, uniHigh, biLeft, biRight,
                bgSkipped,
            };
        })()""",
    )
    ok(
        units['idStable'] and units['goodLen'] == 5 and units['badNull'] and units['kbVis'] == 'visible' and units['kbStillHidden'],
        'Run 1 Dial units: bakKfId stable, bakKfKids validates children, bakKfSt reads visible style & keeps hidden!important',
        units,
    )
    ok(
        units['uniLow']['totalAlpha'] > 100
        and units['uniLow']['left'] > 0
        and units['uniLow']['right'] == 0
        and units['uniHigh']['right'] > 0
        and units['biLeft']['left'] > 0
        and units['biLeft']['right'] == 0
        and units['biRight']['right'] > 0
        and units['biRight']['left'] == 0,
        'Run 1 Dial draw: bakKfDraw renders unipolar arcs from -135 deg and bipolar arcs left/right of 12 o\'clock',
        {'uniLow': units['uniLow'], 'uniHigh': units['uniHigh'], 'biLeft': units['biLeft'], 'biRight': units['biRight']},
    )
    ok(
        units['bgSkipped'] is True,
        'Run 1 Dial safety: bakKfOne skips dials whose <svg> already has a non-transparent background-color',
        units['bgSkipped'],
    )

    # 7. Theme change re-bake & cache reuse + scRingsOff re-bake
    orb_before = J(
        R1,
        """(() => ({
            keys: [...document.querySelectorAll('#fxin .kn.bakKf')].map(el => el.getAttribute('data-bkf')),
            kfBake: BAK.n.kfBake,
            kfScan: BAK.n.kfScan,
        }))()""",
    )
    R1("tmApply('chart', {quiet: true})")
    pg1.wait_for_timeout(450)
    pg1.wait_for_function(WAIT_BAKED_JS, timeout=15000)
    chart_after = J(
        R1,
        """(() => ({
            keys: [...document.querySelectorAll('#fxin .kn.bakKf')].map(el => el.getAttribute('data-bkf')),
            kfBake: BAK.n.kfBake,
            kfScan: BAK.n.kfScan,
        }))()""",
    )
    R1("tmApply('orbit', {quiet: true})")
    pg1.wait_for_timeout(450)
    pg1.wait_for_function(WAIT_BAKED_JS, timeout=15000)
    orb_back = J(
        R1,
        """(() => ({
            keys: [...document.querySelectorAll('#fxin .kn.bakKf')].map(el => el.getAttribute('data-bkf')),
            kfBake: BAK.n.kfBake,
            kfScan: BAK.n.kfScan,
        }))()""",
    )
    ok(
        chart_after['kfScan'] > orb_before['kfScan']
        and chart_after['kfBake'] > orb_before['kfBake']
        and chart_after['keys'] != orb_before['keys']
        and orb_back['keys'] == orb_before['keys']
        and orb_back['kfBake'] == chart_after['kfBake'],
        'Run 1 Dial theme hook: tmApply(chart) rebakes new atlases and returning to orbit hits BKF.cache (no extra kfBake)',
        {'orb0': orb_before['kfBake'], 'chart': chart_after['kfBake'], 'orbBack': orb_back['kfBake'], 'keysMatch': orb_back['keys'] == orb_before['keys']},
    )

    # 8. Clean undo with UI.bakDial=false and re-enable from cache
    undo_res = J(
        R1,
        """(() => {
            const before = [...document.querySelectorAll('#fxin .kn.bakKf')];
            const expOrders = before.map(el => el._bkf.kids.map(c => c.className.baseVal || c.getAttribute('class')));
            const off0 = BAK.n.kfOff;
            const bake0 = BAK.n.kfBake;
            UI.bakDial = false;
            BAK_HOOKS.dials();
            const remBak = document.querySelectorAll('.kn.bakKf').length;
            const remHold = document.querySelectorAll('.bakKs, .bakScD').length;
            const restoreBad = [];
            before.forEach((el, idx) => {
                if (el._bkf) restoreBad.push(['stillBkf', idx]);
                if (el.hasAttribute('data-bkf')) restoreBad.push(['stillAttr', idx]);
                const sv = el.querySelector(':scope>svg');
                const gotOrder = [...sv.children].map(c => c.className.baseVal || c.getAttribute('class'));
                if (JSON.stringify(gotOrder) !== JSON.stringify(expOrders[idx])) restoreBad.push(['order', idx, gotOrder, expOrders[idx]]);
                for (const c of sv.children) {
                    if (c.style.getPropertyValue('visibility')) restoreBad.push(['visLeft', idx, c.getAttribute('class')]);
                }
                for (const p of ['background-image', 'background-size', 'background-position', 'background-repeat', 'background-origin', 'background-clip']) {
                    if (sv.style.getPropertyValue(p)) restoreBad.push(['bgLeft', idx, p]);
                }
            });
            const dOff = BAK.n.kfOff - off0;
            // Re-enable: should re-bake synchronously from BKF.cache (A.url already ready)
            delete UI.bakDial;
            BAK_HOOKS.dials();
            return {
                beforeCount: before.length,
                remBak,
                remHold,
                restoreBad,
                dOff,
                rebakedCount: document.querySelectorAll('#fxin .kn.bakKf').length,
                dBakeOnReenable: BAK.n.kfBake - bake0,
            };
        })()""",
    )
    ok(
        undo_res['remBak'] == 0
        and undo_res['remHold'] == 0
        and not undo_res['restoreBad']
        and undo_res['dOff'] == undo_res['beforeCount'],
        'Run 1 Dial undo (UI.bakDial=false): restores all SVG children in original order, strips .bakKs/.bakScD/inline bg',
        undo_res,
    )
    ok(
        undo_res['rebakedCount'] == undo_res['beforeCount']
        and undo_res['dBakeOnReenable'] == 0,
        'Run 1 Dial re-enable: re-bakes all dials immediately from BKF.cache with zero extra kfBake',
        undo_res,
    )

    # 9. XLT_DPR0 keeps bakKfWant() true on Retina even when window.__xltDpr simulates 1x DPR
    xlt_check = J(
        R1,
        """(() => {
            const prev = window.__xltDpr;
            window.__xltDpr = true;
            const fakeDpr = window.devicePixelRatio;
            const realDpr = window.XLT_DPR0 ? XLT_DPR0() : fakeDpr;
            const wantUnderXlt = bakKfWant();
            window.__xltDpr = prev;
            return {fakeDpr, realDpr, wantUnderXlt};
        })()""",
    )
    ok(
        xlt_check['fakeDpr'] == 1 and xlt_check['realDpr'] >= 1.5 and xlt_check['wantUnderXlt'] is True,
        'Run 1 Dial Retina guard: bakKfWant() reads XLT_DPR0() so dials stay sharp even under Extra light 1x DPR',
        xlt_check,
    )

    ok(not logs1, 'Run 1: zero console/page errors', logs1[:4])
    ctx1.close()

    # =========================================================================
    # RUN 2: Non-Retina (dpr=1), default UI.bakX on -> Dial opt-in only
    # =========================================================================
    print('--- Run 2: Non-Retina (dpr=1), default UI.bakX on ---', flush=True)
    ctx2, pg2, logs2, R2 = open_ctx(b, root, [make_ui_init('bak_r2')], dpr=1)

    J(R2, SETUP_FX_JS)
    pg2.evaluate(WAIT_FRAME)
    r2_def = J(
        R2,
        """(() => {
            BAK_HOOKS.dials();
            const arrAttr = document.getElementById('arr').getContext('2d').getContextAttributes();
            return {
                dpr0: window.XLT_DPR0 ? XLT_DPR0() : window.devicePixelRatio,
                wantDef: bakKfWant(),
                bakedDef: document.querySelectorAll('#fxin .kn.bakKf').length,
                edgeE0: document.documentElement.classList.contains('bakE0'),
                solid: BAK_HOOKS.n().solid,
                arrAlpha: arrAttr ? arrAttr.alpha : null,
                kfBake: BAK.n.kfBake,
                kfUse: BAK.n.kfUse,
            };
        })()""",
    )
    ok(
        r2_def['dpr0'] == 1
        and r2_def['wantDef'] is False
        and r2_def['bakedDef'] == 0
        and r2_def['kfBake'] == 0
        and r2_def['kfUse'] == 0,
        'Run 2 (1x screen): Dial filmstrips stay off by default (bakKfWant=false, 0 baked dials)',
        r2_def,
    )
    ok(
        r2_def['edgeE0'] is True and r2_def['solid'] is True and r2_def['arrAlpha'] is False,
        'Run 2 (1x screen): Edge (html.bakE0) and Solid (#arr alpha:false) stay active at 1x',
        r2_def,
    )
    # Opt-in UI.bakDial=true on 1x
    R2("UI.bakDial = true; BAK_HOOKS.dials();")
    pg2.wait_for_function(WAIT_BAKED_JS, timeout=15000)
    r2_opt = J(
        R2,
        """(() => {
            const wantOn = bakKfWant();
            const bakedOn = document.querySelectorAll('#fxin .kn.bakKf').length;
            const kfBakeOn = BAK.n.kfBake;
            UI.bakDial = false;
            BAK_HOOKS.dials();
            return {
                wantOn,
                bakedOn,
                kfBakeOn,
                bakedAfterOff: document.querySelectorAll('#fxin .kn.bakKf').length,
            };
        })()""",
    )
    ok(
        r2_opt['wantOn'] is True
        and r2_opt['bakedOn'] >= 8
        and r2_opt['kfBakeOn'] >= 2
        and r2_opt['bakedAfterOff'] == 0,
        'Run 2 (1x screen): opt-in UI.bakDial=true bakes dials cleanly and UI.bakDial=false restores them',
        r2_opt,
    )
    ok(not logs2, 'Run 2: zero console/page errors', logs2[:4])
    ctx2.close()

    # =========================================================================
    # RUN 3: Per-piece boot switch UI.bakSolid=false (dpr=2)
    # =========================================================================
    print('--- Run 3: Retina (dpr=2), booted with UI.bakSolid=false ---', flush=True)
    ctx3, pg3, logs3, R3 = open_ctx(
        b, root, [make_ui_init('bak_r3', {'bakSolid': False})], dpr=2
    )
    r3 = J(
        R3,
        """(() => {
            const arrAttr = document.getElementById('arr').getContext('2d').getContextAttributes();
            return {
                bakSolid: UI.bakSolid,
                onSolid: bakOn('Solid'),
                onEdge: bakOn('Edge'),
                wantDial: bakKfWant(),
                flag: typeof window.__bakSolid === 'undefined' ? 'undef' : window.__bakSolid,
                statSolid: BAK_HOOKS.n().solid,
                arrAlpha: arrAttr ? arrAttr.alpha : null,
                edgeE0: document.documentElement.classList.contains('bakE0'),
            };
        })()""",
    )
    ok(
        r3['bakSolid'] is False
        and r3['onSolid'] is False
        and r3['flag'] == 'undef'
        and r3['statSolid'] is False
        and r3['arrAlpha'] is True
        and r3['onEdge'] is True
        and r3['edgeE0'] is True
        and r3['wantDial'] is True,
        'Run 3 (UI.bakSolid=false): #arr keeps alpha:true (__bakSolid unset) while Edge and Dial stay active',
        r3,
    )
    ok(not logs3, 'Run 3: zero console/page errors', logs3[:4])
    ctx3.close()

    # =========================================================================
    # RUN 4: Global kill switch (dpr=2, booted with UI.bakX=false)
    # =========================================================================
    print('--- Run 4: Retina (dpr=2), booted with UI.bakX=false ---', flush=True)
    ctx4, pg4, logs4, R4 = open_ctx(
        b, root, [make_ui_init('bak_r4', {'bakX': False})], dpr=2
    )
    J(R4, SETUP_FX_JS)
    pg4.evaluate(WAIT_FRAME)
    r4 = J(
        R4,
        """(() => {
            BAK_HOOKS.edge();
            BAK_HOOKS.dials();
            const arrAttr = document.getElementById('arr').getContext('2d').getContextAttributes();
            const fxEl = document.getElementById('fx');
            return {
                bakX: UI.bakX,
                anyOn: bakOn() || bakOn('Edge') || bakOn('Dial') || bakOn('Solid') || bakKfWant(),
                flag: typeof window.__bakSolid === 'undefined' ? 'undef' : window.__bakSolid,
                arrAlpha: arrAttr ? arrAttr.alpha : null,
                edgeE0: document.documentElement.classList.contains('bakE0'),
                fxBefore: fxEl ? getComputedStyle(fxEl, '::before').display : '',
                bakedCount: document.querySelectorAll('#fxin .kn.bakKf').length,
                stats: BAK_HOOKS.n(),
            };
        })()""",
    )
    ok(
        r4['bakX'] is False
        and r4['anyOn'] is False
        and r4['flag'] == 'undef'
        and r4['arrAlpha'] is True
        and r4['edgeE0'] is False
        and r4['fxBefore'] != 'none'
        and r4['bakedCount'] == 0
        and r4['stats']['solid'] is False
        and r4['stats']['edge'] == 0
        and r4['stats']['kfBake'] == 0
        and r4['stats']['kfUse'] == 0,
        'Run 4 (UI.bakX=false): all 3 BAK pieces stay completely inactive (Edge, Dial, Solid all off)',
        r4,
    )
    ok(not logs4, 'Run 4: zero console/page errors', logs4[:4])
    ctx4.close()

    b.close()

print(f'\nResult: {N[0] - len(FAIL)}/{N[0]} passed, {len(FAIL)} failed', flush=True)
sys.exit(1 if FAIL else 0)
