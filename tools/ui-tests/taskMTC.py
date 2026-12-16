#!/usr/bin/env python3
# for: task GEM-82
# target: task MTC (Ilja, 14 Dec 2026, benchmark B1 v1.371 fixes 5 to 11): main-thread cost at Heavy (window.MTC core on/same/lsig/id, LSP no-op MutationObserver filter & lsig room cache, deferred mxcGeo/MTC.mxcFlush, mtcTitle & ltTx idle-writer dedup, #mtcGlowCss/MTC.glow, fix 5 layerize avoidance: MTC.CLR peak marks in pr3Pk/pr3HPk, MTC.hold on phlMake/alvMake, mtcHk 3-move held-transform promotion & ResizeObserver, #mtcCss/MTC.css & lkOut in-place DOM reuse, playGlow 4-beat bar loop & off fallback, fix 7 mpqHashes/mapHash clip-cache equivalence, fix 6 renderHeaders microtask coalescing & mtcHmf, mtcHdrSame/wzTall header preservation, renderMixer mxFit coalescing, and fix 11 MTC.cap frame-cost measurement + pr3DynGate step-up gating & backoff)
"""Task MTC (main-thread cost at Heavy, fixes 5 to 11):
   - Run 1 — Default boot (all MTC switches ON, UI.xlt = false, UI.pm = 3, UI.fpsCap = -1):
     * Core API & CSS:
       - window.MTC exposes on, same, lsig, id, ids (WeakMap), idn, mxcFlush, glow, CLR,
         HOLD, hold, ro, css, pg, rh, hmf0, mx, cap.
       - MTC.on(k) returns true for all 15 part keys by default, false for individual
         UI['mtc'+k] = false, and false for every key when UI.mtc = false.
       - MTC.id(el) returns stable monotonic positive integers per element.
       - #mtcGlowCss and #mtcCss exist in <head>; MTC.glow() toggles html.mtcGlow on
         UI.mtcGlow = false; MTC.css() toggles html.mtcOutOff and html.mtcPnsOff on
         UI.mtcOut/mtcPns/mtc = false.
     * Fix 8 — LSP no-op observer & room signature cache (UI.mtcLsp, UI.mtcLsig):
       - MTC.same(ms) returns true for same-value rewrites and flip-and-restore batches,
         and false for real attribute changes, additions, removals, or mixed batches.
       - MTC.lsig(...) produces identical signatures for identical inputs and <0.004 px
         sub-rounding drift, changes on epoch/k/dpr/sx/sy/lamp/control/row changes, and
         handles SVG elements without throwing.
       - Live LSP integration: no-op document.body.className rewrite leaves #tr cold when
         UI.mtcLsp is on, real class change marks #tr hot, UI.mtcLsp = false lets a no-op
         rewrite mark #tr hot; room.mtcS populates on light pass and clears to null when
         UI.mtcLsig = false.
     * Fix 6 — Deferred Mixer shared-canvas geometry (UI.mtcMxc, MTC.mxcFlush):
       - mxcGeo() defers measurement (pm3Rest() and ltMxQuiet() both return false while
         pending); MTC.mxcFlush() flushes immediately (idempotent on 2nd call) and
         restores MXC.ok = true; mxcG(trackCv) also flushes a pending mxcGeo().
       - UI.mtcMxc = false runs mxcGeo() synchronously.
     * Fix 10 — Idle writers (mtcTitle & ltTx):
       - mtcTitle(el, t) skips redundant title writes (0 MutationObserver records on same
         value, 1 on new value).
       - Repeat lmPaint() and tmFlagPaint() calls with unchanged state emit 0 title/text
         DOM mutations on #lufsB and #phFlag.
     * Fix 5 — Layerize avoidance (Pk, Hold, Hk, Out, Play):
       - Peak marks (UI.mtcPk, MTC.CLR): pr3Pk and pr3HPk keep peak boxes displayed with
         MTC.CLR background when empty (_mz = 1), draw peak gradient when non-empty
         (_mz = 0), and fall back to display:none when UI.mtcPk = false.
       - Held animations (UI.mtcHold, MTC.hold, phlMake, alvMake): MTC.hold attaches one
         paused animation idempotently and skips when UI.mtcHold = false; phlMake() holds
         PHL.c; alvMake() sets 1x1 px + willChange:transform + _mtcH on ALV.el & ALV.dt.
       - Slider knobs (UI.mtcHk, mtcHk, MTC.ro): first 2 moves write left only; 3rd move
         within 2.5 s promotes to held translate3d transform and observes width via
         MTC.ro; subsequent moves update translate3d while keeping left anchored; >2.5 s
         gap resets move counter; UI.mtcHk = false demotes back to left.
       - Read-outs (UI.mtcOut, lkOut): updates unit and unitless <output> in place without
         replacing the text node or <span class="lku">; UI.mtcOut = false rebuilds the
         unit span.
       - Play button beat pulse (UI.mtcPlay, playGlow, MTC.pg): 2 frames at steady BPM
         run one-shot M.a; 3rd frame starts endless 4-beat bar loop M.loop (M.n +1) with
         filter cleared; steady calls reuse M.loop; BPM change resets M.stable & rebuilds
         loop; >40 ms drift after 2 s restarts loop; Stop clears loop and styles;
         UI.mtcPlay = false delegates to base playGlow (writes inline style.filter).
     * Fix 7 — Loudness map clip-hash cache (UI.mtcMap, mpqHashes, mapHash):
       - Multi-chunk clip spanning 96 beats yields character-for-character identical
         mpqHashes output with UI.mtcMap = true vs false while calling warpSig once
         instead of once per chunk.
     * Fix 6 — Header & Mixer rebuild coalescing (UI.mtcRh, UI.mtcWz, UI.mtcMx):
       - renderHeaders() + tgBrackets() + hmfAll() coalesce into a single microtask flush
         (MTC.rh.n +1); mtcHmf() updates .vm max-height and clears it when UI.hmf = false;
         UI.mtcRh = false bypasses MTC.rh queueing.
       - mtcHdrSame() validates #hdrin track order; wzTall(null) keeps existing .hdr DOM
         nodes and increments MTC.wzKept when tracks match, rebuilds when mismatched, and
         rebuilds when UI.mtcWz = false.
       - renderMixer() coalesces nested mxFit() calls into exactly 1 run (MTC.mx.n +1),
         whereas UI.mtcMx = false runs >= 2 nested mxFit() calls.
     * Fix 11 — Dynamic frame-cap cost gate & backoff (UI.mtcCap, AO.pcu.pre, pr3DynGate):
       - AO.pcu.pre measures frame-to-task cost into MTC.cap.c via setTimeout(done, 0).
       - pr3DynGate blocks step-up (MTC.cap.blk +1) when MTC.cap.c is 0 or >= 95% of the
         faster step, allows step-up (MTC.cap.tries +1) when MTC.cap.c fits, escalates
         backoff on <3 s fallbacks (8 s -> 16 s -> 30 s capped at fail = 3), resets fail
         after >20 s hold or play/Mixer context switch, and bypasses cleanly when
         UI.mtcCap = false.
   - Run 2 — Master kill switch boot (UI.mtc = false):
     * MTC.on(k) is false for all 15 part keys, html.mtcOutOff & html.mtcPnsOff are active
       at boot, and hold/hk/pk/mxc/rh bypasses all hold.
   - Zero console/page errors across both runs.
   python3 tools/ui-tests/taskMTC.py [index.html] [out dir]"""
import sys, os, json
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '../test-songs'))
from alsong import alsong  # task WS-F: the test songs
from playwright.sync_api import sync_playwright

F = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith('--') else 'index.html'
OUT = sys.argv[2] if len(sys.argv) > 2 and not sys.argv[2].startswith('--') else '.'
os.makedirs(OUT, exist_ok=True)
SRC = open(F, encoding='utf-8').read()
if (
    'window.MTC=' not in SRC
    or 'function mtcHk(' not in SRC
    or 'function mtcHdrSame(' not in SRC
):
    print('task MTC (main-thread cost at Heavy) is not in this index.html yet: nothing to test')
    sys.exit(0)

ARGS = [
    "--autoplay-policy=no-user-gesture-required",
    "--enable-gpu-rasterization",
    "--ignore-gpu-blocklist",
    "--use-angle=swiftshader",
    "--enable-unsafe-swiftshader",
]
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


def J_async(pg, expr):
    return json.loads(pg.evaluate("async c => JSON.stringify(await AudioLab.run(c))", expr))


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
        "pm": 3,
        "fpsCap": -1,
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
        "()=>{try{return AudioLab.run("
        "'typeof window.MTC===\"object\"&&typeof mtcHk===\"function\"&&typeof mtcTitle===\"function\"&&typeof mtcHmf===\"function\"&&typeof mtcHdrSame===\"function\"&&typeof openMixer===\"function\"&&typeof pr3DynGate===\"function\"'"
        ")}catch(e){return false}}",
        timeout=30000,
    )
    pg.wait_for_timeout(1000)
    pg.evaluate(
        "()=>{for(const i of['splash','liteNote','wsS']){const s=document.getElementById(i);if(s)s.remove()}}"
    )


def open_ctx(b, root, init_scripts):
    ctx = b.new_context(viewport={'width': 1600, 'height': 1000}, device_scale_factor=1)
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
    return ctx, pg, R, logs


def prepare_workspace(pg, R):
    R(
        """(() => {
          try { pmSetStop(3); } catch (e) {}
          document.body.classList.remove('fxmin', 'xltNoL');
          UI.xlt = false;
          UI.fpsCap = -1;
          while (S.tracks.length < 2) {
            S.tracks.push(mkTrack('inst', 'acid', 'MTC ' + (S.tracks.length + 1)));
          }
          selT = S.tracks[0].id;
          renderHeaders();
          renderFx();
          openMixer();
          const w = document.getElementById('mixWin');
          if (w) {
            w.style.width = '760px';
            w.style.height = '540px';
          }
          renderMixer();
          mxFit();
          if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh();
        })()"""
    )
    pg.evaluate(WAIT_4_FRAMES)
    pg.wait_for_timeout(150)
    R("if (window.LSP_HOOKS && LSP_HOOKS.refresh) LSP_HOOKS.refresh()")
    pg.evaluate(WAIT_4_FRAMES)
    pg.wait_for_timeout(120)


def main():
    root = os.path.dirname(os.path.abspath(F))
    with sync_playwright() as p:
        b = p.chromium.launch(args=ARGS)
        try:
            # ================================================================
            # RUN 1: Default boot (all MTC optimizations enabled)
            # ================================================================
            ctx1, pg1, R1, logs1 = open_ctx(b, root, [make_ui_init('mtc1')])
            try:
                # 1. Core API, MTC.on, MTC.id, and injected CSS/toggles
                core = J(
                    R1,
                    """(() => {
                      const keys = ['Lsp','Lsig','Mxc','Glow','Pk','Hold','Hk','Out','Pns','Play','Map','Rh','Wz','Mx','Cap'];
                      const saved = { mtc: UI.mtc };
                      for (const k of keys) saved['mtc' + k] = UI['mtc' + k];
                      try {
                        delete UI.mtc;
                        for (const k of keys) delete UI['mtc' + k];
                        const defaultOn = {};
                        for (const k of keys) defaultOn[k] = MTC.on(k);

                        UI.mtcHk = false;
                        const singleOffHk = MTC.on('Hk');
                        const singleStillOnOut = MTC.on('Out');
                        delete UI.mtcHk;

                        UI.mtc = false;
                        const allOff = keys.every(k => MTC.on(k) === false);
                        delete UI.mtc;

                        const a = document.createElement('div');
                        const b = document.createElement('div');
                        const idA1 = MTC.id(a), idA2 = MTC.id(a), idB = MTC.id(b);

                        const glowCss = document.getElementById('mtcGlowCss');
                        const mtcCss = document.getElementById('mtcCss');
                        const h = document.documentElement;
                        MTC.glow();
                        MTC.css();
                        const initClasses = {
                          glow: h.classList.contains('mtcGlow'),
                          outOff: h.classList.contains('mtcOutOff'),
                          pnsOff: h.classList.contains('mtcPnsOff')
                        };

                        UI.mtcGlow = false; MTC.glow();
                        const glowWhenOff = h.classList.contains('mtcGlow');
                        delete UI.mtcGlow; MTC.glow();
                        const glowWhenBack = h.classList.contains('mtcGlow');

                        UI.mtcOut = false; MTC.css();
                        const outOff1 = h.classList.contains('mtcOutOff');
                        const pnsOff1 = h.classList.contains('mtcPnsOff');
                        delete UI.mtcOut; UI.mtcPns = false; MTC.css();
                        const outOff2 = h.classList.contains('mtcOutOff');
                        const pnsOff2 = h.classList.contains('mtcPnsOff');
                        delete UI.mtcPns; UI.mtc = false; MTC.css();
                        const bothOffMaster = h.classList.contains('mtcOutOff') && h.classList.contains('mtcPnsOff');
                        delete UI.mtc; MTC.css();
                        const clearedAfterMaster = !h.classList.contains('mtcOutOff') && !h.classList.contains('mtcPnsOff');

                        return {
                          hasProps:
                            typeof MTC.on === 'function' &&
                            typeof MTC.same === 'function' &&
                            typeof MTC.lsig === 'function' &&
                            typeof MTC.id === 'function' &&
                            MTC.ids instanceof WeakMap &&
                            typeof MTC.idn === 'number' &&
                            typeof MTC.mxcFlush === 'function' &&
                            typeof MTC.glow === 'function' &&
                            typeof MTC.CLR === 'string' &&
                            Array.isArray(MTC.HOLD) &&
                            typeof MTC.hold === 'function' &&
                            typeof MTC.ro === 'function' &&
                            typeof MTC.css === 'function' &&
                            typeof MTC.pg === 'object' &&
                            typeof MTC.rh === 'object' &&
                            typeof MTC.hmf0 === 'function' &&
                            typeof MTC.mx === 'object' &&
                            typeof MTC.cap === 'object',
                          allDefaultOn: keys.every(k => defaultOn[k] === true),
                          singleOffHk,
                          singleStillOnOut,
                          allOff,
                          idStable: idA1 > 0 && idA1 === idA2 && idB > idA1,
                          hasGlowCss: !!(glowCss && glowCss.textContent.includes('.mtcGlow') && glowCss.textContent.includes('.eqty')),
                          hasMtcCss: !!(mtcCss && mtcCss.textContent.includes('.mtcOutOff') && mtcCss.textContent.includes('.mtcPnsOff') && mtcCss.textContent.includes('--mtcX')),
                          initClasses,
                          glowWhenOff,
                          glowWhenBack,
                          outOff1, pnsOff1, outOff2, pnsOff2,
                          bothOffMaster, clearedAfterMaster
                        };
                      } finally {
                        if (saved.mtc === undefined) delete UI.mtc; else UI.mtc = saved.mtc;
                        for (const k of keys) {
                          if (saved['mtc' + k] === undefined) delete UI['mtc' + k];
                          else UI['mtc' + k] = saved['mtc' + k];
                        }
                        MTC.glow();
                        MTC.css();
                      }
                    })()""",
                )
                ok(
                    core['hasProps']
                    and core['allDefaultOn']
                    and core['singleOffHk'] is False
                    and core['singleStillOnOut'] is True
                    and core['allOff'] is True
                    and core['idStable'],
                    'window.MTC exposes full API, MTC.on() respects per-part and master UI.mtc switches, and MTC.id() is stable/monotonic',
                    core,
                )
                ok(
                    core['hasGlowCss']
                    and core['hasMtcCss']
                    and not core['initClasses']['glow']
                    and not core['initClasses']['outOff']
                    and not core['initClasses']['pnsOff']
                    and core['glowWhenOff'] is True
                    and core['glowWhenBack'] is False
                    and core['outOff1'] is True
                    and core['pnsOff1'] is False
                    and core['outOff2'] is False
                    and core['pnsOff2'] is True
                    and core['bothOffMaster'] is True
                    and core['clearedAfterMaster'] is True,
                    '#mtcGlowCss and #mtcCss exist and MTC.glow()/MTC.css() toggle html.mtcGlow, mtcOutOff, and mtcPnsOff accurately',
                    core,
                )

                prepare_workspace(pg1, R1)

                # 2. Fix 8: MTC.same, MTC.lsig, and live LSP integration
                lsp_unit = J(
                    R1,
                    """(() => {
                      const d1 = document.createElement('div');
                      const d2 = document.createElement('div');
                      const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
                      d1.setAttribute('class', 'a b');
                      d2.setAttribute('class', 'x');
                      svg.setAttribute('class', 'sv');

                      const sameNoop = MTC.same([{ target: d1, attributeName: 'class', oldValue: 'a b' }]);
                      const sameFlipRestore = MTC.same([
                        { target: d1, attributeName: 'class', oldValue: 'a b' },
                        { target: d1, attributeName: 'class', oldValue: 'a b tmp' }
                      ]);
                      const diffReal = MTC.same([{ target: d1, attributeName: 'class', oldValue: 'a' }]);
                      const diffAdded = MTC.same([{ target: d1, attributeName: 'class', oldValue: null }]);
                      const diffRemoved = MTC.same([{ target: d1, attributeName: 'data-theme', oldValue: 'dark' }]);
                      const diffMixed = MTC.same([
                        { target: d1, attributeName: 'class', oldValue: 'a b' },
                        { target: d2, attributeName: 'class', oldValue: 'y' }
                      ]);

                      const L = [{ el: d1, col: '#ff8800', pow: 0.8, x: 10.123, y: 20.456, w: 30, h: 12 }];
                      const A = [{ el: d2, x: 5, y: 6, w: 40, h: 18, H: 1 }, { el: svg, x: 1, y: 2, w: 10, h: 10, H: null }];
                      const Rw = [{ el: d1, x: 0, y: 0, w: 200, h: 48 }];
                      const s0 = MTC.lsig(1, 1.0, 2, 0, 0, L, A, Rw);
                      const sSame = MTC.lsig(1, 1.0, 2, 0, 0, L, A, Rw);
                      const Ltiny = [{ el: d1, col: '#ff8800', pow: 0.8, x: 10.124, y: 20.456, w: 30, h: 12 }];
                      const sTiny = MTC.lsig(1, 1.0, 2, 0, 0, Ltiny, A, Rw);
                      const sEp = MTC.lsig(2, 1.0, 2, 0, 0, L, A, Rw);
                      const sK = MTC.lsig(1, 1.25, 2, 0, 0, L, A, Rw);
                      const Lcol = [{ el: d1, col: '#00ff88', pow: 0.8, x: 10.123, y: 20.456, w: 30, h: 12 }];
                      const sCol = MTC.lsig(1, 1.0, 2, 0, 0, Lcol, A, Rw);
                      const AH = [{ el: d2, x: 5, y: 6, w: 40, h: 18, H: 0 }, { el: svg, x: 1, y: 2, w: 10, h: 10, H: null }];
                      const sH = MTC.lsig(1, 1.0, 2, 0, 0, L, AH, Rw);
                      const Rw2 = [{ el: d1, x: 0, y: 1, w: 200, h: 48 }];
                      const sRw = MTC.lsig(1, 1.0, 2, 0, 0, L, A, Rw2);

                      return {
                        sameNoop, sameFlipRestore, diffReal, diffAdded, diffRemoved, diffMixed,
                        lsigStable: s0.length > 10 && s0 === sSame && s0 === sTiny,
                        lsigSensitive: s0 !== sEp && s0 !== sK && s0 !== sCol && s0 !== sH && s0 !== sRw
                      };
                    })()""",
                )
                ok(
                    lsp_unit['sameNoop'] is True
                    and lsp_unit['sameFlipRestore'] is True
                    and lsp_unit['diffReal'] is False
                    and lsp_unit['diffAdded'] is False
                    and lsp_unit['diffRemoved'] is False
                    and lsp_unit['diffMixed'] is False,
                    'MTC.same() distinguishes no-op/flip-restore mutation batches from real changes, additions, and removals',
                    lsp_unit,
                )
                ok(
                    lsp_unit['lsigStable'] is True and lsp_unit['lsigSensitive'] is True,
                    'MTC.lsig() is stable across <0.005 px drift/SVG elements and sensitive to epoch, scale, lamp, control H, and row changes',
                    lsp_unit,
                )

                lsp_live = J_async(
                    pg1,
                    """(async () => {
                      const rTr = LSP_HOOKS.roomOf('#tr');
                      if (!rTr) return { ready: false };
                      const savedLsp = UI.mtcLsp, savedLsig = UI.mtcLsig;
                      const waitMicro = () => Promise.resolve().then(() => Promise.resolve());
                      try {
                        delete UI.mtcLsp;
                        delete UI.mtcLsig;
                        const sigBefore = typeof rTr.mtcS === 'string' && rTr.mtcS.length > 0 ? rTr.mtcS : null;

                        // (a) No-op body className rewrite -> MTC.same ignores it, #tr stays cold
                        rTr.hot = false;
                        document.body.className = document.body.className;
                        await waitMicro();
                        const hotAfterNoop = rTr.hot;

                        // (b) Real body class toggle -> triggers lspDirty(), #tr becomes hot
                        rTr.hot = false;
                        document.body.classList.add('mtc-test-cls');
                        await waitMicro();
                        const hotAfterReal = rTr.hot;
                        document.body.classList.remove('mtc-test-cls');
                        await waitMicro();

                        // (c) UI.mtcLsp = false -> even no-op body className rewrite marks #tr hot
                        UI.mtcLsp = false;
                        rTr.hot = false;
                        document.body.className = document.body.className;
                        await waitMicro();
                        const hotAfterNoopOff = rTr.hot;
                        delete UI.mtcLsp;

                        // (d) UI.mtcLsig = false -> next light pass clears room.mtcS to null
                        UI.mtcLsig = false;
                        LSP_HOOKS.touch(document.getElementById('mBtn'));
                        await new Promise(res => requestAnimationFrame(() => requestAnimationFrame(res)));
                        const sigWhenOff = rTr.mtcS;

                        // Restore UI.mtcLsig and re-light -> room.mtcS repopulates
                        delete UI.mtcLsig;
                        LSP_HOOKS.touch(document.getElementById('mBtn'));
                        await new Promise(res => requestAnimationFrame(() => requestAnimationFrame(res)));
                        const sigWhenRestored = typeof rTr.mtcS === 'string' && rTr.mtcS.length > 0;

                        return {
                          ready: true,
                          hasSigBefore: !!sigBefore,
                          hotAfterNoop,
                          hotAfterReal,
                          hotAfterNoopOff,
                          sigWhenOff,
                          sigWhenRestored
                        };
                      } finally {
                        document.body.classList.remove('mtc-test-cls');
                        if (savedLsp === undefined) delete UI.mtcLsp; else UI.mtcLsp = savedLsp;
                        if (savedLsig === undefined) delete UI.mtcLsig; else UI.mtcLsig = savedLsig;
                      }
                    })()""",
                )
                ok(
                    lsp_live['ready']
                    and lsp_live['hasSigBefore']
                    and lsp_live['hotAfterNoop'] is False
                    and lsp_live['hotAfterReal'] is True
                    and lsp_live['hotAfterNoopOff'] is True
                    and lsp_live['sigWhenOff'] is None
                    and lsp_live['sigWhenRestored'] is True,
                    'Fix 8 live LSP: UI.mtcLsp filters no-op body class rewrites and UI.mtcLsig caches/clears room.mtcS',
                    lsp_live,
                )

                # 3. Fix 6: UI.mtcMxc (deferred mxcGeo, pm3Rest/ltMxQuiet false while pending, MTC.mxcFlush & mxcG flush)
                mxc_res = J(
                    R1,
                    """(() => {
                      const saved = UI.mtcMxc;
                      try {
                        delete UI.mtcMxc;
                        MTC.mxcFlush();
                        MXC.ok = false;
                        mxcGeo();
                        mxcGeo(); // coalesced while pending
                        const okWhileDeferred = MXC.ok;
                        const restWhilePending = pm3Rest();
                        const quietWhilePending = ltMxQuiet();

                        MTC.mxcFlush();
                        const okAfterFlush = MXC.ok;
                        // Second flush is a no-op (MXC.ok unchanged when we reset it)
                        MXC.ok = false;
                        MTC.mxcFlush();
                        const okAfterNoopFlush = MXC.ok;

                        // Flushing via mxcG on a non-master canvas
                        const nonMasterCv = document.querySelector('#mixWin .mx:not(.master) canvas.mxv');
                        let okAfterMxcG = null;
                        if (nonMasterCv) {
                          MXC.ok = false;
                          mxcGeo();
                          mxcG(nonMasterCv);
                          okAfterMxcG = MXC.ok;
                        }

                        // Off switch: UI.mtcMxc = false -> mxcGeo runs synchronously
                        UI.mtcMxc = false;
                        MXC.ok = false;
                        mxcGeo();
                        const okWhenSyncOff = MXC.ok;

                        return {
                          okWhileDeferred,
                          restWhilePending,
                          quietWhilePending,
                          okAfterFlush,
                          okAfterNoopFlush,
                          hasNonMasterCv: !!nonMasterCv,
                          okAfterMxcG,
                          okWhenSyncOff
                        };
                      } finally {
                        if (saved === undefined) delete UI.mtcMxc; else UI.mtcMxc = saved;
                        MTC.mxcFlush();
                      }
                    })()""",
                )
                ok(
                    mxc_res['okWhileDeferred'] is False
                    and mxc_res['restWhilePending'] is False
                    and mxc_res['quietWhilePending'] is False
                    and mxc_res['okAfterFlush'] is True
                    and mxc_res['okAfterNoopFlush'] is False
                    and (not mxc_res['hasNonMasterCv'] or mxc_res['okAfterMxcG'] is True)
                    and mxc_res['okWhenSyncOff'] is True,
                    'Fix 6 (UI.mtcMxc): mxcGeo defers until MTC.mxcFlush/mxcG, blocks pm3Rest/ltMxQuiet while pending, and runs sync when off',
                    mxc_res,
                )

                # 4. Fix 10: mtcTitle and lmPaint / tmFlagPaint idle-writer dedup
                idle_res = J_async(
                    pg1,
                    """(async () => {
                      const d = document.createElement('div');
                      let titleMuts = 0;
                      const mo1 = new MutationObserver(ms => { titleMuts += ms.length; });
                      mo1.observe(d, { attributes: true, attributeFilter: ['title'] });
                      mtcTitle(d, 'First');
                      await Promise.resolve();
                      const m1 = titleMuts;
                      mtcTitle(d, 'First'); // identical -> 0 mutations
                      await Promise.resolve();
                      const m2 = titleMuts;
                      mtcTitle(d, 'Second');
                      await Promise.resolve();
                      const m3 = titleMuts;
                      mo1.disconnect();

                      // Live lmPaint & tmFlagPaint repeat calls with unchanged state
                      const savedPr3Sl = UI.pr3Sl;
                      let lufsMuts = 0, flagMuts = 0;
                      const lufsB = document.getElementById('lufsB');
                      const phFlag = document.getElementById('phFlag');
                      try {
                        UI.pr3Sl = false; // ensure lmPaint runs directly even with Mixer open
                        lmPaint();
                        tmFlagPaint();
                        const mo2 = new MutationObserver(ms => { lufsMuts += ms.length; });
                        const mo3 = new MutationObserver(ms => { flagMuts += ms.length; });
                        if (lufsB) mo2.observe(lufsB, { attributes: true, attributeFilter: ['title'], childList: true, characterData: true, subtree: true });
                        if (phFlag) mo3.observe(phFlag, { attributes: true, attributeFilter: ['title'] });
                        lmPaint();
                        lmPaint();
                        tmFlagPaint();
                        tmFlagPaint();
                        await Promise.resolve();
                        mo2.disconnect();
                        mo3.disconnect();
                      } finally {
                        if (savedPr3Sl === undefined) delete UI.pr3Sl; else UI.pr3Sl = savedPr3Sl;
                      }
                      return { m1, m2, m3, hasLufs: !!lufsB, hasFlag: !!phFlag, lufsMuts, flagMuts };
                    })()""",
                )
                ok(
                    idle_res['m1'] == 1
                    and idle_res['m2'] == 1
                    and idle_res['m3'] == 2
                    and idle_res['lufsMuts'] == 0
                    and idle_res['flagMuts'] == 0,
                    'Fix 10 (mtcTitle & ltTx): skips identical title writes and repeat lmPaint/tmFlagPaint calls emit 0 DOM mutations',
                    idle_res,
                )

                # 5. Fix 5a: Peak marks (UI.mtcPk, MTC.CLR) in pr3Pk and pr3HPk
                pk_res = J(
                    R1,
                    """(() => {
                      const savedPk = UI.mtcPk, savedMk = UI.pr3Mk, savedHm = UI.pr3Hm;
                      const box = document.createElement('div');
                      box.style.cssText = 'position:fixed;left:0;top:0;width:12px;height:100px;opacity:0.01;pointer-events:none';
                      const s = document.createElement('s');
                      const u = document.createElement('u');
                      const hp = document.createElement('u');
                      box.append(s, u, hp);
                      document.body.appendChild(box);
                      try {
                        delete UI.mtcPk;
                        delete UI.pr3Mk;
                        delete UI.pr3Hm;
                        u._mk = 'mtcTest';
                        u._H = 100;
                        u._B = { sh: 1.5, scol: 'rgb(255, 255, 255)' };

                        pr3Pk(s, '', u);
                        const pkEmpty = {
                          display: s.style.display,
                          mz: s._mz,
                          hasClr: s.style.background.includes('0.001') || s.style.background.includes('.001'),
                          pkReset: s._pk === null
                        };
                        pr3Pk(s, '50.0%', u);
                        const pkActive = {
                          display: s.style.display,
                          mz: s._mz,
                          top: s.style.top,
                          bottom: s.style.bottom,
                          height: s.style.height,
                          hasLine: s.style.background.includes('linear-gradient') && !s.style.background.includes('0.001')
                        };
                        UI.mtcPk = false;
                        pr3Pk(s, '', u);
                        const pkOffDisplay = s.style.display;

                        delete UI.mtcPk;
                        const fakeB = { _pv: -12 };
                        pr3HPk(hp, '', fakeB);
                        const hpkEmpty = {
                          display: hp.style.display,
                          mz: hp._mz,
                          hasClr: hp.style.background.includes('0.001') || hp.style.background.includes('.001')
                        };
                        pr3HPk(hp, '45.0%', fakeB);
                        const hpkActive = {
                          display: hp.style.display,
                          mz: hp._mz,
                          hm: hp._hm
                        };
                        UI.mtcPk = false;
                        pr3HPk(hp, '', fakeB);
                        const hpkOffDisplay = hp.style.display;

                        return { pkEmpty, pkActive, pkOffDisplay, hpkEmpty, hpkActive, hpkOffDisplay };
                      } finally {
                        box.remove();
                        if (savedPk === undefined) delete UI.mtcPk; else UI.mtcPk = savedPk;
                        if (savedMk === undefined) delete UI.pr3Mk; else UI.pr3Mk = savedMk;
                        if (savedHm === undefined) delete UI.pr3Hm; else UI.pr3Hm = savedHm;
                      }
                    })()""",
                )
                ok(
                    pk_res['pkEmpty']['display'] == 'block'
                    and pk_res['pkEmpty']['mz'] == 1
                    and pk_res['pkEmpty']['hasClr'] is True
                    and pk_res['pkEmpty']['pkReset'] is True
                    and pk_res['pkActive']['mz'] == 0
                    and pk_res['pkActive']['hasLine'] is True
                    and pk_res['pkOffDisplay'] == 'none'
                    and pk_res['hpkEmpty']['display'] != 'none'
                    and pk_res['hpkEmpty']['mz'] == 1
                    and pk_res['hpkEmpty']['hasClr'] is True
                    and pk_res['hpkActive']['mz'] == 0
                    and pk_res['hpkActive']['hm'] == 1
                    and pk_res['hpkOffDisplay'] == 'none',
                    'Fix 5 (UI.mtcPk): pr3Pk & pr3HPk paint transparent MTC.CLR instead of display:none when empty, and restore display:none when off',
                    pk_res,
                )

                # 5b. Fix 5b: Held animations (UI.mtcHold, MTC.hold, phlMake, alvMake)
                hold_res = J(
                    R1,
                    """(() => {
                      const savedHold = UI.mtcHold;
                      const d1 = document.createElement('div');
                      const d2 = document.createElement('div');
                      document.body.append(d1, d2);
                      try {
                        delete UI.mtcHold;
                        MTC.hold(d1);
                        const animCount1 = d1.getAnimations().length;
                        const playState1 = animCount1 ? d1.getAnimations()[0].playState : null;
                        MTC.hold(d1); // idempotent
                        const animCount2 = d1.getAnimations().length;

                        UI.mtcHold = false;
                        MTC.hold(d2);
                        const offHeld = !!d2._mtcH;
                        const offAnims = d2.getAnimations().length;

                        delete UI.mtcHold;
                        phlMake();
                        const phlHeld = !!(PHL.c && PHL.c._mtcH === 1);
                        alvMake();
                        const alvHeld = !!(
                          ALV.el && ALV.el._mtcH === 1 && ALV.el.style.width === '1px' && ALV.el.style.height === '1px' && ALV.el.style.willChange === 'transform' &&
                          ALV.dt && ALV.dt._mtcH === 1 && ALV.dt.style.width === '1px' && ALV.dt.style.height === '1px' && ALV.dt.style.willChange === 'transform'
                        );
                        return { animCount1, playState1, animCount2, offHeld, offAnims, phlHeld, alvHeld };
                      } finally {
                        d1.remove();
                        d2.remove();
                        if (savedHold === undefined) delete UI.mtcHold; else UI.mtcHold = savedHold;
                      }
                    })()""",
                )
                ok(
                    hold_res['animCount1'] == 1
                    and hold_res['playState1'] == 'paused'
                    and hold_res['animCount2'] == 1
                    and hold_res['offHeld'] is False
                    and hold_res['offAnims'] == 0
                    and hold_res['phlHeld'] is True
                    and hold_res['alvHeld'] is True,
                    'Fix 5 (UI.mtcHold): MTC.hold attaches one paused animation idempotently, skips when off, and wraps phlMake/alvMake',
                    hold_res,
                )

                # 5c. Fix 5c: Slider knobs (UI.mtcHk, mtcHk, MTC.ro)
                hk_res = J_async(
                    pg1,
                    """(async () => {
                      const savedHk = UI.mtcHk;
                      const wrap = document.createElement('div');
                      wrap.className = 'hb';
                      wrap.style.cssText = 'position:fixed;left:0;top:0;width:200px;height:18px;opacity:0.01;pointer-events:none';
                      const knob = document.createElement('i');
                      knob.className = 'hk';
                      wrap.appendChild(knob);
                      document.body.appendChild(wrap);

                      const wrap2 = document.createElement('div');
                      wrap2.className = 'hb';
                      wrap2.style.cssText = 'position:fixed;left:0;top:24px;width:200px;height:18px;opacity:0.01;pointer-events:none';
                      const knob2 = document.createElement('i');
                      knob2.className = 'hk';
                      wrap2.appendChild(knob2);
                      document.body.appendChild(wrap2);

                      try {
                        delete UI.mtcHk;
                        // Move 1 & 2: left only, not promoted
                        mtcHk(wrap, 0.25);
                        const m1 = { left: knob.style.left, mh: !!knob._mh, mc: knob._mc };
                        mtcHk(wrap, 0.35);
                        const m2 = { left: knob.style.left, mh: !!knob._mh, mc: knob._mc };

                        // Move 3 within 2.5 s: promotes to held transform + ResizeObserver
                        mtcHk(wrap, 0.50);
                        const m3 = {
                          left: knob.style.left,
                          mh: knob._mh,
                          l0: knob._l0,
                          wc: knob.style.willChange,
                          ro: wrap._mtcRo,
                          anims: knob.getAnimations().length
                        };

                        // Wait 2 frames for ResizeObserver to measure clientWidth = 200
                        await new Promise(res => requestAnimationFrame(() => requestAnimationFrame(res)));
                        const roWidth = wrap._mtcW;

                        // Move 4 (0.75): left stays at 50.00%, transform translates +50.00px
                        mtcHk(wrap, 0.75);
                        const m4 = {
                          left: knob.style.left,
                          tx: knob._tx,
                          transform: knob.style.transform
                        };

                        // Move after >2.5 s gap on fresh knob resets counter (does not promote on 3rd move)
                        mtcHk(wrap2, 0.1);
                        mtcHk(wrap2, 0.2);
                        knob2._mt = performance.now() - 3000;
                        mtcHk(wrap2, 0.3);
                        const slowReset = { mh: !!knob2._mh, mc: knob2._mc };

                        // UI.mtcHk = false demotes knob back to left
                        UI.mtcHk = false;
                        mtcHk(wrap, 0.80);
                        const afterOff = {
                          mh: knob._mh,
                          left: knob.style.left,
                          transform: knob.style.transform,
                          wc: knob.style.willChange
                        };

                        return { m1, m2, m3, roWidth, m4, slowReset, afterOff };
                      } finally {
                        wrap.remove();
                        wrap2.remove();
                        if (savedHk === undefined) delete UI.mtcHk; else UI.mtcHk = savedHk;
                      }
                    })()""",
                )
                ok(
                    hk_res['m1']['left'] == '25.00%'
                    and hk_res['m1']['mh'] is False
                    and hk_res['m2']['left'] == '35.00%'
                    and hk_res['m2']['mh'] is False
                    and hk_res['m3']['mh'] == 1
                    and hk_res['m3']['l0'] == 0.5
                    and hk_res['m3']['wc'] == 'transform'
                    and hk_res['m3']['ro'] == 1
                    and hk_res['m3']['anims'] == 1
                    and hk_res['roWidth'] == 200
                    and hk_res['m4']['left'] == '50.00%'
                    and hk_res['m4']['tx'] == 'translate3d(50.00px,0,0)'
                    and hk_res['slowReset']['mh'] is False
                    and hk_res['slowReset']['mc'] == 1
                    and hk_res['afterOff']['mh'] == 0
                    and hk_res['afterOff']['left'] == '80.00%'
                    and hk_res['afterOff']['transform'] == ''
                    and hk_res['afterOff']['wc'] == '',
                    'Fix 5 (UI.mtcHk): mtcHk promotes on 3rd move within 2.5 s, uses ResizeObserver translate3d, resets after gap, and demotes when off',
                    hk_res,
                )

                # 5d. Fix 5d: Read-out in-place DOM reuse (UI.mtcOut, lkOut)
                out_res = J(
                    R1,
                    """(() => {
                      const savedOut = UI.mtcOut;
                      const o1 = document.createElement('output');
                      const o2 = document.createElement('output');
                      try {
                        delete UI.mtcOut;
                        lkOut(o1, '-6.0 dB');
                        const f1 = o1.firstChild, u1 = o1.firstElementChild;
                        lkOut(o1, '-12.5 dB');
                        const sameUnitNodes = o1.firstChild === f1 && o1.firstElementChild === u1;
                        const unitText = o1.textContent;
                        lkOut(o1, '440 Hz');
                        const sameAfterUnitSwap = o1.firstChild === f1 && o1.firstElementChild === u1;
                        const swapText = o1.textContent;

                        lkOut(o2, 'C');
                        const f2 = o2.firstChild;
                        lkOut(o2, '50L');
                        const samePlainNode = o2.firstChild === f2 && o2.textContent === '50L';

                        UI.mtcOut = false;
                        lkOut(o1, '-3.0 dB');
                        const rebuiltWhenOff = o1.firstElementChild !== u1 && o1.textContent === '-3.0 dB';

                        return { sameUnitNodes, unitText, sameAfterUnitSwap, swapText, samePlainNode, rebuiltWhenOff };
                      } finally {
                        if (savedOut === undefined) delete UI.mtcOut; else UI.mtcOut = savedOut;
                      }
                    })()""",
                )
                ok(
                    out_res['sameUnitNodes'] is True
                    and out_res['unitText'] == '-12.5 dB'
                    and out_res['sameAfterUnitSwap'] is True
                    and out_res['swapText'] == '440 Hz'
                    and out_res['samePlainNode'] is True
                    and out_res['rebuiltWhenOff'] is True,
                    'Fix 5 (UI.mtcOut): lkOut reuses existing text & .lku nodes in place and falls back to rebuild when off',
                    out_res,
                )

                # 5e. Fix 5e: Play button beat pulse (UI.mtcPlay, playGlow, MTC.pg)
                pg_res = J(
                    R1,
                    """(() => {
                      const b = document.getElementById('bPlay');
                      if (!b) return { ready: false };
                      const savedPlayOn = play.on, savedCounting = play.counting, savedB0 = play.b0, savedT0 = play.t0;
                      const savedDispT = DISP_T, savedBpm = S.bpm, savedFlash = UI.flashSrc, savedMtcPlay = UI.mtcPlay;
                      try {
                        delete UI.mtcPlay;
                        UI.flashSrc = 'beat';
                        S.bpm = 120;
                        play.on = false;
                        playGlow(); // reset state cleanly
                        MTC.pg.stable = 0;
                        MTC.pg.spb = 0;

                        play.on = true;
                        play.counting = false;
                        play.b0 = 0;
                        play.t0 = 0;
                        DISP_T = 0.01;

                        const n0 = MTC.pg.n;
                        playGlow(); // stable -> 0 (spb changed from 0 to 0.5)
                        const s0 = { stable: MTC.pg.stable, hasLoop: !!MTC.pg.loop, hasA: !!MTC.pg.a, filter: b.style.filter, hasShadow: !!b.style.boxShadow };
                        playGlow(); // stable -> 1
                        playGlow(); // stable -> 2
                        const s2 = { stable: MTC.pg.stable, hasLoop: !!MTC.pg.loop };
                        playGlow(); // stable -> 3 -> starts endless 4-beat bar loop
                        const s3 = { stable: MTC.pg.stable, hasLoop: !!MTC.pg.loop, hasA: !!MTC.pg.a, key: MTC.pg.key, dn: MTC.pg.n - n0, filter: b.style.filter };

                        // Steady follow-up call reuses loop (M.n unchanged)
                        playGlow();
                        const dnSteady = MTC.pg.n - n0;

                        // Drift > M.tol (40 ms) after M.gap (2000 ms) restarts loop
                        if (MTC.pg.loop) {
                          MTC.pg.loop.currentTime = 300;
                          MTC.pg.t = performance.now() - 2500;
                        }
                        playGlow();
                        const dnAfterDrift = MTC.pg.n - n0;

                        // Tempo change resets stable & cancels loop, then builds new loop after 3 steady frames
                        S.bpm = 140;
                        playGlow();
                        const afterBpmChange = { stable: MTC.pg.stable, hasLoop: !!MTC.pg.loop };
                        playGlow();
                        playGlow();
                        playGlow();
                        const afterBpmSettle = { stable: MTC.pg.stable, hasLoop: !!MTC.pg.loop, key: MTC.pg.key, dn: MTC.pg.n - n0 };

                        // UI.mtcPlay = false cancels loop & falls back to base playGlow (sets inline style.filter)
                        UI.mtcPlay = false;
                        b._ltG = '';
                        playGlow();
                        const afterOff = { hasLoop: !!MTC.pg.loop, hasFilter: b.style.filter.includes('brightness(') };

                        // Stop clears everything
                        delete UI.mtcPlay;
                        play.on = false;
                        playGlow();
                        const afterStop = { hasLoop: !!MTC.pg.loop, hasA: !!MTC.pg.a, shadow: b.style.boxShadow, filter: b.style.filter };

                        return {
                          ready: true, s0, s2, s3, dnSteady, dnAfterDrift,
                          afterBpmChange, afterBpmSettle, afterOff, afterStop
                        };
                      } finally {
                        play.on = savedPlayOn;
                        play.counting = savedCounting;
                        play.b0 = savedB0;
                        play.t0 = savedT0;
                        DISP_T = savedDispT;
                        S.bpm = savedBpm;
                        if (savedFlash === undefined) delete UI.flashSrc; else UI.flashSrc = savedFlash;
                        if (savedMtcPlay === undefined) delete UI.mtcPlay; else UI.mtcPlay = savedMtcPlay;
                        playGlow();
                      }
                    })()""",
                )
                ok(
                    pg_res['ready']
                    and pg_res['s0']['hasLoop'] is False
                    and pg_res['s0']['hasShadow'] is True
                    and pg_res['s0']['filter'] == ''
                    and pg_res['s2']['stable'] == 2
                    and pg_res['s2']['hasLoop'] is False
                    and pg_res['s3']['stable'] == 3
                    and pg_res['s3']['hasLoop'] is True
                    and pg_res['s3']['hasA'] is False
                    and pg_res['s3']['key'] == '0.500000'
                    and pg_res['s3']['dn'] == 1
                    and pg_res['dnSteady'] == 1
                    and pg_res['dnAfterDrift'] == 2
                    and pg_res['afterBpmChange']['stable'] == 0
                    and pg_res['afterBpmChange']['hasLoop'] is False
                    and pg_res['afterBpmSettle']['hasLoop'] is True
                    and pg_res['afterBpmSettle']['dn'] == 3
                    and pg_res['afterOff']['hasLoop'] is False
                    and pg_res['afterOff']['hasFilter'] is True
                    and pg_res['afterStop']['hasLoop'] is False
                    and pg_res['afterStop']['shadow'] == ''
                    and pg_res['afterStop']['filter'] == '',
                    'Fix 5 (UI.mtcPlay): playGlow starts 4-beat bar loop after 3 steady frames, handles drift/BPM change, falls back when off, and clears on Stop',
                    pg_res,
                )

                # 6. Fix 7: mpqHashes & mapHash clip-cache equivalence (UI.mtcMap)
                map_res = J(
                    R1,
                    """(() => {
                      const savedMap = UI.mtcMap;
                      const t = S.tracks[0];
                      const longClip = {
                        id: 'mtc_long_clip',
                        start: 0,
                        len: 96,
                        off: 0,
                        mute: false,
                        buf: null,
                        gain: 1,
                        fi: 0,
                        fo: 0,
                        notes: [{ p: 60, s: 0, l: 1, v: 0.8 }, { p: 64, s: 2, l: 1, v: 0.7, m: true }],
                        env: { vol: [{ b: 0, v: 0.5 }, { b: 48, v: 0.9 }] },
                        warp: { on: true, mode: 'beats', pts: [{ b: 0, s: 0 }, { b: 96, s: 48 }] }
                      };
                      t.clips.push(longClip);
                      const origWarpSig = warpSig;
                      let warpCalls = 0;
                      warpSig = function() { warpCalls++; return origWarpSig.apply(this, arguments); };
                      try {
                        delete UI.mtcMap;
                        MPQ.hk = null;
                        warpCalls = 0;
                        const hOn = mpqHashes({ end: 96 });
                        const callsOn = warpCalls;

                        UI.mtcMap = false;
                        MPQ.hk = null;
                        warpCalls = 0;
                        const hOff = mpqHashes({ end: 96 });
                        const callsOff = warpCalls;

                        return {
                          chunks: hOn.length,
                          exactMatch: JSON.stringify(hOn) === JSON.stringify(hOff),
                          callsOn,
                          callsOff
                        };
                      } finally {
                        warpSig = origWarpSig;
                        const idx = t.clips.indexOf(longClip);
                        if (idx >= 0) t.clips.splice(idx, 1);
                        MPQ.hk = null;
                        if (savedMap === undefined) delete UI.mtcMap; else UI.mtcMap = savedMap;
                      }
                    })()""",
                )
                ok(
                    map_res['chunks'] >= 3
                    and map_res['exactMatch'] is True
                    and map_res['callsOn'] == 1
                    and map_res['callsOff'] >= map_res['chunks'],
                    'Fix 7 (UI.mtcMap): mpqHashes/mapHash returns identical hashes while serializing a multi-chunk clip once instead of per chunk',
                    map_res,
                )

                # 7. Fix 6: Header coalescing (UI.mtcRh), Warp header preservation (UI.mtcWz), Mixer fit coalescing (UI.mtcMx)
                rh_wz_mx = J_async(
                    pg1,
                    """(async () => {
                      const savedRh = UI.mtcRh, savedWz = UI.mtcWz, savedMx = UI.mtcMx, savedHmf = UI.hmf;
                      try {
                        // (a) UI.mtcRh: multiple renderHeaders + tgBrackets + hmfAll coalesce into 1 microtask flush
                        delete UI.mtcRh;
                        await Promise.resolve();
                        const rhN0 = MTC.rh.n;
                        renderHeaders();
                        renderHeaders();
                        tgBrackets();
                        hmfAll();
                        const rhQueuedSync = MTC.rh.q;
                        const rhDeltaBeforeMicro = MTC.rh.n - rhN0;
                        await Promise.resolve();
                        const rhQueuedAfter = MTC.rh.q;
                        const rhDeltaAfterMicro = MTC.rh.n - rhN0;

                        // mtcHmf removes max-height when UI.hmf = false and restores when true
                        UI.hmf = false;
                        mtcHmf();
                        const vm0 = hdrin.querySelector('.hdr .zw > .vm');
                        const maxHWhenOff = vm0 ? vm0.style.maxHeight : null;
                        delete UI.hmf;
                        mtcHmf();

                        // UI.mtcRh = false does not queue MTC.rh
                        UI.mtcRh = false;
                        const rhN1 = MTC.rh.n;
                        renderHeaders();
                        const rhQueuedOff = MTC.rh.q;
                        await Promise.resolve();
                        const rhDeltaOff = MTC.rh.n - rhN1;
                        delete UI.mtcRh;

                        // (b) UI.mtcWz: mtcHdrSame & wzTall keeps .hdr DOM identity
                        delete UI.mtcWz;
                        renderHeaders();
                        await Promise.resolve();
                        const sameBefore = mtcHdrSame();
                        const firstHdrBefore = hdrin.querySelector('.hdr');
                        const kept0 = MTC.wzKept || 0;
                        wzTall(null);
                        const keptAfterMatch = (MTC.wzKept || 0) - kept0;
                        const sameDomNode = hdrin.querySelector('.hdr') === firstHdrBefore;

                        // Mismatch: add a track to S.tracks without renderHeaders -> mtcHdrSame false -> wzTall rebuilds
                        const extraT = mkTrack('inst', 'acid', 'MTC Extra');
                        S.tracks.push(extraT);
                        const sameWhenMismatch = mtcHdrSame();
                        const keptBeforeMis = MTC.wzKept || 0;
                        wzTall(null);
                        const keptAfterMis = (MTC.wzKept || 0) - keptBeforeMis;
                        const sameAfterRebuild = mtcHdrSame();
                        S.tracks.pop();
                        renderHeaders();
                        await Promise.resolve();

                        // UI.mtcWz = false: wzTall rebuilds DOM and does not increment MTC.wzKept
                        UI.mtcWz = false;
                        const firstBeforeOff = hdrin.querySelector('.hdr');
                        const keptBeforeOff = MTC.wzKept || 0;
                        wzTall(null);
                        const keptAfterOff = (MTC.wzKept || 0) - keptBeforeOff;
                        const replacedWhenOff = hdrin.querySelector('.hdr') !== firstBeforeOff;
                        delete UI.mtcWz;

                        // (c) UI.mtcMx: renderMixer coalesces nested mxFit into 1 run vs >= 2 when off
                        delete UI.mtcMx;
                        const mxN0 = MTC.mx.n;
                        renderMixer();
                        const mxDeltaOn = MTC.mx.n - mxN0;
                        const mxCleanAfter = MTC.mx.d === 0 && MTC.mx.p === 0;

                        UI.mtcMx = false;
                        const mxN1 = MTC.mx.n;
                        renderMixer();
                        const mxDeltaOff = MTC.mx.n - mxN1;

                        return {
                          rhQueuedSync, rhDeltaBeforeMicro, rhQueuedAfter, rhDeltaAfterMicro,
                          hasVm: !!vm0, maxHWhenOff, rhQueuedOff, rhDeltaOff,
                          sameBefore, keptAfterMatch, sameDomNode,
                          sameWhenMismatch, keptAfterMis, sameAfterRebuild,
                          keptAfterOff, replacedWhenOff,
                          mxDeltaOn, mxCleanAfter, mxDeltaOff
                        };
                      } finally {
                        if (savedRh === undefined) delete UI.mtcRh; else UI.mtcRh = savedRh;
                        if (savedWz === undefined) delete UI.mtcWz; else UI.mtcWz = savedWz;
                        if (savedMx === undefined) delete UI.mtcMx; else UI.mtcMx = savedMx;
                        if (savedHmf === undefined) delete UI.hmf; else UI.hmf = savedHmf;
                        renderHeaders();
                      }
                    })()""",
                )
                ok(
                    rh_wz_mx['rhQueuedSync'] == 1
                    and rh_wz_mx['rhDeltaBeforeMicro'] == 0
                    and rh_wz_mx['rhQueuedAfter'] == 0
                    and rh_wz_mx['rhDeltaAfterMicro'] == 1
                    and (not rh_wz_mx['hasVm'] or rh_wz_mx['maxHWhenOff'] == '')
                    and rh_wz_mx['rhQueuedOff'] == 0
                    and rh_wz_mx['rhDeltaOff'] == 0,
                    'Fix 6 (UI.mtcRh): renderHeaders/tgBrackets/hmfAll coalesce into one microtask flush and bypass when off',
                    rh_wz_mx,
                )
                ok(
                    rh_wz_mx['sameBefore'] is True
                    and rh_wz_mx['keptAfterMatch'] == 1
                    and rh_wz_mx['sameDomNode'] is True
                    and rh_wz_mx['sameWhenMismatch'] is False
                    and rh_wz_mx['keptAfterMis'] == 0
                    and rh_wz_mx['sameAfterRebuild'] is True
                    and rh_wz_mx['keptAfterOff'] == 0
                    and rh_wz_mx['replacedWhenOff'] is True,
                    'Fix 6 (UI.mtcWz): wzTall preserves .hdr DOM nodes when mtcHdrSame() is true, and rebuilds on mismatch or when off',
                    rh_wz_mx,
                )
                ok(
                    rh_wz_mx['mxDeltaOn'] == 1
                    and rh_wz_mx['mxCleanAfter'] is True
                    and rh_wz_mx['mxDeltaOff'] >= 2,
                    'Fix 6 (UI.mtcMx): renderMixer coalesces nested mxFit() calls to 1 run (vs >=2 when UI.mtcMx = false)',
                    {'mxDeltaOn': rh_wz_mx['mxDeltaOn'], 'mxCleanAfter': rh_wz_mx['mxCleanAfter'], 'mxDeltaOff': rh_wz_mx['mxDeltaOff']},
                )

                # 8. Fix 11: MTC.cap frame-cost sampling & pr3DynGate step-up gating + backoff
                cap_pre = J_async(
                    pg1,
                    """(async () => {
                      const savedCap = UI.mtcCap;
                      try {
                        delete UI.mtcCap;
                        MTC.cap.c = 0;
                        MTC.cap.q = 0;
                        AO.pcu.pre(performance.now());
                        const qRightAfter = MTC.cap.q;
                        await new Promise(res => setTimeout(res, 40));
                        return { qRightAfter, qAfterTask: MTC.cap.q, cSampled: MTC.cap.c };
                      } finally {
                        if (savedCap === undefined) delete UI.mtcCap; else UI.mtcCap = savedCap;
                      }
                    })()""",
                )
                ok(
                    cap_pre['qRightAfter'] == 1
                    and cap_pre['qAfterTask'] == 0
                    and cap_pre['cSampled'] > 0
                    and cap_pre['cSampled'] < 1000,
                    'Fix 11 (AO.pcu.pre): measures frame-to-task cost into MTC.cap.c via setTimeout(done, 0)',
                    cap_pre,
                )

                cap_gate = J(
                    R1,
                    """(() => {
                      const savedFpsCap = UI.fpsCap, savedMtcCap = UI.mtcCap, savedXlt = UI.xlt, savedMmr = UI.mmrX;
                      const savedReal = FPS.real, savedHz = FPS.hz, savedBgr = typeof BGR === 'object' ? BGR.on : false;
                      const savedPlayOn = play.on;
                      const savedD = Object.assign({}, PR3D);
                      const savedM = Object.assign({}, MTC.cap);
                      try {
                        UI.fpsCap = -1;
                        UI.xlt = false;
                        UI.mmrX = false;
                        delete UI.mtcCap;
                        if (typeof BGR === 'object') BGR.on = false;
                        FPS.real = 120;
                        FPS.hz = 120;
                        play.on = false;

                        const resetW = (t, n, late) => {
                          PR3D.n = n;
                          MTC.cap.n = n;
                          PR3D.gt = -1;
                          PR3D.last = t - 20;
                          PR3D.w0 = t - 1005;
                          PR3D.okT = t - 40000;
                          PR3D.cnt = 50;
                          PR3D.late = late;
                        };

                        // Initialize context key cleanly
                        MTC.cap.fail = 0;
                        MTC.cap.k = '';
                        PR3D.back = 4000;
                        const blk0 = MTC.cap.blk, tries0 = MTC.cap.tries, fails0 = MTC.cap.fails;

                        // (a) Heavy M.c = 9.0 ms >= 0.95 * (1000/120) * 1 (7.917 ms): blocks step-up
                        MTC.cap.c = 9.0;
                        resetW(50000, 2, 0);
                        pr3DynGate(50000);
                        const afterHeavy = { n: PR3D.n, dBlk: MTC.cap.blk - blk0, okReset: PR3D.okT === 50000 };

                        // (b) M.c = 0 (unmeasured): also blocks step-up
                        MTC.cap.c = 0;
                        resetW(52000, 2, 0);
                        pr3DynGate(52000);
                        const afterZero = { n: PR3D.n, dBlk: MTC.cap.blk - blk0 };

                        // (c) Light M.c = 4.0 ms < 7.917 ms: allows step-up (n: 2 -> 1, tries +1)
                        MTC.cap.c = 4.0;
                        resetW(54000, 2, 0);
                        pr3DynGate(54000);
                        const afterFit = { n: PR3D.n, dTries: MTC.cap.tries - tries0, upT: MTC.cap.upT };

                        // (d) Immediate fallback (< 3000 ms) escalates fail 1 -> back 8000
                        resetW(55500, 1, 25); // 50% late -> slows back to n = 2
                        PR3D.last = 55500 - 10;
                        pr3DynGate(55500);
                        const afterFail1 = { n: PR3D.n, fail: MTC.cap.fail, dFails: MTC.cap.fails - fails0, back: PR3D.back };

                        // (e) 2nd, 3rd, and 4th quick fallbacks -> 16000, 30000, 30000 (capped at fail = 3)
                        const escalate = (tBase) => {
                          MTC.cap.c = 4.0;
                          resetW(tBase, 2, 0);
                          pr3DynGate(tBase); // step up 2 -> 1
                          resetW(tBase + 1500, 1, 25);
                          PR3D.last = tBase + 1500 - 10;
                          pr3DynGate(tBase + 1500); // fail back 1 -> 2
                          return { fail: MTC.cap.fail, back: PR3D.back };
                        };
                        const f2 = escalate(90000);
                        const f3 = escalate(130000);
                        const f4 = escalate(170000);

                        // (f) Hold recovery (> 20000 ms after upT at same n) resets fail to 0
                        MTC.cap.fail = 3;
                        MTC.cap.upT = 200000;
                        resetW(221000, 1, 0);
                        PR3D.last = 221000 - 10;
                        pr3DynGate(221000);
                        const failAfterHold = MTC.cap.fail;

                        // (g) Context change (play.on flip) resets fail to 0
                        MTC.cap.fail = 2;
                        play.on = true;
                        resetW(223000, 1, 0);
                        PR3D.last = 223000 - 10;
                        pr3DynGate(223000);
                        const failAfterCtx = MTC.cap.fail;
                        play.on = false;

                        // (h) UI.mtcCap = false bypasses MTC cost gate (step-up succeeds even with M.c = 9.0)
                        UI.mtcCap = false;
                        MTC.cap.c = 9.0;
                        const blkBeforeOff = MTC.cap.blk;
                        PR3D.back = 4000;
                        resetW(230000, 2, 0);
                        pr3DynGate(230000);
                        const afterOff = { n: PR3D.n, dBlk: MTC.cap.blk - blkBeforeOff };

                        return {
                          afterHeavy, afterZero, afterFit, afterFail1,
                          f2, f3, f4, failAfterHold, failAfterCtx, afterOff
                        };
                      } finally {
                        Object.assign(PR3D, savedD);
                        Object.assign(MTC.cap, savedM);
                        FPS.real = savedReal;
                        FPS.hz = savedHz;
                        play.on = savedPlayOn;
                        if (typeof BGR === 'object') BGR.on = savedBgr;
                        if (savedFpsCap === undefined) delete UI.fpsCap; else UI.fpsCap = savedFpsCap;
                        if (savedMtcCap === undefined) delete UI.mtcCap; else UI.mtcCap = savedMtcCap;
                        if (savedXlt === undefined) delete UI.xlt; else UI.xlt = savedXlt;
                        if (savedMmr === undefined) delete UI.mmrX; else UI.mmrX = savedMmr;
                      }
                    })()""",
                )
                ok(
                    cap_gate['afterHeavy']['n'] == 2
                    and cap_gate['afterHeavy']['dBlk'] == 1
                    and cap_gate['afterHeavy']['okReset'] is True
                    and cap_gate['afterZero']['n'] == 2
                    and cap_gate['afterZero']['dBlk'] == 2
                    and cap_gate['afterFit']['n'] == 1
                    and cap_gate['afterFit']['dTries'] == 1
                    and cap_gate['afterFit']['upT'] == 54000,
                    'Fix 11 (UI.mtcCap): pr3DynGate blocks step-up when M.c >= 95% or 0 and permits step-up when M.c fits',
                    {'heavy': cap_gate['afterHeavy'], 'zero': cap_gate['afterZero'], 'fit': cap_gate['afterFit']},
                )
                ok(
                    cap_gate['afterFail1']['n'] == 2
                    and cap_gate['afterFail1']['fail'] == 1
                    and cap_gate['afterFail1']['dFails'] == 1
                    and cap_gate['afterFail1']['back'] == 8000
                    and cap_gate['f2'] == {'fail': 2, 'back': 16000}
                    and cap_gate['f3'] == {'fail': 3, 'back': 30000}
                    and cap_gate['f4'] == {'fail': 3, 'back': 30000}
                    and cap_gate['failAfterHold'] == 0
                    and cap_gate['failAfterCtx'] == 0
                    and cap_gate['afterOff'] == {'n': 1, 'dBlk': 0},
                    'Fix 11 (UI.mtcCap): escalates failed step-up backoff 8->16->30 s, resets on >20 s hold or context change, and bypasses when off',
                    cap_gate,
                )

                ok(len(logs1) == 0, 'Run 1 (default boot): zero console/page errors', logs1)
            finally:
                ctx1.close()

            # ================================================================
            # RUN 2: Boot with master kill switch UI.mtc = false
            # ================================================================
            ctx2, pg2, R2, logs2 = open_ctx(b, root, [make_ui_init('mtc2', {'mtc': False})])
            try:
                off_boot = J(
                    R2,
                    """(() => {
                      const keys = ['Lsp','Lsig','Mxc','Glow','Pk','Hold','Hk','Out','Pns','Play','Map','Rh','Wz','Mx','Cap'];
                      const allOff = keys.every(k => MTC.on(k) === false);
                      const h = document.documentElement;
                      const outOff = h.classList.contains('mtcOutOff');
                      const pnsOff = h.classList.contains('mtcPnsOff');

                      // Verify hold, hk, pk, rh bypasses at boot
                      const d = document.createElement('div');
                      document.body.appendChild(d);
                      MTC.hold(d);
                      const holdSkipped = !d._mtcH && d.getAnimations().length === 0;
                      d.remove();

                      const w = document.createElement('div');
                      const k = document.createElement('i');
                      k.className = 'hk';
                      w.appendChild(k);
                      document.body.appendChild(w);
                      mtcHk(w, 0.2); mtcHk(w, 0.4); mtcHk(w, 0.6);
                      const hkSkipped = !k._mh && k.style.left === '60.00%';
                      w.remove();

                      const s = document.createElement('s');
                      pr3Pk(s, '', { _mk: 'x', _H: 100, _B: { sh: 1.5, scol: '#fff' } });
                      const pkHidden = s.style.display === 'none';

                      const rhN0 = MTC.rh.n;
                      renderHeaders();
                      const rhSkipped = MTC.rh.q === 0 && MTC.rh.n === rhN0;

                      return { allOff, outOff, pnsOff, holdSkipped, hkSkipped, pkHidden, rhSkipped };
                    })()""",
                )
                ok(
                    off_boot['allOff'] is True
                    and off_boot['outOff'] is True
                    and off_boot['pnsOff'] is True
                    and off_boot['holdSkipped'] is True
                    and off_boot['hkSkipped'] is True
                    and off_boot['pkHidden'] is True
                    and off_boot['rhSkipped'] is True,
                    'Run 2 (UI.mtc = false boot): all 15 MTC switches are off, html.mtcOutOff/mtcPnsOff set, and hold/hk/pk/rh bypasses hold',
                    off_boot,
                )
                ok(len(logs2) == 0, 'Run 2 (UI.mtc = false boot): zero console/page errors', logs2)
            finally:
                ctx2.close()
        finally:
            b.close()

    print(f'\n{N[0] - len(FAIL)}/{N[0]} passed')
    sys.exit(1 if FAIL else 0)


if __name__ == '__main__':
    main()
