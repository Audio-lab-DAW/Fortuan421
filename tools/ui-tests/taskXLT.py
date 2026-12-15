#!/usr/bin/env python3
# for: task GEM-70
# target: task XLT (v1.545), XLT 2 (v1.548), XLT 3 (v1.551), XLT 4 (v1.552) (15 Dec 2026): Extra light mode for small and old computers — early devicePixelRatio 1x getter (XLT_DPR0), Settings > Performance > Extra light switch & piece checkboxes (#xltBox / XLT_P), Look (pmEff->0), Half (bmaHalfWant), Dpr (__xltDpr), Lights (body.xltNoL / .lspL), Soft (#xltSoft blurred box-shadow removal keeping hard 0-blur shadows), Fps (pr3DynOn / pr3DynGate 30 fps), Extras (lvmExtrasOff / body.lvmL / lvmchange), Mix (drawMixer 30/15 split / xltFew), MixPic (mxcG clear & skip on unselected Mixer strips), Under (drawArr 15/s behind open Mixer), Sse (sseTick 15/s / sseTween no-op / ufScGeo & sseMxCv selected-only), Hdr (culRate 15/s unselected), Iv (drawIV 15/s playing, full while held), Map (lfMvTick 15/s), Viz (vizFrame 10/s), xlt.toggle command, xltOldMac GPU detection, fpsTrack slow-FPS offer, and boot-time localStorage persistence
"""Task XLT (1–4, Extra light mode for small and old computers):
   - Run 1 (Retina device_scale_factor=2, default UI.xlt unset):
     * Presence & defaults: XLT, XLT_P, XLT_HOOKS (on, set, piece, oldMac, gpu, n),
       XLT_DPR0, xltOn, xltPlaying, xltFew, xltSplit, xltHard, xltSoftBuild,
       xltSoftSync, xltApply, xltSet, xltPiece, xltSync, xltSettings, xltGpu,
       xltOldMac; #xltCss in <head>; command palette entry 'xlt.toggle'. At rest
       with UI.xlt unset: xltOn() is false, __xltDpr is false, devicePixelRatio
       === 2, XLT_DPR0() === 2, body has no .xlt/.xltNoL, XLT.soft is null.
     * Settings > Performance UI (#xltBox): opens after #lvmBox (or .pmhero),
       Off pressed / On unpressed, .xltList.off with 12 checkboxes matching XLT_P
       all checked & disabled; clicking On flips UI.xlt=true, removes .off,
       enables all 12 checkboxes, persists xlt:true in localStorage.
     * Look (pmEff): with UI.pm={on:true,st:3}, pmEff()===0, body.fxmin & body.lite
       set while UI.pm.st stays 3; unticking Look restores pmEff()===3; re-ticking
       restores 0 and deletes UI.xltLook.
     * Half (bmaHalfWant): true when xltOn('Half') & UI.bmaHalf!==false; false
       when UI.xltHalf=false or UI.bmaHalf=false.
     * Dpr (devicePixelRatio): __xltDpr===true, devicePixelRatio===1, XLT_DPR0()===2;
       unticking Dpr restores devicePixelRatio===2 & increments FITV; re-ticking
       returns to 1.
     * Lights (body.xltNoL): body.xltNoL set and .lspL computed display==='none';
       unticking Lights removes xltNoL and restores .lspL display.
     * Soft (#xltSoft, xltSplit, xltHard): unit contracts for nested parentheses,
       hard 0-blur retention, blurred removal, mixed multi-shadow stripping, and
       var()/calc() passthrough; #xltSoft in <head> with XLT.soft.n > 50 and
       sheet.disabled===false; live probe confirms blurred box-shadow becomes
       'none' while hard 0-blur shadow survives; UI.xltSoft=false disables sheet.
     * Fps (pr3DynOn, pr3DynGate): pr3DynOn()===true even with UI.fpsCap=0;
       deterministic 60 Hz timestamp sweep yields 30 fps cadence (fpsSkip++),
       caches repeated timestamps, passes through at <=33 Hz; UI.xltFps=false
       disables pr3DynOn when UI.fpsCap===0.
     * Extras (lvmExtrasOff, body.lvmL, lvmchange): lvmExtrasOff()===true and
       body.lvmL set with Live mode off; survives lvmSet(); unticking Extras
       fires lvmchange with extrasOff:false and removes body.lvmL.
     * Mix & MixPic (drawMixer, xltFew, mxcG): on open Mixer with >=3 tracks:
       xltFew() selects selT + master; drawMixer while playing runs mixFull ->
       mixSkip (<30 ms) -> mixFew (30..64 ms) with MXV restored in finally;
       mxcG returns real MXC.g for master & selT, clears & returns dummy MXC.ng
       (picSkip++) for unselected strips; UI.xltMixPic=false restores MXC.g.
     * Under (drawArr): behind open Mixer while playing, second call within 64 ms
       skips (underSkip++) and sets dirty=true on full redraw (not on phOnly=true);
       XLT.held=true or UI.xltUnder=false bypasses throttle.
     * Sse (sseTick, sseTween, ufScGeo, sseMxCv): sseTick throttles at 64 ms
       (sse / sseSkip); sseTween is a no-op while on; ufScGeo & sseMxCv return
       null and set _xltCl=1 on unselected tracks while keeping selT; xltApply()
       resets _xltCl=0.
     * Hdr (culRate): selT passes unthrottled; unselected header throttled at
       64 ms (hdrSkip++).
     * Iv (drawIV): throttled at 64 ms while playing (ivSkip++); unthrottled
       while XLT.held=true or stopped.
     * Map (lfMvTick) & Viz (vizFrame): live lfMvTick loop increments mapSkip > 0;
       vizFrame skips <96 ms (vizSkip++) and advances XLT.vz at >=96 ms.
     * Command palette (xlt.toggle) & clean switch-off: toggles UI.xlt off,
       restores pmEff, devicePixelRatio, body classes, #xltSoft.sheet.disabled,
       Settings UI, and localStorage; toggles back on cleanly.
     * Hardware detection (xltOldMac) & slow-FPS offer (fpsTrack): matrix across
       platform/GPU strings; 30th consecutive <24 fps half-second window during
       playback sets XLT.offer=true and posts 'xlt-offer' notification, suppressed
       once offered or when UI.xlt===false.
   - Run 2 (Retina device_scale_factor=2, boot with localStorage xlt:true):
     * Early <script> getter sets __xltDpr=true, devicePixelRatio=1, XLT_DPR0()=2
       immediately; body.xlt, body.xltNoL, body.fxmin, body.lvmL, and #xltSoft
       are active on startup; live Map loop accumulates mapSkip > 0.
   - Run 3 (Retina device_scale_factor=2, boot with localStorage xlt:true, xltDpr:false):
     * Early <script> respects xltDpr:false: __xltDpr=false, devicePixelRatio=2,
       XLT_DPR0()=2 while body.xlt=true and other pieces stay active.
   - Zero console/page errors across all runs.
   python3 tools/ui-tests/taskXLT.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if 'const XLT={' not in SRC or 'window.XLT_HOOKS=' not in SRC:
    print('task XLT (Extra light mode) is not in this index.html yet: nothing to test')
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
        "pm": {"on": True, "st": 3, "user": True},
        "mxs": {"cab": False},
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
        "()=>{try{return AudioLab.run('typeof XLT===\"object\"&&typeof XLT_HOOKS===\"object\"&&typeof xltOn===\"function\"&&typeof xltSet===\"function\"&&typeof openSettings===\"function\"')}catch(e){return false}}",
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
            and 'favicon' not in m.text
            and 'AudioContext' not in m.text
            and 'context is closed' not in m.text
        ):
            logs.append('console: ' + m.text)

    pg.on('console', con)
    pg.on('pageerror', lambda e: logs.append('pageerror: ' + str(e)))
    for sc in init_scripts:
        pg.add_init_script(sc)
    attach_routes(pg, root)
    pg.goto('https://app.test/index.html', wait_until='domcontentloaded', timeout=120000)
    wait_ready(pg)
    R = lambda expr: pg.evaluate("e=>AudioLab.run(e)", expr)
    return ctx, pg, R, logs


root = os.path.dirname(os.path.abspath(F)) or '.'

with sync_playwright() as p:
    b = p.chromium.launch(headless=True, args=ARGS)

    # =========================================================================
    # Run 1: Retina (2x) default off -> interactive toggle -> all 15 pieces ->
    #        command palette toggle off -> hardware detection & slow-FPS offer
    # =========================================================================
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('xlt_run1')], dpr=2)
    try:
        # 1. Presence, stylesheets, command palette, default-off state
        pres = J(R, """(()=>{
            const fnNames = [
                'xltOn','xltPlaying','xltFew','xltSplit','xltHard',
                'xltSoftBuild','xltSoftSync','xltApply','xltSet','xltPiece',
                'xltSync','xltSettings','xltGpu','xltOldMac'
            ];
            const missingFns = fnNames.filter(k => typeof eval(k) !== 'function');
            const hookKeys = ['on','set','piece','oldMac','gpu','n'];
            const missingHooks = hookKeys.filter(k => typeof XLT_HOOKS[k] !== 'function');
            const cssEl = document.getElementById('xltCss');
            const n = XLT_HOOKS.n();
            return {
                hasXlt: typeof XLT === 'object' && XLT !== null,
                pLen: Array.isArray(XLT_P) ? XLT_P.length : -1,
                pKeys: Array.isArray(XLT_P) ? XLT_P.map(x => x[0]) : [],
                missingFns,
                missingHooks,
                hasDpr0: typeof window.XLT_DPR0 === 'function',
                dpr0: typeof window.XLT_DPR0 === 'function' ? window.XLT_DPR0() : -1,
                dpr: window.devicePixelRatio,
                xltDprFlag: !!window.__xltDpr,
                hasCss: !!(cssEl && cssEl.tagName === 'STYLE' && cssEl.textContent.includes('xltNoL')),
                hasCmd: typeof SCM !== 'undefined' && SCM.has('xlt.toggle'),
                on: xltOn(),
                bodyXlt: document.body.classList.contains('xlt'),
                bodyNoL: document.body.classList.contains('xltNoL'),
                softNull: XLT.soft === null,
                eff: pmEff(),
                nOn: n.on,
                nSoft: n.soft,
                nEff: n.eff,
            };
        })()""")
        ok(
            pres['hasXlt'] and not pres['missingFns'] and not pres['missingHooks'],
            'R1: XLT state, helper functions, and XLT_HOOKS present',
            pres,
        )
        ok(
            pres['pLen'] == 12
            and pres['pKeys'] == ['Look', 'Half', 'Dpr', 'Lights', 'Fps', 'Extras', 'Mix', 'Sse', 'Map', 'Hdr', 'Iv', 'Viz'],
            'R1: XLT_P lists the 12 UI piece checkboxes in order',
            pres['pKeys'],
        )
        ok(
            pres['hasCss'] and pres['hasCmd'] and pres['hasDpr0'],
            'R1: #xltCss stylesheet, xlt.toggle command, and XLT_DPR0() installed',
            pres,
        )
        ok(
            pres['on'] is False
            and pres['xltDprFlag'] is False
            and pres['dpr0'] == 2
            and pres['dpr'] == 2
            and pres['bodyXlt'] is False
            and pres['bodyNoL'] is False
            and pres['softNull'] is True
            and pres['eff'] == 3
            and pres['nOn'] is False
            and pres['nSoft'] == 0,
            'R1: default-off state leaves Retina DPR=2, Full effects, and no #xltSoft sheet',
            pres,
        )

        # 2. Settings > Performance UI (#xltBox) and clicking On
        set_off = J(R, """(()=>{
            openSettings('perf');
            xltSettings();
            const sec = document.querySelector('#setBody section[data-page=perf]');
            const box = sec && sec.querySelector('#xltBox');
            const lv = sec && sec.querySelector('#lvmBox');
            const btnOff = box && box.querySelector('.xltSeg button[data-xlt="off"]');
            const btnOn = box && box.querySelector('.xltSeg button[data-xlt="on"]');
            const list = box && box.querySelector('.xltList');
            const chks = box ? [...box.querySelectorAll('input[data-xp]')] : [];
            return {
                hasSec: !!sec,
                hasBox: !!box,
                afterLvm: !!(lv && box && lv.nextElementSibling === box),
                offPressed: btnOff && btnOff.getAttribute('aria-pressed'),
                onPressed: btnOn && btnOn.getAttribute('aria-pressed'),
                listOff: !!(list && list.classList.contains('off')),
                chkCount: chks.length,
                allChecked: chks.every(c => c.checked),
                allDisabled: chks.every(c => c.disabled),
            };
        })()""")
        ok(
            set_off['hasSec'] and set_off['hasBox'] and set_off['afterLvm'],
            'R1: #xltBox mounted in Settings > Performance right after #lvmBox',
            set_off,
        )
        ok(
            set_off['offPressed'] == 'true'
            and set_off['onPressed'] == 'false'
            and set_off['listOff'] is True
            and set_off['chkCount'] == 12
            and set_off['allChecked'] is True
            and set_off['allDisabled'] is True,
            'R1: #xltBox starts Off with 12 checked, disabled piece boxes and .xltList.off',
            set_off,
        )

        # Click the On button via DOM click
        set_on = J(R, """(()=>{
            const btnOn = document.querySelector('#xltBox .xltSeg button[data-xlt="on"]');
            btnOn.click();
            const btnOff = document.querySelector('#xltBox .xltSeg button[data-xlt="off"]');
            const list = document.querySelector('#xltBox .xltList');
            const chks = [...document.querySelectorAll('#xltBox input[data-xp]')];
            const saved = JSON.parse(localStorage.getItem('audiolab-ui') || '{}');
            return {
                uiXlt: UI.xlt,
                savedXlt: saved.xlt,
                onPressed: btnOn.getAttribute('aria-pressed'),
                offPressed: btnOff.getAttribute('aria-pressed'),
                listOff: list.classList.contains('off'),
                allEnabled: chks.every(c => !c.disabled),
                allChecked: chks.every(c => c.checked),
                bodyXlt: document.body.classList.contains('xlt'),
                bodyNoL: document.body.classList.contains('xltNoL'),
                bodyFxmin: document.body.classList.contains('fxmin'),
                bodyLite: document.body.classList.contains('lite'),
                bodyLvmL: document.body.classList.contains('lvmL'),
            };
        })()""")
        pg.evaluate(WAIT_FRAME)
        ok(
            set_on['uiXlt'] is True
            and set_on['savedXlt'] is True
            and set_on['onPressed'] == 'true'
            and set_on['offPressed'] == 'false'
            and set_on['listOff'] is False
            and set_on['allEnabled'] is True
            and set_on['allChecked'] is True,
            'R1: clicking Extra light On flips UI.xlt, enables 12 boxes, and saves to localStorage',
            set_on,
        )
        ok(
            set_on['bodyXlt'] and set_on['bodyNoL'] and set_on['bodyFxmin'] and set_on['bodyLite'] and set_on['bodyLvmL'],
            'R1: Extra light On sets body.xlt, body.xltNoL, body.fxmin, body.lite, and body.lvmL',
            set_on,
        )

        # 3. Piece: Look (pmEff -> 0 while preserving UI.pm.st)
        look_res = J(R, """(()=>{
            const stBefore = UI.pm && UI.pm.st;
            const effOn = pmEff();
            const chk = document.querySelector('#xltBox input[data-xp="Look"]');
            chk.checked = false;
            chk.dispatchEvent(new Event('change', {bubbles: true}));
            const effOff = pmEff();
            const fxminOff = document.body.classList.contains('fxmin');
            const uiLookOff = UI.xltLook;
            chk.checked = true;
            chk.dispatchEvent(new Event('change', {bubbles: true}));
            const effBack = pmEff();
            const hasKeyBack = Object.prototype.hasOwnProperty.call(UI, 'xltLook');
            return {stBefore, effOn, effOff, fxminOff, uiLookOff, effBack, hasKeyBack, stAfter: UI.pm && UI.pm.st};
        })()""")
        ok(
            look_res['stBefore'] == 3
            and look_res['stAfter'] == 3
            and look_res['effOn'] == 0
            and look_res['effOff'] == 3
            and look_res['fxminOff'] is False
            and look_res['uiLookOff'] is False
            and look_res['effBack'] == 0
            and look_res['hasKeyBack'] is False,
            'R1: Look piece forces pmEff()===0 without overwriting UI.pm.st, checkbox toggles cleanly',
            look_res,
        )

        # 4. Piece: Half (bmaHalfWant)
        half_res = J(R, """(()=>{
            const prevBma = UI.bmaHalf;
            try {
                delete UI.bmaHalf;
                const wOn = bmaHalfWant();
                xltPiece('Half', false);
                const wPieceOff = bmaHalfWant();
                xltPiece('Half', true);
                UI.bmaHalf = false;
                const wBmaOff = bmaHalfWant();
                delete UI.bmaHalf;
                const wBack = bmaHalfWant();
                return {wOn, wPieceOff, wBmaOff, wBack};
            } finally {
                if (prevBma === undefined) delete UI.bmaHalf; else UI.bmaHalf = prevBma;
                xltPiece('Half', true);
            }
        })()""")
        ok(
            half_res['wOn'] is True
            and half_res['wPieceOff'] is False
            and half_res['wBmaOff'] is False
            and half_res['wBack'] is True,
            'R1: Half piece drives bmaHalfWant() and respects UI.xltHalf=false and UI.bmaHalf=false',
            half_res,
        )

        # 5. Piece: Dpr (1x canvas getter on Retina, XLT_DPR0() stays real 2x)
        dpr_res = J(R, """(()=>{
            const onFlag = !!window.__xltDpr;
            const onDpr = window.devicePixelRatio;
            const onReal = window.XLT_DPR0();
            const fit0 = typeof FITV === 'number' ? FITV : -1;
            xltPiece('Dpr', false);
            const offFlag = !!window.__xltDpr;
            const offDpr = window.devicePixelRatio;
            const offReal = window.XLT_DPR0();
            const fit1 = typeof FITV === 'number' ? FITV : -1;
            xltPiece('Dpr', true);
            const backFlag = !!window.__xltDpr;
            const backDpr = window.devicePixelRatio;
            const fit2 = typeof FITV === 'number' ? FITV : -1;
            return {onFlag, onDpr, onReal, offFlag, offDpr, offReal, backFlag, backDpr, fit0, fit1, fit2};
        })()""")
        ok(
            dpr_res['onFlag'] is True
            and dpr_res['onDpr'] == 1
            and dpr_res['onReal'] == 2
            and dpr_res['offFlag'] is False
            and dpr_res['offDpr'] == 2
            and dpr_res['offReal'] == 2
            and dpr_res['backFlag'] is True
            and dpr_res['backDpr'] == 1
            and dpr_res['fit1'] > dpr_res['fit0']
            and dpr_res['fit2'] > dpr_res['fit1'],
            'R1: Dpr piece clamps devicePixelRatio to 1 while XLT_DPR0() stays 2 and bumps FITV on switch',
            dpr_res,
        )

        # 6. Piece: Lights (body.xltNoL hides .lspL layers)
        lights_res = J(R, """(()=>{
            const probe = document.createElement('div');
            probe.className = 'lspL';
            probe.style.display = 'block';
            document.body.appendChild(probe);
            try {
                const dOn = getComputedStyle(probe).display;
                const clsOn = document.body.classList.contains('xltNoL');
                xltPiece('Lights', false);
                const dOff = getComputedStyle(probe).display;
                const clsOff = document.body.classList.contains('xltNoL');
                xltPiece('Lights', true);
                const dBack = getComputedStyle(probe).display;
                return {dOn, clsOn, dOff, clsOff, dBack};
            } finally {
                probe.remove();
            }
        })()""")
        ok(
            lights_res['clsOn'] is True
            and lights_res['dOn'] == 'none'
            and lights_res['clsOff'] is False
            and lights_res['dOff'] == 'block'
            and lights_res['dBack'] == 'none',
            'R1: Lights piece toggles body.xltNoL and hides .lspL layers via #xltCss',
            lights_res,
        )

        # 7. Piece: Soft (#xltSoft blurred box-shadow removal, hard 0-blur kept)
        soft_res = J(R, """(()=>{
            const split1 = xltSplit('inset 0 1px 0 rgba(1,2,3,.4), 0 4px 12px color-mix(in srgb, #fff 10%, transparent)');
            const hNone = xltHard('none');
            const hVarTop = xltHard('var(--sh)');
            const hHardOnly = xltHard('0 1px 0 rgba(0,0,0,.5)');
            const hBlurOnly = xltHard('0 4px 12px rgba(0,0,0,.4)');
            const hMixed = xltHard('inset 0 1px 0 rgba(255,255,255,.1), 0 8px 24px rgba(0,0,0,.6)');
            const hVarPart = xltHard('0 4px 12px var(--sh)');
            const hHalfBlur = xltHard('0 1px 0.5px rgba(0,0,0,.4)');
            const hOverHalf = xltHard('0 1px 0.6px rgba(0,0,0,.4)');

            const sh = document.getElementById('xltSoft');
            const nRules = XLT.soft ? XLT.soft.n : 0;
            const disOn = sh && sh.sheet ? sh.sheet.disabled : null;

            // Test live DOM effect with a style rule baked into xltSoft
            const st = document.createElement('style');
            st.id = 'xltProbeCss';
            st.textContent = '#xltProbeSoft{box-shadow:0 4px 16px rgba(0,0,0,.5)}#xltProbeMix{box-shadow:inset 0 1px 0 rgb(255,0,0), 0 6px 18px rgba(0,0,0,.6)}#xltProbeHard{box-shadow:0 1px 0 rgb(0,255,0)}';
            document.head.appendChild(st);
            const pSoft = document.createElement('div'); pSoft.id = 'xltProbeSoft';
            const pMix = document.createElement('div'); pMix.id = 'xltProbeMix';
            const pHard = document.createElement('div'); pHard.id = 'xltProbeHard';
            document.body.append(pSoft, pMix, pHard);
            const oldSoft = XLT.soft;
            try {
                XLT.soft = null;
                xltSoftSync();
                const csSoftOn = getComputedStyle(pSoft).boxShadow;
                const csMixOn = getComputedStyle(pMix).boxShadow;
                const csHardOn = getComputedStyle(pHard).boxShadow;
                const shAfter = document.getElementById('xltSoft');
                const isLast = shAfter === document.head.lastElementChild;

                xltPiece('Soft', false);
                const disOff = shAfter.sheet.disabled;
                const csSoftOff = getComputedStyle(pSoft).boxShadow;

                xltPiece('Soft', true);
                const disBack = shAfter.sheet.disabled;
                const csSoftBack = getComputedStyle(pSoft).boxShadow;
                return {
                    splitLen: split1.length,
                    hNone, hVarTop, hHardOnly, hBlurOnly, hMixed, hVarPart, hHalfBlur, hOverHalf,
                    hasEl: !!sh, nRules, disOn, isLast,
                    csSoftOn, csMixOn, csHardOn, disOff, csSoftOff, disBack, csSoftBack,
                };
            } finally {
                st.remove(); pSoft.remove(); pMix.remove(); pHard.remove();
                XLT.soft = null;
                xltSoftSync();
            }
        })()""")
        ok(
            soft_res['splitLen'] == 2
            and soft_res['hNone'] is None
            and soft_res['hVarTop'] is None
            and soft_res['hHardOnly'] is None
            and soft_res['hBlurOnly'] == 'none'
            and soft_res['hMixed'] == 'inset 0 1px 0 rgba(255,255,255,.1)'
            and soft_res['hVarPart'] is None
            and soft_res['hHalfBlur'] is None
            and soft_res['hOverHalf'] == 'none',
            'R1: xltSplit & xltHard drop >0.5 px blur shadows while preserving 0-blur and var() shadows',
            soft_res,
        )
        ok(
            soft_res['hasEl']
            and soft_res['nRules'] > 50
            and soft_res['disOn'] is False
            and soft_res['isLast'] is True
            and soft_res['csSoftOn'] == 'none'
            and soft_res['csMixOn'] != 'none'
            and '255, 0, 0' in soft_res['csMixOn']
            and '18px' not in soft_res['csMixOn']
            and soft_res['csHardOn'] != 'none'
            and soft_res['disOff'] is True
            and soft_res['csSoftOff'] != 'none'
            and soft_res['disBack'] is False
            and soft_res['csSoftBack'] == 'none',
            'R1: #xltSoft sheet drops blurred shadows, keeps hard edges, and toggles via sheet.disabled',
            soft_res,
        )

        # Close Settings before layout/Mixer checks
        R("$('#set').hidden = true")

        # 8. Piece: Fps (pr3DynOn & pr3DynGate 30 fps even cadence)
        fps_res = J(R, """(()=>{
            const prevCap = UI.fpsCap, prevReal = FPS.real, prevHz = FPS.hz;
            const prevLg = Object.assign({}, XLT.lg), prevGt = PR3D.gt, prevGv = PR3D.gv, prevN = PR3D.n, prevLast = PR3D.last;
            try {
                UI.fpsCap = 0;
                const dynOn = pr3DynOn();
                FPS.real = 60;
                PR3D.n = 1; PR3D.gt = -1; PR3D.last = 0;
                XLT.lg.t = -1; XLT.lg.v = true; XLT.lg.last = 0;
                const skip0 = XLT.n.fpsSkip;
                const t0 = 50000;
                const r0 = pr3DynGate(t0);
                const r0Same = pr3DynGate(t0); // cached for same timestamp
                const r1 = pr3DynGate(t0 + 16.67); // skipped (< 33.33 - 8.33)
                const r2 = pr3DynGate(t0 + 33.34); // passes
                const r3 = pr3DynGate(t0 + 50.01); // skipped
                const r4 = pr3DynGate(t0 + 66.68); // passes
                const skipDelta = XLT.n.fpsSkip - skip0;

                // 30 Hz screen (<= 33) should not skip
                FPS.real = 30;
                XLT.lg.t = -1; XLT.lg.last = 0; PR3D.gt = -1; PR3D.last = 0;
                const low1 = pr3DynGate(t0 + 1000);
                const low2 = pr3DynGate(t0 + 1016.67);

                xltPiece('Fps', false);
                const dynOff = pr3DynOn();
                return {dynOn, r0, r0Same, r1, r2, r3, r4, skipDelta, low1, low2, dynOff};
            } finally {
                UI.fpsCap = prevCap; FPS.real = prevReal; FPS.hz = prevHz;
                Object.assign(XLT.lg, prevLg); PR3D.gt = prevGt; PR3D.gv = prevGv; PR3D.n = prevN; PR3D.last = prevLast;
                xltPiece('Fps', true);
            }
        })()""")
        ok(
            fps_res['dynOn'] is True
            and fps_res['r0'] is True
            and fps_res['r0Same'] is True
            and fps_res['r1'] is False
            and fps_res['r2'] is True
            and fps_res['r3'] is False
            and fps_res['r4'] is True
            and fps_res['skipDelta'] == 2
            and fps_res['low1'] is True
            and fps_res['low2'] is True
            and fps_res['dynOff'] is False,
            'R1: Fps piece caps 60 Hz to 30 even fps, caches same-now, passes <=33 Hz, respects UI.xltFps=false',
            fps_res,
        )

        # 9. Piece: Extras (lvmExtrasOff, body.lvmL, lvmSet preservation, lvmchange event)
        ext_res = J(R, """(()=>{
            const prevLvm = UI.lvm;
            const evs = [];
            const onEv = e => evs.push(e.detail);
            addEventListener('lvmchange', onEv);
            try {
                UI.lvm = 'off';
                lvmSet();
                const live = lvmLive();
                const exOn = lvmExtrasOff();
                const clsAfterLvmSet = document.body.classList.contains('lvmL');
                xltPiece('Extras', false);
                const exOff = lvmExtrasOff();
                const clsOff = document.body.classList.contains('lvmL');
                xltPiece('Extras', true);
                const exBack = lvmExtrasOff();
                const clsBack = document.body.classList.contains('lvmL');
                return {live, exOn, clsAfterLvmSet, exOff, clsOff, exBack, clsBack, evs};
            } finally {
                removeEventListener('lvmchange', onEv);
                UI.lvm = prevLvm;
                xltPiece('Extras', true);
            }
        })()""")
        ok(
            ext_res['live'] is False
            and ext_res['exOn'] is True
            and ext_res['clsAfterLvmSet'] is True
            and ext_res['exOff'] is False
            and ext_res['clsOff'] is False
            and ext_res['exBack'] is True
            and ext_res['clsBack'] is True
            and len(ext_res['evs']) >= 2
            and ext_res['evs'][0].get('extrasOff') is False
            and ext_res['evs'][-1].get('extrasOff') is True,
            'R1: Extras piece turns on lvmExtrasOff + body.lvmL, survives lvmSet(), and fires lvmchange',
            ext_res,
        )

        # 10. Pieces: Mix (drawMixer 30/15 split, xltFew), MixPic (mxcG clear/skip), Under (drawArr 15/s)
        R("""(()=>{
            while (S.tracks.length < 4) {
                const i = S.tracks.length + 1;
                S.tracks.push(mkTrack('inst', 'acid', 'XLT ' + i));
            }
            selT = S.tracks[0].id;
            renderHeaders();
            openMixer();
            const w = document.getElementById('mixWin');
            if (w) { w.style.width = '760px'; w.style.height = '540px'; }
            renderMixer();
            mxFit();
            if (typeof mxcGeo === 'function') mxcGeo();
        })()""")
        pg.evaluate(WAIT_FRAME)
        pg.wait_for_timeout(200)
        R("mxFit()")
        pg.evaluate(WAIT_FRAME)

        mix_res = J(R, """(()=>{
            const prevPlay = play.on, prevHeld = XLT.held;
            const w = document.getElementById('mixWin');
            const mxcOk = !!(typeof MXC === 'object' && MXC.ok);
            const allLen = MXV ? MXV.length : 0;
            const few = xltFew();
            const fewIds = few.map(c => c.dataset.id);
            const otherCv = MXV.find(c => c.dataset.id && c.dataset.id !== 'master' && c.dataset.id !== selT);
            const selCv = MXV.find(c => c.dataset.id === selT);
            const masCv = MXV.find(c => c.dataset.id === 'master');
            try {
                play.on = true;
                XLT.held = false;
                // Mix: drawMixer 30/15 split
                const s0 = {full: XLT.n.mixFull, few: XLT.n.mixFew, skip: XLT.n.mixSkip};
                XLT.mt = 0; XLT.mf = 0;
                drawMixer(); // full (>=64 ms)
                const after1 = {full: XLT.n.mixFull - s0.full, few: XLT.n.mixFew - s0.few, skip: XLT.n.mixSkip - s0.skip};
                drawMixer(); // immediate (<30 ms) -> skip
                const after2 = {full: XLT.n.mixFull - s0.full, few: XLT.n.mixFew - s0.few, skip: XLT.n.mixSkip - s0.skip};
                XLT.mt = performance.now() - 40; // >=30 ms, mf still <64 ms -> few
                drawMixer();
                const after3 = {full: XLT.n.mixFull - s0.full, few: XLT.n.mixFew - s0.few, skip: XLT.n.mixSkip - s0.skip};
                const mxvRestored = MXV.length === allLen;

                // MixPic: mxcG keeps MXC.g for master & selT, skips/clears other strips
                const p0 = XLT.n.picSkip;
                const rMas = masCv ? mxcG(masCv) : null;
                if (MXC.open) { MXC.g.restore(); MXC.open = false; }
                const rSel = selCv ? mxcG(selCv) : null;
                if (MXC.open) { MXC.g.restore(); MXC.open = false; }
                const pAfterSel = XLT.n.picSkip - p0;
                const rOth = otherCv ? mxcG(otherCv) : null;
                const openAfterOth = MXC.open;
                const pAfterOth = XLT.n.picSkip - p0;

                // MixPic off restores MXC.g for other strip
                UI.xltMixPic = false;
                const rOthOff = otherCv ? mxcG(otherCv) : null;
                if (MXC.open) { MXC.g.restore(); MXC.open = false; }
                const pAfterOff = XLT.n.picSkip - p0;
                delete UI.xltMixPic;

                // Under: drawArr behind open Mixer
                const u0 = XLT.n.underSkip;
                XLT.ua = 0;
                drawArr(false); // runs & stamps XLT.ua
                const u1 = XLT.n.underSkip - u0;
                dirty = false;
                drawArr(false); // within 64 ms -> skip + dirty=true
                const u2 = XLT.n.underSkip - u0;
                const dirtyAfterFull = dirty;
                dirty = false;
                drawArr(true); // phOnly skip -> dirty stays false
                const u3 = XLT.n.underSkip - u0;
                const dirtyAfterPh = dirty;
                XLT.held = true;
                drawArr(false); // held -> full rate (not skipped)
                const u4 = XLT.n.underSkip - u0;
                XLT.held = false;
                UI.xltUnder = false;
                drawArr(false); // piece off -> not skipped
                const u5 = XLT.n.underSkip - u0;
                delete UI.xltUnder;

                return {
                    mixVis: !!(w && !w.hidden), mxcOk, allLen, fewIds,
                    selT, after1, after2, after3, mxvRestored,
                    masReal: !!(rMas && rMas.g === MXC.g),
                    selReal: !!(rSel && rSel.g === MXC.g),
                    pAfterSel,
                    othDummy: !!(rOth && rOth.g === MXC.ng && rOth.w === 1 && rOth.h === 1),
                    openAfterOth,
                    pAfterOth,
                    othOffReal: !!(rOthOff && rOthOff.g === MXC.g),
                    pAfterOff,
                    u1, u2, dirtyAfterFull, u3, dirtyAfterPh, u4, u5,
                };
            } finally {
                if (MXC && MXC.open) { MXC.g.restore(); MXC.open = false; }
                play.on = prevPlay;
                XLT.held = prevHeld;
                delete UI.xltMixPic;
                delete UI.xltUnder;
            }
        })()""")
        ok(
            mix_res['mixVis']
            and mix_res['allLen'] >= 4
            and set(mix_res['fewIds']) == {mix_res['selT'], 'master'}
            and mix_res['after1'] == {'full': 1, 'few': 0, 'skip': 0}
            and mix_res['after2'] == {'full': 1, 'few': 0, 'skip': 1}
            and mix_res['after3'] == {'full': 1, 'few': 1, 'skip': 1}
            and mix_res['mxvRestored'] is True,
            'R1: Mix piece splits drawMixer into 15/s full, 30/s selected+master (xltFew), and <30 ms skip',
            mix_res,
        )
        ok(
            mix_res['mxcOk']
            and mix_res['masReal'] is True
            and mix_res['selReal'] is True
            and mix_res['pAfterSel'] == 0
            and mix_res['othDummy'] is True
            and mix_res['openAfterOth'] is False
            and mix_res['pAfterOth'] == 1
            and mix_res['othOffReal'] is True
            and mix_res['pAfterOff'] == 1,
            'R1: MixPic clears & diverts unselected Mixer strips to MXC.ng while keeping master & selT live',
            mix_res,
        )
        ok(
            mix_res['u1'] == 0
            and mix_res['u2'] == 1
            and mix_res['dirtyAfterFull'] is True
            and mix_res['u3'] == 2
            and mix_res['dirtyAfterPh'] is False
            and mix_res['u4'] == 2
            and mix_res['u5'] == 2,
            'R1: Under piece throttles drawArr behind open Mixer, defers full dirty, bypasses while held or off',
            mix_res,
        )

        # 11. Piece: Sse (sseTick 15/s, sseTween no-op, ufScGeo & sseMxCv selected-only)
        sse_res = J(R, """(()=>{
            const t0 = XLT.n.sse, s0 = XLT.n.sseSkip;
            XLT.st = 0;
            sseTick();
            const after1 = {sse: XLT.n.sse - t0, skip: XLT.n.sseSkip - s0};
            sseTick(); // immediate -> skipped
            const after2 = {sse: XLT.n.sse - t0, skip: XLT.n.sseSkip - s0};

            // sseTween should be a no-op while xltOn('Sse') is true
            const probeE = {tw: 1, L: new Float32Array(4), R: new Float32Array(4), n: 4, gs: []};
            SSE.c.set('__xlt_probe', probeE);
            sseTween();
            const twKept = probeE.tw === 1;
            SSE.c.delete('__xlt_probe');

            // ufScGeo & sseMxCv selected vs unselected
            const hdrPans = [...document.querySelectorAll('#hdrin .hdr .zw>.lfpw:not(.lfpf)')];
            const hSel = hdrPans.find(p => p.dataset.id === selT);
            const hOth = hdrPans.find(p => p.dataset.id && p.dataset.id !== selT);
            const gHSel = hSel ? ufScGeo(hSel) : 'missing';
            const gHOth = hOth ? ufScGeo(hOth) : 'missing';
            const hOthCl = hOth ? hOth._xltCl : -1;

            const mxSelP = document.querySelector('#mixWin .mx[data-id="' + selT + '"] .mxp[data-k="hp"]');
            const mxOthEl = [...document.querySelectorAll('#mixWin .mx[data-id]:not(.master)')].find(m => m.dataset.id !== selT);
            const mxOthP = mxOthEl && mxOthEl.querySelector('.mxp[data-k="hp"]');
            const gMSel = mxSelP ? sseMxCv(mxSelP) : 'missing';
            const gMOth = mxOthP ? sseMxCv(mxOthP) : 'missing';
            const mOthCl = mxOthP ? mxOthP._xltCl : -1;

            // xltApply() resets _xltCl back to 0
            xltApply();
            const hReset = hOth ? hOth._xltCl : -1;
            const mReset = mxOthP ? mxOthP._xltCl : -1;

            return {
                after1, after2, twKept,
                hasHSel: gHSel !== null && gHSel !== 'missing',
                hOthNull: gHOth === null,
                hOthCl,
                hasMSel: gMSel !== null && gMSel !== 'missing',
                mOthNull: gMOth === null,
                mOthCl,
                hReset, mReset,
            };
        })()""")
        ok(
            sse_res['after1'] == {'sse': 1, 'skip': 0}
            and sse_res['after2'] == {'sse': 1, 'skip': 1}
            and sse_res['twKept'] is True
            and sse_res['hasHSel'] is True
            and sse_res['hOthNull'] is True
            and sse_res['hOthCl'] == 1
            and sse_res['hasMSel'] is True
            and sse_res['mOthNull'] is True
            and sse_res['mOthCl'] == 1
            and sse_res['hReset'] == 0
            and sse_res['mReset'] == 0,
            'R1: Sse piece caps sseTick at 15/s, disables sseTween, clears unselected pans, and resets _xltCl on xltApply',
            sse_res,
        )

        # Close Mixer now
        R("$('#mixWin').hidden = true")

        # 12. Pieces: Hdr (culRate) & Iv (drawIV) & Viz (vizFrame) & Map (lfMvTick live)
        hv_res = J(R, """(()=>{
            const prevPlay = play.on, prevHeld = XLT.held;
            try {
                // Hdr: culRate
                const h0 = XLT.n.hdrSkip;
                const fakeSel = {};
                const fakeOth = {};
                const sel1 = culRate(fakeSel, selT);
                const sel2 = culRate(fakeSel, selT);
                const oth1 = culRate(fakeOth, '__other_track');
                const oth2 = culRate(fakeOth, '__other_track');
                const hDelta = XLT.n.hdrSkip - h0;

                // Iv: drawIV
                play.on = true;
                XLT.held = false;
                XLT.iv = 0;
                const iv0 = XLT.n.ivSkip;
                drawIV(); // stamps XLT.iv
                const iv1 = XLT.n.ivSkip - iv0;
                drawIV(); // within 64 ms -> skip
                const iv2 = XLT.n.ivSkip - iv0;
                XLT.held = true;
                drawIV(); // held -> full speed
                const iv3 = XLT.n.ivSkip - iv0;
                XLT.held = false;
                play.on = false;
                drawIV(); // stopped -> full speed
                const iv4 = XLT.n.ivSkip - iv0;

                // Viz: vizFrame wrapper (<96 ms skips, >=96 ms advances XLT.vz)
                const prevVz = XLT.vz, prevRaf = VZ.raf;
                const vz0 = XLT.n.vizSkip;
                XLT.vz = 90000;
                vizFrame(90050); // <96 ms -> skip
                const vz1 = XLT.n.vizSkip - vz0;
                const vzAtSkip = XLT.vz;
                if (VZ.raf && VZ.raf !== prevRaf) { cancelAnimationFrame(VZ.raf); VZ.raf = prevRaf; }
                vizFrame(90110); // >=96 ms -> updates XLT.vz
                const vz2 = XLT.n.vizSkip - vz0;
                const vzAtRun = XLT.vz;
                if (VZ.raf && VZ.raf !== prevRaf) { cancelAnimationFrame(VZ.raf); VZ.raf = prevRaf; }
                XLT.vz = prevVz;

                return {
                    sel1, sel2, oth1, oth2, hDelta,
                    iv1, iv2, iv3, iv4,
                    vz1, vzAtSkip, vz2, vzAtRun,
                };
            } finally {
                play.on = prevPlay;
                XLT.held = prevHeld;
            }
        })()""")
        ok(
            hv_res['sel1'] is True
            and hv_res['sel2'] is True
            and hv_res['oth1'] is True
            and hv_res['oth2'] is False
            and hv_res['hDelta'] == 1,
            'R1: Hdr piece throttles unselected track header meters at 15/s while keeping selT every frame',
            hv_res,
        )
        ok(
            hv_res['iv1'] == 0
            and hv_res['iv2'] == 1
            and hv_res['iv3'] == 1
            and hv_res['iv4'] == 1,
            'R1: Iv piece throttles drawIV at 15/s while playing and runs full rate when held or stopped',
            hv_res,
        )
        ok(
            hv_res['vz1'] == 1
            and hv_res['vzAtSkip'] == 90000
            and hv_res['vz2'] == 1
            and hv_res['vzAtRun'] == 90110,
            'R1: Viz piece caps vizFrame at 10/s (96 ms gate)',
            hv_res,
        )

        # Map (lfMvTick): observe real running rAF loop naturally over ~350 ms
        map0 = J(R, "XLT.n.mapSkip")
        pg.wait_for_timeout(350)
        map1 = J(R, "XLT.n.mapSkip")
        ok(
            map1 > map0,
            'R1: Map piece throttles the live lfMvTick loop (mapSkip advances naturally)',
            {'before': map0, 'after': map1},
        )

        # 13. Command palette xlt.toggle -> cleanly turns Extra light OFF and back ON
        tog_res = J(R, """(()=>{
            const cmd = SCM.get('xlt.toggle');
            cmd.run(); // ON -> OFF
            const offState = {
                uiXlt: UI.xlt,
                savedXlt: JSON.parse(localStorage.getItem('audiolab-ui') || '{}').xlt,
                bodyXlt: document.body.classList.contains('xlt'),
                bodyNoL: document.body.classList.contains('xltNoL'),
                bodyLvmL: document.body.classList.contains('lvmL'),
                dprFlag: !!window.__xltDpr,
                dpr: window.devicePixelRatio,
                eff: pmEff(),
                softDisabled: !!(XLT.soft && XLT.soft.el.sheet && XLT.soft.el.sheet.disabled),
                offPressed: document.querySelector('#xltBox .xltSeg button[data-xlt="off"]').getAttribute('aria-pressed'),
                listOff: document.querySelector('#xltBox .xltList').classList.contains('off'),
            };
            cmd.run(); // OFF -> ON
            const onAgain = {uiXlt: UI.xlt, dpr: window.devicePixelRatio, eff: pmEff()};
            xltSet(false, true);
            return {offState, onAgain};
        })()""")
        os1 = tog_res['offState']
        ok(
            os1['uiXlt'] is False
            and os1['savedXlt'] is False
            and os1['bodyXlt'] is False
            and os1['bodyNoL'] is False
            and os1['bodyLvmL'] is False
            and os1['dprFlag'] is False
            and os1['dpr'] == 2
            and os1['eff'] == 3
            and os1['softDisabled'] is True
            and os1['offPressed'] == 'true'
            and os1['listOff'] is True
            and tog_res['onAgain'] == {'uiXlt': True, 'dpr': 1, 'eff': 0},
            'R1: xlt.toggle command cleanly turns Extra light off (restoring DPR, Look, Soft, Lights, Extras) and back on',
            tog_res,
        )

        # 14. Hardware detection (xltOldMac) & slow-FPS offer (fpsTrack)
        auto_res = J(R, """(()=>{
            const prevDesk = window.audiolabDesktop, prevGpu = XLT.gpu;
            const prevXlt = UI.xlt, prevOffer = XLT.offer, prevLow = XLT.low, prevPlay = play.on;
            const prevFpsT = FPS.t, prevFpsN = FPS.n, prevFps = FPS.fps;
            try {
                // xltOldMac matrix
                const testMac = (desk, gpu) => {
                    window.audiolabDesktop = desk;
                    XLT.gpu = gpu;
                    return xltOldMac();
                };
                const mNoDesk = testMac(undefined, 'ANGLE (AMD, AMD Radeon Pro 555)');
                const mWinAmd = testMac({platform: 'win32'}, 'ANGLE (AMD, AMD Radeon Pro 555)');
                const mApple = testMac({platform: 'darwin'}, 'ANGLE (Apple, Apple M2 Pro)');
                const mRadeon = testMac({platform: 'darwin'}, 'ANGLE (AMD, AMD Radeon Pro 555)');
                const mIntel = testMac({platform: 'darwin'}, 'ANGLE (Intel, Intel Iris Plus Graphics 640)');
                const mEmpty = testMac({platform: 'darwin'}, '');

                // fpsTrack slow-FPS offer: UI.xlt unset, 30th <24 fps window while playing
                delete UI.xlt;
                XLT.offer = false;
                XLT.low = 29;
                play.on = true;
                const tNow = performance.now() + 10000;
                FPS.t = tNow - 600;
                FPS.n = 6; // ~10 fps over 600 ms
                fpsTrack(tNow);
                const offered = XLT.offer === true;
                const card = OVN.list.find(x => x.id === 'xlt-offer');
                const hasCard = !!(card && card.text.includes('Extra light') && card.el && card.el.textContent.includes('Switch on'));
                if (card && typeof ovnDrop === 'function') ovnDrop(card);

                // Should NOT offer when user explicitly chose UI.xlt = false
                UI.xlt = false;
                XLT.offer = false;
                XLT.low = 29;
                FPS.t = tNow;
                FPS.n = 6;
                fpsTrack(tNow + 600);
                const offeredWhenExplicitOff = XLT.offer === true;

                return {
                    mNoDesk, mWinAmd, mApple, mRadeon, mIntel, mEmpty,
                    offered, hasCard, offeredWhenExplicitOff,
                };
            } finally {
                window.audiolabDesktop = prevDesk;
                XLT.gpu = prevGpu;
                if (prevXlt === undefined) delete UI.xlt; else UI.xlt = prevXlt;
                XLT.offer = prevOffer; XLT.low = prevLow; play.on = prevPlay;
                FPS.t = prevFpsT; FPS.n = prevFpsN; FPS.fps = prevFps;
                const c = OVN.list.find(x => x.id === 'xlt-offer');
                if (c && typeof ovnDrop === 'function') ovnDrop(c);
            }
        })()""")
        ok(
            auto_res['mNoDesk'] is False
            and auto_res['mWinAmd'] is False
            and auto_res['mApple'] is False
            and auto_res['mRadeon'] is True
            and auto_res['mIntel'] is True
            and auto_res['mEmpty'] is False,
            'R1: xltOldMac() identifies only macOS non-Apple Intel/AMD/NVIDIA GPUs',
            auto_res,
        )
        ok(
            auto_res['offered'] is True
            and auto_res['hasCard'] is True
            and auto_res['offeredWhenExplicitOff'] is False,
            'R1: fpsTrack offers Extra light once after 30 consecutive <24 fps windows and respects explicit UI.xlt=false',
            auto_res,
        )

        ok(len(logs) == 0, 'R1: zero console/page errors', logs)
    finally:
        ctx.close()

    # =========================================================================
    # Run 2: Retina (2x) boot with localStorage xlt:true (early DPR getter)
    # =========================================================================
    ctx, pg, R, logs = open_ctx(b, root, [make_ui_init('xlt_run2', {'xlt': True})], dpr=2)
    try:
        boot2 = J(R, """(()=>{
            const sh = document.getElementById('xltSoft');
            return {
                xltDprFlag: !!window.__xltDpr,
                dpr: window.devicePixelRatio,
                dpr0: window.XLT_DPR0(),
                on: xltOn(),
                bodyXlt: document.body.classList.contains('xlt'),
                bodyNoL: document.body.classList.contains('xltNoL'),
                bodyFxmin: document.body.classList.contains('fxmin'),
                bodyLvmL: document.body.classList.contains('lvmL'),
                eff: pmEff(),
                softActive: !!(sh && sh.sheet && !sh.sheet.disabled && XLT.soft && XLT.soft.n > 50),
            };
        })()""")
        pg.wait_for_timeout(300)
        boot2_map = J(R, "XLT.n.mapSkip")
        ok(
            boot2['xltDprFlag'] is True
            and boot2['dpr'] == 1
            and boot2['dpr0'] == 2
            and boot2['on'] is True
            and boot2['bodyXlt'] is True
            and boot2['bodyNoL'] is True
            and boot2['bodyFxmin'] is True
            and boot2['bodyLvmL'] is True
            and boot2['eff'] == 0
            and boot2['softActive'] is True
            and boot2_map > 0,
            'R2: boot with localStorage xlt:true activates 1x DPR getter, classes, #xltSoft, and Map throttle from startup',
            {'boot2': boot2, 'mapSkip': boot2_map},
        )
        ok(len(logs) == 0, 'R2: zero console/page errors', logs)
    finally:
        ctx.close()

    # =========================================================================
    # Run 3: Retina (2x) boot with localStorage xlt:true, xltDpr:false
    # =========================================================================
    ctx, pg, R, logs = open_ctx(
        b, root, [make_ui_init('xlt_run3', {'xlt': True, 'xltDpr': False})], dpr=2
    )
    try:
        boot3 = J(R, """(()=>{
            return {
                xltDprFlag: !!window.__xltDpr,
                dpr: window.devicePixelRatio,
                dpr0: window.XLT_DPR0(),
                on: xltOn(),
                onDpr: xltOn('Dpr'),
                bodyXlt: document.body.classList.contains('xlt'),
                eff: pmEff(),
            };
        })()""")
        ok(
            boot3['xltDprFlag'] is False
            and boot3['dpr'] == 2
            and boot3['dpr0'] == 2
            and boot3['on'] is True
            and boot3['onDpr'] is False
            and boot3['bodyXlt'] is True
            and boot3['eff'] == 0,
            'R3: boot with xlt:true and xltDpr:false keeps Retina devicePixelRatio=2 while Extra light stays active',
            boot3,
        )
        ok(len(logs) == 0, 'R3: zero console/page errors', logs)
    finally:
        ctx.close()

    b.close()

print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
sys.exit(1 if FAIL else 0)
